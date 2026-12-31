// Port of packages/layout/src/fixed.ts: the fixed layout of pinned nodes, turned nodes and their
// boundaries, and lines by edge style.
// Arithmetic follows the TypeScript expression by expression, so results match to the last bit.

#include "diadraw/layout/layout.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#include "constants.hpp"
#include "layout_steps.hpp"

namespace dd {

std::map<std::string, double, std::less<>> view_rotations(
    const LayoutGraph& graph, const std::vector<LayoutHint>& hints)
{
    if (std::ranges::none_of(
            hints, [](const LayoutHint& h) { return std::holds_alternative<RotateHint>(h); })) {
        return { };
    }
    // What others are in, as children or as members, is not turned: every node of a cycle of
    // parents neither, so by the parents as written.
    const NodeIndex index(graph.nodes);
    std::vector<bool> holds(graph.nodes.size(), false);
    auto mark = [&](std::string_view id) {
        if (const int v = index.find(id); v >= 0) {
            holds[v] = true;
        }
    };
    for (const auto& n : graph.nodes) {
        if (n.parent) {
            mark(*n.parent);
        }
        std::ranges::for_each(n.in, mark);
    }
    std::map<std::string, double, std::less<>> out;
    for (const auto& h : hints) {
        if (const auto* turn = std::get_if<RotateHint>(&h)) {
            // Normalised to (-180, 180]; whole turns are no turn at all.
            double d = std::fmod(turn->degrees, 360);
            if (d > 180) {
                d -= 360;
            }
            if (d <= -180) {
                d += 360;
            }
            if (const int v = index.find(turn->element); v < 0 || holds[v]) {
                continue;
            }
            if (d == 0) {
                out.erase(turn->element);
            } else {
                out[turn->element] = d;
            }
        }
    }
    return out;
}

namespace {

    constexpr double kGap = 40;

    /// Inserts corners so consecutive points are joined by horizontal and vertical segments.
    std::vector<Point> orthogonalize(const std::vector<Point>& points)
    {
        std::vector<Point> out;
        for (const Point& p : points) {
            if (!out.empty() && out.back().x != p.x && out.back().y != p.y) {
                out.push_back({ p.x, out.back().y });
            }
            out.push_back(p);
        }
        return simplify(out);
    }

    /// How far a right-angled line runs straight out of a fixed end before it turns (draw.io's
    /// jetty).
    constexpr double kPortJetty = 20;

    /// The side of its box a fixed end (0..1 of the box) is on: 'w', 'e', 'n' or 's'; 0 for a
    /// corner or a spot inside.
    char side_of(Point port)
    {
        const bool w = port.x == 0, e = port.x == 1, n = port.y == 0, s = port.y == 1;
        if ((w || e) == (n || s)) {
            return 0;
        }
        return w ? 'w' : e ? 'e' : n ? 'n' : 's';
    }

} // namespace

bool goes_round_from(const Box& box, double turn, Point port, const Box& other)
{
    return turn == 0 && Box { 0, 0, 1, 1 }.contains(port) && (side_of(port) || !other.within(box));
}

WayOut way_out(const Box& box, Point port, Point other)
{
    const Point end = box.at(port);
    const bool west = port.x < 0.5, north = port.y < 0.5;
    // How far the nearer side across, and the nearer one up or down, lead towards the other end.
    const double dx = west ? end.x - other.x : other.x - end.x,
                 dy = north ? end.y - other.y : other.y - end.y;
    const char side = side_of(port);
    if (side ? side == 'w' || side == 'e' : dx >= dy) {
        return { west ? PortSide::West : PortSide::East,
            { west ? box.x : box.x + box.width, end.y } };
    }
    return { north ? PortSide::North : PortSide::South,
        { end.x, north ? box.y : box.y + box.height } };
}

bool has_room(const std::vector<Point>& route, const Box& source, const Box& target)
{
    auto clear_of = [&](const Box& box) {
        for (std::size_t i = 1; i < route.size(); ++i) {
            if (box.crossed_by(route[i - 1], route[i])
                || (i + 1 < route.size() && box.contains(route[i]))) {
                return false;
            }
        }
        return true;
    };
    return (target.within(source) || clear_of(source))
        && (source.within(target) || clear_of(target));
}

std::vector<Point> direct_line(Point start, Point end, const Box& source, const Box& target)
{
    if (start.x == end.x || start.y == end.y) {
        return { start, end };
    }
    auto crosses = [&](Point corner) {
        return std::ranges::any_of(std::array { &source, &target }, [&](const Box* box) {
            return box->crossed_by(start, corner) || box->crossed_by(corner, end);
        });
    };
    const Point across { end.x, start.y }, along { start.x, end.y };
    return { start, crosses(across) && !crosses(along) ? along : across, end };
}

void reach_ends(std::vector<Point>& points, std::optional<Point> first, std::optional<Point> last)
{
    if (points.empty()) {
        return;
    }
    const bool before = first && points.front() != *first, after = last && points.back() != *last;
    if (before) {
        points.insert(points.begin(), *first);
    }
    if (after) {
        points.push_back(*last);
    }
    if (before || after) {
        points = simplify(points);
    }
}

namespace {

