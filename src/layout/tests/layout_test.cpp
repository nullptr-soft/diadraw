// Port of packages/layout/src/route.test.ts, plus fixed and sequence layout and rendering checks.
// Byte-for-byte agreement with the TypeScript renderer was checked over the corpus (see src/README.md).

#include <algorithm>
#include <array>
#include <chrono>
#include <gtest/gtest.h>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace layout_test {

using namespace dd;
using dd::test::inside;

namespace {

Box box(double x, double y, double width = 100, double height = 50) { return {x, y, width, height}; }

bool hits(const std::vector<Point>& points, const Box& b) {
  for (std::size_t i = 1; i < points.size(); ++i) {
    const Point& a = points[i - 1];
    const Point& p = points[i];
    if (std::max(a.x, p.x) > b.x && std::min(a.x, p.x) < b.x + b.width && std::max(a.y, p.y) > b.y &&
        std::min(a.y, p.y) < b.y + b.height)
      return true;
  }
  return false;
}

bool orthogonal(const std::vector<Point>& points) {
  for (std::size_t i = 1; i < points.size(); ++i)
    if (points[i].x != points[i - 1].x && points[i].y != points[i - 1].y) return false;
  return true;
}

bool on(const Point& p, const Box& b) { return p.x >= b.x && p.x <= b.x + b.width && p.y >= b.y && p.y <= b.y + b.height; }

Geometry lay_out(const std::string& source, const std::string& view_id) {
  auto parsed = dsl::parse(source);
  EXPECT_TRUE(parsed.diagnostics.empty());
  auto view = dd::test::ok(resolve_view(parsed.model, view_id));
  return dd::test::ok(layout(view, create_measure()));
}

}  // namespace

TEST(OrthogonalRouter, SimplifiesCollinearPoints) {
  EXPECT_EQ(simplify({{0, 0}, {5, 0}, {10, 0}, {10, 5}}), (std::vector<Point>{{0, 0}, {10, 0}, {10, 5}}));
}

TEST(OrthogonalRouter, GoesStraightWhenNothingIsInTheWay) {
  EXPECT_EQ(shortest_orthogonal({0, 0}, {100, 0}, {}), (std::vector<Point>{{0, 0}, {100, 0}}));
}

TEST(OrthogonalRouter, RoutesAroundAnObstacleWithFewBends) {
  Box wall = box(40, -50, 20, 100);
  auto path = shortest_orthogonal({0, 0}, {100, 0}, {wall});
  ASSERT_TRUE(path.has_value());
  EXPECT_FALSE(hits(*path, wall));
  EXPECT_TRUE(orthogonal(*path));
  EXPECT_EQ(path->size(), 4u);  // up, across, down: two bends
}

TEST(OrthogonalRouter, ConnectsFacingSidesAndAvoidsOtherBoxes) {
  Box a = box(0, 0), b = box(300, 0), blocker = box(150, -20, 60, 90);
  auto route = route_edge(a, b, {blocker});
  EXPECT_TRUE(on(route.front(), a));
  EXPECT_TRUE(on(route.back(), b));
  EXPECT_EQ(route_edge(a, b, {}), (std::vector<Point>{{100, 25}, {300, 25}}));
  EXPECT_FALSE(hits(route, blocker));
  EXPECT_TRUE(orthogonal(route));
}

TEST(OrthogonalRouter, PutsLabelsOnTheLongestSegment) {
  EXPECT_EQ(label_on_route({{0, 0}, {0, 10}, {200, 10}}, {40, 10}), (Box{80, 5, 40, 10}));
}

TEST(LabelAnchor, ReadsDrawiosLabelKeysFromAStyle) {
  EXPECT_FALSE(label_anchor_of(std::nullopt));
  EXPECT_FALSE(label_anchor_of(Style{{"endArrow", "open"}}));
  EXPECT_EQ(label_anchor_of(Style{{"labelAt", "0.25"}}), (LabelAnchor{0.25, 0, {0, 0}, {0.5, 0.5}}));
  EXPECT_EQ(label_anchor_of(Style{{"labelAt", "-0.5,5"}, {"labelOffset", "3,-4"}, {"align", "left"},
                                  {"verticalAlign", "bottom"}}),
            (LabelAnchor{-0.5, 5, {3, -4}, {0, 1}}));
  // Past the ends, along stays on the line; a bad value is ignored.
  EXPECT_EQ(label_anchor_of(Style{{"labelAt", "7"}})->along, 1);
  EXPECT_EQ(label_anchor_of(Style{{"labelAt", "x"}, {"align", "right"}, {"verticalAlign", "top"}}),
            (LabelAnchor{0, 0, {0, 0}, {1, 0}}));
}

TEST(LabelAnchor, PlacesTheLabelAlongTheRouteByLength) {
  const std::vector<Point> line{{0, 0}, {100, 0}};
  EXPECT_EQ(label_at(line, {40, 10}, LabelAnchor{}), (Box{30, -5, 40, 10}));
  // A quarter of the way, above the line with draw.io's 2 px spacing.
  EXPECT_EQ(label_at(line, {40, 10}, LabelAnchor{-0.5, 0, {0, 0}, {0.5, 1}}), (Box{5, -12, 40, 10}));
  // AWAY goes to the left of the direction of travel: up on a line to the right, right on one going
  // down. Halfway along a loop out and back is on its middle leg.
  EXPECT_EQ(label_at(line, {40, 10}, LabelAnchor{0, 5, {0, 0}, {0.5, 0.5}}), (Box{30, -10, 40, 10}));
  const std::vector<Point> loop{{0, 0}, {30, 0}, {30, 30}, {10, 30}};
  EXPECT_EQ(label_at(loop, {40, 10}, LabelAnchor{0, 5, {1, 2}, {0, 0.5}}), (Box{38, 7, 40, 10}));
  // At the ends, and on a route of one point.
  EXPECT_EQ(label_at(loop, {40, 10}, LabelAnchor{1, 0, {0, 0}, {0.5, 0.5}}), (Box{-10, 25, 40, 10}));
  EXPECT_EQ(label_at({{7, 8}}, {40, 10}, LabelAnchor{}), (Box{-13, 3, 40, 10}));
}

