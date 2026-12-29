// Port of packages/layout/src/hints.ts: whether a layout keeps a hint, and flow directions.
// Arithmetic follows the TypeScript expression by expression, so results match to the last bit.

#include "diadraw/layout/layout.hpp"

#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_set>
#include <variant>
#include <vector>

#include "layout_steps.hpp"

namespace dd {

namespace {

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

FlowDirections::FlowDirections(const LayoutGraph& graph, const std::vector<LayoutHint>& hints)
    : view_(graph.options.direction)
{
    // Only the layered engine flows a container its own way (graph_layout's other engines).
    const std::string& algorithm = graph.options.algorithm;
    if (is_layout_algorithm(algorithm) && algorithm != "layered") {
        return;
    }
    for (const auto& h : hints) {
        if (const auto* d = std::get_if<DirectionHint>(&h)) {
            own_[d->element] = d->direction; // the last one wins
        }
    }
    if (own_.empty()) {
        return; // most views: every level flows the view's way
    }
    parent_.reserve(graph.nodes.size());
    for (const auto& v : graph.nodes) {
        if (v.parent) {
            parent_.emplace(v.id, *v.parent);
        }
    }
}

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

namespace {

    /// Whether the elements' centres go strictly forward across a flow that goes `direction`.
    bool in_order(const Box& before, const Box& after, Direction direction)
    {
        const bool across_x = direction == Direction::Down || direction == Direction::Up;
        return across_x ? after.center().x > before.center().x
                        : after.center().y > before.center().y;
    }

} // namespace

bool hint_satisfied(
    const LayoutHint& hint, const OrderedMap<Box>& nodes, const FlowDirections& flow)
{
    const auto* order = std::get_if<OrderHint>(&hint);
    if (!order) {
        return hint_satisfied(hint, nodes, flow.view());
    }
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

bool hint_satisfied(const LayoutHint& hint, const OrderedMap<Box>& nodes, Direction direction)
{
    // Routes, sizes, turns, connectors and directions are applied as they are written, never
    // weighed against the layout (a container's `size` that does nothing, and a turn the
    // drawing does not show, are reported by layout_nodes).
    if (std::holds_alternative<RouteHint>(hint) || std::holds_alternative<SizeHint>(hint)
        || std::holds_alternative<RotateHint>(hint) || std::holds_alternative<ConnectorHint>(hint)
        || std::holds_alternative<DirectionHint>(hint)) {
        return true;
    }
    if (const auto* h = std::get_if<PinHint>(&hint)) {
        const Box* el = nodes.find(h->element);
        const Box* ref = nodes.find(h->reference);
        return el && ref && placed(*el, *ref, h->placement);
    }
    if (const auto* h = std::get_if<PinAtHint>(&hint)) {
        const Box* el = nodes.find(h->element);
        return el && std::fabs(el->x - h->x) <= kLayoutTolerance
            && std::fabs(el->y - h->y) <= kLayoutTolerance;
    }
    const std::vector<ElementId>& ids = std::holds_alternative<AlignHint>(hint)
        ? std::get<AlignHint>(hint).elements
        : std::get<OrderHint>(hint).elements;
    std::vector<const Box*> boxes;
    for (const auto& id : ids) {
        const Box* b = nodes.find(id);
        if (!b) {
            return false;
        }
        boxes.push_back(b);
    }
    if (const auto* h = std::get_if<AlignHint>(&hint)) {
        std::vector<double> values;
        for (const Box* b : boxes) {
            values.push_back(h->axis == Axis::Horizontal ? b->center().y : b->center().x);
        }
        double hi = max_of(values.begin(), values.end(), [](double v) { return v; });
        double lo = min_of(values.begin(), values.end(), [](double v) { return v; });
        return hi - lo <= kLayoutTolerance;
    }
    bool across_x = direction == Direction::Down || direction == Direction::Up;
    for (std::size_t i = 1; i < boxes.size(); ++i) {
        double prev = across_x ? boxes[i - 1]->center().x : boxes[i - 1]->center().y;
        double cur = across_x ? boxes[i]->center().x : boxes[i]->center().y;
        if (!(cur > prev)) {
            return false;
        }
    }
    return true;
}

} // namespace dd
