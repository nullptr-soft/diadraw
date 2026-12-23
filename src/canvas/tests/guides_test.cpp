#include "diadraw/canvas/guides.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <random>
#include <vector>

namespace guides_test {

using dd::Box;
using dd::Point;
using dd::canvas::Guide;
using dd::canvas::GuideIndex;

const std::vector<Box> kTargets = {
    { 0, 0, 100, 40 }, // a: left 0, centre 50, right 100; top 0, middle 20, bottom 40
    { 300, 200, 60, 60 }, // b: left 300, centre 330, right 360; top 200, middle 230, bottom 260
};

TEST(GuideIndex, SnapsALeftEdgeOntoALeftEdge)
{
    GuideIndex index(kTargets);
    // Its lines at 303, 323 and 343: only the left edge is near one of b's (300, 330, 360).
    auto snap = index.snap({ 303, 100, 40, 30 }, 6);
    ASSERT_TRUE(snap.dx);
    EXPECT_DOUBLE_EQ(*snap.dx, -3);
    EXPECT_FALSE(snap.dy);
    ASSERT_EQ(snap.guides.size(), 1U);
    const Guide& g = snap.guides[0];
    EXPECT_TRUE(g.vertical);
    EXPECT_DOUBLE_EQ(g.at, 300);
    // From the dragged box's top to the target's bottom, with a cross at each end of both edges.
    EXPECT_DOUBLE_EQ(g.from, 100);
    EXPECT_DOUBLE_EQ(g.to, 260);
    EXPECT_EQ(
        g.marks, (std::vector<Point> { { 300, 100 }, { 300, 130 }, { 300, 200 }, { 300, 260 } }));
}

TEST(GuideIndex, SnapsCentresAndMiddles)
{
    GuideIndex index(kTargets);
    // Centre 52 is 2 from a's centre 50; middle 228 is 2 from b's middle 230.
    auto snap = index.snap({ 32, 218, 40, 20 }, 6);
    ASSERT_TRUE(snap.dx && snap.dy);
    EXPECT_DOUBLE_EQ(*snap.dx, -2);
    EXPECT_DOUBLE_EQ(*snap.dy, 2);
    ASSERT_EQ(snap.guides.size(), 2U);
    EXPECT_TRUE(snap.guides[0].vertical);
    EXPECT_DOUBLE_EQ(snap.guides[0].at, 50);
    // A centre has one cross, at the box's middle.
    EXPECT_EQ(snap.guides[0].marks, (std::vector<Point> { { 50, 20 }, { 50, 230 } }));
    EXPECT_FALSE(snap.guides[1].vertical);
    EXPECT_DOUBLE_EQ(snap.guides[1].at, 230);
    EXPECT_DOUBLE_EQ(snap.guides[1].from, 30);
    EXPECT_DOUBLE_EQ(snap.guides[1].to, 360);
}

TEST(GuideIndex, SnapsABoxSideBySideWithAnother)
{
    GuideIndex index(kTargets);
    // Its left edge 4 short of a's right edge: they touch, and share the corner's cross.
    auto snap = index.snap({ 96, 0, 50, 40 }, 6);
    ASSERT_TRUE(snap.dx);
    EXPECT_DOUBLE_EQ(*snap.dx, 4);
    ASSERT_TRUE(snap.dy);
    EXPECT_DOUBLE_EQ(*snap.dy, 0);
    // x = 100; then y = 0, 20 and 40, all three lines shared with a.
    ASSERT_EQ(snap.guides.size(), 4U);
    EXPECT_EQ(snap.guides[0].marks, (std::vector<Point> { { 100, 0 }, { 100, 40 } }));
    EXPECT_FALSE(snap.guides[1].vertical);
    EXPECT_DOUBLE_EQ(snap.guides[1].at, 0);
    EXPECT_DOUBLE_EQ(snap.guides[2].at, 20);
    EXPECT_DOUBLE_EQ(snap.guides[3].at, 40);
}

TEST(GuideIndex, LeavesABoxBeyondTheReachAlone)
{
    GuideIndex index(kTargets);
    auto snap = index.snap({ 170, 120, 50, 30 }, 6);
    EXPECT_FALSE(snap.dx);
    EXPECT_FALSE(snap.dy);
    EXPECT_TRUE(snap.guides.empty());
    // Just within reach on x only.
    snap = index.snap({ 306, 120, 10, 30 }, 6);
    ASSERT_TRUE(snap.dx);
    EXPECT_DOUBLE_EQ(*snap.dx, -6);
    EXPECT_FALSE(snap.dy);
}

TEST(GuideIndex, PrefersTheNearestLineThenAnEdge)
{
    // Lines at 0, 20, 40 and 0, 25, 50; the dragged box's at 3, 25, 47: its centre is on one.
    std::vector<Box> targets = { { 0, 0, 40, 40 }, { 0, 100, 50, 40 } };
    GuideIndex nearest(targets);
    auto snap = nearest.snap({ 3, 300, 44, 20 }, 6);
    ASSERT_TRUE(snap.dx);
    EXPECT_DOUBLE_EQ(*snap.dx, 0);
    // Lines at 0, 5, 10 and 0, 52, 104; the box's at 2, 50, 98: its left edge is 2 from an edge and
    // its centre 2 from a centre. The edge wins.
    targets = { { 0, 0, 10, 10 }, { 0, 100, 104, 10 } };
    GuideIndex tie(targets);
    snap = tie.snap({ 2, 300, 96, 20 }, 6);
    ASSERT_TRUE(snap.dx);
    EXPECT_DOUBLE_EQ(*snap.dx, -2);
    ASSERT_FALSE(snap.guides.empty());
    EXPECT_DOUBLE_EQ(snap.guides[0].at, 0);
}

TEST(GuideIndex, DrawsEveryLineThatMatchesAfterTheSnap)
{
    // Same width as b: left, centre and right all line up at once.
    GuideIndex index(kTargets);
    auto snap = index.snap({ 302, 500, 60, 10 }, 6);
    ASSERT_TRUE(snap.dx);
    EXPECT_DOUBLE_EQ(*snap.dx, -2);
    ASSERT_EQ(snap.guides.size(), 3U);
    EXPECT_DOUBLE_EQ(snap.guides[0].at, 300);
    EXPECT_DOUBLE_EQ(snap.guides[1].at, 330);
    EXPECT_DOUBLE_EQ(snap.guides[2].at, 360);
}

TEST(GuideIndex, GathersEveryTargetOnTheLine)
{
    std::vector<Box> targets = { { 10, 0, 20, 20 }, { 10, 100, 40, 20 }, { 10, 300, 30, 20 } };
    GuideIndex index(targets);
    auto snap
        = index.snap({ 12, 400, 6, 20 }, 6); // left 12 → 10; its centre and right match nothing
    ASSERT_EQ(snap.guides.size(), 1U);
    EXPECT_DOUBLE_EQ(snap.guides[0].from, 0);
    EXPECT_DOUBLE_EQ(snap.guides[0].to, 420);
    EXPECT_EQ(snap.guides[0].marks.size(), 8U);
}

TEST(GuideIndex, IgnoresWhatIsNotFinite)
{
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    std::vector<Box> targets = { { nan, 0, 10, 10 }, { 0, 0, 10, 10 } };
    GuideIndex index(targets);
    EXPECT_FALSE(index.empty());
    EXPECT_EQ(index.snap({ nan, 0, 10, 10 }, 6), dd::canvas::GuideSnap { });
    EXPECT_EQ(index.snap({ 1, 1, 10, 10 }, inf), dd::canvas::GuideSnap { });
    EXPECT_EQ(index.snap({ 1, 1, 10, 10 }, -1), dd::canvas::GuideSnap { });
    auto snap = index.snap({ 1, 1, 10, 10 }, 6);
    ASSERT_TRUE(snap.dx && snap.dy);
    EXPECT_DOUBLE_EQ(*snap.dx, -1);
    EXPECT_TRUE(GuideIndex().empty());
    EXPECT_EQ(GuideIndex().snap({ 1, 1, 10, 10 }, 6), dd::canvas::GuideSnap { });
}

TEST(GuideIndex, GivesTheGuidesWhereABoxLands)
{
    const GuideIndex index(std::vector<Box> { { 0, 0, 100, 50 } });
    // Lined up on x, then put on a grid on y: the guide runs to where it lands.
    const auto guides = index.guides({ 0, 80, 40, 20 }, true, false);
    ASSERT_EQ(guides.size(), 1u);
    EXPECT_TRUE(guides[0].vertical);
    EXPECT_EQ(guides[0].to, 100);
    EXPECT_TRUE(index.guides({ 0, 80, 40, 20 }, false, false).empty());
    EXPECT_TRUE(index.guides({ 0, 80, 40, 20 }, false, true).empty()); // no line across y there
}

// The sorted search finds what looking at every line would: the nearest distance on each axis.
TEST(GuideIndex, FindsWhatABruteForceSearchFinds)
{
    std::mt19937 random(7);
    std::uniform_int_distribution<int> place(0, 400), size(0, 60);
    auto lines = [](const Box& b, bool x) {
        const double start = x ? b.x : b.y, extent = x ? b.width : b.height;
        return std::array<double, 3> { start, start + extent / 2, start + extent };
    };
    for (int round = 0; round < 200; ++round) {
        std::vector<Box> targets(1 + round % 12);
        for (auto& b : targets) {
            b = { double(place(random)), double(place(random)), double(size(random)),
                double(size(random)) };
        }
        const GuideIndex index(targets);
        const Box moving { double(place(random)), double(place(random)), double(size(random)),
            double(size(random)) };
        const double tolerance = 6;
        const auto snap = index.snap(moving, tolerance);
        for (bool x : { true, false }) {
            double best = std::numeric_limits<double>::infinity();
            for (const auto& t : targets) {
                for (double m : lines(moving, x)) {
                    for (double at : lines(t, x)) {
                        if (std::fabs(at - m) <= tolerance) {
                            best = std::min(best, std::fabs(at - m));
                        }
                    }
                }
            }
            const auto& shift = x ? snap.dx : snap.dy;
            if (std::isinf(best)) {
                EXPECT_FALSE(shift) << "round " << round;
            } else {
                ASSERT_TRUE(shift) << "round " << round;
                EXPECT_EQ(std::fabs(*shift), best) << "round " << round;
            }
        }
    }
}

} // namespace guides_test
