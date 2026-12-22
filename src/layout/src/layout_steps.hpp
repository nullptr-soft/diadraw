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
template <class It, class F>
double max_of(It first, It last, F f, double start = -kInf) {
  double m = start;
  for (; first != last; ++first) m = std::max(m, f(*first));
  return m;
}
template <class It, class F>
double min_of(It first, It last, F f, double start = kInf) {
  double m = start;
  for (; first != last; ++first) m = std::min(m, f(*first));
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
[[nodiscard]] constexpr Point outward(PortSide side) {
  switch (side) {
    case PortSide::North: return {0, -1};
    case PortSide::South: return {0, 1};
    case PortSide::West: return {-1, 0};
    case PortSide::East: return {1, 0};
  }
  return {1, 0};
}

/// A `perpendicular` line from `s` to `t` (defined in fixed.cpp).
[[nodiscard]] std::vector<Point> perpendicular_route(const Box& s, double ts, const Box& t, double tt,
                                                     std::optional<Point> p0, std::optional<Point> pe,
                                                     const std::vector<Point>& via);

/// The steps layout_nodes runs after an engine has placed the nodes.
void place_sets(Geometry& geometry, const LayoutGraph& graph, const ResolvedView& view);      // sets.cpp
void turn_lines_back(Geometry& geometry, const LayoutGraph& graph);                         // sets.cpp
[[nodiscard]] std::set<std::string, std::less<>> outlined_elements(const ResolvedView& view,
                                                                   const Measure& measure);  // outlines.cpp
void place_rows(Geometry& g, const LayoutGraph& graph, const std::vector<LayoutHint>& hints);  // rows.cpp
void place_fixed_connectors(Geometry& g, const std::vector<LayoutNode>& connectors,
                            const std::vector<LayoutEdge>& stubs, const ResolvedView& view);  // line_routes.cpp
void route_lines_on_lines(Geometry& g, const ResolvedView& view, const Measure& measure);    // line_routes.cpp
void route_by_edge_style(Geometry& g, const LayoutGraph& graph);                             // line_routes.cpp

}  // namespace dd
