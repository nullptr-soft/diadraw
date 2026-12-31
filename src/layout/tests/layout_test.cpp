// Port of packages/layout/src/route.test.ts, plus fixed and sequence layout and rendering checks.
// Byte-for-byte agreement with the TypeScript renderer was checked over the corpus (see
// src/README.md).

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <gtest/gtest.h>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <tuple>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace layout_test {

using namespace dd;
using dd::test::inside;

namespace {

    Box box(double x, double y, double width = 100, double height = 50)
    {
        return { x, y, width, height };
    }

    bool hits(const std::vector<Point>& points, const Box& b)
    {
        for (std::size_t i = 1; i < points.size(); ++i) {
            const Point& a = points[i - 1];
            const Point& p = points[i];
            if (std::max(a.x, p.x) > b.x && std::min(a.x, p.x) < b.x + b.width
                && std::max(a.y, p.y) > b.y && std::min(a.y, p.y) < b.y + b.height) {
                return true;
            }
        }
        return false;
    }

    bool orthogonal(const std::vector<Point>& points)
    {
        for (std::size_t i = 1; i < points.size(); ++i) {
            if (points[i].x != points[i - 1].x && points[i].y != points[i - 1].y) {
                return false;
            }
        }
        return true;
    }

    /// `warnings` is how many the source has.
    Geometry lay_out(
        const std::string& source, const std::string& view_id, std::size_t warnings = 0)
    {
        auto parsed = dsl::parse(source);
        EXPECT_EQ(parsed.diagnostics.size(), warnings);
        auto view = dd::test::ok(resolve_view(parsed.model, view_id));
        return dd::test::ok(layout(view, create_measure()));
    }

} // namespace

TEST(OrthogonalRouter, SimplifiesCollinearPoints)
{
    EXPECT_EQ(simplify({ { 0, 0 }, { 5, 0 }, { 10, 0 }, { 10, 5 } }),
        (std::vector<Point> { { 0, 0 }, { 10, 0 }, { 10, 5 } }));
}

TEST(OrthogonalRouter, GoesStraightWhenNothingIsInTheWay)
{
    EXPECT_EQ(shortest_orthogonal({ 0, 0 }, { 100, 0 }, { }),
        (std::vector<Point> { { 0, 0 }, { 100, 0 } }));
}

TEST(OrthogonalRouter, RoutesAroundAnObstacleWithFewBends)
{
    Box wall = box(40, -50, 20, 100);
    auto path = shortest_orthogonal({ 0, 0 }, { 100, 0 }, { wall });
    ASSERT_TRUE(path.has_value());
    EXPECT_FALSE(hits(*path, wall));
    EXPECT_TRUE(orthogonal(*path));
    EXPECT_EQ(path->size(), 4u); // up, across, down: two bends
}

TEST(OrthogonalRouter, FindsTheSameWayWhateverItRoutedBefore)
{
    // A search works in memory that earlier searches of its thread left: a new thread has none.
    auto field = [](int side) {
        std::vector<Box> boxes;
        for (int i = 0; i < side * side; ++i) {
            const int row = i / side;
            boxes.push_back(box(100 + 170 * (i % side) + 7 * (i % 3), 100 + 130 * row, 90, 50));
        }
        return boxes;
    };
    using Way = std::optional<std::vector<Point>>;
    auto alone = [](Point from, Point to, const std::vector<Box>& boxes) {
        Way way;
        std::thread([&] { way = shortest_orthogonal(from, to, boxes); }).join();
        return way;
    };
    // Small and large in turn. The largest is one whose memory is given back: a search that finds
    // no way goes over its whole grid.
    for (int side : { 2, 12, 1, 80, 3, 12 }) {
        SCOPED_TRACE(side);
        const auto boxes = field(side);
        const Point from { 40, 60 }, to { 100 + 170.0 * side, 90 + 130.0 * side };
        const Way way = shortest_orthogonal(from, to, boxes);
        ASSERT_TRUE(way);
        EXPECT_EQ(way, alone(from, to, boxes));
        // A place shut in on all four sides, outside every box.
        auto walls = boxes;
        walls.insert(walls.end(),
            { box(-400, -400, 300, 60), box(-400, -200, 300, 60), box(-400, -400, 60, 260),
                box(-160, -400, 60, 260) });
        EXPECT_FALSE(shortest_orthogonal(from, { -250, -270 }, walls));
        EXPECT_EQ(shortest_orthogonal(from, to, boxes), way);
    }
}

TEST(OrthogonalRouter, WithstandsCoordinatesThatAreNotNumbers)
{
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    const std::vector<Box> boxes { box(884, -40, 122, 90), box(nan, 10, 90, 50),
        box(184, -40, 122, 90), box(384, nan, 100, 50), box(506, -40, nan, 90) };
    const std::vector<Box> known { boxes[0], boxes[2] };
    // A box that is nowhere is in nobody's way.
    EXPECT_EQ(shortest_orthogonal({ 40, 0 }, { 640, 0 }, boxes),
        shortest_orthogonal({ 40, 0 }, { 640, 0 }, known));
    EXPECT_FALSE(shortest_orthogonal({ nan, 0 }, { 640, 0 }, known));
    EXPECT_FALSE(shortest_orthogonal({ 40, 0 }, { 640, nan }, known));
    EXPECT_TRUE(shortest_orthogonal({ 40, 0 }, { 640, 0 }, { box(-inf, 200, inf, 50) }));
    EXPECT_FALSE(shortest_orthogonal({ inf, 0 }, { 640, 0 }, known));
    EXPECT_FALSE(shortest_orthogonal({ 40, 0 }, { 640, -inf }, known));
}

TEST(OrthogonalRouter, ConnectsFacingSidesAndAvoidsOtherBoxes)
{
    Box a = box(0, 0), b = box(300, 0), blocker = box(150, -20, 60, 90);
    auto route = route_edge(a, b, { blocker });
    EXPECT_TRUE(a.contains(route.front()));
    EXPECT_TRUE(b.contains(route.back()));
    EXPECT_EQ(route_edge(a, b, { }), (std::vector<Point> { { 100, 25 }, { 300, 25 } }));
    EXPECT_FALSE(hits(route, blocker));
    EXPECT_TRUE(orthogonal(route));
}

TEST(OrthogonalRouter, KeepsSixteenPixelsClearOfTheShapesItPasses)
{
    // The blocker stands between the two boxes, reaching 20 px past their bottoms: the line goes
    // under it, 16 px below its bottom edge (70).
    Box a = box(0, 0), b = box(400, 0), blocker = box(180, -20, 60, 90);
    EXPECT_EQ(route_edge(a, b, { blocker }),
        (std::vector<Point> { { 50, 50 }, { 50, 86 }, { 450, 86 }, { 450, 50 } }));
}

TEST(OrthogonalRouter, PutsLabelsOnTheLongestSegment)
{
    EXPECT_EQ(
        label_on_route({ { 0, 0 }, { 0, 10 }, { 200, 10 } }, { 40, 10 }), (Box { 80, 5, 40, 10 }));
}

namespace {

    /// Boxes `a` (left), `b` (down right), `c` (up right) and `d` (right), and the lines of `graph`
    /// routed as given.
    Geometry routed(
        LayoutGraph& graph, const std::vector<std::pair<std::string, std::vector<Point>>>& lines)
    {
        Geometry g;
        g.nodes.set("a", box(-100, 50, 100, 100));
        g.nodes.set("b", box(150, 200, 100, 50));
        g.nodes.set("c", box(250, -100, 100, 50));
        g.nodes.set("d", box(400, 75, 100, 50));
        for (const auto& [id, points] : lines) {
            auto arrow = id.find("->");
            graph.edges.push_back({ id, id.substr(0, arrow), id.substr(arrow + 2), std::nullopt,
                std::nullopt, std::nullopt });
            g.edges.set(id, EdgeRoute { points, std::nullopt });
        }
        return g;
    }

    std::vector<Point> points_of(const Geometry& g, std::string_view id)
    {
        const EdgeRoute* route = g.edges.find(id);
        EXPECT_NE(route, nullptr) << id;
        return route ? route->points : std::vector<Point> { };
    }

    /// Whether two of the lines run on one another for more than a pixel.
    bool any_shared_track(const Geometry& g)
    {
        struct Run {
            std::string line;
            bool vertical;
            double at, lo, hi;
        };
        std::vector<Run> runs;
        for (const auto& id : g.edges.keys()) {
            const auto& pts = g.edges.find(id)->points;
            for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
                if (pts[i].x == pts[i + 1].x) {
                    runs.push_back({ id, true, pts[i].x, std::min(pts[i].y, pts[i + 1].y),
                        std::max(pts[i].y, pts[i + 1].y) });
                } else if (pts[i].y == pts[i + 1].y) {
                    runs.push_back({ id, false, pts[i].y, std::min(pts[i].x, pts[i + 1].x),
                        std::max(pts[i].x, pts[i + 1].x) });
                }
            }
        }
        for (std::size_t i = 0; i < runs.size(); ++i) {
            for (std::size_t j = i + 1; j < runs.size(); ++j) {
                if (runs[i].line != runs[j].line && runs[i].vertical == runs[j].vertical
                    && std::fabs(runs[i].at - runs[j].at) < 0.5
                    && std::min(runs[i].hi, runs[j].hi) - std::max(runs[i].lo, runs[j].lo) > 1) {
                    return true;
                }
            }
        }
        return false;
    }

} // namespace

TEST(ParallelLines, SpreadsLinesOnOneTrackAGapApartAndKeepsThemParallel)
{
    LayoutGraph graph;
    Geometry g = routed(graph,
        { { "a->d", { { 0, 100 }, { 400, 100 } } },
            { "a->b", { { 0, 100 }, { 200, 100 }, { 200, 200 } } } });
    separate_parallel_lines(g, graph, { }, 2);
    const auto ad = points_of(g, "a->d");
    const auto ab = points_of(g, "a->b");
    // Centred on the track; b turns down, so its line goes on the lower side and crosses nothing.
    EXPECT_EQ(ad, (std::vector<Point> { { 0, 99 }, { 400, 99 } }));
    EXPECT_EQ(ab, (std::vector<Point> { { 0, 101 }, { 200, 101 }, { 200, 200 } }));
    EXPECT_TRUE(orthogonal(ad));
    EXPECT_TRUE(orthogonal(ab));
}

TEST(ParallelLines, OrdersTheLinesSoTheyDoNotCrossWhereTheyLeaveTheTrack)
{
    // Written in the order that would cross: b's line first.
    LayoutGraph graph;
    Geometry g = routed(graph,
        { { "a->b", { { 0, 100 }, { 200, 100 }, { 200, 200 } } },
            { "a->c", { { 0, 100 }, { 300, 100 }, { 300, -50 } } } });
    separate_parallel_lines(g, graph, { }, 4);
    EXPECT_EQ(points_of(g, "a->c")[1], (Point { 300, 98 }));
    EXPECT_EQ(points_of(g, "a->b")[1], (Point { 200, 102 }));
}

TEST(ParallelLines, KeepsAnEndAtAPortWithNoBoxAndSpreadsTheOthersBesideIt)
{
    LayoutGraph graph;
    Geometry g = routed(graph,
        { { "a->d", { { 0, 100 }, { 400, 100 } } },
            { "a->b", { { 0, 100 }, { 200, 100 }, { 200, 200 } } } });
    graph.edges[0].source_port = "out";
    separate_parallel_lines(g, graph, { }, 2);
    EXPECT_EQ(points_of(g, "a->d"), (std::vector<Point> { { 0, 100 }, { 400, 100 } }));
    EXPECT_EQ(points_of(g, "a->b").front(), (Point { 0, 102 }));
}

TEST(ParallelLines, LeavesLinesThatOnlyTouchOrCrossAndAnEndThatWouldLeaveItsBox)
{
    LayoutGraph graph;
    // Meeting end to end, and crossing at right angles: nothing to spread.
    Geometry g = routed(graph,
        { { "a->b", { { 0, 100 }, { 200, 100 }, { 200, 200 } } },
            { "c->d", { { 300, -50 }, { 300, 100 }, { 400, 100 } } },
            { "c->b",
                { { 250, -75 }, { 200, -75 }, { 200, 0 }, { 100, 0 }, { 100, 210 },
                    { 150, 210 } } } });
    const Geometry before = g;
    separate_parallel_lines(g, graph, { }, 2);
    for (const auto& id : { "a->b", "c->d", "c->b" }) {
        EXPECT_EQ(points_of(g, id), points_of(before, id)) << id;
    }
    // Two lines along the top edge of a box 2 px high cannot both stay on it.
    LayoutGraph flat;
    Geometry thin = routed(flat,
        { { "a->d", { { 0, 100 }, { 400, 100 } } },
            { "a->b", { { 0, 100 }, { 200, 100 }, { 200, 200 } } } });
    thin.nodes.set("a", box(-100, 99.5, 100, 1));
    separate_parallel_lines(thin, flat, { }, 2);
    EXPECT_EQ(points_of(thin, "a->d"), (std::vector<Point> { { 0, 100 }, { 400, 100 } }));
}

TEST(ParallelLines, KeepsTheRunsBesideAMovedRunGoingTheirWay)
{
    // a->d is held by its port, so a->b's run along y = 100 would move the whole gap, 2 px up, on
    // the side it turns off to at both ends. Its last bend jogs only 1.5 px up: moving the run up
    // would turn that jog round, so it goes down instead, and crosses a->d where it leaves.
    LayoutGraph graph;
    Geometry g = routed(graph,
        { { "a->d", { { 0, 100 }, { 400, 100 } } },
            { "a->b",
                { { 0, 60 }, { 100, 60 }, { 100, 100 }, { 200, 100 }, { 200, 98.5 }, { 201, 98.5 },
                    { 201, -50 } } } });
    graph.edges[0].source_port = "out";
    separate_parallel_lines(g, graph, { }, 2);
    EXPECT_EQ(points_of(g, "a->d"), (std::vector<Point> { { 0, 100 }, { 400, 100 } }));
    const auto ab = points_of(g, "a->b");
    ASSERT_EQ(ab.size(), 7u);
    EXPECT_EQ(ab[2], (Point { 100, 102 }));
    EXPECT_EQ(ab[3], (Point { 200, 102 }));
    EXPECT_LT(ab[4].y, ab[3].y); // the jog still goes up
    // With room for the jog, it moves.
    LayoutGraph roomy_graph;
    Geometry roomy = routed(roomy_graph,
        { { "a->d", { { 0, 100 }, { 400, 100 } } },
            { "a->b",
                { { 0, 60 }, { 100, 60 }, { 100, 100 }, { 200, 100 }, { 200, 90 }, { 201, 90 },
                    { 201, -50 } } } });
    roomy_graph.edges[0].source_port = "out";
    separate_parallel_lines(roomy, roomy_graph, { }, 2);
    EXPECT_EQ(points_of(roomy, "a->b")[2], (Point { 100, 98 }));
}

TEST(ParallelLines, MovesNoEndOffARoundOrTurnedOutlineAndNoLineAnArcCrosses)
{
    LayoutGraph graph;
    Geometry g = routed(graph,
        { { "a->d", { { 0, 100 }, { 400, 100 } } },
            { "a->b", { { 0, 100 }, { 200, 100 }, { 200, 200 } } } });
    // a is a circle: both lines leave from its outline, so neither end may move, and they stay.
    separate_parallel_lines(g, graph, { "a" }, 2);
    EXPECT_EQ(points_of(g, "a->d"), (std::vector<Point> { { 0, 100 }, { 400, 100 } }));
    g.rotations.set("a", 30);
    separate_parallel_lines(g, graph, { }, 2);
    EXPECT_EQ(points_of(g, "a->d"), (std::vector<Point> { { 0, 100 }, { 400, 100 } }));
    g.rotations.erase("a");
    g.arcs.set(
        "x", ArcGeometry { { }, { { 300, 100 } } }); // across a->d, which holds the bundle round it
    separate_parallel_lines(g, graph, { }, 2);
    EXPECT_EQ(points_of(g, "a->d"), (std::vector<Point> { { 0, 100 }, { 400, 100 } }));
    EXPECT_EQ(points_of(g, "a->b").front(), (Point { 0, 102 }));
}

namespace {

    /// A chain of `n` lines along y = 100, each overlapping only the next: line k comes down at
    /// x = 100k from `reach` above, runs right 150 px and goes down `reach` below.
    Geometry chain(LayoutGraph& graph, int n, double reach)
    {
        std::vector<std::pair<std::string, std::vector<Point>>> lines;
        for (int k = 0; k < n; ++k) {
            double x = 100.0 * k;
            lines.push_back({ "a->x" + std::to_string(k),
                { { x, 100 - reach }, { x, 100 }, { x + 150, 100 }, { x + 150, 100 + reach } } });
        }
        return routed(graph, lines);
    }

    /// How many times the lines cross at right angles.
    int square_crossings(const Geometry& g)
    {
        int n = 0;
        const auto ids = g.edges.keys();
        for (std::size_t a = 0; a < ids.size(); ++a) {
            for (std::size_t b = 0; b < ids.size(); ++b) {
                if (a == b) {
                    continue;
                }
                const auto& p = g.edges.find(ids[a])->points;
                const auto& q = g.edges.find(ids[b])->points;
                for (std::size_t i = 0; i + 1 < p.size(); ++i) {
                    for (std::size_t j = 0; j + 1 < q.size(); ++j) {
                        if (p[i].y == p[i + 1].y && q[j].x == q[j + 1].x && // p across, q down
                            std::min(p[i].x, p[i + 1].x) < q[j].x
                            && q[j].x < std::max(p[i].x, p[i + 1].x)
                            && std::min(q[j].y, q[j + 1].y) < p[i].y
                            && p[i].y < std::max(q[j].y, q[j + 1].y)) {
                            ++n;
                        }
                    }
                }
            }
        }
        return n;
    }

    std::set<double> tracks_near(const Geometry& g, double y, double within)
    {
        std::set<double> out;
        for (const auto& id : g.edges.keys()) {
            for (const auto& p : g.edges.find(id)->points) {
                if (std::fabs(p.y - y) <= within) {
                    out.insert(p.y);
                }
            }
        }
        return out;
    }

} // namespace

TEST(ParallelLines, ALongTrackIsSpreadSoItsLinesDoNotCrossWhereThereIsRoom)
{
    // Each line is better drawn below the one before (it would cross it on the way in and out), so
    // the twenty step down across the track, 38 px, and none crosses another.
    LayoutGraph graph;
    Geometry g = chain(graph, 20, 100);
    EXPECT_EQ(square_crossings(g), 0); // drawn on one another
    separate_parallel_lines(g, graph, { }, 2);
    EXPECT_FALSE(any_shared_track(g));
    EXPECT_EQ(square_crossings(g), 0);
    EXPECT_EQ(tracks_near(g, 100, 40).size(), 20u);
}

TEST(ParallelLines, ALongTrackWithoutRoomIsSpreadAsNarrowAsItsDeepestPile)
{
    // 10 px up and down are too few for twenty steps: the runs take two slots instead, and cross.
    LayoutGraph graph;
    Geometry g = chain(graph, 20, 10);
    separate_parallel_lines(g, graph, { }, 2);
    EXPECT_FALSE(any_shared_track(g));
    EXPECT_EQ(tracks_near(g, 100, 5), (std::set<double> { 99, 101 }));
}

TEST(ParallelLines, FallsBackToTheNarrowestSpreadWhicheverOrderTheLinesAreIn)
{
    // Five runs along y = 100, two deep at most, each coming up 2 px from below and going on 2 px
    // up: a run may move 1 px either way, so only two slots fit. Taken along the track they need
    // two, whatever order the lines are written in.
    LayoutGraph graph;
    std::vector<std::pair<std::string, std::vector<Point>>> lines;
    for (auto [id, lo, hi] : { std::tuple { "a->x0", 0, 200 }, { "a->x1", 400, 600 },
             { "a->x2", 100, 300 }, { "a->x3", 500, 700 }, { "a->x4", 250, 450 } }) {
        double from = lo, to = hi;
        lines.push_back({ id, { { from, 102 }, { from, 100 }, { to, 100 }, { to, 98 } } });
    }
    Geometry g = routed(graph, lines);
    separate_parallel_lines(g, graph, { }, 2);
    EXPECT_FALSE(any_shared_track(g));
    EXPECT_EQ(tracks_near(g, 100, 1.5), (std::set<double> { 99, 101 }));
}

TEST(ParallelLines, CarriesALabelWithItsRunAndKeepsThePointsAsRouted)
{
    LayoutGraph graph;
    Geometry g = routed(graph,
        { { "a->d", { { 0, 100 }, { 400, 100 } } },
            { "a->b", { { 0, 100 }, { 200, 100 }, { 200, 200 } } } });
    EdgeRoute labelled = *g.edges.find("a->d");
    labelled.label = Box { 180, 92, 40, 16 };
    g.edges.set("a->d", labelled);
    separate_parallel_lines(g, graph, { }, 2);
    EXPECT_EQ(g.edges.find("a->d")->label, (Box { 180, 91, 40, 16 }));
    EXPECT_EQ(g.edges.find("a->d")->routed, (std::vector<Point> { { 0, 100 }, { 400, 100 } }));
}

TEST(ParallelLines, LeavesSlantedRunsAndDoesNothingWithoutAGap)
{
    LayoutGraph graph;
    Geometry g = routed(graph,
        { { "a->d", { { 0, 100 }, { 400, 100 } } },
            { "a->b", { { 0, 100 }, { 200, 100 }, { 200, 200 } } },
            { "c->b", { { 250, -50 }, { 150, 250 } } } });
    const Geometry before = g;
    separate_parallel_lines(g, graph, { }, 0);
    for (const auto& id : { "a->d", "a->b", "c->b" }) {
        EXPECT_EQ(points_of(g, id), points_of(before, id)) << id;
    }
    separate_parallel_lines(g, graph, { }, 2);
    EXPECT_EQ(points_of(g, "c->b"), points_of(before, "c->b"));
    EXPECT_TRUE(g.edges.find("c->b")->routed.empty());
}

