// Placing within a view: the layout hints and the operations that move, size, route, fit and
// rotate what a view draws, as the canvas asks for them. Port of packages/editor/src/index.ts.

#include "diadraw/editor/editor.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/model/views_dynamic.hpp"

namespace dd::editor {

bool hint_places(const LayoutHint& hint, std::string_view id)
{
    if (const auto* h = std::get_if<PinHint>(&hint)) {
        return h->element == id;
    }
    if (const auto* h = std::get_if<PinAtHint>(&hint)) {
        return h->element == id;
    }
    if (const auto* h = std::get_if<AlignHint>(&hint)) {
        return std::find(h->elements.begin(), h->elements.end(), id) != h->elements.end();
    }
    return false;
}

std::optional<OrderHint> order_for_drop(
    const Geometry& geometry, const ElementId& id, const Box& dropped, const DropLayer& layer)
{
    const Box* was = geometry.nodes.find(id);
    if (!was) {
        return std::nullopt;
    }
    // Layers run across the flow: rows when it goes down or up, columns when it goes sideways.
    const bool rows = layer.direction == Direction::Down || layer.direction == Direction::Up;
    auto across = [rows](const Box& b) { return rows ? b.x + b.width / 2 : b.y + b.height / 2; };
    auto along = [rows](const Box& b) { return rows ? b.y + b.height / 2 : b.x + b.width / 2; };
    // Whether `at` along the flow is in the band `b` covers (false for NaN).
    auto in_band = [rows](double at, const Box& b) {
        const double from = rows ? b.y : b.x;
        return at >= from && at <= from + (rows ? b.height : b.width);
    };
    const double to = across(dropped);
    if (!std::isfinite(to) || (!layer.one_layer && !in_band(along(dropped), *was))) {
        return std::nullopt;
    }
    struct Mate {
        const ElementId* id;
        double at;
    };
    std::vector<Mate> mates;
    mates.reserve(layer.mates.size());
    for (const auto& m : layer.mates) {
        if (m == id) {
            continue;
        }
        const Box* b = geometry.nodes.find(m);
        if (!b) {
            continue;
        }
        if (!layer.one_layer && !in_band(along(*b), *was) && !in_band(along(*was), *b)) {
            continue;
        }
        mates.push_back({ &m, across(*b) });
    }
    if (mates.empty()) {
        return std::nullopt;
    }
    std::stable_sort(
        mates.begin(), mates.end(), [](const Mate& a, const Mate& b) { return a.at < b.at; });
    // The place among the mates: how many lie before it across the flow.
    auto place = [&](double at) {
        return static_cast<std::size_t>(
            std::ranges::count_if(mates, [at](const Mate& m) { return m.at < at; }));
    };
    const std::size_t now = place(to);
    const std::size_t from = place(across(*was));
    if (now == from) {
        return std::nullopt;
    }
    // The mates it passed and the one it now comes before or after, so that each layout (one that
    // pulls an element forward, or one that swaps the named ones among their places) draws it
    // there.
    OrderHint order;
    if (now > from) {
        for (std::size_t k = from; k < now; ++k) {
            order.elements.push_back(*mates[k].id);
        }
        order.elements.push_back(id);
        if (now < mates.size()) {
            order.elements.push_back(*mates[now].id);
        }
    } else {
        if (now > 0) {
            order.elements.push_back(*mates[now - 1].id);
        }
        order.elements.push_back(id);
        for (std::size_t k = now; k < from; ++k) {
            order.elements.push_back(*mates[k].id);
        }
    }
    return order;
}

std::optional<LayoutHint> hint_for_drop(const Geometry& geometry, const ElementId& id,
    const Box& dropped, const std::vector<ElementId>& candidates, bool freeform,
    const std::optional<DropLayer>& layer)
{
    if (freeform) {
        return PinAtHint { id, js_round(dropped.x), js_round(dropped.y), std::nullopt,
            std::nullopt };
    }
    if (layer) {
        if (auto order = order_for_drop(geometry, id, dropped, *layer)) {
            return LayoutHint { std::move(*order) };
        }
    }
    Point c = dropped.center();
    struct Other {
        ElementId id;
        Point c;
        double d;
    };
    std::vector<Other> others;
    for (const auto& o : candidates) {
        if (o == id) {
            continue;
        }
        const Box* box = geometry.nodes.find(o);
        if (!box) {
            continue;
        }
        Point oc = box->center();
        others.push_back({ o, oc, std::hypot(oc.x - c.x, oc.y - c.y) });
    }
    std::stable_sort(
        others.begin(), others.end(), [](const Other& a, const Other& b) { return a.d < b.d; });
    if (others.empty()) {
        return std::nullopt;
    }

    const Other* align_h = nullptr;
    const Other* align_v = nullptr;
    for (const auto& o : others) {
        if (!align_h && std::fabs(o.c.y - c.y) <= kAlignTolerance) {
            align_h = &o;
        }
    }
    for (const auto& o : others) {
        if (!align_v && std::fabs(o.c.x - c.x) <= kAlignTolerance) {
            align_v = &o;
        }
    }
    // The nearer of the two alignments wins; on a tie, horizontal (listed first).
    if (align_h && (!align_v || align_h->d <= align_v->d)) {
        return AlignHint { { align_h->id, id }, Axis::Horizontal };
    }
    if (align_v) {
        return AlignHint { { align_v->id, id }, Axis::Vertical };
    }

    const Other& nearest = others.front();
    double dx = c.x - nearest.c.x;
    double dy = c.y - nearest.c.y;
    Placement placement = std::fabs(dx) > std::fabs(dy)
        ? (dx > 0 ? Placement::RightOf : Placement::LeftOf)
        : dy > 0 ? Placement::Below
                 : Placement::Above;
    return PinHint { id, placement, nearest.id };
}

AdornmentMove adornment_move(const Model& model, const NamedLooks& looks, const Geometry& geometry,
    const ElementId& id, Point to)
{
    const Element* e = model.elements.find(id);
    std::optional<Anchor> anchor = e ? anchor_of(*e, looks) : std::nullopt;
    const Box* parent = anchor ? geometry.nodes.find(*e->parent) : nullptr;
    if (!parent || !geometry.nodes.contains(id)) {
        return { };
    }
    const double dx = to.x - (parent->x + anchor->at.x * parent->width);
    const double dy = to.y - (parent->y + anchor->at.y * parent->height);
    // Where it is already, an imported fractional offset stays as it is.
    if (!std::isfinite(dx) || !std::isfinite(dy)
        || (std::fabs(dx - anchor->offset.x) < 0.5 && std::fabs(dy - anchor->offset.y) < 0.5)) {
        return { true, std::nullopt };
    }
    const std::string offset
        = js_number_string(js_round(dx)) + "," + js_number_string(js_round(dy));
    if (e->style && e->style->find("anchor")) { // a model made without a text
        Element changed = *e;
        changed.style->set("anchorOffset", offset);
        return { true, Operation { op::UpdateElement { std::move(changed) } } };
    }
    // Written in the block that says the offset, or else in the one that says the anchor.
    std::optional<std::size_t> block = looks.block(*e, "anchorOffset");
    if (!block) {
        block = looks.block(*e, "anchor");
    }
    if (!block) {
        return { true, std::nullopt };
    }
    StyleRule changed = model.styles[*block];
    changed.style.set("anchorOffset", offset);
    return { true, Operation { op::UpdateStyleRule { *block, std::move(changed) } } };
}

ViewEdit::ViewEdit(const Model& model, std::string_view view_id)
    : model_(model)
    , view_id_(view_id)
    , view_(model.views.find(view_id))
{
}

Error ViewEdit::missing() const { return fail("View \"", view_id_, "\" not found"); }

Result<std::optional<Operation>> ViewEdit::move_decoration(std::size_t index, Point at) const
{
    if (!view_) {
        return missing();
    }
    if (index >= view_->decorations.size()) {
        return fail("The view has no decoration ", std::to_string(index));
    }
    const Decoration& d = view_->decorations[index];
    if (!std::isfinite(at.x) || !std::isfinite(at.y)) {
        return fail("A decoration cannot move to a point that is not finite");
    }
    if (!d.around.empty() || d.kind == DecorationKind::Arrow) {
        return std::optional<Operation> { }; // drawn where what it is placed by is
    }
    Decoration moved = d;
    moved.at = Point { js_round(at.x), js_round(at.y) };
    moved.placement.reset();
    moved.reference.reset();
    if (moved == d) {
        return std::optional<Operation> { };
    }
    return std::optional<Operation> { op::ReplaceDecoration {
        view_->id, index, std::move(moved) } };
}

namespace {

