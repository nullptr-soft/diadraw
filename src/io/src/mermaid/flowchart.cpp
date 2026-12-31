// Mermaid flowcharts (`flowchart`, `graph`), a port of packages/import/src/mermaid.ts. The
// regular expressions are the TypeScript ones without their leading `^` (see match_start), run by
// dd::js::Regex with JavaScript's semantics.

#include <algorithm>
#include <cctype>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/js_regex.hpp"
#include "diadraw/base/text.hpp"
#include "mermaid.hpp"

namespace dd::io::mermaid {

namespace {

    struct ShapeSpec {
        std::string_view open, close, kind, shape;
    };

    /// Node shapes, longest delimiters first so `([` wins over `(`.
    constexpr ShapeSpec kShapes[] = {
        { "([", "])", "start", "stadium" },
        { "[(", ")]", "database", "" },
        { "[[", "]]", "process", "" },
        { "((", "))", "process", "circle" },
        { "{{", "}}", "process", "hexagon" },
        { "[/", "/]", "process", "parallelogram" },
        { "[\\", "\\]", "process", "parallelogram" },
        { ">", "]", "process", "flag" },
        { "[", "]", "process", "" },
        { "(", ")", "process", "" },
        { "{", "}", "decision", "" },
    };

    struct NodeRef {
        std::string id;
        std::optional<std::string> label, kind, shape;
    };

    struct Link {
        /// A dotted link (`-.->`), read as an asynchronous flow.
        bool dotted = false;
        bool arrow = false;
        bool both = false;
        std::optional<std::string> label;
    };

    // Every pattern below is anchored at the start of the text it reads: match_start tries the
    // start only, so a line's work does not grow with the square of its length (a long chain of
    // links on one line). The rest of a line is passed on as a view into it, so the matches and
    // views below point into `line`.

    /// A match of the pattern at the start of the text only.
    std::optional<js::Match> match_start(std::string_view text, const js::Regex& re)
    {
        return re.match_at(text, 0);
    }
    // A match points into its text: matching a temporary string would leave it dangling.
    std::optional<js::Match> match_start(std::string&&, const js::Regex&) = delete;

    /// The text without the spaces before it.
    std::string_view trim_start(std::string_view s)
    {
        std::string_view t = js_trim(s);
        // js_trim also trims the end; keep the end as it was.
        return s.substr(static_cast<std::size_t>(t.data() - s.data()));
    }

    /// The text without a class (`:::name`) at its start.
    std::string_view strip_class(std::string_view rest)
    {
        static const js::Regex re(":::[\\w-]+");
        if (auto m = match_start(rest, re)) {
            rest.remove_prefix(m->end());
        }
        return rest;
    }

    /// Reads `A`, `A[Label]`, `A{Label}` … at the start of `text`.
    std::optional<std::pair<NodeRef, std::string_view>> read_node(std::string_view text)
    {
        static const js::Regex id_re("[A-Za-z0-9_]\\w*");
        auto m = match_start(text, id_re);
        if (!m) {
            return std::nullopt;
        }
        std::string id = m->str(0);
        std::string_view rest = text.substr(id.size());
        for (const auto& s : kShapes) {
            if (!rest.starts_with(s.open)) {
                continue;
            }
            auto end = rest.find(s.close, s.open.size());
            if (end == std::string_view::npos) {
                continue;
            }
            std::string_view label = js_trim(rest.substr(s.open.size(), end - s.open.size()));
            if (label.size() >= 1 && label.front() == '"' && label.back() == '"') {
                label = label.size() >= 2 ? label.substr(1, label.size() - 2) : std::string_view();
            }
            rest = rest.substr(end + s.close.size());
            NodeRef node { std::move(id), plain_text(label), std::string(s.kind), std::nullopt };
            if (!s.shape.empty()) {
                node.shape = std::string(s.shape);
            }
            return std::pair { std::move(node), strip_class(rest) };
        }
        return std::pair { NodeRef { std::move(id), std::nullopt, std::nullopt, std::nullopt },
            strip_class(rest) };
    }

