// Placing within a view: the layout hints and the operations that move, size, route, fit and
// rotate what a view draws, as the canvas asks for them. Port of packages/editor/src/index.ts.

#include "diadraw/editor/editor.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <iterator>
#include <map>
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
#include "diadraw/model/views.hpp"
#include "diadraw/model/views_dynamic.hpp"
#include "editor_detail.hpp"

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
    if (const auto* h = std::get_if<PinEndHint>(&hint)) {
        return std::ranges::find(h->elements, id) != h->elements.end();
    }
    return false;
}

namespace {

    /// A `pin … first` or `last` that names others than `gone` too, without those: the others stay
    /// pinned. So does an `align` when `keeps_align`: one written with a selector, which says more
    /// than where they are. Nothing when too little is left, or it is another hint.
    std::optional<LayoutHint> list_without(
        const LayoutHint& hint, const std::unordered_set<std::string_view>& gone, bool keeps_align)
    {
        auto rest_of = [&](const std::vector<Selector>& all) {
            std::vector<Selector> rest;
            std::ranges::copy_if(all, std::back_inserter(rest),
                [&](const Selector& s) { return !gone.contains(s); });
            return rest;
        };
        if (const auto* end = std::get_if<PinEndHint>(&hint)) {
            if (auto rest = rest_of(end->elements); !rest.empty()) {
                return PinEndHint { std::move(rest), end->end };
            }
        } else if (const auto* align = std::get_if<AlignHint>(&hint); align && keeps_align) {
            if (auto rest = rest_of(align->elements); can_line_up(rest)) {
                return AlignHint { std::move(rest), align->axis };
            }
        }
        return std::nullopt;
    }

    /// Tells how a box drawn beside `id` is before the containers round `id` turn: hints say where
    /// their elements are there. Refers to `geometry`.
    auto before_turn_of(const Geometry& geometry, std::string_view id)
    {
        const auto frame = geometry.pin_frames.find(id);
        const std::string* round = frame == geometry.pin_frames.end() ? nullptr : &frame->second;
        return [&geometry, round](
                   const Box& box) { return round ? upright_beside(geometry, *round, box) : box; };
    }

} // namespace

const std::string* detail::innermost_round(
    const PinFrames& frames, const std::string& a, const std::string& b)
{
    // No more steps than elements: parents read from JSON may form a cycle.
    std::unordered_set<std::string_view> round { a };
    for (auto up = frames.find(a); up != frames.end() && round.insert(up->second).second;
        up = frames.find(up->second)) { }
    const std::string* at = &b;
    for (std::size_t steps = 0; steps <= frames.size(); ++steps) {
        if (round.contains(*at)) {
            return at;
        }
        const auto up = frames.find(*at);
        if (up == frames.end()) {
            break;
        }
        at = &up->second;
    }
    return nullptr;
}

const ElementId* detail::drawn_end(
    const Model& model, const Geometry& geometry, const ElementId& end)
{
    const Element* e = model.elements.find(end);
    std::size_t steps = 0;
    while (e && !geometry.nodes.contains(e->id) && steps++ < model.elements.size()) {
        e = e->parent ? model.elements.find(*e->parent) : nullptr;
    }
    return e && geometry.nodes.contains(e->id) ? &e->id : nullptr;
}

/// Notes which boxes hold others in this layout.
detail::BoxesRound::BoxesRound(const Model& model, const Geometry& geometry)
    : model_(model)
    , geometry_(geometry)
{
    for (const auto& [_, frame] : geometry.pin_frames) {
        holders_.insert(frame);
    }
}

const std::string* detail::BoxesRound::of(const Relationship& line)
{
    auto hidden = [&](const Endpoint& end) {
        return !end.relationship && !drawn_end(model_, geometry_, end.element);
    };
    if (hidden(line.source) || hidden(line.target)) {
        return nullptr;
    }
    // The lines it ends on come first, each once however many end on it. A ring, which a model
    // read from JSON may have, meets a line that is not known yet: the page is round that one.
    std::vector<const Relationship*> waiting;
    if (!round_.contains(line.id)) {
        waiting.push_back(&line);
    }
    while (!waiting.empty()) {
        const Relationship& next = *waiting.back();
        const auto round = round_.try_emplace(next.id, nullptr).first;
        const Relationship* first = nullptr;
        for (const Endpoint* end : { &next.source, &next.target }) {
            if (end->relationship && !first && !round_.contains(*end->relationship)) {
                first = model_.relationships.find(*end->relationship);
            }
        }
        if (first) {
            waiting.push_back(first);
            continue;
        }
        round->second = round_ends(next);
        waiting.pop_back();
    }
    return round_.find(line.id)->second;
}

