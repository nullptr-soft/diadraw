// The Mermaid importer: what every diagram type shares, and the dispatch to the type's reader.

#include "mermaid.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <utility>

#include "diadraw/base/text.hpp"
#include "diadraw/io/import.hpp"

namespace dd::io {

namespace mermaid {

    namespace {

        enum class Type {
            Flowchart,
            Sequence,
            Class,
            State,
            Er,
            C4,
            Mindmap,
            Requirement,
            Architecture,
            Unsupported
        };

        struct TypeWord {
            std::string_view word;
            Type type;
        };

        /// Every header Mermaid 11 reads, as its detectors match them.
        constexpr std::array kTypes {
            TypeWord { "flowchart", Type::Flowchart },
            TypeWord { "flowchart-elk", Type::Flowchart },
            TypeWord { "graph", Type::Flowchart },
            TypeWord { "sequenceDiagram", Type::Sequence },
            TypeWord { "classDiagram", Type::Class },
            TypeWord { "classDiagram-v2", Type::Class },
            TypeWord { "stateDiagram", Type::State },
            TypeWord { "stateDiagram-v2", Type::State },
            TypeWord { "erDiagram", Type::Er },
            TypeWord { "C4Context", Type::C4 },
            TypeWord { "C4Container", Type::C4 },
            TypeWord { "C4Component", Type::C4 },
            TypeWord { "C4Dynamic", Type::C4 },
            TypeWord { "C4Deployment", Type::C4 },
            TypeWord { "mindmap", Type::Mindmap },
            TypeWord { "requirementDiagram", Type::Requirement },
            TypeWord { "requirement", Type::Requirement },
            TypeWord { "architecture-beta", Type::Architecture },
            TypeWord { "architecture", Type::Architecture },
            // Charts, plans and other pictures that are not elements and lines between them.
            TypeWord { "journey", Type::Unsupported },
            TypeWord { "gantt", Type::Unsupported },
            TypeWord { "pie", Type::Unsupported },
            TypeWord { "quadrantChart", Type::Unsupported },
            TypeWord { "gitGraph", Type::Unsupported },
            TypeWord { "timeline", Type::Unsupported },
            TypeWord { "zenuml", Type::Unsupported },
            TypeWord { "sankey", Type::Unsupported },
            TypeWord { "sankey-beta", Type::Unsupported },
            TypeWord { "xychart", Type::Unsupported },
            TypeWord { "xychart-beta", Type::Unsupported },
            TypeWord { "block", Type::Unsupported },
            TypeWord { "block-beta", Type::Unsupported },
            TypeWord { "packet", Type::Unsupported },
            TypeWord { "packet-beta", Type::Unsupported },
            TypeWord { "kanban", Type::Unsupported },
            TypeWord { "radar-beta", Type::Unsupported },
            TypeWord { "treemap", Type::Unsupported },
            TypeWord { "treemap-beta", Type::Unsupported },
            TypeWord { "info", Type::Unsupported },
            TypeWord { "cynefin-beta", Type::Unsupported },
            TypeWord { "eventmodeling", Type::Unsupported },
            TypeWord { "ishikawa", Type::Unsupported },
            TypeWord { "ishikawa-beta", Type::Unsupported },
            TypeWord { "railroad-beta", Type::Unsupported },
            TypeWord { "railroad-abnf-beta", Type::Unsupported },
            TypeWord { "railroad-ebnf-beta", Type::Unsupported },
            TypeWord { "railroad-peg-beta", Type::Unsupported },
            TypeWord { "swimlane-beta", Type::Unsupported },
            TypeWord { "treeView-beta", Type::Unsupported },
            TypeWord { "venn-beta", Type::Unsupported },
            TypeWord { "wardley-beta", Type::Unsupported },
        };

        /// The diagram type of a header's first word, or nullptr for a word that is none.
        const TypeWord* find_type(std::string_view word)
        {
            for (const auto& t : kTypes) {
                if (t.word == word) {
                    return &t;
                }
            }
            return nullptr;
        }

        /// The header's first word: letters, digits, `-` and `_`.
        std::string_view first_word(std::string_view line)
        {
            std::size_t n = 0;
            while (n < line.size()
                && (std::isalnum(static_cast<unsigned char>(line[n])) || line[n] == '-'
                    || line[n] == '_')) {
                ++n;
            }
            return line.substr(0, n);
        }

