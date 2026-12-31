// Port of packages/dsl/src/lower.ts: the syntax tree lowered into model operations. The Lowering
// class is in lowering.hpp, its phases in lower_*.cpp; here are its run and helpers, the libraries
// a text uses, and the text helpers the language shares.

#include "lowering.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/color.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/library/builtin.hpp"

namespace dd::dsl {

// ── Text helpers ─────────────────────────────────────────────────────────────────────────────

namespace {

    /// Whether the line has only spaces and tabs.
    bool is_blank(std::string_view line)
    {
        return line.find_first_not_of(" \t") == std::string_view::npos;
    }

    /// Escapes resolved, appended to `out`: `\n` a newline, `\x` → `x`.
    void append_unescaped(std::string_view inner, std::string& out)
    {
        for (std::size_t i = 0; i < inner.size(); ++i) {
            // `.` in /\\(.)/ does not match a newline, so a backslash before one is kept.
            if (inner[i] == '\\' && i + 1 < inner.size() && inner[i + 1] != '\n'
                && inner[i + 1] != '\r') {
                ++i;
                out.push_back(inner[i] == 'n' ? '\n' : inner[i]);
            } else {
                out.push_back(inner[i]);
            }
        }
    }

    /// The text of a block string's inside: a blank first line (the rest of the line `"""` opens)
    /// and a blank last line (the one `"""` closes) dropped, the indentation the other non-blank
    /// lines share removed, blank lines emptied and `\r\n` read as `\n`.
    std::string block_text(std::string_view inner)
    {
        std::vector<std::string_view> lines;
        lines.reserve(static_cast<std::size_t>(std::ranges::count(inner, '\n')) + 1);
        for (std::size_t start = 0;;) {
            std::size_t nl = inner.find('\n', start);
            std::string_view line = inner.substr(
                start, nl == std::string_view::npos ? std::string_view::npos : nl - start);
            if (line.ends_with('\r')) {
                line.remove_suffix(1);
            }
            lines.push_back(line);
            if (nl == std::string_view::npos) {
                break;
            }
            start = nl + 1;
        }
        std::span<const std::string_view> kept(lines);
        if (kept.size() > 1 && is_blank(kept.front())) {
            kept = kept.subspan(1);
        }
        if (kept.size() > 1 && is_blank(kept.back())) {
            kept = kept.first(kept.size() - 1);
        }
        std::size_t common = std::string_view::npos;
        for (auto line : kept) {
            if (!is_blank(line)) {
                common = std::min(common, line.find_first_not_of(" \t"));
            }
        }
        // Escapes are resolved per line, after the indentation is gone: a backslash before a line
        // break is kept, as in a one-line string.
        std::string out;
        out.reserve(inner.size());
        for (std::size_t i = 0; i < kept.size(); ++i) {
            if (i) {
                out.push_back('\n');
            }
            if (!is_blank(kept[i])) {
                append_unescaped(kept[i].substr(common), out);
            }
        }
        return out;
    }

} // namespace

std::string unquote(std::string_view literal)
{
    if (literal.size() >= 2 * kBlockQuote.size() && literal.starts_with(kBlockQuote)
        && literal.ends_with(kBlockQuote)) {
        return block_text(
            literal.substr(kBlockQuote.size(), literal.size() - 2 * kBlockQuote.size()));
    }
    std::string_view inner = literal.size() >= 2 ? literal.substr(1, literal.size() - 2) : literal;
    std::string out;
    out.reserve(inner.size());
    append_unescaped(inner, out);
    return out;
}

std::string quote_lines(std::string_view text, std::string_view indent)
{
    if (text.find('\n') == std::string_view::npos
        || text.find(kBlockQuote) != std::string_view::npos
        || text.find('\r') != std::string_view::npos) {
        return quote(text);
    }
    std::string out(kBlockQuote);
    out.reserve(text.size() + 2 * kBlockQuote.size()
        + (static_cast<std::size_t>(std::ranges::count(text, '\n')) + 2) * (indent.size() + 3));
    bool flush_left
        = false; // a line without leading blanks, so the shared indentation is the block's
    for (std::size_t start = 0;;) {
        std::size_t nl = text.find('\n', start);
        std::string_view line = text.substr(
            start, nl == std::string_view::npos ? std::string_view::npos : nl - start);
        out.push_back('\n');
        if (!line.empty()) {
            // Blank-only lines read back empty, so they cannot be written in a block.
            if (is_blank(line)) {
                return quote(text);
            }
            flush_left = flush_left || (line[0] != ' ' && line[0] != '\t');
            out.append(indent).append("  ");
            for (char c : line) {
                if (c == '\\') {
                    out.push_back('\\');
                }
                out.push_back(c);
            }
        }
        if (nl == std::string_view::npos) {
            break;
        }
        start = nl + 1;
    }
    if (!flush_left) {
        return quote(text);
    }
    out.push_back('\n');
    out.append(indent).append(kBlockQuote);
    return out;
}

std::string quote(std::string_view text)
{
    std::string out = "\"";
    for (char c : text) {
        if (c == '\\') {
            out += "\\\\";
        } else if (c == '"') {
            out += "\\\"";
        } else if (c == '\n') {
            out += "\\n";
        } else {
            out.push_back(c);
        }
    }
    out.push_back('"');
    return out;
}

Style parse_style_text(std::string_view text)
{
    Style style;
    std::size_t start = 0;
    while (start <= text.size()) {
        auto end = text.find(';', start);
        if (end == std::string_view::npos) {
            end = text.size();
        }
        auto part = text.substr(start, end - start);
        if (!part.empty()) {
            auto eq = part.find('=');
            if (eq == std::string_view::npos) {
                style.set(std::string(part), "");
            } else {
                style.set(std::string(part.substr(0, eq)),
                    lowering::style_truth(std::string(part.substr(eq + 1))));
            }
        }
        start = end + 1;
    }
    return style;
}

std::string print_style_text(const Style& style)
{
    std::string out;
    bool first = true;
    for (const auto& [k, v] : style) {
        if (!first) {
            out.push_back(';');
        }
        first = false;
        out += v.empty() ? k : k + "=" + v;
    }
    return out;
}

namespace {

