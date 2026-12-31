// Port of packages/layout/src/hints.ts: whether a layout keeps a hint, and flow directions.
// Arithmetic follows the TypeScript expression by expression, so results match to the last bit.

#include "diadraw/layout/layout.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <variant>
#include <vector>

#include "layout_steps.hpp"

namespace dd {

namespace {

    /// Whether `el` is wholly on that side of `ref`, give or take kLayoutTolerance.
    bool placed(const Box& el, const Box& ref, Placement placement)
    {
        switch (placement) {
        case Placement::Below:
            return el.y >= ref.y + ref.height - kLayoutTolerance;
        case Placement::Above:
            return el.y + el.height <= ref.y + kLayoutTolerance;
        case Placement::RightOf:
            return el.x >= ref.x + ref.width - kLayoutTolerance;
        default:
            return el.x + el.width <= ref.x + kLayoutTolerance;
        }
    }

} // namespace

/// Reads the `direction` hints. Without one, or with an engine that does not flow containers their
/// own way, every level flows the view's way.
FlowDirections::FlowDirections(const LayoutGraph& graph, const std::vector<LayoutHint>& hints)
    : view_(graph.options.direction)
    , hints_(&hints)
{
    // Only the layered engine flows a container its own way (graph_layout's other engines).
    const std::string& algorithm = graph.options.algorithm;
    layered_ = runs_layered(algorithm);
    flowless_ = is_flowless_layout(algorithm);
    if (!layered_) {
        return;
    }
    for (std::size_t i = 0; i < hints.size(); ++i) {
        if (const auto* d = std::get_if<DirectionHint>(&hints[i])) {
            own_[d->element] = d->direction; // the last one wins
        }
        if (const auto* end = std::get_if<PinEndHint>(&hints[i])) {
            for (const auto& id : end->elements) {
                deciding_end_[id] = i;
            }
        }
        if (const auto* at = std::get_if<PinAtHint>(&hints[i])) {
            at_points_.insert(at->element);
        }
    }
    // A `pin … first` or `last` is judged against the other elements of its level.
    if (own_.empty() && deciding_end_.empty()) {
        return; // most views: every level flows the view's way
    }
    parent_.reserve(graph.nodes.size());
    std::unordered_set<std::string_view> lanes;
    for (const auto& v : graph.nodes) {
        if (v.parent) {
            parent_.emplace(v.id, *v.parent);
        }
        if (v.grouping == Grouping::Lane) {
            lanes.insert(v.id);
        }
    }
    // Lanes that cross (an element, not a group, in two: the engine's assign_lanes) are one way or
    // the other for the whole graph, so one of each pair splits every level with a member into
    // rows, each with ends of its own (Level::rank_nodes). Such a level is not judged, lanes or
    // not. The check is cautious: a level whose members are only in lanes across the flow, or in
    // lanes the engine draws as boxes, is skipped too, as which side a lane takes is left to the
    // engine.
    if (lanes.empty() || deciding_end_.empty()) {
        return;
    }
    std::unordered_set<std::string_view> crossing;
    std::vector<std::string_view> mine;
    for (const auto& v : graph.nodes) {
        if (v.grouping != Grouping::None) {
            continue;
        }
        mine.clear();
        for (const auto& g : v.in) {
            if (lanes.contains(g) && std::ranges::find(mine, std::string_view(g)) == mine.end()) {
                mine.emplace_back(g);
            }
        }
        if (mine.size() > 1) {
            crossing.insert(mine.begin(), mine.end());
        }
    }
    if (crossing.empty()) {
        return;
    }
    for (const auto& v : graph.nodes) {
        if (v.grouping == Grouping::None && std::ranges::any_of(v.in, [&](const std::string& g) {
                return crossing.contains(g);
            })) {
            rowed_levels_.insert(v.parent ? std::string_view(*v.parent) : std::string_view { });
        }
    }
}

bool FlowDirections::decides_end(const LayoutHint& hint, std::string_view id) const
{
    // In a grid of lanes each row has its own ends, which a check by level cannot see.
    if (!rowed_levels_.empty()) {
        const std::string_view* level = parent_of(id);
        if (rowed_levels_.contains(level ? *level : std::string_view { })) {
            return false;
        }
    }
    // A hint that is not one of `hints_` (a copy) is judged whole. std::less orders any pointers.
    const std::less<const LayoutHint*> before;
    if (!hints_ || hints_->empty() || before(&hint, hints_->data())
        || !before(&hint, hints_->data() + hints_->size())) {
        return true;
    }
    auto it = deciding_end_.find(id);
    return it == deciding_end_.end()
        || it->second == static_cast<std::size_t>(&hint - hints_->data());
}

/// The id of the node that `id` is in; null for one at the top or not in the graph, and always
/// where neither a `direction` nor a `pin … first` or `last` hint counts, since the parents are
/// not read then.
const std::string_view* FlowDirections::parent_of(std::string_view id) const
{
    auto it = parent_.find(id);
    return it == parent_.end() ? nullptr : &it->second;
}

Direction FlowDirections::inside(std::string_view container) const
{
    if (own_.empty()) {
        return view_;
    }
    // A loop of parents cannot happen: the graph's containers are the model's tree. The bound is
    // there all the same, so a malformed graph cannot hang the walk.
    std::size_t steps = parent_.size() + 1;
    for (const std::string_view* at = &container; at && steps-- > 0; at = parent_of(*at)) {
        if (auto own = own_.find(*at); own != own_.end()) {
            return own->second;
        }
    }
    return view_;
}

Direction FlowDirections::around(std::string_view element) const
{
    if (own_.empty()) {
        return view_;
    }
    const std::string_view* parent = parent_of(element);
    return parent ? inside(*parent) : view_;
}

Direction FlowDirections::between(std::string_view a, std::string_view b) const
{
    if (own_.empty()) {
        return view_;
    }
    std::unordered_set<std::string_view> above_a;
    std::size_t steps = parent_.size() + 1;
    for (const std::string_view* at = parent_of(a); at && steps-- > 0; at = parent_of(*at)) {
        above_a.insert(*at);
    }
    steps = parent_.size() + 1;
    for (const std::string_view* at = parent_of(b); at && steps-- > 0; at = parent_of(*at)) {
        if (above_a.contains(*at)) {
            return inside(*at);
        }
    }
    return view_;
}

Axis align_axis(const AlignHint& align, Direction direction)
{
    if (align.axis != Axis::Across) {
        return align.axis;
    }
    return direction == Direction::Down || direction == Direction::Up ? Axis::Horizontal
                                                                      : Axis::Vertical;
}

Axis align_axis(const AlignHint& align, const FlowDirections& flow)
{
    if (align.axis == Axis::Across && flow.flowless()) {
        return Axis::Horizontal;
    }
    if (align.axis != Axis::Across || align.elements.empty()) {
        return align_axis(align, flow.view());
    }
    const auto& e = align.elements;
    return align_axis(align, e.size() > 1 ? flow.between(e[0], e[1]) : flow.around(e[0]));
}

namespace {

