// Lines carried on to the outlines of nodes drawn smaller than their boxes.
// Arithmetic follows the TypeScript expression by expression, so results match to the last bit.

#include "diadraw/layout/layout.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>

#include "diadraw/base/json.hpp"
#include "diadraw/render/svg.hpp"

#include "layout_steps.hpp"

namespace dd {

namespace {

    /// How far a point lies outside a node's outline: > 0 outside, <= 0 on or inside. Only shapes
    /// whose outline leaves the box's edges are handled; others return nullopt.
    std::optional<double> outside(
        const std::string& shape, const Box& b, Point p, double degrees = 0)
    {
        double cx = b.x + b.width / 2, cy = b.y + b.height / 2;
        if (degrees != 0) {
            // In the shape's own, unturned frame; a turned box's outline leaves its bounds whatever
            // the shape.
            p = p.rotated({ cx, cy }, -degrees);
            if (auto o = outside(shape, b, p)) {
                return o;
            }
            return std::max(std::abs(p.x - cx) / (b.width / 2), std::abs(p.y - cy) / (b.height / 2))
                - 1;
        }
        if (shape == "rhombus") {
            return std::abs(p.x - cx) / (b.width / 2) + std::abs(p.y - cy) / (b.height / 2) - 1;
        }
        if (shape == "ellipse") {
            double dx = (p.x - cx) / (b.width / 2), dy = (p.y - cy) / (b.height / 2);
            return dx * dx + dy * dy - 1;
        }
        if (shape == "circle" || shape == "interface" || shape == "category") {
            double r = std::min(b.width, b.height) / 2;
            return std::hypot(p.x - cx, p.y - cy) / r - 1;
        }
        return std::nullopt;
    }

    /// Moves a route's end from the box's edge onto the outline: along the end segment, away from
    /// its neighbour `from`, to where it first meets the shape. Leaves it when the line misses.
    void clip_end(
        Point& end, Point from, const std::string& shape, const Box& b, double degrees = 0)
    {
        auto outside = [&](const std::string& sh, const Box& box, Point p) {
            return dd::outside(sh, box, p, degrees);
        };
        if (!outside(shape, b, end) || *outside(shape, b, end) <= 0) {
            return;
        }
        double dx = end.x - from.x, dy = end.y - from.y, len = std::hypot(dx, dy);
        if (len == 0) {
            return;
        }
        dx /= len;
        dy /= len;
        auto at = [&](double t) { return Point { end.x + dx * t, end.y + dy * t }; };
        double reach = b.width + b.height, step = 0.5, lo = 0, hi = -1;
        for (double t = step; t <= reach; t += step) {
            if (*outside(shape, b, at(t)) <= 0) {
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
            (*outside(shape, b, at(mid)) <= 0 ? hi : lo) = mid;
        }
        Point p = at(hi);
        end = { round2(p.x), round2(p.y) };
    }

} // namespace

/// The elements drawn smaller than their boxes (diamonds, ellipses, circles), whose lines end on
/// their outlines.
std::set<std::string, std::less<>> outlined_elements(
    const ResolvedView& view, const Measure& measure)
{
    std::set<std::string, std::less<>> out;
    for (const auto& e : view.elements) {
        if (outside(measure.outline ? measure.outline(e) : base_shape(e.shape, e.kind),
                Box { 0, 0, 2, 2 }, Point { 1, 1 })) {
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
    std::unordered_map<std::string, std::string> shapes;
    for (const auto& e : view.elements) {
        shapes[e.id] = measure.outline ? measure.outline(e) : base_shape(e.shape, e.kind);
    }
    auto shape_of = [&](const std::string& id) {
        auto it = shapes.find(id);
        return it == shapes.end() ? std::string() : it->second;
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
            clip_end(pts.front(), pts[1], shape_of(e.source), *b, turn(e.source));
        }
        if (const Box* b = g.nodes.find(e.target)) {
            clip_end(pts.back(), pts[pts.size() - 2], shape_of(e.target), *b, turn(e.target));
        }
        g.edges.set(e.id, std::move(route));
    }
}

} // namespace dd