TEST(FixedLayout, KeepsPinsWrapsContainersAndReportsUnmetHints) {
  auto g = lay_out(R"(model {
  sys = system "System" {
    a = process "A"
    b = process "B"
  }
  c = process "C"
  sys.a -> sys.b "go"
}
view v {
  include *
  layout fixed
  pin sys.a at 10, 20 size 100, 40
  pin sys.b at 200, 20
  pin c below sys.a
}
)", "v");
  EXPECT_EQ(*g.nodes.find("sys.a"), (Box{10, 20, 100, 40}));
  EXPECT_EQ(g.nodes.find("sys.b")->x, 200);
  // The container wraps its children with 16 px padding and 32 px for its title.
  const Box& sys = *g.nodes.find("sys");
  EXPECT_EQ(sys.x, 10 - 16);
  EXPECT_EQ(sys.y, 20 - 32);
  // `c` is unpinned: it goes in the row below everything pinned, and the `pin … below` holds.
  EXPECT_GT(g.nodes.find("c")->y, 60);
  EXPECT_TRUE(g.ignored_hints.empty());
  const EdgeRoute* edge = g.edges.find("sys.a->sys.b");
  ASSERT_NE(edge, nullptr);
  EXPECT_EQ(edge->points.front().x, 110);  // leaves `a` on its right side
  EXPECT_TRUE(edge->label.has_value());
}

TEST(FixedLayout, LinesCrossAGroupTheirEndsAreNotIn) {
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
)", "v");
  const Box& middle = *g.nodes.find("middle");
  ASSERT_LT(middle.x, 50);
  ASSERT_GT(middle.x + middle.width, 50);
  const EdgeRoute* edge = g.edges.find("down");
  ASSERT_NE(edge, nullptr);
  ASSERT_GE(edge->points.size(), 2u);
  for (const Point& p : edge->points) EXPECT_EQ(p.x, 50);
}

namespace {

/// Two 40×40 boxes and one line from `a` to `b` at right angles, with `route` as its route hint.
/// `imported` gives the line a draw.io style of its own.
Geometry right_angled(const std::string& route, bool imported) {
  const std::string line = imported ? R"(  a -> b style "edgeStyle=orthogonalEdgeStyle" prop "drawio.id" "e")" : "  a -> b";
  return lay_out(R"(model {
  a = process "A"
  b = process "B"
)" + line + R"(
}
)" + (imported ? "" : "style relationship { edgeStyle orthogonalEdgeStyle }\n") +
                     R"(view v {
  include *
  layout fixed
  pin a at 0, 0 size 40, 40
  pin b at 300, 200 size 40, 40
  route a -> b )" + route + R"(
}
)",
                 "v");
}

}  // namespace

TEST(FixedLayout, BendsAnImportedLineThroughItsWaypointsAsDrawioDoes) {
  auto points_of = [](const Geometry& g) {
    const EdgeRoute* route = g.edges.find("a->b");
    return route ? route->points : std::vector<Point>{};
  };
  // Each waypoint sets one segment, and the segments alternate: the first waypoint is level with
  // the source, so the first segment runs across to its x, the next down to its y.
  EXPECT_EQ(points_of(right_angled("via 100, 20 100, 220", true)),
            (std::vector<Point>{{40, 20}, {100, 20}, {100, 220}, {300, 220}}));
  // A waypoint on a fixed exit says nothing of the direction, and is the only one: the target
  // decides, and the line runs across and then down into the target's top.
  EXPECT_EQ(points_of(right_angled("via 40, 20 from 1, 0.5", true)),
            (std::vector<Point>{{40, 20}, {320, 20}, {320, 200}}));
  const auto both_fixed = points_of(right_angled("via 40, 20 from 1, 0.5 to 0, 0.5", true));
  ASSERT_FALSE(both_fixed.empty());
  EXPECT_EQ(both_fixed.front(), (Point{40, 20}));
  EXPECT_EQ(both_fixed.back(), (Point{300, 220}));
  // The first waypoint in both of the source's channels says nothing either; the last is level
  // with the target, and working back from it, an odd count makes the first segment run down
  // and an even one across.
  const auto odd = points_of(right_angled("via 20, 20 150, 100 150, 220", true));
  EXPECT_NE(std::find(odd.begin(), odd.end(), Point{150, 20}), odd.end());
  const auto even = points_of(right_angled("via 20, 20 150, 220", true));
  EXPECT_NE(std::find(even.begin(), even.end(), Point{20, 220}), even.end());
}

TEST(FixedLayout, ANativeLineAtRightAnglesPassesThroughEachWaypoint) {
  // As the canvas writes a dragged bend: the line goes through it.
  Geometry g = right_angled("via 100, 20 200, 220", false);
  const EdgeRoute* route = g.edges.find("a->b");
  ASSERT_NE(route, nullptr);
  EXPECT_NE(std::find(route->points.begin(), route->points.end(), Point{200, 220}), route->points.end());
}

TEST(FixedLayout, MeetsASideALineIsFixedToSquareToIt) {
  auto points_of = [](const Geometry& g) {
    const EdgeRoute* route = g.edges.find("a->b");
    return route ? route->points : std::vector<Point>{};
  };
  // The last waypoint is above the target's right side: the line would come down along it. It
  // turns 20 out from the side instead and comes straight in, for an imported line and a native one.
  for (bool imported : {true, false}) {
    const auto points = points_of(right_angled("via 100, 20 330, 100 to 1, 0.5", imported));
    ASSERT_GE(points.size(), 3u) << imported;
    EXPECT_EQ(points.back(), (Point{340, 220})) << imported;
    EXPECT_EQ(points[points.size() - 2], (Point{360, 220})) << imported;
    for (std::size_t i = 1; i < points.size(); ++i)
      EXPECT_TRUE(points[i].x == points[i - 1].x || points[i].y == points[i - 1].y) << imported << " " << i;
  }
  // A line already coming straight in is left as it is.
  const auto straight = points_of(right_angled("via 100, 20 100, 220 to 0, 0.5", true));
  ASSERT_GE(straight.size(), 2u);
  EXPECT_EQ(straight[straight.size() - 2], (Point{100, 220}));
  // So is the source end: leaving the top of `a` sideways turns up first.
  const auto out = points_of(right_angled("via 200, 20 from 0.5, 0", false));
  ASSERT_GE(out.size(), 2u);
  EXPECT_EQ(out.front(), (Point{20, 0}));
  EXPECT_EQ(out[1], (Point{20, -20}));
}