    /// Makes a right-angled line meet a fixed end on one side of its box square to that side: when
    /// the segment into `points.back()` (the end at `port`, 0..1 of its box) runs along the side,
    /// or comes from inside the box, the line turns `kPortJetty` out from the side and comes
    /// straight in. An end at a corner, or inside the box, is left as it is.
    void square_to_port(std::vector<Point>& points, Point port)
    {
        if (points.size() < 2) {
            return;
        }
        const char side = side_of(port);
        if (!side) {
            return; // a corner, or not on a side
        }
        const bool west = side == 'w', east = side == 'e', north = side == 'n', south = side == 's';
        const Point end = points.back();
        const Point prev = points[points.size() - 2];
        const double nx = west ? -1 : east ? 1 : 0, ny = north ? -1 : south ? 1 : 0;
        // Already square: the line before the end lies straight out from the side.
        if (nx != 0 ? prev.y == end.y && (prev.x - end.x) * nx > 0
                    : prev.x == end.x && (prev.y - end.y) * ny > 0) {
            return;
        }
        const Point jetty { end.x + nx * kPortJetty, end.y + ny * kPortJetty };
        points.pop_back();
        if (nx != 0) {
            points.push_back({ jetty.x, prev.y });
        } else {
            points.push_back({ prev.x, jetty.y });
        }
        points.push_back(jetty);
        points.push_back(end);
        points = simplify(points);
    }

    /// draw.io's right-angled line with no waypoints into a side its `to` fixes, from a box that
    /// faces that side (draw.io's OrthConnector in its simplest case): out of the facing side of
    /// `source` (at `exit` when it is on that side, else its middle), across to halfway, then on
    /// to the end. Nothing when the boxes do not face each other that way.
    std::optional<std::vector<Point>> facing_route(
        const Box& source, const Box& target, Point entry, std::optional<Point> exit)
    {
        const char in = side_of(entry);
        if (!in) {
            return std::nullopt;
        }
        const char out = in == 'w' ? 'e' : in == 'e' ? 'w' : in == 'n' ? 's' : 'n';
        if (exit && side_of(*exit) != out) {
            return std::nullopt;
        }
        const Point end = target.at(entry);
        const Point start = exit ? source.at(*exit)
            : out == 'e'         ? Point { source.x + source.width, source.y + source.height / 2 }
            : out == 'w'         ? Point { source.x, source.y + source.height / 2 }
            : out == 's'         ? Point { source.x + source.width / 2, source.y + source.height }
                                 : Point { source.x + source.width / 2, source.y };
        const bool across = in == 'w' || in == 'e';
        // The line must run forward, out of one side and into the other.
        const double gap = across ? end.x - start.x : end.y - start.y;
        if ((in == 'w' || in == 'n') ? gap <= 0 : gap >= 0) {
            return std::nullopt;
        }
        const double mid = across ? (start.x + end.x) / 2 : (start.y + end.y) / 2;
        const std::vector<Point> points = across
            ? std::vector<Point> { start, { mid, start.y }, { mid, end.y }, end }
            : std::vector<Point> { start, { start.x, mid }, { end.x, mid }, end };
        return simplify(points);
    }