TEST(ParallelLines, KeepsTheStubsOfAPerpendicularLine)
{
    // a->b leaves a's right side on a 16 px stub and enters b's top on one, each in line with the
    // run next to it: the stubs' tips stay points of the line, so the stubs are still its first
    // and last segments.
    LayoutGraph graph;
    Geometry g = routed(graph,
        { { "a->d", { { 0, 100 }, { 400, 100 } } },
            { "a->b", { { 0, 100 }, { 16, 100 }, { 200, 100 }, { 200, 184 }, { 200, 200 } } } });
    EdgeRoute stubbed = *g.edges.find("a->b");
    stubbed.stubs = true;
    g.edges.set("a->b", stubbed);
    separate_parallel_lines(g, graph, { }, 2);
    const EdgeRoute& ab = *g.edges.find("a->b");
    EXPECT_TRUE(ab.stubs);
    ASSERT_EQ(ab.points.size(), 5u);
    EXPECT_EQ(ab.points[1].x, 16);
    EXPECT_EQ(ab.points[3].y, 184);
    EXPECT_NE(ab.points[2].y, 100); // spread
}

TEST(ParallelLines, MovesTheStubsOfAPerpendicularLineSquareToItsTrackWithIt)
{
    // a->b leaves the bottom of a on a 16 px stub, runs along y = 66 and goes back up into b on
    // another: the spread lengthens or shortens the stubs, and adds no point to the line.
    LayoutGraph graph;
    Geometry g;
    g.nodes.set("a", box(50, 0, 100, 50));
    g.nodes.set("b", box(250, 0, 100, 50));
    g.nodes.set("c", box(0, 41, 20, 50));
    g.nodes.set("d", box(400, 41, 20, 50));
    graph.edges.push_back({ "a->b", "a", "b", std::nullopt, std::nullopt, std::nullopt });
    graph.edges.push_back({ "c->d", "c", "d", std::nullopt, std::nullopt, std::nullopt });
    g.edges.set("a->b",
        EdgeRoute { { { 100, 50 }, { 100, 66 }, { 300, 66 }, { 300, 50 } }, std::nullopt, true });
    g.edges.set("c->d", EdgeRoute { { { 20, 66 }, { 400, 66 } }, std::nullopt });
    separate_parallel_lines(g, graph, { }, 2);
    const auto ab = points_of(g, "a->b");
    ASSERT_EQ(ab.size(), 4u);
    EXPECT_NE(ab[1].y, 66);
    EXPECT_EQ(ab[1].y, ab[2].y);
}

TEST(ParallelLines, KeepsAnEndWhoseRunLiesAlongItsBoxsSide)
{
    // a->c leaves a's right side straight up along it: moved across its track, its end would go
    // into a, so it stays, and d->c's run on the same track moves beside it.
    LayoutGraph graph;
    Geometry g = routed(graph,
        { { "a->c", { { 0, 120 }, { 0, -80 }, { 250, -80 } } },
            { "d->c", { { 400, 140 }, { 0, 140 }, { 0, -75 }, { 250, -75 } } } });
    separate_parallel_lines(g, graph, { }, 4);
    EXPECT_EQ(points_of(g, "a->c"), (std::vector<Point> { { 0, 120 }, { 0, -80 }, { 250, -80 } }));
    EXPECT_NE(points_of(g, "d->c")[1].x, 0);
}

TEST(ParallelLines, KeepsEndsAtAPortWithNoBox)
{
    // A port the layout does not place (a loop's limits) has no box: its ends stay, and do not
    // move along its owner's side instead.
    LayoutGraph graph;
    Geometry g = routed(graph,
        { { "a->d", { { 0, 100 }, { 400, 100 } } },
            { "a->b", { { 0, 100 }, { 200, 100 }, { 200, 200 } } } });
    graph.edges[0].source_port = "out";
    graph.edges[1].source_port = "out";
    separate_parallel_lines(g, graph, { }, 2);
    EXPECT_EQ(points_of(g, "a->d"), (std::vector<Point> { { 0, 100 }, { 400, 100 } }));
    EXPECT_EQ(
        points_of(g, "a->b"), (std::vector<Point> { { 0, 100 }, { 200, 100 }, { 200, 200 } }));
}

TEST(ParallelLines, SpreadsLinesOutOfOnePortAcrossItsSide)
{
    // Both lines leave port "out", 14 px high on a's right side, from the middle of its outer side.
    LayoutGraph graph;
    Geometry g = routed(graph,
        { { "a->d", { { 7, 100 }, { 400, 100 } } },
            { "a->b", { { 7, 100 }, { 200, 100 }, { 200, 200 } } } });
    g.nodes.set("out", box(-7, 93, 14, 14));
    graph.edges[0].source_port = "out";
    graph.edges[1].source_port = "out";
    separate_parallel_lines(g, graph, { }, 4);
    EXPECT_EQ(points_of(g, "a->d"), (std::vector<Point> { { 7, 98 }, { 400, 98 } }));
    EXPECT_EQ(
        points_of(g, "a->b"), (std::vector<Point> { { 7, 102 }, { 200, 102 }, { 200, 200 } }));
}

TEST(ParallelLines, LeavesABundleWithTwoEndsAtAPortTooSmallForItAsRouted)
{
    // Even squeezed to 2 px apart, the two ends would lie on the corners of a port 2 px high, not
    // on its side.
    LayoutGraph graph;
    Geometry g = routed(graph,
        { { "a->d", { { 1, 100 }, { 400, 100 } } },
            { "a->b", { { 1, 100 }, { 200, 100 }, { 200, 200 } } } });
    g.nodes.set("out", box(-1, 99, 2, 2));
    graph.edges[0].source_port = "out";
    graph.edges[1].source_port = "out";
    separate_parallel_lines(g, graph, { }, 4);
    EXPECT_EQ(points_of(g, "a->d"), (std::vector<Point> { { 1, 100 }, { 400, 100 } }));
    EXPECT_EQ(
        points_of(g, "a->b"), (std::vector<Point> { { 1, 100 }, { 200, 100 }, { 200, 200 } }));
}

TEST(ParallelLines, SqueezesLinesOutOfAPortTooSmallForThemAGapApart)
{
    // Five lines 4 px apart take 16 px, more than port "out" is high: 3 px apart they fit.
    LayoutGraph graph;
    std::vector<std::pair<std::string, std::vector<Point>>> lines;
    for (int i = 0; i < 5; ++i) {
        const double far = 100 + 40.0 * i;
        lines.push_back({ "a->" + std::to_string(i), { { 7, 100 }, { far, 100 }, { far, 300 } } });
    }
    Geometry g = routed(graph, lines);
    g.nodes.set("out", box(-7, 93, 14, 14));
    for (auto& e : graph.edges) {
        e.source_port = "out";
    }
    separate_parallel_lines(g, graph, { }, 4);
    std::set<double> ys;
    for (int i = 0; i < 5; ++i) {
        ys.insert(points_of(g, "a->" + std::to_string(i)).front().y);
    }
    EXPECT_EQ(ys, (std::set<double> { 94, 97, 100, 103, 106 }));
}

namespace {

    /// Proper crossings between the segments of different lines.
    int crossings(const Geometry& g)
    {
        auto cross = [](Point o, Point a, Point b) {
            return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
        };
        auto proper = [&](Point a, Point b, Point c, Point d) {
            const double d1 = cross(c, d, a), d2 = cross(c, d, b), d3 = cross(a, b, c),
                         d4 = cross(a, b, d);
            return ((d1 > 1e-6 && d2 < -1e-6) || (d1 < -1e-6 && d2 > 1e-6))
                && ((d3 > 1e-6 && d4 < -1e-6) || (d3 < -1e-6 && d4 > 1e-6));
        };
        const auto ids = g.edges.keys();
        int n = 0;
        for (std::size_t i = 0; i < ids.size(); ++i) {
            for (std::size_t j = i + 1; j < ids.size(); ++j) {
                const auto& p = g.edges.find(ids[i])->points;
                const auto& q = g.edges.find(ids[j])->points;
                for (std::size_t s = 1; s < p.size(); ++s) {
                    for (std::size_t t = 1; t < q.size(); ++t) {
                        if (proper(p[s - 1], p[s], q[t - 1], q[t])) {
                            ++n;
                        }
                    }
                }
            }
        }
        return n;
    }

    /// Box c with port p on its top side, and boxes 24 px square above it at `xs`, each joined to
    /// p at right angles, or by a `perpendicular` line for those in `perpendicular` (from 1).
    std::string port_fan(const std::vector<int>& xs, const std::vector<int>& perpendicular)
    {
        std::string text;
        for (std::size_t i = 1; i <= xs.size(); ++i) {
            const bool square
                = std::ranges::find(perpendicular, static_cast<int>(i)) != perpendicular.end();
            text += "style l" + std::to_string(i) + " {\n  edgeStyle "
                + (square ? "perpendicular" : "orthogonalEdgeStyle") + "\n}\n";
        }
        text += "model {\n  c = process \"C\" {\n    p = port \"P\"\n  }\n";
        for (std::size_t i = 1; i <= xs.size(); ++i) {
            const auto n = std::to_string(i);
            text += "  i" + n + " = process \"" + n + "\"\n  l" + n + " = c.p -> i" + n + "\n";
        }
        text += "}\nview v {\n  include *\n  layout fixed\n  pin c at 20, 40 size 136, 52\n"
                "  pin c.p at 61, -7\n";
        for (std::size_t i = 1; i <= xs.size(); ++i) {
            text += "  pin i" + std::to_string(i) + " at " + std::to_string(xs[i - 1])
                + ", -40 size 24, 24\n";
        }
        return text + "}\n";
    }

} // namespace

TEST(ParallelLines, TurnsLinesOutOfOnePortInTheOrderTheyReachOut)
{
    // Lines 1 and 4 slant out of their stubs to the outer boxes, 2 and 3 turn at right angles to
    // the inner ones: these turn past the stubs' tips, so none crosses another.
    Geometry g = lay_out(port_fan({ 20, 50, 100, 132 }, { 1, 4 }), "v");
    EXPECT_EQ(crossings(g), 0);
    EXPECT_FALSE(any_shared_track(g));
    // Line 5, at right angles, reaches further than the slanted line 1: it turns before line 1's
    // stub ends.
    Geometry five = lay_out(port_fan({ 20, 50, 100, 132, -20 }, { 1, 4 }), "v");
    EXPECT_EQ(crossings(five), 0);
    EXPECT_FALSE(any_shared_track(five));
}

TEST(ParallelLines, SpreadsLinesAtAPortOfAnyShapeAlongItsBox)
{
    // Lines end on a port's bounding box, so a diamond or round port spreads them as a square one
    // does; only an element that is not a port holds its lines on its outline.
    std::string text = port_fan({ -40, 0, 160, 200 }, { });
    // The size is written because a port's own size depends on its shape.
    text.insert(text.rfind('}'), "  size c.p 14, 14\n");
    const Geometry square = lay_out(text, "v");
    ASSERT_FALSE(any_shared_track(square));
    const Box* square_port = square.nodes.find("c.p");
    ASSERT_NE(square_port, nullptr);
    for (const std::string shape : { "rhombus", "circle", "ellipse" }) {
        const Geometry g = lay_out("style c.p {\n  shape " + shape + "\n}\n" + text, "v");
        const Box* port = g.nodes.find("c.p");
        ASSERT_NE(port, nullptr) << shape;
        EXPECT_EQ(*port, *square_port) << shape;
        for (const auto& id : square.edges.keys()) {
            EXPECT_EQ(points_of(g, id), points_of(square, id)) << shape << " " << id;
        }
    }
}

TEST(ParallelLines, SpreadsLinesIntoADiamondPortInALayeredView)
{
    Geometry g = lay_out("model {\n  a = process \"A\"\n  b = process \"B\"\n"
                         "  c = process \"C\" {\n    p = port \"\"\n  }\n"
                         "  a -> c.p\n  b -> c.p\n}\n"
                         "style c.p {\n  shape rhombus\n}\n"
                         "view v {\n  include *\n  size c.p 20, 20\n}\n",
        "v");
    ASSERT_EQ(g.edges.keys().size(), 2u);
    EXPECT_FALSE(any_shared_track(g));
}

TEST(ParallelLines, WidensAPortForMoreLinesThanItHoldsSqueezed)
{
    // A 14 px port holds seven lines 2 px apart; with eight it grows to 16 px along its side.
    Geometry seven = lay_out(port_fan({ -80, -40, 0, 40, 80, 120, 160 }, { }), "v");
    EXPECT_EQ(seven.nodes.find("c.p")->width, 14);
    EXPECT_FALSE(any_shared_track(seven));
    Geometry eight = lay_out(port_fan({ -80, -40, 0, 40, 80, 120, 160, 200 }, { }), "v");
    const Box* p = eight.nodes.find("c.p");
    ASSERT_NE(p, nullptr);
    EXPECT_EQ(p->width, 16);
    EXPECT_EQ(p->height, 14);
    EXPECT_FALSE(any_shared_track(eight));
    for (const auto& id : eight.edges.keys()) {
        const Point end = eight.edges.find(id)->points.front();
        EXPECT_GT(end.x, p->x) << id;
        EXPECT_LT(end.x, p->x + p->width) << id;
    }
}

TEST(ParallelLines, KeepsAPortsWrittenSizeAndItsSizeInATree)
{
    // A port whose size is written, by `size` or by its pin, keeps it, its lines squeezed as close
    // as they fit or left as routed; so does one in a tree, which spreads no lines.
    const std::vector<int> xs { -80, -40, 0, 40, 80, 120, 160, 200 };
    std::string text = port_fan(xs, { });
    text.insert(text.rfind('}'), "  size c.p 10, 10\n");
    Geometry sized = lay_out(text, "v");
    const Box* p = sized.nodes.find("c.p");
    ASSERT_NE(p, nullptr);
    EXPECT_EQ(p->width, 10);
    EXPECT_EQ(p->height, 10);
    std::string by_pin = port_fan(xs, { });
    by_pin.replace(by_pin.find("pin c.p at 61, -7"), 17, "pin c.p at 61, -6 size 12, 12");
    Geometry pinned = lay_out(by_pin, "v");
    const Box* q = pinned.nodes.find("c.p");
    ASSERT_NE(q, nullptr);
    EXPECT_EQ(*q, (Box { 81, 34, 12, 12 }));
    std::string tree = port_fan(xs, { });
    tree.replace(tree.find("layout fixed"), 12, "layout tree");
    Geometry in_tree = lay_out(tree, "v");
    const Box* t = in_tree.nodes.find("c.p");
    ASSERT_NE(t, nullptr);
    EXPECT_EQ(t->width, 14);
}

TEST(ParallelLines, KeepsAWidenedPortWhereItsPinPutsIt)
{
    // The pin is the top left of the port as drawn. Pinned off its owner's side, a widened port
    // goes back onto it; pinned where it was then drawn, as a drag writes it, it stays there.
    const std::vector<int> xs { -80, -40, 0, 40, 80, 120, 160, 200 };
    std::string off = port_fan(xs, { });
    off.replace(off.find("pin c.p at 61, -7"), 17, "pin c.p at 61, -30");
    const Box drawn = *lay_out(off, "v").nodes.find("c.p");
    EXPECT_EQ(drawn, (Box { 81, 33, 16, 14 }));
    std::string again = port_fan(xs, { });
    again.replace(again.find("pin c.p at 61, -7"), 17,
        "pin c.p at " + std::to_string(static_cast<int>(drawn.x) - 20) + ", "
            + std::to_string(static_cast<int>(drawn.y) - 40));
    EXPECT_EQ(*lay_out(again, "v").nodes.find("c.p"), drawn);
}

TEST(Ports, DetoursAPerpendicularLineToTheSideItReachesBest)
{
    // The line to i3, below and to the right of c, would leave the port up and round c's right
    // side to i3's left side, which faces c: it goes round to i3's top instead, with two bends.
    const std::string text = port_fan({ 20, 50, 180 }, { 3 });
    Geometry g = lay_out(
        text.substr(0, text.rfind("pin i3")) + "pin i3 at 180, 100 size 24, 24\n}\n", "v");
    const auto pts = points_of(g, "l3");
    ASSERT_GE(pts.size(), 2u);
    EXPECT_EQ(pts.back(), (Point { 192, 100 }));
    // Its stubs, and two bends between them.
    EXPECT_EQ(pts.size(), 6u);
    EXPECT_TRUE(g.edges.find("l3")->stubs);
}

TEST(ParallelLines, LaysOutNoTwoLinesOnOneTrack)
{
    // Lines out of one box to a row of four share a trunk as the layered engine routes them, and
    // two fixed lines whose written bends put them on one track.
    Geometry layered = lay_out(R"(model {
  a = process "A"
  b = process "B"
  c = process "C"
  d = process "D"
  e = process "E"
  a -> b
  a -> c
  a -> d
  a -> e
  b -> e
}
view v { include * }
)",
        "v");
    EXPECT_FALSE(any_shared_track(layered));
    // Four lines out of one port, to boxes pinned on either side below it.
    Geometry port = lay_out(R"(model {
  c = process "C" {
    p = port "P"
  }
  i1 = process "I1"
  i2 = process "I2"
  i3 = process "I3"
  i4 = process "I4"
  c.p -> i1
  c.p -> i2
  c.p -> i3
  c.p -> i4
}
view v {
  include *
  size c 260, 80
  pin c at 4, 80
  pin i3 at -200, 220
  pin i1 at 20, 260
  pin i2 at 160, 260
  pin i4 at 360, 220
}
)",
        "v");
    EXPECT_FALSE(any_shared_track(port));
    // Each line leaves from the port's bottom side, within it.
    const Box* p = port.nodes.find("c.p");
    ASSERT_NE(p, nullptr);
    for (const auto& id : port.edges.keys()) {
        const Point end = port.edges.find(id)->points.front();
        EXPECT_NEAR(end.y, p->y + p->height, 0.5) << id;
        EXPECT_GT(end.x, p->x) << id;
        EXPECT_LT(end.x, p->x + p->width) << id;
    }
    Geometry fixed = lay_out(R"(model {
  a = process "A"
  b = process "B"
  c = process "C"
  ab = a -> b
  ac = a -> c
}
view v {
  include *
  layout fixed
  pin a at 0, 75 size 100, 50
  pin b at 300, 275 size 100, 50
  pin c at 300, 375 size 100, 50
  route ab via 200, 100 200, 300
  route ac via 200, 100 200, 400
}
)",
        "v");
    EXPECT_FALSE(any_shared_track(fixed));
    ASSERT_GE(fixed.edges.find("ab")->routed.size(), 2u);
    EXPECT_EQ(fixed.edges.find("ab")->routed[1], (Point { 200, 100 }));
}

TEST(LabelAnchor, ReadsDrawiosLabelKeysFromAStyle)
{
    EXPECT_FALSE(label_anchor_of(std::nullopt));
    EXPECT_FALSE(label_anchor_of(Style { { "endArrow", "open" } }));
    EXPECT_EQ(label_anchor_of(Style { { "labelAt", "0.25" } }),
        (LabelAnchor { 0.25, 0, { 0, 0 }, { 0.5, 0.5 } }));
    EXPECT_EQ(label_anchor_of(Style { { "labelAt", "-0.5,5" }, { "labelOffset", "3,-4" },
                  { "align", "left" }, { "verticalAlign", "bottom" } }),
        (LabelAnchor { -0.5, 5, { 3, -4 }, { 0, 1 } }));
    // Past the ends, along stays on the line; a bad value is ignored.
    EXPECT_EQ(label_anchor_of(Style { { "labelAt", "7" } })->along, 1);
    EXPECT_EQ(label_anchor_of(
                  Style { { "labelAt", "x" }, { "align", "right" }, { "verticalAlign", "top" } }),
        (LabelAnchor { 0, 0, { 0, 0 }, { 1, 0 } }));
}

TEST(LabelAnchor, PlacesTheLabelAlongTheRouteByLength)
{
    const std::vector<Point> line { { 0, 0 }, { 100, 0 } };
    EXPECT_EQ(label_at(line, { 40, 10 }, LabelAnchor { }), (Box { 30, -5, 40, 10 }));
    // A quarter of the way, above the line with draw.io's 2 px spacing.
    EXPECT_EQ(label_at(line, { 40, 10 }, LabelAnchor { -0.5, 0, { 0, 0 }, { 0.5, 1 } }),
        (Box { 5, -12, 40, 10 }));
    // AWAY goes to the left of the direction of travel: up on a line to the right, right on one
    // going down. Halfway along a loop out and back is on its middle leg.
    EXPECT_EQ(label_at(line, { 40, 10 }, LabelAnchor { 0, 5, { 0, 0 }, { 0.5, 0.5 } }),
        (Box { 30, -10, 40, 10 }));
    const std::vector<Point> loop { { 0, 0 }, { 30, 0 }, { 30, 30 }, { 10, 30 } };
    EXPECT_EQ(label_at(loop, { 40, 10 }, LabelAnchor { 0, 5, { 1, 2 }, { 0, 0.5 } }),
        (Box { 38, 7, 40, 10 }));
    // At the ends, and on a route of one point.
    EXPECT_EQ(label_at(loop, { 40, 10 }, LabelAnchor { 1, 0, { 0, 0 }, { 0.5, 0.5 } }),
        (Box { -10, 25, 40, 10 }));
    EXPECT_EQ(label_at({ { 7, 8 } }, { 40, 10 }, LabelAnchor { }), (Box { -13, 3, 40, 10 }));
}

TEST(LabelSpot, PutsTheLabelHalfwayOrPastAnEnd)
{
    auto close_to = [](const Box& got, const Box& want) {
        return std::fabs(got.x - want.x) < 1e-9 && std::fabs(got.y - want.y) < 1e-9
            && got.width == want.width && got.height == want.height;
    };
    const std::vector<Point> line { { 0, 0 }, { 200, 0 } };
    EXPECT_TRUE(close_to(label_at_spot(line, { 40, 10 }, LabelSpot::Middle), { 80, -5, 40, 10 }));
    // 24 px past the end, and half the label's length along the line.
    EXPECT_TRUE(close_to(label_at_spot(line, { 40, 10 }, LabelSpot::Start), { 24, -5, 40, 10 }));
    EXPECT_TRUE(close_to(label_at_spot(line, { 40, 10 }, LabelSpot::End), { 136, -5, 40, 10 }));
    // Down a vertical end segment the label's height is its length along the line.
    const std::vector<Point> bent { { 0, 0 }, { 0, 100 }, { 100, 100 } };
    EXPECT_TRUE(close_to(label_at_spot(bent, { 40, 10 }, LabelSpot::Start), { -20, 24, 40, 10 }));
    // Halfway along a line too short to clear its end.
    const std::vector<Point> shorter { { 0, 0 }, { 60, 0 } };
    EXPECT_TRUE(close_to(label_at_spot(shorter, { 40, 10 }, LabelSpot::End), { 10, -5, 40, 10 }));
}

