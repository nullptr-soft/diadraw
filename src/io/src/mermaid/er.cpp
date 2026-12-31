// Mermaid entity-relationship diagrams (`erDiagram`) as the er library's kinds: an entity holds
// its attributes (`PK` a key, `FK` foreign, `UK` an alternate key), and a relationship is an
// `er:relates` line whose crow's feet are its ends' multiplicities.

#include <map>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/js_regex.hpp"
#include "diadraw/base/text.hpp"
#include "mermaid.hpp"

namespace dd::io::mermaid {

using js::Regex;

namespace {

    /// A cardinality, the crow's foot or the words Mermaid reads, as the multiplicity the er
    /// library draws as that crow's foot; nullopt for anything else.
    std::optional<std::string> multiplicity(std::string_view c)
    {
        static const std::map<std::string, std::string, std::less<>> kCardinalities {
            { "|o", "0..1" }, { "o|", "0..1" }, { "zero or one", "0..1" },
            { "one or zero", "0..1" }, { "||", "1" }, { "one", "1" }, { "only one", "1" },
            { "1", "1" }, { "}|", "1..*" }, { "|{", "1..*" }, { "one or more", "1..*" },
            { "one or many", "1..*" }, { "1+", "1..*" }, { "many(1)", "1..*" }, { "}o", "0..*" },
            { "o{", "0..*" }, { "zero or more", "0..*" }, { "zero or many", "0..*" },
            { "0+", "0..*" }, { "many(0)", "0..*" }, { "many", "0..*" }
        };
        const std::string lower = js::to_lower(collapse_whitespace(c));
        auto it = kCardinalities.find(lower);
        if (it == kCardinalities.end()) {
            return std::nullopt;
        }
        return it->second;
    }

    /// Where a relationship's operator is: two characters that are each a dash or a dot, or
    /// the words `to` or `optionally to` between spaces, the first outside quotes; its offset and
    /// length, or nullopt.
    std::optional<std::pair<std::size_t, std::size_t>> operator_at(std::string_view t)
    {
        bool quoted = false;
        for (std::size_t i = 0; i < t.size(); ++i) {
            if (t[i] == '"') {
                quoted = !quoted;
            }
            if (quoted) {
                continue;
            }
            const std::string_view at = t.substr(i);
            for (std::string_view op : { "--", "..", ".-", "-." }) {
                if (at.starts_with(op)) {
                    return std::pair { i, op.size() };
                }
            }
            if (i > 0 && is_ascii_space(t[i - 1])) {
                for (std::string_view op : { "optionally to", "to" }) {
                    if (at.size() >= op.size() && js::to_lower(at.substr(0, op.size())) == op
                        && (at.size() == op.size() || is_ascii_space(at[op.size()]))) {
                        return std::pair { i, op.size() };
                    }
                }
            }
        }
        return std::nullopt;
    }

    /// An attribute line, `type name [PK, FK, UK] ["comment"]`, in parts; nullopt for another line.
    struct AttributeParts {
        std::string_view type, name;
        std::vector<std::string> keys; // `pk`, `fk`, `uk`
        std::optional<std::string_view> comment;
    };

    /// Splits an attribute line into those parts.
    std::optional<AttributeParts> attribute_parts(std::string_view t)
    {
        AttributeParts parts;
        if (const std::size_t quote = t.find('"'); quote != std::string_view::npos) {
            if (t.size() < quote + 2 || t.back() != '"'
                || t.substr(quote + 1, t.size() - quote - 2).find('"') != std::string_view::npos) {
                return std::nullopt;
            }
            parts.comment = t.substr(quote);
            t = js_trim(t.substr(0, quote));
        }
        std::vector<std::string_view> words;
        for (std::size_t i = 0; i < t.size();) {
            while (i < t.size() && (is_ascii_space(t[i]) || t[i] == ',')) {
                ++i;
            }
            const std::size_t start = i;
            while (i < t.size() && !is_ascii_space(t[i]) && t[i] != ',') {
                ++i;
            }
            if (i > start) {
                words.push_back(t.substr(start, i - start));
            }
        }
        if (words.size() < 2) {
            return std::nullopt;
        }
        parts.type = words[0];
        parts.name = words[1];
        for (std::size_t k = 2; k < words.size(); ++k) {
            std::string key = js::to_lower(words[k]);
            if (key != "pk" && key != "fk" && key != "uk") {
                return std::nullopt;
            }
            parts.keys.push_back(std::move(key));
        }
        return parts;
    }