    /// Whether `v` is a number as the language writes one: `12`, `-0.5`.
    bool is_number(std::string_view v)
    {
        std::size_t i = !v.empty() && v[0] == '-' ? 1 : 0;
        std::size_t digits = 0;
        while (i < v.size() && v[i] >= '0' && v[i] <= '9') {
            ++i, ++digits;
        }
        if (digits == 0) {
            return false;
        }
        if (i == v.size()) {
            return true;
        }
        if (v[i] != '.' || i + 1 == v.size()) {
            return false;
        }
        ++i;
        while (i < v.size() && v[i] >= '0' && v[i] <= '9') {
            ++i;
        }
        return i == v.size();
    }

    /// A number written another way (`1e2`, `.5`: from a model made without a text) as the language
    /// writes it, without an exponent; none when `value` is no number.
    std::optional<std::string> number_written(std::string_view value)
    {
        if (trim(value).empty()) {
            return std::nullopt;
        }
        std::string written = plain_number(js_to_number(value));
        return is_number(written) ? std::optional(std::move(written)) : std::nullopt;
    }

    /// `value` (`0,10`) as the language writes it, `0, 10`; none when a part of it is no number.
    std::optional<std::string> number_list(std::string_view value)
    {
        std::string out;
        for (;;) {
            const std::size_t comma = value.find(',');
            const std::string_view part = trim(value.substr(0, comma));
            if (is_number(part)) {
                out += part;
            } else {
                const auto number = number_written(part);
                if (!number) {
                    return std::nullopt;
                }
                out += *number;
            }
            if (comma == std::string_view::npos) {
                return out;
            }
            out += ", ";
            value.remove_prefix(comma + 1);
        }
    }

} // namespace

std::string print_style_entry(std::string_view key, std::string_view value)
{
    std::string out(key);
    out += ' ';
    if (boolean_style_key(key) && (value == "1" || value == "0")) {
        out += value == "1" ? "true" : "false";
    } else if (color_style_key(key) && named_color(written_color(trim(value)))) {
        // A colour name, written in lower case and without a `#` before it.
        out += written_color(trim(value));
    } else if (auto numbers = is_number_list_key(key) ? number_list(value) : std::nullopt) {
        out += *numbers;
    } else if (auto number = numeric_style_key(key) && !boolean_style_key(key) && !is_number(value)
            ? number_written(value)
            : std::nullopt) {
        out += *number;
    } else {
        out += print_style_value(value);
    }
    return out;
}

std::string print_style_entries(const Style& style)
{
    std::string out;
    for (const auto& [k, v] : style) {
        if (!out.empty()) {
            out += ' ';
        }
        out += print_style_entry(k, v);
    }
    return out;
}

std::string print_style_value(std::string_view value)
{
    auto word = [](std::string_view v) {
        if (v.empty()
            || !((v[0] >= 'a' && v[0] <= 'z') || (v[0] >= 'A' && v[0] <= 'Z') || v[0] == '_')) {
            return false;
        }
        return std::all_of(v.begin(), v.end(), [](char c) {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
                || c == '_';
        });
    };
    return word(value) || is_number(value) ? std::string(value) : quote(value);
}

std::string relationship_id(const Endpoint& source, const Endpoint& target, int index)
{
    // A line on a line names the line: `note->enrol`.
    auto end = [](const Endpoint& e) -> const std::string& {
        return e.relationship ? *e.relationship : e.element;
    };
    std::string base = end(source) + "->" + end(target);
    return index == 1 ? base : base + "#" + std::to_string(index);
}

namespace lowering {

