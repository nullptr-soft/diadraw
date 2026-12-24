// Point and Box: their edge cases (touching boxes, ties, empty and degenerate boxes, turns).

#include <gtest/gtest.h>

#include <cmath>
#include <limits>

#include "diadraw/base/geometry.hpp"

namespace geometry_test {

using dd::Box;
using dd::Point;

namespace {

    // Computed points are compared within a tolerance: Apple clang fuses `c + d * s` into one
    // multiply-add on arm64, which rounds differently.
    void expect_near(Point got, Point want)
    {
        EXPECT_NEAR(got.x, want.x, 1e-12);
        EXPECT_NEAR(got.y, want.y, 1e-12);
    }

} // namespace

TEST(Box, CenterAreaAndFraction)
{
    constexpr Box b { 10, 20, 30, 40 };
    static_assert(b.center() == Point { 25, 40 });
    static_assert(b.area() == 1200);
    static_assert(b.at({ 0, 0 }) == Point { 10, 20 });
    static_assert(b.at({ 1, 1 }) == Point { 40, 60 });
    expect_near(b.at({ 0.5, 0.25 }), { 25, 30 });
    EXPECT_EQ(Box { }.area(), 0);
}

TEST(Box, ContainsItsEdges)
{
    constexpr Box b { 0, 0, 10, 10 };
    EXPECT_TRUE(b.contains({ 0, 0 }));
    EXPECT_TRUE(b.contains({ 10, 10 }));
    EXPECT_TRUE(b.contains({ 5, 5 }));
    EXPECT_FALSE(b.contains({ 10.001, 5 }));
    EXPECT_FALSE(b.contains({ 5, -0.001 }));
    EXPECT_FALSE(b.contains({ std::nan(""), 5 }));
    // An empty box holds its one point.
    EXPECT_TRUE((Box { 3, 3, 0, 0 }).contains({ 3, 3 }));
}

TEST(Box, WithinIncludesEdges)
{
    constexpr Box outer { 0, 0, 100, 100 };
    EXPECT_TRUE(outer.within(outer));
    EXPECT_TRUE((Box { 10, 10, 90, 90 }).within(outer));
    EXPECT_FALSE((Box { 10, 10, 91, 90 }).within(outer));
    EXPECT_FALSE(outer.within(Box { 10, 10, 10, 10 }));
}

TEST(Box, OverlapsLeavesOutTouchingBoxesAndTakesAGap)
{
    constexpr Box a { 0, 0, 10, 10 };
    EXPECT_TRUE(a.overlaps(Box { 5, 5, 10, 10 }));
    EXPECT_FALSE(a.overlaps(Box { 10, 0, 10, 10 })); // touching
    EXPECT_FALSE(a.overlaps(Box { 20, 0, 10, 10 }));
    // A positive gap counts boxes nearer than it; a negative one needs more than touching.
    EXPECT_TRUE(a.overlaps(Box { 14, 0, 10, 10 }, 5));
    EXPECT_FALSE(a.overlaps(Box { 15, 0, 10, 10 }, 5));
    EXPECT_FALSE(a.overlaps(Box { 9.5, 0, 10, 10 }, -1));
    EXPECT_TRUE(a.overlaps(Box { 8, 0, 10, 10 }, -1));
    // Symmetric.
    EXPECT_EQ(a.overlaps(Box { 14, 0, 10, 10 }, 5), (Box { 14, 0, 10, 10 }).overlaps(a, 5));
}

TEST(Box, UnitedHoldsBoth)
{
    static_assert(Box { 0, 0, 10, 10 }.united(Box { 20, 5, 10, 20 }) == Box { 0, 0, 30, 25 });
    static_assert(Box { 20, 5, 10, 20 }.united(Box { 0, 0, 10, 10 }) == Box { 0, 0, 30, 25 });
    static_assert(Box { 0, 0, 10, 10 }.united(Box { 0, 0, 10, 10 }) == Box { 0, 0, 10, 10 });
}

TEST(Box, InflatedGrowsAndShrinks)
{
    static_assert(Box { 10, 10, 20, 20 }.inflated(5) == Box { 5, 5, 30, 30 });
    static_assert(Box { 10, 10, 20, 20 }.inflated(-5) == Box { 15, 15, 10, 10 });
    static_assert(Box { 10, 10, 20, 20 }.inflated(0) == Box { 10, 10, 20, 20 });
}

TEST(Box, RotatedBoundsOfAQuarterTurn)
{
    constexpr Box b { 0, 0, 40, 20 };
    EXPECT_EQ(b.rotated(0), b);
    const Box r = b.rotated(90);
    EXPECT_NEAR(r.x, 10, 1e-12);
    EXPECT_NEAR(r.y, -10, 1e-12);
    EXPECT_NEAR(r.width, 20, 1e-12);
    EXPECT_NEAR(r.height, 40, 1e-12);
    expect_near(r.center(), b.center());
}

TEST(Box, BoundaryPoint)
{
    constexpr Box b { 0, 0, 40, 20 };
    expect_near(
        b.boundary_point({ 20, 10 }), Point { 20, 10 }); // toward its own centre: the centre
    expect_near(b.boundary_point({ 100, 10 }), Point { 40, 10 });
    expect_near(b.boundary_point({ 20, -100 }), Point { 20, 0 });
    expect_near(b.boundary_point({ 60, 30 }), Point { 40, 20 }); // through the corner
    // A box of no size is its centre from every side.
    expect_near((Box { 5, 5, 0, 0 }).boundary_point({ 100, 100 }), Point { 5, 5 });
    // Turned a quarter, the 40 wide box is 40 high: a point above leaves it 20 above the centre.
    const Point up = b.boundary_point({ 20, -100 }, 90);
    EXPECT_NEAR(up.x, 20, 1e-12);
    EXPECT_NEAR(up.y, -10, 1e-12);
}

TEST(Point, Rotated)
{
    constexpr Point p { 10, 0 };
    EXPECT_EQ(p.rotated({ 0, 0 }, 0), p);
    const Point q = p.rotated({ 0, 0 }, 90); // clockwise, y down
    EXPECT_NEAR(q.x, 0, 1e-12);
    EXPECT_NEAR(q.y, 10, 1e-12);
    const Point r = p.rotated({ 5, 0 }, 180);
    EXPECT_NEAR(r.x, 0, 1e-12);
    EXPECT_NEAR(r.y, 0, 1e-12);
}

TEST(Point, DistanceToSegment)
{
    constexpr Point p { 5, 5 };
    EXPECT_NEAR(p.distance_to_segment({ 0, 0 }, { 10, 0 }), 5, 1e-12);
    EXPECT_NEAR(
        p.distance_to_segment({ 8, 1 }, { 20, 1 }), 5, 1e-12); // past the start: to the end point
    EXPECT_NEAR(
        p.distance_to_segment({ 2, 1 }, { 2, 1 }), 5, 1e-12); // a segment of no length is a point
    EXPECT_NEAR(p.distance_to_segment({ 5, 0 }, { 5, 10 }), 0, 1e-12); // on it
}

TEST(Box, StrictlyAndTurnedContainment)
{
    constexpr Box b { 0, 0, 10, 4 };
    static_assert(b.contains_strictly({ 5, 2 }));
    static_assert(!b.contains_strictly({ 0, 2 })); // on the outline
    static_assert(b.spans_x(10) && !b.spans_x(10.5));
    static_assert(b.spans_y(0) && !b.spans_y(-1));
    EXPECT_FALSE(b.contains({ 5, 6 }));
    EXPECT_TRUE(b.contains_turned({ 5, 6 }, 90)); // turned 90°: x 3..7, y -3..7
    EXPECT_TRUE(b.contains_turned({ 9, 1 }, 0));
    // Turned 30° clockwise its right end dips to about (9.3, 4.5): only that way does it hold
    // (9, 4.4), and its upright top right corner is left out.
    EXPECT_TRUE(b.contains_turned({ 9, 4.4 }, 30));
    EXPECT_FALSE(b.contains_turned({ 9, 4.4 }, -30));
    EXPECT_TRUE(b.contains({ 9.9, 0.1 }));
    EXPECT_FALSE(b.contains_turned({ 9.9, 0.1 }, 30));
}

TEST(Box, CrossedBySegment)
{
    constexpr Box b { 0, 0, 10, 10 };
    EXPECT_TRUE(b.crossed_by({ -5, 5 }, { 15, 5 })); // straight through
    EXPECT_FALSE(b.crossed_by({ -5, -1 }, { 15, -1 })); // above it
    EXPECT_FALSE(b.crossed_by({ -5, 0 }, { 15, 0 })); // along its top edge
    EXPECT_FALSE(b.crossed_by({ -5, 5 }, { -1, 5 })); // stops short
    EXPECT_TRUE(b.crossed_by({ -2, -2 }, { 12, 12 })); // diagonally through
    EXPECT_TRUE(b.crossed_by({ 2, 2 }, { 8, 3 })); // wholly inside
    EXPECT_FALSE(b.crossed_by({ -5, 5 }, { 5, 15 })); // touches only the corner (0, 10)
    EXPECT_FALSE((Box { 0, 0, 0, 10 }.crossed_by({ -5, 5 }, { 5, 5 }))); // no area
}

TEST(Box, CornersAndFiniteness)
{
    constexpr Box b { 1, 2, 3, 4 };
    static_assert(b.corners()[0] == Point { 1, 2 } && b.corners()[1] == Point { 4, 2 }
        && b.corners()[2] == Point { 4, 6 } && b.corners()[3] == Point { 1, 6 });
    EXPECT_TRUE(b.finite());
    EXPECT_FALSE((Box { 0, 0, std::numeric_limits<double>::infinity(), 1 }.finite()));
    EXPECT_FALSE((Box { std::nan(""), 0, 1, 1 }.finite()));
}

} // namespace geometry_test