TEST(LabelSpot, EveryLayoutPutsTheLabelWhereLabelAtSays)
{
    // The line from a to b runs past m, so it is long enough to clear its end.
    const std::string model = R"(model {
  a = process "A"
  m = process "M"
  b = process "B"
  a -> m
  m -> b
  ab = a -> b "goes"
}
style ab { labelAt end }
)";
    for (const char* view : { "view v {\n  include *\n}\n",
             "view v {\n  include *\n  layout fixed\n  pin a at 0, 0\n  pin m at 200, 200\n"
             "  pin b at 0, 400\n}\n" }) {
        const Geometry g = lay_out(model + view, "v");
        const EdgeRoute* route = g.edges.find("ab");
        ASSERT_TRUE(route && route->label) << view;
        const Box& label = *route->label;
        // Placed on the route as it is drawn, after every other step.
        EXPECT_EQ(
            label, label_at_spot(route->points, { label.width, label.height }, LabelSpot::End))
            << view;
        // And not halfway: near the target.
        const Point end = route->points.back();
        EXPECT_LT(
            std::hypot(label.x + label.width / 2 - end.x, label.y + label.height / 2 - end.y), 60)
            << view;
    }
}

TEST(LabelSpot, AWordIsNoDrawioAnchorAndTheLaterBlockWins)
{
    Style word;
    word.set("labelAt", "end");
    EXPECT_EQ(label_anchor_of(word), std::nullopt);
    word.set("align", "left");
    const auto aligned = label_anchor_of(word);
    ASSERT_TRUE(aligned);
    EXPECT_EQ(aligned->along, 0);
    EXPECT_EQ(aligned->side.x, 0);
    // Of two blocks that name the line, the later says where the label goes.
    const Geometry g = lay_out(R"(theme drawio
model {
  a = process "A"
  b = process "B"
  ab = a -> b "goes" prop "drawio.id" "e"
}
style ab { labelAt end }
view v {
  include *
  layout fixed
  pin a at 0, 0
  pin b at 0, 400
}
style ab { labelAt -0.5 }
)",
        "v");
    const EdgeRoute* route = g.edges.find("ab");
    ASSERT_TRUE(route && route->label);
    const Box& label = *route->label;
    EXPECT_EQ(label,
        label_at(route->points, { label.width, label.height },
            LabelAnchor { -0.5, 0, { 0, 0 }, { 0.5, 0.5 } }));
}

TEST(LabelSpot, ALinesAlignSaysTheSideOfItsSpotUnderAnyTheme)
{
    const std::string rest = R"(model {
  a = process "A"
  b = process "B"
  ab = a -> b "goes" tag "line"
}
style relationship tag "line" { align left verticalAlign bottom }
style ab { labelAt -0.5 }
view v {
  include *
  layout fixed
  pin a at 0, 0
  pin b at 0, 400
}
)";
    for (const char* theme : { "", "theme mono\n", "theme drawio\n" }) {
        const Geometry g = lay_out(theme + rest, "v");
        const EdgeRoute* route = g.edges.find("ab");
        ASSERT_TRUE(route && route->label) << theme;
        EXPECT_EQ(*route->label,
            label_at(route->points, { route->label->width, route->label->height },
                LabelAnchor { -0.5, 0, { 0, 0 }, { 0, 1 } }))
            << theme;
    }
}

TEST(LabelSpot, AnAlignAloneGivesNoSpotAndAnOffsetMovesTheLabelFromAWordsSpot)
{
    const std::string rest = R"(model {
  a = process "A"
  b = process "B"
  ab = a -> b "goes"
}
view v {
  include *
  layout fixed
  pin a at 0, 0
  pin b at 700, 200
  route ab via 600, 50
}
)";
    const auto label = [&](const std::string& blocks, int warnings = 0) {
        const Geometry g = lay_out(rest + blocks, "v", warnings);
        const EdgeRoute* route = g.edges.find("ab");
        return route && route->label ? *route->label : Box { };
    };
    EXPECT_EQ(label("style relationship { align left verticalAlign middle }"), label(""));
    // A word that places no line's label gives no spot either.
    EXPECT_EQ(label("style relationship { labelAt inside align left }", 1), label(""));
    Box moved = label("style relationship { labelAt end }");
    EXPECT_NE(moved, label(""));
    moved.x += 5;
    moved.y += 30;
    EXPECT_EQ(label("style relationship { labelAt end }\nstyle ab { labelOffset 5, 30 }"), moved);
    EXPECT_EQ(label("style ab { labelAt end labelOffset 5, 30 }"), moved);
    // Its left side at the spot instead of its middle, 2 px off.
    moved.x += moved.width / 2 + 2;
    EXPECT_EQ(label("style ab { labelAt end labelOffset 5, 30 align left }"), moved);
    moved.x -= 5;
    moved.y -= 30;
    EXPECT_EQ(label("style relationship { labelAt end align left }"), moved);
}

TEST(LabelSpot, AWideBlocksAlignReachesALineWithADrawioLook)
{
    const auto label = [](const std::string& blocks) {
        const Geometry g = lay_out("theme drawio\n" + blocks + R"(model {
  a = process "A"
  b = process "B"
  ab = a -> b "goes" tag "t"
}
style relationship tag "t" { stroke red edgeStyle none }
view v {
  include *
  layout fixed
  pin a at 0, 0
  pin b at 700, 0
}
)",
            "v");
        const EdgeRoute* route = g.edges.find("ab");
        return route && route->label ? *route->label : Box { };
    };
    Box moved = label("style relationship { labelAt end }\n");
    moved.x -= moved.width / 2 + 2;
    EXPECT_EQ(label("style relationship { labelAt end align right }\n"), moved);
    // It is drawn as draw.io draws it: with no spot, beside the line's middle.
    moved = label("");
    moved.x -= moved.width / 2 + 2;
    EXPECT_EQ(label("style relationship { align right }\n"), moved);
}

TEST(LabelSpot, ABlocksWordWinsOverDrawioNumbersOutsideAFixedView)
{
    const Geometry g = lay_out(R"(theme drawio
model {
  a = process "A"
  m = process "M"
  b = process "B"
  a -> m
  m -> b
  ab = a -> b "goes" prop "drawio.id" "e"
}
style ab { labelAt end }
view v {
  include *
}
style ab { labelAt -0.5 }
)",
        "v");
    const EdgeRoute* route = g.edges.find("ab");
    ASSERT_TRUE(route && route->label);
    const Box& label = *route->label;
    EXPECT_EQ(label, label_at_spot(route->points, { label.width, label.height }, LabelSpot::End));
}

TEST(PortNames, InsideNamesMakeRoomInTheOwner)
{
    const std::string model = R"(model {
  a = component "A" {
    w = port "Westerly"
    n = port "North"
  }
}
view v {
  include *
}
style a.w { side west }
style a.n { side north }
)";
    const Geometry outside = lay_out(model, "v");
    const Geometry inside
        = lay_out(model + "style a.w { labelAt inside }\nstyle a.n { labelAt inside }\n", "v");
    const Box* before = outside.nodes.find("a");
    const Box* after = inside.nodes.find("a");
    ASSERT_TRUE(before && after);
    EXPECT_GT(after->width, before->width + 100); // the name on both sides of the middle
    EXPECT_GT(after->height, before->height + 20); // a line under the north port
    // A written size stays as written.
    const Geometry sized = lay_out(
        model + "style a.w { labelAt inside }\nview s {\n  include *\n  size a 300, 100\n}\n", "s");
    ASSERT_TRUE(sized.nodes.find("a"));
    EXPECT_EQ(sized.nodes.find("a")->width, 300);
}

TEST(FixedLayout, KeepsPinsWrapsContainersAndReportsUnmetHints)
{
    auto g = lay_out(R"(model {
  sys = system "System" {
    a = process "A"
    b = process "B"
  }
  c = process "C"
  d = process "D"
  sys.a -> sys.b "go"
}
view v {
  include *
  layout fixed
  pin sys.a at 10, 20 size 100, 40
  pin sys.b at 200, 20
  pin d at 0, 30 size 60, 40
  pin c below sys.a
}
)",
        "v");
    // The container has no pin: it goes in the row below everything pinned, and its children are
    // pinned from its corner.
    const Box& sys = *g.nodes.find("sys");
    const Box &a = *g.nodes.find("sys.a"), &b = *g.nodes.find("sys.b");
    EXPECT_EQ(sys.y, 30 + 40 + 40);
    EXPECT_EQ(a, (Box { sys.x + 10, sys.y + 20, 100, 40 }));
    EXPECT_EQ(b.x, sys.x + 200);
    // It holds them with 20 px padding, and keeps its corner.
    EXPECT_EQ(sys.width, 200 + b.width + 20);
    EXPECT_EQ(sys.height, 20 + std::max(a.height, b.height) + 20);
    // `c` is pinned relative to another box, which a fixed layout does not place by: it goes in
    // that row too, and the hint is reported.
    EXPECT_EQ(g.nodes.find("c")->y, sys.y);
    ASSERT_EQ(g.ignored_hints.size(), 1u);
    EXPECT_TRUE(std::holds_alternative<PinHint>(g.ignored_hints.front()));
    const EdgeRoute* edge = g.edges.find("sys.a->sys.b");
    ASSERT_NE(edge, nullptr);
    EXPECT_EQ(edge->points.front().x, a.x + 100); // leaves `a` on its right side
    EXPECT_TRUE(edge->label.has_value());
}

TEST(FixedLayout, LinesCrossAGroupTheirEndsAreNotIn)
{
    // Three lanes, pinned as draw.io draws them: their members are `in` them, and a line from the
    // lane above to the lane below crosses the middle one, as a line crosses a container's outline,
    // without going round it.
    auto g = lay_out(R"(model {
  top = process "Top"
  middle = process "Middle"
  bottom = process "Bottom"
  a = process "A" in top
  left = process "Left" in middle
  right = process "Right" in middle
  b = process "B" in bottom
  down = a -> b
}
style down { edgeStyle elbowEdgeStyle }
view v {
  include *
  layout fixed
  pin top at -250, -30 size 600, 110
  pin middle at -250, 120 size 600, 110
  pin bottom at -250, 270 size 600, 110
  pin a at 0, 0 size 100, 50
  pin left at -200, 150 size 100, 50
  pin right at 200, 150 size 100, 50
  pin b at 0, 300 size 100, 50
}
)",
        "v");
    const Box& middle = *g.nodes.find("middle");
    ASSERT_LT(middle.x, 50);
    ASSERT_GT(middle.x + middle.width, 50);
    const EdgeRoute* edge = g.edges.find("down");
    ASSERT_NE(edge, nullptr);
    ASSERT_GE(edge->points.size(), 2u);
    for (const Point& p : edge->points) {
        EXPECT_EQ(p.x, 50);
    }
}

namespace {

    /// Two 40×40 boxes and one line from `a` to `b` at right angles, with `route` as its route
    /// hint. `imported` draws it with the drawio theme.
    Geometry right_angled(const std::string& route, bool imported)
    {
        const std::string line
            = imported ? R"(  a_b = a -> b tag "bent" prop "drawio.id" "e")" : "  a_b = a -> b";
        return lay_out(std::string(imported ? "theme drawio\n" : "") + R"(model {
  a = process "A"
  b = process "B"
)" + line + R"(
}
)"
                + (imported ? "style relationship tag \"bent\" { edgeStyle orthogonalEdgeStyle }\n"
                            : "style relationship { edgeStyle orthogonalEdgeStyle }\n")
                +
                R"(view v {
  include *
  layout fixed
  pin a at 0, 0 size 40, 40
  pin b at 300, 200 size 40, 40
  route a_b )" + route
                + R"(
}
)",
            "v");
    }

} // namespace

TEST(FixedLayout, BendsAnImportedLineThroughItsWaypointsAsDrawioDoes)
{
    auto points_of = [](const Geometry& g) {
        const EdgeRoute* route = g.edges.find("a_b");
        return route ? route->points : std::vector<Point> { };
    };
    // Each waypoint sets one segment, and the segments alternate: the first waypoint is level with
    // the source, so the first segment runs across to its x, the next down to its y.
    EXPECT_EQ(points_of(right_angled("via 100, 20 100, 220", true)),
        (std::vector<Point> { { 40, 20 }, { 100, 20 }, { 100, 220 }, { 300, 220 } }));
    // A waypoint on a fixed exit says nothing of the direction, and is the only one: the target
    // decides, and the line runs across and then down into the target's top.
    EXPECT_EQ(points_of(right_angled("via 40, 20 from 1, 0.5", true)),
        (std::vector<Point> { { 40, 20 }, { 320, 20 }, { 320, 200 } }));
    const auto both_fixed = points_of(right_angled("via 40, 20 from 1, 0.5 to 0, 0.5", true));
    ASSERT_FALSE(both_fixed.empty());
    EXPECT_EQ(both_fixed.front(), (Point { 40, 20 }));
    EXPECT_EQ(both_fixed.back(), (Point { 300, 220 }));
    // The first waypoint in both of the source's channels says nothing either; the last is level
    // with the target, and working back from it, an odd count makes the first segment run down
    // and an even one across.
    const auto odd = points_of(right_angled("via 20, 20 150, 100 150, 220", true));
    EXPECT_NE(std::find(odd.begin(), odd.end(), Point { 150, 20 }), odd.end());
    const auto even = points_of(right_angled("via 20, 20 150, 220", true));
    EXPECT_NE(std::find(even.begin(), even.end(), Point { 20, 220 }), even.end());
}

TEST(FixedLayout, ANativeLineAtRightAnglesPassesThroughEachWaypoint)
{
    // As the canvas writes a dragged bend: the line goes through it.
    Geometry g = right_angled("via 100, 20 200, 220", false);
    const EdgeRoute* route = g.edges.find("a_b");
    ASSERT_NE(route, nullptr);
    EXPECT_NE(std::find(route->points.begin(), route->points.end(), Point { 200, 220 }),
        route->points.end());
}

TEST(FixedLayout, MeetsASideALineIsFixedToSquareToIt)
{
    auto points_of = [](const Geometry& g) {
        const EdgeRoute* route = g.edges.find("a_b");
        return route ? route->points : std::vector<Point> { };
    };
    // The last waypoint is above the target's right side: the line would come down along it. It
    // turns 20 out from the side instead and comes straight in, for an imported line and a native
    // one.
    for (bool imported : { true, false }) {
        const auto points = points_of(right_angled("via 100, 20 330, 100 to 1, 0.5", imported));
        ASSERT_GE(points.size(), 3u) << imported;
        EXPECT_EQ(points.back(), (Point { 340, 220 })) << imported;
        EXPECT_EQ(points[points.size() - 2], (Point { 360, 220 })) << imported;
        for (std::size_t i = 1; i < points.size(); ++i) {
            EXPECT_TRUE(points[i].x == points[i - 1].x || points[i].y == points[i - 1].y)
                << imported << " " << i;
        }
    }
    // A line already coming straight in is left as it is.
    const auto straight = points_of(right_angled("via 100, 20 100, 220 to 0, 0.5", true));
    ASSERT_GE(straight.size(), 2u);
    EXPECT_EQ(straight[straight.size() - 2], (Point { 100, 220 }));
    // So is the source end: leaving the top of `a` sideways turns up first.
    const auto out = points_of(right_angled("via 200, 20 from 0.5, 0", false));
    ASSERT_GE(out.size(), 2u);
    EXPECT_EQ(out.front(), (Point { 20, 0 }));
    EXPECT_EQ(out[1], (Point { 20, -20 }));
}

TEST(FixedLayout, ARightAngledLineGoesRoundTheBoxesFromAFixedEnd)
{
    // `m` stands between a (0..40) and b (300..340), and the ends are fixed to the sides `route`
    // says; the line has no bends of its own.
    auto points_of
        = [](const std::string& route) {
              const Geometry g = lay_out(R"(model {
  a = process "A"
  m = process "M"
  b = process "B"
  a_b = a -> b
}
style relationship { edgeStyle orthogonalEdgeStyle }
view v {
  include *
  layout fixed
  pin a at 0, 0 size 40, 40
  pin m at 120, -40 size 60, 120
  pin b at 300, 0 size 40, 40
  route a_b )" + route + "\n}\n",
                  "v");
              const EdgeRoute* line = g.edges.find("a_b");
              return line ? line->points : std::vector<Point> { };
          };
    struct Case {
        const char* route;
        std::optional<Point> from, to;
    };
    const std::vector<Box> boxes { { 0, 0, 40, 40 }, { 120, -40, 60, 120 }, { 300, 0, 40, 40 } };
    for (const Case& c : { Case { "from 1, 0.25", Point { 40, 10 }, { } },
             Case { "from 0, 0.25", Point { 0, 10 }, { } },
             Case { "from 0.5, 0", Point { 20, 0 }, { } },
             Case { "from 0.75, 1", Point { 30, 40 }, { } },
             Case { "to 1, 0.5", { }, Point { 340, 20 } },
             Case { "from 1, 0.25 to 0, 0.75", Point { 40, 10 }, Point { 300, 30 } },
             Case { "from 0, 0.5 to 1, 0.5", Point { 0, 20 }, Point { 340, 20 } },
             Case { "from 1, 0", Point { 40, 0 }, { } } }) {
        const auto points = points_of(c.route);
        ASSERT_GE(points.size(), 2u) << c.route;
        if (c.from) {
            EXPECT_EQ(points.front(), *c.from) << c.route;
        }
        if (c.to) {
            EXPECT_EQ(points.back(), *c.to) << c.route;
        }
        for (std::size_t i = 1; i < points.size(); ++i) {
            EXPECT_TRUE(points[i].x == points[i - 1].x || points[i].y == points[i - 1].y)
                << c.route << " " << i;
            for (const Box& b : boxes) {
                EXPECT_FALSE(b.crossed_by(points[i - 1], points[i])) << c.route << " " << i;
            }
        }
    }
    // From a place inside the box (a diamond's slope) it runs straight out of the box first, by the
    // nearer side across or the nearer one up or down, whichever leads towards the other end: b is
    // to the right.
    const auto slope = points_of("from 0.75, 0.25 to 0, 0.5");
    ASSERT_GE(slope.size(), 3u);
    EXPECT_EQ(slope.front(), (Point { 30, 10 }));
    EXPECT_GT(slope[1].x, 40);
    EXPECT_EQ(slope[1].y, 10);
    EXPECT_EQ(slope.back(), (Point { 300, 20 }));
    for (std::size_t i = 1; i < slope.size(); ++i) {
        EXPECT_FALSE(boxes[1].crossed_by(slope[i - 1], slope[i])) << i;
    }
    // On the side away from b, the line leaves up, not to the left.
    const auto away = points_of("from 0.25, 0.25 to 0.25, 0");
    ASSERT_GE(away.size(), 3u);
    EXPECT_EQ(away.front(), (Point { 10, 10 }));
    EXPECT_EQ(away[1].x, 10);
    EXPECT_LT(away[1].y, 0);
    EXPECT_EQ(away.back(), (Point { 310, 0 }));
    // Where both ways lead away from the other end, by the one that leads away less: up, although
    // that end is a little lower.
    const auto less = points_of("from 0.25, 0.25 to 0, 0.5");
    ASSERT_GE(less.size(), 3u);
    EXPECT_EQ(less.front(), (Point { 10, 10 }));
    EXPECT_EQ(less[1].x, 10);
    EXPECT_LT(less[1].y, 0);
}

TEST(FixedLayout, ARightAngledLineBetweenTouchingBoxesIsDrawnFromAFixedEnd)
{
    // No way out between the boxes, or hardly one: the line is short, it keeps out of both, and it
    // is there to be selected.
    const Box a { 0, 0, 80, 40 };
    for (const Point at : { Point { 80, 0 }, Point { 81, 0 }, Point { 84, 0 }, Point { 86, 0 },
             Point { 80, 10 }, Point { 84, 10 }, Point { 86, 10 } }) {
        const Box b { at.x, at.y, 80, 40 };
        for (const char* ends : { "from 1, 0.5 to 0, 0.5", "from 1, 0.5", "to 0, 0.5" }) {
            const std::string pin = std::to_string(static_cast<int>(at.x)) + ", "
                + std::to_string(static_cast<int>(at.y));
            const std::string shown = pin + " " + ends;
            const Geometry g = lay_out(std::string(R"(model {
  a = process "A"
  b = process "B"
  a_b = a -> b
}
style relationship { edgeStyle orthogonalEdgeStyle }
view v {
  include *
  layout fixed
  pin a at 0, 0 size 80, 40
  pin b at )") + pin + " size 80, 40\n  route a_b "
                    + ends + "\n}\n",
                "v");
            const EdgeRoute* line = g.edges.find("a_b");
            ASSERT_NE(line, nullptr);
            const auto& points = line->points;
            ASSERT_GE(points.size(), 2u) << shown;
            const bool from_fixed = ends[0] == 'f', to_fixed = shown.ends_with("to 0, 0.5");
            EXPECT_TRUE(from_fixed
                    ? points.front() == a.at({ 1, 0.5 })
                    : a.contains(points.front()) && !a.contains_strictly(points.front()))
                << shown;
            EXPECT_TRUE(to_fixed ? points.back() == b.at({ 0, 0.5 })
                                 : b.contains(points.back()) && !b.contains_strictly(points.back()))
                << shown;
            for (std::size_t i = 1; i < points.size(); ++i) {
                EXPECT_TRUE(points[i].x == points[i - 1].x || points[i].y == points[i - 1].y)
                    << shown << " " << i;
                EXPECT_FALSE(a.crossed_by(points[i - 1], points[i])) << shown << " " << i;
                EXPECT_FALSE(b.crossed_by(points[i - 1], points[i])) << shown << " " << i;
            }
        }
    }
    // Two diamonds whose slopes face each other over the shared side.
    const Geometry g = lay_out(R"(model {
  a = decision "A"
  b = decision "B"
  a_b = a -> b
}
style relationship { edgeStyle orthogonalEdgeStyle }
view v {
  include *
  layout fixed
  pin a at 0, 0 size 80, 40
  pin b at 80, 0 size 80, 40
  route a_b from 0.75, 0.25 to 0.25, 0.25
}
)",
        "v");
    EXPECT_EQ(g.edges.find("a_b")->points, (std::vector<Point> { { 60, 10 }, { 100, 10 } }));
}

