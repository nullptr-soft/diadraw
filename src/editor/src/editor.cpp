// Elements and lines: the operations that create, connect, rename, reconnect and delete them, and
// the problems of a field an edit would write. Port of packages/editor/src/index.ts.

#include "diadraw/editor/editor.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/names.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"

#include "editor_detail.hpp"

namespace dd::editor {

namespace {

    /// Whether a step of `steps` (frames and coregions included) is a message named `name`.
    bool names_message(const std::vector<SequenceItem>& steps, std::string_view name)
    {
        return std::any_of(steps.begin(), steps.end(), [&](const SequenceItem& item) {
            if (const auto* m = std::get_if<SequenceMessage>(&item)) {
                return m->name && *m->name == name;
            }
            if (const auto* f = std::get_if<SequenceFrame>(&item)) {
                return std::any_of(f->sections.begin(), f->sections.end(),
                    [&](const FrameSection& s) { return names_message(s.items, name); });
            }
            if (const auto* c = std::get_if<SequenceCoregion>(&item)) {
                return names_message(c->items, name);
            }
            return false;
        });
    }

} // namespace

namespace detail {

    bool id_taken(const Model& model, std::string_view id)
    {
        const std::string_view name = last_name(id);
        // The text refuses a kind's name at any level, judged on the last part of the id.
        if (model.elements.contains(id) || model.scenarios.contains(id)
            || model.relationships.contains(id) || is_kind_name(model, name)) {
            return true;
        }
        if (std::any_of(model.styles.begin(), model.styles.end(),
                [&](const StyleRule& r) { return r.kind == id; })) {
            return true;
        }
        return std::any_of(model.scenarios.begin(), model.scenarios.end(),
            [&](const Scenario& sc) { return names_message(sc.steps, name); });
    }

} // namespace detail

ElementId fresh_element_id(
    const Model& model, std::string_view base, const std::optional<ElementId>& parent)
{
    std::string local;
    for (char c : base) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
            || c == '_') {
            local.push_back(c);
        }
    }
    if (local.empty()) {
        local = "node";
    }
    std::string prefix = parent ? *parent + "." : "";
    for (int n = 1;; ++n) {
        std::string id = prefix + local + std::to_string(n);
        if (!detail::id_taken(model, id)) {
            return id;
        }
    }
}

std::string new_element_name(const ElementId& id, std::string_view kind_label, bool hide_name)
{
    if (hide_name) {
        return std::string(last_name(id));
    }
    std::string label(kind_label.empty() ? std::string_view(last_name(id)) : kind_label);
    // "Accept event action" reads "accept event action" in a sentence. A label that is a name, or
    // starts with one, keeps its first capital: its first word has a capital past its first letter
    // ("BigQuery", "UML class"), a later word is capitalised ("Cloud Run", "Google Cloud product"),
    // or every later word but a joining word starts with a capital ("Cloud SQL", "Backup for GKE").
    // What makes it a sentence is a later word in lower case that is not a joining word
    // ("Food ordering AI agent"). (The labels are English, as "New" is.)
    auto upper = [](char c) { return c >= 'A' && c <= 'Z'; };
    auto lower = [](char c) { return c >= 'a' && c <= 'z'; };
    auto is_name = [&](std::string_view s) {
        static constexpr std::string_view kJoining[]
            = { "a", "an", "and", "as", "by", "for", "in", "of", "on", "or", "the", "to", "with" };
        const std::size_t first_end = std::min(s.find(' '), s.size());
        if (std::ranges::any_of(s.substr(1, first_end - 1), upper)) {
            return true;
        }
        bool capital_word
            = false; // a later word that starts with a capital, not a joining word alone
        bool all_capitals = true;
        for (std::size_t at = first_end; at < s.size();) {
            const std::size_t start = at + 1;
            const std::size_t end = std::min(s.find(' ', start), s.size());
            const std::string_view word = s.substr(start, end - start);
            at = end;
            if (word.empty()) {
                continue;
            }
            if (upper(word[0]) && std::ranges::any_of(word, lower)) {
                return true;
            }
            if (upper(word[0])) {
                capital_word = true;
            } else if (std::ranges::find(kJoining, word) == std::ranges::end(kJoining)) {
                all_capitals = false;
            }
        }
        return capital_word && all_capitals;
    };
    if (!label.empty() && upper(label[0]) && !is_name(label)) {
        label[0] = ascii_lower(label[0]);
    }
    return "New " + label;
}

