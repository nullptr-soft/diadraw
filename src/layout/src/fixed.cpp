// Port of packages/layout/src/fixed.ts: the fixed layout of pinned nodes, turned nodes and their
// boundaries, and lines by edge style.
// Arithmetic follows the TypeScript expression by expression, so results match to the last bit.

#include "diadraw/layout/layout.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "constants.hpp"
#include "layout_steps.hpp"

namespace dd {

std::map<std::string, double, std::less<>> view_rotations(
    const LayoutGraph& graph, const std::vector<LayoutHint>& hints)
{
    std::set<std::string, std::less<>> parents;
    for (const auto& n : graph.nodes) {
        if (n.parent) {
            parents.insert(*n.parent);
        }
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
            if (parents.count(turn->element)) {
                continue;
            }
            if (d == 0) {
                out.erase(turn->element);
            } else {
                out[turn->element] = d;
            }
        }
    }
    for (auto it = out.begin(); it != out.end();) {
        bool known = std::any_of(graph.nodes.begin(), graph.nodes.end(),
            [&](const LayoutNode& n) { return n.id == it->first; });
        it = known ? std::next(it) : out.erase(it);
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

Geometry fixed_layout(const LayoutGraph& graph, const std::vector<LayoutHint>& hints)
{
    std::map<std::string, const PinAtHint*, std::less<>> pins;
    std::map<std::string, const RouteHint*, std::less<>> routes;
    for (const auto& h : hints) {
        if (const auto* p = std::get_if<PinAtHint>(&h)) {
            pins[p->element] = p;
        } else if (const auto* r = std::get_if<RouteHint>(&h)) {
            routes[r->relationship] = r;
        }
    }
    // Parents in the order their first child appears, as a JavaScript Map keeps them.
    std::vector<std::pair<std::string, std::vector<std::string>>> children;
    auto children_of = [&](std::string_view id) -> std::vector<std::string>* {
        for (auto& [k, v] : children) {
            if (k == id) {
                return &v;
            }
        }
        return nullptr;
    };
    // Adornments are placed on their parents last; they neither make a container nor size one.
    std::unordered_map<std::string_view, const LayoutNode*> node_of;
    std::unordered_map<std::string_view, ContainerPadding>
        pads; // where a container's differs from Top's
    for (const auto& n : graph.nodes) {
        node_of.emplace(n.id, &n);
        if (n.header != ContainerHeader::Top || n.tab > 0) {
            pads.emplace(n.id, container_padding(n));
        }
    }
    std::vector<bool> is_adornment(graph.nodes.size());
    for (std::size_t i = 0; i < graph.nodes.size(); ++i) {
        const auto& n = graph.nodes[i];
        is_adornment[i] = n.anchor && n.parent && node_of.count(*n.parent);
    }
    std::unordered_map<std::string_view, const LayoutNode*> adornments;
    for (std::size_t i = 0; i < graph.nodes.size(); ++i) {
        const auto& n = graph.nodes[i];
        if (is_adornment[i]) {
            adornments.emplace(n.id, &n);
            continue;
        }
        if (!n.parent) {
            continue;
        }
        if (auto* kids = children_of(*n.parent)) {
            kids->push_back(n.id);
        } else {
            children.push_back({ *n.parent, { n.id } });
        }
    }

    Geometry g;
    auto& nodes = g.nodes;
    for (std::size_t i = 0; i < graph.nodes.size(); ++i) {
        const auto& n = graph.nodes[i];
        if (is_adornment[i]) {
            continue;
        }
        auto pin = pins.find(n.id);
        if (pin != pins.end()) {
            nodes.set(n.id,
                Box { pin->second->x, pin->second->y, pin->second->width.value_or(n.width),
                    pin->second->height.value_or(n.height) });
        }
    }
    // Unpinned leaves go in a row under everything that is pinned.
    double bottom
        = max_of(nodes.begin(), nodes.end(), [](const Box& b) { return b.y + b.height; }, 0);
    double cursor = 0;
    for (std::size_t i = 0; i < graph.nodes.size(); ++i) {
        const auto& n = graph.nodes[i];
        if (nodes.contains(n.id) || children_of(n.id) || is_adornment[i]) {
            continue;
        }
        nodes.set(n.id, Box { cursor, bottom + kGap, n.width, n.height });
        cursor += n.width + kGap;
    }
    // Unpinned containers wrap their children, innermost first.
    std::function<int(const std::string&)> depth = [&](const std::string& id) {
        for (const auto& n : graph.nodes) {
            if (n.id == id) {
                return n.parent ? 1 + depth(*n.parent) : 0;
            }
        }
        return 0;
    };
    std::vector<std::string> parents;
    for (const auto& [k, _] : children) {
        parents.push_back(k);
    }
    std::stable_sort(parents.begin(), parents.end(),
        [&](const std::string& a, const std::string& b) { return depth(b) < depth(a); });
    for (const auto& id : parents) {
        if (nodes.contains(id)) {
            continue;
        }
        std::vector<Box> kids;
        for (const auto& k : *children_of(id)) {
            if (const Box* b = nodes.find(k)) {
                kids.push_back(*b);
            }
        }
        if (kids.empty()) {
            continue;
        }
        const auto padded = pads.find(id);
        const ContainerPadding pad
            = padded == pads.end() ? container_padding(ContainerHeader::Top) : padded->second;
        double x0 = min_of(kids.begin(), kids.end(), [](const Box& k) { return k.x; }) - pad.left;
        double y0 = min_of(kids.begin(), kids.end(), [](const Box& k) { return k.y; }) - pad.top;
        double x1 = max_of(kids.begin(), kids.end(), [](const Box& k) { return k.x + k.width; })
            + pad.right;
        double y1 = max_of(kids.begin(), kids.end(), [](const Box& k) { return k.y + k.height; })
            + pad.bottom;
        Size size { x1 - x0, y1 - y0 };
        if (auto node = node_of.find(id); node != node_of.end()) {
            size = container_size(*node->second, size);
        }
        nodes.set(id, Box { x0, y0, size.width, size.height });
    }
    // Adornments on the spot of their parent's box, a carrier before what it carries (an adornment
    // can carry one). Its size is its own (`size`); a `pin … at` does not move it off its parent.
    // In graph order, so the boxes come out in the same order every time.
    auto place = [&](auto& self, const LayoutNode& n) -> void {
        if (!adornments.erase(n.id)) {
            return; // placed already
        }
        if (auto it = adornments.find(*n.parent); it != adornments.end()) {
            self(self, *it->second);
        }
        if (const Box* parent = nodes.find(*n.parent)) {
            nodes.set(n.id, anchored_box(*n.anchor, *parent, Size { n.width, n.height }));
        }
    };
    for (std::size_t i = 0; i < graph.nodes.size(); ++i) {
        if (is_adornment[i]) {
            place(place, graph.nodes[i]);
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

    // What a line goes round: a box with nothing in it. A group its members are `in` (a lane) is
    // a region lines cross, as they cross a container's outline to reach what it holds.
    std::vector<std::string> leaves;
    for (const auto& n : graph.nodes) {
        if (!children_of(n.id) && n.grouping == Grouping::None) {
            leaves.push_back(n.id);
        }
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
        if ((e.routing == EdgeRouting::Orthogonal || on_limit) && via.empty()
            && !(route && route->exit) && !(route && route->entry)) {
            const Box sb = s->rotated(turn(e.source)), tb = t->rotated(turn(e.target));
            std::vector<Box> obstacles;
            for (const auto& id : leaves) {
                if (id == e.source || id == e.target) {
                    continue;
                }
                const Box o = nodes.find(id)->rotated(turn(id));
                // A group round an end, or a member inside a group at an end, is not in the way.
                if (sb.within(o) || tb.within(o) || o.within(sb) || o.within(tb)) {
                    continue;
                }
                obstacles.push_back(o);
            }
            points = route_line(e, sb, tb, obstacles);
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
        EdgeRoute r;
        if (e.label) {
            r.label = e.label_anchor ? label_at(points, *e.label, *e.label_anchor)
                                     : label_on_route(points, *e.label);
        }
        r.points = std::move(points);
        g.edges.set(e.id, std::move(r));
    }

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
    for (const auto& h : hints) {
        if (std::holds_alternative<RouteHint>(h) || std::holds_alternative<PinAtHint>(h)) {
            continue;
        }
        if (!hint_satisfied(h, nodes, graph.options.direction)) {
            g.ignored_hints.push_back(h);
        }
    }
    return g;
}

} // namespace dd