TEST(FixedLayout, BendsAnImportedLineBetweenFacingBoxesHalfwayAsDrawioDoes) {
  auto points_of = [](const Geometry& g) {
    const EdgeRoute* route = g.edges.find("a->b");
    return route ? route->points : std::vector<Point>{};
  };
  // `a` (0..40) faces `b`'s left side (300): out of a's middle, across to halfway, down, in.
  EXPECT_EQ(points_of(right_angled("to 0, 0.5", true)),
            (std::vector<Point>{{40, 20}, {170, 20}, {170, 220}, {300, 220}}));
  // Into the top: down to halfway, across, down.
  EXPECT_EQ(points_of(right_angled("to 0.5, 0", true)),
            (std::vector<Point>{{20, 40}, {20, 120}, {320, 120}, {320, 200}}));
  // Into the far side, the boxes do not face each other: the line goes round as before.
  const auto round = points_of(right_angled("to 1, 0.5", true));
  ASSERT_GE(round.size(), 2u);
  EXPECT_EQ(round.back(), (Point{340, 220}));
  EXPECT_EQ(round[round.size() - 2], (Point{360, 220}));
  // A `from` on the facing side is where the line leaves.
  EXPECT_EQ(points_of(right_angled("from 1, 0.75 to 0, 0.5", true)),
            (std::vector<Point>{{40, 30}, {170, 30}, {170, 220}, {300, 220}}));
  // A `from` on another side: the boxes are not joined face to face, and the line goes as before.
  const auto other = points_of(right_angled("from 0.5, 1 to 0, 0.5", true));
  ASSERT_FALSE(other.empty());
  EXPECT_EQ(other.front(), (Point{20, 40}));
  EXPECT_NE(other, points_of(right_angled("to 0, 0.5", true)));
  // A line that is not imported keeps its old route: it turns next to the side.
  const auto own = points_of(right_angled("to 0, 0.5", false));
  ASSERT_GE(own.size(), 2u);
  EXPECT_EQ(own[own.size() - 2], (Point{280, 220}));
  // The target left of or above the source: into its right side or its bottom.
  auto backward = [&](const std::string& route) {
    return points_of(lay_out(R"(model {
  a = process "A"
  b = process "B"
  a -> b style "edgeStyle=orthogonalEdgeStyle" prop "drawio.id" "e"
}
view v {
  include *
  layout fixed
  pin a at 300, 200 size 40, 40
  pin b at 0, 0 size 40, 40
  route a -> b )" + route + R"(
}
)",
                             "v"));
  };
  EXPECT_EQ(backward("to 1, 0.5"), (std::vector<Point>{{300, 220}, {170, 220}, {170, 20}, {40, 20}}));
  EXPECT_EQ(backward("to 0.5, 1"), (std::vector<Point>{{320, 200}, {320, 120}, {20, 120}, {20, 40}}));
}

TEST(FixedLayout, PlacesAdornmentsOnTheirParentsBoxes) {
  auto g = lay_out(R"(model {
  box = process "Box" {
    icon = process "" style "anchor=1,0;anchorOffset=-27,7" prop "drawio.id" "d1" {
      dot = process "" style "anchor=0.5,1;anchorOffset=-2,-4" prop "drawio.id" "d2"
    }
    loose = process "" style "anchor=0,1" prop "drawio.id" "d3"
    inner = process "Inner"
  }
  wrapper = system "Wrapper" {
    label = process "" style "anchor=0,0;anchorOffset=4,4" prop "drawio.id" "d4"
    member = process "Member"
  }
  odd = system "Odd" {
    a = process "" style "anchor=1" prop "drawio.id" "d5"
    b = process "" style "anchor=a,b" prop "drawio.id" "d6"
    c = process "" style "anchor=1,0,5" prop "drawio.id" "d7"
    d = process "" style "anchor=," prop "drawio.id" "d8"
    e = process "" style "anchor=1e308,0" prop "drawio.id" "d9"
    far = process "" style "anchor=1,1;anchorOffset=1e8,0" prop "drawio.id" "d10"
  }
  grouped = system "Grouped" {
    group "G" {
      g = process "" style "anchor=1,0" prop "drawio.id" "d11"
    }
  }
}
view v {
  include *
  layout fixed
  pin box at 100, 100 size 180, 90
  size box.icon 20, 20
  size box.icon.dot 4, 4
  pin box.inner at 120, 140
  pin box.loose at 0, 0 size 10, 10
  pin wrapper.member at 400, 100 size 100, 40
  size wrapper.label 8, 8
  pin odd at 600, 100 size 100, 100
  pin odd.a at 600, 300 size 10, 10
  pin odd.b at 620, 300 size 10, 10
  pin odd.c at 640, 300 size 10, 10
  pin odd.d at 660, 300 size 10, 10
  pin odd.e at 680, 300 size 10, 10
  size odd.far 10, 10
}
)", "v");
  EXPECT_EQ(*g.nodes.find("box.icon"), (Box{253, 107, 20, 20}));
  // An adornment can carry one; a pin does not move one off its parent (its size is `size`'s).
  EXPECT_EQ(*g.nodes.find("box.icon.dot"), (Box{261, 123, 4, 4}));
  EXPECT_EQ(g.nodes.find("box.loose")->x, 100);
  EXPECT_EQ(g.nodes.find("box.loose")->y, 190);
  // An unpinned container wraps its other children; its adornment sits on the wrapped box.
  const Box& wrapper = *g.nodes.find("wrapper");
  EXPECT_EQ(wrapper, (Box{400 - 16, 100 - 32, 100 + 32, 40 + 48}));
  EXPECT_EQ(*g.nodes.find("wrapper.label"), (Box{wrapper.x + 4, wrapper.y + 4, 8, 8}));
  // Malformed anchors are no anchors: those children stay at their pins.
  for (const char* id : {"odd.a", "odd.b", "odd.c", "odd.d", "odd.e"}) EXPECT_EQ(g.nodes.find(id)->y, 300) << id;
  // An offset out of bounds is no offset: the corner itself.
  EXPECT_EQ(*g.nodes.find("odd.far"), (Box{700, 200, 10, 10}));
  // In a group, an element is laid out with the group, not on its parent.
  const Box* grouped = g.nodes.find("grouped.g");
  ASSERT_NE(grouped, nullptr);
  EXPECT_NE(grouped->y, g.nodes.find("grouped")->y);
}