    /// Whether an operator draws an arrowhead: an arrow, a circle or a cross.
    bool arrowish(std::string_view op) { return op.find_first_of(">ox") != std::string_view::npos; }

    /// Reads a link operator such as `-->`, `-.->`, `==>`, `-- text -->` or `-->|text|`.
    std::optional<std::pair<Link, std::string_view>> read_link(std::string_view text)
    {
        static const js::Regex inline_re(
            "(<?)(--|-\\.|==)\\s+([^-.=>][^>]*?)\\s+(-->|--o|--x|---|\\.->|\\.-|==>|===)");
        static const js::Regex plain_re("(<?)(-{2,}>|-{3,}|-\\.+->|-\\.+-|={2,}>|={3,}|--o|--x)");
        static const js::Regex pipe_re("\\s*\\|([^|]*)\\|");
        std::string_view t = trim_start(text);
        Link link;
        std::string_view rest;
        if (auto m = match_start(t, inline_re)) {
            link.dotted = m->view(2).find('.') != std::string_view::npos
                || m->view(4).find('.') != std::string_view::npos;
            link.arrow = arrowish(m->view(4));
            link.both = m->view(1) == "<";
            link.label = plain_text(m->str(3));
            rest = t.substr(m->end());
        } else if (auto p = match_start(t, plain_re)) {
            std::string_view op = p->view(2);
            link.dotted = op.find('.') != std::string_view::npos;
            link.arrow = arrowish(op);
            link.both = p->view(1) == "<";
            rest = t.substr(p->end());
        } else {
            return std::nullopt;
        }
        if (auto m = match_start(rest, pipe_re)) {
            link.label = plain_text(m->str(1));
            rest = rest.substr(m->end());
        }
        return std::pair { std::move(link), rest };
    }

    /// Reads `A & B & C`.
    std::optional<std::pair<std::vector<NodeRef>, std::string_view>> read_group(
        std::string_view text)
    {
        std::vector<NodeRef> nodes;
        std::string_view rest = trim_start(text);
        while (true) {
            auto r = read_node(rest);
            if (!r) {
                if (nodes.empty()) {
                    return std::nullopt;
                }
                return std::pair { std::move(nodes), rest };
            }
            nodes.push_back(std::move(r->first));
            rest = trim_start(r->second);
            if (rest.empty() || rest.front() != '&') {
                return std::pair { std::move(nodes), rest };
            }
            rest = trim_start(rest.substr(1));
        }
    }

} // namespace

void Reader::read_flowchart()
{
    // `subgraph id [Title]` (the title may hold quotes: `[The "first" one]`), `subgraph "Title"`,
    // `subgraph Title`.
    static const js::Regex sub_re("subgraph\\s+(?:([\\w-]+)\\s*\\[(.*)\\]|\"([^\"]*)\"|(.+))$");
    static const js::Regex dir_re("direction\\s+(\\w+)$");
    static const js::Regex style_re("(classDef|class|style|linkStyle|click)\\b");

    Direction direction = Direction::Down;
    {
        std::string d;
        for (char c : doc.header_rest) {
            if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_') {
                break;
            }
            d.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
        }
        if (auto known = direction_of(d)) {
            direction = *known;
        }
    }
    /// A subgraph: a `group` element, so that a line can end on it and the view can name it.
    struct Subgraph {
        std::string id, name;
        std::optional<std::string> parent;
        std::optional<Direction> direction;
        int direction_line = 0; ///< where the direction is written
    };
    std::vector<Subgraph> subgraphs;
    std::map<std::string, std::size_t, std::less<>> subgraph_at; // by id
    std::vector<std::size_t> groups; // the subgraphs open at this line, innermost last
    std::map<std::string, NodeRef> nodes;
    std::vector<std::string> order;
    struct LinkAt {
        std::string from, to;
        Link link;
        int line;
    };
    std::vector<LinkAt> links;
    std::map<std::string, std::size_t> group_of; // node → its subgraph

