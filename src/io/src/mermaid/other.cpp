// Mermaid mindmaps, requirement diagrams and architecture diagrams.

#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "diadraw/base/js_regex.hpp"
#include "diadraw/base/text.hpp"
#include "mermaid.hpp"

namespace dd::io::mermaid {

using js::Regex;

namespace {

    /// A name as Mermaid writes one: in quotes or not.
    std::string name_text(std::string_view raw)
    {
        std::string_view t = js_trim(raw);
        if (t.size() >= 2 && t.front() == '"' && t.back() == '"') {
            t = t.substr(1, t.size() - 2);
        }
        return std::string(t);
    }

} // namespace

void read_mindmap(const Doc& doc, ModelBuilder& b)
{
    struct Delimiters {
        std::string_view open, close, shape;
    };
    // Longest first, so `((` wins over `(`.
    static constexpr Delimiters kShapes[]
        = { { "((", "))", "circle" }, { "))", "((", "cloud" }, { "{{", "}}", "hexagon" },
              { "(", ")", "rounded" }, { ")", "(", "cloud" }, { "[", "]", "rect" } };
    static const Regex kIcon(R"re(^::icon\s*\()re");
    static const Regex kStyleClass(R"re(^:::)re");
    static const Regex kId(R"re(^[\w-]+)re");

    struct Level {
        std::size_t indent;
        std::string key;
    };
    std::vector<Level> stack;
    int count = 0;
    for (std::size_t i = 0; i < doc.lines.size(); ++i) {
        const SourceLine& line = doc.lines[i];
        const std::size_t indent = doc.indents[i];
        std::string_view t = line.text;
        if (kIcon.test(t) || kStyleClass.test(t)) {
            b.drop("Icons and styling are not imported: " + line.text, line.line,
                "mindmap:decoration");
            continue;
        }
        // `id((text))` and the other shapes, or the text alone.
        std::string_view text = t;
        std::string_view shape
            = "rounded"; // Mermaid's default, a box without a border, as a process
        std::string_view rest = t;
        if (auto m = kId.exec(t)) {
            rest = t.substr(m->view(0).size());
        }
        for (const auto& s : kShapes) {
            if (rest.starts_with(s.open) && rest.ends_with(s.close)
                && rest.size() >= s.open.size() + s.close.size()) {
                text = rest.substr(s.open.size(), rest.size() - s.open.size() - s.close.size());
                shape = s.shape;
                break;
            }
        }
        const std::string label = label_text(text);
        while (!stack.empty() && stack.back().indent >= indent) {
            stack.pop_back();
        }
        const std::string key = "n" + std::to_string(++count);
        ElementInit init;
        init.kind = "process";
        init.name = label.empty() ? std::string(t) : label;
        init.local = init.name;
        if (shape != "rounded") {
            init.shape = std::string(shape); // a process is rounded already
        }
        b.add_element(key, std::move(init));
        if (!stack.empty()) {
            RelationshipInit rel;
            rel.style = Style { { "endArrow", "none" } };
            b.add_relationship(stack.back().key, key, std::move(rel), line.line);
        } else if (count > 1) {
            b.drop("A second root, drawn on its own: " + line.text, line.line, "mindmap:root");
        }
        stack.push_back({ indent, key });
    }
    if (count == 0) {
        b.note("The mindmap has nothing to show");
        return;
    }
    ViewInit view;
    view.direction = Direction::Right;
    b.add_view(doc.title.value_or("mindmap"), std::move(view));
}

void read_requirement(const Doc& doc, ModelBuilder& b)
{
    static const std::string kName = R"re("[^"]*"|[^\s{}"<>-]+)re";
    static const Regex kBlock(
        "^(requirement|functionalRequirement|interfaceRequirement|performanceRequirement|"
        "physicalRequirement|designConstraint|element)\\s+("
            + kName + R"re()\s*\{\s*$)re",
        "i");
    static const Regex kField(R"re(^(\w+)\s*:\s*(.*)$)re");
    static const Regex kForward("^(" + kName + R"re()\s*-\s*(\w+)\s*->\s*()re" + kName + ")$");
    static const Regex kBackward("^(" + kName + R"re()\s*<-\s*(\w+)\s*-\s*()re" + kName + ")$");
    static const Regex kDirection(R"re(^direction\s+(\w+)$)re");

    Direction direction = Direction::Down;
    std::map<std::string, std::string, std::less<>> keys; // name → builder key
    std::string uml; // the library's alias, written once something needs it
    std::set<std::string, std::less<>> blocks; // names that had their block
    // A requirement or an element is a class with its keyword as a classifier (`«requirement»`), as
    // SysML draws one, and its fields as the class's attributes (`id: 1`). A block after a relation
    // that named it gives it its keyword then.
    auto declare = [&](const std::string& name, std::string_view keyword) -> const std::string& {
        if (auto it = keys.find(name); it != keys.end()) {
            if (!keyword.empty()) {
                b.patch(it->second, [&](Element& e) {
                    if (e.classifiers.empty()) {
                        e.classifiers.emplace_back(keyword);
                    }
                });
            }
            return it->second;
        }
        if (uml.empty()) {
            uml = b.use_library("uml", "^1", "uml");
        }
        ElementInit init;
        init.kind = uml + ":class";
        init.name = name;
        init.local = name;
        if (!keyword.empty()) {
            init.classifiers.emplace_back(keyword);
        }
        b.add_element(name, std::move(init));
        return keys.emplace(name, name).first->second;
    };

    const auto& lines = doc.lines;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const SourceLine& line = lines[i];
        const std::string& t = line.text;
        if (auto m = kDirection.exec(t)) {
            if (auto d = direction_of(m->view(1))) {
                direction = *d;
            }
            continue;
        }
        if (auto m = kBlock.exec(t)) {
            const std::string name = name_text(m->view(2));
            const bool twice = !blocks.insert(name).second;
            if (twice) {
                b.drop("A name declared twice keeps its first block: " + t, line.line,
                    "requirement:twice");
            }
            const std::string key = declare(name, twice ? std::string_view() : m->view(1));
            std::vector<std::string> fields;
            for (++i; i < lines.size() && lines[i].text != "}"; ++i) {
                if (auto f = kField.exec(lines[i].text)) {
                    fields.push_back(f->str(1) + ": " + label_text(f->view(2)));
                } else {
                    b.drop("Could not read the field: " + lines[i].text, lines[i].line,
                        "requirement:field");
                }
            }
            if (!twice && !fields.empty()) {
                b.patch(key,
                    [&](Element& e) { set_compartment_lines(e, "attribute", std::move(fields)); });
            }
            continue;
        }
        auto forward = kForward.exec(t);
        std::optional<js::Match> backward;
        if (!forward) {
            backward = kBackward.exec(t);
        }
        if (forward || backward) {
            const auto& m = forward ? *forward : *backward;
            std::string from = declare(name_text(m.view(forward ? 1 : 3)), "");
            std::string to = declare(name_text(m.view(forward ? 3 : 1)), "");
            // SysML's keyword for each relation (`satisfies` is «satisfy»), as the dependency's
            // classifier.
            static const std::map<std::string, std::string, std::less<>> kKeywords {
                { "satisfies", "satisfy" }, { "verifies", "verify" }, { "derives", "deriveReqt" },
                { "refines", "refine" }, { "traces", "trace" }, { "copies", "copy" }
            };
            const std::string word = js::to_lower(m.view(2));
            auto keyword = kKeywords.find(word);
            if (word == "contains") {
                b.drop("A requirement's containment is drawn as a dependency: " + t, line.line,
                    "requirement:contains");
            }
            RelationshipInit init;
            init.kind = uml + ":depends";
            // SysML draws containment by nesting, not with a keyword: the dependency carries none.
            if (word != "contains") {
                init.classifiers.push_back(keyword == kKeywords.end() ? word : keyword->second);
            }
            b.add_relationship(from, to, std::move(init), line.line);
            continue;
        }
        if (styling(b, line, "requirement")) {
            continue;
        }
        b.drop("Could not read: " + t, line.line, "requirement:line");
    }
    if (keys.empty()) {
        b.note("The requirement diagram has nothing to show");
        return;
    }
    ViewInit view;
    view.direction = direction;
    b.add_view(doc.title.value_or("requirements"), std::move(view));
}

void read_architecture(const Doc& doc, ModelBuilder& b)
{
    static const std::string kId = R"re([\w-]+)re";
    static const std::string kDecl
        = "(" + kId + R"re()(?:\(([^)]*)\))?(?:\[([^\]]*)\])?(?:\s+in\s+()re" + kId + "))?$";
    static const Regex kGroup("^group\\s+" + kDecl);
    static const Regex kService("^service\\s+" + kDecl);
    static const Regex kJunction("^junction\\s+(" + kId + R"re()(?:\s+in\s+()re" + kId + "))?$");
    static const Regex kEdge("^(" + kId
        + R"re()(\{group\})?\s*:\s*([LRTB])\s*(<?)-(?:\[([^\]]*)\])?-(>?)\s*([LRTB])\s*:\s*()re"
        + kId + R"re()(\{group\})?$)re");

    std::map<std::string, GroupId, std::less<>> groups;
    std::set<std::string, std::less<>> declared; // groups with a `group` line
    bool any = false, undirected = false, sides = false;
    auto group = [&](const std::string& id, const std::string& label,
                     const std::optional<GroupId>& parent) {
        if (auto it = groups.find(id); it != groups.end()) {
            return it->second;
        }
        return groups.emplace(id, b.add_group(label.empty() ? id : label, parent)).first->second;
    };
    auto in = [&](const js::Match& m, std::size_t n) -> std::optional<GroupId> {
        if (!m.has(n)) {
            return std::nullopt;
        }
        return group(m.str(n), "", std::nullopt);
    };

    for (const auto& line : doc.lines) {
        const std::string& t = line.text;
        if (auto m = kGroup.exec(t)) {
            const std::string id = m->str(1);
            if (!declared.insert(id).second) {
                b.drop("A group declared twice keeps its first declaration: " + t, line.line,
                    "architecture:twice");
            } else if (groups.contains(id)) {
                b.drop("A group declared after it is used keeps its id as its name: " + t,
                    line.line, "architecture:group");
            }
            if (m->has(2) && !m->view(2).empty()) {
                b.drop(
                    "A group's icon is not imported: " + t, line.line, "architecture:group icon");
            }
            group(id, m->has(3) ? label_text(m->view(3)) : "", in(*m, 4));
            continue;
        }
        auto twice = [&](const std::string& id) {
            if (!b.has(id)) {
                return false;
            }
            b.drop("An id declared twice: " + t, line.line, "architecture:twice");
            return true;
        };
        if (auto m = kService.exec(t)) {
            if (twice(m->str(1))) {
                continue;
            }
            // The icon says what the service is where a kind says the same: a database.
            const std::string icon = m->has(2) ? m->str(2) : "";
            ElementInit init;
            init.kind = icon == "database" ? "database" : "component";
            init.name = m->has(3) && !m->view(3).empty() ? label_text(m->view(3)) : m->str(1);
            init.local = m->str(1);
            if (icon == "cloud" || icon == "internet") {
                init.shape = "cloud";
            } else if (icon == "disk") {
                init.shape = "cylinder";
            }
            init.group = in(*m, 4);
            if (!icon.empty()) {
                init.properties = Properties { { "icon", icon } };
            }
            b.add_element(m->str(1), std::move(init));
            any = true;
            continue;
        }
        if (auto m = kJunction.exec(t)) {
            if (twice(m->str(1))) {
                continue;
            }
            // A point where edges meet, without a name, as Mermaid draws it.
            ElementInit init;
            init.kind = "process";
            init.name = "";
            init.local = m->str(1);
            init.shape = "circle";
            init.group = in(*m, 2);
            b.add_element(m->str(1), std::move(init));
            any = true;
            continue;
        }
        if (auto m = kEdge.exec(t)) {
            if (m->has(2) || m->has(9)) {
                b.drop("An edge from a group is drawn from the service: " + t, line.line,
                    "architecture:group edge");
            }
            sides = true;
            std::string from = m->str(1), to = m->str(8);
            const bool back = m->view(4) == "<", ahead = m->view(6) == ">";
            if (back && !ahead) {
                std::swap(from, to);
            }
            if (!back && !ahead) {
                undirected = true;
            }
            RelationshipInit init;
            init.bidirectional = back && ahead;
            if (m->has(5) && !m->view(5).empty()) {
                init.label = label_text(m->view(5));
            }
            b.add_relationship(from, to, std::move(init), line.line);
            continue;
        }
        b.drop("Could not read: " + t, line.line, "architecture:line");
    }
    if (undirected) {
        b.note("Edges without arrowheads were imported as directed relationships");
    }
    if (sides) {
        b.drop("The sides edges leave from (L, R, T, B) are left to the layout", std::nullopt,
            "architecture:sides");
    }
    if (!any) {
        b.note("The architecture diagram has nothing to show");
        return;
    }
    b.add_view(doc.title.value_or("architecture"), ViewInit { });
}

} // namespace dd::io::mermaid