    struct Entity {
        std::string key;
        int alternate_keys = 0;
    };

} // namespace

void Reader::read_er()
{
    static const std::string kEntity = R"re("[^"]*"|[\p{L}\p{N}_*][\p{L}\p{N}_*.-]*)re";
    static const std::string kCardinality
        = R"re(\|o|o\||\|\||\}\||\|\{|\}o|o\{|(?:zero|one|only) or (?:one|zero|more|many)|only one|one|many\([01]\)|many|1\+|0\+|1)re";
    // A relationship is split at its operator first (operator_at), then each side read alone, so no
    // pattern tries every split of a long line.
    static const Regex kSource("^(" + kEntity + ")\\s*(" + kCardinality + ")$", "iu");
    static const Regex kTarget(
        "^(" + kCardinality + ")\\s*(" + kEntity + R"re()\s*(:.*)?$)re", "iu");
    static const Regex kDeclaration(
        "^(" + kEntity + R"re()\s*(?:\[([^\]]*)\]\s*)?(?:(\{)\s*(\})?)?$)re", "u");
    static const Regex kDirection("^direction\\s+(\\w+)$");
    static const Regex kStyleClass(":::[\\w-]+", "g");

    Direction direction = Direction::Down;
    std::map<std::string, Entity, std::less<>> entities;
    // The library's alias, written once an entity needs it.
    std::string er;

    auto entity
        = [&](std::string_view raw, std::optional<std::string> label = std::nullopt) -> Entity& {
        std::string name = label_text(raw);
        if (auto it = entities.find(name); it != entities.end()) {
            if (label) {
                b.patch(it->second.key, [&](Element& e) { e.name = *label; });
            }
            return it->second;
        }
        if (er.empty()) {
            er = b.use_library("er", "*", "er");
        }
        ElementInit init;
        init.kind = er + ":entity";
        init.name = label && !label->empty() ? *label : name;
        init.local = name;
        b.add_element(name, std::move(init));
        return entities.emplace(name, Entity { name }).first->second;
    };

    const auto& lines = doc.lines;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const SourceLine& line = lines[i];
        const std::string t = line.text.find(":::") == std::string::npos
            ? line.text
            : kStyleClass.replace(line.text, "", true);
        if (t.size() != line.text.size()) {
            b.drop("Style classes are not imported: " + line.text, line.line, "er:style class");
        }
        if (auto m = kDirection.exec(t)) {
            if (auto d = direction_of(m->view(1))) {
                direction = *d;
            }
            continue;
        }
        if (auto op = operator_at(t)) {
            const std::string_view whole = t;
            auto source = kSource.exec(js_trim(whole.substr(0, op->first)));
            auto target = kTarget.exec(js_trim(whole.substr(op->first + op->second)));
            if (source && target) {
                Entity& from = entity(source->view(1));
                Entity& to = entity(target->view(2));
                RelationshipInit init;
                init.kind = er + ":relates";
                init.source_end.multiplicity = multiplicity(source->view(2));
                init.target_end.multiplicity = multiplicity(target->view(1));
                const std::string rel = js::to_lower(whole.substr(op->first, op->second));
                if (rel == "--" || rel == "to") {
                    init.facts.push_back({ "identifying", { "true" }, FactValueKind::Word });
                }
                if (target->has(3)) {
                    if (std::string label = label_text(target->view(3).substr(1)); !label.empty()) {
                        init.label = std::move(label);
                    }
                }
                b.add_relationship(from.key, to.key, std::move(init), line.line);
                continue;
            }
        }
        if (auto m = kDeclaration.exec(t)) {
            std::optional<std::string> label;
            if (m->has(2)) {
                label = label_text(m->view(2));
            }
            Entity& e = entity(m->view(1), label);
            if (!m->has(3) || m->has(4)) {
                continue;
            }
            // The attributes, one a line, until `}`.
            for (++i; i < lines.size() && lines[i].text != "}"; ++i) {
                const SourceLine& row = lines[i];
                auto a = attribute_parts(row.text);
                if (!a) {
                    b.drop("Could not read the attribute: " + row.text, row.line, "er:attribute");
                    continue;
                }
                const std::string key = e.key + "/" + std::string(a->name);
                if (b.has(key)) {
                    b.drop("An attribute named twice in its entity: " + row.text, row.line,
                        "er:attribute twice");
                    continue;
                }
                ElementInit init;
                init.kind = er + ":attribute";
                init.name = std::string(a->name);
                init.local = init.name;
                init.parent = e.key;
                init.classifiers.emplace_back(a->type);
                for (const auto& k : a->keys) {
                    if (k == "pk" && !find_fact(init.facts, "key")) {
                        init.facts.push_back({ "key", { "true" }, FactValueKind::Word });
                    }
                    if (k == "fk" && !find_fact(init.facts, "foreign")) {
                        init.facts.push_back({ "foreign", { "true" }, FactValueKind::Word });
                    }
                    // Each unique attribute is an alternate key of its own, numbered in its entity.
                    if (k == "uk" && !find_fact(init.facts, "alternate")) {
                        init.facts.push_back({ "alternate",
                            { "AK" + std::to_string(++e.alternate_keys) }, FactValueKind::Text });
                    }
                }
                if (a->comment) {
                    if (std::string comment = label_text(*a->comment); !comment.empty()) {
                        init.description = std::move(comment);
                    }
                }
                b.add_element(key, std::move(init));
            }
            if (i >= lines.size()) {
                b.drop("An entity's attributes are not closed with \"}\"", line.line, "er:block");
            }
            continue;
        }
        if (styling(line, "er")) {
            continue;
        }
        b.drop("Could not read: " + t, line.line, "er:line");
    }
    if (entities.empty()) {
        b.note("The ER diagram has nothing to show");
        return;
    }
    ViewInit view;
    view.direction = direction;
    b.add_view(doc.title.value_or("er"), std::move(view));
}

} // namespace dd::io::mermaid
