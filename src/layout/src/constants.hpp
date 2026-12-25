#pragma once

// Constants the layout engines share.

#include <limits>

namespace dd {

inline constexpr double kInf = std::numeric_limits<double>::infinity();
/// The padding of the diagram's root around what it holds.
inline constexpr double kRootPadding = 12;
/// What a bend costs an orthogonal route, in pixels of length.
inline constexpr double kBendCost = 40;

} // namespace dd