    /// A name for an unnamed decoration of `view` that is to be an arrow's end: its word and a
    /// number (`note1`, `text2`), taken by no decoration of the view and no element, whose ids
    /// share the view's names.
    std::string fresh_decoration_name(
        const Model& model, const std::vector<Decoration>& decorations, DecorationKind kind)
    {
        const std::string word(decoration_word(kind));
        auto taken = [&](const std::string& name) {
            if (std::any_of(decorations.begin(), decorations.end(),
                    [&](const Decoration& d) { return d.name == name; })) {
                return true;
            }
            // An element named so anywhere, at the top level or inside another (`shop.note1`),
            // which a view of its parent would read the name as.
            for (const Element& e : model.elements) {
                const std::string& id = e.id;
                const auto dot = id.rfind('.');
                if (std::string_view(id).substr(dot == std::string::npos ? 0 : dot + 1) == name) {
                    return true;
                }
            }
            return false;
        };
        for (std::size_t n = 1;; ++n) {
            std::string name = word + std::to_string(n);
            if (!taken(name)) {
                return name;
            }
        }
    }

    /// `target` as an arrow's end in `view`: an element, or a decoration by its name, which an
    /// unnamed one is given first (a ReplaceDecoration in `steps`; `named` keeps the names given
    /// so far, so that both ends of one arrow are not given the same).
    Result<DecorationEnd> arrow_end(const Model& model, const View& view, const ArrowTarget& target,
        std::vector<Operation>& steps, std::vector<Decoration>& named)
    {
        if (!target.decoration) {
            if (!model.elements.contains(target.element)) {
                return fail("Element \"", target.element, "\" not found");
            }
            return DecorationEnd { target.element, false };
        }
        const std::size_t index = *target.decoration;
        if (index >= named.size()) {
            return fail("The view has no decoration ", std::to_string(index));
        }
        Decoration& d = named[index];
        if (d.kind == DecorationKind::Arrow) {
            return fail("An arrow ends at a note, text, box or legend, not at another arrow");
        }
        if (!d.name) {
            d.name = fresh_decoration_name(model, named, d.kind);
            steps.emplace_back(op::ReplaceDecoration { view.id, index, d });
        }
        return DecorationEnd { *d.name, true };
    }

