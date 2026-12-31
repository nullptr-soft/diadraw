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
#include <vector>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/names.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"

#include "editor_detail.hpp"

namespace dd::editor {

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
    const std::optional<std::string>& shape, const NameSet& others)
{
    // A library kind (`alias:kind`) names its elements after the kind, not the alias.
    std::string base(kind_name(kind));
    ElementId id = model.fresh_element_id(base, parent, others);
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

Operation connect_operation(const Model& model, const Endpoint& source, const Endpoint& target,
    const std::optional<std::string>& label, const std::vector<LineConnection>& connections,
    const KindBaseResolver& bases)
{
    Endpoint from = source, to = target;
    // The line kind its library draws between the two ends' kinds (`connects`): the first that
    // takes them as drawn, else the first that takes them the other way round, and the line then
    // runs from the target (from the comment a line attaches, from the entity that takes part).
    std::optional<std::string> kind;
    if (!connections.empty()) {
        KindBaseResolver fallback;
        const KindBaseResolver& resolve_bases
            = bases ? bases : (fallback = library::builtin_kind_bases(model.libraries));
        auto lineage = [&](const Endpoint& end) {
            const Element* e = end.relationship ? nullptr : model.elements.find(end.element);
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

namespace detail {

    std::optional<ElementId> named_instead(
        const Model& model, std::string_view scope, const RelationshipId& line)
    {
        // As for something declared there, whatever its own name.
        if (auto nested = model.element_named_instead(std::string(scope) + ".", line)) {
            return nested;
        }
        // The text cannot give a line the name of an element at the top level, so this only guards
        // a model made otherwise.
        return model.elements.contains(line) ? std::optional(line) : std::nullopt;
    }

    std::optional<MisreadEnd> misread_end(
        const Model& model, const View& view, const Relationship& line)
    {
        for (const Endpoint* end : { &line.source, &line.target }) {
            if (!end->relationship) {
                continue;
            }
            if (auto element = named_instead(model, view.names_from(), *end->relationship)) {
                return MisreadEnd { *end->relationship, std::move(*element) };
            }
        }
        return std::nullopt;
    }

} // namespace detail

namespace {

    /// The error for a name that cannot be an identifier.
    Error not_a_name(std::string_view name)
    {
        return Error { "\"" + std::string(name)
            + "\" is not a name: use letters, digits and _, not starting with a digit" };
    }

} // namespace

/// Why relationship `existing` cannot be given `name` (nothing: derive its id from the ends).
std::optional<Error> relationship_name_problem(
    const Model& model, const Relationship& existing, const std::optional<std::string>& name)
{
    // A line that a line ends on, or that an element is on, is written there by its name.
    if (!name && name_of(existing)) {
        if (auto by = model.named_by(existing.id)) {
            return Error { "\"" + *by + "\" names this line, so it keeps a name" };
        }
    }
    // A route or a connector finds a line by its ends only when no other line joins them, and when
    // the view's names reach what they are on.
    if (!name && name_of(existing)) {
        const bool parallel = dsl::LineNamer(model).lines_between(existing) > 1;
        for (const auto& view : model.views) {
            if (std::ranges::none_of(view.hints, [&](const LayoutHint& hint) {
                    const RelationshipId* line = hint_line(hint);
                    return line && *line == existing.id;
                })) {
                continue;
            }
            const std::string routes
                = "View \"" + view.id + "\" routes or connects this line, and ";
            if (parallel) {
                return Error { routes + "other lines join its ends, so it keeps a name" };
            }
            if (auto end = detail::misread_end(model, view, existing)) {
                return Error { routes + "\"" + end->line + "\", which it ends on, is the element \""
                    + end->element + "\" there, so it keeps a name" };
            }
        }
    }
    if (!name || name == name_of(existing)) {
        return std::nullopt;
    }
    if (!dsl::is_identifier(*name)) {
        return not_a_name(*name);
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
    if (model.is_kind_name(*name)) {
        return Error { "\"" + *name + "\" is a kind's name: name the line otherwise" };
    }
    // A hint that names a line by its ends says the line it ends on by its name.
    for (const auto& view : model.views) {
        const bool hinted = std::ranges::any_of(view.hints, [&](const LayoutHint& hint) {
            const RelationshipId* id = hint_line(hint);
            const Relationship* line = id ? model.relationships.find(*id) : nullptr;
            return line && !name_of(*line)
                && (line->source.relationship == existing.id
                    || line->target.relationship == existing.id);
        });
        if (!hinted) {
            continue;
        }
        if (auto element = detail::named_instead(model, view.names_from(), *name)) {
            return Error { "View \"" + view.id
                + "\" routes or connects a line that ends on this one, and \"" + *name
                + "\" is the element \"" + *element
                + "\" there: use another name, or name that line first" };
        }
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
        rename = dsl::LineNamer(model).rederive_ids(
            { { relationship.id, name.value_or(std::string()) } });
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

std::optional<Error> decoration_name_problem(
    const Model& model, const View& view, std::size_t index, std::string_view name)
{
    if (index >= view.decorations.size()) {
        return std::nullopt;
    }
    const Decoration& decoration = view.decorations[index];
    if (name == decoration.name.value_or(std::string())) {
        return std::nullopt;
    }
    if (name.empty()) {
        const DecorationEnd end { *decoration.name, true };
        if (decoration.kind != DecorationKind::Arrow
            && std::ranges::any_of(view.decorations,
                [&](const Decoration& d) { return d.from == end || d.to == end; })) {
            return Error { "An arrow ends at \"" + end.id + "\", so it keeps a name" };
        }
        return std::nullopt;
    }
    if (!dsl::is_identifier(name)) {
        return not_a_name(name);
    }
    const std::string word(decoration_word(decoration.kind));
    if (!dsl::names_decoration(decoration.kind, name)) {
        return Error { "\"" + std::string(name) + "\" says "
            + (name == "size" ? "how large a " + word + " is" : "where a " + word + " goes")
            + ": name it otherwise" };
    }
    if (std::ranges::any_of(
            view.decorations, [&](const Decoration& d) { return d.name == name; })) {
        return Error { "The view already has a decoration named \"" + std::string(name) + "\"" };
    }
    if (auto element = detail::named_instead(model, view.names_from(), std::string(name))) {
        return Error { "\"" + std::string(name) + "\" is the element \"" + *element
            + "\" in this view: name the " + word + " otherwise" };
    }
    return std::nullopt;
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
    return rename.error().message;
}

std::optional<std::string> kind_name_problem(const Model& model, std::string_view kind)
{
    if (kind.find(':') != std::string_view::npos) {
        return std::nullopt; // a library's kind
    }
    if (const auto item = item_named(model, kind)) {
        return "\"" + std::string(kind) + "\" is " + std::string(item->what)
            + "'s name, and a kind's name is not an id";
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
    } else if (auto why = edited.compartments_problem()) {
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
    } else if (auto closed = group_problem(parsed.model, edited, kind_bases(kinds))) {
        out.push_back({ "in", std::move(*closed) });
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

Result<std::optional<Operation>> IdRename::reconnect(
    const RelationshipId& id, End end, const Endpoint& to) const
{
    const Model& model = parsed_.model;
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
        auto source = parsed_.source_map.relationships.find(rid);
        return source == parsed_.source_map.relationships.end() || source->second.id.has_value();
    };
    std::set<std::string, std::less<>> taken;
    for (const auto& r : model.relationships) {
        if (named(r.id)) {
            continue;
        }
        const Endpoint& source = r.id == id ? op.source : r.source;
        const Endpoint& target_end = r.id == id ? op.target : r.target;
        int index = 1;
        while (taken.count(dsl::relationship_id(source, target_end, index))) {
            ++index;
        }
        std::string derived = dsl::relationship_id(source, target_end, index);
        taken.insert(derived);
        if (derived != r.id) {
            op.renames[r.id] = derived;
        }
    }
    return std::optional<Operation> { std::move(op) };
}

namespace detail {

    /// The selected elements and groups, with everything inside the selected groups.
    SelectedElements selected_elements(const Model& model, const Selection& selection)
    {
        // The selected groups with every group inside them.
        std::set<std::string, std::less<>> chosen;
        for (const auto& id : selection.groups) {
            if (model.groups.contains(id)) {
                chosen.insert(id);
            }
        }
        SelectedElements out;
        if (!chosen.empty()) {
            auto within = [&](const std::optional<GroupId>& group) {
                // Bounded: groups from JSON may be parents in a cycle.
                std::size_t steps = 0;
                for (auto g = group; g && steps <= model.groups.size(); ++steps) {
                    if (chosen.contains(*g)) {
                        return true;
                    }
                    const Group* found = model.groups.find(*g);
                    g = found ? found->parent : std::nullopt;
                }
                return false;
            };
            for (const auto& g : model.groups) {
                if (within(g.id)) {
                    out.groups.push_back(g.id);
                }
            }
            chosen.insert(out.groups.begin(), out.groups.end());
        }
        out.elements.assign(selection.elements.begin(), selection.elements.end());
        if (!chosen.empty()) {
            for (const auto& e : model.elements) {
                if (e.group && chosen.contains(*e.group)) {
                    out.elements.push_back(e.id);
                }
            }
        }
        return out;
    }

    std::vector<Operation> remove_decorations(
        const View& view, const std::vector<std::size_t>& going)
    {
        std::vector<Operation> out;
        std::vector<std::size_t> arrows;
        std::vector<std::size_t> others;
        for (auto it = going.rbegin(); it != going.rend(); ++it) {
            (view.decorations[*it].kind == DecorationKind::Arrow ? arrows : others).push_back(*it);
        }
        for (std::size_t i : arrows) {
            out.emplace_back(op::RemoveDecoration { view.id, i });
        }
        for (std::size_t i : others) {
            // Each arrow removed below `i` moved it up by one.
            const auto below = static_cast<std::size_t>(
                std::count_if(arrows.begin(), arrows.end(), [&](std::size_t a) { return a < i; }));
            out.emplace_back(op::RemoveDecoration { view.id, i - below });
        }
        return out;
    }

} // namespace detail

std::optional<Operation> delete_operation(
    const Model& model, const Selection& selection, std::string_view view)
{
    // The selected elements, then the selected groups' elements, and those groups.
    const detail::SelectedElements chosen = detail::selected_elements(model, selection);
    const std::vector<ElementId>& elements = chosen.elements;
    const std::vector<GroupId>& removed_groups = chosen.groups;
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
        for (auto& id : model.removed_with(root)) {
            doomed.insert(std::move(id));
        }
    }
    op::Batch batch;
    // The decorations first: an element's removal takes those attached to it, which would renumber
    // them.
    if (const View* v = selection.decorations.empty() ? nullptr : model.views.find(view)) {
        batch.operations = detail::remove_decorations(*v,
            decorations_going(
                *v,
                [&](std::size_t i, const Decoration&) {
                    return std::ranges::find(selection.decorations, i)
                        != selection.decorations.end();
                },
                [](std::string_view) { return false; }));
    }
    // A line on another selected line goes with that one, so it is not removed again.
    auto taken = [&](const Relationship& r) {
        if (!r.source.relationship && !r.target.relationship) {
            return false;
        }
        return std::any_of(selection.relationships.begin(), selection.relationships.end(),
            [&](const RelationshipId& other) {
                return other != r.id && model.ends_on(r.id, other);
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
        by_depth.emplace_back(depth(*g), *g);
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