    /// The bends of a right-angled line through waypoints, as draw.io's SegmentConnector puts them
    /// (orthogonalEdgeStyle with waypoints): each waypoint sets the position of one segment, the
    /// segments turn alternately, and whether the first runs horizontally or vertically comes from
    /// where the first waypoint lies against the source (or, failing that, the last against the
    /// target). `p0` and `pe` are fixed ends (a line's `from` and `to`); without one the end floats
    /// on its box. The ends themselves are not in the result.
    std::vector<Point> segment_bends(const Box& source, const Box& target, std::optional<Point> p0,
        std::optional<Point> pe, std::vector<Point> hints)
    {
        constexpr double kTol = 1;
        std::vector<Point> result;
        result.reserve(hints.size() + 2);
        auto push = [&](Point p) {
            if (result.empty() || std::abs(result.back().x - p.x) >= kTol
                || std::abs(result.back().y - p.y) >= kTol) {
                result.push_back(p);
            }
        };
        Point pt = p0 ? *p0 : source.center();
        if (hints.empty()) {
            return result;
        }
        // Waypoints within a pixel of a fixed end line up with it.
        if (p0) {
            if (std::abs(hints.front().x - p0->x) < kTol) {
                hints.front().x = p0->x;
            }
            if (std::abs(hints.front().y - p0->y) < kTol) {
                hints.front().y = p0->y;
            }
        }
        if (pe) {
            if (std::abs(hints.back().x - pe->x) < kTol) {
                hints.back().x = pe->x;
            }
            if (std::abs(hints.back().y - pe->y) < kTol) {
                hints.back().y = pe->y;
            }
        }
        Point hint = hints.front();
        bool horizontal = true;
        {
            const Box* term = p0 ? nullptr : &source;
            std::optional<Point> fixed = p0;
            Point current = hint;
            for (int i = 0; i < 2; ++i) {
                const bool fixed_vert = fixed && fixed->x == current.x;
                const bool fixed_hoz = fixed && fixed->y == current.y;
                const bool in_hoz = term && term->spans_y(current.y);
                const bool in_vert = term && term->spans_x(current.x);
                const bool hoz_chan = fixed_hoz || (!fixed && in_hoz);
                const bool vert_chan = fixed_vert || (!fixed && in_vert);
                // A waypoint in both channels of a floating end, or on a fixed end, says nothing:
                // the other end decides.
                if (!(i == 0 && ((hoz_chan && vert_chan) || (fixed_vert && fixed_hoz)))) {
                    if (vert_chan || hoz_chan) {
                        horizontal = hoz_chan;
                        if (i == 1) {
                            horizontal = hints.size() % 2 == 0
                                ? hoz_chan
                                : vert_chan; // worked back from the target
                        }
                        break;
                    }
                }
                if (i == 1) {
                    break; // both ends asked; the first may have taken the only waypoint
                }
                term = pe ? nullptr : &target;
                fixed = pe;
                current = hints.back();
                if (fixed_vert && fixed_hoz) {
                    hints.erase(hints.begin());
                }
            }
        }
        if (horizontal && ((p0 && p0->y != hint.y) || (!p0 && !source.spans_y(hint.y)))) {
            push({ pt.x, hint.y });
        } else if (!horizontal && ((p0 && p0->x != hint.x) || (!p0 && !source.spans_x(hint.x)))) {
            push({ hint.x, pt.y });
        }
        auto take = [&](const Point& h) {
            if (horizontal) {
                pt.y = h.y;
            } else {
                pt.x = h.x;
            }
        };
        take(hint);
        for (const Point& h : hints) {
            horizontal = !horizontal;
            hint = h;
            take(hint);
            push(pt);
        }
        const Point end = pe ? *pe : target.center();
        if (horizontal && ((pe && pe->y != hint.y) || (!pe && !target.spans_y(hint.y)))) {
            push({ end.x, hint.y });
        } else if (!horizontal && ((pe && pe->x != hint.x) || (!pe && !target.spans_x(hint.x)))) {
            push({ hint.x, end.y });
        }
        // Bends inside a floating end's box are dropped, all but the first and the last, as draw.io
        // drops them.
        if (!p0 && result.size() > 1) {
            auto keep = std::find_if(
                result.begin() + 1, result.end(), [&](Point p) { return !source.contains(p); });
            result.erase(result.begin() + 1, keep);
        }
        if (!pe) {
            while (result.size() > 1 && target.contains(result.back())) {
                result.pop_back();
            }
        }
        // A last bend within a pixel of a fixed end is the end, and the bend before it lines up
        // with it.
        if (pe && !result.empty() && std::abs(pe->x - result.back().x) <= kTol
            && std::abs(pe->y - result.back().y) <= kTol) {
            result.pop_back();
            if (!result.empty()) {
                if (std::abs(result.back().x - pe->x) < kTol) {
                    result.back().x = pe->x;
                }
                if (std::abs(result.back().y - pe->y) < kTol) {
                    result.back().y = pe->y;
                }
            }
        }
        return result;
    }

    /// Where a right-angled line leaves a floating end towards `next`, as draw.io's orthogonal
    /// perimeters put it: straight above, below or beside `next` when the box spans it, else
    /// towards its centre. On the box's edge; clip_to_outlines carries it on to a round outline.
    Point orthogonal_end(const Box& b, Point next)
    {
        const Point c = b.center();
        if (b.spans_x(next.x) && !b.spans_y(next.y)) {
            return { next.x, next.y < c.y ? b.y : b.y + b.height };
        }
        if (b.spans_y(next.y) && !b.spans_x(next.x)) {
            return { next.x < c.x ? b.x : b.x + b.width, next.y };
        }
        return b.boundary_point(next);
    }

