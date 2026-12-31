// Port of packages/language-server/src/features.ts.

#include "diadraw/lsp/features.hpp"

#include <algorithm>
#include <map>
#include <string_view>

#include "diadraw/library/library.hpp"
#include "diadraw/model/operations.hpp"

namespace dd::lsp {

namespace {

    /// Whether `c` can be part of a reference such as `shop.db`.
    bool is_ref_char(char c)
    {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
            || c == '_' || c == '.';
    }

    /// Element ids enclosing an offset, innermost last (the scope a reference resolves in).
    std::vector<std::string> scope_at(const dsl::ParseResult& result, std::size_t offset)
    {
        for (const auto& view : result.model.views) {
            auto it = result.source_map.views.find(view.id);
            if (it == result.source_map.views.end()) {
                continue;
            }
            const auto& body = it->second.body;
            if (body.from < offset && offset < body.to) {
                if (view.scope) {
                    return { *view.scope };
                }
                break;
            }
        }
        std::vector<std::string> enclosing;
        for (const auto& e : result.model.elements) {
            auto it = result.source_map.elements.find(e.id);
            if (it == result.source_map.elements.end() || !it->second.body) {
                continue;
            }
            if (it->second.body->from < offset && offset < it->second.body->to) {
                enclosing.push_back(e.id);
            }
        }
        std::stable_sort(enclosing.begin(), enclosing.end(),
            [](const std::string& a, const std::string& b) { return a.size() < b.size(); });
        return enclosing;
    }

} // namespace

std::vector<Symbol> document_symbols(const dsl::ParseResult& result)
{
    const Model& model = result.model;
    std::vector<Symbol> roots;
    // Elements nest under their parents; parents come first in the model.
    std::map<std::string, std::vector<std::size_t>, std::less<>> path; // id → indexes into the tree
    auto at = [&](const std::vector<std::size_t>& p) -> Symbol& {
        Symbol* s = &roots[p[0]];
        for (std::size_t i = 1; i < p.size(); ++i) {
            s = &s->children[p[i]];
        }
        return *s;
    };
    for (const auto& el : model.elements) {
        auto it = result.source_map.elements.find(el.id);
        if (it == result.source_map.elements.end()) {
            continue;
        }
        Symbol sym { el.name, el.kind + " " + el.id, "element", it->second.decl, it->second.name,
            { } };
        std::vector<std::size_t> parent_path;
        if (el.parent) {
            if (auto p = path.find(*el.parent); p != path.end()) {
                parent_path = p->second;
            }
        }
        if (!parent_path.empty()) {
            auto& siblings = at(parent_path).children;
            siblings.push_back(std::move(sym));
            parent_path.push_back(siblings.size() - 1);
            path[el.id] = parent_path;
        } else {
            roots.push_back(std::move(sym));
            path[el.id] = { roots.size() - 1 };
        }
    }
    std::vector<Symbol> symbols;
    if (result.source_map.model) {
        // The model's title, when it has one, as the outline's detail.
        symbols.push_back({ "model", model.title.value_or(""), "model", *result.source_map.model,
            *result.source_map.model, std::move(roots) });
    } else {
        symbols = std::move(roots);
    }
    for (const auto& scenario : model.scenarios) {
        auto it = result.source_map.scenarios.find(scenario.id);
        if (it == result.source_map.scenarios.end()) {
            continue;
        }
        symbols.push_back({ "scenario " + scenario.id, scenario.name, "scenario", it->second.decl,
            it->second.name, { } });
    }
    for (const auto& view : model.views) {
        auto it = result.source_map.views.find(view.id);
        if (it == result.source_map.views.end()) {
            continue;
        }
        const std::optional<std::string>& of = view.scenario ? view.scenario : view.scope;
        symbols.push_back({ "view " + view.id, of ? "of " + *of : "", "view", it->second.decl,
            it->second.decl, { } });
    }
    return symbols;
}

std::optional<Reference> reference_at(std::string_view text, std::size_t offset)
{
    std::size_t from = std::min(offset, text.size());
    std::size_t to = from;
    // A library's name (`uml:class`) is read whole, and it names no element.
    auto in_name = [](char c) { return is_ref_char(c) || c == ':'; };
    while (from > 0 && in_name(text[from - 1])) {
        --from;
    }
    while (to < text.size() && in_name(text[to])) {
        ++to;
    }
    // One `.` before the name anchors it at the top level (`.db`): it stays part of it.
    const bool anchored
        = from + 1 < to && text[from] == '.' && text[from + 1] != '.' && text[from + 1] != ':';
    while (from < to && (text[from] == '.' || text[from] == ':')) {
        ++from;
    }
    while (to > from && (text[to - 1] == '.' || text[to - 1] == ':')) {
        --to;
    }
    std::string_view ref = text.substr(from, to - from);
    if (ref.find(':') != std::string_view::npos) {
        return std::nullopt;
    }
    if (ref.empty()) {
        return std::nullopt;
    }
    char c = ref.front();
    if (anchored) {
        --from;
        ref = text.substr(from, to - from);
    }
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_')) {
        return std::nullopt;
    }
    return Reference { std::string(ref),
        { static_cast<std::uint32_t>(from), static_cast<std::uint32_t>(to) } };
}