    for (const auto& source_line : doc.lines) {
        const int line_no = source_line.line;
        std::string line = source_line.text;
        if (!line.empty() && line.back() == ';') {
            line.pop_back();
        }
        if (line.empty()) {
            continue;
        }
        if (auto m = match_start(line, sub_re)) {
            std::string name = m->has(2) ? m->str(2)
                : m->has(3)              ? m->str(3)
                : m->has(4)              ? m->str(4)
                : m->has(1)              ? m->str(1)
                                         : "Group";
            name = std::string(js_trim(name));
            // `[ "Title" ]`: the quotes round a bracketed title are not part of it.
            if (m->has(2) && name.size() >= 2 && name.front() == '"' && name.back() == '"') {
                name = name.substr(1, name.size() - 2);
            }
            // `subgraph one [Title]` has the id `one`; `subgraph Title` is named by its title,
            // which a line ends on as Mermaid does. The same id twice is two subgraphs: the second
            // is numbered.
            const std::string base = m->has(1) ? m->str(1) : name;
            std::string id = base;
            for (int n = 2; subgraph_at.contains(id); ++n) {
                id = base + "#" + std::to_string(n);
            }
            subgraph_at.emplace(id, subgraphs.size());
            std::optional<std::string> parent;
            if (!groups.empty()) {
                parent = subgraphs[groups.back()].id;
            }
            groups.push_back(subgraphs.size());
            subgraphs.push_back(
                { std::move(id), std::move(name), std::move(parent), std::nullopt });
            continue;
        }
        if (line == "end") {
            if (groups.empty()) {
                b.drop("Unmatched \"end\"", line_no);
            } else {
                groups.pop_back();
            }
            continue;
        }
        if (auto m = match_start(line, dir_re)) {
            std::string word = m->str(1);
            for (auto& c : word) {
                c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            }
            auto d = direction_of(word);
            if (!d) {
                b.drop(
                    "Unknown direction \"" + m->str(1) + "\"; use TB, TD, BT, LR or RL", line_no);
            } else if (groups.empty()) {
                b.drop("A direction outside a subgraph is not read; the header sets the chart's",
                    line_no);
            } else {
                subgraphs[groups.back()].direction = d; // written twice, the last one wins
                subgraphs[groups.back()].direction_line = line_no;
            }
            continue;
        }
        if (match_start(line, style_re)) {
            auto space = line.find_first_of(" \t\n\r\f\v");
            b.drop("Styling and interaction are not imported: " + line.substr(0, space), line_no);
            continue;
        }

        // A statement: group (link group)*
        auto first = read_group(line);
        if (!first) {
            b.drop("Could not read: " + line, line_no);
            continue;
        }
        auto remember = [&](const NodeRef& n) {
            auto known = nodes.find(n.id);
            if (known == nodes.end()) {
                order.push_back(n.id);
            }
            if (known == nodes.end()) {
                nodes[n.id] = n;
            } else if (n.label) {
                // { ...known, ...n }: fields n has replace those of known.
                NodeRef& k = known->second;
                k.label = n.label;
                if (n.kind) {
                    k.kind = n.kind;
                }
                if (n.shape) {
                    k.shape = n.shape;
                }
            }
            if (!groups.empty() && !group_of.count(n.id)) {
                group_of[n.id] = groups.back();
            }
        };
        for (const auto& n : first->first) {
            remember(n);
        }
        std::string_view rest = first->second;
        while (!js_trim(rest).empty()) {
            auto l = read_link(rest);
            auto next = l ? read_group(l->second) : std::nullopt;
            if (!l || !next) {
                b.drop(
                    "Could not read the rest of the line: " + std::string(js_trim(rest)), line_no);
                break;
            }
            for (const auto& n : next->first) {
                remember(n);
            }
            for (const auto& from : first->first) {
                for (const auto& to : next->first) {
                    links.push_back({ from.id, to.id, l->first, line_no });
                }
            }
            first = next;
            rest = next->second;
        }
    }

