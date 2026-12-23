// Category sets: their stems and lines carried on to their circles, and exclusive arcs across
// their lines.
// Arithmetic follows the TypeScript expression by expression, so results match to the last bit.

#include "diadraw/layout/layout.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <map>
#include <numbers>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "constants.hpp"
#include "layout_steps.hpp"

namespace dd {

namespace {

    constexpr double kArcGap
        = 16; ///< how far past its shared element's box an arc crosses its lines

    /// Where a route first gets `radius` away from `centre`, walking it from its front; nothing
    /// when it never does (a line too short to reach the arc).
    std::optional<Point> crossing(const std::vector<Point>& route, Point centre, double radius)
    {
        auto away = [&](Point p) { return std::hypot(p.x - centre.x, p.y - centre.y); };
        for (std::size_t i = 1; i < route.size(); ++i) {
            const Point a = route[i - 1], b = route[i];
            if (away(b) < radius) {
                continue;
            }
            double lo = 0, hi = 1;
            for (int k = 0; k < 40; ++k) {
                const double mid = (lo + hi) / 2;
                (away({ a.x + (b.x - a.x) * mid, a.y + (b.y - a.y) * mid }) < radius ? lo : hi)
                    = mid;
            }
            return Point { a.x + (b.x - a.x) * hi, a.y + (b.y - a.y) * hi };
        }
        return std::nullopt;
    }