TEST(FixedLayout, ALineFromAPortToAFixedEndWithNoRoomKeepsOutOfThePortsBox)
{
    // `p` is on the bottom of a, whose right side b touches: the end is on the side they share.
    const Geometry g = lay_out(R"(model {
  a = process "A" {
    p = port
  }
  b = process "B"
  line = a.p -> b
}
style relationship { edgeStyle orthogonalEdgeStyle }
style a.p { side south }
view v {
  include *
  layout fixed
  pin a at 0, 0 size 80, 40
  pin b at 80, 0 size 80, 40
  route line to 0, 0.5
}
)",
        "v");
    const EdgeRoute* line = g.edges.find("line");
    ASSERT_NE(line, nullptr);
    const auto& points = line->points;
    ASSERT_GE(points.size(), 2u);
    EXPECT_GT(points.front().y, 40); // at the port
    EXPECT_EQ(points.back(), (Point { 80, 20 }));
    for (std::size_t i = 1; i < points.size(); ++i) {
        EXPECT_FALSE((Box { 0, 0, 80, 40 }).crossed_by(points[i - 1], points[i])) << i;
        EXPECT_FALSE((Box { 80, 0, 80, 40 }).crossed_by(points[i - 1], points[i])) << i;
    }
}

TEST(FixedLayout, ALineFromAPortGoesRoundFromTheEndFixedAtABox)
{
    // `p` is on the left side of a (0..80), and b is to the right with `m` between them.
    auto line_of = [](const std::string& edge_style, const std::string& route) {
        const Geometry g = lay_out(R"(model {
  a = process "A" {
    p = port
  }
  m = process "M"
  b = process "B"
  line = a.p -> b
}
style a.p { side west }
style relationship { edgeStyle )"
                + edge_style + R"( }
view v {
  include *
  layout fixed
  pin a at 0, 0 size 80, 80
  pin m at 160, -40 size 60, 160
  pin b at 300, 0 size 80, 80
  route line )" + route
                + "\n}\n",
            "v");
        const EdgeRoute* line = g.edges.find("line");
        return line ? line->points : std::vector<Point> { };
    };
    const std::vector<Box> boxes { { 0, 0, 80, 80 }, { 160, -40, 60, 160 }, { 300, 0, 80, 80 } };
    // A straight line that would run through the port's own box goes round it too, as it does
    // without a route.
    for (const char* style : { "orthogonalEdgeStyle", "none" }) {
        for (const auto& [route, end] : { std::pair { "to 0, 0.25", Point { 300, 20 } },
                 std::pair { "to 1, 0.5", Point { 380, 40 } },
                 std::pair { "to 0.5, 1", Point { 340, 80 } } }) {
            const auto points = line_of(style, route);
            ASSERT_GE(points.size(), 3u) << style << " " << route;
            EXPECT_LT(points.front().x, 0) << style << " " << route; // at the port
            EXPECT_EQ(points.back(), end) << style << " " << route;
            for (std::size_t i = 1; i < points.size(); ++i) {
                EXPECT_TRUE(points[i].x == points[i - 1].x || points[i].y == points[i - 1].y)
                    << style << " " << route << " " << i;
                for (const Box& b : boxes) {
                    EXPECT_FALSE(b.crossed_by(points[i - 1], points[i]))
                        << style << " " << route << " " << i;
                }
            }
        }
    }
    // From a slope of the box, straight out of it first.
    const auto slope = line_of("orthogonalEdgeStyle", "to 0.25, 0.25");
    ASSERT_GE(slope.size(), 3u);
    EXPECT_EQ(slope.back(), (Point { 320, 20 }));
    EXPECT_EQ(slope[slope.size() - 2].y, 20);
    EXPECT_LT(slope[slope.size() - 2].x, 300);
    // Bends are its own way, kept as they are.
    const auto bent = line_of("orthogonalEdgeStyle", "via 40, 200 to 0, 0.25");
    bool through = false;
    for (std::size_t i = 1; i < bent.size(); ++i) {
        through = through
            || (bent[i - 1].y == 200 && bent[i].y == 200 && std::min(bent[i - 1].x, bent[i].x) <= 40
                && std::max(bent[i - 1].x, bent[i].x) >= 40);
    }
    EXPECT_TRUE(through);
}

TEST(FixedLayout, ARightAngledLineFixedToATurnedBoxIsLeftAsItsRoutePutsIt)
{
    const Geometry g = lay_out(R"(model {
  a = process "A"
  b = process "B"
  a_b = a -> b
}
style relationship { edgeStyle orthogonalEdgeStyle }
view v {
  include *
  layout fixed
  pin a at 0, 0 size 80, 40
  pin b at 300, 200 size 80, 40
  rotate a 90
  route a_b from 1, 0.5
}
)",
        "v");
    const EdgeRoute* line = g.edges.find("a_b");
    ASSERT_NE(line, nullptr);
    // The middle of the right side, turned to the bottom; the bend is where the ends meet.
    EXPECT_NEAR(line->points.front().x, 40, 1e-9);
    EXPECT_NEAR(line->points.front().y, 60, 1e-9);
    EXPECT_EQ(line->points.size(), 3u);
}

TEST(FixedLayout, ARightAngledLineFixedToAContainerReachesWhatIsInIt)
{
    const Geometry g = lay_out(R"(model {
  c = system "C" {
    in = process "In"
  }
  line = c -> c.in
}
style relationship { edgeStyle orthogonalEdgeStyle }
view v {
  include *
  layout fixed
  pin c at 0, 0 size 300, 200
  pin c.in at 200, 100 size 40, 40
  route line from 0, 0.5
}
)",
        "v");
    const EdgeRoute* line = g.edges.find("line");
    ASSERT_NE(line, nullptr);
    const auto& points = line->points;
    EXPECT_EQ(points.front(), (Point { 0, 100 }));
    ASSERT_GE(points.size(), 2u);
    const Box in { 200, 100, 40, 40 };
    EXPECT_TRUE(in.contains(points.back()));
    EXPECT_FALSE(in.contains_strictly(points.back()));
    for (std::size_t i = 1; i < points.size(); ++i) {
        EXPECT_TRUE(points[i].x == points[i - 1].x || points[i].y == points[i - 1].y) << i;
    }
}

TEST(FixedLayout, BendsAnImportedLineBetweenFacingBoxesHalfwayAsDrawioDoes)
{
    auto points_of = [](const Geometry& g) {
        const EdgeRoute* route = g.edges.find("a_b");
        return route ? route->points : std::vector<Point> { };
    };
    // `a` (0..40) faces `b`'s left side (300): out of a's middle, across to halfway, down, in.
    EXPECT_EQ(points_of(right_angled("to 0, 0.5", true)),
        (std::vector<Point> { { 40, 20 }, { 170, 20 }, { 170, 220 }, { 300, 220 } }));
    // Into the top: down to halfway, across, down.
    EXPECT_EQ(points_of(right_angled("to 0.5, 0", true)),
        (std::vector<Point> { { 20, 40 }, { 20, 120 }, { 320, 120 }, { 320, 200 } }));
    // Into the far side, the boxes do not face each other: the line goes round as before.
    const auto round = points_of(right_angled("to 1, 0.5", true));
    ASSERT_GE(round.size(), 2u);
    EXPECT_EQ(round.back(), (Point { 340, 220 }));
    EXPECT_EQ(round[round.size() - 2], (Point { 360, 220 }));
    // A `from` on the facing side is where the line leaves.
    EXPECT_EQ(points_of(right_angled("from 1, 0.75 to 0, 0.5", true)),
        (std::vector<Point> { { 40, 30 }, { 170, 30 }, { 170, 220 }, { 300, 220 } }));
    // A `from` on another side: the boxes are not joined face to face, and the line goes as before.
    const auto other = points_of(right_angled("from 0.5, 1 to 0, 0.5", true));
    ASSERT_FALSE(other.empty());
    EXPECT_EQ(other.front(), (Point { 20, 40 }));
    EXPECT_NE(other, points_of(right_angled("to 0, 0.5", true)));
    // The target left of or above the source: into its right side or its bottom.
    auto backward
        = [&](const std::string& route) {
              return points_of(lay_out(R"(theme drawio
model {
  a = process "A"
  b = process "B"
  a_b = a -> b tag "bent" prop "drawio.id" "e"
}
view v {
  include *
  layout fixed
  pin a at 300, 200 size 40, 40
  pin b at 0, 0 size 40, 40
  route a_b )" + route + R"(
}
style relationship tag "bent" { edgeStyle orthogonalEdgeStyle }
)",
                  "v"));
          };
    EXPECT_EQ(backward("to 1, 0.5"),
        (std::vector<Point> { { 300, 220 }, { 170, 220 }, { 170, 20 }, { 40, 20 } }));
    EXPECT_EQ(backward("to 0.5, 1"),
        (std::vector<Point> { { 320, 200 }, { 320, 120 }, { 20, 120 }, { 20, 40 } }));
}

TEST(FixedLayout, PlacesAdornmentsOnTheirParentsBoxes)
{
    auto g = lay_out(R"(theme drawio
model {
  box = process "Box" {
    icon = process "" prop "drawio.id" "d1" {
      dot = process "" prop "drawio.id" "d2"
    }
    loose = process "" prop "drawio.id" "d3"
    inner = process "Inner"
  }
  wrapper = system "Wrapper" {
    label = process "" prop "drawio.id" "d4"
    member = process "Member"
  }
  odd = system "Odd" {
    a = process "" prop "drawio.id" "d5"
    b = process "" prop "drawio.id" "d6"
    c = process "" prop "drawio.id" "d7"
    d = process "" prop "drawio.id" "d8"
    e = process "" prop "drawio.id" "d9"
    far = process "" prop "drawio.id" "d10"
  }
  grouped = system "Grouped" {
    group "G" {
      g = process "" prop "drawio.id" "d11"
    }
  }
}
view v {
  include *
  layout fixed
  pin box at 100, 100 size 180, 90
  size box.icon 20, 20
  size box.icon.dot 4, 4
  pin box.inner at 20, 40
  pin box.loose at -100, -100 size 10, 10
  pin wrapper.member at 20, 32 size 100, 40
  size wrapper.label 8, 8
  pin odd at 600, 100 size 100, 100
  pin odd.a at 0, 200 size 10, 10
  pin odd.b at 20, 200 size 10, 10
  pin odd.c at 40, 200 size 10, 10
  pin odd.d at 60, 200 size 10, 10
  pin odd.e at 80, 200 size 10, 10
  size odd.far 10, 10
}
style box.icon { anchor 1, 0 anchorOffset -27, 7 }
style box.icon.dot { anchor 0.5, 1 anchorOffset -2, -4 }
style box.loose { anchor 0, 1 }
style wrapper.label { anchor 0, 0 anchorOffset 4, 4 }
style odd.a { anchor 1 }
style odd.b { anchor "a,b" }
style odd.c { anchor 1, 0, 5 }
style odd.d { anchor "," }
style odd.e { anchor "1e308,0" }
style odd.far { anchor 1, 1 anchorOffset 100000000, 0 }
style grouped.g { anchor 1, 0 }
)",
        "v", 7); // the five bad anchors, the offset out of bounds, and the one in a group
    EXPECT_EQ(*g.nodes.find("box.icon"), (Box { 253, 107, 20, 20 }));
    // An adornment can carry one; a pin does not move one off its parent (its size is `size`'s).
    EXPECT_EQ(*g.nodes.find("box.icon.dot"), (Box { 261, 123, 4, 4 }));
    EXPECT_EQ(g.nodes.find("box.loose")->x, 100);
    EXPECT_EQ(g.nodes.find("box.loose")->y, 190);
    // An unpinned container holds its other children, as wide as its title
    // ("Wrapper [Software System]", with 10 on each side); its adornment sits on that box.
    const Box& wrapper = *g.nodes.find("wrapper");
    const double title = std::ceil(text_width("Wrapper [Software System]",
                                       default_theme().small_font_size, Face::InterSemiBold)
        + 20);
    ASSERT_GT(title, 100 + 40);
    EXPECT_EQ(wrapper, (Box { wrapper.x, wrapper.y, title, 32 + 40 + 20 }));
    EXPECT_EQ(*g.nodes.find("wrapper.member"), (Box { wrapper.x + 20, wrapper.y + 32, 100, 40 }));
    EXPECT_EQ(*g.nodes.find("wrapper.label"), (Box { wrapper.x + 4, wrapper.y + 4, 8, 8 }));
    // Malformed anchors are no anchors: those children stay at their pins.
    for (const char* id : { "odd.a", "odd.b", "odd.c", "odd.d", "odd.e" }) {
        EXPECT_EQ(g.nodes.find(id)->y, 300) << id;
    }
    // An offset out of bounds is no offset: the corner itself.
    EXPECT_EQ(*g.nodes.find("odd.far"), (Box { 700, 200, 10, 10 }));
    // In a group, an element is laid out with the group, not on its parent.
    const Box* grouped = g.nodes.find("grouped.g");
    ASSERT_NE(grouped, nullptr);
    EXPECT_NE(grouped->y, g.nodes.find("grouped")->y);
}

TEST(SequenceLayout, StacksStepsAndClosesOpenActivations)
{
    auto g = lay_out(R"(model {
  user = person "User"
  web = container "Web"
  login = scenario {
    user -> web "Log in"
    activate web
    alt "ok" { web --> user "Welcome" } else "no" { web --> user "Error" }
    note "done" over user web
  }
}
view login of login {
  include user web
  layout sequence
}
)",
        "login");
    ASSERT_TRUE(g.sequence.has_value());
    const auto& seq = *g.sequence;
    EXPECT_EQ(seq.lifelines.size(), 2u);
    EXPECT_EQ(seq.messages.size(), 3u);
    ASSERT_EQ(seq.frames.size(), 1u);
    EXPECT_EQ(seq.frames[0].separators.size(), 1u);
    EXPECT_EQ(seq.notes.size(), 1u);
    ASSERT_EQ(seq.activations.size(), 1u); // never deactivated: closed at the end
    // Each message sits below the one before it.
    EXPECT_LT(seq.messages[0].points[0].y, seq.messages[1].points[0].y);
    EXPECT_LT(seq.messages[1].points[0].y, seq.messages[2].points[0].y);
}

// A bar starts at the message that activates its lifeline and ends at the one its deactivation
// follows, and the messages end on the bars' edges.
TEST(SequenceLayout, StartsAndEndsActivationsAtTheirMessages)
{
    auto g = lay_out(R"(model {
  a = process "A"
  b = process "B"
  c = process "C"
  calls = scenario {
    a -> b "call"
    activate b
    c -> b "nested"
    activate b
    deactivate b
    b -> b "self"
    activate b
    deactivate b
    b --> a "return"
    deactivate b
    a -> c "later"
    note "between" over c
    activate c
  }
}
view calls of calls { }
)",
        "calls");
    ASSERT_TRUE(g.sequence.has_value());
    const auto& m = g.sequence->messages;
    const auto& bars = g.sequence->activations; // in the order they close
    ASSERT_EQ(m.size(), 5u);
    ASSERT_EQ(bars.size(), 4u);
    const Box &nested = bars[0].second, &self = bars[1].second, &outer = bars[2].second;
    EXPECT_EQ(outer.y, m[0].points[1].y);
    EXPECT_EQ(m[0].points[1].x, outer.x);
    EXPECT_EQ(outer.y + outer.height, m[3].points[0].y);
    EXPECT_EQ(m[3].points[0].x, outer.x);
    // From the right, onto the right edge of the bar on the bar.
    EXPECT_EQ(nested.y, m[1].points[1].y);
    EXPECT_EQ(m[1].points[1].x, nested.x + nested.width);
    // A self-call leaves the outer bar and comes back to the one it starts.
    EXPECT_EQ(m[2].points.front().x, outer.x + outer.width);
    EXPECT_EQ(self.y, m[2].points.back().y);
    EXPECT_EQ(m[2].points.back().x, self.x + self.width);
    // The steps after a short bar are below it.
    EXPECT_GT(m[2].points.front().y, nested.y + nested.height);
    EXPECT_GT(m[3].points[0].y, self.y + self.height);
    // An activation after another step starts there, not at the message.
    EXPECT_GT(bars[3].second.y, m[4].points[0].y);
    EXPECT_LT(m[4].points[1].x, bars[3].second.x + bars[3].second.width);
}

// Bars that no message starts or ends keep their own place.
TEST(SequenceLayout, StartsActivationsOnTheirOwnWhereNoMessageDoes)
{
    auto g = lay_out(R"(model {
  a = process "A"
  b = process "B"
  calls = scenario {
    b -> a "x"
    activate b
    deactivate b
    a -> b "y"
    loop "each" {
      activate b
      b -> a "z"
    }
    deactivate b
  }
}
view calls of calls { }
)",
        "calls");
    ASSERT_TRUE(g.sequence.has_value());
    const auto& m = g.sequence->messages;
    const auto& bars = g.sequence->activations;
    ASSERT_EQ(m.size(), 3u);
    ASSERT_EQ(bars.size(), 2u);
    // Opened after `x` left, so `x` does not end it; opened in the frame, so not at `y`.
    EXPECT_GT(bars[0].second.y, m[0].points[0].y);
    EXPECT_GT(bars[1].second.y, m[1].points[1].y);
    // `z` is in the frame, so the bar ends below it.
    EXPECT_GT(bars[1].second.y + bars[1].second.height, m[2].points[0].y);
}

// The lifelines come in the order the steps first name them; `order` rearranges them, and
// `include` only picks them.
TEST(SequenceLayout, OrdersLifelinesByOrderNotByInclude)
{
    const std::string model = R"(model {
  user = person "User"
  web = container "Web"
  api = container "API"
  db = database "DB"
  login = scenario {
    note "starts" over api
    user -> web "Log in"
    web -> api "check"
    api -> db "find"
  }
}
)";
    auto lifelines = [&](const std::string& view) {
        // A view that leaves a participant out is warned about, so this one does not ask for none.
        auto parsed = dsl::parse(model + view);
        auto g
            = dd::test::ok(layout(dd::test::ok(resolve_view(parsed.model, "v")), create_measure()));
        std::vector<std::pair<double, std::string>> at;
        for (const auto& id : g.sequence->lifelines.keys()) {
            at.emplace_back(g.nodes.find(id)->x, id);
        }
        std::sort(at.begin(), at.end());
        std::vector<std::string> out;
        for (auto& [x, id] : at) {
            out.push_back(id);
        }
        return out;
    };
    using Ids = std::vector<std::string>;
    // A note names a participant as a message does.
    EXPECT_EQ(lifelines("view v of login {\n}\n"), (Ids { "api", "user", "web", "db" }));
    EXPECT_EQ(lifelines("view v of login {\n  include db web user api\n}\n"),
        (Ids { "api", "user", "web", "db" }));
    EXPECT_EQ(lifelines("view v of login {\n  order user web api db\n}\n"),
        (Ids { "user", "web", "api", "db" }));
    // The lifelines an `order` leaves out keep their order among themselves.
    EXPECT_EQ(
        lifelines("view v of login {\n  order db user\n}\n"), (Ids { "api", "db", "user", "web" }));
    // Two lines chain.
    EXPECT_EQ(
        lifelines(
            "view v of login {\n  include user web db\n  order web user\n  order db web\n}\n"),
        (Ids { "db", "web", "user" }));
    // Contradicting lines: every lifeline is still drawn once, and the others keep their places.
    const Ids contradicted
        = lifelines("view v of login {\n  order web user\n  order user web\n}\n");
    ASSERT_EQ(contradicted.size(), 4u);
    EXPECT_EQ(contradicted.front(), "api");
    EXPECT_EQ(contradicted.back(), "db");
    // The one not followed is reported, as other layouts report a hint they cannot follow.
    auto parsed = dsl::parse(model + "view v of login {\n  order web user\n  order user web\n}\n");
    auto g = dd::test::ok(layout(dd::test::ok(resolve_view(parsed.model, "v")), create_measure()));
    ASSERT_EQ(g.ignored_hints.size(), 1u);
    EXPECT_EQ(g.ignored_hints[0], (LayoutHint { OrderHint { { "user", "web" } } }));
    // As in a layered view, a name the view does not draw breaks the chain: `web` is not put
    // before `user` here, and the hint is reported.
    EXPECT_EQ(lifelines("view v of login {\n  include user web api\n  order web db user\n}\n"),
        (Ids { "api", "user", "web" }));
    auto gap
        = dsl::parse(model + "view v of login {\n  include user web api\n  order web db user\n}\n");
    auto gapped
        = dd::test::ok(layout(dd::test::ok(resolve_view(gap.model, "v")), create_measure()));
    EXPECT_EQ(
        gapped.ignored_hints, (std::vector<LayoutHint> { OrderHint { { "web", "db", "user" } } }));
}