/// The innermost box round both ends of the line, once `round_` has the lines its ends are on.
const std::string* detail::BoxesRound::round_ends(const Relationship& line) const
{
    const PinFrames& frames = geometry_.pin_frames;
    const std::string* round = nullptr;
    for (const Endpoint* end : { &line.source, &line.target }) {
        const std::string* box = nullptr;
        if (end->relationship) {
            const auto on = round_.find(*end->relationship);
            box = on == round_.end() ? nullptr : on->second;
            if (!box) {
                return nullptr;
            }
        } else {
            box = drawn_end(model_, geometry_, end->element);
            if (!box) {
                continue; // hidden: a connector stands at the other end, or nothing is drawn
            }
        }
        round = round ? innermost_round(frames, *round, *box) : box;
        if (!round) {
            return nullptr;
        }
    }
    if (round && !holders_.contains(*round)) {
        // A box that holds nothing is not round its line to itself.
        const auto up = frames.find(*round);
        return up == frames.end() ? nullptr : &up->second;
    }
    return round;
}

std::vector<Operation> detail::keep_bends(const Model& model, const View& view, const Geometry& was,
    const Geometry& now, const ElementId& id)
{
    std::vector<Operation> steps;
    const Box* at = was.nodes.find(id);
    if (!at) {
        return steps;
    }
    // The same for every point: the turns round `id` and its own do not change.
    const Point from = before_turns(was, &id, at->center()),
                to = before_turns(now, &id, at->center());
    const Point by { to.x - from.x, to.y - from.y };
    if (std::fabs(by.x) <= 1e-6 && std::fabs(by.y) <= 1e-6) {
        return steps;
    }
    BoxesRound boxes(model, was);
    const PinFrames& frames = was.pin_frames;
    auto inside = [&](const std::string* box) {
        // No more steps than elements: parents read from JSON may form a cycle.
        for (std::size_t up = 0; box && *box != id && up <= frames.size(); ++up) {
            const auto next = frames.find(*box);
            box = next == frames.end() ? nullptr : &next->second;
        }
        return box && *box == id;
    };
    for (std::size_t i = 0; i < view.hints.size(); ++i) {
        const auto* route = std::get_if<RouteHint>(&view.hints[i]);
        const Relationship* r = route && !route->points.empty()
            ? model.relationships.find(route->relationship)
            : nullptr;
        if (!r || !inside(boxes.of(*r))) {
            continue;
        }
        RouteHint shifted = *route;
        for (Point& p : shifted.points) {
            p = { pin_coordinate(p.x + by.x), pin_coordinate(p.y + by.y) };
        }
        steps.emplace_back(op::ReplaceHint { view.id, i, std::move(shifted) });
    }
    return steps;
}