        /// The source's lines with front matter and `%%{…}%%` directives blanked and `%%` comments
        /// cut off, so every line keeps its number. Sets `title` from the front matter.
        std::vector<std::string> clean_lines(
            std::string_view source, std::optional<std::string>& title)
        {
            if (source.starts_with("\xEF\xBB\xBF")) {
                source.remove_prefix(3); // a byte order mark
            }
            std::vector<std::string> lines = split_lines(normalize_line_breaks(source));
            std::size_t first = 0;
            while (first < lines.size() && js_trim(lines[first]).empty()) {
                ++first;
            }
            if (first < lines.size() && trim_end(lines[first]) == "---") {
                for (std::size_t i = first + 1; i < lines.size(); ++i) {
                    const bool end = trim_end(lines[i]) == "---";
                    // Only the top level's `title:` is the diagram's; `config:` holds the rest.
                    if (!end && lines[i].starts_with("title:")) {
                        std::string_view value = js_trim(std::string_view(lines[i]).substr(6));
                        if (value.size() >= 2 && (value.front() == '"' || value.front() == '\'')
                            && value.back() == value.front()) {
                            value = value.substr(1, value.size() - 2);
                        }
                        if (!value.empty()) {
                            title = std::string(value);
                        }
                    }
                    if (end) {
                        for (std::size_t k = first; k <= i; ++k) {
                            lines[k].clear();
                        }
                        break;
                    }
                }
            }
            bool directive = false;
            for (auto& line : lines) {
                std::string out;
                std::size_t i = 0;
                while (i < line.size()) {
                    if (directive) {
                        auto end = line.find("}%%", i);
                        if (end == std::string::npos) {
                            break;
                        }
                        directive = false;
                        i = end + 3;
                        continue;
                    }
                    auto pct = line.find("%%", i);
                    if (pct == std::string::npos) {
                        out.append(line, i, std::string::npos);
                        break;
                    }
                    out.append(line, i, pct - i);
                    if (line.compare(pct, 3, "%%{") == 0) {
                        directive = true;
                        i = pct + 3;
                        continue;
                    }
                    break; // a comment runs to the end of the line
                }
                line = std::move(out);
            }
            return lines;
        }

        /// Reads the lines a diagram type shares: `accTitle`, `accDescr` (one line or a `{ … }`
        /// block) and, for the types whose grammar has it, `title`. Returns how many lines it took
        /// (0: none).
        std::size_t shared_statement(const std::vector<SourceLine>& lines, std::size_t i, Doc& doc,
            ModelBuilder& b, bool title_line)
        {
            std::string_view t = lines[i].text;
            if (t.starts_with("accTitle") || t.starts_with("accDescr")) {
                std::string_view rest = js_trim(t.substr(8));
                if (rest.starts_with(':') || rest.starts_with('{')) {
                    std::size_t used = 1;
                    if (rest.starts_with('{') && rest.find('}') == std::string_view::npos) {
                        while (i + used < lines.size()
                            && lines[i + used - 1].text.find('}') == std::string::npos) {
                            ++used;
                        }
                    }
                    b.drop("Accessibility titles and descriptions are not imported", lines[i].line,
                        "mermaid:accessibility");
                    return used;
                }
            }
            if (title_line
                && (t.starts_with("title ") || t.starts_with("title:")
                    || t.starts_with("title\t"))) {
                std::string_view rest = js_trim(t.substr(5));
                if (rest.starts_with(':')) {
                    rest = js_trim(rest.substr(1));
                }
                if (!rest.empty()) {
                    doc.title = label_text(rest);
                }
                return 1;
            }
            return 0;
        }

    } // namespace

    std::optional<std::string> header_type(std::string_view source)
    {
        // As clean_lines reads the start of a file, without copying the rest: only the first
        // statement matters.
        if (source.starts_with("\xEF\xBB\xBF")) {
            source.remove_prefix(3);
        }
        bool front_matter = false, seen = false, directive = false;
        for (std::size_t start = 0; start <= source.size();) {
            std::size_t end = source.find_first_of("\r\n", start);
            if (end == std::string_view::npos) {
                end = source.size();
            }
            std::string_view line = source.substr(start, end - start);
            start = end + 1;
            if (front_matter) {
                if (trim_end(line) == "---") {
                    front_matter = false;
                }
                continue;
            }
            // Front matter only where clean_lines reads it: on the first line that is not blank.
            if (!seen && trim_end(line) == "---") {
                seen = front_matter = true;
                continue;
            }
            if (!js_trim(line).empty()) {
                seen = true;
            }
            // Cut directives and comments.
            std::string text;
            for (std::size_t i = 0; i < line.size();) {
                if (directive) {
                    const std::size_t close = line.find("}%%", i);
                    if (close == std::string_view::npos) {
                        break;
                    }
                    directive = false;
                    i = close + 3;
                    continue;
                }
                const std::size_t pct = line.find("%%", i);
                text.append(line.substr(
                    i, pct == std::string_view::npos ? std::string_view::npos : pct - i));
                if (pct == std::string_view::npos) {
                    break;
                }
                if (line.substr(pct, 3) != "%%{") {
                    break;
                }
                directive = true;
                i = pct + 3;
            }
            const std::string_view t = js_trim(text);
            if (t.empty()) {
                continue;
            }
            const TypeWord* type = find_type(first_word(t));
            if (!type) {
                return std::nullopt;
            }
            return std::string(type->word);
        }
        return std::nullopt;
    }

