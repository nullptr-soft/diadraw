#include "diadraw/canvas/guides.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace dd::canvas {

namespace {

    /// How near two lines are to count as the same one (diagram units): a snapped box's line is its
    /// target's give or take rounding.
    constexpr double kSame = 1e-6;

    bool finite(const Box& b)
    {
        return std::isfinite(b.x) && std::isfinite(b.y) && std::isfinite(b.width)
            && std::isfinite(b.height);
    }

    /// A box's three lines across x (left, centre, right) or across y (top, middle, bottom).
    std::array<double, 3> lines(const Box& b, bool across_x)
    {
        const double start = across_x ? b.x : b.y;
        const double size = across_x ? b.width : b.height;
        return { start, start + size / 2, start + size };
    }

} // namespace

GuideIndex::GuideIndex(std::span<const Box> targets)
{
    boxes_.reserve(targets.size());
    for (const Box& b : targets) {
        if (finite(b)) {
            boxes_.push_back(b);
        }
    }
    xs_.reserve(boxes_.size() * 3);
    ys_.reserve(boxes_.size() * 3);
    for (std::size_t i = 0; i < boxes_.size(); ++i) {
        const auto x = lines(boxes_[i], true);
        const auto y = lines(boxes_[i], false);
        for (std::uint8_t k = 0; k < 3; ++k) {
            xs_.push_back({ x[k], static_cast<std::uint32_t>(i), k });
            ys_.push_back({ y[k], static_cast<std::uint32_t>(i), k });
        }
    }
    // By position, then by target and line, so equal positions keep the targets' order.
    auto by_at = [](const Stop& a, const Stop& b) {
        return a.at != b.at ? a.at < b.at : a.box != b.box ? a.box < b.box : a.kind < b.kind;
    };
    std::sort(xs_.begin(), xs_.end(), by_at);
    std::sort(ys_.begin(), ys_.end(), by_at);
}

std::optional<double> GuideIndex::nearest(
    const std::vector<Stop>& stops, const std::array<double, 3>& moving, double tolerance)
{
    std::optional<double> best;
    double best_distance = std::numeric_limits<double>::infinity();
    bool best_edge = false;
    std::uint32_t best_box = std::numeric_limits<std::uint32_t>::max();
    for (std::uint8_t k = 0; k < 3; ++k) {
        const double m = moving[k];
        auto it = std::lower_bound(stops.begin(), stops.end(), m - tolerance,
            [](const Stop& s, double v) { return s.at < v; });
        for (; it != stops.end() && it->at <= m + tolerance; ++it) {
            const double d = it->at - m;
            const double distance = std::fabs(d);
            // An edge lined up with an edge reads better than a centre with a centre.
            const bool edge = k != 1 && it->kind != 1;
            const bool better = distance < best_distance
                || (distance == best_distance
                    && ((edge && !best_edge) || (edge == best_edge && it->box < best_box)));
            if (better) {
                best = d;
                best_distance = distance;
                best_edge = edge;
                best_box = it->box;
            }
        }
    }
    return best;
}

void GuideIndex::collect(
    const std::vector<Stop>& stops, const Box& moving, bool vertical, std::vector<Guide>& out) const
{
    const auto m = lines(moving, vertical);
    // The other axis: where the box runs along the guide.
    const double along_start = vertical ? moving.y : moving.x;
    const double along_size = vertical ? moving.height : moving.width;
    auto marks_of = [&](const Box& b, std::uint8_t kind, double at, std::vector<Point>& marks) {
        const double start = vertical ? b.y : b.x;
        const double size = vertical ? b.height : b.width;
        auto point
            = [&](double along) { return vertical ? Point { at, along } : Point { along, at }; };
        if (kind == 1) {
            marks.push_back(point(start + size / 2));
        } else {
            marks.push_back(point(start));
            marks.push_back(point(start + size));
        }
    };
    for (std::uint8_t k = 0; k < 3; ++k) {
        // A box with no width has one line where three would be; it is drawn once.
        if (k > 0 && m[k] == m[k - 1]) {
            continue;
        }
        auto it = std::lower_bound(stops.begin(), stops.end(), m[k] - kSame,
            [](const Stop& s, double v) { return s.at < v; });
        if (it == stops.end() || it->at > m[k] + kSame) {
            continue;
        }
        Guide g;
        g.vertical = vertical;
        g.at = m[k];
        g.from = along_start;
        g.to = along_start + along_size;
        marks_of(moving, k, m[k], g.marks);
        for (; it != stops.end() && it->at <= m[k] + kSame; ++it) {
            const Box& b = boxes_[it->box];
            const double start = vertical ? b.y : b.x;
            const double size = vertical ? b.height : b.width;
            g.from = std::min(g.from, start);
            g.to = std::max(g.to, start + size);
            marks_of(b, it->kind, m[k], g.marks);
        }
        // Boxes that touch share a corner: one cross for it.
        std::sort(g.marks.begin(), g.marks.end(),
            [](const Point& a, const Point& b) { return a.x != b.x ? a.x < b.x : a.y < b.y; });
        g.marks.erase(std::unique(g.marks.begin(), g.marks.end()), g.marks.end());
        out.push_back(std::move(g));
    }
}

GuideSnap GuideIndex::shift(const Box& moving, double tolerance) const
{
    GuideSnap out;
    if (boxes_.empty() || !finite(moving) || !std::isfinite(tolerance) || tolerance < 0) {
        return out;
    }
    out.dx = nearest(xs_, lines(moving, true), tolerance);
    out.dy = nearest(ys_, lines(moving, false), tolerance);
    return out;
}

GuideSnap GuideIndex::snap(const Box& moving, double tolerance) const
{
    GuideSnap out = shift(moving, tolerance);
    if (!out.dx && !out.dy) {
        return out;
    }
    const Box shifted { moving.x + out.dx.value_or(0), moving.y + out.dy.value_or(0), moving.width,
        moving.height };
    out.guides = guides(shifted, out.dx.has_value(), out.dy.has_value());
    return out;
}

std::vector<Guide> GuideIndex::guides(const Box& placed, bool vertical, bool horizontal) const
{
    std::vector<Guide> out;
    if (boxes_.empty() || !finite(placed)) {
        return out;
    }
    if (vertical) {
        collect(xs_, placed, true, out);
    }
    if (horizontal) {
        collect(ys_, placed, false, out);
    }
    return out;
}

} // namespace dd::canvas