Created create_operation(const Model& model, const std::string& kind,
    const std::optional<ElementId>& parent, const std::optional<std::string>& name,
    const std::optional<std::string>& shape)
{
    // A library kind (`alias:kind`) names its elements after the kind, not the alias.
    std::string base(kind_name(kind));
    ElementId id = fresh_element_id(model, base, parent);
    Element e = make_element(id, kind, name.value_or("New " + base), parent);
    if (!shape) {
        return { id, op::AddElement { std::move(e) } };
    }
    // A shape is a look: the element's own style block draws it.
    StyleRule rule { StyleTarget::Elements, id, std::nullopt, { } };
    rule.style.set("shape", *shape);
    return { id,
        op::Batch { { op::AddElement { std::move(e) },
            op::AddStyleRule { std::move(rule), std::nullopt } } } };
}

namespace {

    /// Whether an element of `lineage` (its kind and those it is built on) is of a kind on `side`
    /// of a connection; an empty side takes any element.
    bool takes(const std::vector<std::string>& lineage, const std::vector<std::string>& side)
    {
        return side.empty() || std::ranges::find_first_of(lineage, side) != lineage.end();
    }

} // namespace

Operation connect_operation(const Model& model, const ElementId& source, const ElementId& target,
    const std::optional<std::string>& label, const std::vector<LineConnection>& connections,
    const KindBaseResolver& bases)
{
    Endpoint from { source }, to { target };
    // The line kind its library draws between the two ends' kinds (`connects`): the first that
    // takes them as drawn, else the first that takes them the other way round, and the line then
    // runs from the target (from the comment a line attaches, from the entity that takes part).
    std::optional<std::string> kind;
    if (!connections.empty()) {
        KindBaseResolver fallback;
        const KindBaseResolver& resolve_bases
            = bases ? bases : (fallback = library::builtin_kind_bases(model.libraries));
        auto lineage = [&](const ElementId& id) {
            const Element* e = model.elements.find(id);
            return e ? kind_lineage(model.kinds, e->kind, resolve_bases)
                     : std::vector<std::string> { };
        };
        const std::vector<std::string> sources = lineage(source), targets = lineage(target);
        for (const auto& c : connections) {
            if (takes(sources, c.source) && takes(targets, c.target)) {
                kind = c.kind;
                break;
            }
        }
        if (!kind) {
            for (const auto& c : connections) {
                if (takes(targets, c.source) && takes(sources, c.target)) {
                    kind = c.kind;
                    std::swap(from, to);
                    break;
                }
            }
        }
    }
    int index = 1;
    while (model.relationships.contains(dsl::relationship_id(from, to, index))) {
        ++index;
    }
    Relationship r = make_relationship(dsl::relationship_id(from, to, index), from, to, label);
    r.kind = std::move(kind);
    return op::AddRelationship { std::move(r) };
}

namespace {

    /// The name a relationship had in the text: its id when that is a name, else nothing (derived).
    std::optional<std::string> name_of(const Relationship& relationship)
    {
        if (dsl::is_identifier(relationship.id)) {
            return relationship.id;
        }
        return std::nullopt;
    }

} // namespace