const Element* resolve_reference(
    const dsl::ParseResult& result, const std::string& ref, std::size_t offset)
{
    // `.shop.db` names `shop.db` from wherever it is written.
    if (auto full = root_anchored(ref)) {
        for (std::string_view current = *full; !current.empty();) {
            if (const Element* el = result.model.elements.find(current)) {
                return el;
            }
            auto dot = current.rfind('.');
            if (dot == std::string_view::npos) {
                break;
            }
            current = current.substr(0, dot);
        }
        return nullptr;
    }
    auto scope = scope_at(result, offset);
    std::vector<std::string> parts;
    if (!scope.empty()) {
        std::string s = scope.back();
        std::size_t start = 0;
        for (std::size_t i = 0; i <= s.size(); ++i) {
            if (i == s.size() || s[i] == '.') {
                parts.push_back(s.substr(start, i - start));
                start = i + 1;
            }
        }
    }
    // A reference past an element: resolve the element. As in the TypeScript (`ref.slice(0,
    // ref.lastIndexOf('.'))`), a name without a dot loses its last character and is tried again (a
    // quirk kept for parity). The TypeScript recurses; this loops, since a long word (an embedded
    // image) would overflow the stack.
    for (std::string current = ref; !current.empty();) {
        for (std::size_t i = parts.size() + 1; i-- > 0;) {
            std::string id;
            for (std::size_t k = 0; k < i; ++k) {
                id += parts[k] + ".";
            }
            id += current;
            if (const Element* el = result.model.elements.find(id)) {
                return el;
            }
        }
        auto dot = current.rfind('.');
        current.resize(dot == std::string::npos ? current.size() - 1 : dot);
    }
    return nullptr;
}

namespace {

    /// The scenario a whole name refers to, from the element scope at `offset` outwards (a scenario
    /// is named whole: `view v of shop.buy`, or `buy` from inside `shop`).
    const Scenario* scenario_reference(
        const dsl::ParseResult& result, const std::string& ref, std::size_t offset)
    {
        if (result.model.scenarios.empty()) {
            return nullptr;
        }
        // `.shop.buy` is the whole id, read from the top level.
        if (auto full = root_anchored(ref)) {
            return result.model.elements.contains(*full) ? nullptr
                                                         : result.model.scenarios.find(*full);
        }
        auto scope = scope_at(result, offset);
        std::string prefix = scope.empty() ? std::string() : scope.back();
        // One walk outwards, as Lowering::resolve does: at each scope an element is nearer than a
        // scenario of the same name.
        for (;;) {
            std::string id = prefix.empty() ? ref : prefix + "." + ref;
            if (result.model.elements.contains(id)) {
                return nullptr;
            }
            if (const Scenario* s = result.model.scenarios.find(id)) {
                return s;
            }
            if (prefix.empty()) {
                return nullptr;
            }
            auto dot = prefix.rfind('.');
            prefix.resize(dot == std::string::npos ? 0 : dot);
        }
    }

    /// The named line a reference names when no element has the name (`enrol` in `on enrol`).
    const Relationship* named_line(const dsl::ParseResult& result, const std::string& ref)
    {
        if (!is_line_name(ref)) {
            return nullptr;
        }
        const Relationship* r = result.model.relationships.find(ref);
        return r && !result.model.elements.contains(ref) ? r : nullptr;
    }

} // namespace