TEST(Render, DrawsNodesEdgesMarkersAndEscapesText)
{
    auto parsed = dsl::parse(R"(model {
  a = process "A & <B>"
  b = decision "Ok?"
  a -> b "yes"
}
view v {
  include *
  layout fixed
  pin a at 0, 0
  pin b at 300, 0
}
)");
    auto view = dd::test::ok(resolve_view(parsed.model, "v"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    std::string svg = render_svg(view, geometry);
    EXPECT_EQ(svg.rfind("<svg xmlns=\"http://www.w3.org/2000/svg\"", 0), 0u);
    EXPECT_NE(svg.find("A &amp; &lt;B&gt;"), std::string::npos);
    EXPECT_NE(svg.find("<polygon points="), std::string::npos); // the decision is a rhombus
    EXPECT_NE(svg.find("marker-end=\"url(#dd-m-classic-f-475569)\""), std::string::npos);
    EXPECT_NE(svg.find("<marker id=\"dd-m-classic-f-475569\""), std::string::npos);
    EXPECT_EQ(svg.substr(svg.size() - 6), "</svg>");
}

TEST(Render, TextWidthAndWrappingUseTheFontsAdvanceWidths)
{
    // Inter's advance widths, per 2048 em, at 10px.
    EXPECT_DOUBLE_EQ(text_width("il", 10), (496.0 + 496) / 2048 * 10);
    EXPECT_DOUBLE_EQ(text_width("Mw", 10), (1850.0 + 1676) / 2048 * 10);
    EXPECT_DOUBLE_EQ(text_width("A b", 10, Face::InterSemiBold), (1490.0 + 516 + 1278) / 2048 * 10);
    // A bold name wraps sooner than a plain one.
    const double plain = text_width("Order service", 13);
    EXPECT_EQ(wrap_text("Order service", plain, 13).size(), 1u);
    EXPECT_EQ(wrap_text("Order service", plain, 13, Face::InterSemiBold).size(), 2u);
    EXPECT_EQ(
        wrap_text("one two three", 40, 13), (std::vector<std::string> { "one", "two", "three" }));
    EXPECT_EQ(wrap_text("a\nb", 1000, 13), (std::vector<std::string> { "a", "b" }));
    EXPECT_EQ(
        wrap_text("  spaced\xC2\xA0out  ", 1000, 13), (std::vector<std::string> { "spaced out" }));
    // A line breaks exactly where text_width says it is too wide.
    double exact = text_width("aa bb", 13);
    EXPECT_EQ(wrap_text("aa bb", exact, 13), (std::vector<std::string> { "aa bb" }));
    EXPECT_EQ(wrap_text("aa bb", exact - 1e-9, 13), (std::vector<std::string> { "aa", "bb" }));
}

TEST(Render, WrappingALongParagraphTakesTimeInItsLength)
{
    std::string text;
    for (int i = 0; i < 20000; ++i) {
        text += "word ";
    }
    auto start = std::chrono::steady_clock::now();
    auto lines = wrap_text(text, 1e9, 13);
    auto took = std::chrono::steady_clock::now() - start;
    EXPECT_EQ(lines.size(), 1u);
    // Linear: well under a second even with sanitizers; re-measuring the line per word took
    // minutes.
    EXPECT_LT(took, std::chrono::seconds(2));
}

// ── The layered engine (ports of layout.test.ts, which ran them against ELK) ─────────────────

namespace {

    const char* const kLayered = R"(model {
  a = process
  b = process
  c = process
  sys = system {
    x = container
    y = container { in = port }
  }
  a -> b
  b -> c
  sys.x -> sys.y.in
  a -> sys.x
}
style sys.y.in { side west }
view flow {
  include a b c
  layout layered direction right
  pin c below a
}
view all {
  include *
  layout layered direction down
}
)";

    Geometry layered(const std::string& view_id, bool constraints = true)
    {
        auto parsed = dsl::parse(kLayered);
        EXPECT_TRUE(parsed.diagnostics.empty());
        auto view = dd::test::ok(resolve_view(parsed.model, view_id));
        return layered_layout(to_layout_graph(view, create_measure()),
            constraints ? view.view.hints : std::vector<LayoutHint> { });
    }

} // namespace

TEST(LayeredEngine, LaysOutAChainLeftToRightAndRoutesEveryEdge)
{
    Geometry g = layered("flow", false);
    EXPECT_LT(g.nodes.find("a")->x, g.nodes.find("b")->x);
    EXPECT_LT(g.nodes.find("b")->x, g.nodes.find("c")->x);
    ASSERT_NE(g.edges.find("a->b"), nullptr);
    EXPECT_GE(g.edges.find("a->b")->points.size(), 2u);
    EXPECT_GT(g.width, 0);
}

TEST(LayeredEngine, AppliesAPinTheLayeringCannotExpressInTheConstraintPass)
{
    // `c` sits two layers after `a`, so layering alone cannot put it below `a`.
    Geometry g = layered("flow");
    EXPECT_TRUE(g.ignored_hints.empty());
    EXPECT_GE(g.nodes.find("c")->y, g.nodes.find("a")->y + g.nodes.find("a")->height);
}

TEST(LayeredEngine, PlacesNestedNodesInsideTheirContainer)
{
    Geometry g = layered("all");
    EXPECT_TRUE(inside(g, "sys.x", "sys"));
    EXPECT_TRUE(inside(g, "sys.y", "sys"));
    for (const char* id : { "a->b", "b->c", "sys.x->sys.y.in", "a->sys.x" }) {
        EXPECT_NE(g.edges.find(id), nullptr) << id;
    }
}

TEST(LayeredEngine, EntersAPortOnItsSide)
{
    Geometry g = layered("all");
    const Box& y = *g.nodes.find("sys.y");
    const auto& route = g.edges.find("sys.x->sys.y.in")->points;
    EXPECT_DOUBLE_EQ(route.back().x, y.x); // the west side
}

TEST(Ports, SitAcrossTheirOwnersEdgeWhereTheirLinesEnd)
{
    const char* source = R"(model {
  client = container
  api = component {
    http = port
    admin = port "Admin"
    spare = port
    extra = port
  }
  client -> api.http
}
style api.admin { side north }
view v {
  include *
  layout layered direction right
  pin api.extra at 0, 0
}
)";
    auto parsed = dsl::parse(source);
    ASSERT_TRUE(parsed.diagnostics.empty());
    auto view = dd::test::ok(resolve_view(parsed.model, "v"));
    Geometry g = dd::test::ok(layout(view, create_measure()));
    const Box& api = *g.nodes.find("api");
    const Box& http = *g.nodes.find("api.http");
    // A small square centred on the west side, where its line comes in from the left.
    EXPECT_DOUBLE_EQ(http.width, 14);
    EXPECT_DOUBLE_EQ(http.x + http.width / 2, api.x);
    EXPECT_GT(http.y, api.y);
    EXPECT_LT(http.y + http.height, api.y + api.height);
    const auto& route = g.edges.find("client->api.http")->points;
    EXPECT_DOUBLE_EQ(route.back().x, http.x); // at the port's outer edge
    EXPECT_DOUBLE_EQ(route.back().y, http.y + http.height / 2);
    EXPECT_TRUE(orthogonal(route));
    // A port with a side and no line: the middle of that side.
    const Box& admin = *g.nodes.find("api.admin");
    EXPECT_DOUBLE_EQ(admin.y + admin.height / 2, api.y);
    EXPECT_DOUBLE_EQ(admin.x + admin.width / 2, api.x + api.width / 2);
    // Without either: on the west side, clear of the other ports there.
    const Box& spare = *g.nodes.find("api.spare");
    EXPECT_DOUBLE_EQ(spare.x + spare.width / 2, api.x);
    EXPECT_TRUE(spare.y >= http.y + http.height || spare.y + spare.height <= http.y);
    // Pinned off the owner, it moves to the nearest point of its edge, and the pin counts as met.
    const Box& extra = *g.nodes.find("api.extra");
    const Point c = extra.center();
    EXPECT_TRUE(c.x == api.x || c.y == api.y);
    EXPECT_TRUE(g.ignored_hints.empty());
    // The owner stays a box with its ports on it, and each port's name sits outside it.
    std::string svg = render_svg(view, g);
    EXPECT_TRUE(dd::test::contains(svg, "data-id=\"api.http\""));
    EXPECT_FALSE(dd::test::contains(svg, "stroke-dasharray=\"6 4\""));
}

TEST(Ports, KeepTheirPlaceInAFixedLayout)
{
    const char* source = R"(model {
  a = container
  b = container { in = port
    out = port }
  a -> b.in
}
style b.out { side north }
view v {
  include *
  layout fixed
  pin a at 0, 0 size 100, 60
  pin b at 300, 0 size 100, 60
  pin b.in at 93, 40
  pin b.out at 80, 50
}
)";
    Geometry g = lay_out(source, "v");
    const Box& in = *g.nodes.find("b.in");
    EXPECT_DOUBLE_EQ(in.x + in.width / 2, 400); // the east side, nearest to the pin
    EXPECT_DOUBLE_EQ(in.y + in.height / 2, 47);
    EXPECT_DOUBLE_EQ(g.edges.find("a->b.in")->points.back().x, 407);
    // A port with a side stays on it, and its pin slides it along: nearer the east, but north.
    const Box& out = *g.nodes.find("b.out");
    EXPECT_DOUBLE_EQ(out.x + out.width / 2, 387);
    EXPECT_DOUBLE_EQ(out.y + out.height / 2, 0);
    EXPECT_TRUE(g.ignored_hints.empty());
}

TEST(LayeredEngine, KeepsEdgesOrthogonalAndNodesApart)
{
    Geometry g = layered("all");
    for (const auto& id : g.edges.keys()) {
        EXPECT_TRUE(orthogonal(g.edges.find(id)->points)) << id;
    }
    std::vector<std::string> leaves { "a", "b", "c", "sys.x", "sys.y" };
    for (std::size_t i = 0; i < leaves.size(); ++i) {
        for (std::size_t j = i + 1; j < leaves.size(); ++j) {
            const Box& p = *g.nodes.find(leaves[i]);
            const Box& q = *g.nodes.find(leaves[j]);
            EXPECT_FALSE(p.overlaps(q)) << leaves[i] << " and " << leaves[j];
        }
    }
}

TEST(LayeredEngine, RoutesEveryLineRoundTheNodesWhenAsked)
{
    // `a -> c` and `e -> c` skip layers, so the channels route them differently from the router.
    auto parsed = dsl::parse(R"(model {
  a = process
  b = process
  c = process
  d = process
  e = process
  a -> b
  b -> c
  a -> c "skips"
  a -> d
  d -> e
  e -> c
}
view v { include * }
)");
    ASSERT_TRUE(parsed.diagnostics.empty());
    auto view = dd::test::ok(resolve_view(parsed.model, "v"));
    const LayoutGraph graph = to_layout_graph(view, create_measure());
    const Geometry channels = layered_layout(graph, { });
    const Geometry around = layered_layout(graph, { }, true, nullptr, LayeredRouting::AroundNodes);
    // The same placement: only the lines differ.
    ASSERT_EQ(around.nodes.keys(), channels.nodes.keys());
    for (const auto& id : channels.nodes.keys()) {
        const Box& c = *channels.nodes.find(id);
        const Box& a = *around.nodes.find(id);
        EXPECT_DOUBLE_EQ(a.x, c.x) << id;
        EXPECT_DOUBLE_EQ(a.y, c.y) << id;
    }
    ASSERT_EQ(around.edges.keys(), channels.edges.keys());
    for (const auto& edge : graph.edges) {
        const EdgeRoute& route = *around.edges.find(edge.id);
        // Each line is the router's own route between its ends, round the other nodes.
        const Box& source = *around.nodes.find(edge.source);
        const Box& target = *around.nodes.find(edge.target);
        std::vector<Box> obstacles;
        for (const auto& n : graph.nodes) {
            if (n.id != edge.source && n.id != edge.target) {
                obstacles.push_back(*around.nodes.find(n.id));
            }
        }
        EXPECT_EQ(route.points, route_line(edge, source, target, obstacles)) << edge.id;
        EXPECT_TRUE(orthogonal(route.points)) << edge.id;
        for (const auto& n : graph.nodes) {
            if (n.id == edge.source || n.id == edge.target) {
                continue;
            }
            EXPECT_FALSE(hits(route.points, *around.nodes.find(n.id)))
                << edge.id << " crosses " << n.id;
        }
    }
    EXPECT_TRUE(around.edges.find("a->c")->label.has_value());
    EXPECT_TRUE(std::ranges::any_of(graph.edges, [&](const LayoutEdge& e) {
        return around.edges.find(e.id)->points != channels.edges.find(e.id)->points;
    })) << "the option changed no line";
}

TEST(LayeredEngine, HonoursOrderHintsAcrossTheFlow)
{
    auto parsed = dsl::parse(R"(model {
  root = process
  p = process
  q = process
  r = process
  root -> p
  root -> q
  root -> r
}
view v {
  include *
  order r q p
}
)");
    auto view = dd::test::ok(resolve_view(parsed.model, "v"));
    Geometry g = layered_layout(to_layout_graph(view, create_measure()), view.view.hints, false);
    EXPECT_TRUE(g.ignored_hints.empty());
    EXPECT_LT(g.nodes.find("r")->x, g.nodes.find("q")->x);
    EXPECT_LT(g.nodes.find("q")->x, g.nodes.find("p")->x);
}

TEST(LayeredEngine, BreaksCyclesAndHandlesSelfLoops)
{
    auto parsed = dsl::parse(R"(model {
  a = process
  b = process
  c = process
  a -> b
  b -> c
  c -> a "again"
}
view v { include * }
)");
    auto view = dd::test::ok(resolve_view(parsed.model, "v"));
    LayoutGraph graph = to_layout_graph(view, create_measure());
    // Views drop self-loops, but the engine accepts them from other callers.
    graph.edges.push_back(
        { "b->b", "b", "b", std::nullopt, std::nullopt, std::nullopt, EdgeRouting::Default });
    Geometry g = layered_layout(graph, { });
    EXPECT_EQ(g.edges.size(), 4u);
    ASSERT_NE(g.edges.find("c->a"), nullptr);
    EXPECT_TRUE(g.edges.find("c->a")->label.has_value());
    ASSERT_NE(g.edges.find("b->b"), nullptr);
    EXPECT_EQ(g.edges.find("b->b")->points.size(), 4u);
}

TEST(LayeredEngine, RunsALabelledLineStraightWhenItsLabelFitsInLineWithItsEnds)
{
    // `store` has two lines out, so where they leave it is spread a little either side of its
    // middle; the labels of `store -> worker` and `worker -> render` move in line with those ends
    // instead of jogging a few pixels on either side of them.
    Geometry g = lay_out(R"(model {
  editor = component "Editor"
  store  = component "Model store"
  worker = component "Layout worker"
  render = component "Renderer"
  editor <-> store "operations"
  store -> worker "view + hints"
  worker -> render "geometry"
  store -> render "styles"
}
view pipeline {
  include *
  layout layered direction right
}
)",
        "pipeline");
    for (const char* id : { "store->worker", "worker->render" }) {
        ASSERT_NE(g.edges.find(id), nullptr) << id;
        EXPECT_EQ(g.edges.find(id)->points.size(), 2u) << id;
    }
}

TEST(LayeredEngine, MovesANodeInLineWithALineThatWouldOtherwiseBend)
{
    // Placed by the layer sweeps alone, `bank` and `mail` sit a little off the lines into them, and
    // the lines into them bent; moving them in line takes every bend away.
    Geometry g = lay_out(R"(model {
  client = person "Personal banking customer" description "A customer of the bank"
  staff  = person "Back office staff"
  bank = system "Internet banking"
  mainframe = system "Mainframe banking"
  mail      = system "E-mail system"
  client -> bank "views accounts"
  bank -> mainframe "gets account data" classifier "XML/HTTPS"
  bank -> mail "sends e-mail" classifier "SMTP"
  mail ->> client "delivers e-mail"
  staff -> mainframe "uses"
}
view context {
  include *
  layout layered direction down
}
)",
        "context");
    std::size_t bends = 0;
    for (const auto& id : g.edges.keys()) {
        bends += g.edges.find(id)->points.size() - 2;
    }
    EXPECT_EQ(bends, 0u);
    // Nothing was pushed into anything else.
    const auto ids = g.nodes.keys();
    for (std::size_t i = 0; i < ids.size(); ++i) {
        for (std::size_t j = i + 1; j < ids.size(); ++j) {
            const Box& a = *g.nodes.find(ids[i]);
            const Box& b = *g.nodes.find(ids[j]);
            EXPECT_FALSE(a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height
                && b.y < a.y + a.height)
                << ids[i] << " overlaps " << ids[j];
        }
    }
}

TEST(LayeredEngine, KeepsNodesThatHintsPlaceWhereTheLayoutPutThem)
{
    // The layout meets both pins across the flow by itself; straightening the lines into `n0`
    // moved it across `n4` until hinted nodes were left in place.
    auto parsed = dd::test::parse_clean(R"(model {
  n0 = component "N0 xxxxxx"
  n1 = component "N1 xxxxxxxx"
  n2 = component "N2 xxx"
  n3 = component "N3 xxx"
  n4 = component "N4 xxxxxxx"
  n5 = component "N5 xxxxxxxxxxx"
  n6 = component "N6 xxxxxxxxxxxx"
  n7 = component "N7 xxxxxx"
  n8 = component "N8 xx"
  n3 -> n8 "lbllbl"
  n0 -> n4
  n5 -> n7 "lbl"
  n4 -> n2
  n6 -> n3
  n7 -> n0
  n6 -> n8
  n0 -> n1
  n7 -> n4
  n4 -> n3 "lbl"
  n4 -> n6 "lbllbllbllbl"
  n6 -> n7
  n4 -> n8 "lbl"
  n7 -> n8
}
view v {
  include *
  layout layered direction up
  pin n4 right of n1
  pin n4 right of n0
}
)");
    auto view = dd::test::ok(resolve_view(parsed.model, "v"));
    Geometry g = layered_layout(to_layout_graph(view, create_measure()), view.view.hints, false);
    EXPECT_TRUE(g.ignored_hints.empty());
}

namespace {

    constexpr const char* kAlignedLoop = R"(model {
  b = process "B"
  c = process "C"
  b -> c
  d = decision "Decision"
  c -> d
  no = process "No"
  d -> no "no"
  yes = process "Yes"
  d -> yes "yes"
  yes -> c
  finish = end "End"
  no -> finish
  begin = start "Start"
  begin -> b
  user = person "User"
  yes -> user
  user -> no
}
view v {
  include *
%s}
)";

    std::string aligned_loop(const std::string& hints)
    {
        std::string source(kAlignedLoop);
        return source.replace(source.find("%s"), 2, hints);
    }

} // namespace

TEST(LayeredEngine, LayersNodesAlignedAcrossTheFlowTogether)
{
    // `yes` and `user` come after the decision along the lines, but are aligned with `c` above
    // it: they share its layer, and `no` follows the decision with no empty layers between.
    auto parsed = dd::test::parse_clean(
        aligned_loop("  align c yes horizontally\n  align yes user horizontally\n"
                     "  pin no below d\n"));
    auto view = dd::test::ok(resolve_view(parsed.model, "v"));
    const LayoutGraph graph = to_layout_graph(view, create_measure());
    Geometry g = layered_layout(graph, view.view.hints, false);
    EXPECT_TRUE(g.ignored_hints.empty());
    const auto mid = [&](const char* id) { return g.nodes.find(id)->center().y; };
    EXPECT_DOUBLE_EQ(mid("yes"), mid("c"));
    EXPECT_DOUBLE_EQ(mid("user"), mid("c"));
    // `no` is the layer right after the decision's (and its label's), not two layers further on.
    const Box& d = *g.nodes.find("d");
    const Box& no = *g.nodes.find("no");
    const Box& user = *g.nodes.find("user");
    EXPECT_LT(no.y, d.y + d.height + 2 * (no.height + 60));
    EXPECT_GT(no.y, user.y + user.height);
    // The line between two nodes of one layer is routed round them and still reaches both.
    const EdgeRoute* across = g.edges.find("yes->user");
    ASSERT_NE(across, nullptr);
    ASSERT_GE(across->points.size(), 2u);
    EXPECT_TRUE(orthogonal(across->points));

    // Added to a layout that had them apart, the align still layers them together.
    auto plain = dd::test::parse_clean(aligned_loop(""));
    auto plain_view = dd::test::ok(resolve_view(plain.model, "v"));
    const Geometry before = layered_layout(
        to_layout_graph(plain_view, create_measure()), plain_view.view.hints, false);
    ASSERT_GT(before.nodes.find("yes")->center().y, before.nodes.find("c")->center().y);
    Geometry again = layered_layout(graph, view.view.hints, false, &before);
    EXPECT_TRUE(again.ignored_hints.empty());
    EXPECT_DOUBLE_EQ(again.nodes.find("yes")->center().y, again.nodes.find("c")->center().y);
}

TEST(LayeredEngine, StraightensLinesBesideALineBetweenAlignedNodes)
{
    // `s -> h` runs within one layer, round the nodes; the other lines of the level are still
    // straightened.
    auto parsed = dd::test::parse_clean(R"(model {
  a = process "Alpha"
  s = process "S"
  h = process "H"
  b = process "Beta long name"
  c = process "C"
  e = process "E"
  f = process "F"
  g = process "Gamma"
  i = process "I"
  a -> s
  a -> b
  s -> h
  b -> c
  b -> e
  b -> f
  c -> g
  e -> g
  f -> g
  g -> i
  h -> i
}
view v {
  include *
  align s h horizontally
}
)");
    auto view = dd::test::ok(resolve_view(parsed.model, "v"));
    const Geometry g
        = layered_layout(to_layout_graph(view, create_measure()), view.view.hints, false);
    EXPECT_TRUE(g.ignored_hints.empty());
    for (const char* id : { "a->s", "c->g", "g->i" }) {
        const EdgeRoute* route = g.edges.find(id);
        ASSERT_NE(route, nullptr) << id;
        EXPECT_EQ(route->points.size(), 2u) << id;
    }
}

TEST(LayeredEngine, AnAlignAddedToAnUnchangedLayoutLayersItsNodesTogether)
{
    // Every line still fits the previous layers, which have `c` and `d` apart: the align decides.
    const std::string lines
        = "model {\n  a = process \"A\"\n  b = process \"B\"\n  c = process \"C\"\n"
          "  d = process \"D\"\n  a -> b\n  b -> c\n  a -> d\n}\n";
    auto plain = dd::test::parse_clean(lines + "view v {\n  include *\n}\n");
    auto plain_view = dd::test::ok(resolve_view(plain.model, "v"));
    const Geometry before = layered_layout(
        to_layout_graph(plain_view, create_measure()), plain_view.view.hints, false);
    ASSERT_NE(before.nodes.find("c")->center().y, before.nodes.find("d")->center().y);
    auto aligned
        = dd::test::parse_clean(lines + "view v {\n  include *\n  align c d horizontally\n}\n");
    auto view = dd::test::ok(resolve_view(aligned.model, "v"));
    const Geometry g
        = layered_layout(to_layout_graph(view, create_measure()), view.view.hints, false, &before);
    EXPECT_TRUE(g.ignored_hints.empty());
    EXPECT_DOUBLE_EQ(g.nodes.find("c")->center().y, g.nodes.find("d")->center().y);
}

namespace {

    /// A chain a -> b -> c with a side branch a -> d -> e, laid out with `hints` in a view flowing
    /// `direction`.
    Geometry layered_chain(const std::string& direction, const std::string& hints,
        const Geometry* previous = nullptr, bool constraints = false)
    {
        auto parsed
            = dsl::parse("model {\n  a = process \"A\"\n  b = process \"B\"\n  c = process \"C\"\n"
                         "  d = process \"D\"\n  e = process \"E\"\n  a -> b\n  b -> c\n  a -> d\n"
                         "  d -> e\n}\nview v {\n  include *\n  layout layered direction "
                + direction + "\n" + hints + "}\n");
        auto view = dd::test::ok(resolve_view(parsed.model, "v"));
        return layered_layout(
            to_layout_graph(view, create_measure()), view.view.hints, constraints, previous);
    }

} // namespace