    /// Where a `perpendicular` line leaves a box: the middle of a side, and the way out of it.
    struct SideExit {
        Point at;
        Point out; ///< a unit vector square to the side, away from the box

        /// The end of the stub that leaves the side at `at`, kPerpendicularStub out.
        [[nodiscard]] Point stub_tip() const;
    };

    /// The middle of the side of `b` (turned `degrees` about its centre) that a line from its
    /// centre towards `toward` crosses: the side the line would leave through, at its middle.
    SideExit side_towards(const Box& b, Point toward, double degrees)
    {
        const Point c = b.center();
        const Point local = toward.rotated(c, -degrees);
        const double dx = local.x - c.x, dy = local.y - c.y;
        SideExit out;
        // The line crosses the top or the bottom when it is steeper than the box's diagonal.
        if (std::fabs(dy) * b.width > std::fabs(dx) * b.height) {
            out = dy < 0 ? SideExit { { c.x, b.y }, { 0, -1 } }
                         : SideExit { { c.x, b.y + b.height }, { 0, 1 } };
        } else {
            out = dx < 0 ? SideExit { { b.x, c.y }, { -1, 0 } }
                         : SideExit { { b.x + b.width, c.y }, { 1, 0 } };
        }
        return { out.at.rotated(c, degrees), out.out.rotated({ 0, 0 }, degrees) };
    }

    /// A fixed end (`from` or `to`, a point on `b` turned `degrees`) leaves square to its nearest
    /// side.
    SideExit side_at(const Box& b, Point at, double degrees)
    {
        const Point c = b.center();
        const Point local = at.rotated(c, -degrees);
        return { at, outward(nearest_side(b, local)).rotated({ 0, 0 }, degrees) };
    }

    Point SideExit::stub_tip() const { return dd::stub_tip(at, out); }

} // namespace

/// A `perpendicular` line from `s` to `t` (turned `ts` and `tt`): a stub square out of each end's
/// side and one straight segment between them, through `via`. `p0` and `pe` are fixed ends.
std::vector<Point> perpendicular_route(const Box& s, double ts, const Box& t, double tt,
    std::optional<Point> p0, std::optional<Point> pe, const std::vector<Point>& via)
{
    const SideExit a
        = p0 ? side_at(s, *p0, ts) : side_towards(s, via.empty() ? t.center() : via.front(), ts);
    const SideExit b
        = pe ? side_at(t, *pe, tt) : side_towards(t, via.empty() ? s.center() : via.back(), tt);
    std::vector<Point> points;
    points.reserve(via.size() + 4);
    points.push_back(a.at);
    points.push_back(a.stub_tip());
    points.insert(points.end(), via.begin(), via.end());
    points.push_back(b.stub_tip());
    points.push_back(b.at);
    return points;
}

namespace {

    /// How far `box` is from the straight line from `a` to `b`: 0 when the line meets it.
    double distance_to_line(const Box& box, Point a, Point b)
    {
        const double right = box.x + box.width, bottom = box.y + box.height;
        const std::array<Point, 4> corners { { { box.x, box.y }, { right, box.y },
            { right, bottom }, { box.x, bottom } } };
        bool left_of = false, right_of = false;
        double nearest = kInf;
        for (const Point& c : corners) {
            const double side = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
            left_of = left_of || side <= 0;
            right_of = right_of || side >= 0;
            nearest = std::min(nearest, c.distance_to_segment(a, b));
        }
        if (left_of && right_of && std::min(a.x, b.x) <= right && std::max(a.x, b.x) >= box.x
            && std::min(a.y, b.y) <= bottom && std::max(a.y, b.y) >= box.y) {
            return 0;
        }
        // Between two shapes apart, the nearest point of one is a corner of it.
        for (const Point& p : { a, b }) {
            const double dx = std::max({ box.x - p.x, 0.0, p.x - right }),
                         dy = std::max({ box.y - p.y, 0.0, p.y - bottom });
            nearest = std::min(nearest, std::hypot(dx, dy));
        }
        return nearest; // kInf, never NaN, for a box too large to measure
    }

