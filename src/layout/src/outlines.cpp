// Lines carried on to the outlines of nodes drawn smaller than their boxes.
// Arithmetic follows the TypeScript expression by expression, so results match to the last bit.

#include "diadraw/layout/layout.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

#include "diadraw/base/json.hpp"
#include "diadraw/render/svg.hpp"

#include "layout_steps.hpp"

namespace dd {

namespace {

    /// How far a point lies outside a node's outline: > 0 outside, <= 0 on or inside. Only shapes
    /// whose outline leaves the box's edges are handled; others return nullopt.
    std::optional<double> outside(NodeOutline outline, const Box& b, Point p, double degrees = 0)
    {
        double cx = b.x + b.width / 2, cy = b.y + b.height / 2;
        if (degrees != 0) {
            // In the shape's own, unturned frame; a turned box's outline leaves its bounds whatever
            // the shape.
            p = p.rotated({ cx, cy }, -degrees);
            if (outline == NodeOutline::Box) {
                return std::max(
                           std::abs(p.x - cx) / (b.width / 2), std::abs(p.y - cy) / (b.height / 2))
                    - 1;
            }
        }
        switch (outline) {
        case NodeOutline::Rhombus:
            return std::abs(p.x - cx) / (b.width / 2) + std::abs(p.y - cy) / (b.height / 2) - 1;
        case NodeOutline::Ellipse: {
            double dx = (p.x - cx) / (b.width / 2), dy = (p.y - cy) / (b.height / 2);
            return dx * dx + dy * dy - 1;
        }
        case NodeOutline::Circle: {
            double r = std::min(b.width, b.height) / 2;
            return std::hypot(p.x - cx, p.y - cy) / r - 1;
        }
        case NodeOutline::Box:
            break;
        }
        return std::nullopt;
    }

    /// Moves a route's end from the box's edge onto the outline: along the end segment, away from
    /// its neighbour `from`, to where it first meets the shape. Leaves it when the line misses.
    void clip_end(Point& end, Point from, NodeOutline outline, const Box& b, double degrees = 0)
    {
        const std::optional<double> beyond = outside(outline, b, end, degrees);
        if (!beyond || *beyond <= 0) {
            return;
        }
        double dx = end.x - from.x, dy = end.y - from.y, len = std::hypot(dx, dy);
        if (len == 0) {
            return;
        }
        dx /= len;
        dy /= len;
        auto at = [&](double t) { return Point { end.x + dx * t, end.y + dy * t }; };
        // Half a pixel, and at most 4096 steps however large the box is.
        const double reach = b.width + b.height;
        if (!std::isfinite(reach)) {
            return;
        }
        const double step = std::max(0.5, reach / 4096);
        double lo = 0, hi = -1;
        for (double t = step; t <= reach; t += step) {
            if (*outside(outline, b, at(t), degrees) <= 0) {
                hi = t;
                lo = t - step;
                break;
            }
        }
        if (hi < 0) {
            return;
        }
        for (int i = 0; i < 30; ++i) {
            double mid = (lo + hi) / 2;
            (*outside(outline, b, at(mid), degrees) <= 0 ? hi : lo) = mid;
        }
        Point p = at(hi);
        end = { round2(p.x), round2(p.y) };
    }

} // namespace

NodeOutline node_outline(std::string_view shape)
{
    if (shape == "rhombus") {
        return NodeOutline::Rhombus;
    }
    if (shape == "ellipse") {
        return NodeOutline::Ellipse;
    }
    if (shape == "circle" || shape == "interface" || shape == "category") {
        return NodeOutline::Circle;
    }
    return NodeOutline::Box;
}

NodeOutline element_outline(const Measure& measure, const Element& element)
{
    return node_outline(
        measure.outline ? measure.outline(element) : base_shape(element.shape, element.kind));
}

/// The elements drawn smaller than their boxes (diamonds, ellipses, circles), whose lines end on
/// their outlines.
std::set<std::string, std::less<>> LayoutFinish::outlined_elements() const
{
    std::set<std::string, std::less<>> out;
    for (const auto& e : view.elements) {
        if (element_outline(measure, e) != NodeOutline::Box) {
            out.insert(e.id);
        }
    }
    return out;
}

/// Layered routes start and end on the nodes' boxes; diamonds, ellipses and circles are smaller
/// than their boxes, so their edges are carried on to the outline.
void clip_to_outlines(
    Geometry& g, const LayoutGraph& graph, const ResolvedView& view, const Measure& measure)
{
    std::unordered_map<std::string_view, NodeOutline> outlines;
    for (const auto& e : view.elements) {
        outlines[e.id] = element_outline(measure, e);
    }
    auto outline_of = [&](const std::string& id) {
        auto it = outlines.find(id);
        return it == outlines.end() ? NodeOutline::Box : it->second;
    };
    auto turn = [&](const std::string& id) {
        const double* d = g.rotations.find(id);
        return d ? *d : 0.0;
    };
    for (const auto& e : graph.edges) {
        const EdgeRoute* found = g.edges.find(e.id);
        if (!found || found->points.size() < 2 || e.source_port || e.target_port) {
            continue;
        }
        EdgeRoute route = *found;
        auto& pts = route.points;
        if (const Box* b = g.nodes.find(e.source)) {
            clip_end(pts.front(), pts[1], outline_of(e.source), *b, turn(e.source));
        }
        if (const Box* b = g.nodes.find(e.target)) {
            clip_end(pts.back(), pts[pts.size() - 2], outline_of(e.target), *b, turn(e.target));
        }
        g.edges.set(e.id, std::move(route));
    }
}

} // namespace dd