    /// Per level, the two smallest ends and the two largest starts of its nodes along its flow,
    /// with the nodes that have the smallest end and the largest start: enough to tell, for any
    /// node of the level, whether another lies wholly before or after it.
    struct LevelExtent {
        double least_to = std::numeric_limits<double>::infinity(), next_to = least_to;
        double most_from = -std::numeric_limits<double>::infinity(), next_from = most_from;
        std::string_view least_to_id, most_from_id;
    };

    /// Whether every element `end` names that it decides (FlowDirections::decides_end) is in the
    /// first (or last) layer of its level: no other node of the level lies wholly before (or after)
    /// it along the flow. One pass over the nodes for the levels the elements are in, then each
    /// element in O(1).
    bool at_flow_end(const LayoutHint& hint, const PinEndHint& end, const OrderedMap<Box>& nodes,
        const FlowDirections& flow)
    {
        constexpr std::string_view kTop { }; // the view's top level: no container has an empty id
        auto level_of = [&](std::string_view id) {
            const std::string_view* p = flow.parent_of(id);
            return p ? *p : kTop;
        };
        std::unordered_map<std::string_view, LevelExtent> levels;
        for (const auto& id : end.elements) {
            if (flow.decides_end(hint, id)) {
                levels.try_emplace(level_of(id));
            }
        }
        if (levels.empty()) {
            return true;
        }
        auto vertical = [](Direction d) { return d == Direction::Down || d == Direction::Up; };
        auto from = [&](const Box& b, Direction d) { return vertical(d) ? b.y : b.x; };
        auto to = [&](const Box& b, Direction d) {
            return vertical(d) ? b.y + b.height : b.x + b.width;
        };
        nodes.for_each_entry([&](std::string_view id, const Box& b) {
            const std::string_view level = level_of(id);
            auto it = levels.find(level);
            // A box pinned at a point is where it was put, in no layer to be before or after.
            if (it == levels.end() || flow.at_point(id)) {
                return;
            }
            const Direction d = level == kTop ? flow.view() : flow.inside(level);
            LevelExtent& e = it->second;
            if (const double t = to(b, d); t < e.least_to) {
                e.next_to = e.least_to;
                e.least_to = t;
                e.least_to_id = id;
            } else if (t < e.next_to) {
                e.next_to = t;
            }
            if (const double f = from(b, d); f > e.most_from) {
                e.next_from = e.most_from;
                e.most_from = f;
                e.most_from_id = id;
            } else if (f > e.next_from) {
                e.next_from = f;
            }
        });
        for (const auto& id : end.elements) {
            if (!flow.decides_end(hint, id)) {
                continue;
            }
            const Box* box = nodes.find(id);
            if (!box) {
                return false;
            }
            const std::string_view level = level_of(id);
            const LevelExtent& e = levels.at(level);
            const Direction d = level == kTop ? flow.view() : flow.inside(level);
            // The smallest end and the largest start of the others: the next one where it holds the
            // first.
            const double others_to = e.least_to_id == id ? e.next_to : e.least_to;
            const double others_from = e.most_from_id == id ? e.next_from : e.most_from;
            // Down or right count forward along the flow; up and left count back.
            const bool forward = d == Direction::Down || d == Direction::Right;
            const bool first = end.end == FlowEnd::First;
            // Another node wholly before it (first), or wholly after it (last), along the flow.
            const bool passed = first == forward ? others_to <= from(*box, d) + kLayoutTolerance
                                                 : others_from >= to(*box, d) - kLayoutTolerance;
            if (passed) {
                return false;
            }
        }
        return true;
    }