    /// Leaves the `count` boxes nearest to the straight line from `a` to `b`, in their order.
    void keep_nearest(std::vector<Box>& boxes, Point a, Point b, std::size_t count)
    {
        if (boxes.size() <= count) {
            return;
        }
        std::vector<std::pair<double, std::size_t>> by_distance;
        by_distance.reserve(boxes.size());
        for (std::size_t i = 0; i < boxes.size(); ++i) {
            by_distance.emplace_back(distance_to_line(boxes[i], a, b), i);
        }
        const auto cut = by_distance.begin() + static_cast<std::ptrdiff_t>(count);
        std::ranges::nth_element(by_distance, cut);
        by_distance.erase(cut, by_distance.end());
        std::ranges::sort(by_distance, { }, &std::pair<double, std::size_t>::second);
        std::vector<Box> kept;
        kept.reserve(count);
        for (const auto& [_, i] : by_distance) {
            kept.push_back(boxes[i]);
        }
        boxes = std::move(kept);
    }

} // namespace

void route_fixed_lines(Geometry& g, const LayoutGraph& graph, const std::vector<LayoutHint>& hints,
    const std::vector<std::string>& leaves, std::size_t nearest)
{
    const auto& nodes = g.nodes;
    auto turn = [&](const std::string& id) {
        const double* degrees = g.rotations.find(id);
        return degrees ? *degrees : 0.0;
    };
    std::map<std::string, const RouteHint*, std::less<>> routes;
    for (const auto& h : hints) {
        if (const auto* r = std::get_if<RouteHint>(&h)) {
            routes[r->relationship] = r;
        }
    }
    // As drawn, once for all the lines they may be in the way of.
    std::vector<Box> leaf_boxes;
    leaf_boxes.reserve(leaves.size());
    for (const auto& id : leaves) {
        leaf_boxes.push_back(nodes.find(id)->rotated(turn(id)));
    }
    for (const auto& e : graph.edges) {
        const Box* s = nodes.find(e.source);
        const Box* t = nodes.find(e.target);
        if (!s || !t) {
            continue;
        }
        // A line on a loop's limit is routed round the loop, however the view routes its lines.
        const bool on_limit = is_loop_port(e.source_port) || is_loop_port(e.target_port);
        auto route_it = routes.find(e.id);
        const RouteHint* route = route_it == routes.end() ? nullptr : route_it->second;
        std::vector<Point> via;
        if (route) {
            for (const auto& p : route->points) {
                via.push_back({ p.x, p.y });
            }
        }
        std::vector<Point> points;
        // A right-angled line meets a side it is fixed to square to it, at either end.
        auto square_ends = [&](std::vector<Point>& line) {
            if (route && route->entry) {
                square_to_port(line, *route->entry);
            }
            if (route && route->exit) {
                std::ranges::reverse(line);
                square_to_port(line, *route->exit);
                std::ranges::reverse(line);
            }
        };
        // A `perpendicular` line: a stub square out of each end's side, straight between them.
        if (e.routing == EdgeRouting::Perpendicular && !on_limit && e.source != e.target) {
            const double ts = turn(e.source), tt = turn(e.target);
            std::optional<Point> p0, pe;
            if (route && route->exit) {
                p0 = s->at(*route->exit).rotated(s->center(), ts);
            }
            if (route && route->entry) {
                pe = t->at(*route->entry).rotated(t->center(), tt);
            }
            EdgeRoute r;
            r.points = perpendicular_route(*s, ts, *t, tt, p0, pe, via);
            r.stubs = true;
            if (e.label) {
                r.label = e.label_anchor ? label_at(r.points, *e.label, *e.label_anchor)
                                         : label_on_route(r.points, *e.label);
            }
            g.edges.set(e.id, std::move(r));
            continue;
        }
        // An imported right-angled line with no waypoints into a side, bent halfway as draw.io
        // bends it when its boxes face each other.
        auto facing_line = e.routing == EdgeRouting::Orthogonal && e.drawio_bends && via.empty()
                && route && route->entry && turn(e.source) == 0 && turn(e.target) == 0
            ? facing_route(*s, *t, *route->entry, route->exit)
            : std::nullopt;
        // An end fixed on an unturned box: a right-angled line without bends goes round the boxes
        // from there, as from a port. An imported one is bent as draw.io bends it.
        const std::optional<Point> exit = route ? route->exit : std::nullopt;
        const std::optional<Point> entry = route ? route->entry : std::nullopt;
        const bool goes_round = (!exit && !entry)
            || (!e.drawio_bends && e.source != e.target
                && (!exit || goes_round_from(*s, turn(e.source), *exit, *t))
                && (!entry || goes_round_from(*t, turn(e.target), *entry, *s)));
        if ((e.routing == EdgeRouting::Orthogonal || on_limit) && via.empty() && goes_round) {
            const Box sb = s->rotated(turn(e.source)), tb = t->rotated(turn(e.target));
            std::vector<Box> obstacles;
            for (std::size_t i = 0; i < leaves.size(); ++i) {
                if (leaves[i] == e.source || leaves[i] == e.target) {
                    continue;
                }
                const Box& o = leaf_boxes[i];
                // A group round an end, or a member inside a group at an end, is not in the way.
                if (sb.within(o) || tb.within(o) || o.within(sb) || o.within(tb)) {
                    continue;
                }
                obstacles.push_back(o);
            }
            keep_nearest(obstacles, sb.center(), tb.center(), nearest);
            // The box of a fixed end is in the line's way like any other, unless it holds the
            // other end's.
            if (exit && !tb.within(sb)) {
                obstacles.push_back(sb);
            }
            if (entry && !sb.within(tb)) {
                obstacles.push_back(tb);
            }
            Box from = sb, to = tb;
            std::optional<PortSide> from_side, to_side;
            if (exit) {
                const WayOut out = way_out(*s, *exit, entry ? t->at(*entry) : tb.center());
                from = { out.at.x, out.at.y, 0, 0 };
                from_side = out.side;
            }
            if (entry) {
                const WayOut in = way_out(*t, *entry, exit ? s->at(*exit) : sb.center());
                to = { in.at.x, in.at.y, 0, 0 };
                to_side = in.side;
            }
            points = route_line(e, from, to, obstacles, from_side, to_side);
            if (exit || entry) {
                const auto start = exit ? std::optional(s->at(*exit)) : std::nullopt;
                const auto end = entry ? std::optional(t->at(*entry)) : std::nullopt;
                if (has_room(points, sb, tb)) {
                    reach_ends(points, start, end);
                } else if (on_limit) { // the other end stays on the limit, where the route has it
                    points = direct_line(
                        start.value_or(points.front()), end.value_or(points.back()), sb, tb);
                } else {
                    points = direct_line(
                        start.value_or(s->boundary_point(t->center(), turn(e.source))),
                        end.value_or(t->boundary_point(s->center(), turn(e.target))), sb, tb);
                }
            }
        } else if (facing_line) {
            // An imported right-angled line with no waypoints, between two boxes that face each
            // other.
            points = std::move(*facing_line);
        } else if (e.routing == EdgeRouting::Orthogonal && e.drawio_bends && !via.empty()
            && turn(e.source) == 0 && turn(e.target) == 0) {
            // An imported line at right angles through waypoints, bent as draw.io bends it. Other
            // lines pass through each of theirs (docs/guide/fixed-views.md), as the canvas writes
            // them.
            std::optional<Point> p0, pe;
            if (route && route->exit) {
                p0 = s->at(*route->exit);
            }
            if (route && route->entry) {
                pe = t->at(*route->entry);
            }
            std::vector<Point> bends = segment_bends(*s, *t, p0, pe, std::move(via));
            points.push_back(p0
                    ? *p0
                    : orthogonal_end(*s, bends.empty() ? (pe ? *pe : t->center()) : bends.front()));
            points.insert(points.end(), bends.begin(), bends.end());
            points.push_back(
                pe ? *pe : orthogonal_end(*t, bends.empty() ? points.front() : bends.back()));
            points = orthogonalize(points);
            square_ends(points);
        } else {
            // On a turned box, `from` and `to` turn with it, and lines meet its turned outline.
            double ts = turn(e.source), tt = turn(e.target);
            Point start = route && route->exit
                ? s->at(*route->exit).rotated(s->center(), ts)
                : s->boundary_point(via.empty() ? t->center() : via.front(), ts);
            Point end = route && route->entry
                ? t->at(*route->entry).rotated(t->center(), tt)
                : t->boundary_point(via.empty() ? s->center() : via.back(), tt);
            points.push_back(start);
            points.insert(points.end(), via.begin(), via.end());
            points.push_back(end);
            if (e.routing == EdgeRouting::Orthogonal) {
                points = orthogonalize(points);
                if (ts == 0 && tt == 0) {
                    square_ends(points);
                }
            }
        }
        if (points.size() == 1) {
            points.push_back(points.front()); // its ends meet in one point: still a line to select
        }
        EdgeRoute r;
        if (e.label) {
            r.label = e.label_anchor ? label_at(points, *e.label, *e.label_anchor)
                                     : label_on_route(points, *e.label);
        }
        r.points = std::move(points);
        g.edges.set(e.id, std::move(r));
    }
}

std::vector<std::string> open_boxes(const LayoutGraph& graph)
{
    std::unordered_set<std::string_view> parents;
    for (const auto& n : graph.nodes) {
        if (n.parent && !n.anchor) {
            parents.insert(*n.parent);
        }
    }
    std::vector<std::string> out;
    for (const auto& n : graph.nodes) {
        if (!parents.contains(n.id) && n.grouping == Grouping::None) {
            out.push_back(n.id);
        }
    }
    return out;
}

namespace {

