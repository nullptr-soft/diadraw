// The lowering of a text (lowering.hpp), phase by phase. Names: the ids a text writes resolved to
// elements and lines, with the `in`, `on` and cut-short clauses that wait for them.

#include "lowering.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dd::dsl::lowering {

std::optional<std::string> Lowering::look_owner(const std::vector<std::string>& scope,
    const std::vector<NodeType>& owners, const Node& stmt, const Node* body)
{
    const Lexeme* found = token_at(stmt.from);
    if (!found) {
        return std::nullopt;
    }
    std::vector<std::string> path = scope;
    const Lexeme* prev = found != tokens_->data() ? found - 1 : nullptr;
    if (prev && line_of(prev->from) == line_of(found->from)
        && !(prev->kind == Lexeme::Kind::Punct && token_text(prev) == "{")) {
        // After something on the same line: only a declaration's look, written without braces.
        const Node* before = nullptr;
        if (body) {
            for (const auto& c : body->children) {
                if (c.to > found->from) {
                    break;
                }
                before = &c;
            }
        }
        const Node* name = before && before->type == NodeType::ElementDecl
            ? before->child(NodeType::Name)
            : nullptr;
        if (!name || before->to != prev->to) {
            return std::nullopt;
        }
        path.emplace_back(text(*name));
        return join(path, ".");
    }
    if (!owners.empty() && owners.back() != NodeType::ElementDecl) {
        return std::nullopt;
    }
    return join(path, ".");
}

const Node* Lowering::root_anchor(const Node& node) const
{
    const Node* first = node.first_child();
    return first && first->type == NodeType::Punct && text(*first) == "." ? first : nullptr;
}

std::optional<std::vector<std::string>> Lowering::qualified(const Node* node) const
{
    if (!node) {
        return std::nullopt;
    }
    std::vector<std::string> out;
    if (root_anchor(*node)) {
        out.emplace_back(); // `.db`: from the top level (is_root_anchored)
    }
    for (const Node* id : node->all(NodeType::Identifier)) {
        out.emplace_back(text(*id));
    }
    return out;
}

std::optional<Endpoint> Lowering::resolve(
    const std::vector<std::string>& path, const std::vector<std::string>& scope) const
{
    if (is_root_anchored(path)) {
        std::string id = join(std::vector<std::string>(path.begin() + 1, path.end()), ".");
        return result_.model.elements.contains(id) ? std::optional(Endpoint { std::move(id) })
                                                   : std::nullopt;
    }
    for (std::size_t i = scope.size() + 1; i-- > 0;) {
        std::vector<std::string> full(
            scope.begin(), scope.begin() + static_cast<std::ptrdiff_t>(i));
        full.insert(full.end(), path.begin(), path.end());
        std::string id = join(full, ".");
        if (result_.model.elements.contains(id)) {
            return Endpoint { std::move(id) };
        }
    }
    return std::nullopt;
}

bool Lowering::library_spelled(const Node& node) const
{
    const Node* punct = node.child(NodeType::Punct);
    return punct && text(*punct) == ":";
}

std::string Lowering::not_an_element(const Node& node) const
{
    const std::string name = written(node);
    const Node* first = node.first_child();
    if (first && used_alias(text(*first))) {
        return "\"" + name + "\" is a library's name, not an element";
    }
    std::string id = name;
    std::replace(id.begin(), id.end(), ':', '.');
    return "\"" + name + "\" is not an element's id: a dot joins an element's id, as in " + id
        + ", and a colon follows a library's alias";
}

/// The element the name in `node` stands for, seen from `scope`, or nothing once it has reported
/// why there is none. With `lines` the message says that a line could be named here too.
std::optional<ElementId> Lowering::resolve_element(
    const Node& node, const std::vector<std::string>& scope, bool lines)
{
    auto path = qualified(&node);
    if (!path || path->empty()) {
        return std::nullopt;
    }
    if (dotted_library_names_.contains(node.from)) {
        return std::nullopt; // reported as the old spelling
    }
    if (library_spelled(node)) {
        report(Severity::Error, span(node), not_an_element(node));
        return std::nullopt;
    }
    auto found = resolve(*path, scope);
    if (!found) {
        report(Severity::Error, span(node), unknown_element(written(node), scope, false, lines));
        return std::nullopt;
    }
    referenced(node, *found);
    return found->element;
}

void Lowering::report_repeats(
    std::span<const Node* const> clauses, std::size_t counted, std::string_view keyword)
{
    for (std::size_t i = 1; i < clauses.size(); ++i) {
        report(Severity::Warning, span(*clauses[i]),
            "`" + std::string(keyword) + "` is already set"
                + (i <= counted ? " here; the last one wins" : " above; remove one"));
    }
}