TEST(SequenceLayout, StacksStepsAndClosesOpenActivations) {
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
)", "login");
  ASSERT_TRUE(g.sequence.has_value());
  const auto& seq = *g.sequence;
  EXPECT_EQ(seq.lifelines.size(), 2u);
  EXPECT_EQ(seq.messages.size(), 3u);
  ASSERT_EQ(seq.frames.size(), 1u);
  EXPECT_EQ(seq.frames[0].separators.size(), 1u);
  EXPECT_EQ(seq.notes.size(), 1u);
  ASSERT_EQ(seq.activations.size(), 1u);  // never deactivated: closed at the end
  // Each message sits below the one before it.
  EXPECT_LT(seq.messages[0].points[0].y, seq.messages[1].points[0].y);
  EXPECT_LT(seq.messages[1].points[0].y, seq.messages[2].points[0].y);
}

// The lifelines come in the order the steps first name them; `order` rearranges them, and
// `include` only picks them.
TEST(SequenceLayout, OrdersLifelinesByOrderNotByInclude) {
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
    auto g = dd::test::ok(layout(dd::test::ok(resolve_view(parsed.model, "v")), create_measure()));
    std::vector<std::pair<double, std::string>> at;
    for (const auto& id : g.sequence->lifelines.keys()) at.emplace_back(g.nodes.find(id)->x, id);
    std::sort(at.begin(), at.end());
    std::vector<std::string> out;
    for (auto& [x, id] : at) out.push_back(id);
    return out;
  };
  using Ids = std::vector<std::string>;
  // A note names a participant as a message does.
  EXPECT_EQ(lifelines("view v of login {\n}\n"), (Ids{"api", "user", "web", "db"}));
  EXPECT_EQ(lifelines("view v of login {\n  include db web user api\n}\n"), (Ids{"api", "user", "web", "db"}));
  EXPECT_EQ(lifelines("view v of login {\n  order user web api db\n}\n"), (Ids{"user", "web", "api", "db"}));
  // The lifelines an `order` leaves out keep their order among themselves.
  EXPECT_EQ(lifelines("view v of login {\n  order db user\n}\n"), (Ids{"api", "db", "user", "web"}));
  // Two lines chain.
  EXPECT_EQ(lifelines("view v of login {\n  include user web db\n  order web user\n  order db web\n}\n"),
            (Ids{"db", "web", "user"}));
  // Contradicting lines: every lifeline is still drawn once, and the others keep their places.
  const Ids contradicted = lifelines("view v of login {\n  order web user\n  order user web\n}\n");
  ASSERT_EQ(contradicted.size(), 4u);
  EXPECT_EQ(contradicted.front(), "api");
  EXPECT_EQ(contradicted.back(), "db");
  // The one not followed is reported, as other layouts report a hint they cannot follow.
  auto parsed = dsl::parse(model + "view v of login {\n  order web user\n  order user web\n}\n");
  auto g = dd::test::ok(layout(dd::test::ok(resolve_view(parsed.model, "v")), create_measure()));
  ASSERT_EQ(g.ignored_hints.size(), 1u);
  EXPECT_EQ(g.ignored_hints[0], (LayoutHint{OrderHint{{"user", "web"}}}));
  // As in a layered view, a name the view does not draw breaks the chain: `web` is not put
  // before `user` here, and the hint is reported.
  EXPECT_EQ(lifelines("view v of login {\n  include user web api\n  order web db user\n}\n"),
            (Ids{"api", "user", "web"}));
  auto gap = dsl::parse(model + "view v of login {\n  include user web api\n  order web db user\n}\n");
  auto gapped = dd::test::ok(layout(dd::test::ok(resolve_view(gap.model, "v")), create_measure()));
  EXPECT_EQ(gapped.ignored_hints, (std::vector<LayoutHint>{OrderHint{{"web", "db", "user"}}}));
}

TEST(Render, DrawsNodesEdgesMarkersAndEscapesText) {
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
  EXPECT_NE(svg.find("<polygon points="), std::string::npos);  // the decision is a rhombus
  EXPECT_NE(svg.find("marker-end=\"url(#dd-m-classic-f-475569)\""), std::string::npos);
  EXPECT_NE(svg.find("<marker id=\"dd-m-classic-f-475569\""), std::string::npos);
  EXPECT_EQ(svg.substr(svg.size() - 6), "</svg>");
}

TEST(Render, TextWidthAndWrappingUseTheFontsAdvanceWidths) {
  // Inter's advance widths, per 2048 em, at 10px.
  EXPECT_DOUBLE_EQ(text_width("il", 10), (496.0 + 496) / 2048 * 10);
  EXPECT_DOUBLE_EQ(text_width("Mw", 10), (1850.0 + 1676) / 2048 * 10);
  EXPECT_DOUBLE_EQ(text_width("A b", 10, Face::InterSemiBold), (1490.0 + 516 + 1278) / 2048 * 10);
  // A bold name wraps sooner than a plain one.
  const double plain = text_width("Order service", 13);
  EXPECT_EQ(wrap_text("Order service", plain, 13).size(), 1u);
  EXPECT_EQ(wrap_text("Order service", plain, 13, Face::InterSemiBold).size(), 2u);
  EXPECT_EQ(wrap_text("one two three", 40, 13), (std::vector<std::string>{"one", "two", "three"}));
  EXPECT_EQ(wrap_text("a\nb", 1000, 13), (std::vector<std::string>{"a", "b"}));
  EXPECT_EQ(wrap_text("  spaced\xC2\xA0out  ", 1000, 13), (std::vector<std::string>{"spaced out"}));
  // A line breaks exactly where text_width says it is too wide.
  double exact = text_width("aa bb", 13);
  EXPECT_EQ(wrap_text("aa bb", exact, 13), (std::vector<std::string>{"aa bb"}));
  EXPECT_EQ(wrap_text("aa bb", exact - 1e-9, 13), (std::vector<std::string>{"aa", "bb"}));
}