    /// Where a fixed layout puts the boxes: each container's children from its corner, so a
    /// container is as large as what it holds asks for before it is placed itself. Linear in the
    /// nodes, whatever their parents.
    class FixedBoxes {
    public:
        /// Works out every box. Each container arranges what it holds from its own corner, the
        /// innermost first. Then, from the page in, everything moves to where its container is, and
        /// each adornment goes to its spot on its parent's box.
        FixedBoxes(const LayoutGraph& graph,
            const std::unordered_map<std::string_view, const PinAtHint*>& pins)
            : graph_(graph)
            , index_(graph.nodes)
            , pins_(graph.nodes.size())
            , adornment_(graph.nodes.size())
            , held_(graph.nodes.size() + 1)
            , blocks_(graph.nodes.size() + 1)
            , boxes_(graph.nodes.size())
        {
            for (const auto& [element, pin] : pins) {
                if (const int i = index_.find(element); i >= 0) {
                    pins_[static_cast<std::size_t>(i)] = pin;
                }
            }
            sort_out();
            for (const std::size_t in : order_ | std::views::reverse) {
                if (!is_block(in)) {
                    arrange(in);
                }
            }
            // From the page's corner, outer boxes first.
            for (const std::size_t in : order_) {
                if (in == page() || is_block(in)) {
                    continue;
                }
                const Box& corner = boxes_[in];
                for (const auto* placed : { &held_[in], &blocks_[in] }) {
                    for (const std::size_t i : *placed) {
                        boxes_[i].x += corner.x;
                        boxes_[i].y += corner.y;
                    }
                }
                for (const int i : inside(in)) {
                    if (adornment_[i]) {
                        const LayoutNode& n = graph.nodes[i];
                        boxes_[i] = anchored_box(*n.anchor, corner, Size { n.width, n.height });
                    }
                }
            }
        }