/// Why relationship `existing` cannot be given `name` (nothing: derive its id from the ends).
std::optional<Error> relationship_name_problem(
    const Model& model, const Relationship& existing, const std::optional<std::string>& name)
{
    // A line that a line ends on, or that an element is on, is written there by its name.
    if (!name && name_of(existing)) {
        if (auto by = named_by(model, existing.id)) {
            return Error { "\"" + *by + "\" names this line, so it keeps a name" };
        }
    }
    // A route or a connector finds a line by its ends only when no other line joins them.
    if (!name && name_of(existing) && dsl::lines_between(model, existing) > 1) {
        for (const auto& view : model.views) {
            for (const auto& hint : view.hints) {
                if (const RelationshipId* line = hint_line(hint); line && *line == existing.id) {
                    return Error { "View \"" + view.id
                        + "\" routes or connects this line, and other lines join its ends, so it "
                          "keeps a name" };
                }
            }
        }
    }
    if (!name || name == name_of(existing)) {
        return std::nullopt;
    }
    if (!dsl::is_identifier(*name)) {
        return Error { "\"" + *name
            + "\" is not a name: use letters, digits and _, not starting with a digit" };
    }
    if (model.relationships.contains(*name)) {
        return Error { "Another relationship is already named \"" + *name + "\"" };
    }
    // A style block names an element by its id and a line by its name, so the two differ.
    if (model.elements.contains(*name)) {
        return Error { "An element is already named \"" + *name + "\"" };
    }
    // A kind's name picks the kind.
    if (*name == kTagKeyword) {
        return Error { "\"tag\" starts a tag in a selector: name the line otherwise" };
    }
    if (is_kind_name(model, *name)) {
        return Error { "\"" + *name + "\" is a kind's name: name the line otherwise" };
    }
    return std::nullopt;
}

Result<std::optional<Operation>> update_relationship_operation(const Model& model,
    const Relationship& relationship, const std::optional<std::string>& name,
    RelationshipId* renamed)
{
    const Relationship* existing = model.relationships.find(relationship.id);
    if (!existing) {
        return fail("Relationship \"", relationship.id, "\" not found");
    }
    if (renamed) {
        *renamed = relationship.id;
    }
    if (relationship.kind && relationship.kind != existing->kind) {
        if (auto clash = kind_name_problem(model, *relationship.kind)) {
            return Error { std::move(*clash) };
        }
    }
    std::optional<std::string> was = name_of(*existing);

    op::RenameRelationships rename;
    RelationshipId id = relationship.id;
    if (name != was) {
        if (auto problem = relationship_name_problem(model, *existing, name)) {
            return *problem;
        }
        // Ids as reading the text back gives them: names stay, derived ids count the lines between
        // the same ends declared before them.
        rename = dsl::rederive_relationship_ids(
            model, { { relationship.id, name.value_or(std::string()) } });
        for (const auto& r : rename.renames) {
            if (r.from == relationship.id) {
                id = r.to;
            }
        }
    }
    Relationship updated = relationship;
    updated.id = id;
    Relationship renamed_existing = *existing;
    renamed_existing.id = id;
    std::vector<Operation> steps;
    if (!rename.renames.empty()) {
        steps.emplace_back(std::move(rename));
    }
    if (!(updated == renamed_existing)) {
        steps.emplace_back(op::UpdateRelationship { std::move(updated) });
    }
    if (renamed) {
        *renamed = id;
    }
    if (steps.empty()) {
        return std::optional<Operation> { };
    }
    if (steps.size() == 1) {
        return std::optional<Operation> { std::move(steps.front()) };
    }
    return std::optional<Operation> { Operation { op::Batch { std::move(steps) } } };
}

std::optional<std::string> element_id_problem(std::string_view source,
    const dsl::ParseResult& parsed, const ElementId& id, std::string_view local_id)
{
    // A dry run of the rename: it patches a copy of the text and reads it back, only for a name
    // that passes the cheap checks before it.
    auto rename = rename_element(source, parsed, id, local_id);
    if (rename) {
        return std::nullopt;
    }
    return std::move(rename.error().message);
}

