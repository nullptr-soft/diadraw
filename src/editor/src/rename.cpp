// Renaming an element: the operation, where a rename can start in the text, and the text it
// writes. Apart from the other editor sources so a program that only renames (the language
// server) links the rest of the editor only where it uses it.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/line_rows.hpp"
#include "editor_detail.hpp"

#include "group_ids.hpp"

namespace dd::editor {

namespace detail {

    library::LineRows line_rows(const Model& model, const dsl::ParseOptions& options)
    {
        return { model, library::known_manifests(model, options.libraries),
            first_of(options.kind_bases, library::builtin_kind_bases(model.libraries)) };
    }

    std::vector<Element> with_names_followed(const Model& after, const dsl::ParseOptions& options,
        const std::vector<NameChange>& changes, const std::set<ElementId, std::less<>>* only)
    {
        std::map<std::string_view, const NameChange*> changed;
        for (const NameChange& c : changes) {
            if (!c.old.empty() && !c.now.empty() && c.old != c.now) {
                changed.emplace(c.id, &c);
            }
        }
        if (changed.empty() || !after.libraries) {
            return { };
        }
        // What the lines of an element say in one of its compartments.
        struct Names {
            std::map<std::string, std::string, std::less<>> follow; // the old name, the new one
            std::set<std::string, std::less<>> still; // the names of the others they go to
        };
        std::map<std::string_view, std::map<std::string, Names, std::less<>>> of;
        library::LineRows rows = line_rows(after, options);
        for (const Relationship& r : after.relationships) {
            const auto row = rows.of(r);
            if (!row || row->element->imported_from
                || !row->element->compartment_lines(row->compartment)
                || (only && !only->contains(row->element->id))) {
                continue;
            }
            Names& names = of[row->element->id][std::string(row->compartment)];
            if (const auto change = changed.find(r.target.element); change != changed.end()) {
                names.follow.emplace(row_text(change->second->old), row_text(change->second->now));
            } else {
                names.still.insert(row_text(after.elements.find(r.target.element)->name));
            }
        }
        std::vector<Element> out;
        for (const auto& [id, compartments] : of) {
            if (std::ranges::all_of(
                    compartments, [](const auto& c) { return c.second.follow.empty(); })) {
                continue; // no line of its goes to a renamed element
            }
            const Element& e = *after.elements.find(id);
            Element edited = e;
            for (const auto& [compartment, names] : compartments) {
                const std::vector<std::string>& lines = *e.compartment_lines(compartment);
                std::set<std::string> written;
                for (const std::string& line : lines) {
                    written.insert(row_text(line));
                }
                std::set<std::string_view> added;
                std::vector<std::string> kept;
                kept.reserve(lines.size());
                for (const std::string& line : lines) {
                    const auto to = names.follow.find(row_text(line));
                    if (to == names.follow.end() || names.still.contains(to->first)) {
                        kept.push_back(line);
                    } else if ((!written.contains(to->second) || names.follow.contains(to->second))
                        && added.insert(to->second).second) {
                        kept.push_back(to->second);
                    }
                }
                edited.set_compartment_lines(compartment, std::move(kept));
            }
            if (edited != e) {
                out.push_back(std::move(edited));
            }
        }
        return out;
    }

    namespace {

        /// The elements that an operation, or a step of a batch, gives another name than `model`'s.
        void names_given(const Model& model, const Operation& op, std::set<ElementId>& out)
        {
            auto given = [&](const ElementId& id, const std::string& name) {
                const Element* was = model.elements.find(id);
                if (was && was->name != name) {
                    out.insert(id);
                }
            };
            if (const auto* batch = std::get_if<op::Batch>(&op)) {
                for (const Operation& step : batch->operations) {
                    names_given(model, step, out);
                }
            } else if (const auto* update = std::get_if<op::UpdateElement>(&op)) {
                given(update->element.id, update->element.name);
            } else if (const auto* rename = std::get_if<op::RenameElement>(&op)) {
                given(rename->id, rename->name);
            }
        }

    } // namespace