    namespace {

        /// Whether `c` is an ASCII letter, a digit or `_`.
        bool is_word_char(char c)
        {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
                || c == '_';
        }
        /// Whether `c` is an ASCII letter or a digit.
        bool is_alnum(char c) { return is_word_char(c) && c != '_'; }

        /// Whether `name` matches ``/^(@[a-z0-9][\w.-]*\/)?[a-z0-9][\w.-]*$/i``.
        bool is_library_name(std::string_view name)
        {
            auto segment = [](std::string_view s) {
                if (s.empty() || !is_alnum(s.front())) {
                    return false;
                }
                return std::all_of(s.begin() + 1, s.end(),
                    [](char c) { return is_word_char(c) || c == '.' || c == '-'; });
            };
            if (!name.empty() && name.front() == '@') {
                auto slash = name.find('/');
                if (slash == std::string_view::npos) {
                    return false;
                }
                return segment(name.substr(1, slash - 1)) && segment(name.substr(slash + 1));
            }
            return segment(name);
        }

    } // namespace

    std::optional<std::string_view> style_key_synonym(std::string_view key)
    {
        static constexpr std::pair<std::string_view, std::string_view> kSynonyms[] = {
            { "color", "fontColor (text) or fill" },
            { "colour", "fontColor (text) or fill" },
            { "textColor", "fontColor" },
            { "textColour", "fontColor" },
            { "fontColour", "fontColor" },
            { "background", "fill" },
            { "backgroundColor", "fill" },
            { "backgroundColour", "fill" },
            { "bg", "fill" },
            { "border", "stroke" },
            { "borderColor", "stroke" },
            { "borderColour", "stroke" },
            { "lineColor", "stroke" },
            { "lineColour", "stroke" },
            { "borderWidth", "strokeWidth" },
            { "lineWidth", "strokeWidth" },
            { "weight", "fontStyle (1 is bold) or bold" },
            { "fontWeight", "bold" },
            // The manifest's word for a kind that draws its label; a document hides the kind's
            // text with kindText.
            { "kindLabel", "kindText" },
        };
        for (const auto& [from, to] : kSynonyms) {
            if (ascii_iequals(from, key)) {
                return to;
            }
        }
        return std::nullopt;
    }

