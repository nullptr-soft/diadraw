#pragma once

// Plane geometry shared by every module: points, sizes and axis-aligned boxes. Coordinates are
// diagram (SVG user) units with y down, as on screen; a box is its top-left corner and its size.

namespace dd {

/// A point, or a vector between two points (an offset, a fraction of a box).
struct Point {
    double x = 0;
    double y = 0;
    bool operator==(const Point&) const = default;

    /// This point turned `degrees` clockwise about `about` (y down, as on screen).
    [[nodiscard]] Point rotated(Point about, double degrees) const
    {
        return degrees == 0 ? *this : turned(about, degrees);
    }
    /// The distance from this point to the nearest point of the segment from `a` to `b`.
    [[nodiscard]] double distance_to_segment(Point a, Point b) const;

private:
    // The trigonometry, out of line; the common unturned case above stays inline.
    [[nodiscard]] Point turned(Point about, double degrees) const;
};

struct Size {
    double width = 0;
    double height = 0;
    bool operator==(const Size&) const = default;
};

/// An axis-aligned box: its top-left corner and its size.
struct Box {
    double x = 0;
    double y = 0;
    double width = 0;
    double height = 0;
    bool operator==(const Box&) const = default;

    /// The middle of the box.
    [[nodiscard]] constexpr Point center() const { return { x + width / 2, y + height / 2 }; }
    [[nodiscard]] constexpr double area() const { return width * height; }

    /// The point at `fraction` of the box (draw.io's relative geometry): 0, 0 is its top left
    /// corner and 1, 1 its bottom right.
    [[nodiscard]] constexpr Point at(Point fraction) const
    {
        return { x + fraction.x * width, y + fraction.y * height };
    }

    /// Whether `p` lies in the box, edges included.
    [[nodiscard]] constexpr bool contains(Point p) const
    {
        return p.x >= x && p.x <= x + width && p.y >= y && p.y <= y + height;
    }

    /// Whether this box lies within `outer`, edges included.
    [[nodiscard]] constexpr bool within(const Box& outer) const
    {
        return x >= outer.x && y >= outer.y && x + width <= outer.x + outer.width
            && y + height <= outer.y + outer.height;
    }

    /// Whether the two boxes overlap; boxes that only touch do not.
    [[nodiscard]] constexpr bool overlaps(const Box& o) const
    {
        return x < o.x + o.width && o.x < x + width && y < o.y + o.height && o.y < y + height;
    }
    /// Whether the two boxes overlap or come nearer than `gap` (with a negative gap: overlap by
    /// more than it).
    [[nodiscard]] constexpr bool overlaps(const Box& o, double gap) const
    {
        return x < o.x + o.width + gap && o.x < x + width + gap && y < o.y + o.height + gap
            && o.y < y + height + gap;
    }

    /// The smallest box that holds both.
    [[nodiscard]] constexpr Box united(const Box& o) const
    {
        // As std::min and std::max would (this box on a tie), without <algorithm> in this header.
        const double left = o.x < x ? o.x : x;
        const double top = o.y < y ? o.y : y;
        const double right = x + width < o.x + o.width ? o.x + o.width : x + width;
        const double bottom = y + height < o.y + o.height ? o.y + o.height : y + height;
        return { left, top, right - left, bottom - top };
    }

    /// The box grown by `margin` on every side (shrunk for a negative one).
    [[nodiscard]] constexpr Box inflated(double margin) const
    {
        return { x - margin, y - margin, width + 2 * margin, height + 2 * margin };
    }

    /// The axis-aligned box around this one turned `degrees` clockwise about its centre.
    [[nodiscard]] Box rotated(double degrees) const
    {
        return degrees == 0 ? *this : turned_bounds(degrees);
    }

    /// Where the line from the centre towards `toward` leaves the box, turned `degrees` clockwise
    /// about its centre.
    [[nodiscard]] Point boundary_point(Point toward, double degrees = 0) const;

private:
    [[nodiscard]] Box turned_bounds(double degrees) const;
};

} // namespace dd