    /// Whether the elements' centres go strictly forward across a flow that goes `direction`.
    bool in_order(const Box& before, const Box& after, Direction direction)
    {
        const bool across_x = direction == Direction::Down || direction == Direction::Up;
        return across_x ? after.center().x > before.center().x
                        : after.center().y > before.center().y;
    }

} // namespace

std::optional<Point> pin_origin(
    const PinFrames& frames, const OrderedMap<Box>& nodes, std::string_view id)
{
    const auto frame = frames.find(id);
    if (frame == frames.end()) {
        return Point { 0, 0 };
    }
    const Box* box = nodes.find(frame->second);
    return box ? std::optional<Point> { { box->x, box->y } } : std::nullopt;
}

double pin_coordinate(double value)
{
    // A number past 2^53 / 1000 has no thousandths to round, and the largest would overflow.
    constexpr double kNoThousandths = 9e12;
    return std::fabs(value) < kNoThousandths ? std::round(value * 1000) / 1000 : value;
}

Point pin_point(const Geometry& geometry, std::string_view id, const Box& box)
{
    const auto frame = geometry.pin_frames.find(id);
    return pin_point_in(
        geometry, frame == geometry.pin_frames.end() ? nullptr : &frame->second, box);
}

Point pin_point_in(const Geometry& geometry, const std::string* frame, const Box& box)
{
    const Box* around = frame ? geometry.nodes.find(*frame) : nullptr;
    if (!around) {
        return { box.x, box.y };
    }
    const Box upright = upright_beside(geometry, *frame, box);
    return { upright.x - around->x, upright.y - around->y };
}

bool hint_satisfied(const LayoutHint& hint, const OrderedMap<Box>& nodes,
    const FlowDirections& flow, const PinFrames& frames)
{
    // Routes, sizes, turns, connectors and directions are applied as they are written, never
    // weighed against the layout (a container's `size` that does nothing, and a turn the
    // drawing does not show, are reported by layout_nodes).
    if (std::holds_alternative<RouteHint>(hint) || std::holds_alternative<SizeHint>(hint)
        || std::holds_alternative<RotateHint>(hint) || std::holds_alternative<ConnectorHint>(hint)
        || std::holds_alternative<DirectionHint>(hint)) {
        return true;
    }
    if (const auto* end = std::get_if<PinEndHint>(&hint)) {
        // Only the layered layout has layers to put an element first or last in; lowering says so.
        if (!flow.layered()) {
            return true;
        }
        return !end->elements.empty() && at_flow_end(hint, *end, nodes, flow);
    }
    if (const auto* h = std::get_if<PinHint>(&hint)) {
        const Box* el = nodes.find(h->element);
        const Box* ref = nodes.find(h->reference);
        return el && ref && placed(*el, *ref, h->placement);
    }
    if (const auto* h = std::get_if<PinAtHint>(&hint)) {
        const Box* el = nodes.find(h->element);
        const std::optional<Point> from = pin_origin(frames, nodes, h->element);
        return el && from && std::fabs(el->x - (from->x + h->x)) <= kLayoutTolerance
            && std::fabs(el->y - (from->y + h->y)) <= kLayoutTolerance;
    }
    if (const auto* order = std::get_if<OrderHint>(&hint)) {
        for (std::size_t i = 1; i < order->elements.size(); ++i) {
            const Box* a = nodes.find(order->elements[i - 1]);
            const Box* b = nodes.find(order->elements[i]);
            if (!a || !b
                || !in_order(*a, *b, flow.between(order->elements[i - 1], order->elements[i]))) {
                return false;
            }
        }
        return order->elements.empty() || nodes.find(order->elements.front()) != nullptr;
    }
    const auto& align = std::get<AlignHint>(hint);
    // One across the flow (no axis written) lines up by the way its level flows.
    const Axis axis = align_axis(align, flow);
    std::vector<double> values;
    for (const auto& id : align.elements) {
        const Box* b = nodes.find(id);
        if (!b) {
            return false;
        }
        values.push_back(axis == Axis::Horizontal ? b->center().y : b->center().x);
    }
    const double hi = max_of(values.begin(), values.end(), [](double v) { return v; });
    const double lo = min_of(values.begin(), values.end(), [](double v) { return v; });
    return hi - lo <= kLayoutTolerance;
}

} // namespace dd
