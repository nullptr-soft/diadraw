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

    /// Room between two ports on one side.
    constexpr double kPortGap = 4;

    /// Whether a side runs up and down: the left one and the right one.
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
    /// The middle of that side of a box of `width` by `height` around `centre`.
    Point port_end(Point centre, PortSide side, double width, double height)
    {
        switch (side) {
        case PortSide::North:
            return { centre.x, centre.y - height / 2 };
        case PortSide::South:
            return { centre.x, centre.y + height / 2 };
        case PortSide::West:
            return { centre.x - width / 2, centre.y };
        case PortSide::East:
            break;
        }
        return { centre.x + width / 2, centre.y };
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
    // How many lines end at each port, where the layout spreads them (not in a tree or a sequence
    // view), and the ports whose size is written.
    const bool spreads = graph.options.algorithm != "tree" && graph.options.algorithm != "sequence";
    std::set<std::string_view, std::less<>> sized;
    for (const auto& h : hints) {
        if (const auto* size = std::get_if<SizeHint>(&h)) {
            sized.insert(size->element);
        }
    }
    std::unordered_map<std::string_view, std::size_t> lines_at;
    for (const auto& e : graph.edges) {
        for (const std::optional<std::string>* port : { &e.source_port, &e.target_port }) {
            if (*port && !is_loop_port(**port)) {
                ++lines_at[**port];
            }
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
            double width, height; ///< the port's, grown along its side to hold its lines
            bool pinned; ///< placed by a `pin … at`, which it keeps
        };
        std::vector<Placed> placed;
        placed.reserve(n.ports.size());
        for (const auto& port : n.ports) {
            if (is_loop_port(port.id)) {
                continue;
            }
            // A port's pin is measured from its owner's corner, in every layout.
            const auto pin = pins.find(port.id);
            std::optional<PinAtHint> pinned;
            if (pin != pins.end()) {
                pinned = *pin->second;
                pinned->x += owner.x;
                pinned->y += owner.y;
            }
            // A size a pin gives is the port's, as a canvas resize writes it.
            double width = pinned ? pinned->width.value_or(port.width) : port.width;
            double height = pinned ? pinned->height.value_or(port.height) : port.height;
            std::optional<Point> near;
            if (pinned) {
                near = Point { pinned->x + width / 2, pinned->y + height / 2 };
                placed_pins.insert(port.id);
            } else if (auto end = first_end.find(port.id); end != first_end.end()) {
                near = end->second;
            }
            // The port's own side wins; a pin then only slides it along that side. Without one, a
            // pin or its line's end picks the nearest side.
            const PortSide side = port.side ? *port.side
                : near                      ? nearest_side(owner, *near)
                                            : PortSide::West;
            const bool vertical = runs_vertically(side);
            // A port holds its lines side by side, kMinParallelLineGap apart at the closest
            // (separate_parallel_lines): one with more grows along its side to hold them, unless
            // its size is written or the layout does not spread its lines.
            const bool written
                = sized.contains(port.id) || (pinned && (pinned->width || pinned->height));
            if (auto count = lines_at.find(port.id);
                spreads && !written && count != lines_at.end() && count->second > 1) {
                double& along = vertical ? height : width;
                along = std::max(along, static_cast<double>(count->second) * kMinParallelLineGap);
            }
            // A pin is the top left of the port as it is drawn, grown or not, which is what a drag
            // writes.
            const double at = pinned ? (vertical ? pinned->y + height / 2 : pinned->x + width / 2)
                : !near              ? std::numeric_limits<double>::quiet_NaN()
                : vertical           ? near->y
                                     : near->x;
            placed.push_back({ &port, side, at, width, height, pinned.has_value() });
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
            // The ports without a pin keep the order they are declared in (`on` is in that order):
            // they take the places their lines' ends give them, in that order, so the layout
            // never swaps two of them. A pinned port keeps its place.
            std::vector<double> places;
            places.reserve(on.size());
            for (const Placed* p : on) {
                if (!p->pinned) {
                    places.push_back(p->at);
                }
            }
            std::sort(places.begin(), places.end());
            std::size_t next = 0;
            for (Placed* p : on) {
                if (!p->pinned) {
                    p->at = places[next++];
                }
            }
            std::stable_sort(on.begin(), on.end(),
                [](const Placed* a, const Placed* b) { return a->at < b->at; });
            auto half = [&](const Placed* p) { return (vertical ? p->height : p->width) / 2; };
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
            g.nodes.set(
                p.port->id, Box { c.x - p.width / 2, c.y - p.height / 2, p.width, p.height });
            ends.emplace(
                p.port->id, PortEnd { port_end(c, p.side, p.width, p.height), p.side, owner });
            g.width = std::max(g.width, c.x + p.width / 2);
            g.height = std::max(g.height, c.y + p.height / 2);
        }
    }
    if (ends.empty()) {
        return;
    }
    const bool fixed = graph.options.algorithm == "fixed";

    // Lines end at their ports. One that the layout ended on another side of the owner, or along
    // no route a hint gives, is routed again from port to port around the nodes.
    // The routes hints give, by line: a line with one keeps its ends, and a `perpendicular` line
    // with bend points of its own keeps them even through a port's owner.
    std::unordered_map<std::string_view, const RouteHint*> route_hints;
    for (const auto& h : hints) {
        if (const auto* route = std::get_if<RouteHint>(&h)) {
            route_hints.insert_or_assign(route->relationship, route); // the last one, as drawn
        }
    }
    auto hint_of = [&](std::string_view id) -> const RouteHint* {
        auto it = route_hints.find(id);
        return it == route_hints.end() ? nullptr : it->second;
    };
    std::optional<std::vector<Box>> leaves; // worked out for the first line routed again
    for (const auto& e : graph.edges) {
        const RouteHint* hint = hint_of(e.id);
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
                if (inner.crossed_by(points[i - 1], points[i])) {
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
                tip = stub_tip(at, outward(end.side));
            };
            if (from) {
                stub(*from, pts[0], pts[1]);
            }
            if (to) {
                stub(*to, pts[pts.size() - 1], pts[pts.size() - 2]);
            }
            detour = !(hint && !hint->points.empty())
                && (crosses_owner(from, pts) || crosses_owner(to, pts));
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
        const Box* source = g.nodes.find(e.source);
        const Box* target = g.nodes.find(e.target);
        // A route that only fixes the end at a box is no way of its own: the line goes round from
        // that end too (fixed_layout).
        const std::optional<Point> exit = hint && !from ? hint->exit : std::nullopt;
        const std::optional<Point> entry = hint && !to ? hint->entry : std::nullopt;
        auto turn = [&](const std::string& id) {
            const double* degrees = g.rotations.find(id);
            return degrees ? *degrees : 0.0;
        };
        const bool free_way = !hint
            || (fixed && hint->points.empty() && !e.drawio_bends && source && target
                && (!exit || goes_round_from(*source, turn(e.source), *exit, *target))
                && (!entry || goes_round_from(*target, turn(e.target), *entry, *source)));
        // Off the port's side, or through its owner to get there.
        auto astray = [&](const PortEnd* end, Point p) {
            return end
                && (nearest_side(end->owner, p) != end->side || crosses_owner(end, moved.points));
        };
        if (detour
            || (free_way
                && (straight_line || astray(from, moved.points.front())
                    || astray(to, moved.points.back())))) {
            if (source && target) {
                if (!leaves) {
                    leaves = leaf_boxes(g, graph);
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
                    struct Ends {
                        Point at_from, tip_from, tip_to, at_to;
                        std::vector<Point> between;
                    };
                    auto route_between = [&](Point a0, Point a1, Point b1, Point b0,
                                             const std::vector<Box>& around) {
                        return Ends { a0, a1, b1, b0,
                            route_edge(Box { a1.x, a1.y, 0, 0 }, Box { b1.x, b1.y, 0, 0 }, around,
                                side_along(a0, a1), side_along(b0, b1)) };
                    };
                    // The end at a box rather than a port left by the side that faces the other
                    // end's owner, which the detour then has to go round: it takes the side the
                    // cheapest route reaches instead (path_cost), unless a hint fixes it or the
                    // box is turned. The box is in the way of every route to its sides.
                    const bool free_source
                        = !from && !(hint && hint->exit) && !g.rotations.contains(e.source);
                    const bool free_target
                        = !to && !(hint && hint->entry) && !g.rotations.contains(e.target);
                    const bool choose = free_source != free_target;
                    std::vector<Box> with_box;
                    if (choose) {
                        with_box.reserve(obstacles.size() + 1);
                        with_box = obstacles;
                        with_box.push_back(free_source ? *source : *target);
                    }
                    const std::vector<Box>& around = choose ? with_box : obstacles;
                    Ends best = route_between(at_from, tip_from, tip_to, at_to, around);
                    if (choose) {
                        const Box& box = free_source ? *source : *target;
                        const Point other_tip = free_source ? tip_to : tip_from;
                        double lowest = path_cost(best.between);
                        for (PortSide side :
                            { PortSide::North, PortSide::South, PortSide::West, PortSide::East }) {
                            const Point at = port_centre(box, side,
                                runs_vertically(side) ? box.y + box.height / 2
                                                      : box.x + box.width / 2);
                            const Point tip = stub_tip(at, outward(side));
                            // No route between the tips is shorter than their distance along the
                            // axes: the search is skipped where that already costs more.
                            if (at == (free_source ? at_from : at_to)
                                || std::fabs(tip.x - other_tip.x) + std::fabs(tip.y - other_tip.y)
                                    >= lowest) {
                                continue;
                            }
                            Ends other = free_source
                                ? route_between(at, tip, tip_to, at_to, around)
                                : route_between(at_from, tip_from, tip, at, around);
                            if (const double c = path_cost(other.between); c < lowest) {
                                lowest = c;
                                best = std::move(other);
                            }
                        }
                    }
                    pts.clear();
                    pts.push_back(best.at_from);
                    pts.insert(pts.end(), best.between.begin(), best.between.end());
                    pts.push_back(best.at_to);
                    const Point tip_from_now = best.tip_from, tip_to_now = best.tip_to;
                    // The route leads out of each tip along its stub before it turns: the stubs
                    // stay their own segments, and the points after them are bend points, which a
                    // drag keeps.
                    moved.stubs = pts.size() >= 4 && pts[1] == tip_from_now
                        && pts[pts.size() - 2] == tip_to_now;
                } else {
                    // The way out at one end: a port, a place a route fixes on the box, or any
                    // side of the box. A box with a fixed end is in the way too, unless it holds
                    // the other.
                    struct Way {
                        Box box;
                        std::optional<PortSide> side;
                    };
                    auto way = [&](const PortEnd* port, const std::optional<Point>& fixed_at,
                                   const Box& box, const Box& other, Point toward) {
                        if (port) {
                            return Way { { port->end.x, port->end.y, 0, 0 }, port->side };
                        }
                        if (!fixed_at) {
                            return Way { box, std::nullopt };
                        }
                        if (!other.within(box)) {
                            obstacles.push_back(box);
                        }
                        const WayOut out = way_out(box, *fixed_at, toward);
                        return Way { { out.at.x, out.at.y, 0, 0 }, out.side };
                    };
                    const Way a
                        = way(from, exit, *source, *target, to ? to->end : target->center());
                    const Way b
                        = way(to, entry, *target, *source, from ? from->end : source->center());
                    moved.points = route_edge(a.box, b.box, obstacles, a.side, b.side);
                    if (exit || entry) {
                        const auto start = exit ? std::optional(source->at(*exit)) : std::nullopt;
                        const auto end = entry ? std::optional(target->at(*entry)) : std::nullopt;
                        if (has_room(moved.points, *source, *target)) {
                            reach_ends(moved.points, start, end);
                        } else {
                            // A port's box is the point its line ends at.
                            moved.points = direct_line(start.value_or(a.box.center()),
                                end.value_or(b.box.center()), *source, *target);
                        }
                        if (moved.points.size() == 1) {
                            moved.points.push_back(moved.points.front());
                        }
                    }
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