TEST(LayeredEngine, AnAlignWithoutAnAxisSharesALayerWhicheverWayTheViewFlows)
{
    // `c` is two layers down, `d` one: aligned with no axis, they share a layer, a row flowing down
    // and a column flowing right.
    const Geometry down = layered_chain("down", "  align c d\n");
    EXPECT_TRUE(down.ignored_hints.empty());
    EXPECT_DOUBLE_EQ(down.nodes.find("c")->center().y, down.nodes.find("d")->center().y);
    const Geometry right = layered_chain("right", "  align c d\n");
    EXPECT_TRUE(right.ignored_hints.empty());
    EXPECT_DOUBLE_EQ(right.nodes.find("c")->center().x, right.nodes.find("d")->center().x);
    // `horizontally` keeps its fixed meaning: in a view flowing right, a row along the flow, which
    // the layering leaves to the correction pass (not run here): `c` and `d` stay in two columns.
    const Geometry row = layered_chain("right", "  align c d horizontally\n");
    EXPECT_NE(row.nodes.find("c")->center().x, row.nodes.find("d")->center().x);
}

TEST(LayeredEngine, PinsElementsInTheFirstAndTheLastLayer)
{
    // `c` ends the chain, `a` starts it: pinned the other way round, the lines into `c` and out of
    // `a` run against the flow.
    const Geometry g = layered_chain("down", "  pin c first\n  pin a last\n");
    EXPECT_TRUE(g.ignored_hints.empty()) << g.ignored_hints.size();
    const Box& a = *g.nodes.find("a");
    const Box& c = *g.nodes.find("c");
    for (const char* id : { "a", "b", "d", "e" }) {
        EXPECT_LE(c.y, g.nodes.find(id)->y) << id;
    }
    for (const char* id : { "b", "c", "d", "e" }) {
        EXPECT_GE(a.y, g.nodes.find(id)->y) << id;
    }
    EXPECT_LT(c.y + c.height, g.nodes.find("b")->y);
    EXPECT_GT(a.y, g.nodes.find("b")->y + g.nodes.find("b")->height);
    // Each line still reaches both its ends.
    for (const char* id : { "a->b", "b->c", "a->d", "d->e" }) {
        const EdgeRoute* route = g.edges.find(id);
        ASSERT_NE(route, nullptr) << id;
        EXPECT_GE(route->points.size(), 2u) << id;
    }
}

TEST(LayeredEngine, ElementsPinnedAtOneEndShareItsLayer)
{
    // `c` and `e` end the two branches at different depths: pinned last, they share the last layer,
    // a column in a view flowing left.
    const Geometry g = layered_chain("left", "  pin c e last\n");
    EXPECT_TRUE(g.ignored_hints.empty());
    EXPECT_DOUBLE_EQ(g.nodes.find("c")->center().x, g.nodes.find("e")->center().x);
    for (const char* id : { "a", "b", "d" }) {
        EXPECT_LT(g.nodes.find("c")->x, g.nodes.find(id)->x) << id;
    }
}

TEST(LayeredEngine, APinFirstAddedToAnUnchangedLayoutMovesItsElement)
{
    const Geometry before = layered_chain("down", "");
    ASSERT_GT(before.nodes.find("e")->y, before.nodes.find("a")->y);
    const Geometry g = layered_chain("down", "  pin e first\n", &before);
    EXPECT_TRUE(g.ignored_hints.empty());
    for (const char* id : { "a", "b", "c", "d" }) {
        EXPECT_LE(g.nodes.find("e")->y, g.nodes.find(id)->y) << id;
    }
}

TEST(LayeredEngine, ReportsOnlyThePinAtAnEndThatLostToALaterOne)
{
    // `a` and `d` share a layer, which cannot be first and last: the latest hint, `pin d last`,
    // decides. `pin a first` is reported; `pin a last`, which a later line overrides, is not.
    const Geometry g
        = layered_chain("down", "  align a d\n  pin a last\n  pin a first\n  pin d last\n");
    ASSERT_EQ(g.ignored_hints.size(), 1u);
    EXPECT_EQ(g.ignored_hints[0], (LayoutHint { PinEndHint { { "a" }, FlowEnd::First } }));
    for (const char* id : { "b", "c", "e" }) {
        EXPECT_GE(g.nodes.find("d")->y, g.nodes.find(id)->y) << id;
    }
    // So does the correction pass, which another unmet hint starts.
    const Geometry fixed = layered_chain("down",
        "  pin c last\n  pin c first\n  pin d left of b\n  pin d right of b\n", nullptr, true);
    for (const auto& h : fixed.ignored_hints) {
        EXPECT_FALSE(std::holds_alternative<PinEndHint>(h));
    }
}

TEST(LayeredEngine, APinAtAnEndIsNotJudgedWhereTheLayoutHasNoLayers)
{
    // Lowering warns about the line; the layout reports nothing, whatever else is unmet.
    for (const char* algorithm : { "tree", "grid", "force" }) {
        auto parsed = dsl::parse(
            std::string("model {\n  a = process \"A\"\n  b = process \"B\"\n  c = process \"C\"\n"
                        "  a -> b\n  b -> c\n}\nview v {\n  include *\n  layout ")
            + algorithm + "\n  pin c first\n  pin a left of b\n  pin a right of b\n}\n");
        auto view = dd::test::ok(resolve_view(parsed.model, "v"));
        const Geometry g = graph_layout(to_layout_graph(view, create_measure()), view.view.hints);
        // The contradicting pair is judged and reported; the pin at an end is not.
        EXPECT_FALSE(g.ignored_hints.empty()) << algorithm;
        for (const auto& h : g.ignored_hints) {
            EXPECT_FALSE(std::holds_alternative<PinEndHint>(h)) << algorithm;
        }
    }
}

namespace {

    /// a → b → c → d in swimlanes, laid out down: `lanes` declares them and `nodes` the elements.
    Geometry in_lanes(const std::string& lanes, const std::string& nodes, const std::string& hints)
    {
        auto parsed
            = dsl::parse("kind partition = group { shape swimlane }\nmodel {\n" + lanes + nodes
                + "  a -> b\n  b -> c\n  c -> d\n  x -> y\n}\nview v {\n  include *\n"
                  "  layout layered direction down\n"
                + hints + "}\n");
        auto view = dd::test::ok(resolve_view(parsed.model, "v"));
        return graph_layout(to_layout_graph(view, create_measure()), view.view.hints);
    }

    bool reports_pin_end(const Geometry& g)
    {
        return std::ranges::any_of(g.ignored_hints,
            [](const LayoutHint& h) { return std::holds_alternative<PinEndHint>(h); });
    }

} // namespace

TEST(LayeredEngine, APinAtAnEndInLanesIsJudgedUnlessTheLanesMakeAGrid)
{
    // `align a d` keeps a out of the first layer: unmet, and said so, when lanes only run one way.
    const std::string two = "  p = partition \"P\"\n  q = partition \"Q\"\n";
    const std::string one_way = "  a = process \"A\" in p\n  b = process \"B\" in q\n  c = process "
                                "\"C\" in p\n  d = process \"D\" in q\n"
                                "  x = process \"X\"\n  y = process \"Y\"\n";
    EXPECT_TRUE(
        reports_pin_end(in_lanes(two, one_way, "  align a d\n  pin a first\n  pin d last\n")));
    // Crossing lanes give each row its own ends, which the check cannot see: nothing in the level
    // is judged, in a lane or not (nodes in no lane are a row after the lanes' rows).
    const std::string four = two + "  r = partition \"R\"\n  s = partition \"S\"\n";
    const std::string grid
        = "  a = process \"A\" in p r\n  b = process \"B\" in p r\n  c = process \"C\" in q s\n"
          "  d = process \"D\" in q s\n  x = process \"X\"\n  y = process \"Y\"\n";
    EXPECT_FALSE(
        reports_pin_end(in_lanes(four, grid, "  pin c first\n  pin x first\n  pin y last\n")));
    // Lanes that cross inside a container make rows in the view's own level too.
    const std::string inside = "  a = process \"A\" in q\n  b = process \"B\" in q\n  c = process "
                               "\"C\"\n  d = process \"D\"\n"
                               "  x = process \"X\"\n  y = process \"Y\"\n  k = system \"K\" {\n   "
                               " m = process \"M\" in p q\n  }\n";
    EXPECT_FALSE(reports_pin_end(
        in_lanes(two, inside, "  pin a first\n  pin x first\n  pin b last\n  pin y last\n")));
}

TEST(LayeredEngine, AnAlignWithoutAnAxisIsARowWhereTheLayoutHasNoDirection)
{
    auto parsed = dsl::parse(
        "model {\n  a = process \"A\"\n  b = process \"B\"\n  c = process \"C\"\n  a -> b\n"
        "  b -> c\n}\nview v {\n  include *\n  layout force direction right\n  align a c\n}\n");
    auto view = dd::test::ok(resolve_view(parsed.model, "v"));
    // Judged and corrected as a row, whatever the `direction` says. Where force places the boxes
    // differs between platforms, so the hint is judged and corrected on boxes given here.
    const LayoutGraph graph = to_layout_graph(view, create_measure());
    const FlowDirections flow(graph, view.view.hints);
    ASSERT_EQ(view.view.hints.size(), 1u);
    const auto& align = std::get<AlignHint>(view.view.hints[0]);
    EXPECT_EQ(align_axis(align, flow), Axis::Horizontal);
    // Two boxes on one row: met; one above the other: not.
    OrderedMap<Box> row;
    row.set("a", Box { 0, 0, 100, 40 });
    row.set("c", Box { 300, 0, 100, 40 });
    EXPECT_TRUE(hint_satisfied(view.view.hints[0], row, flow, { }));
    row.set("c", Box { 0, 100, 100, 40 });
    EXPECT_FALSE(hint_satisfied(view.view.hints[0], row, flow, { }));
    // c aligned onto a's row lands on a: the push aside keeps the row, not `direction right`'s
    // column.
    Geometry placed;
    placed.nodes.set("a", Box { 0, 0, 100, 40 });
    placed.nodes.set("b", Box { 300, 0, 100, 40 });
    placed.nodes.set("c", Box { 50, 120, 100, 40 });
    const Geometry fixed = apply_constraints(graph, placed, view.view.hints);
    EXPECT_TRUE(fixed.ignored_hints.empty());
    EXPECT_NEAR(fixed.nodes.find("a")->center().y, fixed.nodes.find("c")->center().y, 0.5);
}

TEST(LayeredEngine, KeepsTheNodesOfAContainerWhoseLinesLeaveItInPlace)
{
    // The lines from `updater` out of the system are routed after the system is laid out, round its
    // nodes as they end up. Straightening the lines inside by moving those nodes sent the three
    // lines out of `updater` across the others (7 crossings, as before straightening, became 19).
    Geometry g = lay_out(R"(model {
  anonymous_user = person "Bob"
  aggregated_user = person "Sam, Ivone"
  administration_user = person "Bernd"
  c1 = system "techtribes.js" {
    web_app = container "Web Application" classifier "Java, Spring MVC, Tomcat 7.x" description "Allows users to view people, tribes, content, events, jobs, etc. from the local tech, digital and IT sector"
    rel_db = database "Relational Database" classifier "MySQL 5.5.x" description "Stores people, tribes, tribe membership, talks, events, jobs, badges, GitHub repos, etc."
    filesystem = container "File System" classifier "FAT32" description "Stores search indexes"
    nosql = database "NoSQL Data Store" classifier "MongoDB 2.2.x" description "Stores from RSS/Atom feeds (blog posts) and tweets"
    updater = container "Updater" classifier "Java 7 Console App" description "Updates profiles, tweets, GitHub repos and content on a scheduled basis"
  }
  twitter = system "Twitter"
  github = system "GitHub"
  blogs = system "Blogs"

  anonymous_user -> c1.web_app "Uses" classifier "HTTPS"
  aggregated_user -> c1.web_app "Uses" classifier "HTTPS"
  administration_user -> c1.web_app "Uses" classifier "HTTPS"
  c1.web_app -> c1.rel_db "Reads from and writes to" classifier "SQL/JDBC, port 3306"
  c1.web_app -> c1.filesystem "Reads from"
  c1.web_app -> c1.nosql "Reads from" classifier "MongoDB wire protocol, port 27017"
  c1.updater -> c1.rel_db "Reads from and writes data to" classifier "SQL/JDBC, port 3306"
  c1.updater -> c1.filesystem "Writes to"
  c1.updater -> c1.nosql "Reads from and writes to" classifier "MongoDB wire protocol, port 27017"
  c1.updater -> twitter "Gets profile information and tweets from" classifier "HTTPS"
  c1.updater -> github "Gets information about public code repositories from" classifier "HTTPS"
  c1.updater -> blogs "Gets content using RSS and Atom feeds from" classifier "HTTP"
}
view c4 {
  include *
  layout layered direction right
}
)",
        "c4");
    EXPECT_LE(crossings(g), 7);
}

// A hub with a line to each of n nodes and on to n more, against the same n triangles without
// the hub: straightening tried a move next to the hub for each of its neighbours and spread all
// its lines again each time, so the hub took the time up with the cube of n (90 times as long as
// the triangles for n = 200).
TEST(Cost, StraighteningLinesRoundAHubTakesAboutAsLongAsWithoutIt)
{
    auto triangles = [](int n, bool hub) {
        std::string s = "model {\n  hub = process \"Hub\"\n";
        for (int i = 0; i < n; ++i) {
            const std::string k = std::to_string(i);
            const std::string from = hub ? "hub" : "c" + k;
            if (!hub) {
                s += "  c" + k + " = process \"C" + k + "\"\n";
            }
            s += "  a" + k + " = process \"A" + k + "\"\n  b" + k + " = process \"B" + k + "\"\n";
            s += "  " + from + " -> a" + k + "\n  a" + k + " -> b" + k + "\n  " + from + " -> b" + k
                + "\n";
        }
        return s + "}\nview v {\n  include *\n  layout layered direction down\n}\n";
    };
    auto seconds = [&](bool hub) {
        auto parsed = dd::test::parse_clean(triangles(200, hub));
        auto view = dd::test::ok(resolve_view(parsed.model, "v"));
        const LayoutGraph graph = to_layout_graph(view, create_measure());
        return dd::test::fastest_seconds([&] { (void)layered_layout(graph, { }); });
    };
    const double without = seconds(false), with = seconds(true);
    EXPECT_LT(with, 10 * without + 0.01)
        << without << " s without the hub, " << with << " s with it";
}

// A right-angled line is routed once whether its ends are free or fixed, also from a diamond's
// slope, where it has two ways out of its box.
TEST(Cost, RightAngledLinesWithFixedEndsTakeAboutAsLongAsWithFreeOnes)
{
    constexpr int kSide = 15;
    auto seconds = [](const std::string& ends) {
        std::string nodes, lines, pins, routes;
        auto id = [](int x, int y) { return "n" + std::to_string(x) + "_" + std::to_string(y); };
        for (int y = 0; y < kSide; ++y) {
            for (int x = 0; x < kSide; ++x) {
                nodes += "  " + id(x, y) + " = decision\n";
                pins += "  pin " + id(x, y) + " at " + std::to_string(220 * x) + ", "
                    + std::to_string(160 * y) + " size 120, 80\n";
                if (x > 0) {
                    lines += "  " + id(x - 1, y) + " -> " + id(x, y) + "\n";
                    routes += "  route " + id(x - 1, y) + " -> " + id(x, y) + ends + "\n";
                }
            }
        }
        auto parsed = dd::test::parse_clean("style relationship { edgeStyle orthogonalEdgeStyle }\n"
                                            "model {\n"
            + nodes + lines + "}\nview v {\n  include *\n  layout fixed\n" + pins
            + (ends.empty() ? "" : routes) + "}\n");
        auto view = dd::test::ok(resolve_view(parsed.model, "v"));
        const LayoutGraph graph = to_layout_graph(view, create_measure());
        return dd::test::fastest_seconds([&] { (void)fixed_layout(graph, view.view.hints); });
    };
    const double free = seconds(""), fixed = seconds(" from 0.75, 0.25 to 0.25, 0.75");
    EXPECT_LT(fixed, 2 * free + 0.01) << free << " s with free ends, " << fixed << " s with fixed";
}

TEST(ToLayoutGraph, AStyleBlockThatNamesALineRoutesItAtRightAngles)
{
    auto parsed = dsl::parse(R"(style calls { edgeStyle orthogonalEdgeStyle }
model {
  a = process
  b = process
  calls = a -> b
  b -> a
}
view v { include * }
)");
    auto view = dd::test::ok(resolve_view(parsed.model, "v"));
    LayoutGraph graph = to_layout_graph(view, create_measure());
    ASSERT_EQ(graph.edges.size(), 2u);
    for (const auto& e : graph.edges) {
        EXPECT_EQ(e.routing, e.id == "calls" ? EdgeRouting::Orthogonal : EdgeRouting::Default)
            << e.id;
    }
}

TEST(LayeredLayout, EdgesMeetDiamondAndEllipseOutlinesNotTheirBoxes)
{
    dd::editor::Session session(R"(model {
  check = decision "Valid?"
  yes = process "Go on"
  no = process "Stop"
  done = process "Done" shape ellipse
  check -> yes "yes"
  check -> no "no"
  yes -> done
}
view v {
  include *
  layout layered direction down
}
)");
    auto r = session.render("v");
    ASSERT_TRUE(r);
    const auto& g = r->geometry;
    const dd::Box& d = *g.nodes.find("check");
    for (const auto& id : g.edges.keys()) {
        const auto& pts = g.edges.find(id)->points;
        if (id.starts_with("check->")) {
            // On the rhombus: |dx|/(w/2) + |dy|/(h/2) == 1.
            double cx = d.x + d.width / 2, cy = d.y + d.height / 2;
            double on = std::abs(pts.front().x - cx) / (d.width / 2)
                + std::abs(pts.front().y - cy) / (d.height / 2);
            EXPECT_NEAR(on, 1, 0.01) << id;
        }
        if (id == "yes->done") {
            const dd::Box& e = *g.nodes.find("done");
            double dx = (pts.back().x - e.x - e.width / 2) / (e.width / 2),
                   dy = (pts.back().y - e.y - e.height / 2) / (e.height / 2);
            EXPECT_NEAR(dx * dx + dy * dy, 1, 0.02);
        }
    }
}

TEST(Rotation, LinesMeetATurnedBoxOnItsTurnedOutlineInAFixedView)
{
    auto g = lay_out(R"(model {
  a = process "A"
  b = process "B"
  a -> b
}
view v {
  include *
  layout fixed
  pin a at 0, 0 size 100, 40
  pin b at 300, 0 size 100, 40
  rotate b 90
}
)",
        "v");
    EXPECT_EQ(*g.rotations.find("b"), 90);
    EXPECT_FALSE(g.rotations.contains("a"));
    // Upright, b's left edge is at x 300; turned a quarter, its outline is 20 either side of 350.
    EXPECT_NEAR(g.edges.find("a->b")->points.back().x, 330, 1e-9);
}

TEST(Rotation, EveryAutoLayoutKeepsSizesAndMakesRoomForTurns)
{
    for (const char* algorithm : { "layered", "tree", "grid", "radial", "force" }) {
        auto g = lay_out(std::string(R"(model {
  a = process "A"
  b = process "B"
  c = process "C"
  a -> b
  a -> c
}
view v {
  include *
  layout )") + algorithm
                + R"(
  size a 220, 30
  rotate b 90
}
)",
            "v");
        SCOPED_TRACE(algorithm);
        EXPECT_EQ(g.nodes.find("a")->width, 220);
        EXPECT_EQ(g.nodes.find("a")->height, 30);
        ASSERT_TRUE(g.rotations.contains("b"));
        // The turned b does not cover a or c.
        Box b = g.nodes.find("b")->rotated(90);
        for (const char* other : { "a", "c" }) {
            const Box& o = *g.nodes.find(other);
            EXPECT_FALSE(b.overlaps(o)) << other;
        }
        EXPECT_TRUE(g.ignored_hints.empty());
    }
}

TEST(Rotation, SequenceViewsDoNotTurnAndSay)
{
    auto q = lay_out(R"(model {
  s = system "S"
  b = person "B"
  hi = scenario {
    b -> s "hi"
  }
}
view q of hi {
  include b s
  layout sequence
  rotate b 30
  size b 200, 60
}
)",
        "q");
    EXPECT_TRUE(q.rotations.empty());
    EXPECT_EQ(q.ignored_hints.size(), 1u);
}

TEST(OrthogonalRouter, KeepsANarrowerMarginWhereShapesStandCloser)
{
    // A shape 20 px above the target leaves no room for the full margin into its top.
    Box source = box(300, 100), target = box(0, 200), above = box(0, 130);
    auto route = route_edge(source, target, { above }, std::nullopt, PortSide::North);
    EXPECT_EQ(route.back(), (Point { 50, 200 }));
    EXPECT_LT(route[route.size() - 2].y, 200);
    EXPECT_FALSE(hits(route, above));
    EXPECT_TRUE(orthogonal(route));
}

TEST(OrthogonalRouter, ANarrowGapIsNoShortcutWhileTheEndsHaveRoom)
{
    // A 20 px gap between two walls, straight between the boxes' facing sides: the full margin goes
    // round the walls, held to the sides or not, since neither end is boxed in.
    Box a = box(0, 0), b = box(300, 0), top = box(150, -200, 60, 215),
        bottom = box(150, 35, 60, 200);
    auto unheld = route_edge(a, b, { top, bottom });
    EXPECT_GT(unheld.size(), 2u);
    EXPECT_FALSE(hits(unheld, top));
    EXPECT_FALSE(hits(unheld, bottom));
    auto held = route_edge(a, b, { top, bottom }, PortSide::East, PortSide::West);
    EXPECT_GT(held.size(), 2u);
    EXPECT_FALSE(hits(held, top));
    EXPECT_FALSE(hits(held, bottom));
}

