// Renaming an element: the operation, where a rename can start in the text, and the text it
// writes. Apart from the other editor sources so a program that only renames (the language
// server) links the rest of the editor only where it uses it.

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>

#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"

namespace dd::editor {

namespace {

    /// The ids that follow element `id` when it becomes `to`: those of its descendants (an error
    /// when one is taken), the ids of lines without a name that the text derives from their ends,
    /// and group ids, in declaration order as reading the text back gives them. Groups declared
    /// inside the element follow its path, and any group may renumber (`#2`) as the text numbers
    /// repeats.
    std::optional<Error> follow_ids(const dsl::ParseResult& parsed, const ElementId& id,
        const ElementId& to, std::map<RelationshipId, RelationshipId>& relationships,
        std::map<GroupId, GroupId>& groups_out)
    {
        const Model& model = parsed.model;
        auto decl = parsed.source_map.elements.find(id);
        // New ids of the element and its descendants.
        auto moved = renamed_ids(model, id, to);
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
        auto named = [&](const RelationshipId& rid) {
            auto source = parsed.source_map.relationships.find(rid);
            return source == parsed.source_map.relationships.end() || source->second.id.has_value();
        };
        std::set<std::string, std::less<>> taken;
        for (const auto& r : model.relationships) {
            if (named(r.id)) {
                continue;
            }
            Endpoint source = moved_end(r.source);
            Endpoint target = moved_end(r.target);
            int index = 1;
            std::string derived = dsl::relationship_id(source, target, index);
            while (taken.contains(derived)) {
                derived = dsl::relationship_id(source, target, ++index);
            }
            if (derived != r.id) {
                relationships[r.id] = derived;
            }
            taken.insert(std::move(derived));
        }

        // Group ids, again in declaration order: a group outside any other is named from the path
        // of the element it is declared in (`shop/web/Edge`), a nested one from its parent's id,
        // and a repeated id gets `#2`, `#3`, … So groups inside the element follow its new path,
        // and any group may renumber.
        std::optional<dsl::Span> body;
        if (decl != parsed.source_map.elements.end()) {
            body = decl->second.body;
        }
        auto slashes = [](std::string s) {
            std::replace(s.begin(), s.end(), '.', '/');
            return s + "/";
        };
        const std::string from = slashes(id);
        const std::string now = slashes(to);
        std::map<GroupId, GroupId, std::less<>> groups; // every group's id after the rename
        std::set<GroupId, std::less<>> group_ids;
        for (const auto& g : model.groups) {
            std::string base;
            if (g.parent) {
                auto parent = groups.find(*g.parent);
                base = (parent == groups.end() ? *g.parent : parent->second) + "/" + g.name;
            } else {
                // The id less its `#n`: it ends with the group's label.
                base = g.id;
                if (!(base.ends_with(g.name)
                        && (base.size() == g.name.size()
                            || base[base.size() - g.name.size() - 1] == '/'))) {
                    auto hash = base.rfind('#');
                    if (hash != std::string::npos) {
                        base.resize(hash);
                    }
                }
                auto source = parsed.source_map.groups.find(g.id);
                bool inside = body && source != parsed.source_map.groups.end()
                    && source->second.decl.from >= body->from && source->second.decl.to <= body->to;
                if (inside && base.starts_with(from)) {
                    base = now + base.substr(from.size());
                }
            }
            std::string gid = base;
            for (int n = 2; group_ids.contains(gid); ++n) {
                gid = base + "#" + std::to_string(n);
            }
            group_ids.insert(gid);
            if (gid != g.id) {
                groups_out[g.id] = gid;
            }
            groups.emplace(g.id, std::move(gid));
        }
        return std::nullopt;
    }

} // namespace

Result<std::optional<Operation>> change_element_id_operation(
    const dsl::ParseResult& parsed, const ElementId& id, std::string_view to, ElementId* renamed)
{
    const Model& model = parsed.model;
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
    if (is_kind_name(model, to)) {
        return fail("\"", to, "\" is a kind's name: give the element another name");
    }
    // A line's name picks the line, so it cannot be an element's id (the operation checks
    // scenarios).
    if (model.relationships.contains(head + std::string(to))) {
        return fail("\"", head, to, "\" already names a line");
    }
    op::ChangeElementId change { id, head + std::string(to), { }, { }, { } };

    auto decl = parsed.source_map.elements.find(id);
    // Without a label the element shows its id, so its name changes with it.
    if (decl != parsed.source_map.elements.end() && !decl->second.label) {
        change.name = std::string(to);
    }
    if (auto why = follow_ids(parsed, id, change.to, change.relationships, change.groups)) {
        return *why;
    }
    if (renamed) {
        *renamed = change.to;
    }
    return std::optional<Operation> { std::move(change) };
}

Result<std::optional<Operation>> move_element_operation(const dsl::ParseResult& parsed,
    const ElementId& id, const std::optional<ElementId>& parent, ElementId* moved)
{
    const Model& model = parsed.model;
    const Element* element = model.elements.find(id);
    if (!element) {
        return fail("Element \"", id, "\" not found");
    }
    if (moved) {
        *moved = id;
    }
    if (parent && !model.elements.contains(*parent)) {
        return fail("Element \"", *parent, "\" not found");
    }
    if (element->parent == parent) {
        return std::optional<Operation> { };
    }
    if (parent && (is_within(*parent, id) || is_inside(model, *parent, id))) {
        return fail("\"", element->name, "\" cannot go into itself");
    }
    auto dot = id.rfind('.');
    const std::string local = dot == std::string::npos ? id : id.substr(dot + 1);
    // An id that is not its parent's and its own name (a model read from JSON) cannot follow a
    // move.
    if ((element->parent ? *element->parent + "." + local : local) != id) {
        return fail(
            "\"", element->name, "\" is not named by its place in the model: it cannot move");
    }
    op::MoveElement move { id, parent, std::nullopt, std::nullopt, { }, { } };
    const ElementId to = parent ? *parent + "." + local : local;
    const std::string where
        = parent ? "in \"" + model.elements.find(*parent)->name + "\"" : "at the top level";
    if (model.elements.contains(to)) {
        return fail("There is already an element \"", local, "\" ", where);
    }
    if (model.relationships.contains(to)) {
        return fail("A line is already named \"", local, "\" ", where);
    }
    if (model.scenarios.contains(to)) {
        return fail("A scenario is already named \"", local, "\" ", where);
    }
    if (auto why = follow_ids(parsed, id, to, move.relationships, move.groups)) {
        return *why;
    }
    // The lines declared inside it move with its declaration, last in its new parent's body (or the
    // model block): in the relationships' order, after the last line declared before that point.
    const auto& map = parsed.source_map;
    if (auto decl = map.elements.find(id); decl != map.elements.end()) {
        std::optional<std::uint32_t> at;
        if (parent) {
            if (auto p = map.elements.find(*parent); p != map.elements.end()) {
                at = p->second.body ? p->second.body->to : p->second.decl.to;
            }
        } else if (map.model) {
            at = map.model->to;
        }
        const dsl::Span& span = decl->second.decl;
        for (const auto& r : model.relationships) {
            auto source = map.relationships.find(r.id);
            if (source == map.relationships.end()) {
                continue;
            }
            const dsl::Span& line = source->second.decl;
            if (span.from <= line.from && line.to <= span.to) {
                move.lines.push_back(r.id);
            } else if (at && line.from < *at) {
                move.after_line = r.id;
            }
        }
        if (move.lines.empty()) {
            move.after_line.reset();
        }
    }
    if (moved) {
        *moved = to;
    }
    return std::optional<Operation> { std::move(move) };
}

std::optional<RenameTarget> rename_target(const dsl::ParseResult& parsed, std::size_t offset)
{
    auto at = [&](const dsl::Span& span) { return span.from <= offset && offset <= span.to; };
    const auto& map = parsed.source_map;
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
            if (parsed.model.scenarios.contains(id)) {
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
    auto op = change_element_id_operation(parsed, id, to, &after);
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
    if (!update->minimal || update->result.model.groups.keys() != update->model.groups.keys()) {
        return fail("\"", to, "\" cannot be used as a name here: the text would read differently");
    }
    ElementRename out { std::move(after), std::get<op::ChangeElementId>(std::move(**op)),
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