std::optional<OrderHint> order_for_drop(
    const Geometry& geometry, const ElementId& id, const Box& dropped, const DropLayer& layer)
{
    const Box* drawn = geometry.nodes.find(id);
    if (!drawn) {
        return std::nullopt;
    }
    const auto before_turn = before_turn_of(geometry, id);
    const Box was = before_turn(*drawn);
    const Box now_at = before_turn(dropped);
    // Layers run across the flow: rows when it goes down or up, columns when it goes sideways.
    const bool rows = layer.direction == Direction::Down || layer.direction == Direction::Up;
    auto across = [rows](const Box& b) { return rows ? b.x + b.width / 2 : b.y + b.height / 2; };
    auto along = [rows](const Box& b) { return rows ? b.y + b.height / 2 : b.x + b.width / 2; };
    // Whether `at` along the flow is in the band `b` covers (false for NaN).
    auto in_band = [rows](double at, const Box& b) {
        const double from = rows ? b.y : b.x;
        return at >= from && at <= from + (rows ? b.height : b.width);
    };
    const double to = across(now_at);
    if (!std::isfinite(to) || (!layer.one_layer && !in_band(along(now_at), was))) {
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
        const Box* mate = geometry.nodes.find(m);
        if (!mate) {
            continue;
        }
        const Box b = before_turn(*mate);
        if (!layer.one_layer && !in_band(along(b), was) && !in_band(along(was), b)) {
            continue;
        }
        mates.push_back({ &m, across(b) });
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
    const std::size_t from = place(across(was));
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

std::optional<PinEndHint> flow_end_for_drop(
    const Geometry& geometry, const ElementId& id, const Box& dropped, const DropLayer& layer)
{
    const bool rows = layer.direction == Direction::Down || layer.direction == Direction::Up;
    const bool forward = layer.direction == Direction::Down || layer.direction == Direction::Right;
    auto from = [rows](const Box& b) { return rows ? b.y : b.x; };
    auto to = [rows](const Box& b) { return rows ? b.y + b.height : b.x + b.width; };
    // The boxes as they are before the containers round them turn, where the flow goes its way.
    const auto before_turn = before_turn_of(geometry, id);
    const Box at = before_turn(dropped);
    if (!std::isfinite(from(at)) || !std::isfinite(to(at))) {
        return std::nullopt;
    }
    // Out of the band it covered: a drop within it lines up or pins as before.
    const Box* drawn = geometry.nodes.find(id);
    if (!drawn) {
        return std::nullopt;
    }
    if (const Box was = before_turn(*drawn); to(at) > from(was) && from(at) < to(was)) {
        return std::nullopt;
    }
    // Wholly before, or wholly after, every other box the layout lays out with it, along the flow.
    bool before = true, after = true, any = false;
    for (const auto& m : layer.mates) {
        if (m == id) {
            continue;
        }
        const Box* mate = geometry.nodes.find(m);
        if (!mate) {
            continue;
        }
        const Box b = before_turn(*mate);
        any = true;
        before = before && (forward ? to(at) <= from(b) : from(at) >= to(b));
        after = after && (forward ? from(at) >= to(b) : to(at) <= from(b));
    }
    if (!any || before == after) {
        return std::nullopt;
    }
    return PinEndHint { { id }, before ? FlowEnd::First : FlowEnd::Last };
}

std::optional<LayoutHint> hint_for_drop(const Geometry& geometry, const ElementId& id,
    const Box& dropped, const std::vector<ElementId>& candidates, bool freeform,
    const std::optional<DropLayer>& layer)
{
    if (freeform) {
        const Point at = pin_point(geometry, id, dropped);
        return PinAtHint { id, js_round(at.x), js_round(at.y), std::nullopt, std::nullopt };
    }
    if (layer) {
        if (auto order = order_for_drop(geometry, id, dropped, *layer)) {
            return LayoutHint { std::move(*order) };
        }
    }
    if (layer && layer->ends && !layer->one_layer) {
        if (auto end = flow_end_for_drop(geometry, id, dropped, *layer)) {
            return LayoutHint { std::move(*end) };
        }
    }
    const auto before_turn = before_turn_of(geometry, id);
    const Point c = before_turn(dropped).center();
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
        const Point oc = before_turn(*box).center();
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
    // The nearer of the two alignments wins; on a tie, horizontal (listed first). In a layout with
    // layers, one across the flow is written without its axis: one layer, whichever way it flows.
    const bool rows
        = layer && (layer->direction == Direction::Down || layer->direction == Direction::Up);
    // Only with a box of its own layer's level: across another level's flow is another axis.
    auto aligned = [&](const Other& o, Axis axis) {
        const bool across = layer && (axis == Axis::Horizontal) == rows
            && std::ranges::find(layer->mates, o.id) != layer->mates.end();
        return AlignHint { { o.id, id }, across ? Axis::Across : axis };
    };
    if (align_h && (!align_v || align_h->d <= align_v->d)) {
        return aligned(*align_h, Axis::Horizontal);
    }
    if (align_v) {
        return aligned(*align_v, Axis::Vertical);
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

ViewEdit::ViewEdit(const Model& model, std::string_view view_id, KindBaseResolver library)
    : model_(model)
    , view_id_(view_id)
    , view_(model.views.find(view_id))
    , library_(std::move(library))
{
}

std::optional<View> ViewEdit::naming(const std::vector<ElementId>& ids) const
{
    if (!view_ || std::ranges::none_of(view_->hints, has_selectors)) {
        return std::nullopt;
    }
    const detail::Picks found(model_, *view_, library_);
    const HintNames& names = found.names;
    const std::unordered_set<std::string_view> taken(ids.begin(), ids.end());
    std::unordered_map<std::string_view, bool> picks_taken; // by selector
    auto picks = [&](const Selector& s) {
        const auto [known, fresh] = picks_taken.try_emplace(s, false);
        if (fresh) {
            const auto* picked = names.picked(s);
            known->second = picked && std::ranges::any_of(*picked, [&](const Element* e) {
                return taken.contains(e->id);
            });
        }
        return known->second;
    };
    std::optional<View> named;
    for (std::size_t i = 0; i < view_->hints.size(); ++i) {
        const LayoutHint& hint = view_->hints[i];
        if (!has_selectors(hint)) {
            continue;
        }
        const auto* align = std::get_if<AlignHint>(&hint);
        const auto& list = align ? align->elements : std::get<PinEndHint>(hint).elements;
        if (!std::ranges::any_of(list, picks)) {
            continue;
        }
        // A line past the limit places nothing, so it may stay as it is.
        if (const LayoutHint* by_name = names.named(i)) {
            if (!named) {
                named = *view_;
            }
            named->hints[i] = *by_name;
        }
    }
    return named;
}

Error ViewEdit::missing() const { return fail("View \"", view_id_, "\" not found"); }

Result<std::optional<Operation>> ViewEdit::change_decoration(
    std::size_t index, const std::function<void(Decoration&)>& change) const
{
    if (!view_) {
        return missing();
    }
    if (index >= view_->decorations.size()) {
        return fail("The view has no decoration ", std::to_string(index));
    }
    const Decoration& d = view_->decorations[index];
    Decoration now = d;
    change(now);
    if (now == d) {
        return std::optional<Operation> { };
    }
    return std::optional<Operation> { op::ReplaceDecoration { view_->id, index, std::move(now) } };
}

namespace {

    /// A box around elements and an arrow are drawn where what they name is, as large as that
    /// makes them.
    bool placed_by_what_it_names(const Decoration& d)
    {
        return !d.around.empty() || d.kind == DecorationKind::Arrow;
    }

} // namespace

Result<std::optional<Operation>> ViewEdit::move_decoration(std::size_t index, Point at) const
{
    if (!std::isfinite(at.x) || !std::isfinite(at.y)) {
        return fail("A decoration cannot move to a point that is not finite");
    }
    return change_decoration(index, [&](Decoration& d) {
        if (placed_by_what_it_names(d)) {
            return;
        }
        d.at = Point { js_round(at.x), js_round(at.y) };
        d.placement.reset();
        d.reference.reset();
    });
}

Result<std::optional<Operation>> ViewEdit::resize_decoration(
    std::size_t index, const Box& box) const
{
    if (!std::isfinite(box.x) || !std::isfinite(box.y) || !std::isfinite(box.width)
        || !std::isfinite(box.height)) {
        return fail("The box must be finite");
    }
    return change_decoration(index, [&](Decoration& d) {
        if (placed_by_what_it_names(d)) {
            return;
        }
        if (d.at) {
            d.at = Point { js_round(box.x), js_round(box.y) };
        }
        d.width = std::max(1.0, js_round(box.width));
        d.height = std::max(1.0, js_round(box.height));
    });
}

Result<std::optional<Operation>> ViewEdit::fit_decoration(std::size_t index) const
{
    return change_decoration(index, [](Decoration& d) {
        if (d.kind != DecorationKind::Box) { // it has no content to fit
            d.width.reset();
            d.height.reset();
        }
    });
}

Result<std::optional<Operation>> ViewEdit::attach_decoration(
    std::size_t index, const ElementId& element, Placement side) const
{
    return change_decoration(index, [&](Decoration& d) {
        if (d.kind == DecorationKind::Box || d.kind == DecorationKind::Arrow) {
            return; // neither goes beside an element
        }
        d.at.reset();
        d.placement = side;
        d.reference = element;
    });
}

namespace {

    /// A name for an unnamed decoration of `view` that is to be an arrow's end: its word and a
    /// number (`note1`, `text2`), taken by no decoration of the view and no element, whose ids
    /// share the view's names, and not one of `others`.
    std::string fresh_decoration_name(const Model& model,
        const std::vector<Decoration>& decorations, DecorationKind kind,
        const std::vector<std::string>& others)
    {
        const std::string word(decoration_word(kind));
        std::unordered_set<std::string_view> taken(others.begin(), others.end());
        for (const Decoration& d : decorations) {
            if (d.name) {
                taken.insert(*d.name);
            }
        }
        // An element named so anywhere, at the top level or inside another (`shop.note1`), which a
        // view of its parent would read the name as.
        for (const Element& e : model.elements) {
            const std::string_view id = e.id;
            taken.insert(id.substr(id.rfind('.') + 1));
        }
        for (std::size_t n = 1;; ++n) {
            std::string name = word + std::to_string(n);
            if (!taken.contains(name)) {
                return name;
            }
        }
    }

    /// `target` as an arrow's end in `view`: an element, or a decoration by its name, which an
    /// unnamed one is given first (a ReplaceDecoration in `steps`; `named` keeps the names given
    /// so far, so that both ends of one arrow are not given the same, and none is in `taken`).
    Result<DecorationEnd> arrow_end(const Model& model, const View& view, const ArrowTarget& target,
        std::vector<Operation>& steps, std::vector<Decoration>& named,
        const std::vector<std::string>& taken)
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
            d.name = fresh_decoration_name(model, named, d.kind, taken);
            steps.emplace_back(op::ReplaceDecoration { view.id, index, d });
        }
        return DecorationEnd { *d.name, true };
    }

    /// The two ends of an arrow, or an error for ends an arrow cannot join.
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

    /// The single step, or all of them as one batch.
    Operation one_or_batch(std::vector<Operation> steps)
    {
        if (steps.size() == 1) {
            return std::move(steps.front());
        }
        return op::Batch { std::move(steps) };
    }

} // namespace

Result<Operation> ViewEdit::draw_arrow(
    const ArrowTarget& from, const ArrowTarget& to, const std::vector<std::string>& taken) const
{
    if (!view_) {
        return missing();
    }
    const Model& model = model_;
    const View* view = view_;
    std::vector<Operation> steps;
    std::vector<Decoration> named = view->decorations;
    auto start = arrow_end(model, *view, from, steps, named, taken);
    if (!start) {
        return start.error();
    }
    auto end = arrow_end(model, *view, to, steps, named, taken);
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

Result<std::optional<Operation>> ViewEdit::reconnect_arrow(std::size_t index, End end,
    const ArrowTarget& onto, const std::vector<std::string>& taken) const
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
    auto moved = arrow_end(model, *view, onto, steps, named, taken);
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
            return align->axis == Axis::Across || (align->axis == Axis::Horizontal) == rows;
        }
        // Moved along its layer, a node stays first or last.
        return std::holds_alternative<PinEndHint>(hint);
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
                    !can_line_up(rest)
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
    // A selector that picks `id` gives way to the names of the others, which stay as they are.
    const std::optional<View> named = naming({ id });
    const View& view = named ? *named : *view_;
    std::vector<std::size_t> placing;
    for (std::size_t i = 0; i < view.hints.size(); ++i) {
        if (hint_places(view.hints[i], id)) {
            placing.push_back(i);
        }
    }
    // A pin given a size sizes the box: a `size` of its own beside it says nothing in a fixed view,
    // where such a pin is written.
    std::vector<std::size_t> sizing;
    if (const auto* at = std::get_if<PinAtHint>(&hint); at && at->width && at->height) {
        for (std::size_t i = 0; i < view.hints.size(); ++i) {
            const auto* size = std::get_if<SizeHint>(&view.hints[i]);
            if (size && size->element == id) {
                sizing.push_back(i);
            }
        }
    }
    if (auto* at = std::get_if<PinAtHint>(&hint); at && !at->width) {
        for (std::size_t i : placing) {
            if (const auto* was = std::get_if<PinAtHint>(&view.hints[i]);
                was && was->width && was->height) {
                at->width = was->width;
                at->height = was->height;
            }
        }
    }
    if (auto* order = std::get_if<OrderHint>(&hint)) {
        return row_order_operation(view, view_id_, id, std::move(*order), placing);
    }
    op::Batch batch;
    // A `pin … first` or `last` that names others too loses only this element, rewritten where it
    // stands: the others stay pinned.
    std::vector<std::size_t> whole;
    for (std::size_t i : placing) {
        if (auto rest = list_without(view.hints[i], { id }, has_selectors(view_->hints[i]))) {
            batch.operations.emplace_back(op::ReplaceHint { view_id_, i, std::move(*rest) });
        } else {
            whole.push_back(i);
        }
    }
    // A hint of the same sort (a `pin … at` moved or resized, a `pin` moved from the first layer
    // to the last) is rewritten where it stands; the others are removed, last first so the indices
    // hold, and a new sort of hint is appended.
    bool in_place = !whole.empty() && view.hints[whole.back()].index() == hint.index();
    if (in_place) {
        batch.operations.emplace_back(op::ReplaceHint { view_id_, whole.back(), hint });
        whole.pop_back();
    }
    std::vector<std::size_t> removed;
    std::ranges::merge(whole, sizing, std::back_inserter(removed));
    for (std::size_t i : removed | std::views::reverse) {
        batch.operations.emplace_back(op::RemoveHint { view_id_, i });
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
    const bool fixed = view_->layout.algorithm == "fixed";
    // A fixed view draws a box at its pin's size: without the pin, a `size` keeps it.
    bool sizes = fixed && std::ranges::none_of(view_->hints, [&](const LayoutHint& h) {
        const auto* size = std::get_if<SizeHint>(&h);
        return size && size->element == id;
    });
    // An `align` or `order` loses it, and what is inside it when the list names anything outside.
    auto leave = [&](std::size_t i, auto list) {
        const bool outside = !std::ranges::all_of(list.elements, with_it);
        const std::size_t gone = std::erase_if(
            list.elements, [&](const ElementId& e) { return e == id || (outside && with_it(e)); });
        if (gone == 0) {
            return;
        }
        if (!can_line_up(list.elements)) {
            removed.push_back(i);
        } else {
            steps.emplace_back(op::ReplaceHint { view_id_, i, std::move(list) });
        }
    };
    for (std::size_t i = 0; i < view_->hints.size(); ++i) {
        const LayoutHint& hint = view_->hints[i];
        if (const auto* at = std::get_if<PinAtHint>(&hint)) {
            // A pin inside it is measured from it, or from something in it, and goes along.
            if (at->element != id) {
                continue;
            }
            if (sizes && at->width && at->height) {
                steps.emplace_back(
                    op::ReplaceHint { view_id_, i, SizeHint { id, *at->width, *at->height } });
                sizes = false;
            } else {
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
        } else if (const auto* end = std::get_if<PinEndHint>(&hint)) {
            // A pin at an end of the level it leaves loses it; one element is enough to pin.
            PinEndHint rest = *end;
            if (std::erase(rest.elements, id) == 0) {
                continue;
            }
            if (rest.elements.empty()) {
                removed.push_back(i);
            } else {
                steps.emplace_back(op::ReplaceHint { view_id_, i, std::move(rest) });
            }
        } else if (const auto* route = std::get_if<RouteHint>(&hint);
            fixed && route && !route->points.empty()) {
            // The bends of a line between what goes along are where it was.
            const Relationship* r = model_.relationships.find(route->relationship);
            if (!r || !with_it(r->source.element) || !with_it(r->target.element)) {
                continue;
            }
            if (route->exit || route->entry) {
                steps.emplace_back(op::ReplaceHint { view_id_, i,
                    RouteHint { route->relationship, { }, route->exit, route->entry } });
            } else {
                removed.push_back(i);
            }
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

Result<std::optional<Operation>> ViewEdit::change_route(
    const RelationshipId& relationship, const std::function<void(RouteHint&)>& change) const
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
    // The last route wins in a fixed layout, so it is the one that is changed.
    const RouteHint* was
        = routes.empty() ? nullptr : &std::get<RouteHint>(view_->hints[routes.back()]);
    RouteHint route = was ? *was : RouteHint { relationship, { }, { }, { } };
    change(route);
    const bool empty = route.points.empty() && !route.exit && !route.entry;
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

Result<std::optional<Operation>> ViewEdit::route(
    const RelationshipId& relationship, const std::vector<Point>& points) const
{
    return change_route(relationship, [&](RouteHint& route) {
        route.points.clear();
        for (const auto& p : points) {
            route.points.push_back({ js_round(p.x), js_round(p.y) });
        }
    });
}

Result<std::optional<Operation>> ViewEdit::fix_end(
    const RelationshipId& relationship, End end, const std::optional<Point>& at) const
{
    // Written so that NaN is refused too.
    if (at && !(at->x >= 0 && at->x <= 1 && at->y >= 0 && at->y <= 1)) {
        return fail("A line's end is fixed at fractions of its box, from 0 to 1");
    }
    // Four digits: a hundredth of a pixel or so on most boxes.
    auto rounded = [](double fraction) { return js_round(fraction * 1e4) / 1e4; };
    return change_route(relationship, [&](RouteHint& route) {
        (end == End::Source ? route.exit : route.entry)
            = at ? std::optional(Point { rounded(at->x), rounded(at->y) }) : std::nullopt;
    });
}

Result<std::optional<Operation>> ViewEdit::resize(
    const Geometry& geometry, const ElementId& id, const Box& box) const
{
    if (!view_) {
        return missing();
    }
    // A NaN or infinite box would be printed into the text as `null`, in the pins inside too.
    if (!std::isfinite(box.x) || !std::isfinite(box.y) || !std::isfinite(box.width)
        || !std::isfinite(box.height)) {
        return fail("The box must be finite");
    }
    const Point at = pin_point(geometry, id, box);
    PinAtHint pin { id, js_round(at.x), js_round(at.y), std::max(1.0, js_round(box.width)),
        std::max(1.0, js_round(box.height)) };
    // What is pinned inside stays where it is drawn: its pin says where that is from the corner the
    // box has now. An adornment keeps its spot on the box instead.
    std::vector<Operation> steps;
    if (const Box* drawn = geometry.nodes.find(id)) {
        Geometry resized;
        resized.nodes.set(id, *drawn);
        if (const double* turn = geometry.rotations.find(id)) {
            resized.rotations.set(id, *turn);
        }
        std::vector<std::pair<std::size_t, Point>> was;
        const NamedLooks looks(model_.styles);
        for (std::size_t i = 0; i < view_->hints.size(); ++i) {
            const auto* inside = std::get_if<PinAtHint>(&view_->hints[i]);
            const Element* e = inside ? model_.elements.find(inside->element) : nullptr;
            const auto frame = e ? geometry.pin_frames.find(e->id) : geometry.pin_frames.end();
            const Box* child = e ? geometry.nodes.find(e->id) : nullptr;
            if (!child || frame == geometry.pin_frames.end() || frame->second != id
                || anchor_of(*e, looks)) {
                continue;
            }
            resized.pin_frames.insert_or_assign(e->id, id);
            was.emplace_back(i, pin_point(resized, e->id, *child));
        }
        // Rounding the pin moves the corner by a fraction.
        resized.nodes.set(
            id, Box { box.x + pin.x - at.x, box.y + pin.y - at.y, *pin.width, *pin.height });
        for (const auto& [i, before] : was) {
            PinAtHint inside = std::get<PinAtHint>(view_->hints[i]);
            const Point now
                = pin_point(resized, inside.element, *geometry.nodes.find(inside.element));
            const double dx = now.x - before.x, dy = now.y - before.y;
            if (std::fabs(dx) > 1e-6 || std::fabs(dy) > 1e-6) {
                inside.x = pin_coordinate(inside.x + dx);
                inside.y = pin_coordinate(inside.y + dy);
                steps.emplace_back(op::ReplaceHint { view_id_, i, std::move(inside) });
            }
        }
    }
    const auto last = std::find_if(view_->hints.rbegin(), view_->hints.rend(),
        [&](const LayoutHint& h) { return hint_places(h, id); });
    if (last != view_->hints.rend() && *last == LayoutHint { pin }) {
        return std::optional<Operation> { };
    }
    auto placed = place(id, std::move(pin));
    if (!placed) {
        return placed.error();
    }
    auto& own = std::get<op::Batch>(*placed).operations;
    steps.insert(
        steps.end(), std::make_move_iterator(own.begin()), std::make_move_iterator(own.end()));
    return std::optional<Operation> { Operation { op::Batch { std::move(steps) } } };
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
    // A selector that picks one of them gives way to the names of the others.
    const std::optional<View> named = naming(ids);
    const auto& hints = named ? named->hints : view_->hints;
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
        } else if (const auto* end = std::get_if<PinEndHint>(&hints[i])) {
            for (const auto& e : end->elements) {
                placing[e].push_back(i);
            }
        }
    }
    // A `pin … first` or `last`, or an `align` with a selector, that names elements staying put
    // keeps them: rewritten without the moved ones, rather than removed.
    std::map<std::size_t, std::unordered_set<std::string_view>> leaving; // by hint, who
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
    const bool fixed = view_->layout.algorithm == "fixed";
    const NamedLooks looks(model_.styles);
    // Whether what holds `id` moves too, which carries it along: its pin says where it is inside.
    auto held_by_moving = [&](std::string_view id) {
        // No more steps than nodes: parents read from JSON may form a cycle.
        std::size_t steps = 0;
        for (auto up = geometry.pin_frames.find(id);
            up != geometry.pin_frames.end() && steps++ <= geometry.pin_frames.size();
            up = geometry.pin_frames.find(up->second)) {
            if (moving.contains(up->second)) {
                return true;
            }
        }
        return false;
    };
    std::set<std::string_view, std::less<>> done;
    for (const auto& id : ids) {
        if (!moving.count(id) || !done.insert(id).second) {
            continue;
        }
        if (held_by_moving(id)) {
            continue; // its container, its owner or what it adorns carries it along
        }
        Box to = *geometry.nodes.find(id);
        to.x += offset.x;
        to.y += offset.y;
        if (fixed) {
            // An adornment moved without its parent keeps it and its spot on it, offset to where it
            // was dropped.
            AdornmentMove adorned = adornment_move(model_, looks, geometry, id, { to.x, to.y });
            if (adorned.adornment) {
                if (adorned.change) {
                    added.push_back(std::move(*adorned.change));
                }
                continue;
            }
        }
        const Point at = pin_point(geometry, id, to);
        PinAtHint pin { id, js_round(at.x), js_round(at.y), std::nullopt, std::nullopt };
        auto found = placing.find(std::string_view(id));
        std::vector<std::size_t> own
            = found == placing.end() ? std::vector<std::size_t> { } : found->second;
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
        for (std::size_t i : own) {
            leaving[i].insert(id);
        }
    }
    for (const auto& [i, gone] : leaving) {
        if (auto kept = list_without(hints[i], gone, has_selectors(view_->hints[i]))) {
            replaced.emplace_back(op::ReplaceHint { view_id_, i, std::move(*kept) });
        } else {
            removed.insert(i);
        }
    }
    if (fixed) {
        auto moves = [&](std::string_view id) { return moving.contains(id) || held_by_moving(id); };
        // The box a line's end is on, the nearest one the view draws, when it moves.
        auto moving_end = [&](const ElementId& end) -> const ElementId* {
            const ElementId* drawn = detail::drawn_end(model_, geometry, end);
            return drawn && moves(*drawn) ? drawn : nullptr;
        };
        // How far the text's bend points go: a line in a turned container is written as it is
        // before the turn. That is the innermost container round both ends that stays.
        auto shift_between = [&](const ElementId& a, const ElementId& b) {
            if (geometry.rotations.empty()) {
                return offset;
            }
            const PinFrames& frames = geometry.pin_frames;
            const std::string* round = detail::innermost_round(frames, a, b);
            for (std::size_t steps = 0; round && moves(*round); ++steps) {
                const auto up = frames.find(*round);
                round = up == frames.end() || steps > frames.size() ? nullptr : &up->second;
            }
            if (const double* turn = round ? geometry.rotations.find(*round) : nullptr) {
                return offset.rotated({ 0, 0 }, -*turn);
            }
            return offset;
        };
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
            if (last.points.empty()) {
                continue;
            }
            const Relationship* r = model_.relationships.find(id);
            const ElementId* source = r ? moving_end(r->source.element) : nullptr;
            const ElementId* target = source ? moving_end(r->target.element) : nullptr;
            if (!target) {
                continue;
            }
            const Point shift = shift_between(*source, *target);
            RouteHint shifted { last.relationship, { }, last.exit, last.entry };
            shifted.points.reserve(last.points.size());
            for (const auto& p : last.points) {
                shifted.points.push_back({ js_round(p.x + shift.x), js_round(p.y + shift.y) });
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

Result<std::optional<Operation>> ViewEdit::fit(const std::vector<ElementId>& ids) const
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
    op::Batch batch;
    // Last first, so the indices hold.
    for (std::size_t i = view_->hints.size(); i-- > 0;) {
        const LayoutHint& hint = view_->hints[i];
        if (const auto* size = std::get_if<SizeHint>(&hint);
            size && fitted.contains(size->element)) {
            batch.operations.emplace_back(op::RemoveHint { view_id_, i });
        } else if (const auto* pin = std::get_if<PinAtHint>(&hint);
            pin && fitted.contains(pin->element) && (pin->width || pin->height)) {
            PinAtHint placed = *pin;
            placed.width.reset();
            placed.height.reset();
            batch.operations.emplace_back(op::ReplaceHint { view_id_, i, std::move(placed) });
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
