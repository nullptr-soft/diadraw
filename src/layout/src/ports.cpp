// Ports placed on their owners' edges, and the lines at them.
// Arithmetic follows the TypeScript expression by expression, so results match to the last bit.

#include "diadraw/layout/layout.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "layout_steps.hpp"

namespace dd {

namespace {

    /// Whether the segment from `a` to `b` passes through `box` (Liang-Barsky clipping).
    bool segment_crosses(const Box& box, Point a, Point b)
    {
        double t0 = 0, t1 = 1;
        const double dx = b.x - a.x, dy = b.y - a.y;
        auto clip = [&](double p, double q) {
            if (p == 0) {
                return q > 0;
            }
            const double r = q / p;
            if (p < 0) {
                if (r > t1) {
                    return false;
                }
                t0 = std::max(t0, r);
            } else {
                if (r < t0) {
                    return false;
                }
                t1 = std::min(t1, r);
            }
            return true;
        };
        return box.width > 0 && box.height > 0 && clip(-dx, a.x - box.x)
            && clip(dx, box.x + box.width - a.x) && clip(-dy, a.y - box.y)
            && clip(dy, box.y + box.height - a.y) && t0 < t1;
    }

    /// Room between two ports on one side.
    constexpr double kPortGap = 4;

    bool runs_vertically(PortSide s) { return s == PortSide::West || s == PortSide::East; }

    /// Where a port centred `at` along `side` of `b` (a y for west and east, an x for north and
    /// south) sits, and where a line to it ends: the middle of its outer edge.
    Point port_centre(const Box& b, PortSide side, double at)
    {
        switch (side) {
        case PortSide::North:
            return { at, b.y };
        case PortSide::South:
            return { at, b.y + b.height };
        case PortSide::West:
            return { b.x, at };
        case PortSide::East:
            break;
        }
        return { b.x + b.width, at };
    }
    Point port_end(Point centre, PortSide side, const Port& port)
    {
        switch (side) {
        case PortSide::North:
            return { centre.x, centre.y - port.height / 2 };
        case PortSide::South:
            return { centre.x, centre.y + port.height / 2 };
        case PortSide::West:
            return { centre.x - port.width / 2, centre.y };
        case PortSide::East:
            break;
        }
        return { centre.x + port.width / 2, centre.y };
    }

