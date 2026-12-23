// Mermaid class, state and C4 diagrams, read by the PlantUML importer's parsers: Mermaid writes
// these much as PlantUML does (`A <|-- B`, `[*] --> Idle`, `Person(user, "User")`), so the few
// spellings that differ are rewritten line by line and the rest is PlantUML's reading, which gives
// the same kinds, members and lines a PlantUML file would.

#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "diadraw/base/js_regex.hpp"
#include "diadraw/base/text.hpp"
#include "mermaid.hpp"

namespace dd::io::mermaid {

using js::Regex;

namespace {

    /// `Foo~T~` as `Foo<T>`, as Mermaid reads generics: within a run of text up to a blank, `,`,
    /// `:` or `;`, the first `~` opens and the last closes, then the next ones inside
    /// (`List~List~int~~` is `List<List<int>>`). A lone `~` in the middle stays.
    std::string generics(std::string_view t)
    {
        std::string out(t);
        std::size_t start = 0;
        while (start < out.size()) {
            std::size_t end = out.find_first_of(" \t,:;", start);
            if (end == std::string::npos) {
                end = out.size();
            }
            std::vector<std::size_t> tildes;
            for (std::size_t i = start; i < end; ++i) {
                if (out[i] == '~') {
                    tildes.push_back(i);
                }
            }
            for (std::size_t l = 0, r = tildes.size(); l + 1 < r; ++l, --r) {
                out[tildes[l]] = '<';
                out[tildes[r - 1]] = '>';
            }
            start = end + 1;
        }
        return out;
    }

    /// The words of `<<word>>` at the start of `t`, and the rest after it; nullopt for another
    /// line.
    std::optional<std::pair<std::string, std::string_view>> annotation(std::string_view t)
    {
        if (!t.starts_with("<<")) {
            return std::nullopt;
        }
        const std::size_t close = t.find(">>", 2);
        if (close == std::string_view::npos) {
            return std::nullopt;
        }
        std::string_view word = js_trim(t.substr(2, close - 2));
        if (word.empty()) {
            return std::nullopt;
        }
        return std::pair { std::string(word), js_trim(t.substr(close + 2)) };
    }

    /// Whether `t` is a class name as an annotation names one: letters, digits, `_`, `.` and `-`.
    bool plain_name(std::string_view t)
    {
        return !t.empty() && std::ranges::all_of(t, [](char c) {
            return is_ascii_word(c) || c == '.' || c == '-';
        });
    }

    /// The line without `:::style` on its names: style classes, which the import reports and leaves
    /// out.
    std::string without_style_classes(
        ModelBuilder& b, const SourceLine& line, std::string_view type)
    {
        static const Regex kStyleClass(":::[\\w-]+", "g");
        std::string t = kStyleClass.replace(line.text, "", true);
        if (t.size() != line.text.size()) {
            b.drop("Style classes are not imported: " + line.text, line.line,
                std::string(type) + ":style class");
        }
        return t;
    }

    /// Runs a PlantUML parser on rewritten lines and adds its view, as the PlantUML import does.
    template <class Parse>
    void run_plantuml(const Doc& doc, ModelBuilder& b, std::vector<SourceLine> lines,
        const std::string& type, std::vector<std::string> libraries, Direction direction,
        bool c4_dynamic, Parse&& parse)
    {
        plantuml::Counts stats, unknown_styles;
        const std::vector<SourceLine> library_includes; // Mermaid includes no icon set
        plantuml::Ctx ctx { .b = b,
            .lines = lines,
            .libraries = libraries,
            .library_includes = library_includes,
            .prefix = "",
            .type = type,
            .stats = stats,
            .unknown_styles = unknown_styles,
            .direction = direction,
            .title = doc.title,
            .c4_dynamic = c4_dynamic };
        parse(ctx);
        for (const auto& [what, n] : ctx.unknown_styles) {
            b.drop("Styling is not imported: " + what
                    + (n > 1 ? " (" + std::to_string(static_cast<int>(n)) + " times)" : ""),
                std::nullopt, type + ":styling");
        }
        if (!plantuml::add_view(ctx, ctx.title.value_or(type))) {
            b.note("The diagram has nothing to show");
        }
    }

