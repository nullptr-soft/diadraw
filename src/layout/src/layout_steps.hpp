#pragma once

// What the sources of the layout module share with each other and with the entry point in
// layout.cpp, beyond the public layout.hpp. Private to the module.

#include <algorithm>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/layout/layout.hpp"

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
    void place_ports() { dd::place_ports(g, graph, view.view.hints); }
    void place_sets(); // sets.cpp
    void turn_lines_back(); // sets.cpp
    void place_fixed_connectors(const std::vector<LayoutNode>& connectors,
        const std::vector<LayoutEdge>& stubs); // line_routes.cpp
    void separate_parallel_lines() { dd::separate_parallel_lines(g, graph, outlined_elements()); }
    void clip_to_outlines() { dd::clip_to_outlines(g, graph, view, measure); }
    void route_lines_on_lines(); // line_routes.cpp
    void route_by_edge_style(); // line_routes.cpp
    /// Moves the label of each line with a `labelAt start`, `middle` or `end` there, after every
    /// other step has routed the line.
    void place_label_spots(); // line_routes.cpp
    [[nodiscard]] std::set<std::string, std::less<>> outlined_elements() const; // outlines.cpp
};

} // namespace dd
