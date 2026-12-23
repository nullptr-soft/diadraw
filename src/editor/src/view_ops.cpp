// Views and scenarios: the operations that add, rename and remove them, and what a rendered view
// draws that a gesture may move (decorations, groups, the roles of a reparenting drop).

#include "diadraw/editor/editor.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "diadraw/dsl/print.hpp"
#include "diadraw/model/views.hpp"

#include "editor_detail.hpp"

namespace dd::editor {

ViewId fresh_view_id(const Model& model)
{
    for (int n = 1;; ++n) {
        std::string id = "view" + std::to_string(n);
        if (!model.views.contains(id)) {
            return id;
        }
    }
}

namespace {

    /// Why `id` cannot name a new view of `model`, or nothing when it can.
    std::optional<Error> bad_view_id(const Model& model, std::string_view id)
    {
        if (!dsl::is_identifier(id)) {
            return fail("\"", id,
                "\" is not a view name: use letters, digits and _, not starting with a digit");
        }
        if (model.views.contains(id)) {
            return fail("View \"", id, "\" already exists");
        }
        return std::nullopt;
    }

} // namespace

namespace detail {

    std::vector<Operation> write_out(const Model& declared, const Model& drawn, std::string_view id)
    {
        std::vector<Operation> out;
        const View* implied = declared.views.contains(id) ? nullptr : drawn.views.find(id);
        if (!implied) {
            return out;
        }
        out.emplace_back(op::AddView { *implied });
        if (declared.views.empty() && id != kDefaultViewId) {
            if (const View* fallback = drawn.views.find(kDefaultViewId)) {
                out.emplace_back(op::AddView { *fallback });
            }
        }
        return out;
    }

} // namespace detail

Result<Operation> add_view_operation(
    const Model& declared, const ViewId& id, const std::optional<ElementId>& scope)
{
    Model drawn = with_default_view(declared);
    if (auto bad = bad_view_id(drawn, id)) {
        return *bad;
    }
    if (scope && !declared.elements.contains(*scope)) {
        return fail("Element \"", *scope, "\" not found");
    }
    Operation add = op::AddView { make_view(id, scope) };
    if (!declared.views.empty()) {
        return add;
    }
    return Operation { op::Batch {
        { op::AddView { make_view(std::string(kDefaultViewId)) }, std::move(add) } } };
}

namespace {

    /// Why `id` cannot name a new scenario of `declared` (drawn as `drawn`), or nothing when it
    /// can.
    std::optional<Error> bad_scenario_id(
        const Model& declared, const Model& drawn, std::string_view id)
    {
        if (!dsl::is_identifier(id)) {
            return fail("\"", id,
                "\" is not a scenario name: use letters, digits and _, not starting with a digit");
        }
        if (detail::id_taken(declared, id)) {
            return fail("\"", id, "\" is taken: pick another name");
        }
        // The scenario is drawn in a view of its own name, which another view would have taken.
        if (drawn.views.contains(id)) {
            return fail("View \"", id, "\" already exists");
        }
        return std::nullopt;
    }