        /// Whether node `i` is an adornment that keeps to a spot on its parent's box.
        [[nodiscard]] bool is_adornment(std::size_t i) const { return adornment_[i] != 0; }
        /// The box of node `i`, on the page.
        [[nodiscard]] const Box& box(std::size_t i) const { return boxes_[i]; }

    private:
        /// Stands for the page among the containers.
        [[nodiscard]] std::size_t page() const { return graph_.nodes.size(); }
        /// Whether `i` is a `group` block, which takes its box from its members; the page is none.
        [[nodiscard]] bool is_block(std::size_t i) const
        {
            return i != page() && graph_.nodes[i].block;
        }

        /// What contains `i`: a node, or the page.
        [[nodiscard]] std::size_t parent(std::size_t i) const
        {
            const int up = index_.parent(static_cast<int>(i));
            return up < 0 ? page() : static_cast<std::size_t>(up);
        }
        /// What is in the node `i`, or on the page.
        [[nodiscard]] const std::vector<int>& inside(std::size_t i) const
        {
            return index_.children(i == page() ? -1 : static_cast<int>(i));
        }

        /// Works out what is placed in what.
        void sort_out()
        {
            order_.reserve(page() + 1);
            order_.push_back(page());
            for (std::size_t at = 0; at < order_.size(); ++at) {
                const std::vector<int>& in = inside(order_[at]);
                order_.insert(order_.end(), in.begin(), in.end());
            }
            // A node is placed in the container past the `group` blocks round it, which take their
            // boxes from their members.
            std::vector<std::size_t> container(page());
            for (const std::size_t i : order_ | std::views::drop(1)) {
                const std::size_t up = parent(i);
                container[i] = is_block(up) ? container[up] : up;
                if (is_block(i)) {
                    blocks_[container[i]].push_back(i);
                }
            }
            for (std::size_t i = 0; i < page(); ++i) {
                adornment_[i]
                    = graph_.nodes[i].anchor && parent(i) != page() && !is_block(parent(i)) ? 1 : 0;
                if (!is_block(i) && !adornment_[i]) {
                    held_[container[i]].push_back(i);
                }
            }
        }