    /// `direction LR`: the view's direction; true when the line was one.
    bool direction_line(std::string_view t, Direction& direction)
    {
        static const Regex kDirection("^direction\\s+(\\w+)$");
        auto m = kDirection.exec(t);
        if (!m) {
            return false;
        }
        if (auto d = direction_of(m->view(1))) {
            direction = *d;
        }
        return true;
    }

    /// What a state diagram's pseudostates and arrows are in the uml library, where the PlantUML
    /// reading leaves a plain kind or a look: a transition is `uml:transition` (an open arrow), a
    /// choice `uml:decision`, and a fork's or join's stereotype, which its kind says, goes.
    void uml_state_kinds(ModelBuilder& b)
    {
        std::vector<std::string> pseudostates;
        for (const Element& e : b.model().elements) {
            if (std::ranges::any_of(e.classifiers, [](const std::string& c) {
                    const std::string lower = js::to_lower(c);
                    return lower == "choice" || lower == "fork" || lower == "join";
                })) {
                pseudostates.push_back(e.id);
            }
        }
        std::vector<RelationshipId> transitions;
        for (const Relationship& r : b.model().relationships) {
            if (!r.kind && r.style && r.style->size() == 1 && r.style->find("endArrow")
                && *r.style->find("endArrow") == "open") {
                transitions.push_back(r.id);
            }
        }
        if (pseudostates.empty() && transitions.empty()) {
            return;
        }
        const std::string uml = b.use_library("uml", "^1", "uml");
        for (const auto& id : pseudostates) {
            auto key = b.key_of(id);
            if (!key) {
                continue;
            }
            b.patch(*key, [&](Element& e) {
                std::erase_if(e.classifiers, [&](const std::string& c) {
                    const std::string lower = js::to_lower(c);
                    if (lower == "choice" && e.kind == "decision") {
                        e.kind = uml + ":decision";
                        e.shape.reset();
                        return true;
                    }
                    return (lower == "fork" && e.kind == uml + ":fork")
                        || (lower == "join" && e.kind == uml + ":join");
                });
            });
        }
        for (const auto& id : transitions) {
            b.patch_relationship(id, [&](Relationship& r) {
                r.kind = uml + ":transition";
                r.style.reset();
            });
        }
    }

} // namespace

void read_class(const Doc& doc, ModelBuilder& b)
{
    static const Regex kClassOpen(R"re(^class\s[^{]*\{$)re");
    static const Regex kNoteFor(R"re(^note\s+for\s+([\w.-]+)\s+"(.*)"$)re");
    static const Regex kNote(R"re(^note\s+"(.*)"$)re");

    Direction direction = Direction::Down;
    std::vector<SourceLine> lines;
    int notes = 0;
    for (std::size_t i = 0; i < doc.lines.size(); ++i) {
        const SourceLine& line = doc.lines[i];
        std::string t = without_style_classes(b, line, "class");
        if (direction_line(t, direction)) {
            continue;
        }
        if (!t.starts_with("class ") && styling(b, line, "class")) {
            continue;
        }
        // Notes first: their text is not a class's, so its `~` stays.
        if (auto m = kNoteFor.exec(t)) {
            lines.push_back({ "note right of " + m->str(1) + " : " + m->str(2), line.line });
            continue;
        }
        if (auto m = kNote.exec(t)) {
            // Named apart from the notes PlantUML's reading numbers (`note1`), which are about a
            // class.
            lines.push_back(
                { "note \"" + m->str(1) + "\" as remark" + std::to_string(++notes), line.line });
            continue;
        }
        t = generics(t);
        // `<<interface>> Shape`: a stereotype given after the class.
        if (auto a = annotation(t); a && plain_name(a->second)) {
            lines.push_back(
                { "class " + std::string(a->second) + " <<" + a->first + ">>", line.line });
            continue;
        }
        // `class Shape["A shape"]`: the label in brackets.
        if (t.starts_with("class ")) {
            const std::size_t open = t.find('['), close = t.find(']');
            if (open != std::string::npos && close != std::string::npos && open < close) {
                std::string_view name = js_trim(std::string_view(t).substr(6, open - 6));
                std::string_view label
                    = js_trim(std::string_view(t).substr(open + 1, close - open - 1));
                if (label.size() >= 2 && label.front() == '"' && label.back() == '"') {
                    label = label.substr(1, label.size() - 2);
                }
                if (!name.empty() && label.find('"') == std::string_view::npos) {
                    t = "class \"" + std::string(label) + "\" as " + std::string(name)
                        + t.substr(close + 1);
                }
            }
        }
        if (kClassOpen.test(t)) {
            // A body: its `<<interface>>` lines are stereotypes on the class, the rest its members.
            std::vector<SourceLine> body;
            std::string stereotypes;
            std::size_t k = i + 1;
            for (; k < doc.lines.size() && doc.lines[k].text != "}"; ++k) {
                std::string member = generics(doc.lines[k].text);
                if (auto a = annotation(member); a && a->second.empty()) {
                    stereotypes += " <<" + a->first + ">>";
                } else {
                    body.push_back({ std::move(member), doc.lines[k].line });
                }
            }
            if (k == doc.lines.size()) {
                b.drop("A class body is not closed with \"}\"", line.line, "class:body");
            }
            t.insert(t.rfind('{'), stereotypes + " ");
            lines.push_back({ std::move(t), line.line });
            for (auto& member : body) {
                lines.push_back(std::move(member));
            }
            lines.push_back({ "}", k < doc.lines.size() ? doc.lines[k].line : line.line });
            i = k;
            continue;
        }
        lines.push_back({ std::move(t), line.line });
    }
    run_plantuml(doc, b, std::move(lines), "class", { }, direction, false,
        [](plantuml::Ctx& ctx) { plantuml::parse_structural(ctx, "class"); });
}

void read_state(const Doc& doc, ModelBuilder& b)
{
    static const Regex kDescription(R"re(^([\w.-]+)\s*:\s*(.+)$)re");
    static const Regex kArrow("-->");
    Direction direction = Direction::Down;
    std::vector<SourceLine> lines;
    for (const auto& line : doc.lines) {
        std::string t = without_style_classes(b, line, "state");
        if (direction_line(t, direction)) {
            continue;
        }
        if (styling(b, line, "state")) {
            continue;
        }
        if (t == "--") {
            b.drop(
                "Concurrent regions are drawn as one state's contents", line.line, "state:region");
            continue;
        }
        // `Idle : waiting`: a state's description, which also declares it.
        if (auto m = kDescription.exec(t); m && !kArrow.test(t)) {
            t = "state " + m->str(1) + " : " + m->str(2);
        }
        lines.push_back({ std::move(t), line.line });
    }
    run_plantuml(doc, b, std::move(lines), "state", { }, direction, false, [](plantuml::Ctx& ctx) {
        plantuml::parse_structural(ctx, "state");
        uml_state_kinds(ctx.b);
    });
}

void read_c4(const Doc& doc, ModelBuilder& b)
{
    // `RelIndex(1, a, b, "label")`: the dynamic diagram's step, whose number is its place.
    static const Regex kRelIndex(R"re(^RelIndex\s*\(\s*[^,]*,\s*)re");
    std::vector<SourceLine> lines;
    for (const auto& line : doc.lines) {
        lines.push_back({ kRelIndex.replace(line.text, "Rel(", false), line.line });
    }
    run_plantuml(doc, b, std::move(lines), "c4", { "C4" }, Direction::Down, doc.type == "C4Dynamic",
        [](plantuml::Ctx& ctx) { plantuml::parse_c4(ctx); });
}

} // namespace dd::io::mermaid