TEST(Render, WrappingALongParagraphTakesTimeInItsLength) {
  std::string text;
  for (int i = 0; i < 20000; ++i) text += "word ";
  auto start = std::chrono::steady_clock::now();
  auto lines = wrap_text(text, 1e9, 13);
  auto took = std::chrono::steady_clock::now() - start;
  EXPECT_EQ(lines.size(), 1u);
  // Linear: well under a second even with sanitizers; re-measuring the line per word took minutes.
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

Geometry layered(const std::string& view_id, bool constraints = true) {
  auto parsed = dsl::parse(kLayered);
  EXPECT_TRUE(parsed.diagnostics.empty());
  auto view = dd::test::ok(resolve_view(parsed.model, view_id));
  return layered_layout(to_layout_graph(view, create_measure()), constraints ? view.view.hints : std::vector<LayoutHint>{});
}

}  // namespace

TEST(LayeredEngine, LaysOutAChainLeftToRightAndRoutesEveryEdge) {
  Geometry g = layered("flow", false);
  EXPECT_LT(g.nodes.find("a")->x, g.nodes.find("b")->x);
  EXPECT_LT(g.nodes.find("b")->x, g.nodes.find("c")->x);
  ASSERT_NE(g.edges.find("a->b"), nullptr);
  EXPECT_GE(g.edges.find("a->b")->points.size(), 2u);
  EXPECT_GT(g.width, 0);
}

TEST(LayeredEngine, AppliesAPinTheLayeringCannotExpressInTheConstraintPass) {
  // `c` sits two layers after `a`, so layering alone cannot put it below `a`.
  Geometry g = layered("flow");
  EXPECT_TRUE(g.ignored_hints.empty());
  EXPECT_GE(g.nodes.find("c")->y, g.nodes.find("a")->y + g.nodes.find("a")->height);
}

TEST(LayeredEngine, PlacesNestedNodesInsideTheirContainer) {
  Geometry g = layered("all");
  EXPECT_TRUE(inside(g, "sys.x", "sys"));
  EXPECT_TRUE(inside(g, "sys.y", "sys"));
  for (const char* id : {"a->b", "b->c", "sys.x->sys.y.in", "a->sys.x"}) EXPECT_NE(g.edges.find(id), nullptr) << id;
}

TEST(LayeredEngine, EntersAPortOnItsSide) {
  Geometry g = layered("all");
  const Box& y = *g.nodes.find("sys.y");
  const auto& route = g.edges.find("sys.x->sys.y.in")->points;
  EXPECT_DOUBLE_EQ(route.back().x, y.x);  // the west side
}

TEST(Ports, SitAcrossTheirOwnersEdgeWhereTheirLinesEnd) {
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
  EXPECT_DOUBLE_EQ(route.back().x, http.x);  // at the port's outer edge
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
  const Point c{extra.x + extra.width / 2, extra.y + extra.height / 2};
  EXPECT_TRUE(c.x == api.x || c.y == api.y);
  EXPECT_TRUE(g.ignored_hints.empty());
  // The owner stays a box with its ports on it, and each port's name sits outside it.
  std::string svg = render_svg(view, g);
  EXPECT_TRUE(dd::test::contains(svg, "data-id=\"api.http\""));
  EXPECT_FALSE(dd::test::contains(svg, "stroke-dasharray=\"6 4\""));
}

TEST(Ports, KeepTheirPlaceInAFixedLayout) {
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
  pin b.in at 393, 40
  pin b.out at 380, 50
}
)";
  Geometry g = lay_out(source, "v");
  const Box& in = *g.nodes.find("b.in");
  EXPECT_DOUBLE_EQ(in.x + in.width / 2, 400);  // the east side, nearest to the pin
  EXPECT_DOUBLE_EQ(in.y + in.height / 2, 47);
  EXPECT_DOUBLE_EQ(g.edges.find("a->b.in")->points.back().x, 407);
  // A port with a side stays on it, and its pin slides it along: nearer the east, but north.
  const Box& out = *g.nodes.find("b.out");
  EXPECT_DOUBLE_EQ(out.x + out.width / 2, 387);
  EXPECT_DOUBLE_EQ(out.y + out.height / 2, 0);
  EXPECT_TRUE(g.ignored_hints.empty());
}

TEST(LayeredEngine, KeepsEdgesOrthogonalAndNodesApart) {
  Geometry g = layered("all");
  for (const auto& id : g.edges.keys()) EXPECT_TRUE(orthogonal(g.edges.find(id)->points)) << id;
  std::vector<std::string> leaves{"a", "b", "c", "sys.x", "sys.y"};
  for (std::size_t i = 0; i < leaves.size(); ++i)
    for (std::size_t j = i + 1; j < leaves.size(); ++j) {
      const Box& p = *g.nodes.find(leaves[i]);
      const Box& q = *g.nodes.find(leaves[j]);
      EXPECT_FALSE(overlaps(p, q)) << leaves[i] << " and " << leaves[j];
    }
}

TEST(LayeredEngine, RoutesEveryLineRoundTheNodesWhenAsked) {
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
  const Geometry channels = layered_layout(graph, {});
  const Geometry around = layered_layout(graph, {}, true, nullptr, LayeredRouting::AroundNodes);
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
    for (const auto& n : graph.nodes)
      if (n.id != edge.source && n.id != edge.target) obstacles.push_back(*around.nodes.find(n.id));
    EXPECT_EQ(route.points, route_line(edge, source, target, obstacles)) << edge.id;
    EXPECT_TRUE(orthogonal(route.points)) << edge.id;
    for (const auto& n : graph.nodes) {
      if (n.id == edge.source || n.id == edge.target) continue;
      EXPECT_FALSE(hits(route.points, *around.nodes.find(n.id))) << edge.id << " crosses " << n.id;
    }
  }
  EXPECT_TRUE(around.edges.find("a->c")->label.has_value());
  EXPECT_TRUE(std::ranges::any_of(graph.edges, [&](const LayoutEdge& e) {
    return around.edges.find(e.id)->points != channels.edges.find(e.id)->points;
  })) << "the option changed no line";
}