    Operation follow_names(const Model& model, const dsl::ParseOptions& options, Operation op)
    {
        std::set<ElementId> given;
        names_given(model, op, given);
        if (given.empty() || !model.libraries) {
            return op;
        }
        const auto after = apply_operation(model, op);
        if (!after) {
            return op;
        }
        std::vector<NameChange> changes;
        for (const ElementId& id : given) {
            const Element* was = model.elements.find(id);
            const Element* now = after->elements.find(id);
            if (was && now && was->name != now->name) {
                changes.push_back({ id, was->name, now->name });
            }
        }
        std::vector<Element> named = with_names_followed(*after, options, changes);
        if (named.empty()) {
            return op;
        }
        op::Batch all;
        if (auto* batch = std::get_if<op::Batch>(&op)) {
            all = std::move(*batch);
        } else {
            all.operations.push_back(std::move(op));
        }
        for (Element& e : named) {
            all.operations.emplace_back(op::UpdateElement { std::move(e) });
        }
        return all;
    }

} // namespace detail

namespace {

    /// `move` as the edit of a gesture; `moved`, when given, gets the element's id afterwards.
    Result<std::optional<Operation>> as_operation(Result<op::MoveElement> move, ElementId* moved)
    {
        if (!move) {
            return move.error();
        }
        if (moved) {
            *moved = moved_id(move->id, move->parent);
        }
        return std::optional<Operation> { std::move(*move) };
    }