    /// Lowers the whole tree. Names may be used before they are declared, so each kind of thing is
    /// lowered once what it refers to is known: libraries and imports, themes and kinds, elements,
    /// groups, lines, scenarios, and views last.
    ParseResult Lowering::run()
    {
        const Node& top = result_.tree.root;
        // The libraries first, in the order they are written, then the files, whose libraries
        // join them.
        for (const auto& child : top.children) {
            if (child.type == NodeType::UseDecl) {
                use_decl(child);
            } else if (child.type == NodeType::ImportDecl && imports_library(child)) {
                library_import(child);
            }
        }
        // Before anything reads the model: an imported file's libraries count as this file's,
        // and its elements are there for the references to them.
        for (const Node* decl : top.all(NodeType::ImportDecl)) {
            if (!imports_library(*decl)) {
                import_decl(*decl);
            }
        }
        syntax_errors(); // after the libraries: a hint knows a library's alias (`uml : class`)
        dotted_library_names(top);
        // The host's options for these libraries, before anything reads a manifest.
        if (options_for_ && model().libraries && !model().libraries->empty()) {
            if (auto given = options_for_(*model().libraries)) {
                // The file and its reader are the text's, whatever its libraries give.
                given->file = std::move(options_.file);
                given->imports = std::move(options_.imports);
                given->import_cache = std::move(options_.import_cache);
                given->keep_imports = std::move(options_.keep_imports);
                given->keep_operations = options_.keep_operations;
                options_ = std::move(*given);
                result_.options = options_;
            }
        }
        // Known before any declaration is lowered: items with only `prop` clauses are recorded for
        // resolve_facts only when a prop could be a fact.
        props_may_be_facts_ = known_libraries_declare_facts();
        for (const Node* def : top.all(NodeType::ThemeDef)) {
            theme_def(*def);
        }
        theme_cycles();
        for (const Node* def : top.all(NodeType::KindDef)) {
            kind_def(*def);
        }
        kind_bases();
        for (const auto& child : top.children) {
            switch (child.type) {
            case NodeType::UseDecl:
            case NodeType::ImportDecl:
            case NodeType::ThemeDecl:
            case NodeType::ThemeDef:
            case NodeType::KindDef:
            case NodeType::StyleBlock:
            case NodeType::ModelBlock:
            case NodeType::ViewBlock:
                result_.source_map.statements.push_back(span(child));
                break;
            default:
                break;
            }
            if (child.type == NodeType::ThemeDecl) {
                theme_decl(child);
            }
            if (child.type == NodeType::StyleBlock) {
                style_block(child);
            }
        }
        for (const Node* block : top.all(NodeType::ModelBlock)) {
            model_head(*block);
            const Node* body = block->child(NodeType::ModelBody);
            if (!body) {
                continue;
            }
            if (!result_.source_map.model) {
                result_.source_map.model = span(*body);
            }
            model_body(*body);
        }
        // A line's name is known before any line is lowered, so an end or an `on` may name a line
        // declared after it.
        // Views into the source, sorted once: no allocation per name, as most files name none.
        for (const auto& p : pending_) {
            if (const Node* name = p.node->child(NodeType::Name)) {
                line_names_.push_back(text(*name));
            }
        }
        std::sort(line_names_.begin(), line_names_.end());
        line_names_.erase(std::unique(line_names_.begin(), line_names_.end()), line_names_.end());
        for (const auto& in : pending_in_) {
            resolve_in(in);
        }
        check_owned_kinds();
        lower_lines();
        check_bpmn_lines_on_lines();
        check_uml_interface_lines();
        check_written_names();
        // After the lines, which an `on` may name; nothing before reads what an element is on.
        for (const auto& on : pending_on_) {
            resolve_on(on);
        }
        report_retired_notes(); // with what each is on resolved
        for (const auto& cut : pending_cut_short_) {
            resolve_cut_short(cut); // after the lines add theirs
        }
        for (const auto& s : scenarios_) {
            scenario(*s.node, s.scope);
        }
        resolve_facts();
        resolve_bpmn_props();
        // Reported once every name is known, so that the hint's alias is one the document has free.
        for (const auto& [at, kind] : unknown_kinds_) {
            report(Severity::Warning, at, unknown_kind(kind));
        }
        check_names_are_not_kinds(kinds_in_use());
        check_selector_kinds(kinds_in_use());
        check_tag_blocks();
        for (const Node* view : top.all(NodeType::ViewBlock)) {
            view_block(*view);
        }
        check_closed_definitions();
        check_lines_into_loops();
        std::stable_sort(result_.diagnostics.begin(), result_.diagnostics.end(),
            [](const Diagnostic& a, const Diagnostic& b) { return a.span.from < b.span.from; });
        result_.options.keep_imports.reset(); // only the parse it was given to keeps files
        return std::move(result_);
    }

    /// Adds a diagnostic, with the line and column of its start: the column counts UTF-16 units, as
    /// editors do.
    void Lowering::report(Severity severity, Span at, std::string message)
    {
        auto it = std::upper_bound(line_starts_.begin(), line_starts_.end(), at.from);
        std::size_t line = static_cast<std::size_t>(it - line_starts_.begin()) - 1;
        std::uint32_t start = line_starts_[line];
        Diagnostic d;
        d.span = { at.from, std::max(at.to, at.from) };
        d.severity = severity;
        d.message = std::move(message);
        d.line = static_cast<int>(line + 1);
        d.column = static_cast<int>(utf16_length(src_.substr(start, at.from - start))) + 1;
        result_.diagnostics.push_back(std::move(d));
    }