TEST(LayeredEngine, HonoursOrderHintsAcrossTheFlow) {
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

TEST(LayeredEngine, BreaksCyclesAndHandlesSelfLoops) {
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
  graph.edges.push_back({"b->b", "b", "b", std::nullopt, std::nullopt, std::nullopt, EdgeRouting::Default});
  Geometry g = layered_layout(graph, {});
  EXPECT_EQ(g.edges.size(), 4u);
  ASSERT_NE(g.edges.find("c->a"), nullptr);
  EXPECT_TRUE(g.edges.find("c->a")->label.has_value());
  ASSERT_NE(g.edges.find("b->b"), nullptr);
  EXPECT_EQ(g.edges.find("b->b")->points.size(), 4u);
}

TEST(LayeredEngine, RunsALabelledLineStraightWhenItsLabelFitsInLineWithItsEnds) {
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
  for (const char* id : {"store->worker", "worker->render"}) {
    ASSERT_NE(g.edges.find(id), nullptr) << id;
    EXPECT_EQ(g.edges.find(id)->points.size(), 2u) << id;
  }
}

TEST(LayeredEngine, MovesANodeInLineWithALineThatWouldOtherwiseBend) {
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
  for (const auto& id : g.edges.keys()) bends += g.edges.find(id)->points.size() - 2;
  EXPECT_EQ(bends, 0u);
  // Nothing was pushed into anything else.
  const auto ids = g.nodes.keys();
  for (std::size_t i = 0; i < ids.size(); ++i)
    for (std::size_t j = i + 1; j < ids.size(); ++j) {
      const Box& a = *g.nodes.find(ids[i]);
      const Box& b = *g.nodes.find(ids[j]);
      EXPECT_FALSE(a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height && b.y < a.y + a.height)
          << ids[i] << " overlaps " << ids[j];
    }
}

TEST(LayeredEngine, KeepsNodesThatHintsPlaceWhereTheLayoutPutThem) {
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

/// Proper crossings between the segments of different lines.
int crossings(const Geometry& g) {
  auto cross = [](Point o, Point a, Point b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); };
  auto proper = [&](Point a, Point b, Point c, Point d) {
    const double d1 = cross(c, d, a), d2 = cross(c, d, b), d3 = cross(a, b, c), d4 = cross(a, b, d);
    return ((d1 > 1e-6 && d2 < -1e-6) || (d1 < -1e-6 && d2 > 1e-6)) &&
           ((d3 > 1e-6 && d4 < -1e-6) || (d3 < -1e-6 && d4 > 1e-6));
  };
  const auto ids = g.edges.keys();
  int n = 0;
  for (std::size_t i = 0; i < ids.size(); ++i)
    for (std::size_t j = i + 1; j < ids.size(); ++j) {
      const auto& p = g.edges.find(ids[i])->points;
      const auto& q = g.edges.find(ids[j])->points;
      for (std::size_t s = 1; s < p.size(); ++s)
        for (std::size_t t = 1; t < q.size(); ++t)
          if (proper(p[s - 1], p[s], q[t - 1], q[t])) ++n;
    }
  return n;
}

}  // namespace

TEST(LayeredEngine, KeepsTheNodesOfAContainerWhoseLinesLeaveItInPlace) {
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
TEST(Cost, StraighteningLinesRoundAHubTakesAboutAsLongAsWithoutIt) {
  auto triangles = [](int n, bool hub) {
    std::string s = "model {\n  hub = process \"Hub\"\n";
    for (int i = 0; i < n; ++i) {
      const std::string k = std::to_string(i);
      const std::string from = hub ? "hub" : "c" + k;
      if (!hub) s += "  c" + k + " = process \"C" + k + "\"\n";
      s += "  a" + k + " = process \"A" + k + "\"\n  b" + k + " = process \"B" + k + "\"\n";
      s += "  " + from + " -> a" + k + "\n  a" + k + " -> b" + k + "\n  " + from + " -> b" + k + "\n";
    }
    return s + "}\nview v {\n  include *\n  layout layered direction down\n}\n";
  };
  auto seconds = [&](bool hub) {
    auto parsed = dd::test::parse_clean(triangles(200, hub));
    auto view = dd::test::ok(resolve_view(parsed.model, "v"));
    const LayoutGraph graph = to_layout_graph(view, create_measure());
    return dd::test::fastest_seconds([&] { (void)layered_layout(graph, {}); });
  };
  const double without = seconds(false), with = seconds(true);
  EXPECT_LT(with, 10 * without + 0.01) << without << " s without the hub, " << with << " s with it";
}

TEST(ToLayoutGraph, AStyleBlockThatNamesALineRoutesItAtRightAngles) {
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
  for (const auto& e : graph.edges)
    EXPECT_EQ(e.routing, e.id == "calls" ? EdgeRouting::Orthogonal : EdgeRouting::Default) << e.id;
}

TEST(LayeredLayout, EdgesMeetDiamondAndEllipseOutlinesNotTheirBoxes) {
  dd::editor::Session session(R"(model {
  check = decision "Valid?"
  yes = process "Go on"
  no = process "Stop"
  done = process "Done" shape ellipse
  check -> yes "yes"
  check -> no "no"
  yes -> done
}
view v { include *  layout layered direction down }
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
      double on = std::abs(pts.front().x - cx) / (d.width / 2) + std::abs(pts.front().y - cy) / (d.height / 2);
      EXPECT_NEAR(on, 1, 0.01) << id;
    }
    if (id == "yes->done") {
      const dd::Box& e = *g.nodes.find("done");
      double dx = (pts.back().x - e.x - e.width / 2) / (e.width / 2), dy = (pts.back().y - e.y - e.height / 2) / (e.height / 2);
      EXPECT_NEAR(dx * dx + dy * dy, 1, 0.02);
    }
  }
}