bool Lowering::on_names_line(const Node& value, const std::vector<std::string>& scope) const
{
    if (line_names_.empty()) {
        return false;
    }
    auto path = qualified(&value);
    return path && path->size() == 1 && names_a_line(path->front()) && !resolve(*path, scope);
}

void Lowering::resolve_on(const PendingOn& pending)
{
    struct Target {
        std::size_t clause;
        std::optional<ElementId> host;
        std::optional<RelationshipId> line;
    };
    std::vector<Target> targets; // the clauses that name something the element can be on
    for (std::size_t i = 0; i < pending.clauses.size(); ++i) {
        const Node& value = *pending.clauses[i]->last_child();
        if (on_names_line(value, pending.scope)) {
            if (auto line = on_line_target(value)) {
                targets.push_back({ i, std::nullopt, std::move(line) });
            }
        } else if (auto host = on_target(pending.element, value, pending.scope)) {
            targets.push_back({ i, std::move(host), std::nullopt });
        }
    }
    // The last one that makes no loop of attachments counts.
    const Target* counted = nullptr;
    for (auto t = targets.rbegin(); t != targets.rend() && !counted; ++t) {
        if (!t->host
            || !attached_to(*t->host, pending.element, *pending.clauses[t->clause]->last_child())) {
            counted = &*t;
        }
    }
    report_repeats(pending.clauses, counted ? counted->clause : pending.clauses.size() - 1, "on");
    const Element* e = model().elements.find(pending.element);
    if (!counted || !e) {
        return;
    }
    // An element is on an element or on a line, never both.
    Element updated = *e;
    updated.on = counted->host;
    updated.on_relationship = counted->line;
    model().elements.set(pending.element, std::move(updated));
}

std::optional<ElementId> Lowering::on_target(
    const ElementId& element, const Node& value, const std::vector<std::string>& scope)
{
    auto host = resolve_element(value, scope, true); // an unknown name is reported
    if (!host) {
        return std::nullopt;
    }
    if (is_within(*host, element)) {
        report(Severity::Error, span(value),
            "An element cannot be attached to itself or to what it contains");
        return std::nullopt;
    }
    return host;
}

bool Lowering::attached_to(const ElementId& host, const ElementId& element, const Node& value)
{
    for (std::optional<ElementId> at = host; at;) {
        if (*at == element) {
            report(Severity::Error, span(value),
                "\"" + host + "\" is attached to \"" + element
                    + "\" already, so this cannot be attached to it");
            return true;
        }
        const Element* next = model().elements.find(*at);
        if (!next) {
            return false;
        }
        at = next->on;
    }
    return false;
}

std::vector<ElementId> Lowering::groups_in(const Node& clause,
    const std::vector<std::string>& scope, std::string_view id, std::span<const FactSpec> facts,
    std::string_view owner)
{
    std::vector<ElementId> out;
    bool fact_value = false; // the next name is the value of a fact written after the list
    std::vector<std::string_view> fact_names; // for a name close to a fact's, once per clause
    for (const auto& f : facts) {
        fact_names.push_back(f.name);
    }
    for (const Node* name : clause.all(NodeType::QualifiedName)) {
        if (std::exchange(fact_value, false)) {
            continue;
        }
        // A fact's name (or one close to it) first, which few groups' names are: the path only
        // then.
        if (!facts.empty()) {
            const std::string_view word = text(*name);
            const FactSpec* spec = find_fact_spec(facts, word);
            const std::optional<std::string> near = spec ? std::nullopt : closest(word, fact_names);
            if (spec || near) {
                if (auto path = qualified(name);
                    path && path->size() == 1 && !resolve(*path, scope)) {
                    if (spec) {
                        report(Severity::Error, span(*name),
                            "`" + spec->name + "` is a fact of " + std::string(owner)
                                + ": write it before `in`");
                        // Its value is no group: skipped, as the error says what it is.
                        fact_value = spec->type != FactType::Text;
                    } else {
                        // A guess: the next name is still read as a group, and reported if it is
                        // none.
                        report(Severity::Error, span(*name),
                            "Unknown element \"" + std::string(word) + "\"; or write the fact `"
                                + *near + "` before `in`");
                    }
                    continue;
                }
            }
        }
        auto group = resolve_element(*name, scope); // an unknown name is reported
        if (!group) {
            continue;
        }
        if (!id.empty() && (is_within(id, *group) || is_within(*group, id))) {
            report(Severity::Error, span(*name),
                *group == id                ? std::string("An element cannot be in itself")
                    : is_within(id, *group) ? "\"" + std::string(id) + "\" is inside \"" + *group
                        + "\" already; `in` is for a group that does not own it"
                                            : "An element cannot be in what it contains");
            continue;
        }
        if (const Element* g = model().elements.find(*group); g && is_port(g->kind)) {
            report(Severity::Error, span(*name),
                "Port \"" + *group + "\" holds nothing, so nothing can be in it");
            continue;
        }
        // A line can still be in one: it is a set of lines then, and contains no element.
        if (const Element* g = model().elements.find(*group);
            !id.empty() && g && !can_contain(g->kind)) {
            report(Severity::Error, span(*name), cannot_contain(*g, id) + ": remove it from `in`");
            continue;
        }
        if (std::find(out.begin(), out.end(), *group) != out.end()) {
            report(Severity::Warning, span(*name), "\"" + *group + "\" is named twice; remove one");
            continue;
        }
        out.push_back(std::move(*group));
    }
    return out;
}