    std::string label_text(std::string_view text)
    {
        std::string_view t = js_trim(text);
        if (t.size() >= 2
            && ((t.front() == '"' && t.back() == '"') || (t.front() == '`' && t.back() == '`'))) {
            t = js_trim(t.substr(1, t.size() - 2));
        }
        if (t.size() >= 2 && t.front() == '`' && t.back() == '`') {
            t = js_trim(t.substr(1, t.size() - 2)); // "`…`"
        }
        return plain_text(t);
    }

    std::optional<Direction> direction_of(std::string_view word)
    {
        if (word == "TB" || word == "TD") {
            return Direction::Down;
        }
        if (word == "BT") {
            return Direction::Up;
        }
        if (word == "LR") {
            return Direction::Right;
        }
        if (word == "RL") {
            return Direction::Left;
        }
        return std::nullopt;
    }

    bool Reader::styling(const SourceLine& line, std::string_view type)
    {
        static constexpr std::array<std::string_view, 9> kWords { "classDef", "class", "cssClass",
            "style", "linkStyle", "click", "callback", "link", "links" };
        std::string_view word = first_word(line.text);
        if (std::find(kWords.begin(), kWords.end(), word) == kWords.end()) {
            return false;
        }
        // The readers ask once their own statements did not read the line (`class` declares a class
        // in a class diagram). A word alone on its line is not a statement.
        if (word.size() == line.text.size() || !is_ascii_space(line.text[word.size()])) {
            return false;
        }
        b.drop("Styling and interaction are not imported: " + std::string(word), line.line,
            std::string(type) + ":" + std::string(word));
        return true;
    }

} // namespace mermaid

ImportResult import_mermaid(std::string_view source)
{
    using namespace mermaid;
    ModelBuilder b;
    Doc doc;
    std::vector<std::string> lines = clean_lines(source, doc.title);
    const TypeWord* type = nullptr;
    std::size_t i = 0;
    for (; i < lines.size(); ++i) {
        std::string_view t = js_trim(lines[i]);
        if (t.empty()) {
            continue;
        }
        type = find_type(first_word(t));
        if (type) {
            doc.type = std::string(type->word);
            doc.header_rest = std::string(js_trim(t.substr(type->word.size())));
            doc.header_line = static_cast<int>(i) + 1;
        }
        break;
    }
    if (!type) {
        if (i < lines.size()) {
            b.drop("Not a Mermaid diagram: " + std::string(js_trim(lines[i])),
                static_cast<int>(i) + 1, "mermaid:header");
        }
        b.drop("No Mermaid diagram header (flowchart, sequenceDiagram, classDiagram, …); nothing "
               "imported");
        return b.result();
    }
    if (type->type == Type::Unsupported) {
        b.drop("Mermaid " + doc.type + " diagrams are not supported; nothing imported",
            doc.header_line, "mermaid:" + doc.type);
        return b.result();
    }
    const bool title_line = type->type == Type::Sequence || type->type == Type::Class
        || type->type == Type::State || type->type == Type::Er || type->type == Type::Requirement;
    std::vector<SourceLine> body;
    std::vector<std::size_t> indents;
    for (std::size_t k = i + 1; k < lines.size(); ++k) {
        std::string_view t = js_trim(lines[k]);
        if (t.empty()) {
            continue;
        }
        body.push_back({ std::string(t), static_cast<int>(k) + 1 });
        indents.push_back(static_cast<std::size_t>(t.data() - lines[k].data()));
    }
    for (std::size_t k = 0; k < body.size(); ++k) {
        if (std::size_t used = shared_statement(body, k, doc, b, title_line)) {
            k += used - 1;
            continue;
        }
        doc.lines.push_back(std::move(body[k]));
        doc.indents.push_back(indents[k]);
    }
    Reader reader { .doc = doc, .b = b };
    switch (type->type) {
    case Type::Flowchart:
        reader.read_flowchart();
        break;
    case Type::Sequence:
        reader.read_sequence();
        break;
    case Type::Class:
        reader.read_class();
        break;
    case Type::State:
        reader.read_state();
        break;
    case Type::Er:
        reader.read_er();
        break;
    case Type::C4:
        reader.read_c4();
        break;
    case Type::Mindmap:
        reader.read_mindmap();
        break;
    case Type::Requirement:
        reader.read_requirement();
        break;
    case Type::Architecture:
        reader.read_architecture();
        break;
    case Type::Unsupported:
        break;
    }
    return b.result();
}

} // namespace dd::io