    /// The two elements a new scenario's first message goes between (add_scenario_operation): of
    /// what `current` draws, the boxes a lifeline can stand for (not a port, an adornment or a
    /// table's row) that hold none of them, then those that do; without a render, the model's
    /// top-level elements. An id whose first part is a word a step starts with (`divider`,
    /// `divider.x`), or that is `lost` or `found`, is left out: the message, which names its ends
    /// by their full ids at the model's level, would not read as one between two lifelines.
    std::vector<ElementId> first_participants(const Model& declared, const ViewRender* current)
    {
        auto speaks = [&](const ElementId& id) {
            const std::string_view first = std::string_view(id).substr(0, id.find('.'));
            return declared.elements.contains(id) && !is_step_word(first) && id != "lost"
                && id != "found";
        };
        std::vector<ElementId> drawn;
        ReparentRoles roles;
        if (current) {
            roles = reparent_roles(*current);
            for (const auto& e : current->view.elements) {
                if (!current->view.is_port(e.id) && !roles.attached.contains(e.id)
                    && !current->geometry.row_tables.contains(e.id) && speaks(e.id)) {
                    drawn.push_back(e.id);
                }
            }
        } else {
            for (const auto& e : declared.elements) {
                if (!e.parent && speaks(e.id)) {
                    drawn.push_back(e.id);
                }
            }
        }
        std::vector<ElementId> out;
        for (const auto& id : drawn) {
            if (out.size() < 2 && !roles.holders.contains(id)) {
                out.push_back(id);
            }
        }
        for (const auto& id : drawn) {
            if (out.size() < 2 && std::find(out.begin(), out.end(), id) == out.end()) {
                out.push_back(id);
            }
        }
        return out;
    }

} // namespace

ElementId fresh_scenario_id(const Model& declared)
{
    const Model drawn = with_default_view(declared);
    for (int n = 1;; ++n) {
        std::string id = "scenario" + std::to_string(n);
        if (!bad_scenario_id(declared, drawn, id)) {
            return id;
        }
    }
}

Result<Operation> add_scenario_operation(
    const Model& declared, const ElementId& id, const ViewRender* current)
{
    if (auto bad = bad_scenario_id(declared, with_default_view(declared), id)) {
        return *bad;
    }
    Scenario scenario;
    scenario.id = id;
    scenario.name = id;
    if (auto ends = first_participants(declared, current); ends.size() == 2) {
        scenario.steps.emplace_back(
            SequenceMessage { .from = ends[0], .to = ends[1], .label = "message" });
    }
    return Operation { op::AddScenario { std::move(scenario) } };
}

Result<Operation> remove_view_operation(const Model& declared, const ViewId& id)
{
    if (!declared.views.contains(id)) {
        return fail("View \"", id, "\" not found");
    }
    if (declared.views.size() == 1) {
        return fail("View \"", id, "\" is the only view; a document keeps one");
    }
    return Operation { op::RemoveView { id } };
}

Result<std::optional<Operation>> rename_view_operation(
    const Model& declared, const ViewId& id, const ViewId& to)
{
    Model drawn = with_default_view(declared);
    if (!drawn.views.contains(id)) {
        return fail("View \"", id, "\" not found");
    }
    if (to == id) {
        return std::optional<Operation> { };
    }
    if (auto bad = bad_view_id(drawn, to)) {
        return *bad;
    }
    // An implied view is written out and then renamed, so the session moves its layout along.
    auto ops = detail::write_out(declared, drawn, id);
    if (ops.empty()) {
        return std::optional<Operation> { op::RenameView { id, to } };
    }
    ops.emplace_back(op::RenameView { id, to });
    return std::optional<Operation> { op::Batch { std::move(ops) } };
}

std::set<ElementId, std::less<>> joinable_interfaces(const ViewRender& render)
{
    return render.scene.interface_symbols;
}

ReparentRoles reparent_roles(const ViewRender& render)
{
    ReparentRoles roles;
    for (const auto& e : render.view.elements) {
        // An adornment rides on its parent: it neither leaves it nor makes it a container to drop
        // in.
        const bool adornment = e.parent && anchor_of(e);
        if (e.on || e.on_relationship || adornment) {
            roles.attached.insert(e.id);
        }
        if (e.parent && !adornment && !render.view.is_port(e.id)
            && !render.geometry.row_tables.contains(e.id)) {
            roles.holders.insert(*e.parent);
        }
    }
    return roles;
}

std::vector<DrawnDecoration> drawn_decorations(const ViewRender& render)
{
    std::vector<DrawnDecoration> out;
    const auto& written = render.view.view.decorations;
    out.reserve(render.geometry.decorations.size());
    for (const auto& g : render.geometry.decorations) {
        if (g.index >= written.size()) {
            continue;
        }
        const Decoration& d = written[g.index];
        DrawnDecoration& drawn = out.emplace_back();
        drawn.index = g.index;
        drawn.kind = d.kind;
        drawn.box = g.box;
        drawn.front = d.kind != DecorationKind::Box;
        drawn.movable = d.around.empty();
        drawn.follows = d.around;
        if (d.placement && d.reference && !d.at) {
            drawn.follows.push_back(*d.reference);
        }
        if (d.text && !d.text->empty() && d.kind != DecorationKind::Legend) {
            drawn.name = *d.text;
        } else if (d.name) {
            drawn.name = *d.name;
        } else {
            drawn.name = d.kind == DecorationKind::Note ? "Note"
                : d.kind == DecorationKind::Text        ? "Text"
                : d.kind == DecorationKind::Box         ? "Box"
                                                        : "Legend";
        }
    }
    return out;
}

std::vector<DrawnGroup> drawn_groups(const ViewRender& render)
{
    std::vector<DrawnGroup> out;
    const auto& groups = render.view.groups;
    if (groups.empty()) {
        return out;
    }
    constexpr std::size_t kNone = static_cast<std::size_t>(-1);
    // Indexes built once, so each element walks its own chains: O(elements × depth), not a scan of
    // the elements per group.
    std::unordered_map<std::string_view, std::size_t> group_index;
    group_index.reserve(groups.size());
    for (std::size_t i = 0; i < groups.size(); ++i) {
        group_index.emplace(groups[i].id, i);
    }
    std::vector<std::size_t> parent(groups.size(), kNone), slot(groups.size(), kNone);
    for (std::size_t i = 0; i < groups.size(); ++i) {
        if (groups[i].parent) {
            if (auto it = group_index.find(*groups[i].parent); it != group_index.end()) {
                parent[i] = it->second;
            }
        }
        std::string node = group_node_id(groups[i].id);
        if (!render.geometry.nodes.contains(node)) {
            continue;
        }
        slot[i] = out.size();
        DrawnGroup& drawn = out.emplace_back();
        drawn.id = groups[i].id;
        drawn.name = groups[i].name;
        drawn.node = std::move(node);
    }
    const auto& elements = render.view.elements;
    std::unordered_map<std::string_view, std::size_t> element_index;
    element_index.reserve(elements.size());
    for (std::size_t i = 0; i < elements.size(); ++i) {
        element_index.emplace(elements[i].id, i);
    }
    // The element that last reached each group, so an element joins a group once, in view order.
    std::vector<std::size_t> stamp(groups.size(), kNone);
    for (std::size_t e = 0; e < elements.size(); ++e) {
        // The element, then each element it is inside: a group any of them is declared in has it.
        std::size_t at = e;
        for (std::size_t up = 0; at != kNone && up <= elements.size(); ++up) {
            const Element& el = elements[at];
            if (el.group) {
                if (auto it = group_index.find(*el.group); it != group_index.end()) {
                    for (std::size_t g = it->second, steps = 0;
                        g != kNone && stamp[g] != e && steps <= groups.size();
                        g = parent[g], ++steps) {
                        stamp[g] = e;
                        if (slot[g] != kNone) {
                            out[slot[g]].members.push_back(elements[e].id);
                        }
                    }
                }
            }
            auto p = el.parent ? element_index.find(*el.parent) : element_index.end();
            at = p == element_index.end() ? kNone : p->second;
        }
    }
    return out;
}

std::vector<ElementId> drop_candidates(
    const Model& model, const std::vector<ElementId>& visible, const NameSet& ports)
{
    std::set<std::string, std::less<>> parents;
    for (const auto& id : visible) {
        if (const Element* e = model.elements.find(id); e && e->parent && !ports.contains(id)) {
            parents.insert(*e->parent);
        }
    }
    std::vector<ElementId> out;
    for (const auto& id : visible) {
        if (!parents.count(id) && !ports.contains(id)) {
            out.push_back(id);
        }
    }
    return out;
}

} // namespace dd::editor