TEST(Rotation, LinesMeetATurnedBoxOnItsTurnedOutlineInAFixedView) {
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
)", "v");
  EXPECT_EQ(*g.rotations.find("b"), 90);
  EXPECT_FALSE(g.rotations.contains("a"));
  // Upright, b's left edge is at x 300; turned a quarter, its outline is 20 either side of 350.
  EXPECT_NEAR(g.edges.find("a->b")->points.back().x, 330, 1e-9);
}

TEST(Rotation, EveryAutoLayoutKeepsSizesAndMakesRoomForTurns) {
  for (const char* algorithm : {"layered", "tree", "grid", "radial", "force"}) {
    auto g = lay_out(std::string(R"(model {
  a = process "A"
  b = process "B"
  c = process "C"
  a -> b
  a -> c
}
view v {
  include *
  layout )") + algorithm + R"(
  size a 220, 30
  rotate b 90
}
)", "v");
    SCOPED_TRACE(algorithm);
    EXPECT_EQ(g.nodes.find("a")->width, 220);
    EXPECT_EQ(g.nodes.find("a")->height, 30);
    ASSERT_TRUE(g.rotations.contains("b"));
    // The turned b does not cover a or c.
    Box b = rotated_bounds(*g.nodes.find("b"), 90);
    for (const char* other : {"a", "c"}) {
      const Box& o = *g.nodes.find(other);
      EXPECT_FALSE(overlaps(b, o)) << other;
    }
    EXPECT_TRUE(g.ignored_hints.empty());
  }
}

TEST(Rotation, ContainersAndSequenceViewsDoNotTurnAndSay) {
  auto g = lay_out(R"(model {
  s = system "S" {
    a = container "A"
  }
  b = person "B"
}
view v {
  include s s.a
  rotate s 45
}
)", "v");
  EXPECT_FALSE(g.rotations.contains("s"));
  EXPECT_EQ(g.ignored_hints.size(), 1u);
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
)", "q");
  EXPECT_TRUE(q.rotations.empty());
  EXPECT_EQ(q.ignored_hints.size(), 1u);
}

TEST(OrthogonalRouter, KeepsANarrowerMarginWhereShapesStandCloser) {
  // A shape 20 px above the target leaves no room for the full margin into its top.
  Box source = box(300, 100), target = box(0, 200), above = box(0, 130);
  auto route = route_edge(source, target, {above}, std::nullopt, PortSide::North);
  EXPECT_EQ(route.back(), (Point{50, 200}));
  EXPECT_LT(route[route.size() - 2].y, 200);
  EXPECT_FALSE(hits(route, above));
  EXPECT_TRUE(orthogonal(route));
}

TEST(OrthogonalRouter, ANarrowGapIsNoShortcutWhileTheEndsHaveRoom) {
  // A 20 px gap between two walls, straight between the boxes' facing sides: the full margin goes
  // round the walls, held to the sides or not, since neither end is boxed in.
  Box a = box(0, 0), b = box(300, 0), top = box(150, -200, 60, 215), bottom = box(150, 35, 60, 200);
  auto unheld = route_edge(a, b, {top, bottom});
  EXPECT_GT(unheld.size(), 2u);
  EXPECT_FALSE(hits(unheld, top));
  EXPECT_FALSE(hits(unheld, bottom));
  auto held = route_edge(a, b, {top, bottom}, PortSide::East, PortSide::West);
  EXPECT_GT(held.size(), 2u);
  EXPECT_FALSE(hits(held, top));
  EXPECT_FALSE(hits(held, bottom));
}

TEST(OrthogonalRouter, ALineNotHeldToASideKeepsTheFullMargin) {
  // The shape 20 px above the target boxes in its top; a line free to pick its sides comes in from
  // another one, with the full margin.
  Box source = box(300, 100), target = box(0, 200), above = box(0, 130);
  auto route = route_edge(source, target, {above});
  EXPECT_FALSE(hits(route, above));
  EXPECT_NE(route.back(), (Point{50, 200}));
}

TEST(OrthogonalRouter, KeepsClearOfATargetWhoseStubLiesInItsSourcesMargin) {
  // The target's left stub falls in the source's margin: the line still keeps clear of both, with
  // one bend.
  const Box source = box(80, 150, 70, 30), target = box(170, 140, 20, 20);
  auto route = route_edge(source, target, {box(170, 30, 20, 20)});
  EXPECT_LE(route.size(), 3u);
  EXPECT_FALSE(hits(route, source));
  EXPECT_FALSE(hits(route, target));
  EXPECT_TRUE(orthogonal(route));
}

TEST(OrthogonalRouter, NeverRunsThroughItsOwnEnds) {
  // An icon up and to the right of the line's source: the target's top is the cheapest port if
  // the target is not in the way, and a line across to above its middle and down into it would
  // cut through its left half. The line comes into its left side instead.
  const Box source = box(12, 12, 48, 48), target = box(186, 24, 48, 48);
  auto route = route_edge(source, target, {});
  EXPECT_FALSE(hits(route, source));
  EXPECT_FALSE(hits(route, target));
  EXPECT_TRUE(orthogonal(route));
  EXPECT_EQ(route.front(), (Point{60, 36}));  // out of the source's right side
  EXPECT_EQ(route.back(), (Point{186, 48}));  // into the target's left side
  // The same the other way round: no leaving through the source's back.
  auto back = route_edge(target, source, {});
  EXPECT_FALSE(hits(back, source));
  EXPECT_FALSE(hits(back, target));
}