TEST(OrthogonalRouter, ALineNotHeldToASideKeepsTheFullMargin)
{
    // The shape 20 px above the target boxes in its top; a line free to pick its sides comes in
    // from another one, with the full margin.
    Box source = box(300, 100), target = box(0, 200), above = box(0, 130);
    auto route = route_edge(source, target, { above });
    EXPECT_FALSE(hits(route, above));
    EXPECT_NE(route.back(), (Point { 50, 200 }));
}

TEST(OrthogonalRouter, KeepsClearOfATargetWhoseStubLiesInItsSourcesMargin)
{
    // The target's left stub falls in the source's margin: the line still keeps clear of both, with
    // one bend.
    const Box source = box(80, 150, 70, 30), target = box(170, 140, 20, 20);
    auto route = route_edge(source, target, { box(170, 30, 20, 20) });
    EXPECT_LE(route.size(), 3u);
    EXPECT_FALSE(hits(route, source));
    EXPECT_FALSE(hits(route, target));
    EXPECT_TRUE(orthogonal(route));
}

TEST(OrthogonalRouter, NeverRunsThroughItsOwnEnds)
{
    // An icon up and to the right of the line's source: the target's top is the cheapest port if
    // the target is not in the way, and a line across to above its middle and down into it would
    // cut through its left half. The line comes into its left side instead.
    const Box source = box(12, 12, 48, 48), target = box(186, 24, 48, 48);
    auto route = route_edge(source, target, { });
    EXPECT_FALSE(hits(route, source));
    EXPECT_FALSE(hits(route, target));
    EXPECT_TRUE(orthogonal(route));
    EXPECT_EQ(route.front(), (Point { 60, 36 })); // out of the source's right side
    EXPECT_EQ(route.back(), (Point { 186, 48 })); // into the target's left side
    // The same the other way round: no leaving through the source's back.
    auto back = route_edge(target, source, { });
    EXPECT_FALSE(hits(back, source));
    EXPECT_FALSE(hits(back, target));
}

TEST(OrthogonalRouter, NeverRunsThroughItsOwnEndsOnAnySide)
{
    // Ends offset every way, from 6 px apart to far, with either end held to each side or free: no
    // segment crosses either box. Only boxes that overlap are skipped. (A gap of a pixel or two
    // leaves a line held to the sides that face into it no room.)
    const Box source = box(0, 0, 48, 48);
    const std::array<std::optional<PortSide>, 5> sides { std::nullopt, PortSide::North,
        PortSide::South, PortSide::East, PortSide::West };
    for (double dx : { -300.0, -120.0, -60.0, -59.0, -54.0, 0.0, 54.0, 59.0, 60.0, 120.0, 300.0 }) {
        for (double dy : { -200.0, -60.0, -54.0, -12.0, 0.0, 12.0, 54.0, 60.0, 200.0 }) {
            const Box target = box(dx, dy, 48, 48);
            if (source.overlaps(target)) {
                continue;
            }
            for (std::size_t s = 0; s < sides.size(); ++s) {
                for (std::size_t t = 0; t < sides.size(); ++t) {
                    SCOPED_TRACE(testing::Message()
                        << "target at " << dx << ", " << dy << ", sides " << s << ", " << t);
                    auto route = route_edge(source, target, { }, sides[s], sides[t]);
                    EXPECT_FALSE(hits(route, source));
                    EXPECT_FALSE(hits(route, target));
                    EXPECT_TRUE(orthogonal(route));
                }
            }
        }
    }
}

TEST(OrthogonalRouter, GoesThroughItsSourceOnlyWhenNothingElseLeadsOut)
{
    // Walls close the source's right side in, so the only way from a stub there runs back through
    // the source: the line still reaches its target through the source, and misses the walls.
    const Box source = box(0, 0, 48, 48), target = box(-300, 200, 48, 48);
    const std::vector<Box> walls { box(-100, -20, 200, 10), box(-100, 58, 200, 10),
        box(80, -20, 10, 88) };
    auto route = route_edge(source, target, walls, PortSide::East, std::nullopt);
    EXPECT_EQ(route.front(), (Point { 48, 24 }));
    EXPECT_TRUE(target.contains(route.back()));
    EXPECT_TRUE(orthogonal(route));
    for (const Box& wall : walls) {
        EXPECT_FALSE(hits(route, wall));
    }
    EXPECT_TRUE(hits(route, source));
}

TEST(OrthogonalRouter, FindsNoWayToAGoalInsideAnObstacle)
{
    EXPECT_FALSE(shortest_orthogonal({ 0, 0 }, { 100, 0 }, { box(80, -20, 40, 40) }).has_value());
    EXPECT_TRUE(shortest_orthogonal({ 100, 0 }, { 100, 0 }, { box(80, -20, 40, 40) }).has_value());
}

// The search looks up which steps a box blocks a grid line at a time: its paths are as short as
// those of a plain search that tests every step against every box, and cross none of them.
TEST(OrthogonalRouter, FindsTheShortestWayThroughACrowdOfBoxes)
{
    constexpr double kMargin = 16, kBend = 40;
    // Positions on a coarse grid, so that boxes overlap, touch and share their edges' lines.
    std::uint32_t state = 7;
    auto pick = [&](std::uint32_t n) {
        state = state * 1664525U + 1013904223U;
        return static_cast<double>((state >> 16) % n);
    };
    int found = 0, blocked = 0;
    for (int field = 0; field < 40; ++field) {
        std::vector<Box> boxes, blocks;
        for (int i = 0; i < 9; ++i) {
            boxes.push_back(
                box(pick(12) * 20, pick(12) * 20, 20 + pick(4) * 20, 20 + pick(4) * 20));
            blocks.push_back(boxes.back().inflated(kMargin - 1));
        }
        const Point from { -40, pick(12) * 20 }, to { pick(14) * 20, pick(14) * 20 };
        auto crosses = [&](Point a, Point b) {
            return std::any_of(blocks.begin(), blocks.end(), [&](const Box& o) {
                return std::max(a.x, b.x) > o.x + 0.5 && std::min(a.x, b.x) < o.x + o.width - 0.5
                    && std::max(a.y, b.y) > o.y + 0.5 && std::min(a.y, b.y) < o.y + o.height - 0.5;
            });
        };
        std::set<double> xs { from.x, to.x }, ys { from.y, to.y };
        for (const Box& o : boxes) {
            xs.insert({ o.x - kMargin, o.x + o.width + kMargin });
            ys.insert({ o.y - kMargin, o.y + o.height + kMargin });
        }
        const std::vector<double> X(xs.begin(), xs.end()), Y(ys.begin(), ys.end());
        // The cost of the best way to each point by its last direction, relaxed until it settles.
        constexpr double kFar = 1e18;
        std::map<std::tuple<std::size_t, std::size_t, int>, double> cost;
        auto at = [&](std::size_t i, std::size_t j, int way) {
            auto it = cost.find({ i, j, way });
            return it == cost.end() ? kFar : it->second;
        };
        for (bool changed = true; changed;) {
            changed = false;
            auto relax
                = [&](std::size_t i, std::size_t j, std::size_t ni, std::size_t nj, int way) {
                      const Point a { X[i], Y[j] }, b { X[ni], Y[nj] };
                      const double before
                          = a == from ? 0 : std::min(at(i, j, way), at(i, j, 1 - way) + kBend);
                      const double total = before + std::abs(a.x - b.x) + std::abs(a.y - b.y);
                      if (total < at(ni, nj, way) && !crosses(a, b)) {
                          cost[{ ni, nj, way }] = total;
                          changed = true;
                      }
                  };
            for (std::size_t i = 0; i < X.size(); ++i) {
                for (std::size_t j = 0; j < Y.size(); ++j) {
                    if (i + 1 < X.size()) {
                        relax(i, j, i + 1, j, 0);
                        relax(i + 1, j, i, j, 0);
                    }
                    if (j + 1 < Y.size()) {
                        relax(i, j, i, j + 1, 1);
                        relax(i, j + 1, i, j, 1);
                    }
                }
            }
        }
        const auto gi = static_cast<std::size_t>(std::distance(xs.begin(), xs.find(to.x)));
        const auto gj = static_cast<std::size_t>(std::distance(ys.begin(), ys.find(to.y)));
        const double best = std::min(at(gi, gj, 0), at(gi, gj, 1));
        auto path = shortest_orthogonal(from, to, boxes);
        ASSERT_EQ(path.has_value(), best < kFar) << "field " << field;
        if (!path) {
            ++blocked;
            continue;
        }
        ++found;
        // A simplified path turns at every point between its ends.
        double length = path->size() > 2 ? kBend * static_cast<double>(path->size() - 2) : 0;
        for (std::size_t i = 1; i < path->size(); ++i) {
            const Point a = (*path)[i - 1], b = (*path)[i];
            length += std::abs(a.x - b.x) + std::abs(a.y - b.y);
            EXPECT_FALSE(crosses(a, b)) << "field " << field;
        }
        EXPECT_DOUBLE_EQ(length, best) << "field " << field;
    }
    EXPECT_GT(found, 10);
    EXPECT_GT(blocked, 5);
}

TEST(FixedLayout, PinnedLinesStayOutOfTheirEnds)
{
    // `deepracer` pinned up and to the right of `schema`: the line between them keeps out of both
    // boxes instead of running into deepracer's and up to a port on its top.
    auto g = lay_out(R"(model {
  schema = process "Schema"
  panorama = process "Panorama"
  deepracer = process "DeepRacer"
  deepracer -> panorama
  schema -> deepracer
}
view v {
  include *
  pin schema at 0, 0 size 48, 48
  pin panorama at 369, 235 size 48, 48
  pin deepracer at 186, 24 size 48, 48
}
)",
        "v");
    struct Line {
        const char* id;
        const char* from;
        const char* to;
    };
    for (const Line& line : { Line { "schema->deepracer", "schema", "deepracer" },
             Line { "deepracer->panorama", "deepracer", "panorama" } }) {
        const EdgeRoute* edge = g.edges.find(line.id);
        const Box* from = g.nodes.find(line.from);
        const Box* to = g.nodes.find(line.to);
        ASSERT_TRUE(edge && from && to) << line.id;
        EXPECT_FALSE(hits(edge->points, *from)) << line.id;
        EXPECT_FALSE(hits(edge->points, *to)) << line.id;
    }
}

} // namespace layout_test

namespace layout_test {

using namespace dd;

namespace {

    // Three containers in a view that flows down: `across` runs its children left to right, `back`
    // bottom to top, and `inner`, in `across`, keeps the way `across` flows.
    const char* const kOwnDirections = R"(model {
  across = system "Across" {
    a1 = container
    a2 = container
    a3 = container
    inner = container "Inner" {
      i1 = component
      i2 = component
      i1 -> i2
    }
    a1 -> a2
    a2 -> a3
    a3 -> inner
  }
  back = system "Back" {
    b1 = container
    b2 = container
    b1 -> b2
  }
  top = person
  top -> across.a1
  across -> back
}
view v {
  layout layered direction down
  layout of across direction right
  layout of back direction up
  order across.a2 across.a1
}
)";

} // namespace

TEST(LayeredEngine, FlowsAContainerItsOwnWay)
{
    const Geometry g = lay_out(kOwnDirections, "v");
    auto at = [&](const char* id) {
        const Box* b = g.nodes.find(id);
        if (!b) {
            dd::test::stop(std::string("no box for ") + id);
        }
        return *b;
    };
    // The view flows down: `top` above `across`, `across` above `back`.
    EXPECT_LT(at("top").y + at("top").height, at("across").y);
    EXPECT_LT(at("across").y + at("across").height, at("back").y);
    // `across` flows right, so its chain is a row: one layer after another left to right.
    EXPECT_LT(at("across.a1").x + at("across.a1").width, at("across.a2").x);
    EXPECT_LT(at("across.a2").x + at("across.a2").width, at("across.a3").x);
    // The `order` runs across that flow: the middle of a2 above that of a1.
    EXPECT_LT(at("across.a2").center().y, at("across.a1").center().y);
    EXPECT_TRUE(g.ignored_hints.empty());
    // `inner` inherits it.
    EXPECT_LT(at("across.inner.i1").x + at("across.inner.i1").width, at("across.inner.i2").x);
    // `back` flows up: `b2` above `b1`.
    EXPECT_LT(at("back.b2").y + at("back.b2").height, at("back.b1").y);
    // Every child inside its container.
    for (const char* child : { "across.a1", "across.a2", "across.a3", "across.inner" }) {
        EXPECT_TRUE(at(child).within(at("across"))) << child;
    }
    for (const char* child : { "across.inner.i1", "across.inner.i2" }) {
        EXPECT_TRUE(at(child).within(at("across.inner"))) << child;
    }
    for (const char* child : { "back.b1", "back.b2" }) {
        EXPECT_TRUE(at(child).within(at("back"))) << child;
    }
    // A line inside a container runs the container's way: out of a1's right side.
    const EdgeRoute* line = g.edges.find("across.a1->across.a2");
    ASSERT_NE(line, nullptr);
    EXPECT_DOUBLE_EQ(line->points.front().x, at("across.a1").x + at("across.a1").width);
    // It ends on a2's left side, or on its bottom as a2 is up and to the right.
    const Point end = line->points.back();
    const Box a2 = at("across.a2");
    const bool on_left
        = std::fabs(end.x - a2.x) < 1e-6 && end.y >= a2.y && end.y <= a2.y + a2.height;
    const bool on_bottom
        = std::fabs(end.y - a2.y - a2.height) < 1e-6 && end.x >= a2.x && end.x <= a2.x + a2.width;
    EXPECT_TRUE(on_left || on_bottom) << end.x << ", " << end.y;
    // The picture holds every box.
    for (const auto& b : g.nodes) {
        EXPECT_LE(b.x + b.width, g.width);
        EXPECT_LE(b.y + b.height, g.height);
    }
}

TEST(Constraints, HintsThatCanHoldTogetherAllDo)
{
    // Hints that agree, but which one pass over them used to lose: a box pushed off the line or the
    // side it was put on, a container that grew round what was pushed, two boxes at one place.
    const std::string model = R"(model {
  a = process
  b = process
  c = process
  d = process
  s = system {
    x = container
    y = container
    z = container
    x -> y
    x -> z
  }
  a -> b
  a -> c
  b -> d
  c -> s.x
}
view v {
  layout )";
    for (const char* layout : { "layered direction down", "layered direction right",
             "tree direction down", "grid direction down", "radial", "force" }) {
        for (const char* hints : {
                 "align a s vertically",
                 "align a s vertically\n  pin d at -88, 376",
                 "align s.x s.y vertically",
                 "align s.x s.y vertically\n  pin s.z at 170, 116",
                 "order b c",
                 "order c b",
                 "order s.z s.y",
                 "pin b at 42, 162\n  order c b",
                 "pin b at 42, 162\n  order b c",
                 "pin s.x below s.y\n  pin s.z above s.x",
             }) {
            const Geometry g = lay_out(model + layout + "\n  " + hints + "\n}\n", "v");
            EXPECT_TRUE(g.ignored_hints.empty()) << layout << "\n  " << hints;
        }
    }
}

TEST(LayeredEngine, JudgesAnOrderInAContainerByTheWayTheContainerFlows)
{
    // Two boxes with no line between them share the first layer of a container that flows right,
    // so they stack: an `order` puts the first above the second, and holds, though the view flows
    // down, where an order would run left to right.
    const Geometry g = lay_out(R"(model {
  box = system {
    p = container
    q = container
  }
}
view v {
  layout of box direction right
  order box.q box.p
}
)",
        "v");
    const Box* p = g.nodes.find("box.p");
    const Box* q = g.nodes.find("box.q");
    ASSERT_TRUE(p && q);
    EXPECT_LT(q->y + q->height, p->y);
    EXPECT_DOUBLE_EQ(q->x, p->x);
    EXPECT_TRUE(g.ignored_hints.empty());
}

TEST(LayeredEngine, JudgesAnOrderAcrossContainersByTheLevelThatHoldsThemBoth)
{
    // `across` flows right and `back` down, but a pair from each is placed in the view's top level,
    // which flows down: the order holds when `across` is left of `back`, as the engine puts it, and
    // nothing moves.
    const std::string source = R"(model {
  across = system {
    a1 = container
    a2 = container
    a3 = container
    a1 -> a2
    a1 -> a3
  }
  back = system {
    b1 = container
  }
}
view v {
  layout of across direction right
  order across.a3 back.b1
}
)";
    const Geometry g = lay_out(source, "v");
    const Box* across = g.nodes.find("across");
    const Box* back = g.nodes.find("back");
    ASSERT_TRUE(across && back);
    EXPECT_LT(across->x + across->width, back->x);
    EXPECT_TRUE(g.ignored_hints.empty());
    for (const auto& b : g.nodes) {
        EXPECT_GE(b.x, 0);
        EXPECT_GE(b.y, 0);
    }
}

TEST(LayoutEngines, AnotherAlgorithmJudgesAnOrderByTheViewsDirection)
{
    // A grid flows every container the view's way, so a container's own direction changes nothing,
    // and an order that holds is not reported.
    const std::string source = R"(model {
  box = system {
    p = container
    q = container
  }
  r = person
  s = person
}
view v {
  layout grid
  layout of box direction right
  order box.p box.q
  pin r below s
}
)";
    auto parsed = dsl::parse(source);
    auto view = dd::test::ok(resolve_view(parsed.model, "v"));
    const Geometry g = dd::test::ok(layout(view, create_measure()));
    const Box* p = g.nodes.find("box.p");
    const Box* q = g.nodes.find("box.q");
    ASSERT_TRUE(p && q);
    // The grid fills a row in the order listed, so the order holds across a flow that goes down.
    EXPECT_LT(p->x + p->width / 2, q->x + q->width / 2);
    for (const auto& h : g.ignored_hints) {
        EXPECT_FALSE(std::holds_alternative<OrderHint>(h));
    }
}

namespace {

    /// The route of `a -> b` for `a` and `b` pinned at the screenshot's places, `edgeStyle` set.
    Geometry two_pinned_boxes(const std::string& edge_style, const std::string& route = "",
        const std::string& layout = "fixed")
    {
        return lay_out(R"(style a_b { edgeStyle )" + edge_style + R"( }
model {
  a = process "A"
  b = process "B"
  a_b = a -> b
}
view v {
  include *
  layout )" + layout
                + R"(
  pin a at 500, 80 size 240, 120
  pin b at 80, 320 size 240, 160
)" + route + R"(
}
)",
            "v");
    }

} // namespace

TEST(FixedLayout, APerpendicularLineLeavesTheMiddleOfEachSideSquareToIt)
{
    // The line from a's centre to b's crosses a's bottom (it is steeper than a's diagonal) and b's
    // right side: 16-pixel stubs from their middles, joined straight.
    const Geometry g = two_pinned_boxes("perpendicular");
    const EdgeRoute* route = g.edges.find("a_b");
    ASSERT_NE(route, nullptr);
    EXPECT_EQ(route->points,
        (std::vector<Point> { { 620, 200 }, { 620, 216 }, { 336, 400 }, { 320, 400 } }));
    EXPECT_TRUE(route->stubs);
}

TEST(FixedLayout, APerpendicularLineGoesThroughItsBendPointsAndKeepsItsFixedEnds)
{
    // Each end faces its nearest bend point: a's left side towards (400, 140), b's top towards
    // (200, 250).
    const Geometry bent = two_pinned_boxes("perpendicular", "route a_b via 400, 140 200, 250");
    const EdgeRoute* route = bent.edges.find("a_b");
    ASSERT_NE(route, nullptr);
    EXPECT_EQ(route->points,
        (std::vector<Point> {
            { 500, 140 }, { 484, 140 }, { 400, 140 }, { 200, 250 }, { 200, 304 }, { 200, 320 } }));
    // A fixed end leaves square to its nearest side: `from 1, 0.5` is a's right side.
    const Geometry fixed = two_pinned_boxes("perpendicular", "route a_b from 1, 0.5");
    route = fixed.edges.find("a_b");
    ASSERT_NE(route, nullptr);
    ASSERT_GE(route->points.size(), 2u);
    EXPECT_EQ(route->points[0], (Point { 740, 140 }));
    EXPECT_EQ(route->points[1], (Point { 756, 140 }));
}

TEST(FixedLayout, APerpendicularLineTurnsItsSidesWithATurnedBox)
{
    // b turned a quarter: the side facing a is its unturned top, turned to face right; the stub
    // leaves its middle square to it, along the turned box's right side.
    const Geometry g = two_pinned_boxes("perpendicular", "rotate b 90");
    const EdgeRoute* route = g.edges.find("a_b");
    ASSERT_NE(route, nullptr);
    ASSERT_EQ(route->points.size(), 4u);
    // b's centre is (200, 400); turned, its half-height of 80 lies along x.
    EXPECT_NEAR(route->points[3].x, 280, 1e-9);
    EXPECT_NEAR(route->points[3].y, 400, 1e-9);
    EXPECT_NEAR(route->points[2].x, 296, 1e-9);
    EXPECT_NEAR(route->points[2].y, 400, 1e-9);
}

TEST(FixedLayout, AStraightLineIsOneSegmentAndHasNoStubs)
{
    const Geometry g = two_pinned_boxes("none");
    const EdgeRoute* route = g.edges.find("a_b");
    ASSERT_NE(route, nullptr);
    EXPECT_EQ(route->points.size(), 2u);
    EXPECT_FALSE(route->stubs);
}

TEST(AutomaticLayout, StraightAndPerpendicularLinesAreDrawnFromWhereTheirEndsWerePlaced)
{
    for (const char* algorithm : { "layered", "tree", "grid", "radial", "force" }) {
        const Geometry straight = two_pinned_boxes("none", "", algorithm);
        const EdgeRoute* line = straight.edges.find("a_b");
        ASSERT_NE(line, nullptr) << algorithm;
        EXPECT_EQ(line->points.size(), 2u) << algorithm;
        const Geometry squared = two_pinned_boxes("perpendicular", "", algorithm);
        line = squared.edges.find("a_b");
        const Box* a = squared.nodes.find("a");
        const Box* b = squared.nodes.find("b");
        ASSERT_TRUE(line && a && b) << algorithm;
        ASSERT_EQ(line->points.size(), 4u) << algorithm;
        EXPECT_TRUE(line->stubs) << algorithm;
        // Each stub is 16 long, square to a side, from that side's middle.
        for (std::size_t end : { std::size_t { 0 }, std::size_t { 3 } }) {
            const Point& at = line->points[end];
            const Point& tip = line->points[end == 0 ? 1 : 2];
            const Box& box = end == 0 ? *a : *b;
            EXPECT_DOUBLE_EQ(std::hypot(tip.x - at.x, tip.y - at.y), kPerpendicularStub)
                << algorithm << end;
            EXPECT_TRUE(at.x == tip.x || at.y == tip.y) << algorithm << end;
            const bool middle = at.x == box.x + box.width / 2 || at.y == box.y + box.height / 2;
            EXPECT_TRUE(middle) << algorithm << end;
        }
    }
}