    /// Moves a route's end (`end` is 0 or its last index) to `to`. An orthogonal route stays
    /// orthogonal: the point before the end moves with it, or a straight one gets two bends.
    void move_end(std::vector<Point>& pts, std::size_t end, Point to, PortSide side)
    {
        constexpr double kStraight = 1e-6;
        const std::size_t next = end == 0 ? 1 : end - 1;
        const Point from = pts[end];
        Point& near = pts[next];
        const bool flat = std::fabs(from.y - near.y) < kStraight,
                   upright = std::fabs(from.x - near.x) < kStraight;
        if (pts.size() > 2) {
            if (flat) {
                near.y = to.y;
            } else if (upright) {
                near.x = to.x;
            }
        } else if ((flat || upright) && std::fabs(to.x - near.x) > kStraight
            && std::fabs(to.y - near.y) > kStraight) {
            // Leave the port straight out of its side, then turn halfway.
            std::vector<Point> bends;
            if (runs_vertically(side)) {
                const double mid = (to.x + near.x) / 2;
                bends = { { mid, to.y }, { mid, near.y } };
            } else {
                const double mid = (to.y + near.y) / 2;
                bends = { { to.x, mid }, { near.x, mid } };
            }
            if (end != 0) {
                std::reverse(bends.begin(), bends.end());
            }
            pts.insert(pts.begin() + 1, bends.begin(), bends.end());
            if (end != 0) {
                end = pts.size() - 1;
            }
        }
        pts[end] = to;
    }

} // namespace

void place_ports(Geometry& g, const LayoutGraph& graph, const std::vector<LayoutHint>& hints)
{
    std::map<std::string_view, const PinAtHint*, std::less<>> pins;
    for (const auto& h : hints) {
        if (const auto* at = std::get_if<PinAtHint>(&h)) {
            pins[at->element] = at;
        }
    }
    std::set<std::string, std::less<>> placed_pins;
    // A loop's limits are ports of every loop, under the same names, and the layout has already
    // ended its lines at them: they are not placed here.
    auto placed_here = [](const LayoutNode& n) {
        return std::any_of(
            n.ports.begin(), n.ports.end(), [](const Port& p) { return !is_loop_port(p.id); });
    };
    if (std::none_of(graph.nodes.begin(), graph.nodes.end(), placed_here)) {
        return;
    }
    // Where each port's first line ends, found once.
    std::unordered_map<std::string_view, Point> first_end;
    for (const auto& e : graph.edges) {
        if (!e.source_port && !e.target_port) {
            continue;
        }
        const EdgeRoute* route = g.edges.find(e.id);
        if (!route || route->points.empty()) {
            continue;
        }
        if (e.source_port) {
            first_end.try_emplace(*e.source_port, route->points.front());
        }
        if (e.target_port) {
            first_end.try_emplace(*e.target_port, route->points.back());
        }
    }
    // Where each port's lines end, on which side of which owner.
    struct PortEnd {
        Point end;
        PortSide side;
        Box owner;
    };
    std::map<std::string, PortEnd, std::less<>> ends;
    for (const auto& n : graph.nodes) {
        if (!placed_here(n)) {
            continue;
        }
        const Box* found = g.nodes.find(n.id);
        if (!found) {
            continue;
        }
        const Box owner = *found;
        struct Placed {
            const Port* port;
            PortSide side;
            double at; // along the side; NaN until it is given a place
        };
        std::vector<Placed> placed;
        placed.reserve(n.ports.size());
        for (const auto& port : n.ports) {
            if (is_loop_port(port.id)) {
                continue;
            }
            std::optional<Point> near;
            if (auto pin = pins.find(port.id); pin != pins.end()) {
                const PinAtHint& at = *pin->second;
                near = Point { at.x + at.width.value_or(port.width) / 2,
                    at.y + at.height.value_or(port.height) / 2 };
                placed_pins.insert(port.id);
            } else if (auto end = first_end.find(port.id); end != first_end.end()) {
                near = end->second;
            }
            // The port's own side wins; a pin then only slides it along that side. Without one, a
            // pin or its line's end picks the nearest side.
            const PortSide side = port.side ? *port.side
                : near                      ? nearest_side(owner, *near)
                                            : PortSide::West;
            const double at = !near     ? std::numeric_limits<double>::quiet_NaN()
                : runs_vertically(side) ? near->y
                                        : near->x;
            placed.push_back({ &port, side, at });
        }
        for (PortSide side : { PortSide::North, PortSide::South, PortSide::West, PortSide::East }) {
            std::vector<Placed*> on;
            for (auto& p : placed) {
                if (p.side == side) {
                    on.push_back(&p);
                }
            }
            if (on.empty()) {
                continue;
            }
            const bool vertical = runs_vertically(side);
            const double start = vertical ? owner.y : owner.x;
            const double length = vertical ? owner.height : owner.width;
            // Ports without a line or a pin share the side evenly.
            const auto free = static_cast<double>(std::count_if(
                on.begin(), on.end(), [](const Placed* p) { return std::isnan(p->at); }));
            double k = 0;
            for (Placed* p : on) {
                if (std::isnan(p->at)) {
                    p->at = start + length * ++k / (free + 1);
                }
            }
            std::stable_sort(on.begin(), on.end(),
                [](const Placed* a, const Placed* b) { return a->at < b->at; });
            auto half = [&](const Placed* p) {
                return (vertical ? p->port->height : p->port->width) / 2;
            };
            // Within the side where they fit, and apart: pushed forwards, then back from its end.
            for (Placed* p : on) {
                p->at = std::clamp(p->at, start + std::min(half(p), length / 2),
                    start + std::max(length - half(p), length / 2));
            }
            for (std::size_t i = 1; i < on.size(); ++i) {
                on[i]->at
                    = std::max(on[i]->at, on[i - 1]->at + half(on[i - 1]) + kPortGap + half(on[i]));
            }
            if (on.back()->at + half(on.back()) > start + length) {
                on.back()->at = std::max(start + length - half(on.back()), start + half(on.back()));
                for (std::size_t i = on.size() - 1; i-- > 0;) {
                    on[i]->at = std::min(
                        on[i]->at, on[i + 1]->at - half(on[i + 1]) - kPortGap - half(on[i]));
                }
            }
        }
        for (const auto& p : placed) {
            const Point c = port_centre(owner, p.side, p.at);
            g.nodes.set(p.port->id,
                Box { c.x - p.port->width / 2, c.y - p.port->height / 2, p.port->width,
                    p.port->height });
            ends.emplace(p.port->id, PortEnd { port_end(c, p.side, *p.port), p.side, owner });
            g.width = std::max(g.width, c.x + p.port->width / 2);
            g.height = std::max(g.height, c.y + p.port->height / 2);
        }
    }
    if (ends.empty()) {
        return;
    }
    const bool fixed = graph.options.algorithm == "fixed";

    // Lines end at their ports. One that the layout ended on another side of the owner, or along
    // no route a hint gives, is routed again from port to port around the nodes.
    std::set<std::string_view, std::less<>> routed;
    for (const auto& h : hints) {
        if (const auto* route = std::get_if<RouteHint>(&h)) {
            routed.insert(route->relationship);
        }
    }
    // Lines with bend points of their own, which a `perpendicular` line keeps even through a port's
    // owner.
    std::set<std::string_view, std::less<>> bent;
    for (const auto& h : hints) {
        if (const auto* route = std::get_if<RouteHint>(&h); route && !route->points.empty()) {
            bent.insert(route->relationship);
        }
    }
    std::set<std::string_view, std::less<>> parents;
    for (const auto& n : graph.nodes) {
        if (n.parent) {
            parents.insert(*n.parent);
        }
    }
    std::optional<std::vector<Box>> leaves;
    for (const auto& e : graph.edges) {
        const PortEnd* from = nullptr;
        const PortEnd* to = nullptr;
        if (e.source_port) {
            if (auto it = ends.find(*e.source_port); it != ends.end()) {
                from = &it->second;
            }
        }
        if (e.target_port) {
            if (auto it = ends.find(*e.target_port); it != ends.end()) {
                to = &it->second;
            }
        }
        if (!from && !to) {
            continue;
        }
        const EdgeRoute* route = g.edges.find(e.id);
        if (!route || route->points.size() < 2) {
            continue;
        }
        EdgeRoute moved = *route;
        // A loop's limit at the other end: the layout already ended the line on it, so that end
        // stays where it is, on the limit's side, and the loop's box is in the way of a new route.
        std::optional<PortEnd> limit;
        const bool on_limit = is_loop_port(e.source_port) || is_loop_port(e.target_port);
        if (on_limit) {
            const bool at_source = is_loop_port(e.source_port);
            if (const Box* loop = g.nodes.find(at_source ? e.source : e.target)) {
                limit = PortEnd { at_source ? moved.points.front() : moved.points.back(),
                    loop_port_side(at_source ? *e.source_port : *e.target_port), *loop };
                (at_source ? from : to) = &*limit;
            }
        }
        // Whether `points` run through the inside of the owner of `end`.
        auto crosses_owner = [](const PortEnd* end, const std::vector<Point>& points) {
            if (!end) {
                return false;
            }
            const Box inner { end->owner.x + 1, end->owner.y + 1, end->owner.width - 2,
                end->owner.height - 2 };
            for (std::size_t i = 1; i < points.size(); ++i) {
                if (segment_crosses(inner, points[i - 1], points[i])) {
                    return true;
                }
            }
            return false;
        };
        // A straight line (a fixed layout's, unless orthogonal) just ends at its ports, while that
        // keeps it out of their owners.
        // A line on a loop's limit is orthogonal in a fixed layout too (fixed_layout).
        // A `perpendicular` line leaves each port square to its side, as it leaves a box. Where
        // that takes it through the port's owner, the part between its stubs' tips is routed round
        // the owner as any other line is, unless the line has bend points, which it then keeps.
        bool detour = false;
        if (e.routing == EdgeRouting::Perpendicular && moved.stubs && moved.points.size() >= 4
            && !on_limit) {
            EdgeRoute squared = moved;
            auto& pts = squared.points;
            auto stub = [](const PortEnd& end, Point& at, Point& tip) {
                at = end.end;
                const Point way = outward(end.side);
                tip = { at.x + way.x * kPerpendicularStub, at.y + way.y * kPerpendicularStub };
            };
            if (from) {
                stub(*from, pts[0], pts[1]);
            }
            if (to) {
                stub(*to, pts[pts.size() - 1], pts[pts.size() - 2]);
            }
            detour = !bent.count(e.id) && (crosses_owner(from, pts) || crosses_owner(to, pts));
            if (!detour) {
                if (squared.label) {
                    squared.label = e.label_anchor
                        ? label_at(
                              pts, { squared.label->width, squared.label->height }, *e.label_anchor)
                        : label_on_route(pts, { squared.label->width, squared.label->height });
                }
                g.edges.set(e.id, std::move(squared));
                continue;
            }
            moved = std::move(squared);
        }
        const bool straight_line = (fixed || e.routing == EdgeRouting::Straight)
            && e.routing != EdgeRouting::Orthogonal && !on_limit && !detour;
        if (straight_line) {
            EdgeRoute straight = moved;
            if (from) {
                straight.points.front() = from->end;
            }
            if (to) {
                straight.points.back() = to->end;
            }
            if (!crosses_owner(from, straight.points) && !crosses_owner(to, straight.points)) {
                g.edges.set(e.id, std::move(straight));
                continue;
            }
        }
        // Off the port's side, or through its owner to get there.
        auto astray = [&](const PortEnd* end, Point p) {
            return end
                && (nearest_side(end->owner, p) != end->side || crosses_owner(end, moved.points));
        };
        if (detour
            || (!routed.count(e.id)
                && (straight_line || astray(from, moved.points.front())
                    || astray(to, moved.points.back())))) {
            const Box* source = g.nodes.find(e.source);
            const Box* target = g.nodes.find(e.target);
            if (source && target) {
                if (!leaves) {
                    leaves.emplace();
                    for (const auto& n : graph.nodes) {
                        if (!parents.count(n.id)) {
                            if (const Box* b = g.nodes.find(n.id)) {
                                leaves->push_back(*b);
                            }
                        }
                    }
                }
                // A port end leaves straight out of its side; the owner is in the way like any
                // node. Only the nodes near the line and its ends' owners count, which keeps the
                // route's grid small.
                Box window = from ? from->owner : *source;
                auto take_in = [&](const Box& b) { window = window.united(b); };
                take_in(to ? to->owner : *target);
                for (const Point& p : moved.points) {
                    take_in({ p.x, p.y, 0, 0 });
                }
                const double reach = 4 * kRouteMargin + std::max(window.width, window.height) / 4;
                window = window.inflated(reach);
                std::vector<Box> obstacles;
                if (limit) {
                    obstacles.push_back(limit->owner);
                }
                for (const Box& b : *leaves) {
                    if (b.overlaps(window) && (from || !(b == *source))
                        && (to || !(b == *target))) {
                        obstacles.push_back(b);
                    }
                }
                if (detour) {
                    // From tip to tip, each leaving square to the side its stub leaves; the stubs
                    // stay.
                    auto& pts = moved.points;
                    const Point at_from = pts.front(), tip_from = pts[1];
                    const Point tip_to = pts[pts.size() - 2], at_to = pts.back();
                    // The side a stub leaves by is its direction, which a turned box turns.
                    auto side_along = [](Point at, Point tip) {
                        const double dx = tip.x - at.x, dy = tip.y - at.y;
                        if (std::fabs(dx) >= std::fabs(dy)) {
                            return dx >= 0 ? PortSide::East : PortSide::West;
                        }
                        return dy >= 0 ? PortSide::South : PortSide::North;
                    };
                    const PortSide leave = side_along(at_from, tip_from);
                    const PortSide enter = side_along(at_to, tip_to);
                    std::vector<Point> between = route_edge(Box { tip_from.x, tip_from.y, 0, 0 },
                        Box { tip_to.x, tip_to.y, 0, 0 }, obstacles, leave, enter);
                    pts.clear();
                    pts.push_back(at_from);
                    pts.insert(pts.end(), between.begin(), between.end());
                    pts.push_back(at_to);
                    // The route leads out of each tip along its stub before it turns: the stubs
                    // stay their own segments, and the points after them are bend points, which a
                    // drag keeps.
                    moved.stubs
                        = pts.size() >= 4 && pts[1] == tip_from && pts[pts.size() - 2] == tip_to;
                } else {
                    const Box a = from ? Box { from->end.x, from->end.y, 0, 0 } : *source;
                    const Box b = to ? Box { to->end.x, to->end.y, 0, 0 } : *target;
                    moved.points = route_edge(a, b, obstacles,
                        from ? std::optional(from->side) : std::nullopt,
                        to ? std::optional(to->side) : std::nullopt);
                }
                if (moved.label) {
                    moved.label = label_on_route(
                        moved.points, { moved.label->width, moved.label->height }, obstacles);
                }
            }
        }
        if (!detour) {
            if (from) {
                move_end(moved.points, 0, from->end, from->side);
            }
            if (to) {
                move_end(moved.points, moved.points.size() - 1, to->end, to->side);
            }
        }
        g.edges.set(e.id, std::move(moved));
    }
    // A port's pin is met on its owner's edge.
    std::erase_if(g.ignored_hints, [&](const LayoutHint& h) {
        const auto* at = std::get_if<PinAtHint>(&h);
        return at && placed_pins.count(at->element);
    });
}

} // namespace dd
