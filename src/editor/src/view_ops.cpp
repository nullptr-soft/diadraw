// Views and scenarios: the operations that add, rename and remove them, and what a rendered view
// draws that a gesture may move (decorations, groups, the roles of a reparenting drop).

#include "diadraw/editor/editor.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <iterator>
#include <optional>
#include <ranges>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/base/overloaded.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/model/views.hpp"

#include "editor_detail.hpp"

namespace dd::editor {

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

Result<Operation> add_decoration_operation(const Model& declared, const ViewId& view,
    DecorationKind kind, const std::vector<ElementId>& selected, const std::optional<Point>& at)
{
    if (!declared.views.contains(view) && !with_default_view(declared).views.contains(view)) {
        return fail("View \"", view, "\" not found");
    }
    if (at && (!std::isfinite(at->x) || !std::isfinite(at->y))) {
        return fail("A decoration cannot go at a point that is not finite");
    }
    std::vector<ElementId> chosen;
    for (const auto& id : selected) {
        if (declared.elements.contains(id) && std::ranges::find(chosen, id) == chosen.end()) {
            chosen.push_back(id);
        }
    }
    // A box with nothing to go around: at the point, in a size that holds a few elements.
    constexpr double kBoxWidth = 240;
    constexpr double kBoxHeight = 160;
    Decoration d { kind };
    switch (kind) {
    case DecorationKind::Note:
        d.text = "Note";
        if (chosen.size() == 1) {
            d.reference = chosen.front();
            d.placement = Placement::RightOf;
        } else if (at) {
            d.at = Point { js_round(at->x), js_round(at->y) };
        }
        break;
    case DecorationKind::Text:
        d.text = "Text";
        break;
    case DecorationKind::Box:
        d.text = "Box";
        if (!chosen.empty()) {
            d.around = std::move(chosen);
        } else {
            const Point corner = at.value_or(Point { 0, 0 });
            d.at = Point { js_round(corner.x), js_round(corner.y) };
            d.width = kBoxWidth;
            d.height = kBoxHeight;
        }
        break;
    case DecorationKind::Legend:
        break;
    case DecorationKind::Arrow:
        return fail("An arrow joins two ends: draw it from a decoration's handle");
    }
    return Operation { op::AddDecoration { view, std::move(d), std::nullopt } };
}

namespace {