    Result<std::pair<DecorationEnd, DecorationEnd>> arrow_ends(
        const DecorationEnd& from, const DecorationEnd& to)
    {
        if (!from.decoration && !to.decoration) {
            return fail("An arrow ends at a note, text, box or legend: between two elements, add a "
                        "relationship");
        }
        if (from == to) {
            return fail("An arrow joins two different things");
        }
        return std::pair { from, to };
    }

    Operation one_or_batch(std::vector<Operation> steps)
    {
        if (steps.size() == 1) {
            return std::move(steps.front());
        }
        return op::Batch { std::move(steps) };
    }

} // namespace

Result<Operation> ViewEdit::draw_arrow(const ArrowTarget& from, const ArrowTarget& to) const
{
    if (!view_) {
        return missing();
    }
    const Model& model = model_;
    const View* view = view_;
    std::vector<Operation> steps;
    std::vector<Decoration> named = view->decorations;
    auto start = arrow_end(model, *view, from, steps, named);
    if (!start) {
        return start.error();
    }
    auto end = arrow_end(model, *view, to, steps, named);
    if (!end) {
        return end.error();
    }
    auto ends = arrow_ends(*start, *end);
    if (!ends) {
        return ends.error();
    }
    Decoration arrow { .kind = DecorationKind::Arrow };
    arrow.from = std::move(ends->first);
    arrow.to = std::move(ends->second);
    steps.emplace_back(op::AddDecoration { view->id, std::move(arrow), std::nullopt });
    return one_or_batch(std::move(steps));
}

Result<std::optional<Operation>> ViewEdit::reconnect_arrow(
    std::size_t index, End end, const ArrowTarget& onto) const
{
    if (!view_) {
        return missing();
    }
    const Model& model = model_;
    const View* view = view_;
    if (index >= view->decorations.size()
        || view->decorations[index].kind != DecorationKind::Arrow) {
        return fail("The view has no arrow ", std::to_string(index));
    }
    std::vector<Operation> steps;
    std::vector<Decoration> named = view->decorations;
    auto moved = arrow_end(model, *view, onto, steps, named);
    if (!moved) {
        return moved.error();
    }
    Decoration arrow = view->decorations[index];
    if (!arrow.from || !arrow.to) {
        return fail("The arrow ", std::to_string(index), " has no ends");
    }
    (end == End::Source ? arrow.from : arrow.to) = *moved;
    if (arrow == view->decorations[index]) {
        return std::optional<Operation> { };
    }
    auto ends = arrow_ends(*arrow.from, *arrow.to);
    if (!ends) {
        return ends.error();
    }
    steps.emplace_back(op::ReplaceDecoration { view->id, index, std::move(arrow) });
    return std::optional<Operation> { one_or_batch(std::move(steps)) };
}

namespace {

    /// `was` (an `order` that named `id`, without it) with `id` put back at the place `order` gives
    /// it: between its neighbours there when `was` has them next to each other, after the one
    /// before when that is `was`'s last (the one after then follows it), or before the one after
    /// when that is its first. Nothing when it fits none of these, or when the result would not
    /// order all of `order`.
    std::optional<std::vector<ElementId>> reorder_in(
        std::vector<ElementId> was, const ElementId& id, const std::vector<ElementId>& order)
    {
        const auto self = std::ranges::find(order, id);
        if (self == order.end()) {
            return std::nullopt;
        }
        const ElementId* before = self != order.begin() ? &*(self - 1) : nullptr;
        const ElementId* after = self + 1 != order.end() ? &*(self + 1) : nullptr;
        const auto before_at = before ? std::ranges::find(was, *before) : was.end();
        const auto after_at = after ? std::ranges::find(was, *after) : was.end();
        if (before_at != was.end()) {
            const auto next = before_at + 1;
            if (after ? after_at != was.end() && after_at == next : next == was.end()) {
                was.insert(next, id);
            } else if (after && after_at == was.end() && next == was.end()) {
                was.push_back(id);
                was.push_back(*after);
            } else {
                return std::nullopt;
            }
        } else if (after_at == was.begin() && after_at != was.end()) {
            // Nothing before it in `was`: the one before goes in too, when there is one.
            std::vector<ElementId> front;
            if (before) {
                front.push_back(*before);
            }
            front.push_back(id);
            was.insert(was.begin(), front.begin(), front.end());
        } else {
            return std::nullopt;
        }
        // Every name of `order` in its order (those it passed included), or the line would say
        // less.
        auto at = was.begin();
        for (const auto& e : order) {
            at = std::ranges::find(at, was.end(), e);
            if (at == was.end()) {
                return std::nullopt;
            }
        }
        return was;
    }