    /// Adds something to the model through the same operation an edit uses, or reports why it
    /// cannot.
    bool Lowering::apply(Operation op, Span at)
    {
        if (auto applied = apply_in_place(model(), op); !applied) {
            report(Severity::Error, at, applied.error().message);
            return false;
        }
        if (options_.keep_operations) {
            result_.operations.push_back(std::move(op));
        }
        return true;
    }

    bool Lowering::imports_library(const Node& node) const
    {
        const Node* spec = node.child(NodeType::String);
        return spec && !names_file(unquote(text(*spec)));
    }

    void Lowering::use_decl(const Node& node)
    {
        const Node* word = node.first_child();
        const Node* spec = node.child(NodeType::String);
        if (!word || !spec) {
            return; // a syntax error says what is missing
        }
        const std::string written = unquote(text(*spec));
        // `use` never read a file: `import` does, so that is the line to write.
        if (names_file(written)) {
            report(Severity::Error, span(*word),
                "A file is imported: write import " + std::string(text(*spec)));
            return;
        }
        // The line to write instead, as the printer writes it: a built-in library without a
        // range, as the apps write it now (convert every file of a model together, or two
        // ranges of one library warn).
        auto [name, range] = parse_library_spec(written);
        if (name.empty()) {
            report(Severity::Error, span(*word),
                "Libraries are imported now: write import and the library's name");
            return;
        }
        if (is_library_name(name)) {
            const Node* alias = node.child(NodeType::Name);
            const LibraryUse instead { name, library::is_builtin_library(name) ? "*" : range,
                alias ? std::string(text(*alias)) : default_library_alias(name) };
            report(Severity::Error, span(*word),
                "Libraries are imported now: write " + print_use(instead));
        } else {
            report(Severity::Error, span(*word),
                "Libraries are imported now: write import instead of use");
        }
        // Still read, so the kinds it names do not report errors of their own.
        library_import(node);
    }

    std::string Lowering::unimported_alias(std::string_view alias)
    {
        std::string message = "No library is imported as \"" + std::string(alias) + "\"; write ";
        for (const library::BuiltinLibraryInfo& b : library::builtin_libraries()) {
            if (library::preferred_library_alias(b.name) == alias
                || default_library_alias(b.name) == alias) {
                return message + print_use({ std::string(b.name), "*", std::string(alias) });
            }
        }
        return message + "import \"…\" as " + std::string(alias);
    }

    void Lowering::library_import(const Node& node)
    {
        const Node* spec = node.child(NodeType::String);
        if (!spec) {
            return;
        }
        auto [name, range] = parse_library_spec(unquote(text(*spec)));
        if (name.empty()) {
            report(Severity::Error, span(*spec),
                "An import names a library or a file, such as \"uml\" or \"people.draw\"");
            return;
        }
        if (!is_library_name(name)) {
            report(Severity::Error, span(*spec),
                "\"" + name
                    + "\" is not a library name; a file's path ends in .draw, such as "
                      "\"people.draw\"");
            return;
        }
        const Node* alias_node = node.child(NodeType::Name);
        std::string alias
            = alias_node ? std::string(text(*alias_node)) : default_library_alias(name);
        // A selector reads these words as keywords, so no rule could name the library's kinds.
        if (alias == kRelationshipBase || alias == kTagKeyword) {
            report(Severity::Error, span(alias_node ? *alias_node : *spec),
                "\"" + alias
                    + "\" is a keyword in a selector, so no rule could name the library's kinds: "
                    + (alias_node ? "give it another alias" : "add `as` and another alias"));
            return;
        }
        if (result_.source_map.libraries.count(alias)) {
            report(Severity::Error, span(alias_node ? *alias_node : *spec),
                "Library alias \"" + alias + "\" is already used");
            return;
        }
        result_.source_map.libraries[alias] = span(node);
        if (!model().libraries) {
            model().libraries.emplace();
        }
        model().libraries->push_back({ name, range, alias });
    }

    /// Every kind an element or a line has, worked out once.
    const NameSet& Lowering::kinds_in_use()
    {
        if (!kinds_in_use_) {
            kinds_in_use_ = result_.model.kinds_in_use();
        }
        return *kinds_in_use_;
    }