void Lowering::report_after_in(
    const Node& parent, const Node& c, Severity severity, std::string otherwise)
{
    const bool after_in = &c != &parent.children.front() && (&c - 1)->type == NodeType::In
        && line_of((&c - 1)->from) == line_of(c.from) && c.first_child();
    if (!after_in) {
        report(severity, span(c), std::move(otherwise));
        return;
    }
    pending_cut_short_.push_back(
        { span(c), std::string(text(*c.first_child())), severity, std::move(otherwise) });
}

/// Says what a word after an `in` list means now that every name is known: a group whose name is
/// also a clause's word, which must be spelled longer, or the mistake noted before.
void Lowering::resolve_cut_short(const PendingCutShort& pending)
{
    bool top_level = false;
    const Element* nested = nullptr;
    for (const auto& e : model().elements) {
        if (e.id == pending.word) {
            top_level = true;
        } else if (!nested && e.id.size() > pending.word.size() && e.id.ends_with(pending.word)
            && e.id[e.id.size() - pending.word.size() - 1] == '.') {
            nested = &e;
        }
    }
    if (!top_level && !nested) {
        report(pending.severity, pending.at, pending.otherwise);
        return;
    }
    report(Severity::Error, pending.at,
        "`" + pending.word + "` after the first group of `in` starts a clause: write the group "
            + (top_level
                    ? "from the top level, `" + anchored_at_root(pending.word) + "`"
                    : "by a longer path with a `.`, or from the top level by its whole id, as `"
                        + anchored_at_root(nested->id) + "`"));
}

void Lowering::resolve_in(const PendingIn& pending)
{
    const Element* e = model().elements.find(pending.element);
    if (e && is_port(e->kind)) {
        for (const Node* clause : pending.clauses) {
            report(Severity::Error, span(*clause),
                "A port sits on its owner's edge, so it is in no group: put `in` on its owner");
        }
        return;
    }
    const KnownFacts* facts = e ? &element_known(e->written_kind()) : nullptr;
    std::optional<std::size_t> counted;
    std::vector<ElementId> kept;
    for (std::size_t i = 0; i < pending.clauses.size(); ++i) {
        if (auto groups = groups_in(*pending.clauses[i], pending.scope, pending.element,
                facts ? std::span<const FactSpec>(facts->specs) : std::span<const FactSpec>(),
                e ? std::string_view(e->written_kind()) : std::string_view());
            !groups.empty()) {
            counted = i;
            kept = std::move(groups);
        }
    }
    report_repeats(pending.clauses, counted.value_or(pending.clauses.size() - 1), "in");
    if (!e || !counted) {
        return;
    }
    Element updated = *e;
    updated.member_of = std::move(kept);
    model().elements.set(pending.element, std::move(updated));
}

std::optional<RelationshipId> Lowering::on_line_target(const Node& value)
{
    std::string name = qualified(&value)->front();
    if (!model().relationships.contains(name)) {
        report(Severity::Error, span(value),
            "\"" + name + "\" is a line with an error, so nothing is attached to it");
        return std::nullopt;
    }
    Endpoint line;
    line.relationship = name;
    referenced(value, line);
    return name;
}