    // Subgraphs first, each after the one it is in, so that its nodes can go in it.
    for (const auto& s : subgraphs) {
        ElementInit init;
        init.kind = "group";
        init.name = s.name;
        init.parent = s.parent;
        b.add_element(s.id, std::move(init));
    }
    // Stadium nodes read as start or end depending on where links go.
    std::set<std::string> incoming, outgoing;
    for (const auto& l : links) {
        incoming.insert(l.to);
        outgoing.insert(l.from);
    }
    for (const auto& id : order) {
        // A line to a subgraph's id ends on the subgraph, which is not a node of its own.
        if (subgraph_at.contains(id)) {
            continue;
        }
        const NodeRef& n = nodes.at(id);
        std::string kind = n.kind.value_or("process");
        if (n.shape == std::optional<std::string>("stadium")) {
            kind = !incoming.count(id) ? "start" : !outgoing.count(id) ? "end" : "process";
        }
        ElementInit init;
        init.kind = kind;
        init.name = n.label && !n.label->empty() ? *n.label : id;
        if (n.shape && !n.shape->empty() && *n.shape != "stadium") {
            init.shape = n.shape;
        }
        if (auto g = group_of.find(id); g != group_of.end()) {
            init.parent = subgraphs[g->second].id;
        }
        b.add_element(id, std::move(init));
    }
    bool undirected = false;
    for (const auto& l : links) {
        if (!l.link.arrow) {
            undirected = true;
        }
        RelationshipInit init;
        if (l.link.dotted) {
            init.kind = std::string(kAsyncKind);
        }
        init.bidirectional = l.link.both;
        if (l.link.label && !l.link.label->empty()) {
            init.label = l.link.label;
        }
        b.add_relationship(l.from, l.to, std::move(init), l.line);
    }
    if (undirected) {
        b.note("Links without arrowheads were imported as directed relationships");
    }
    ViewInit view;
    view.direction = direction;
    // Each subgraph's direction, for the ones that hold something: an empty one has nothing to
    // flow. Mermaid draws a subgraph in its parent's direction when a node in it links outside it,
    // which DiaDraw does not, so that picture differs, and the report says so.
    std::vector<bool> holds(subgraphs.size(), false);
    for (const auto& s : subgraphs) {
        if (s.parent) {
            holds[subgraph_at.at(*s.parent)] = true;
        }
    }
    for (const auto& [node, at] : group_of) {
        if (!subgraph_at.contains(node)) {
            holds[at] = true;
        }
    }
    auto within = [&](const std::string& node, std::size_t sub) {
        // Whether `node` (a node or a subgraph's id) is inside subgraph `sub`, at any depth.
        std::optional<std::size_t> at;
        if (auto s = subgraph_at.find(node); s != subgraph_at.end()) {
            if (s->second == sub) {
                return false; // the subgraph itself
            }
            at = s->second;
        } else if (auto g = group_of.find(node); g != group_of.end()) {
            if (g->second == sub) {
                return true;
            }
            at = g->second;
        }
        for (std::size_t step = 0; at && step <= subgraphs.size(); ++step) {
            if (*at == sub) {
                return true;
            }
            const auto& parent = subgraphs[*at].parent;
            at = parent ? std::optional<std::size_t>(subgraph_at.at(*parent)) : std::nullopt;
        }
        return false;
    };
    for (std::size_t k = 0; k < subgraphs.size(); ++k) {
        const Subgraph& s = subgraphs[k];
        if (!s.direction) {
            continue;
        }
        if (!holds[k]) {
            b.drop("Subgraph \"" + s.name + "\" holds nothing, so its direction is not imported",
                s.direction_line);
            continue;
        }
        if (auto id = b.id(s.id)) {
            view.hints.emplace_back(DirectionHint { *id, *s.direction });
        }
        const bool crosses = std::any_of(links.begin(), links.end(),
            [&](const LinkAt& l) { return within(l.from, k) != within(l.to, k); });
        if (crosses) {
            b.note("Subgraph \"" + s.name
                + "\" keeps its direction, though a line leaves it: Mermaid would draw it in its "
                  "parent's direction");
        }
    }
    b.add_view(doc.title.value_or("main"), std::move(view));
}

} // namespace dd::io::mermaid