std::optional<std::string> kind_name_problem(const Model& model, std::string_view kind)
{
    if (kind.find(':') != std::string_view::npos) {
        return std::nullopt; // a library's kind
    }
    auto problem = [&](std::string_view what) {
        return "\"" + std::string(kind) + "\" is " + std::string(what)
            + "'s name, and a kind's name is not an id";
    };
    for (const auto& e : model.elements) {
        if (last_name(e.id) == kind) {
            return problem("an element");
        }
    }
    for (const auto& s : model.scenarios) {
        if (last_name(s.id) == kind) {
            return problem("a scenario");
        }
    }
    if (model.relationships.contains(kind)) {
        return problem("a line");
    }
    return std::nullopt;
}

std::vector<FieldProblem> element_problems(std::string_view source, const dsl::ParseResult& parsed,
    const Element& edited, std::string_view local_id, const KindResolver& kinds)
{
    std::vector<FieldProblem> out;
    if (!parsed.model.elements.contains(edited.id)) {
        return out;
    }
    if (auto problem = element_id_problem(source, parsed, edited.id, local_id)) {
        out.push_back({ "id", std::move(*problem) });
    }
    auto name_problem = [](std::string_view what, const std::string& value) {
        return "\"" + value + "\" is not a " + std::string(what)
            + ": use letters, digits and _, or alias:name from a library";
    };
    if (edited.kind.empty()) {
        out.push_back(
            { "kind", "Every element has a kind: container, person, or one from a library" });
    } else if (!is_qualified_name(edited.kind)) {
        out.push_back({ "kind", name_problem("kind", edited.kind) });
    } else if (const Element* was = parsed.model.elements.find(edited.id);
        was && was->kind != edited.kind) {
        if (auto clash = kind_name_problem(parsed.model, edited.kind)) {
            out.push_back({ "kind", std::move(*clash) });
        }
    }
    if (edited.shape && !is_qualified_name(*edited.shape)) {
        out.push_back({ "shape", name_problem("shape", *edited.shape) });
    }
    if (edited.style) {
        if (auto why = inline_style_problem(*edited.style)) {
            out.push_back({ "style", std::move(*why) });
        }
    }
    if (auto why = attachment_problem(parsed.model, edited)) {
        out.push_back({ "on", std::move(*why) });
    }
    const auto styled = std::find_if(edited.compartments.begin(), edited.compartments.end(),
        [](const Compartment& c) { return is_element_style_key(c.name); });
    if (styled != edited.compartments.end()) {
        out.push_back({ "compartments",
            "\"" + styled->name + "\" is a style key: an element's look goes in its Style field" });
    } else if (auto why = compartments_problem(edited)) {
        out.push_back({ "compartments", std::move(*why) });
    } else if (const Element* was = parsed.model.elements.find(edited.id);
        was && (was->compartments != edited.compartments || was->kind != edited.kind)) {
        // A line in a compartment the kind lacks: the text would refuse it.
        if (auto names = library::kind_compartments(parsed.model.kinds, edited.kind, kinds)) {
            const std::string_view drawn
                = library::table_drawn(parsed.model.kinds, edited.kind, kinds);
            for (const auto& c : edited.compartments) {
                if (!drawn.empty()
                    || std::find(names->begin(), names->end(), c.name) == names->end()) {
                    out.push_back({ "compartments",
                        no_compartment_message(edited.kind, c.name, *names, drawn) });
                    break;
                }
            }
        }
    }
    if (auto why = membership_problem(parsed.model, edited.id, edited.member_of, Member::Element)) {
        out.push_back({ "in", std::move(*why) });
    }
    return out;
}