std::optional<std::string> Lowering::left_out(
    std::string_view name, const std::vector<std::string>& scope) const
{
    if (left_out_.empty()) {
        return std::nullopt;
    }
    // From the innermost scope outwards, as resolve goes; a name after a dot is the whole id.
    const bool whole = name.starts_with('.');
    const std::string_view path = whole ? name.substr(1) : name;
    const std::size_t depth = whole ? 0 : scope.size();
    for (std::size_t i = depth + 1; i-- > 0;) {
        std::string id;
        for (std::size_t k = 0; k < i; ++k) {
            id += scope[k] + ".";
        }
        // Or an element it is in: `phone.app`, with `phone` left out.
        const std::size_t outer = id.size();
        id += path;
        for (std::size_t end = id.size(); end != std::string::npos && end > outer;
            end = id.rfind('.', end - 1)) {
            const auto it = left_out_.find(std::string_view(id).substr(0, end));
            if (it != left_out_.end()) {
                return "\"" + std::string(path) + "\" is left out, as line "
                    + std::to_string(it->second + 1) + " has an error";
            }
        }
    }
    return std::nullopt;
}

std::string Lowering::unknown_element(
    const std::string& name, const std::vector<std::string>& scope, bool in_model, bool lines)
{
    for (const auto& id : scenario_ids_) {
        if (id == name
            || (id.size() > name.size() && id.ends_with(name)
                && id[id.size() - name.size() - 1] == '.')) {
            return "\"" + name + "\" is a scenario, not an element; a view draws it: view … of "
                + id;
        }
    }
    if (auto why = left_out(name, scope)) {
        return std::move(*why);
    }
    // Renaming an element makes every reference to it unknown at once, so the suggestion is
    // worked out once per name; the names are gathered again only when elements were added.
    // Lowering adds elements and replaces them under the same id (`in`, `on`, …), but never
    // removes or renames one, so the ids stay the same until the count changes. The names are
    // copies: a replaced element frees its id, so views into the ids would dangle.
    const auto& elements = result_.model.elements;
    if (element_names_for_ != elements.size()) {
        element_names_.clear();
        near_element_.clear();
        for (const auto& e : elements) {
            element_names_.push_back(e.id);
            if (auto dot = e.id.rfind('.'); dot != std::string::npos) {
                element_names_.push_back(e.id.substr(dot + 1));
            }
        }
        element_names_for_ = elements.size();
    }
    auto it = near_element_.find(name);
    if (it == near_element_.end()) {
        // Each distinct unknown name costs a pass over every element, so a file with very many
        // (one pasted from elsewhere) gets suggestions for the first ones only.
        std::optional<std::string> near;
        if (near_element_.size() < kMaxElementSuggestions) {
            // A nested element's own name, written where it does not resolve: suggest its full id.
            for (const auto& e : elements) {
                if (e.id.size() > name.size() && e.id.ends_with(name)
                    && e.id[e.id.size() - name.size() - 1] == '.') {
                    near = e.id;
                    break;
                }
            }
            if (!near) {
                near = closest(name, element_names_);
            }
        }
        it = near_element_.emplace(name, std::move(near)).first;
    }
    // A line's name is mentioned only where one can be written and the file names lines.
    const bool line_here = lines && !line_names_.empty();
    lines = line_here && name.find('.') == std::string::npos;
    std::string message
        = std::string(lines ? "Unknown element or line" : "Unknown element") + " \"" + name + "\"";
    if (it->second) {
        return message + "; did you mean " + *it->second + "?";
    }
    if (lines) {
        if (auto near = closest(name, line_names_)) {
            return message + "; did you mean " + *near + "?";
        }
    }
    // `on s.enrol` for a line declared in block `s`: a line is named by its name alone.
    if (auto dot = name.rfind('.'); line_here && dot != std::string::npos
        && names_a_line(std::string_view(name).substr(dot + 1))) {
        return message + "; a line is named by its name alone: " + name.substr(dot + 1);
    }
    if (!in_model || name.find('.') != std::string::npos) {
        return message;
    }
    return message + "; declare it in the model first, as " + name + " = container \"" + name
        + "\"";
}

void Lowering::referenced(const Node& node, const Endpoint& target)
{
    auto& map = result_.source_map;
    std::size_t first = map.reference_parts.size();
    for (const Node& c : node.children) {
        if (c.type == NodeType::Identifier) {
            map.reference_parts.push_back(span(c));
        }
    }
    std::optional<std::uint32_t> anchor;
    if (const Node* dot = root_anchor(node)) {
        anchor = dot->from;
    }
    map.references.push_back({ static_cast<std::uint32_t>(first),
        static_cast<std::uint32_t>(map.reference_parts.size() - first), target, anchor });
}

} // namespace dd::dsl::lowering