        /// Places what is in `in` from its corner, once the size of each is known, and sizes `in`.
        void arrange(std::size_t in)
        {
            const bool on_page = in == page();
            const std::vector<std::size_t>&held = held_[in], &blocks = blocks_[in];
            const ContainerPadding pad
                = on_page ? ContainerPadding { } : container_padding(graph_.nodes[in]);
            // What has no pin goes in a row under everything that is pinned.
            double bottom = on_page ? 0 : -kInf;
            Point room;
            for (const std::size_t i : held) {
                if (const PinAtHint* pin = pins_[i]) {
                    boxes_[i].x = pin->x;
                    boxes_[i].y = pin->y;
                    bottom = std::max(bottom, boxes_[i].y + boxes_[i].height);
                } else if (!on_page) {
                    const Point& around = graph_.nodes[i].room;
                    room = { std::max(room.x, around.x), std::max(room.y, around.y) };
                }
            }
            double cursor = on_page ? 0 : pad.left + room.x;
            const double row = on_page ? bottom + kGap : std::max(pad.top + room.y, bottom + kGap);
            for (const std::size_t i : held) {
                if (!pins_[i]) {
                    boxes_[i].x = cursor;
                    boxes_[i].y = row;
                    cursor += boxes_[i].width + kGap;
                }
            }
            wrap_blocks(in);
            if (on_page) {
                return;
            }
            const LayoutNode& node = graph_.nodes[in];
            Size size { node.width, node.height };
            if (!held.empty() && !adornment_[in]) {
                Size inside { pad.left, pad.top };
                for (const auto* boxes : { &held, &blocks }) {
                    for (const std::size_t i : *boxes) {
                        inside.width = std::max(inside.width, boxes_[i].x + boxes_[i].width);
                        inside.height = std::max(inside.height, boxes_[i].y + boxes_[i].height);
                    }
                }
                size = container_size(
                    node, { inside.width + pad.right, inside.height + pad.bottom });
            }
            // An adornment's pin does not place it, nor size it.
            const PinAtHint* pin = adornment_[in] ? nullptr : pins_[in];
            if (pin && node.sized) {
                size = { node.width, node.height }; // even one smaller than what it holds
            }
            boxes_[in].width = pin && pin->width ? *pin->width : size.width;
            boxes_[in].height = pin && pin->height ? *pin->height : size.height;
        }

        /// The `group` blocks in `in` round their members, innermost first.
        void wrap_blocks(std::size_t in)
        {
            for (const std::size_t b : blocks_[in] | std::views::reverse) {
                double x0 = kInf, y0 = kInf, x1 = -kInf, y1 = -kInf;
                for (const int i : inside(b)) {
                    const Box& box = boxes_[i];
                    x0 = std::min(x0, box.x);
                    y0 = std::min(y0, box.y);
                    x1 = std::max(x1, box.x + box.width);
                    y1 = std::max(y1, box.y + box.height);
                }
                if (x0 == kInf) {
                    continue; // nothing in it is in the view
                }
                const ContainerPadding pad = container_padding(graph_.nodes[b]);
                const Size size = container_size(graph_.nodes[b],
                    { x1 - x0 + pad.left + pad.right, y1 - y0 + pad.top + pad.bottom });
                boxes_[b] = { x0 - pad.left, y0 - pad.top, size.width, size.height };
            }
        }

        const LayoutGraph& graph_;
        const NodeIndex index_;
        std::vector<const PinAtHint*> pins_;
        std::vector<char> adornment_; ///< on a spot of its parent's box
        /// In each container, and last the page: the nodes placed from its corner, in their order,
        /// and its blocks, outer ones first.
        std::vector<std::vector<std::size_t>> held_, blocks_;
        std::vector<std::size_t> order_; ///< the page and every node, each before those in it
        std::vector<Box> boxes_;
    };

} // namespace

Geometry fixed_layout(const LayoutGraph& graph, const std::vector<LayoutHint>& hints)
{
    std::unordered_map<std::string_view, const PinAtHint*> pins;
    for (const auto& h : hints) {
        if (const auto* p = std::get_if<PinAtHint>(&h)) {
            pins[p->element] = p; // the last one wins
        }
    }
    Geometry g;
    auto& nodes = g.nodes;
    const FixedBoxes placed(graph, pins);
    // Adornments last.
    for (const bool adornments : { false, true }) {
        for (std::size_t i = 0; i < graph.nodes.size(); ++i) {
            if (placed.is_adornment(i) == adornments) {
                nodes.set(graph.nodes[i].id, placed.box(i));
            }
        }
    }

    const auto rotations = view_rotations(graph, hints);
    auto turn = [&](const std::string& id) {
        auto it = rotations.find(id);
        return it == rotations.end() ? 0.0 : it->second;
    };
    for (const auto& [id, degrees] : rotations) {
        g.rotations.set(id, degrees);
    }

    route_fixed_lines(g, graph, hints, open_boxes(graph));

    double width = 0, height = 0;
    for (const auto& id : nodes.keys()) {
        Box b = nodes.find(id)->rotated(turn(id));
        width = std::max(width, b.x + b.width);
        height = std::max(height, b.y + b.height);
    }
    for (const auto& r : g.edges) {
        for (const auto& p : r.points) {
            width = std::max(width, p.x);
            height = std::max(height, p.y);
        }
    }
    g.width = width;
    g.height = height;
    const FlowDirections flow(graph, hints);
    for (const auto& h : hints) {
        if (std::holds_alternative<RouteHint>(h) || std::holds_alternative<PinAtHint>(h)) {
            continue;
        }
        if (!hint_satisfied(h, nodes, flow, graph.pin_frames)) {
            g.ignored_hints.push_back(h);
        }
    }
    return g;
}

} // namespace dd