TEST(OrthogonalRouter, NeverRunsThroughItsOwnEndsOnAnySide) {
  // Ends offset every way, from 6 px apart to far, with either end held to each side or free: no
  // segment crosses either box. Only boxes that overlap are skipped. (A gap of a pixel or two
  // leaves a line held to the sides that face into it no room.)
  const Box source = box(0, 0, 48, 48);
  const std::array<std::optional<PortSide>, 5> sides{std::nullopt, PortSide::North, PortSide::South, PortSide::East,
                                                     PortSide::West};
  for (double dx : {-300.0, -120.0, -60.0, -59.0, -54.0, 0.0, 54.0, 59.0, 60.0, 120.0, 300.0})
    for (double dy : {-200.0, -60.0, -54.0, -12.0, 0.0, 12.0, 54.0, 60.0, 200.0}) {
      const Box target = box(dx, dy, 48, 48);
      if (overlaps(source, target)) continue;
      for (std::size_t s = 0; s < sides.size(); ++s)
        for (std::size_t t = 0; t < sides.size(); ++t) {
          SCOPED_TRACE(testing::Message() << "target at " << dx << ", " << dy << ", sides " << s << ", " << t);
          auto route = route_edge(source, target, {}, sides[s], sides[t]);
          EXPECT_FALSE(hits(route, source));
          EXPECT_FALSE(hits(route, target));
          EXPECT_TRUE(orthogonal(route));
        }
    }
}

TEST(OrthogonalRouter, GoesThroughItsSourceOnlyWhenNothingElseLeadsOut) {
  // Walls close the source's right side in, so the only way from a stub there runs back through
  // the source: the line still reaches its target through the source, and misses the walls.
  const Box source = box(0, 0, 48, 48), target = box(-300, 200, 48, 48);
  const std::vector<Box> walls{box(-100, -20, 200, 10), box(-100, 58, 200, 10), box(80, -20, 10, 88)};
  auto route = route_edge(source, target, walls, PortSide::East, std::nullopt);
  EXPECT_EQ(route.front(), (Point{48, 24}));
  EXPECT_TRUE(on(route.back(), target));
  EXPECT_TRUE(orthogonal(route));
  for (const Box& wall : walls) EXPECT_FALSE(hits(route, wall));
  EXPECT_TRUE(hits(route, source));
}

TEST(OrthogonalRouter, FindsNoWayToAGoalInsideAnObstacle) {
  EXPECT_FALSE(shortest_orthogonal({0, 0}, {100, 0}, {box(80, -20, 40, 40)}).has_value());
  EXPECT_TRUE(shortest_orthogonal({100, 0}, {100, 0}, {box(80, -20, 40, 40)}).has_value());
}

TEST(FixedLayout, PinnedLinesStayOutOfTheirEnds) {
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
)", "v");
  struct Line {
    const char* id;
    const char* from;
    const char* to;
  };
  for (const Line& line : {Line{"schema->deepracer", "schema", "deepracer"}, Line{"deepracer->panorama", "deepracer", "panorama"}}) {
    const EdgeRoute* edge = g.edges.find(line.id);
    const Box* from = g.nodes.find(line.from);
    const Box* to = g.nodes.find(line.to);
    ASSERT_TRUE(edge && from && to) << line.id;
    EXPECT_FALSE(hits(edge->points, *from)) << line.id;
    EXPECT_FALSE(hits(edge->points, *to)) << line.id;
  }
}

}  // namespace layout_test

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

}  // namespace

TEST(LayeredEngine, FlowsAContainerItsOwnWay) {
  const Geometry g = lay_out(kOwnDirections, "v");
  auto at = [&](const char* id) {
    const Box* b = g.nodes.find(id);
    if (!b) dd::test::stop(std::string("no box for ") + id);
    return *b;
  };
  // The view flows down: `top` above `across`, `across` above `back`.
  EXPECT_LT(at("top").y + at("top").height, at("across").y);
  EXPECT_LT(at("across").y + at("across").height, at("back").y);
  // `across` flows right, so its chain is a row: one layer after another left to right.
  EXPECT_LT(at("across.a1").x + at("across.a1").width, at("across.a2").x);
  EXPECT_LT(at("across.a2").x + at("across.a2").width, at("across.a3").x);
  EXPECT_DOUBLE_EQ(at("across.a1").y + at("across.a1").height / 2, at("across.a2").y + at("across.a2").height / 2);
  // `inner` inherits it.
  EXPECT_LT(at("across.inner.i1").x + at("across.inner.i1").width, at("across.inner.i2").x);
  // `back` flows up: `b2` above `b1`.
  EXPECT_LT(at("back.b2").y + at("back.b2").height, at("back.b1").y);
  // Every child inside its container.
  for (const char* child : {"across.a1", "across.a2", "across.a3", "across.inner"})
    EXPECT_TRUE(inside(at(child), at("across"))) << child;
  for (const char* child : {"across.inner.i1", "across.inner.i2"})
    EXPECT_TRUE(inside(at(child), at("across.inner"))) << child;
  for (const char* child : {"back.b1", "back.b2"}) EXPECT_TRUE(inside(at(child), at("back"))) << child;
  // A line inside a container runs the container's way: from a1's right side to a2's left.
  const EdgeRoute* line = g.edges.find("across.a1->across.a2");
  ASSERT_NE(line, nullptr);
  EXPECT_DOUBLE_EQ(line->points.front().x, at("across.a1").x + at("across.a1").width);
  EXPECT_DOUBLE_EQ(line->points.back().x, at("across.a2").x);
  // The picture holds every box.
  for (const auto& b : g.nodes) {
    EXPECT_LE(b.x + b.width, g.width);
    EXPECT_LE(b.y + b.height, g.height);
  }
}

TEST(LayeredEngine, JudgesAnOrderInAContainerByTheWayTheContainerFlows) {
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
)", "v");
  const Box* p = g.nodes.find("box.p");
  const Box* q = g.nodes.find("box.q");
  ASSERT_TRUE(p && q);
  EXPECT_LT(q->y + q->height, p->y);
  EXPECT_DOUBLE_EQ(q->x, p->x);
  EXPECT_TRUE(g.ignored_hints.empty());
}

TEST(LayeredEngine, JudgesAnOrderAcrossContainersByTheLevelThatHoldsThemBoth) {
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

TEST(LayoutEngines, AnotherAlgorithmJudgesAnOrderByTheViewsDirection) {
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
  for (const auto& h : g.ignored_hints) EXPECT_FALSE(std::holds_alternative<OrderHint>(h));
}

}  // namespace layout_test