std::vector<FieldProblem> relationship_problems(
    const Model& model, const Relationship& edited, const std::optional<std::string>& name)
{
    std::vector<FieldProblem> out;
    const Relationship* existing = model.relationships.find(edited.id);
    if (!existing) {
        return out;
    }
    if (auto problem = relationship_name_problem(model, *existing, name)) {
        out.push_back({ "name", std::move(problem->message) });
    }
    if (edited.kind && !is_qualified_name(*edited.kind)) {
        out.push_back({ "kind", "A kind is a name, such as async or uml:inherits" });
    } else if (edited.kind && edited.kind != existing->kind) {
        if (auto clash = kind_name_problem(model, *edited.kind)) {
            out.push_back({ "kind", std::move(*clash) });
        }
    }
    if (edited.style) {
        if (auto why = inline_style_problem(*edited.style)) {
            out.push_back({ "style", std::move(*why) });
        }
    }
    if (auto why = membership_problem(model, edited.id, edited.member_of, Member::Line)) {
        out.push_back({ "in", std::move(*why) });
    }
    return out;
}

Result<std::optional<Operation>> reconnect_operation(
    const dsl::ParseResult& parsed, const RelationshipId& id, End end, const Endpoint& to)
{
    const Model& model = parsed.model;
    const Relationship* existing = model.relationships.find(id);
    if (!existing) {
        return Error { "Relationship \"" + id + "\" not found" };
    }
    op::ReconnectRelationship op { id, existing->source, existing->target, { } };
    (end == End::Source ? op.source : op.target) = to;
    if (op.source == existing->source && op.target == existing->target) {
        return std::optional<Operation> { };
    }
    // Derive every unnamed id again in declaration order, as reading the text back will: the moved
    // line takes its new endpoints' id, and parallel lines on either pair may renumber.
    auto named = [&](const RelationshipId& rid) {
        auto source = parsed.source_map.relationships.find(rid);
        return source == parsed.source_map.relationships.end() || source->second.id.has_value();
    };
    std::set<std::string, std::less<>> taken;
    for (const auto& r : model.relationships) {
        if (named(r.id)) {
            continue;
        }
        const Endpoint& source = r.id == id ? op.source : r.source;
        const Endpoint& target = r.id == id ? op.target : r.target;
        int index = 1;
        while (taken.count(dsl::relationship_id(source, target, index))) {
            ++index;
        }
        std::string derived = dsl::relationship_id(source, target, index);
        taken.insert(derived);
        if (derived != r.id) {
            op.renames[r.id] = derived;
        }
    }
    return std::optional<Operation> { std::move(op) };
}