    /// The arc across `lines` near the element they all have at one end, or nothing when they have
    /// none in common or fewer than two of them are drawn.
    /// It is drawn `kArcGap` beyond the farthest of their ends at that element, so a line too short
    /// to reach that far is not crossed; an arc that crosses fewer than two is left out.
    std::optional<ArcGeometry> arc_across(
        const std::vector<const Relationship*>& lines, const Geometry& g)
    {
        std::vector<std::pair<const Relationship*, const EdgeRoute*>> routes;
        for (const Relationship* r : lines) {
            if (const EdgeRoute* route = g.edges.find(r->id); route && route->points.size() >= 2) {
                routes.emplace_back(r, route);
            }
        }
        if (routes.size() < 2) {
            return std::nullopt;
        }
        std::vector<const Relationship*> drawn;
        drawn.reserve(routes.size());
        for (const auto& [r, _] : routes) {
            drawn.push_back(r);
        }
        const ElementId* shared = common_end(drawn);
        if (!shared) {
            return std::nullopt;
        }
        const Box* box = g.nodes.find(*shared);
        if (!box) {
            return std::nullopt;
        }
        const Point centre = box->center();
        // Each route, walked from its end at the shared element.
        std::vector<std::vector<Point>> walks;
        double radius = 0;
        for (const auto& [r, route] : routes) {
            std::vector<Point> walk = route->points;
            if (r->source.element != *shared) {
                std::reverse(walk.begin(), walk.end());
            }
            radius = std::max(
                radius, std::hypot(walk.front().x - centre.x, walk.front().y - centre.y));
            walks.push_back(std::move(walk));
        }
        radius += kArcGap;
        std::vector<std::pair<double, Point>> at; // angle, crossing
        for (const auto& walk : walks) {
            if (const auto p = crossing(walk, centre, radius)) {
                at.emplace_back(std::atan2(p->y - centre.y, p->x - centre.x), *p);
            }
        }
        if (at.size() < 2) {
            return std::nullopt;
        }
        std::ranges::sort(at, { }, &std::pair<double, Point>::first);
        // The arc runs the short way round: it leaves out the widest gap between two crossings.
        constexpr double kTau = 2 * std::numbers::pi;
        std::size_t after_gap = 0;
        double widest = -1;
        for (std::size_t i = 0; i < at.size(); ++i) {
            const double next = i + 1 < at.size() ? at[i + 1].first : at.front().first + kTau;
            if (next - at[i].first > widest) {
                widest = next - at[i].first;
                after_gap = (i + 1) % at.size();
            }
        }
        std::rotate(at.begin(), at.begin() + static_cast<std::ptrdiff_t>(after_gap), at.end());
        const double margin = 8 / radius; // the arc reaches a little past its outer lines
        const double from = at.front().first - margin;
        const double span = kTau - widest + 2 * margin;
        ArcGeometry arc;
        const int steps = std::max(8, static_cast<int>(std::ceil(span / 0.07)));
        for (int i = 0; i <= steps; ++i) {
            const double a = from + span * i / steps;
            arc.points.push_back(
                { centre.x + radius * std::cos(a), centre.y + radius * std::sin(a) });
        }
        for (const auto& [angle, p] : at) {
            arc.crossings.push_back(p);
        }
        return arc;
    }

} // namespace

/// Turns the route of each line laid out against the flow (`LayoutEdge::reversed`) back to run as
/// written, from source to target, but for a category set's lines and stems, which place_sets
/// carries on to their circles and turns back itself.
void turn_lines_back(Geometry& geometry, const LayoutGraph& graph)
{
    std::set<std::string_view, std::less<>> categories;
    for (const auto& e : graph.edges) {
        if (e.stem) {
            categories.insert(std::string_view(e.id).substr(kStemPrefix.size()));
        }
    }
    for (const auto& e : graph.edges) {
        if (!e.reversed || e.stem || categories.count(e.source) || categories.count(e.target)) {
            continue;
        }
        const EdgeRoute* found = geometry.edges.find(e.id);
        if (!found || found->points.size() < 2) {
            continue;
        }
        EdgeRoute route = *found;
        std::reverse(route.points.begin(), route.points.end());
        std::reverse(route.routed.begin(), route.routed.end()); // as routed, the same way round
        geometry.edges.set(e.id, std::move(route));
    }
}

/// Moves the stems of category sets out of the edges of `geometry` into its stems, carries the
/// sets' lines on to their circles, and places the exclusive arcs across their lines.
void place_sets(Geometry& geometry, const LayoutGraph& graph, const ResolvedView& view)
{
    // A category set's lines are carried on to its circle, each from its neighbouring point; its
    // stem is kept apart from the lines, running from the circle. Only these lines are reversed
    // here; turn_lines_back turns the others.
    std::set<std::string_view, std::less<>> categories;
    for (const auto& e : graph.edges) {
        if (e.stem) {
            categories.insert(std::string_view(e.id).substr(kStemPrefix.size()));
        }
    }
    auto onto_circle = [&](std::string_view id, Point& end, Point toward) {
        const Box* b = geometry.nodes.find(id);
        if (!b) {
            return;
        }
        const Point c = b->center();
        const double r = std::min(b->width, b->height) / 2;
        const double dx = toward.x - c.x, dy = toward.y - c.y, len = std::hypot(dx, dy);
        if (len <= r) {
            return;
        }
        end = { c.x + dx / len * r, c.y + dy / len * r };
    };
    if (!categories.empty()) {
        for (const auto& e : graph.edges) {
            // As written: source to target.
            const std::string& source = e.reversed ? e.target : e.source;
            const std::string& target = e.reversed ? e.source : e.target;
            const bool at_start = categories.count(source) > 0,
                       at_end = categories.count(target) > 0;
            if (!at_start && !at_end) {
                continue;
            }
            const EdgeRoute* found = geometry.edges.find(e.id);
            if (!found || found->points.size() < 2) {
                continue;
            }
            EdgeRoute route = *found;
            auto& pts = route.points;
            if (e.reversed) {
                std::reverse(pts.begin(), pts.end()); // as written again
            }
            if (at_start) {
                onto_circle(source, pts.front(), pts[1]);
            }
            if (at_end) {
                onto_circle(target, pts.back(), pts[pts.size() - 2]);
            }
            if (!e.stem) {
                geometry.edges.set(e.id, std::move(route));
                continue;
            }
            // A union's stem is laid out from its subtype; it is drawn from the circle.
            const std::string_view set_id = std::string_view(e.id).substr(kStemPrefix.size());
            if (source != set_id) {
                std::reverse(pts.begin(), pts.end());
            }
            geometry.stems.set(std::string(set_id), std::move(route));
        }
        // The stems are no lines of the model: out of the edges in one pass (erase moves the rest).
        // Only the graph's stems: a relationship of the model may have an id that starts the same.
        geometry.edges.erase_if([&](const std::string& id, const EdgeRoute&) {
            return id.starts_with(kStemPrefix)
                && categories.contains(std::string_view(id).substr(kStemPrefix.size()));
        });
    }
    if (graph.arcs.empty()) {
        return;
    }
    std::map<std::string_view, std::vector<const Relationship*>, std::less<>> lines;
    for (const auto& id : graph.arcs) {
        lines[id];
    }
    for (const auto& r : view.relationships) {
        for (const auto& g : r.member_of) {
            if (auto it = lines.find(g); it != lines.end() && line_in(r, g)) {
                it->second.push_back(&r);
            }
        }
    }
    for (const auto& [id, members] : lines) {
        auto arc = arc_across(members, geometry);
        if (!arc) {
            continue;
        }
        constexpr double kDot = 5; // room for the dots on it
        double x0 = kInf, y0 = kInf, x1 = -kInf, y1 = -kInf;
        for (const auto& p : arc->points) {
            x0 = std::min(x0, p.x);
            y0 = std::min(y0, p.y);
            x1 = std::max(x1, p.x);
            y1 = std::max(y1, p.y);
        }
        geometry.nodes.set(
            std::string(id), Box { x0 - kDot, y0 - kDot, x1 - x0 + 2 * kDot, y1 - y0 + 2 * kDot });
        geometry.arcs.set(std::string(id), std::move(*arc));
    }
}

} // namespace dd