    /// Whether a hint that places `id` still holds when `id` moves along its layer in a flow going
    /// `direction`: a pin along the flow (`below` in a downward one), or an `align` along the
    /// layer.
    bool holds_along_layer(const LayoutHint& hint, Direction direction)
    {
        const bool rows = direction == Direction::Down || direction == Direction::Up;
        if (const auto* pin = std::get_if<PinHint>(&hint)) {
            return rows
                ? pin->placement == Placement::Below || pin->placement == Placement::Above
                : pin->placement == Placement::LeftOf || pin->placement == Placement::RightOf;
        }
        if (const auto* align = std::get_if<AlignHint>(&hint)) {
            return (align->axis == Axis::Horizontal) == rows;
        }
        return false;
    }

    /// ViewEdit::place for an `order` along a layer: `placing` are the view's hints that place
    /// `id`.
    Operation row_order_operation(const View& view, std::string_view view_id, const ElementId& id,
        OrderHint order, const std::vector<std::size_t>& placing)
    {
        // What each changed hint becomes, by index: nothing removes it.
        std::map<std::size_t, std::optional<LayoutHint>> changes;
        // A hint that holds the element only in a list (`align`, `order`) loses it; one left with
        // fewer than two names goes.
        auto without_id = [&](std::vector<ElementId> elements) {
            std::erase(elements, id);
            return elements;
        };
        for (std::size_t i : placing) {
            const LayoutHint& hint = view.hints[i];
            if (holds_along_layer(hint, view.layout.direction)) {
                continue;
            }
            if (const auto* align = std::get_if<AlignHint>(&hint)) {
                auto rest = without_id(align->elements);
                changes.emplace(i,
                    rest.size() < 2
                        ? std::nullopt
                        : std::optional<LayoutHint> { AlignHint { std::move(rest), align->axis } });
            } else {
                changes.emplace(i, std::nullopt);
            }
        }
        std::optional<std::size_t> last;
        std::vector<ElementId> last_rest;
        for (std::size_t i = 0; i < view.hints.size(); ++i) {
            const auto* was = std::get_if<OrderHint>(&view.hints[i]);
            if (!was || std::ranges::find(was->elements, id) == was->elements.end()) {
                continue;
            }
            auto rest = without_id(was->elements);
            changes[i]
                = rest.size() < 2 ? std::nullopt : std::optional<LayoutHint> { OrderHint { rest } };
            last = i;
            last_rest = std::move(rest);
        }
        bool absorbed = false;
        if (last) {
            if (auto into = reorder_in(std::move(last_rest), id, order.elements)) {
                absorbed = true;
                // Already what the line says: it stays as it is.
                if (*into == std::get<OrderHint>(view.hints[*last]).elements) {
                    changes.erase(*last);
                } else {
                    changes[*last] = LayoutHint { OrderHint { std::move(*into) } };
                }
            }
        }
        op::Batch batch;
        // Rewritten in place first, then removed last first, so the indices hold.
        for (auto& [i, change] : changes) {
            if (change) {
                batch.operations.emplace_back(
                    op::ReplaceHint { std::string(view_id), i, std::move(*change) });
            }
        }
        for (auto it = changes.rbegin(); it != changes.rend(); ++it) {
            if (!it->second) {
                batch.operations.emplace_back(op::RemoveHint { std::string(view_id), it->first });
            }
        }
        if (!absorbed) {
            batch.operations.emplace_back(
                op::AddHint { std::string(view_id), std::move(order), std::nullopt });
        }
        return Operation { std::move(batch) };
    }

} // namespace

Result<Operation> ViewEdit::place(const ElementId& id, LayoutHint hint) const
{
    if (!view_) {
        return missing();
    }
    std::vector<std::size_t> placing;
    for (std::size_t i = 0; i < view_->hints.size(); ++i) {
        if (hint_places(view_->hints[i], id)) {
            placing.push_back(i);
        }
    }
    if (auto* at = std::get_if<PinAtHint>(&hint); at && !at->width) {
        for (std::size_t i : placing) {
            if (const auto* was = std::get_if<PinAtHint>(&view_->hints[i]);
                was && was->width && was->height) {
                at->width = was->width;
                at->height = was->height;
            }
        }
    }
    if (auto* order = std::get_if<OrderHint>(&hint)) {
        return row_order_operation(*view_, view_id_, id, std::move(*order), placing);
    }
    op::Batch batch;
    // A hint of the same sort (a `pin … at` moved or resized) is rewritten where it stands; the
    // others are removed, last first so the indices hold, and a new sort of hint is appended.
    bool in_place = !placing.empty() && view_->hints[placing.back()].index() == hint.index();
    if (in_place) {
        batch.operations.emplace_back(op::ReplaceHint { view_id_, placing.back(), hint });
    }
    for (std::size_t i = placing.size() - (in_place ? 1 : 0); i-- > 0;) {
        batch.operations.emplace_back(op::RemoveHint { view_id_, placing[i] });
    }
    if (!in_place) {
        batch.operations.emplace_back(op::AddHint { view_id_, std::move(hint), std::nullopt });
    }
    return Operation { std::move(batch) };
}

Result<std::optional<Operation>> ViewEdit::unplace(const ElementId& id) const
{
    if (!view_) {
        return missing();
    }
    // The lifelines of a sequence are in no container.
    if (view_->layout.algorithm == "sequence") {
        return std::optional<Operation> { };
    }
    // Whether a hint is about something that goes with it.
    auto with_it = [&](const ElementId& e) { return e == id || model_.is_inside(e, id); };
    std::vector<Operation> steps;
    std::vector<std::size_t> removed;
    // An `align` or `order` loses it, and what is inside it when the list names anything outside.
    auto leave = [&](std::size_t i, auto list) {
        const bool outside = !std::ranges::all_of(list.elements, with_it);
        const std::size_t gone = std::erase_if(
            list.elements, [&](const ElementId& e) { return e == id || (outside && with_it(e)); });
        if (gone == 0) {
            return;
        }
        if (list.elements.size() < 2) {
            removed.push_back(i);
        } else {
            steps.emplace_back(op::ReplaceHint { view_id_, i, std::move(list) });
        }
    };
    for (std::size_t i = 0; i < view_->hints.size(); ++i) {
        const LayoutHint& hint = view_->hints[i];
        if (const auto* at = std::get_if<PinAtHint>(&hint)) {
            // A point inside it would hold it where it was.
            if (with_it(at->element)) {
                removed.push_back(i);
            }
        } else if (const auto* pin = std::get_if<PinHint>(&hint)) {
            // One between it and what stayed behind would tie the two containers together.
            if (pin->element == id || with_it(pin->element) != with_it(pin->reference)) {
                removed.push_back(i);
            }
        } else if (const auto* align = std::get_if<AlignHint>(&hint)) {
            leave(i, *align);
        } else if (const auto* order = std::get_if<OrderHint>(&hint)) {
            leave(i, *order);
        }
    }
    // Rewritten in place first, then removed last first, so the indices hold.
    for (auto it = removed.rbegin(); it != removed.rend(); ++it) {
        steps.emplace_back(op::RemoveHint { view_id_, *it });
    }
    if (steps.empty()) {
        return std::optional<Operation> { };
    }
    return std::optional<Operation> { one_or_batch(std::move(steps)) };
}

Result<Operation> ViewEdit::order(LayoutHint hint) const
{
    if (!view_) {
        return missing();
    }
    // The view's first `order` becomes the new one where it stands; any others go, last first.
    std::vector<std::size_t> orders;
    for (std::size_t i = 0; i < view_->hints.size(); ++i) {
        if (std::holds_alternative<OrderHint>(view_->hints[i])) {
            orders.push_back(i);
        }
    }
    op::Batch batch;
    if (orders.empty()) {
        batch.operations.emplace_back(op::AddHint { view_id_, std::move(hint), std::nullopt });
        return Operation { std::move(batch) };
    }
    batch.operations.emplace_back(op::ReplaceHint { view_id_, orders.front(), std::move(hint) });
    for (std::size_t i = orders.size(); i-- > 1;) {
        batch.operations.emplace_back(op::RemoveHint { view_id_, orders[i] });
    }
    return Operation { std::move(batch) };
}

Result<std::optional<Operation>> ViewEdit::route(
    const RelationshipId& relationship, const std::vector<Point>& points) const
{
    if (!view_) {
        return missing();
    }
    if (!model_.relationships.contains(relationship)) {
        return fail("Relationship \"", relationship, "\" not found");
    }
    std::vector<std::size_t> routes;
    for (std::size_t i = 0; i < view_->hints.size(); ++i) {
        if (const auto* r = std::get_if<RouteHint>(&view_->hints[i]);
            r && r->relationship == relationship) {
            routes.push_back(i);
        }
    }
    // The last route wins in a fixed layout, so it is the one whose `from` and `to` stay.
    const RouteHint* was
        = routes.empty() ? nullptr : &std::get<RouteHint>(view_->hints[routes.back()]);
    RouteHint route { relationship, { }, was ? was->exit : std::nullopt,
        was ? was->entry : std::nullopt };
    for (const auto& p : points) {
        route.points.push_back({ js_round(p.x), js_round(p.y) });
    }
    bool empty = route.points.empty() && !route.exit && !route.entry;
    if (was && routes.size() == 1 && *was == route) {
        return std::optional<Operation> { };
    }
    if (!was && empty) {
        return std::optional<Operation> { };
    }
    op::Batch batch;
    if (!empty) {
        if (was) {
            batch.operations.emplace_back(
                op::ReplaceHint { view_id_, routes.back(), std::move(route) });
        } else {
            batch.operations.emplace_back(op::AddHint { view_id_, std::move(route), std::nullopt });
        }
    }
    for (std::size_t i = routes.size(); i-- > 0;) {
        if (empty || i + 1 < routes.size()) {
            batch.operations.emplace_back(op::RemoveHint { view_id_, routes[i] });
        }
    }
    if (batch.operations.size() == 1) {
        return std::optional<Operation> { std::move(batch.operations.front()) };
    }
    return std::optional<Operation> { Operation { std::move(batch) } };
}

Result<std::optional<Operation>> ViewEdit::move(
    const Geometry& geometry, const std::vector<ElementId>& ids, Point offset) const
{
    if (!view_) {
        return missing();
    }
    // A NaN or infinite offset would be printed into the text as `null`.
    if (!std::isfinite(offset.x) || !std::isfinite(offset.y)) {
        return fail("The offset must be finite");
    }
    if (offset.x == 0 && offset.y == 0) {
        return std::optional<Operation> { };
    }
    const auto& hints = view_->hints;
    // What places each element, found in one pass (an `align` places all of its elements).
    std::map<std::string_view, std::vector<std::size_t>, std::less<>> placing;
    for (std::size_t i = 0; i < hints.size(); ++i) {
        if (const auto* pin = std::get_if<PinHint>(&hints[i])) {
            placing[pin->element].push_back(i);
        } else if (const auto* at = std::get_if<PinAtHint>(&hints[i])) {
            placing[at->element].push_back(i);
        } else if (const auto* align = std::get_if<AlignHint>(&hints[i])) {
            for (const auto& e : align->elements) {
                placing[e].push_back(i);
            }
        }
    }
    // The same hints `ViewEdit::place` would leave, planned against the view as it stands: every
    // rewrite first (a rewrite keeps every index), then the removals last first, then the new
    // hints. A run of rewrites patches the text in one pass.
    std::vector<Operation> replaced, added;
    std::set<std::size_t, std::greater<>> removed;
    std::set<std::string_view, std::less<>> moving;
    for (const auto& id : ids) {
        if (geometry.nodes.contains(id) && model_.elements.contains(id)) {
            moving.insert(id);
        }
    }
    // The drawn children of each container (only a fixed view wraps unpinned containers round
    // them).
    bool fixed = view_->layout.algorithm == "fixed";
    std::map<std::string_view, std::vector<std::string_view>, std::less<>> children;
    // Adornments ride on their parents and do not count: they neither make nor size a container.
    // Nor do ports, which sit on their owner's edge and follow it.
    const NamedLooks looks(model_.styles);
    if (fixed) {
        const KindBaseResolver library = library::builtin_kind_bases(model_.libraries);
        for (const auto& e : model_.elements) {
            if (e.parent && !anchor_of(e, looks) && geometry.nodes.contains(e.id)
                && geometry.nodes.contains(*e.parent)
                && !is_port_kind(model_.kinds, e.kind, library)) {
                children[*e.parent].push_back(e.id);
            }
        }
    }
    std::set<std::string_view, std::less<>> done;
    for (const auto& id : ids) {
        if (!moving.count(id) || !done.insert(id).second) {
            continue;
        }
        const Box* box = geometry.nodes.find(id);
        if (fixed) {
            // An adornment rides on its parent: moved with it, it needs nothing; moved alone, it
            // keeps its parent and its spot on it, offset to where it was dropped.
            AdornmentMove adorned = adornment_move(
                model_, looks, geometry, id, { box->x + offset.x, box->y + offset.y });
            if (adorned.adornment) {
                // An adornment exists and has a drawn parent.
                const Element* e = model_.elements.find(id);
                if (!moving.count(*e->parent) && adorned.change) {
                    added.push_back(std::move(*adorned.change));
                }
                continue;
            }
        }
        PinAtHint pin { id, js_round(box->x + offset.x), js_round(box->y + offset.y), std::nullopt,
            std::nullopt };
        auto found = placing.find(std::string_view(id));
        std::vector<std::size_t> own
            = found == placing.end() ? std::vector<std::size_t> { } : found->second;
        bool pinned_at = std::any_of(own.begin(), own.end(),
            [&](std::size_t i) { return std::holds_alternative<PinAtHint>(hints[i]); });
        if (auto kids = children.find(std::string_view(id));
            fixed && kids != children.end() && !pinned_at) {
            // A fixed view wraps an unpinned container round its children: when they all move, it
            // follows them as it is; otherwise it is pinned at its drawn size, as the drag showed
            // it.
            if (std::all_of(kids->second.begin(), kids->second.end(),
                    [&](std::string_view k) { return moving.count(k); })) {
                continue;
            }
            pin.width = std::max(1.0, js_round(box->width));
            pin.height = std::max(1.0, js_round(box->height));
        }
        for (std::size_t i : own) {
            if (const auto* was = std::get_if<PinAtHint>(&hints[i]);
                was && was->width && was->height) {
                pin.width = was->width;
                pin.height = was->height;
            }
        }
        bool in_place = !own.empty() && std::holds_alternative<PinAtHint>(hints[own.back()]);
        if (in_place) {
            // A move that rounds to nothing (a fraction of a unit at a high zoom) leaves its pin
            // alone.
            if (!(own.size() == 1 && std::get<PinAtHint>(hints[own.back()]) == pin)) {
                replaced.emplace_back(op::ReplaceHint { view_id_, own.back(), std::move(pin) });
            }
            own.pop_back();
        } else {
            added.emplace_back(op::AddHint { view_id_, std::move(pin), std::nullopt });
        }
        removed.insert(own.begin(), own.end());
    }
    if (fixed) {
        // A line whose two ends both move keeps its shape: its bend points move with them. Its last
        // route is the one a fixed layout draws; earlier ones go, as `ViewEdit::route` leaves them.
        std::map<std::string_view, std::vector<std::size_t>, std::less<>> routes;
        for (std::size_t i = 0; i < hints.size(); ++i) {
            if (const auto* route = std::get_if<RouteHint>(&hints[i])) {
                routes[route->relationship].push_back(i);
            }
        }
        for (const auto& [id, at] : routes) {
            const auto& last = std::get<RouteHint>(hints[at.back()]);
            const Relationship* r = model_.relationships.find(id);
            if (last.points.empty() || !r || !moving.count(r->source.element)
                || !moving.count(r->target.element)) {
                continue;
            }
            RouteHint shifted { last.relationship, { }, last.exit, last.entry };
            shifted.points.reserve(last.points.size());
            for (const auto& p : last.points) {
                shifted.points.push_back({ js_round(p.x + offset.x), js_round(p.y + offset.y) });
            }
            if (!(at.size() == 1 && shifted == last)) {
                replaced.emplace_back(op::ReplaceHint { view_id_, at.back(), std::move(shifted) });
            }
            removed.insert(at.begin(), at.end() - 1);
        }
    }
    std::vector<Operation> steps = std::move(replaced);
    for (std::size_t i : removed) {
        steps.emplace_back(op::RemoveHint { view_id_, i });
    }
    for (auto& step : added) {
        steps.push_back(std::move(step));
    }
    if (steps.empty()) {
        return std::optional<Operation> { };
    }
    if (steps.size() == 1) {
        return std::optional<Operation> { std::move(steps.front()) };
    }
    return std::optional<Operation> { Operation { op::Batch { std::move(steps) } } };
}

template <class T>
Result<std::optional<Operation>> ViewEdit::subject(const ElementId& id, std::optional<T> hint) const
{
    if (!view_) {
        return missing();
    }
    if (!model_.elements.contains(id)) {
        return fail("Element \"", id, "\" not found");
    }
    std::vector<std::size_t> found;
    for (std::size_t i = 0; i < view_->hints.size(); ++i) {
        if (const auto* h = std::get_if<T>(&view_->hints[i]); h && h->element == id) {
            found.push_back(i);
        }
    }
    if (!hint && found.empty()) {
        return std::optional<Operation> { };
    }
    if (hint && found.size() == 1 && std::get<T>(view_->hints[found[0]]) == *hint) {
        return std::optional<Operation> { };
    }
    op::Batch batch;
    if (hint) {
        if (!found.empty()) {
            batch.operations.emplace_back(op::ReplaceHint { view_id_, found.back(), *hint });
        } else {
            batch.operations.emplace_back(op::AddHint { view_id_, *hint, std::nullopt });
        }
    }
    // Last first, so the indices hold.
    for (std::size_t i = found.size(); i-- > 0;) {
        if (!hint || i + 1 < found.size()) {
            batch.operations.emplace_back(op::RemoveHint { view_id_, found[i] });
        }
    }
    if (batch.operations.size() == 1) {
        return std::optional<Operation> { std::move(batch.operations.front()) };
    }
    return std::optional<Operation> { Operation { std::move(batch) } };
}

Result<std::optional<Operation>> ViewEdit::size(
    const ElementId& id, std::optional<Size> wanted) const
{
    std::optional<SizeHint> hint;
    if (wanted) {
        hint = SizeHint { id, std::max(1.0, js_round(wanted->width)),
            std::max(1.0, js_round(wanted->height)) };
    }
    return subject(id, hint);
}

Result<std::optional<Operation>> ViewEdit::fit(
    const std::vector<ElementId>& ids, const KindBaseResolver& library) const
{
    if (!view_) {
        return missing();
    }
    for (const auto& id : ids) {
        if (!model_.elements.contains(id)) {
            return fail("Element \"", id, "\" not found");
        }
    }
    const std::set<std::string_view> fitted(ids.begin(), ids.end());
    // In a fixed view a container without a pin wraps its children; with one it keeps its box.
    std::set<std::string, std::less<>> containers;
    if (view_->layout.algorithm == "fixed") {
        auto resolved = resolve_view(
            model_, view_id_, library ? library : library::builtin_kind_bases(model_.libraries));
        if (!resolved) {
            return resolved.error();
        }
        const NamedLooks looks(resolved->styles);
        // An adornment or a port does not make its parent a container.
        for (const auto& e : resolved->elements) {
            if (e.parent && !anchor_of(e, looks) && !resolved->is_port(e.id)
                && fitted.contains(*e.parent)) {
                containers.insert(*e.parent);
            }
        }
    }
    op::Batch batch;
    // Last first, so the indices hold.
    for (std::size_t i = view_->hints.size(); i-- > 0;) {
        const LayoutHint& hint = view_->hints[i];
        if (const auto* size = std::get_if<SizeHint>(&hint);
            size && fitted.contains(size->element)) {
            batch.operations.emplace_back(op::RemoveHint { view_id_, i });
        } else if (const auto* pin = std::get_if<PinAtHint>(&hint);
            pin && fitted.contains(pin->element)) {
            if (containers.contains(pin->element)) {
                batch.operations.emplace_back(op::RemoveHint { view_id_, i });
            } else if (pin->width || pin->height) {
                PinAtHint placed { pin->element, pin->x, pin->y, std::nullopt, std::nullopt };
                batch.operations.emplace_back(op::ReplaceHint { view_id_, i, std::move(placed) });
            }
        }
    }
    if (batch.operations.empty()) {
        return std::optional<Operation> { };
    }
    if (batch.operations.size() == 1) {
        return std::optional<Operation> { std::move(batch.operations.front()) };
    }
    return std::optional<Operation> { Operation { std::move(batch) } };
}

Result<std::optional<Operation>> ViewEdit::connector(
    const RelationshipId& relationship, const std::optional<std::string>& label) const
{
    if (!view_) {
        return missing();
    }
    if (!model_.relationships.contains(relationship)) {
        return fail("Relationship \"", relationship, "\" not found");
    }
    if (label && label->empty()) {
        return fail("A line's connectors are matched by their label; write one, such as \"A\"");
    }
    if (label && view_->layout.algorithm == "sequence") {
        return fail("A sequence view draws steps, not lines, so it draws no connectors");
    }
    if (label && draws_scenario_on_boxes(model_, *view_)) {
        return fail("A scenario drawn on the boxes draws its messages, not lines, so it draws no "
                    "connectors");
    }
    std::vector<std::size_t> connectors, routes;
    for (std::size_t i = 0; i < view_->hints.size(); ++i) {
        if (const auto* c = std::get_if<ConnectorHint>(&view_->hints[i]);
            c && c->relationship == relationship) {
            connectors.push_back(i);
        } else if (const auto* r = std::get_if<RouteHint>(&view_->hints[i]);
            r && r->relationship == relationship) {
            routes.push_back(i);
        }
    }
    op::Batch batch;
    // The hints that go, last first so that the indices before them hold.
    std::vector<std::size_t> removed;
    if (label) {
        ConnectorHint hint { relationship, *label };
        if (connectors.empty()) {
            removed = routes;
        } else {
            // The last connector wins; the earlier ones and every route go.
            if (std::get<ConnectorHint>(view_->hints[connectors.back()]) != hint) {
                batch.operations.emplace_back(
                    op::ReplaceHint { view_id_, connectors.back(), hint });
            }
            removed.assign(connectors.begin(), connectors.end() - 1);
            removed.insert(removed.end(), routes.begin(), routes.end());
        }
        std::sort(removed.begin(), removed.end());
        for (std::size_t i = removed.size(); i-- > 0;) {
            batch.operations.emplace_back(op::RemoveHint { view_id_, removed[i] });
        }
        if (connectors.empty()) {
            batch.operations.emplace_back(op::AddHint { view_id_, std::move(hint), std::nullopt });
        }
    } else {
        for (std::size_t i = connectors.size(); i-- > 0;) {
            batch.operations.emplace_back(op::RemoveHint { view_id_, connectors[i] });
        }
    }
    if (batch.operations.empty()) {
        return std::optional<Operation> { };
    }
    if (batch.operations.size() == 1) {
        return std::optional<Operation> { std::move(batch.operations.front()) };
    }
    return std::optional<Operation> { Operation { std::move(batch) } };
}

std::optional<std::string> ViewEdit::connector_label(const RelationshipId& relationship) const
{
    if (!view_) {
        return std::nullopt;
    }
    // The last connector for the line wins, as it does when the view is drawn.
    for (auto it = view_->hints.rbegin(); it != view_->hints.rend(); ++it) {
        if (const auto* c = std::get_if<ConnectorHint>(&*it);
            c && c->relationship == relationship) {
            return c->label;
        }
    }
    return std::nullopt;
}

std::string ViewEdit::free_connector_label() const
{
    std::set<std::string_view, std::less<>> taken;
    if (view_) {
        for (const auto& h : view_->hints) {
            if (const auto* c = std::get_if<ConnectorHint>(&h)) {
                taken.insert(c->label);
            }
        }
    }
    for (int round = 0;; ++round) {
        for (char letter = 'A'; letter <= 'Z'; ++letter) {
            std::string label(1, letter);
            if (round > 0) {
                label += std::to_string(round);
            }
            if (!taken.contains(label)) {
                return label;
            }
        }
    }
}

Result<std::optional<Operation>> ViewEdit::rotate(const ElementId& id, double degrees) const
{
    double d = std::fmod(degrees, 360);
    if (d > 180) {
        d -= 360;
    }
    if (d <= -180) {
        d += 360;
    }
    d = js_round(d * 10) / 10;
    if (d == -180) {
        d = 180;
    }
    std::optional<RotateHint> hint;
    if (d != 0) {
        hint = RotateHint { id, d };
    }
    return subject(id, hint);
}

} // namespace dd::editor