    /// All lines of `model`, in its order.
    std::vector<const Relationship*> lines_of(const Model& model)
    {
        std::vector<const Relationship*> out;
        out.reserve(model.relationships.size());
        for (const Relationship& r : model.relationships) {
            out.push_back(&r);
        }
        return out;
    }

} // namespace

std::optional<Error> IdRename::follow_ids(const ElementId& id, const ElementId& to,
    const std::vector<const Relationship*>& lines,
    std::map<RelationshipId, RelationshipId>& relationships,
    std::map<GroupId, GroupId>& groups_out) const
{
    const Model& model = parsed_.model;
    auto decl = parsed_.source_map.elements.find(id);
    // New ids of the element and its descendants.
    auto moved = model.renamed_ids(id, to);
    for (const auto& [from, now] : moved) {
        if (model.elements.contains(now) && !moved.count(now)) {
            return fail("There is already an element \"", now, "\"");
        }
    }
    auto moved_end = [&](const Endpoint& end) {
        auto it = moved.find(end.element);
        return it == moved.end() ? end : Endpoint { it->second };
    };

    // Ids derived from ends, again in declaration order, as reading the text back gives them.
    relationships = detail::renamed_lines(parsed_.source_map, lines, moved_end);

    // Group ids, again in declaration order: groups inside the element follow its new path, and any
    // group may renumber.
    std::optional<dsl::Span> body;
    if (decl != parsed_.source_map.elements.end()) {
        body = decl->second.body;
    }
    auto slashes = [](std::string s) {
        std::replace(s.begin(), s.end(), '.', '/');
        return s + "/";
    };
    const std::string from = slashes(id);
    const std::string now = slashes(to);
    detail::GroupIds groups(model);
    for (auto& g : groups.items) {
        auto source = parsed_.source_map.groups.find(g.id);
        const bool inside = body && source != parsed_.source_map.groups.end()
            && source->second.decl.from >= body->from && source->second.decl.to <= body->to;
        if (inside && g.path.starts_with(from)) {
            g.path = now + g.path.substr(from.size());
        }
    }
    groups_out = groups.renames();
    return std::nullopt;
}

Result<std::optional<Operation>> IdRename::change_element_id(
    const ElementId& id, std::string_view to, ElementId* renamed) const
{
    const Model& model = parsed_.model;
    const Element* element = model.elements.find(id);
    if (!element) {
        return fail("Element \"", id, "\" not found");
    }
    if (renamed) {
        *renamed = id;
    }
    if (!dsl::is_identifier(to)) {
        return fail(
            "\"", to, "\" is not a name: use letters, digits and _, not starting with a digit");
    }
    auto dot = id.rfind('.');
    std::string head = dot == std::string::npos ? std::string() : id.substr(0, dot + 1);
    if (id.compare(head.size(), std::string::npos, to) == 0) {
        return std::optional<Operation> { };
    }
    // A kind's name picks the kind, so it cannot be an element's.
    if (to == kTagKeyword) {
        return fail("\"tag\" starts a tag in a selector: give the element another name");
    }
    if (model.is_kind_name(to)) {
        return fail("\"", to, "\" is a kind's name: give the element another name");
    }
    // A line's name picks the line, so it cannot be an element's id (the operation checks
    // scenarios).
    if (model.relationships.contains(head + std::string(to))) {
        return fail("\"", head, to, "\" already names a line");
    }
    op::ChangeElementId change { id, head + std::string(to), { }, { }, { } };

    auto decl = parsed_.source_map.elements.find(id);
    // Without a label the element shows its id, so its name changes with it.
    if (decl != parsed_.source_map.elements.end() && !decl->second.label) {
        change.name = std::string(to);
    }
    if (auto why
        = follow_ids(id, change.to, lines_of(model), change.relationships, change.groups)) {
        return *why;
    }
    if (renamed) {
        *renamed = change.to;
    }
    return std::optional<Operation> { std::move(change) };
}

Result<std::optional<Operation>> IdRename::move_element(
    const ElementId& id, const std::optional<ElementId>& parent, ElementId* moved) const
{
    const Model& model = parsed_.model;
    const Element* element = model.elements.find(id);
    if (!element) {
        return fail("Element \"", id, "\" not found");
    }
    if (moved) {
        *moved = id;
    }
    if (element->parent == parent) {
        return std::optional<Operation> { };
    }
    return as_operation(place_element(*element, { parent }), moved);
}

Result<IdRename::Place> IdRename::beside(const ElementId& id, const ElementId& other) const
{
    const Model& model = parsed_.model;
    const Element* found = model.elements.find(other);
    if (!found || !model.elements.contains(id)) {
        return fail("Element \"", found ? id : other, "\" not found");
    }
    if (is_within(other, id) || model.is_inside(other, id)) {
        return fail("\"", id, "\" cannot go beside itself");
    }
    return Place { found->parent, found->group };
}

Result<op::MoveElement> IdRename::move_in_front(const ElementId& id, const ElementId& other) const
{
    auto place = beside(id, other);
    if (!place) {
        return place.error();
    }
    place->before = other;
    return place_element(*parsed_.model.elements.find(id), *place);
}

Result<op::MoveElement> IdRename::move_after(const ElementId& id, const ElementId& other) const
{
    auto place = beside(id, other);
    if (!place) {
        return place.error();
    }
    place->after = other;
    return place_element(*parsed_.model.elements.find(id), *place);
}

Result<std::optional<Operation>> IdRename::regroup_element(
    const ElementId& id, const std::optional<GroupId>& group, ElementId* moved) const
{
    const Model& model = parsed_.model;
    const Element* element = model.elements.find(id);
    if (!element) {
        return fail("Element \"", id, "\" not found");
    }
    if (moved) {
        *moved = id;
    }
    std::optional<ElementId> parent = element->parent;
    if (group) {
        const detail::GroupIds groups(model);
        const auto item = std::ranges::find(groups.items, *group, &detail::GroupIds::Item::id);
        if (item == groups.items.end()) {
            return fail("Group \"", *group, "\" not found");
        }
        parent = item->container();
    }
    if (element->parent == parent && element->group == group) {
        return std::optional<Operation> { };
    }
    return as_operation(place_element(*element, { parent, group }), moved);
}

Result<op::MoveElement> IdRename::place_element(const Element& element, const Place& place) const
{
    const auto& [parent, group, before, after] = place;
    const Model& model = parsed_.model;
    const ElementId& id = element.id;
    if (parent && !model.elements.contains(*parent)) {
        return fail("Element \"", *parent, "\" not found");
    }
    if (parent && (is_within(*parent, id) || model.is_inside(*parent, id))) {
        return fail("\"", element.name, "\" cannot go into itself");
    }
    const std::string local(last_name(id));
    // An id that is not its parent's and its own name (a model read from JSON) cannot follow a
    // move.
    if ((element.parent ? *element.parent + "." + local : local) != id) {
        return fail(
            "\"", element.name, "\" is not named by its place in the model: it cannot move");
    }
    op::MoveElement move { id, parent, before, group, { }, { } };
    move.after = after;
    const ElementId to = moved_id(id, parent);
    const std::string where
        = parent ? "in \"" + model.elements.find(*parent)->name + "\"" : "at the top level";
    // A namesake there: say how to get the move done, with a name that is free on both sides
    // (fresh ids are free across the whole model). The suggestion counts on from the name's
    // trailing number, as the editor numbers new elements (`person1` → `person2`).
    auto taken = [&](std::string_view what) {
        std::string base = local;
        while (!base.empty() && base.back() >= '0' && base.back() <= '9') {
            base.pop_back();
        }
        const std::string suggested(
            last_name(model.fresh_element_id(base.empty() ? local : base, element.parent)));
        return fail(what, " \"", local, "\" ", where, ". To move \"", element.name,
            "\" there, first change its id (for example to \"", suggested, "\"), then move it");
    };
    if (to != id && model.elements.contains(to)) {
        return taken("There is already an element");
    }
    if (to != id && model.relationships.contains(to)) {
        return taken("A line is already named");
    }
    if (to != id && model.scenarios.contains(to)) {
        return taken("A scenario is already named");
    }
    // Out of groups of the body it is in, but not into another there: after the outermost of them.
    if (element.parent == parent && !before && !after) {
        std::size_t steps = 0; // groups read from JSON may be parents in a cycle
        std::optional<GroupId> in = element.group;
        while (in && in != group && steps++ <= model.groups.size()) {
            move.after_group = in;
            const Group* found = model.groups.find(*in);
            in = found ? found->parent : std::nullopt;
        }
        if (in != group) {
            move.after_group.reset();
        }
    }
    // The lines declared inside it move with its declaration, last in its new group or parent's
    // body (or the model block), after the group it leaves, or beside `before` or `after`: in the
    // relationships' order, after the last line declared before that point.
    const auto& map = parsed_.source_map;
    std::vector<const Relationship*> lines = lines_of(model);
    if (auto decl = map.elements.find(id); decl != map.elements.end()) {
        std::optional<std::uint32_t> at;
        const std::optional<GroupId> block = move.after_group ? move.after_group : group;
        if (before || after) {
            const auto other = map.elements.find(before ? *before : *after);
            if (other != map.elements.end()) {
                at = before ? other->second.decl.from : other->second.decl.to;
            }
        } else if (block) {
            if (auto g = map.groups.find(*block); g != map.groups.end()) {
                at = g->second.body.to;
            }
        } else if (parent) {
            if (auto p = map.elements.find(*parent); p != map.elements.end()) {
                at = p->second.body ? p->second.body->to : p->second.decl.to;
            }
        } else if (map.model) {
            at = map.model->to;
        }
        const dsl::Span& span = decl->second.decl;
        std::vector<const Relationship*> inside;
        std::vector<const Relationship*> ordered;
        std::size_t index = 0; // of those inside it, in `ordered`
        for (const Relationship* r : lines) {
            auto source = map.relationships.find(r->id);
            const dsl::Span line
                = source == map.relationships.end() ? dsl::Span { } : source->second.decl;
            if (line.to > line.from && span.from <= line.from && line.to <= span.to) {
                move.lines.push_back(r->id);
                inside.push_back(r);
                continue;
            }
            ordered.push_back(r);
            if (line.to > line.from && at && line.from < *at) {
                move.after_line = r->id;
                index = ordered.size();
            }
        }
        if (move.lines.empty()) {
            move.after_line.reset();
        }
        ordered.insert(
            ordered.begin() + static_cast<std::ptrdiff_t>(index), inside.begin(), inside.end());
        lines = std::move(ordered);
    }
    if (auto why = follow_ids(id, to, lines, move.relationships, move.groups)) {
        return *why;
    }
    if (move.group) {
        if (const auto now = move.groups.find(*move.group); now != move.groups.end()) {
            move.group = now->second;
        }
    }
    return move;
}

std::optional<RenameTarget> IdRename::target(std::size_t offset) const
{
    auto at = [&](const dsl::Span& span) { return span.from <= offset && offset <= span.to; };
    const auto& map = parsed_.source_map;
    for (const auto& [id, source] : map.elements) {
        if (at(source.name)) {
            return RenameTarget { id, source.name };
        }
    }
    // A named line, where it is declared; and below, where an end or an `on` names it.
    for (const auto& [id, source] : map.relationships) {
        if (source.id && at(*source.id) && is_line_name(id)) {
            return RenameTarget { { }, *source.id, id };
        }
    }
    for (const auto& ref : map.references) {
        auto parts = map.parts(ref);
        if (parts.empty() || !at({ parts.front().from, parts.back().to })) {
            continue;
        }
        if (ref.target.relationship) {
            if (parts.size() == 1) {
                return RenameTarget { { }, parts.front(), ref.target.relationship };
            }
            continue;
        }
        if (ref.count > ref.path_length()) {
            continue;
        }
        for (std::size_t j = 0; j < parts.size(); ++j) {
            if (!at(parts[j])) {
                continue;
            }
            // The element whose name is path part `index`: the target's id up to that part.
            std::size_t index = ref.path_index(j);
            const ElementId& element = ref.target.element;
            std::size_t end = 0;
            for (std::size_t k = 0; k <= index; ++k) {
                if (k > 0) {
                    ++end; // past the dot
                }
                if (end > element.size()) {
                    return std::nullopt; // past the element
                }
                end = std::min(element.find('.', end), element.size());
            }
            ElementId id = element.substr(0, end);
            // `view … of shop.buy` names a scenario in its last part: not an element to rename.
            if (parsed_.model.scenarios.contains(id)) {
                return std::nullopt;
            }
            return RenameTarget { std::move(id), parts[j] };
        }
    }
    return std::nullopt;
}

Result<std::optional<ElementRename>> rename_element(std::string_view source,
    const dsl::ParseResult& parsed, const ElementId& id, std::string_view to)
{
    ElementId after;
    auto op = IdRename(parsed).change_element_id(id, to, &after);
    if (!op) {
        return op.error();
    }
    if (!*op) {
        return std::optional<ElementRename> { };
    }
    auto update = dsl::update_source(source, **op, &parsed);
    if (!update) {
        return update.error();
    }
    // update_source checks a patch reads back as the model (errors and print) and otherwise falls
    // back to a reprint, which would lose the text's comments and layout: that only happens when
    // the new name changes how the text reads (a keyword there, or a reference elsewhere that would
    // now resolve to the renamed element). Printing writes no group ids, so those are compared
    // here.
    const auto reads_differently = [](const dsl::SourceUpdate& u) {
        return !u.minimal || u.result.model.groups.keys() != u.model.groups.keys();
    };
    if (reads_differently(*update)) {
        return fail("\"", to, "\" cannot be used as a name here: the text would read differently");
    }
    op::ChangeElementId change = std::get<op::ChangeElementId>(std::move(**op));
    Operation written = change;
    // An element without a label goes by its id: the components that write that name follow.
    const Element* was = parsed.model.elements.find(id);
    const Element* now = update->result.model.elements.find(after);
    if (was && now && was->name != now->name) {
        std::vector<Element> named = detail::with_names_followed(
            update->result.model, parsed.options, { { after, was->name, now->name } });
        if (!named.empty()) {
            op::Batch both { { change } };
            for (Element& e : named) {
                both.operations.emplace_back(op::UpdateElement { std::move(e) });
            }
            // When the names cannot be written in place, the rename alone is.
            auto with_names = dsl::update_source(source, both, &parsed);
            if (with_names && !reads_differently(*with_names)) {
                written = std::move(both);
                update = std::move(with_names);
            }
        }
    }
    ElementRename out { std::move(after), std::move(change), std::move(written),
        std::move(*update) };
    return std::optional<ElementRename> { std::move(out) };
}

Result<std::optional<dsl::SourceUpdate>> rename_line(std::string_view source,
    const dsl::ParseResult& parsed, const RelationshipId& id, std::string_view to)
{
    const Relationship* line = parsed.model.relationships.find(id);
    if (!line) {
        return fail("Relationship \"", id, "\" not found");
    }
    if (to == id) {
        return std::optional<dsl::SourceUpdate> { };
    }
    // As the inspector's Name field checks it.
    if (auto problem = relationship_name_problem(parsed.model, *line, std::string(to))) {
        return *problem;
    }
    auto update = dsl::update_source(
        source, op::RenameRelationships { { { id, std::string(to) } } }, &parsed);
    if (!update) {
        return update.error();
    }
    if (!update->minimal) {
        return fail("\"", to, "\" cannot be used as a name here: the text would read differently");
    }
    return std::optional<dsl::SourceUpdate> { std::move(*update) };
}

} // namespace dd::editor