    /// What is asked about the model most, worked out again once elements were added.
    const Lowering::ModelIndex& Lowering::index()
    {
        const auto& elements = result_.model.elements;
        if (index_.for_size != elements.size()) {
            index_.parents.clear();
            index_.kinds.clear();
            for (const auto& e : elements) {
                // A port sits on its owner's edge: it does not give a view of the owner anything to
                // show.
                if (e.parent && !is_port(e.kind)) {
                    index_.parents.insert(*e.parent);
                }
                index_.kinds.insert(e.kind);
            }
            index_.for_size = elements.size();
        }
        return index_;
    }

} // namespace lowering

namespace {

    /// `b person` or `b flow.task`, a fact clause at `clause_at` on a line of its own whose value
    /// is a kind (ids never are): the error for a declaration missing its `=`, or nothing. `note`
    /// follows it.
    std::optional<std::string> missing_equals_message(std::string_view source, const Model& model,
        Span clause_at, const NameSet* in_use, std::string_view note)
    {
        const std::size_t from = std::min<std::size_t>(clause_at.from, source.size());
        const std::string_view clause
            = source.substr(from, std::min<std::size_t>(clause_at.to, source.size()) - from);
        const std::size_t gap = clause.find_first_of(" \t");
        if (gap == std::string_view::npos) {
            return std::nullopt;
        }
        const std::string_view name = clause.substr(0, gap);
        std::string_view value = clause.substr(gap);
        value.remove_prefix(std::min(value.find_first_not_of(" \t"), value.size()));
        if (value.empty() || value.front() == '"') {
            return std::nullopt;
        }
        // Ids are never kind names, so a kind cannot be a fact's value here.
        const std::size_t dot = value.find(':');
        const bool kind = (in_use ? model.is_kind_name(value, *in_use) : model.is_kind_name(value))
            || (dot != std::string_view::npos && model.libraries
                && std::ranges::any_of(*model.libraries,
                    [&](const LibraryUse& use) { return use.alias == value.substr(0, dot); }));
        if (!kind) {
            return std::nullopt;
        }
        return "A declaration starts with its name, at the indentation of the declaration above: "
            + std::string(name) + " = " + std::string(value) + " \"…\"" + std::string(note);
    }

} // namespace

std::pair<Severity, std::string> fact_problem_message(std::string_view source,
    const ParseResult& parsed, Span at, const library::FactProblem& problem, const NameSet* in_use)
{
    const Severity severity = problem.error ? Severity::Error : Severity::Warning;
    if (problem.value || !problem.statement) {
        return std::pair { severity, problem.message };
    }
    if (!starts_its_line(source, parsed.tree.comments, at.from)) {
        return std::pair { severity, problem.message };
    }
    // The line is indented under the declaration's first line: when the two mix tabs and spaces,
    // say how a tab counts.
    std::string note;
    if (problem.relationship) {
        if (auto r = parsed.source_map.relationships.find(problem.owner);
            r != parsed.source_map.relationships.end()) {
            note = lowering::tab_note(source, at.from, r->second.decl.from);
        }
    } else if (auto e = parsed.source_map.elements.find(problem.owner);
        e != parsed.source_map.elements.end()) {
        note = lowering::tab_note(source, at.from, e->second.decl.from);
    }
    if (auto message = missing_equals_message(source, parsed.model, at, in_use, note)) {
        return std::pair { Severity::Error, *message };
    }
    return std::pair { severity,
        problem.message
            + "; this line is indented under the declaration, so it is its clause: a statement of "
              "its own "
              "starts with its name, at the declaration's indentation: name = kind \"…\""
            + note };
}

std::optional<Span> fact_clause_span(const ParseResult& parsed, std::string_view owner,
    bool relationship, std::size_t fact, std::optional<std::size_t> value)
{
    const std::vector<ClauseSource>* clauses = nullptr;
    const Facts* facts = nullptr;
    const std::string id(owner);
    if (relationship) {
        auto it = parsed.source_map.relationships.find(id);
        const Relationship* r = parsed.model.relationships.find(id);
        if (it == parsed.source_map.relationships.end() || !r) {
            return std::nullopt;
        }
        clauses = &it->second.clauses;
        facts = &r->facts;
    } else {
        auto it = parsed.source_map.elements.find(id);
        const Element* e = parsed.model.elements.find(id);
        if (it == parsed.source_map.elements.end() || !e) {
            return std::nullopt;
        }
        clauses = &it->second.clauses;
        facts = &e->facts;
    }
    if (fact >= facts->size()) {
        return std::nullopt;
    }
    const std::string& name = (*facts)[fact].name;
    std::size_t wanted = value.value_or(0);
    for (const auto& clause : *clauses) {
        if (clause.kind != ClauseSource::Kind::Fact || clause.key != name) {
            continue;
        }
        if (wanted-- == 0) {
            return clause.span;
        }
    }
    return std::nullopt;
}

std::optional<Declared> declared_at(const SourceMap& map, std::size_t at)
{
    // The shortest declaration round `at`.
    auto innermost = [at](const auto& entries) -> const std::string* {
        const std::string* best = nullptr;
        std::uint32_t length = 0;
        for (const auto& [id, entry] : entries) {
            const Span& decl = entry.decl;
            if (decl.from <= at && at <= decl.to && (!best || decl.to - decl.from < length)) {
                best = &id;
                length = decl.to - decl.from;
            }
        }
        return best;
    };
    if (const auto* id = innermost(map.relationships)) {
        return Declared { Declared::What::Relationship, *id };
    }
    if (const auto* id = innermost(map.elements)) {
        return Declared { Declared::What::Element, *id };
    }
    if (const auto* id = innermost(map.views)) {
        return Declared { Declared::What::View, *id };
    }
    return std::nullopt;
}

std::optional<Span> reference_span(const ParseResult& parsed, const library::UnknownReference& u)
{
    const SourceMap& map = parsed.source_map;
    if (!u.declared_kind.empty()) { // a `kind` declaration: at its base or its shape
        const auto& kinds = parsed.model.kinds;
        for (std::size_t i = 0; i < kinds.size() && i < map.kinds.size(); ++i) {
            if (kinds[i].name == u.declared_kind) {
                if (kinds[i].imported_from) {
                    return std::nullopt; // written in another file
                }
                const KindSource& src = map.kinds[i];
                return (u.kind ? src.base : src.shape).value_or(src.name);
            }
        }
        return std::nullopt;
    }
    // A repeated `shape` is the last one written, as lowering keeps it.
    if (u.style_rule) { // the kind its selector names, or its `shape` entry
        const StyleSource* block = map.style(u.theme, *u.style_rule);
        if (!block || block->decl == Span { }) {
            return std::nullopt; // none, or written in another file
        }
        if (u.kind) {
            return block->kind.value_or(block->selector);
        }
        for (const auto& entry : std::views::reverse(block->entries)) {
            if (entry.key == "shape") {
                return entry.span;
            }
        }
        return block->decl;
    }
    if (u.relationship) { // the arrow, which holds the kind
        auto r = map.relationships.find(u.element);
        return r == map.relationships.end() ? std::nullopt : std::optional<Span>(r->second.arrow);
    }
    auto e = map.elements.find(u.element);
    if (e == map.elements.end()) {
        return std::nullopt;
    }
    if (u.kind) {
        return e->second.kind;
    }
    for (const auto& clause : std::views::reverse(e->second.clauses)) {
        if (clause.kind == ClauseSource::Kind::Shape) {
            return clause.span;
        }
    }
    return e->second.decl;
}

bool reported_by_parse(const ParseResult& parsed, const library::UnknownReference& u)
{
    if (!u.kind || u.relationship || u.style_rule) {
        return false;
    }
    const std::optional<Span> at = reference_span(parsed, u);
    if (!at) {
        return false;
    }
    // Sorted by position: only the diagnostics that start where `u` is written.
    const auto& all = parsed.diagnostics;
    auto it = std::ranges::lower_bound(
        all, at->from, { }, [](const Diagnostic& d) { return d.span.from; });
    std::optional<std::string> message; // only once a diagnostic starts there
    for (; it != all.end() && it->span.from == at->from; ++it) {
        if (it->span != *at) {
            continue;
        }
        if (!message) {
            message = u.message();
        }
        if (it->message == *message) {
            return true;
        }
    }
    return false;
}

ParseResult parse(std::string_view source) { return lowering::Lowering(source, { }).run(); }
ParseResult parse(std::string_view source, const ParseOptions& options)
{
    return lowering::Lowering(source, options).run();
}

ParseResult parse(
    std::string_view source, const OptionsForUses& options_for, const ParseOptions& base)
{
    lowering::Lowering lowering(source, base);
    lowering.ask_options(options_for);
    return lowering.run();
}

} // namespace dd::dsl