std::optional<dsl::Span> definition(
    std::string_view text, std::size_t offset, const dsl::ParseResult& result)
{
    auto at = reference_at(text, offset);
    if (!at) {
        return std::nullopt;
    }
    // Pointing at a dotted name resolves the prefix up to the cursor's segment.
    // On an anchor's `.` (`.shop.db`), the first segment.
    std::size_t segment_end
        = text.find('.', offset == at->span.from && text[offset] == '.' ? offset + 1 : offset);
    std::string ref = segment_end != std::string_view::npos && segment_end < at->span.to
        ? std::string(text.substr(at->span.from, segment_end - at->span.from))
        : at->ref;
    if (const Scenario* s = scenario_reference(result, ref, offset)) {
        auto it = result.source_map.scenarios.find(s->id);
        if (it != result.source_map.scenarios.end()) {
            return it->second.name;
        }
    }
    const Element* el = resolve_reference(result, ref, offset);
    if (!el) {
        const Relationship* line = named_line(result, ref);
        auto decl = line ? result.source_map.relationships.find(line->id)
                         : result.source_map.relationships.end();
        if (decl == result.source_map.relationships.end() || !decl->second.id) {
            return std::nullopt;
        }
        return *decl->second.id;
    }
    auto it = result.source_map.elements.find(el->id);
    return it == result.source_map.elements.end() ? std::nullopt : std::optional(it->second.name);
}

std::optional<Hover> hover(
    std::string_view text, std::size_t offset, const dsl::ParseResult& result)
{
    auto at = reference_at(text, offset);
    if (!at) {
        return std::nullopt;
    }
    if (const Scenario* sc = scenario_reference(result, at->ref, offset)) {
        std::size_t steps = sc->steps.size();
        return Hover { "**" + sc->name + "** `scenario`\n\nid: `" + sc->id + "`\n\n"
                + std::to_string(steps) + " step" + (steps == 1 ? "" : "s"),
            at->span };
    }
    const Element* el = resolve_reference(result, at->ref, offset);
    if (!el) {
        const Relationship* line = named_line(result, at->ref);
        if (!line) {
            return std::nullopt;
        }
        auto end = [](const Endpoint& e) {
            return "`" + (e.relationship ? *e.relationship : e.element) + "`";
        };
        return Hover { "**" + line->label.value_or(line->id) + "** `line`\n\nid: `" + line->id
                + "`\n\nfrom " + end(line->source) + " to " + end(line->target),
            at->span };
    }
    std::vector<std::string> lines { "**" + el->name + "** `" + el->kind + "`", "",
        "id: `" + el->id + "`" };
    if (!el->classifiers.empty()) {
        std::string line = el->classifiers.size() == 1 ? "classifier: " : "classifiers: ";
        for (std::size_t i = 0; i < el->classifiers.size(); ++i) {
            if (i) {
                line += ", ";
            }
            line += el->classifiers[i];
        }
        lines.push_back(std::move(line));
    }
    if (el->description && !el->description->empty()) {
        lines.emplace_back("");
        lines.push_back(*el->description);
    }
    std::size_t rels = 0;
    for (const auto& r : result.model.relationships) {
        if (r.source.element == el->id || r.target.element == el->id) {
            ++rels;
        }
    }
    if (rels) {
        lines.emplace_back("");
        lines.push_back(std::to_string(rels) + " relationship" + (rels > 1 ? "s" : ""));
    }
    std::string markdown;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        markdown += (i ? "\n" : "") + lines[i];
    }
    return Hover { markdown, at->span };
}

std::vector<Completion> completions(std::string_view text, std::size_t offset,
    const dsl::ParseResult& result, const LibraryContext* libraries)
{
    complete::Result found = complete::complete(text, offset, result, libraries);
    std::vector<Completion> out;
    out.reserve(found.items.size());
    for (auto& item : found.items) {
        Completion c;
        switch (item.kind) {
        case complete::ItemKind::Keyword:
            c.kind = "keyword";
            break;
        case complete::ItemKind::Element:
        case complete::ItemKind::Scenario:
            c.kind = "element";
            break;
        case complete::ItemKind::Line:
            c.kind = "line";
            break;
        case complete::ItemKind::Kind:
        case complete::ItemKind::RelationshipKind:
            c.kind = "kind";
            break;
        case complete::ItemKind::StyleKey:
        case complete::ItemKind::Fact:
            c.kind = "property";
            break;
        case complete::ItemKind::Snippet:
            c.kind = "snippet";
            break;
        default:
            c.kind = "value";
            break;
        }
        if (!item.detail.empty()) {
            c.detail = std::move(item.detail);
        }
        if (!item.insert.empty()) {
            c.insert_text = std::move(item.insert);
        }
        if (!item.filter.empty()) {
            c.filter_text = std::move(item.filter);
        }
        c.label = std::move(item.label);
        c.replace = found.replace;
        out.push_back(std::move(c));
    }
    return out;
}

} // namespace dd::lsp