    /// What `view`, one of `model`'s or a changed copy, draws.
    NameSet drawn_by(const Model& model, const View& view, const KindBaseResolver& library)
    {
        return ViewResolver(model, view, library).members().shown;
    }

} // namespace

std::optional<LayoutHint> detail::hint_without(
    const Model& model, const LayoutHint& hint, const NameSet& gone)
{
    auto keep_unless = [&](bool goes) -> std::optional<LayoutHint> {
        return goes ? std::nullopt : std::optional<LayoutHint>(hint);
    };
    // A list loses what goes, and goes itself with fewer than `least` names left.
    auto others = [&](const auto& listed, std::size_t least) -> std::optional<LayoutHint> {
        auto left = listed;
        if (std::erase_if(left.elements, [&](const ElementId& id) { return gone.contains(id); })
            == 0) {
            return hint;
        }
        const bool enough = least > 1 ? can_line_up(left.elements) : !left.elements.empty();
        return !enough ? std::nullopt : std::optional<LayoutHint>(std::move(left));
    };
    // How many ends of a line are at an element that goes.
    auto ends_gone = [&](const RelationshipId& id) {
        const Relationship* line = model.relationships.find(id);
        return line ? int { gone.contains(line->source.element) }
                + int { gone.contains(line->target.element) }
                    : 0;
    };
    return std::visit(
        overloaded {
            [&](const RouteHint& h) { return keep_unless(ends_gone(h.relationship) > 0); },
            [&](const ConnectorHint& h) { return keep_unless(ends_gone(h.relationship) == 2); },
            [&](const PinHint& h) {
                return keep_unless(gone.contains(h.element) || gone.contains(h.reference));
            },
            [&](const AlignHint& h) { return others(h, 2); },
            [&](const OrderHint& h) { return others(h, 2); },
            // One element is enough to pin at an end: the line goes with the last of them.
            [&](const PinEndHint& h) { return others(h, 1); },
            [&](const auto& h) { return keep_unless(gone.contains(h.element)); },
        },
        hint);
}

std::optional<Operation> show_in_view_operation(const Model& model, std::string_view view_id,
    const std::vector<ElementId>& elements, const KindBaseResolver& library)
{
    const View* view = model.views.find(view_id);
    if (!view || (view->scenario && view->include.empty())) {
        return std::nullopt;
    }
    const NameSet drawn = drawn_by(model, *view, library);
    View wider = *view;
    std::vector<ElementId> missing;
    NameSet seen;
    for (const auto& id : elements) {
        if (model.elements.contains(id) && !drawn.contains(id) && seen.insert(id).second) {
            missing.push_back(id);
            wider.include.push_back(id);
        }
    }
    if (missing.empty()) {
        return std::nullopt;
    }
    const NameSet now = drawn_by(model, wider, library);
    std::erase_if(missing, [&](const ElementId& id) { return !now.contains(id); });
    if (missing.empty()) {
        return std::nullopt;
    }
    op::SetSelectors op { view->id, view->include, view->exclude };
    op.include.insert(op.include.end(), missing.begin(), missing.end());
    return Operation { std::move(op) };
}

Result<std::optional<Operation>> remove_from_view_operation(const Model& model,
    std::string_view view_id, const Selection& selection, const KindBaseResolver& library)
{
    const View* view = model.views.find(view_id);
    if (!view) {
        return fail("View \"", view_id, "\" not found");
    }
    const std::vector<ElementId> chosen = detail::selected_elements(model, selection).elements;
    if (!chosen.empty() && selection.decorations.empty()
        && std::ranges::none_of(
            chosen, [&](const ElementId& id) { return model.elements.contains(id); })) {
        // A notation's box for a line has the line's name after a colon (`:pay`).
        if (!chosen.front().starts_with(':')) {
            return fail("Element \"", chosen.front(), "\" not found");
        }
        return fail("This box is a line drawn by the view's notation, and a view cannot leave out "
                    "a line");
    }
    // The drawn elements that go: the chosen ones the view draws, and what is in and on them.
    const NameSet drawn = drawn_by(model, *view, library);
    NameSet going;
    NameSet within; // with those inside them that the view does not draw, whose lines end at them
    for (const auto& id : chosen) {
        if (!drawn.contains(id) || going.contains(id)) {
            continue;
        }
        for (auto& with : model.removed_with(id)) {
            if (drawn.contains(with)) {
                going.insert(with);
            }
            within.insert(std::move(with));
        }
    }
    // What the view says about them alone, with the selected decorations.
    op::Batch batch;
    batch.operations = detail::remove_decorations(*view,
        decorations_going(
            *view,
            [&](std::size_t i, const Decoration& d) {
                return std::ranges::find(selection.decorations, i) != selection.decorations.end()
                    || (d.reference && going.contains(*d.reference))
                    || (!d.around.empty()
                        && std::ranges::all_of(
                            d.around, [&](const ElementId& id) { return going.contains(id); }));
            },
            [&](std::string_view id) { return going.contains(id); }));
    std::vector<Operation> removed_hints; // the last one first, so that each index still names it
    for (std::size_t i = view->hints.size(); i-- > 0;) {
        auto rest = detail::hint_without(model, view->hints[i], within);
        if (!rest) {
            removed_hints.emplace_back(op::RemoveHint { view->id, i });
        } else if (*rest != view->hints[i]) {
            batch.operations.emplace_back(op::ReplaceHint { view->id, i, std::move(*rest) });
        }
    }
    std::ranges::move(removed_hints, std::back_inserter(batch.operations));
    if (!going.empty()) {
        View rest = *view;
        std::erase_if(rest.include, [&](const Selector& s) { return going.contains(s); });
        const bool nothing_listed = rest.include.empty() && !view->include.empty();
        if (nothing_listed) {
            rest.include = view->include;
        }
        // What the view would still draw is excluded by name, in the model's order, but for what
        // goes with the container around it. A container comes before what is inside it, as the
        // text nests them; in another order a name more is written, which changes nothing.
        const NameSet left = drawn_by(model, rest, library);
        const auto alone = ViewResolver(model, rest, library).own_elements();
        std::vector<ElementId> named;
        // Views of the model's ids: the names that take what is inside them, and that.
        std::unordered_set<std::string_view> taking, taken;
        for (const auto& e : model.elements) {
            if (e.parent && (taking.contains(*e.parent) || taken.contains(*e.parent))) {
                taken.insert(e.id);
                continue;
            }
            if (!going.contains(e.id) || !left.contains(e.id)) {
                continue;
            }
            // A port goes with its owner, also with one excluded alone.
            if (e.parent && going.contains(*e.parent) && left.contains(*e.parent)
                && is_port_kind(model.kinds, e.kind, library)) {
                continue;
            }
            named.push_back(e.id);
            if (!alone.contains(e.id)) {
                taking.insert(e.id);
            }
        }
        if (nothing_listed) {
            // Its names stay only so that the view does not show everything. Those that go with a
            // container would be reported as names that do nothing.
            std::erase_if(rest.include, [&](const Selector& s) { return taken.contains(s); });
            if (rest.include.empty()) {
                rest.include.assign(named.begin(), named.end());
            }
        }
        rest.exclude.insert(rest.exclude.end(), named.begin(), named.end());
        batch.operations.emplace_back(
            op::SetSelectors { view->id, std::move(rest.include), std::move(rest.exclude) });
    }
    if (batch.operations.empty()) {
        return std::optional<Operation> { };
    }
    if (batch.operations.size() == 1) {
        return std::optional<Operation> { std::move(batch.operations.front()) };
    }
    return std::optional<Operation> { std::move(batch) };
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
        if (declared.id_taken(id)) {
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

ElementId fresh_scenario_id(const Model& declared, const NameSet& others)
{
    const Model drawn = with_default_view(declared);
    for (int n = 1;; ++n) {
        std::string id = "scenario" + std::to_string(n);
        if (!others.contains(id) && !bad_scenario_id(declared, drawn, id)) {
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
    std::set<ElementId, std::less<>> ids;
    for (const auto& [id, _] : render.scene.interface_symbols) {
        ids.emplace_hint(ids.end(), id);
    }
    return ids;
}

ReparentRoles reparent_roles(const ViewRender& render)
{
    ReparentRoles roles;
    const NamedLooks looks(render.view.styles);
    for (const auto& e : render.view.elements) {
        // An adornment rides on its parent: it neither leaves it nor makes it a container to drop
        // in.
        const bool adornment = e.parent && anchor_of(e, looks);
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

std::vector<ElementId> unturnable(const ViewRender& render)
{
    const ResolvedView& view = render.view;
    const Geometry& g = render.geometry;
    if (view.view.layout.algorithm == "sequence") {
        std::vector<ElementId> all;
        all.reserve(view.elements.size());
        std::ranges::transform(view.elements, std::back_inserter(all), &Element::id);
        return all;
    }
    std::unordered_map<std::string_view, const Element*> by_id;
    by_id.reserve(view.elements.size());
    for (const auto& e : view.elements) {
        by_id.emplace(e.id, &e);
    }
    std::unordered_set<std::string_view> holders, joined;
    for (const auto& e : view.elements) {
        if (e.parent) {
            holders.insert(*e.parent);
        }
        joined.insert(e.member_of.begin(), e.member_of.end());
    }
    auto drawn_parent = [&](const Element& e) -> const Element* {
        const auto up = e.parent ? by_id.find(*e.parent) : by_id.end();
        return up == by_id.end() ? nullptr : up->second;
    };
    // How many turned containers each element is in, itself included.
    std::unordered_map<std::string_view, std::size_t> turned;
    if (!g.rotations.empty()) {
        // A turn adds to the one round it: a container that is turned otherwise has its own.
        auto turns = [&](const Element& e) {
            auto degrees = [&](const Element* of) {
                const double* d = of ? g.rotations.find(of->id) : nullptr;
                return d ? *d : 0;
            };
            return holders.contains(e.id)
                && std::fabs(degrees(&e) - degrees(drawn_parent(e))) > 1e-6;
        };
        std::vector<const Element*> chain;
        for (const auto& e : view.elements) {
            chain.clear();
            // Up to a known one. The bound guards a cycle of parents, which JSON may have.
            const Element* at = &e;
            while (at && !turned.contains(at->id) && chain.size() <= by_id.size()) {
                chain.push_back(at);
                at = drawn_parent(*at);
            }
            std::size_t around = at ? turned[at->id] : 0;
            for (const Element* in : chain | std::views::reverse) {
                around += turns(*in) ? 1 : 0;
                turned.insert_or_assign(in->id, around);
            }
        }
    }
    auto too_deep = [&](const Element& e) {
        const Element* up = drawn_parent(e);
        const auto in = up ? turned.find(up->id) : turned.end();
        return in != turned.end() && in->second >= kMaxTurnedDepth;
    };
    std::vector<ElementId> out;
    for (const auto& e : view.elements) {
        const bool holds = holders.contains(e.id);
        if (drawn_only(e.id) || view.is_port(e.id) || g.row_tables.contains(e.id)
            || g.arcs.contains(e.id) || (!holds && joined.contains(e.id) && !g.stems.contains(e.id))
            || (holds && too_deep(e))) {
            out.push_back(e.id);
        }
    }
    return out;
}

std::vector<DrawnDecoration> drawn_decorations(const ViewRender& render)
{
    std::vector<DrawnDecoration> out;
    const auto& written = render.view.view.decorations;
    out.reserve(render.geometry.decorations.size());
    // The written decorations' indices by name, for arrows' ends: the first of a name.
    std::unordered_map<std::string_view, std::size_t> by_name;
    if (std::any_of(written.begin(), written.end(),
            [](const Decoration& d) { return d.kind == DecorationKind::Arrow; })) {
        for (std::size_t i = 0; i < written.size(); ++i) {
            if (written[i].name) {
                by_name.try_emplace(*written[i].name, i);
            }
        }
    }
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
        // An arrow goes where its ends are: it is not dragged.
        drawn.movable = d.around.empty() && d.kind != DecorationKind::Arrow;
        drawn.pinned = d.at.has_value();
        drawn.follows = d.around;
        if (d.placement && d.reference && !d.at) {
            drawn.follows.push_back(*d.reference);
        }
        if (d.kind == DecorationKind::Arrow) {
            drawn.points = g.connector;
            for (const auto* end : { &d.from, &d.to }) {
                if (!*end) {
                    continue;
                }
                if (!(*end)->decoration) {
                    drawn.follows.push_back((*end)->id);
                    drawn.ends.push_back(ArrowTarget { .element = (*end)->id });
                    continue;
                }
                if (auto it = by_name.find((*end)->id); it != by_name.end()) {
                    drawn.ends.push_back(ArrowTarget { .decoration = it->second });
                }
            }
        }
        if (d.text && !d.text->empty() && d.kind != DecorationKind::Legend) {
            drawn.name = *d.text;
        } else if (d.name) {
            drawn.name = *d.name;
        } else {
            drawn.name = d.kind == DecorationKind::Note ? "Note"
                : d.kind == DecorationKind::Text        ? "Text"
                : d.kind == DecorationKind::Box         ? "Box"
                : d.kind == DecorationKind::Arrow       ? "Arrow"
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
        drawn.parent = groups[i].parent;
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
                    if (at == e && slot[it->second] != kNone) {
                        out[slot[it->second]].elements.push_back(el.id);
                    }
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

std::vector<ElementId> drop_candidates(const LayoutGraph& graph,
    const std::vector<ElementId>& visible, const ElementId& id, const NameSet& ports)
{
    // Each node's box in the layout graph: its container or group, or none at the top level.
    std::unordered_map<std::string_view, const std::optional<std::string>*> box_of;
    box_of.reserve(graph.nodes.size());
    for (const auto& n : graph.nodes) {
        box_of.emplace(n.id, &n.parent);
    }
    const auto own = box_of.find(id);
    if (own == box_of.end()) {
        return { };
    }
    std::vector<ElementId> out;
    for (const auto& other : visible) {
        const auto it = box_of.find(other);
        if (other != id && it != box_of.end() && *it->second == *own->second
            && !ports.contains(other)) {
            out.push_back(other);
        }
    }
    return out;
}

} // namespace dd::editor
