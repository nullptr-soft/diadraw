#include "diadraw/base/geometry.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

// The arithmetic is kept expression by expression from the layout's port of fixed.ts, so results
// match to the last bit.

namespace dd {

namespace {

    /// Where the line from the centre of the unturned `b` towards `toward` leaves it.
    Point boundary_point_upright(const Box& b, Point toward)
    {
        constexpr double inf = std::numeric_limits<double>::infinity();
        const Point c = b.center();
        const double dx = toward.x - c.x;
        const double dy = toward.y - c.y;
        if (dx == 0 && dy == 0) {
            return c;
        }
        const double sx = dx == 0 ? inf : b.width / 2 / std::fabs(dx);
        const double sy = dy == 0 ? inf : b.height / 2 / std::fabs(dy);
        const double s = std::min(sx, sy);
        return { c.x + dx * s, c.y + dy * s };
    }

} // namespace

/// Turns by the rotation matrix. With y down, a positive angle goes clockwise on screen.
Point Point::turned(Point about, double degrees) const
{
    const double r = degrees * std::numbers::pi / 180;
    const double c = std::cos(r), s = std::sin(r);
    const double dx = x - about.x, dy = y - about.y;
    return { about.x + dx * c - dy * s, about.y + dx * s + dy * c };
}

double Point::distance_to_segment(Point a, Point b) const
{
    const double dx = b.x - a.x, dy = b.y - a.y;
    const double len = dx * dx + dy * dy;
    const double t = len == 0 ? 0 : std::clamp(((x - a.x) * dx + (y - a.y) * dy) / len, 0.0, 1.0);
    return std::hypot(x - (a.x + t * dx), y - (a.y + t * dy));
}

/// A turned rectangle reaches as far out on each axis as its sides' projections on it add up to.
Box Box::turned_bounds(double degrees) const
{
    const double r = degrees * std::numbers::pi / 180;
    const double c = std::fabs(std::cos(r)), s = std::fabs(std::sin(r));
    const double w = width * c + height * s, h = width * s + height * c;
    const Point m = center();
    return { m.x - w / 2, m.y - h / 2, w, h };
}

Point Box::boundary_point(Point toward, double degrees) const
{
    if (degrees == 0) {
        return boundary_point_upright(*this, toward);
    }
    const Point c = center();
    return boundary_point_upright(*this, toward.rotated(c, -degrees)).rotated(c, degrees);
}

bool Box::crossed_by(Point a, Point b) const
{
    double t0 = 0, t1 = 1;
    const double dx = b.x - a.x, dy = b.y - a.y;
    auto clip = [&](double p, double q) {
        if (p == 0) {
            return q > 0;
        }
        const double r = q / p;
        if (p < 0) {
            if (r > t1) {
                return false;
            }
            t0 = std::max(t0, r);
        } else {
            if (r < t0) {
                return false;
            }
            t1 = std::min(t1, r);
        }
        return true;
    };
    return width > 0 && height > 0 && clip(-dx, a.x - x) && clip(dx, x + width - a.x)
        && clip(-dy, a.y - y) && clip(dy, y + height - a.y) && t0 < t1;
}

bool Box::finite() const
{
    return std::isfinite(x) && std::isfinite(y) && std::isfinite(width) && std::isfinite(height);
}

} // namespace dd
