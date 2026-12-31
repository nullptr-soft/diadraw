#pragma once

// What the sources of the layout module share with each other and with the entry point in
// layout.cpp, beyond the public layout.hpp. Private to the module.

#include <algorithm>
#include <functional>
#include <limits>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/layout/layout.hpp"
#include "diadraw/layout/node_index.hpp"

#include "constants.hpp"

namespace dd {

/// Math.max(...values) / Math.min(...values) over a possibly empty list.
template <class It, class F> double max_of(It first, It last, F f, double start = -kInf)
{
    double m = start;
    for (; first != last; ++first) {
        m = std::max(m, f(*first));
    }
    return m;
}
/// The least `f` of a range, starting from `start`: that when nothing in the range is less.
template <class It, class F> double min_of(It first, It last, F f, double start = kInf)
{
    double m = start;
    for (; first != last; ++first) {
        m = std::min(m, f(*first));
    }
    return m;
}

/// The id of a category set's stem in the layout graph, never a relationship's: theirs are
/// names or have an arrow (`a->b`).
inline constexpr std::string_view kStemPrefix = "stem:";

/// How far a routed line keeps off the boxes it passes, and what keeps off it.
inline constexpr double kRouteMargin = 16;

/// How far two coordinates may differ and still count as level or in place: a box that misses a
/// hint's placement by this much keeps it.
inline constexpr double kLayoutTolerance = 1;

/// The direction out of a side of a box.
[[nodiscard]] constexpr Point outward(PortSide side)
{
    switch (side) {
    case PortSide::North:
        return { 0, -1 };
    case PortSide::South:
        return { 0, 1 };
    case PortSide::West:
        return { -1, 0 };
    case PortSide::East:
        return { 1, 0 };
    }
    return { 1, 0 };
}

/// The line from a box to itself: a loop out of its right side and back in.
[[nodiscard]] inline std::vector<Point> self_loop(const Box& b)
{
    const double x = b.x + b.width, q = b.height / 4, cy = b.y + b.height / 2;
    return { { x, cy - q }, { x + 20, cy - q }, { x + 20, cy + q }, { x, cy + q } };
}

/// The side of `node` its port `port` is on; nothing for no port, or one the node does not have.
[[nodiscard]] inline std::optional<PortSide> side_of_port(
    const LayoutNode& node, const std::optional<std::string>& port)
{
    if (port) {
        for (const auto& p : node.ports) {
            if (p.id == *port) {
                return p.side;
            }
        }
    }
    return std::nullopt;
}

/// The boxes in `g` of the nodes of `graph` that nothing is in, which lines and labels keep off
/// (defined in line_routes.cpp).
[[nodiscard]] std::vector<Box> leaf_boxes(const Geometry& g, const LayoutGraph& graph);

/// The tip of a `perpendicular` line's stub that leaves `at` along the unit vector `out`.
[[nodiscard]] constexpr Point stub_tip(Point at, Point out)
{
    return { at.x + out.x * kPerpendicularStub, at.y + out.y * kPerpendicularStub };
}

/// Whether the layout `algorithm` draws lines on one track side by side
/// (separate_parallel_lines): every one but a tree, whose lines share stems, and a sequence.
[[nodiscard]] inline bool spreads_parallel_lines(std::string_view algorithm)
{
    return algorithm != "tree" && algorithm != "sequence";
}

/// What a route costs: its length, and kBendCost for each bend (defined in route.cpp).
[[nodiscard]] double path_cost(const std::vector<Point>& p);
/// A `perpendicular` line from `s` to `t` (defined in fixed.cpp).
[[nodiscard]] std::vector<Point> perpendicular_route(const Box& s, double ts, const Box& t,
    double tt, std::optional<Point> p0, std::optional<Point> pe, const std::vector<Point>& via);

/// Where a right-angled line that goes round the boxes leaves its box from an end fixed on it.
struct WayOut {
    PortSide side;
    Point at; ///< on that side: the end itself, or straight out from it
};
/// Whether a right-angled line without bend points goes round the boxes from an end fixed at `port`
/// (0..1 of the box) of `box`, `turn` degrees turned: not from a turned box, a place beside the
/// box, nor from inside a box that holds the `other` end, as the way there is inside too (defined
/// in fixed.cpp).
[[nodiscard]] bool goes_round_from(const Box& box, double turn, Point port, const Box& other);
/// The way out of `box` for that end: by its side, or from a corner or a place inside (a diamond's
/// slope) straight across or straight up or down to the nearer side, whichever leads more towards
/// the line's other end, or less away from it (defined in fixed.cpp).
[[nodiscard]] WayOut way_out(const Box& box, Point port, Point other);
/// Whether a route between the ways out of `source` and `target` had room: no bend lies in or on
/// either box and it runs through neither, but for a box that holds the other. Boxes that touch, or
/// are less than half of kRouteMargin apart, leave none between them (defined in fixed.cpp).
[[nodiscard]] bool has_room(const std::vector<Point>& route, const Box& source, const Box& target);
/// The line drawn where there is no room for a route: straight, or with one corner, the one that
/// keeps it out of both boxes if there is one (defined in fixed.cpp).
[[nodiscard]] std::vector<Point> direct_line(
    Point start, Point end, const Box& source, const Box& target);
/// Takes a route between two ways out on to the fixed ends themselves, where they are not on the
/// sides the route leaves by (defined in fixed.cpp).
void reach_ends(std::vector<Point>& points, std::optional<Point> first, std::optional<Point> last);
/// Routes each line of `graph` between the boxes of `g`, turned as `g.rotations` says, along its
/// `route` hint or as a fixed layout draws it: right-angled ones round `leaves`, the boxes with
/// nothing in them, or for each line the `nearest` of them (defined in fixed.cpp).
void route_fixed_lines(Geometry& g, const LayoutGraph& graph, const std::vector<LayoutHint>& hints,
    const std::vector<std::string>& leaves,
    std::size_t nearest = std::numeric_limits<std::size_t>::max());

/// The elements a view turns that have others drawn in them or on their edge (children, rows,
/// ports), each with its turn in (-180, 180]; none in a sequence view (defined in turned.cpp).
[[nodiscard]] std::vector<std::pair<ElementId, double>> turned_wholes(
    const ResolvedView& view, const Measure& measure);
/// Lays out a view that turns the elements `turned` (turned_wholes). Each is laid out upright with
/// what is in it by `upright`, innermost first, and is one turned box in the layout around it; what
/// is in it is then turned into place with it, and the lines from there to the outside are routed
/// again. `upright` takes a part of the view and what that part was in `previous`, the view's
/// previous layout, if any (defined in turned.cpp).
[[nodiscard]] Geometry layout_turned(const ResolvedView& view, const Measure& measure,
    const std::vector<std::pair<ElementId, double>>& turned, const Geometry* previous,
    const std::function<Geometry(const ResolvedView&, const Geometry*)>& upright);

/// The steps layout_nodes runs after an engine has placed the nodes, each on the geometry `g` of
/// the view's graph `graph`, which it finishes in place. The public steps (place_ports,
/// separate_parallel_lines, clip_to_outlines) are called here with what they take of these; their
/// members hide the free functions, so a member calls those as `dd::…`. Steps that others call
/// with other arguments (the engines' place_groups, the editor's place_decorations) stay free.
struct LayoutFinish {
    Geometry& g;
    const LayoutGraph& graph;
    const ResolvedView& view;
    const Measure& measure;

    void place_rows(); // rows.cpp
    /// Puts the ports across the edges of their nodes, and ends the lines at them.
    void place_ports() { dd::place_ports(g, graph, view.view.hints); }
    void place_sets(); // sets.cpp
    void turn_lines_back(); // sets.cpp
    void place_fixed_connectors(const std::vector<LayoutNode>& connectors,
        const std::vector<LayoutEdge>& stubs); // line_routes.cpp
    /// Spreads lines that run on one track across it, so that they show side by side.
    void separate_parallel_lines() { dd::separate_parallel_lines(g, graph, outlined_elements()); }
    /// Ends the lines at the outlines the shapes are drawn with, rather than at their boxes.
    void clip_to_outlines() { dd::clip_to_outlines(g, graph, view, measure); }
    void route_lines_on_lines(); // line_routes.cpp
    void route_by_edge_style(); // line_routes.cpp
    /// Moves the label of each line with a `labelAt start`, `middle` or `end` there, after every
    /// other step has routed the line.
    void place_label_spots(); // line_routes.cpp
    [[nodiscard]] std::set<std::string, std::less<>> outlined_elements() const; // outlines.cpp
};

} // namespace dd
