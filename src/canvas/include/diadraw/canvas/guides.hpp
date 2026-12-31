#pragma once

// Alignment guides for a drag on the canvas: while a box is dragged, its left, centre and right
// line up with those of the other boxes drawn, and its top, middle and bottom with theirs. A drag
// that comes within a few pixels of one snaps onto it, and the lines it then shares are drawn as
// guides. The web app's canvas reaches it through the WebAssembly module; it only finds the lines
// and the snap, it draws nothing.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "diadraw/layout/types.hpp"

namespace dd::canvas {

/// A guide line, in diagram units: with `vertical`, the line x = `at` from y = `from` to `to`;
/// otherwise the line y = `at` from x = `from` to `to`. `marks` are where the boxes it lines up
/// meet it: both ends of an edge that lies on it, or the middle of a box whose centre does.
struct Guide {
    bool vertical = false;
    double at = 0;
    double from = 0;
    double to = 0;
    std::vector<Point> marks;

    bool operator==(const Guide&) const = default;
};

/// How a dragged box lines up: the shift onto the nearest line on each axis, if one is near
/// enough, and the guides the shifted box then shares with the others.
struct GuideSnap {
    std::optional<double> dx;
    std::optional<double> dy;
    std::vector<Guide> guides;

    bool operator==(const GuideSnap&) const = default;
};

/// The lines that a dragged box can line up with: the left, centre and right, and the top,
/// middle and bottom, of each target box, sorted once (when a drag starts) so that each move
/// looks them up in logarithmic time.
class GuideIndex {
public:
    GuideIndex() = default;
    /// Sorts the lines of the boxes. A box that is not finite is left out.
    explicit GuideIndex(std::span<const Box> targets);

    /// Where `moving` snaps within `tolerance` (diagram units, at least 0) on each axis on its own:
    /// on each axis the pair of lines nearest each other wins (an edge over a centre at the same
    /// distance, then the first target). The guides are every line the shifted box shares with a
    /// target, on an axis it snapped on (see `guides`). Nothing on an axis with no line near
    /// enough, nor for a box or tolerance that is not finite. Each call costs O(log n + k), k the
    /// target lines within reach and on the shared lines.
    [[nodiscard]] GuideSnap snap(const Box& moving, double tolerance) const;

    /// `snap` without its guides, for a caller that moves the box again before drawing them (see
    /// `guides`), so they are gathered once.
    [[nodiscard]] GuideSnap shift(const Box& moving, double tolerance) const;

    /// The lines `placed` shares with the targets: its left, centre and right with theirs when
    /// `vertical`, its top, middle and bottom when `horizontal`. A caller that moves the box again
    /// after `snap` (onto the grid on the axis it did not snap on) asks for them where it ends up.
    [[nodiscard]] std::vector<Guide> guides(
        const Box& placed, bool vertical, bool horizontal) const;

    /// Whether it has no targets (for tests).
    [[nodiscard]] bool empty() const { return boxes_.empty(); }

private:
    /// One line of a target: where it is, the box, and which of its three lines (0 the left or
    /// top edge, 1 the centre, 2 the right or bottom edge).
    struct Stop {
        double at;
        std::uint32_t box;
        std::uint8_t kind;
    };

    /// The nearest shift that puts one of `moving`'s three lines on one in `stops`, within
    /// `tolerance`.
    [[nodiscard]] static std::optional<double> nearest(
        const std::vector<Stop>& stops, const std::array<double, 3>& moving, double tolerance);
    /// The guides `moving` (already shifted) shares with the stops on one axis.
    void collect(const std::vector<Stop>& stops, const Box& moving, bool vertical,
        std::vector<Guide>& out) const;

    std::vector<Box> boxes_;
    std::vector<Stop> xs_;
    std::vector<Stop> ys_;
};

} // namespace dd::canvas