TEST(ToLayoutGraph, EdgeStyleNamesHowALineIsRouted)
{
    auto parsed = dsl::parse(R"(style s { edgeStyle none }
style p { edgeStyle perpendicular }
style o { edgeStyle elbowEdgeStyle }
style m { edgeStyle manhattanEdgeStyle }
style t { edgeStyle sideToSideEdgeStyle }
style q { edgeStyle sequenceEdgeStyle }
model {
  a = process
  b = process
  s = a -> b
  p = a -> b
  o = a -> b
  m = a -> b
  t = a -> b
  q = a -> b
  d = a -> b
}
view v { include * }
)");
    auto view = dd::test::ok(resolve_view(parsed.model, "v"));
    LayoutGraph graph = to_layout_graph(view, create_measure());
    std::map<std::string, EdgeRouting> routing;
    for (const auto& e : graph.edges) {
        routing[e.id] = e.routing;
    }
    EXPECT_EQ(routing["s"], EdgeRouting::Straight);
    EXPECT_EQ(routing["p"], EdgeRouting::Perpendicular);
    EXPECT_EQ(routing["o"], EdgeRouting::Orthogonal);
    EXPECT_EQ(routing["m"], EdgeRouting::Orthogonal);
    EXPECT_EQ(routing["t"], EdgeRouting::Orthogonal);
    // draw.io's sequence style draws no line of its own here: the layout routes it.
    EXPECT_EQ(routing["q"], EdgeRouting::Default);
    EXPECT_EQ(routing["d"], EdgeRouting::Default);
}

TEST(Ports, KeepTheOrderTheyAreDeclaredInOnASide)
{
    // The lines are written in another order than the ports: the ports still come in the order
    // they are declared, and the layout puts the boxes they lead to in that order too, so no two
    // lines cross.
    const char* source = R"(model {
  api = component "API" {
    a = port
    b = port
    c = port
    d = port
  }
  i1 = process "1"
  i2 = process "2"
  i3 = process "3"
  i4 = process "4"
  api.c -> i1
  api.a -> i2
  api.d -> i3
  api.b -> i4
}
view v {
  include *
}
)";
    Geometry g = lay_out(source, "v");
    const Box& api = *g.nodes.find("api");
    std::vector<double> xs;
    for (const char* port : { "api.a", "api.b", "api.c", "api.d" }) {
        const Box& p = *g.nodes.find(port);
        EXPECT_DOUBLE_EQ(p.y + p.height / 2, api.y + api.height) << port;
        xs.push_back(p.x);
    }
    EXPECT_TRUE(std::is_sorted(xs.begin(), xs.end()));
    xs.clear();
    for (const char* box : { "i2", "i4", "i1", "i3" }) {
        xs.push_back(g.nodes.find(box)->x);
    }
    EXPECT_TRUE(std::is_sorted(xs.begin(), xs.end()));
    EXPECT_EQ(crossings(g), 0);
}

TEST(Ports, KeepTheOrderTheyAreDeclaredInDownASide)
{
    // Left to right, the ports on the API's east side are read from the top: a above b above c,
    // and the boxes they lead to in that order, whatever order the lines are written in.
    const char* source = R"(model {
  api = component "API" {
    a = port
    b = port
    c = port
  }
  i1 = process "1"
  i2 = process "2"
  i3 = process "3"
  api.c -> i1
  api.a -> i2
  api.b -> i3
}
view v {
  include *
  layout layered direction right
}
)";
    Geometry g = lay_out(source, "v");
    std::vector<double> ys;
    for (const char* port : { "api.a", "api.b", "api.c" }) {
        ys.push_back(g.nodes.find(port)->y);
    }
    EXPECT_TRUE(std::is_sorted(ys.begin(), ys.end()));
    ys.clear();
    for (const char* box : { "i2", "i3", "i1" }) {
        ys.push_back(g.nodes.find(box)->y);
    }
    EXPECT_TRUE(std::is_sorted(ys.begin(), ys.end()));
    EXPECT_EQ(crossings(g), 0);
}

TEST(Ports, KeepTheirNewOrderWhenLaidOutAgain)
{
    // b is moved above a in the model and a box is added, so the layout starts from the last
    // order and keeps it unless another crosses clearly less: the boxes still swap with the
    // ports rather than keep their places and cross.
    auto four = [](const char* ports, const char* more) {
        return std::string("model {\n  api = component \"API\" {\n") + ports
            + "  }\n  i1 = process \"1\"\n  i2 = process \"2\"\n  i3 = process \"3\"\n"
              "  i4 = process \"4\"\n"
            + more
            + "  api.a -> i1\n  api.b -> i2\n  api.c -> i3\n  api.d -> i4\n}\n"
              "view v {\n  include *\n}\n";
    };
    auto lay_out_after = [](const std::string& source, const Geometry* previous) {
        auto parsed = dsl::parse(source);
        EXPECT_TRUE(parsed.diagnostics.empty());
        auto view = dd::test::ok(resolve_view(parsed.model, "v"));
        return layout_nodes(view, create_measure(), previous);
    };
    const Geometry before = lay_out_after(
        four("    a = port\n    b = port\n    c = port\n    d = port\n", ""), nullptr);
    const Geometry after = lay_out_after(
        four("    b = port\n    a = port\n    c = port\n    d = port\n", "  z = process \"Z\"\n"),
        &before);
    EXPECT_LT(after.nodes.find("api.b")->x, after.nodes.find("api.a")->x);
    EXPECT_LT(after.nodes.find("i2")->x, after.nodes.find("i1")->x);
    EXPECT_EQ(crossings(after), 0);
}

TEST(Ports, OnASideTheFlowDoesNotLeaveByDoNotOrderTheBoxes)
{
    // a is on the east side of a downward flow, declared first: its line is routed from there
    // afterwards, and the boxes below are ordered by b and c, on the bottom side, alone.
    const char* source = R"(model {
  api = component "API" {
    a = port
    b = port
    c = port
  }
  ia = process "A"
  ib = process "B"
  ic = process "C"
  api.c -> ic
  api.a -> ia
  api.b -> ib
}
style api.a { side east }
view v {
  include *
}
)";
    Geometry g = lay_out(source, "v");
    EXPECT_LT(g.nodes.find("api.b")->x, g.nodes.find("api.c")->x);
    EXPECT_LT(g.nodes.find("ib")->x, g.nodes.find("ic")->x);
}

TEST(Ports, CrossedLinesBetweenTwoBoxesStillLetTheOthersBeOrdered)
{
    // p and q lead to t and s of x, two layers down, so their lines cross whatever the order;
    // r's line, beside them, still takes its place in port order, and nothing else crosses.
    const char* source = R"(model {
  api = component "API" {
    p = port
    q = port
    r = port
  }
  x = component "X" {
    s = port
    t = port
  }
  m = process "M"
  i = process "I"
  api.r -> i
  api.p -> x.t
  api.q -> x.s
  api -> m
  m -> x
}
view v {
  include *
}
)";
    Geometry g = lay_out(source, "v");
    EXPECT_LT(g.nodes.find("api.p")->x, g.nodes.find("api.q")->x);
    EXPECT_LT(g.nodes.find("api.q")->x, g.nodes.find("api.r")->x);
    EXPECT_LT(g.nodes.find("x.s")->x, g.nodes.find("x.t")->x);
    EXPECT_GT(g.nodes.find("x")->y, g.nodes.find("m")->y);
    EXPECT_EQ(crossings(g), 1);
}

TEST(Ports, KeepTheDeclaredOrderAroundAPinnedOne)
{
    // a's line goes right and b's left, but a is declared first, so it stays left of b; the
    // pinned c keeps its place. In a fixed layout the boxes stay where they are pinned, so the
    // two lines cross: pinning a or b is how to have it the other way.
    const char* source = R"(model {
  api = component "API" {
    a = port
    b = port
    c = port
  }
  i1 = process "1"
  i2 = process "2"
  api.a -> i2
  api.b -> i1
}
view v {
  include *
  layout fixed
  pin api at 0, 0 size 300, 60
  pin i1 at 0, 200 size 40, 40
  pin i2 at 260, 200 size 40, 40
  pin api.c at 233, 53
}
)";
    Geometry g = lay_out(source, "v");
    EXPECT_LT(g.nodes.find("api.a")->x, g.nodes.find("api.b")->x);
    EXPECT_DOUBLE_EQ(g.nodes.find("api.c")->x, 233);
}

namespace {

    /// Two people in a container and one outside it, with `hints` in the view.
    std::string people(const std::string& hints)
    {
        return R"(model {
  container1 = container "H" {
    person2 = person "P2"
    person1 = person "P1"
  }
  person3 = person "P3"
  person4 = person "P4"
}
view default {
  include *
)" + hints + "}\n";
    }

    Box node(const Geometry& g, std::string_view id)
    {
        const Box* b = g.nodes.find(id);
        EXPECT_NE(b, nullptr) << id;
        return b ? *b : Box { };
    }

    /// Whether `el` is drawn right below `ref`, centred under it.
    ::testing::AssertionResult right_below(const Box& el, const Box& ref)
    {
        if (std::fabs(el.center().x - ref.center().x) < 0.5 && el.y > ref.y + ref.height
            && el.y < ref.y + ref.height + 80) {
            return ::testing::AssertionSuccess();
        }
        return ::testing::AssertionFailure()
            << "at " << el.x << ", " << el.y << " under " << ref.x << ", " << ref.y;
    }

} // namespace

TEST(Constraints, APinBelowAContainerPinnedAtAPointFollowsTheContainer)
{
    const Geometry g = lay_out(
        people("  pin person3 below container1\n  pin container1 at -270, -70\n"), "default");
    const Box c = node(g, "container1");
    EXPECT_DOUBLE_EQ(c.x, -270);
    EXPECT_DOUBLE_EQ(c.y, -70);
    EXPECT_TRUE(right_below(node(g, "person3"), c));
}

TEST(Constraints, AChildsPinAtAPointHoldsWhenItsContainerIsPinnedAfterIt)
{
    const Geometry g = lay_out(people("  pin container1.person1 at 56, 40\n"
                                      "  pin container1 at -270, -150\n"
                                      "  pin container1.person2 at 220, 60\n"
                                      "  pin person3 below container1.person1\n"),
        "default");
    const Box child = node(g, "container1.person1");
    EXPECT_EQ(node(g, "container1").x, -270);
    EXPECT_EQ(node(g, "container1").y, -150);
    EXPECT_DOUBLE_EQ(child.x, -270 + 56);
    EXPECT_DOUBLE_EQ(child.y, -150 + 40);
    EXPECT_TRUE(g.ignored_hints.empty());
    EXPECT_TRUE(right_below(node(g, "person3"), child));
}

TEST(Constraints, AnAlignOnAPinnedElementFollowsItWhereThePinMovesIt)
{
    const Geometry g = lay_out(people("  pin person3 below container1\n"
                                      "  pin container1 at -270, -70\n"
                                      "  align person3 person4\n"),
        "default");
    const Box p3 = node(g, "person3");
    EXPECT_TRUE(right_below(p3, node(g, "container1")));
    EXPECT_NEAR(node(g, "person4").center().y, p3.center().y, 0.5);
}

TEST(Constraints, AChainOfPinsWrittenBackwardsFollowsItsFirstLink)
{
    const Geometry g = lay_out(people("  pin person4 below person3\n"
                                      "  pin person3 below container1\n"
                                      "  pin container1 at -270, -70\n"),
        "default");
    const Box p3 = node(g, "person3");
    EXPECT_TRUE(right_below(p3, node(g, "container1")));
    EXPECT_TRUE(right_below(node(g, "person4"), p3));
}

TEST(Constraints, APinOnAPortStillSaysWhereACycleOfPinsIsCut)
{
    // The first pin places nothing, a port sitting on its owner, but `r` is placed first for it.
    const Geometry g = lay_out(R"(model {
  r = system "R" { p = port "P" }
  s = system "S"
}
view v {
  include *
  layout layered
  pin r.p below r
  pin s right of r
  pin r below s
}
)",
        "v");
    const LayoutHint cut = PinHint { "s", Placement::RightOf, "r" };
    const LayoutHint kept = PinHint { "r", Placement::Below, "s" };
    EXPECT_NE(std::ranges::find(g.ignored_hints, cut), g.ignored_hints.end());
    EXPECT_EQ(std::ranges::find(g.ignored_hints, kept), g.ignored_hints.end());
}

TEST(Constraints, ParentsInACycleEndThePass)
{
    // As a hand-written JSON model may have: x and y in each other, and z in y.
    ResolvedView view;
    view.view.id = "v";
    for (const auto& [id, parent] : { std::pair { "x", "y" }, { "y", "x" }, { "z", "y" } }) {
        Element e;
        e.id = id;
        e.kind = "system";
        e.parent = parent;
        view.elements.push_back(std::move(e));
    }
    Element w;
    w.id = "w";
    w.kind = "system";
    view.elements.push_back(std::move(w));
    view.view.hints = { PinHint { "w", Placement::Below, "z" } };
    for (const char* algorithm : { "layered", "tree", "grid", "radial", "force", "fixed" }) {
        view.view.layout.algorithm = algorithm;
        const Geometry g = layout_nodes(view, create_measure());
        for (const auto& e : view.elements) {
            const Box* b = g.nodes.find(e.id);
            ASSERT_NE(b, nullptr) << algorithm << " " << e.id;
            EXPECT_GT(b->width, 0) << algorithm << " " << e.id;
        }
    }
}

TEST(Constraints, ACycleOfPinsStaysNearWhatItIsPinnedBeside)
{
    // However many other pins the view has, the cycle is placed once.
    std::string hints = "  pin container1 at -270, -70\n  pin person3 below person4\n"
                        "  pin person4 below person3\n  pin person3 below container1\n";
    const Geometry few = lay_out(people(hints), "default");
    for (int i = 0; i < 20; ++i) {
        hints += "  pin container1.person2 left of container1.person1\n";
    }
    const Geometry many = lay_out(people(hints), "default");
    EXPECT_EQ(node(few, "person3"), node(many, "person3"));
    EXPECT_EQ(node(few, "person4"), node(many, "person4"));
    EXPECT_LT(node(many, "person4").y, 400);
}

TEST(Constraints, AnAlignLinesUpOnThePinnedElementWhereverItIsWritten)
{
    // person4 first: the pin below the container holds, and person4 comes along to it.
    const Geometry g = lay_out(people("  pin person3 below container1\n"
                                      "  pin container1 at -270, -70\n"
                                      "  align person4 person3\n"),
        "default");
    const Box p3 = node(g, "person3");
    EXPECT_TRUE(right_below(p3, node(g, "container1")));
    EXPECT_NEAR(node(g, "person4").center().y, p3.center().y, 0.5);
}

TEST(Constraints, AnAlignTheLayoutMissedLinesUpOnThePinnedElement)
{
    // Neither is met by the layout: lining up on person2 meets both.
    const Geometry g = lay_out(people("  pin container1.person2 below person3\n"
                                      "  align person4 container1.person2\n"
                                      "  pin person3 at 400, 0\n"),
        "default");
    const Box p2 = node(g, "container1.person2");
    EXPECT_TRUE(right_below(p2, node(g, "person3")));
    EXPECT_NEAR(node(g, "person4").center().y, p2.center().y, 0.5);
}

TEST(Constraints, APinFollowsAReferenceAnAlignMoves)
{
    const Geometry g = lay_out(people("  pin person4 at 600, 600\n"
                                      "  align person4 person3\n"
                                      "  pin container1.person2 below person3\n"),
        "default");
    const Box p3 = node(g, "person3");
    EXPECT_NEAR(p3.center().y, node(g, "person4").center().y, 0.5);
    EXPECT_TRUE(right_below(node(g, "container1.person2"), p3));
}

TEST(Constraints, APinBesideWhatTheElementHoldsIsLeftAlone)
{
    const Geometry pinned = lay_out(people("  pin container1 below container1.person1\n"
                                           "  pin person3 at 400, 400\n"),
        "default");
    // The layout ignores the pin it cannot meet, so the container is where it is without it.
    const Geometry plain = lay_out(people("  pin person3 at 400, 400\n"), "default");
    EXPECT_EQ(node(pinned, "container1"), node(plain, "container1"));
}

TEST(Constraints, AnAlignMovingTheReferenceKeepsABoxPinnedAtAPointOnIt)
{
    const Geometry g = lay_out(R"(model {
  container1 = container "H" {
    person1 = person "P1"
  }
  person3 = person "P3"
  person4 = person "P4"
  person3 -> container1.person1
}
view default {
  include *
  pin container1.person1 below person3
  pin container1 at -270, -70
  pin person4 at 600, 600
  align person4 person3
}
)",
        "default");
    const Box c = node(g, "container1");
    EXPECT_DOUBLE_EQ(c.x, -270);
    EXPECT_DOUBLE_EQ(c.y, -70);
    EXPECT_TRUE(inside(g, "container1.person1", "container1"));
}

TEST(Constraints, AMetPinInABoxPinnedAtAPointKeepsTheBoxOnItsPoint)
{
    // The layout draws person3 above person1 for the line, which meets the pin; the container's
    // own pin then moves it, and person1 stays in it rather than following person3.
    const Geometry g = lay_out(R"(model {
  container1 = container "H" {
    person1 = person "P1"
  }
  person3 = person "P3"
  person3 -> container1.person1
}
view default {
  include *
  pin container1.person1 below person3
  pin container1 at -270, -70
}
)",
        "default");
    const Box c = node(g, "container1");
    EXPECT_DOUBLE_EQ(c.x, -270);
    EXPECT_DOUBLE_EQ(c.y, -70);
    EXPECT_TRUE(inside(g, "container1.person1", "container1"));
}

TEST(Layout, ContainerIsAtLeastItsSize)
{
    // A container's `size` is the least it takes, in every layout: it grows right and down, its
    // children keep their place, and a size smaller than they need changes nothing.
    const std::string model = R"(model {
  shop = container "Shop" {
    a = process "A"
    b = process "B"
    a -> b
  }
  c = process "C"
  shop.b -> c
}
)";
    for (const std::string_view layout :
        { "layered", "tree", "grid", "radial", "force", "fixed" }) {
        const std::string head = "view v {\n  include *\n  layout " + std::string(layout) + "\n";
        const Geometry wrapped = lay_out(model + head + "}\n", "v");
        const Geometry sized = lay_out(model + head + "  size shop 400, 400\n}\n", "v");
        const Geometry small = lay_out(model + head + "  size shop 20, 20\n}\n", "v");
        const Box* before = wrapped.nodes.find("shop");
        const Box* after = sized.nodes.find("shop");
        ASSERT_NE(before, nullptr) << layout;
        ASSERT_NE(after, nullptr) << layout;
        ASSERT_LT(before->width, 400) << layout;
        EXPECT_DOUBLE_EQ(after->width, 400) << layout;
        EXPECT_DOUBLE_EQ(after->height, 400) << layout;
        for (const std::string_view id : { "shop.a", "shop.b" }) {
            const Box* in = sized.nodes.find(id);
            const Box* was = wrapped.nodes.find(id);
            ASSERT_NE(in, nullptr) << layout;
            ASSERT_NE(was, nullptr) << layout;
            EXPECT_DOUBLE_EQ(in->x - after->x, was->x - before->x) << layout << " " << id;
            EXPECT_DOUBLE_EQ(in->y - after->y, was->y - before->y) << layout << " " << id;
        }
        const Box* same = small.nodes.find("shop");
        ASSERT_NE(same, nullptr) << layout;
        EXPECT_DOUBLE_EQ(same->width, before->width) << layout;
        EXPECT_DOUBLE_EQ(same->height, before->height) << layout;
        // A size that does something is kept quietly; one no larger than the children both ways
        // is reported as a hint that could not be honoured.
        EXPECT_TRUE(sized.ignored_hints.empty()) << layout;
        EXPECT_EQ(small.ignored_hints, (std::vector<LayoutHint> { SizeHint { "shop", 20, 20 } }))
            << layout;
        // Larger one way, it takes effect that way and is not reported; as large as the children
        // one way and smaller the other, it does nothing and is.
        const Geometry wide = lay_out(model + head + "  size shop 400, 20\n}\n", "v");
        ASSERT_NE(wide.nodes.find("shop"), nullptr) << layout;
        EXPECT_DOUBLE_EQ(wide.nodes.find("shop")->width, 400) << layout;
        const Geometry tall = lay_out(model + head + "  size shop 20, 600\n}\n", "v");
        ASSERT_NE(tall.nodes.find("shop"), nullptr) << layout;
        EXPECT_DOUBLE_EQ(tall.nodes.find("shop")->height, 600) << layout;
        EXPECT_TRUE(tall.ignored_hints.empty()) << layout;
        EXPECT_TRUE(wide.ignored_hints.empty()) << layout;
        std::ostringstream exact;
        exact << "  size shop 20, " << before->height << "\n}\n";
        EXPECT_EQ(lay_out(model + head + exact.str(), "v").ignored_hints.size(), 1u) << layout;
    }
    // Pinned in a fixed view, a container takes its pin's box, sized by its `size`: never reported.
    const Geometry held = lay_out(model
            + "view v {\n  include *\n  layout fixed\n  pin shop at 0, 0\n  size shop 20, 20\n}\n",
        "v");
    ASSERT_NE(held.nodes.find("shop"), nullptr);
    EXPECT_DOUBLE_EQ(held.nodes.find("shop")->width, 20);
    EXPECT_TRUE(held.ignored_hints.empty());
    // The constraint pass, which refits a container round children it moved, keeps it too.
    const Geometry pinned = lay_out(
        model + "view v {\n  include *\n  size shop 400, 400\n  pin shop.b right of shop.a\n}\n",
        "v");
    const Box* shop = pinned.nodes.find("shop");
    ASSERT_NE(shop, nullptr);
    EXPECT_GE(shop->width, 400);
    EXPECT_GE(shop->height, 400);
    EXPECT_TRUE(inside(pinned, "shop.b", "shop"));
}

} // namespace layout_test
