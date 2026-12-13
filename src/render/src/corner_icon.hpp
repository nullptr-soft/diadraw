// A container's icon in its frame's top left corner, drawn from its kind's drawing: AWS's groups
// (a Region's flag), and a service or product with children (a VPC). Private to the render module.

#pragma once

#include <string>

#include "diadraw/layout/types.hpp"
#include "diadraw/render/svg.hpp"

namespace dd {

/// The side of the square a container's corner icon is drawn in.
inline constexpr double kCornerIconSize = 24;

/// `art` (a kind's drawing, as draw_kind made it: a body in its view box) scaled into the
/// kCornerIconSize square whose top left corner is `at`, keeping its proportions. Empty when `art`
/// has no body or no view box.
[[nodiscard]] std::string corner_icon(const ShapeArt& art, Point at);

}  // namespace dd