std::optional<Operation> delete_operation(
    const Model& model, const Selection& selection, std::string_view view)
{
    // The selected groups with every group inside them.
    std::set<std::string, std::less<>> doomed_groups;
    for (const auto& id : selection.groups) {
        if (model.groups.contains(id)) {
            doomed_groups.insert(id);
        }
    }
    std::vector<GroupId> removed_groups;
    if (!doomed_groups.empty()) {
        auto within = [&](const std::optional<GroupId>& group) {
            // Bounded: groups from JSON may be parents in a cycle.
            std::size_t steps = 0;
            for (auto g = group; g && steps <= model.groups.size(); ++steps) {
                if (doomed_groups.count(*g)) {
                    return true;
                }
                const Group* found = model.groups.find(*g);
                g = found ? found->parent : std::nullopt;
            }
            return false;
        };
        for (const auto& g : model.groups) {
            if (within(g.id)) {
                removed_groups.push_back(g.id);
            }
        }
        doomed_groups.insert(removed_groups.begin(), removed_groups.end());
    }
    std::vector<ElementId> elements; // the selected elements, then the selected groups' elements
    elements.reserve(selection.elements.size());
    for (const auto& id : selection.elements) {
        elements.push_back(id);
    }
    if (!doomed_groups.empty()) {
        for (const auto& e : model.elements) {
            if (e.group && doomed_groups.count(*e.group)) {
                elements.push_back(e.id);
            }
        }
    }
    std::set<std::string, std::less<>> selected;
    for (const auto& id : elements) {
        if (model.elements.contains(id)) {
            selected.insert(id);
        }
    }
    auto covered = [&](const ElementId& id) {
        const Element* e = model.elements.find(id);
        for (auto p = e ? e->parent : std::nullopt; p;) {
            if (selected.count(*p)) {
                return true;
            }
            const Element* parent = model.elements.find(*p);
            p = parent ? parent->parent : std::nullopt;
        }
        return false;
    };
    // Roots in selection order (as the TypeScript Set keeps them).
    std::vector<ElementId> roots;
    std::set<std::string, std::less<>> seen;
    for (const auto& id : elements) {
        if (selected.count(id) && !seen.count(id) && !covered(id)) {
            roots.push_back(id);
            seen.insert(id);
        }
    }
    // A root that an earlier root removes (it is attached to that one) is not removed again.
    std::set<std::string, std::less<>> doomed;
    std::vector<ElementId> removed_roots;
    for (const auto& root : roots) {
        if (doomed.count(root)) {
            continue;
        }
        removed_roots.push_back(root);
        for (auto& id : removed_with(model, root)) {
            doomed.insert(std::move(id));
        }
    }
    op::Batch batch;
    // The decorations first, the last one first, so that each index still names its decoration.
    if (const View* v = selection.decorations.empty() ? nullptr : model.views.find(view)) {
        std::vector<std::size_t> indices;
        indices.reserve(selection.decorations.size());
        for (std::size_t i : selection.decorations) {
            if (i < v->decorations.size()) {
                indices.push_back(i);
            }
        }
        std::sort(indices.begin(), indices.end(), std::greater<>());
        indices.erase(std::unique(indices.begin(), indices.end()), indices.end());
        for (std::size_t i : indices) {
            batch.operations.emplace_back(op::RemoveDecoration { v->id, i });
        }
    }
    // A line on another selected line goes with that one, so it is not removed again.
    auto taken = [&](const Relationship& r) {
        if (!r.source.relationship && !r.target.relationship) {
            return false;
        }
        return std::any_of(selection.relationships.begin(), selection.relationships.end(),
            [&](const RelationshipId& other) {
                return other != r.id && ends_on(model, r.id, other);
            });
    };
    for (const auto& rid : selection.relationships) {
        const Relationship* r = model.relationships.find(rid);
        if (r && !taken(*r) && !doomed.count(r->source.element)
            && !doomed.count(r->target.element)) {
            batch.operations.emplace_back(op::RemoveRelationship { rid });
        }
    }
    for (const auto& id : removed_roots) {
        batch.operations.emplace_back(op::RemoveElement { id });
    }
    // Emptied now, innermost first: a group goes once the groups in it are gone.
    auto depth = [&](const GroupId& id) {
        std::size_t d = 0;
        for (const Group* g = model.groups.find(id); g && g->parent && d <= model.groups.size();
            ++d) {
            g = model.groups.find(*g->parent);
        }
        return d;
    };
    // Of siblings, the later one first: removing a block renumbers the later ones of its name.
    std::vector<std::pair<std::size_t, GroupId>> by_depth;
    by_depth.reserve(removed_groups.size());
    for (auto g = removed_groups.rbegin(); g != removed_groups.rend(); ++g) {
        by_depth.emplace_back(depth(*g), std::move(*g));
    }
    std::stable_sort(by_depth.begin(), by_depth.end(),
        [](const auto& a, const auto& b) { return a.first > b.first; });
    for (auto& [d, g] : by_depth) {
        batch.operations.emplace_back(op::RemoveGroup { std::move(g) });
    }
    if (batch.operations.empty()) {
        return std::nullopt;
    }
    if (batch.operations.size() == 1) {
        return batch.operations.front();
    }
    return Operation { std::move(batch) };
}

} // namespace dd::editor
