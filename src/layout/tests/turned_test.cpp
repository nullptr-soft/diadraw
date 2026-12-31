// Turning an element with others in it: the element and what is drawn in it turn as one piece.

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <gtest/gtest.h>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/layout/layout.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

#include "../src/layout_steps.hpp"

namespace turned_test {

using namespace dd;

namespace {

    Geometry lay_out(const std::string& source)
    {
        const Model model = test::parsed_model(source);
        return test::ok(layout(test::ok(resolve_view(model, "v")), create_measure()));
    }

    constexpr std::string_view kShop = R"(model {
  shop = system "Shop" {
    cart = container "Cart"
    orders = container "Orders"
    cart -> orders "places"
  }
  buyer = person "Buyer"
  buyer -> shop.cart
  shop -> buyer
}
view v {
  include *
)";

    /// How far `p` is outside `b` turned `degrees`: 0 on its outline, negative inside.
    double off_outline(Point p, const Box& b, double degrees)
    {
        const Point c = b.center(), q = p.rotated(c, -degrees);
        return std::max(std::abs(q.x - c.x) - b.width / 2, std::abs(q.y - c.y) - b.height / 2);
    }

    /// `child`'s centre from `parent`'s, before the parent's turn.
    Point inside(const Geometry& g, std::string_view parent, std::string_view child)
    {
        const Box b = upright_beside(g, parent, *g.nodes.find(child));
        const Point p = g.nodes.find(parent)->center();
        return { b.center().x - p.x, b.center().y - p.y };
    }

} // namespace

TEST(TurnedWhole, KeepsItsArrangementAndTurnsItInEveryLayout)
{
    for (const char* algorithm : { "layered", "tree", "grid", "radial", "force" }) {
        SCOPED_TRACE(algorithm);
        const std::string view = std::string(kShop) + "  layout " + algorithm + "\n";
        const Geometry upright = lay_out(view + "}\n");
        const Geometry g = lay_out(view + "  rotate shop 30\n}\n");
        EXPECT_TRUE(g.ignored_hints.empty());
        const Box& shop = *g.nodes.find("shop");
        EXPECT_NEAR(shop.width, upright.nodes.find("shop")->width, 1e-6);
        EXPECT_NEAR(shop.height, upright.nodes.find("shop")->height, 1e-6);
        for (const char* id : { "shop", "shop.cart", "shop.orders" }) {
            ASSERT_TRUE(g.rotations.contains(id)) << id;
            EXPECT_EQ(*g.rotations.find(id), 30) << id;
            const Point now = inside(g, "shop", id), was = inside(upright, "shop", id);
            EXPECT_NEAR(now.x, was.x, 1e-6) << id;
            EXPECT_NEAR(now.y, was.y, 1e-6) << id;
        }
        EXPECT_FALSE(g.rotations.contains("buyer"));
        // Room is left for the turned shape.
        EXPECT_FALSE(shop.rotated(30).overlaps(*g.nodes.find("buyer")));
        // Every line meets the outlines it is written on: inside, to a child, and to the whole.
        for (const auto& [line, from, to] : std::array<std::array<const char*, 3>, 3> {
                 { { "shop.cart->shop.orders", "shop.cart", "shop.orders" },
                     { "buyer->shop.cart", "buyer", "shop.cart" },
                     { "shop->buyer", "shop", "buyer" } } }) {
            const EdgeRoute* route = g.edges.find(line);
            ASSERT_TRUE(route) << line;
            auto turn = [&](const char* id) {
                const double* d = g.rotations.find(id);
                return d ? *d : 0.0;
            };
            EXPECT_NEAR(off_outline(route->points.front(), *g.nodes.find(from), turn(from)), 0, 0.1)
                << line;
            EXPECT_NEAR(off_outline(route->points.back(), *g.nodes.find(to), turn(to)), 0, 0.1)
                << line;
        }
    }
}

TEST(TurnedWhole, ALineInsideTurnsAndOneToTheOutsideStaysSquareToThePage)
{
    const Geometry upright = lay_out(std::string(kShop) + "}\n");
    const Geometry g = lay_out(std::string(kShop) + "  rotate shop 90\n}\n");
    const auto& was = upright.edges.find("shop.cart->shop.orders")->points;
    const auto& now = g.edges.find("shop.cart->shop.orders")->points;
    ASSERT_EQ(was.size(), now.size());
    // Down the page before, to the left after a quarter turn clockwise.
    EXPECT_GT(was.back().y, was.front().y);
    EXPECT_NEAR(now.back().y, now.front().y, 1e-6);
    EXPECT_LT(now.back().x, now.front().x);
    // Its text keeps its size, upright.
    const auto& label = g.edges.find("shop.cart->shop.orders")->label;
    ASSERT_TRUE(label);
    EXPECT_EQ(label->width, upright.edges.find("shop.cart->shop.orders")->label->width);
    const auto& across = g.edges.find("buyer->shop.cart")->points;
    for (std::size_t i = 1; i < across.size(); ++i) {
        EXPECT_TRUE(std::abs(across[i].x - across[i - 1].x) < 1e-6
            || std::abs(across[i].y - across[i - 1].y) < 1e-6);
    }
}

TEST(TurnedWhole, TurnsAddUpInsideEachOther)
{
    const Geometry g = lay_out(R"(model {
  a = system "A" {
    b = container "B" {
      c = component "C"
      d = component "D"
      c -> d
    }
    e = container "E"
    e -> b.c
  }
  f = person "F"
  f -> a.b.d
}
view v {
  include *
  rotate a 45
  rotate a.b 30
  rotate a.b.c -75
}
)");
    EXPECT_TRUE(g.ignored_hints.empty());
    EXPECT_EQ(*g.rotations.find("a"), 45);
    EXPECT_EQ(*g.rotations.find("a.e"), 45);
    EXPECT_EQ(*g.rotations.find("a.b"), 75);
    EXPECT_EQ(*g.rotations.find("a.b.d"), 75);
    EXPECT_FALSE(g.rotations.contains("a.b.c")); // back upright
    // Each is still inside what holds it.
    for (const auto& [child, parent] : std::array<std::array<const char*, 2>, 4> {
             { { "a.b", "a" }, { "a.e", "a" }, { "a.b.c", "a.b" }, { "a.b.d", "a.b" } } }) {
        for (const Point& p : g.nodes.find(child)->corners()) {
            const double* own = g.rotations.find(child);
            const Point corner = p.rotated(g.nodes.find(child)->center(), own ? *own : 0);
            EXPECT_LE(off_outline(corner, *g.nodes.find(parent), *g.rotations.find(parent)), 1e-6)
                << child;
        }
    }
    for (const char* line : { "a.b.c->a.b.d", "a.e->a.b.c", "f->a.b.d" }) {
        EXPECT_TRUE(g.edges.contains(line)) << line;
    }
    EXPECT_NEAR(
        off_outline(g.edges.find("f->a.b.d")->points.back(), *g.nodes.find("a.b.d"), 75), 0, 0.1);
}

TEST(TurnedWhole, TurnsAboutItsMiddleWhereAFixedViewPinsIt)
{
    const std::string source = std::string(kShop) + R"(  layout fixed
  pin shop at 0, 0 size 300, 200
  pin shop.cart at 20, 40 size 100, 40
  pin shop.orders at 180, 140 size 100, 40
  pin buyer at 500, 80 size 60, 60
  rotate shop 90
}
)";
    const Geometry g = lay_out(source);
    EXPECT_TRUE(g.ignored_hints.empty());
    EXPECT_EQ(*g.nodes.find("shop"), (Box { 0, 0, 300, 200 }));
    // Its middle is 150, 100; the cart's, 70, 60, goes a quarter turn clockwise about it.
    EXPECT_NEAR(g.nodes.find("shop.cart")->center().x, 190, 1e-6);
    EXPECT_NEAR(g.nodes.find("shop.cart")->center().y, 20, 1e-6);
    EXPECT_NEAR(off_outline(g.edges.find("buyer->shop.cart")->points.back(),
                    *g.nodes.find("shop.cart"), 90),
        0, 0.1);
}

TEST(TurnedWhole, PortsAndRowsTurnWithTheirOwner)
{
    const Geometry g = lay_out(R"(model {
  api = container "Api" {
    http = port "http"
  }
  user = person "User"
  user -> api.http
}
view v {
  include *
  rotate api 90
}
style api.http {
  side east
}
)");
    EXPECT_TRUE(g.ignored_hints.empty());
    ASSERT_TRUE(g.rotations.contains("api.http"));
    EXPECT_EQ(*g.rotations.find("api.http"), 90);
    // On the east side before the turn, so at the bottom after it.
    const Box api = g.nodes.find("api")->rotated(90), port = g.nodes.find("api.http")->rotated(90);
    EXPECT_NEAR(port.center().x, api.center().x, 1e-6);
    EXPECT_GE(port.y + port.height, api.y + api.height);
    EXPECT_NEAR(
        off_outline(g.edges.find("user->api.http")->points.back(), *g.nodes.find("api.http"), 90),
        0, 0.1);
}

TEST(TurnedWhole, ALineToARowOfATurnedTableEndsAtTheRowsSide)
{
    const Model model = test::parsed_model(R"(import "er"
model {
  customer = er:entity "Customer" {
    id = er:attribute "id"
    name = er:attribute "name"
  }
  buyer = person "Buyer"
  buyer -> customer.name
}
view v {
  include *
  rotate customer 15
}
)");
    const Geometry g = test::layout_with_libraries(model, "v");
    ASSERT_EQ(g.row_tables.size(), 2u);
    EXPECT_EQ(*g.rotations.find("customer.name"), 15);
    EXPECT_EQ(g.nodes.size(), 4u); // nothing is left of how the line was routed
    const Box& row = *g.nodes.find("customer.name");
    const Point end
        = g.edges.find("buyer->customer.name")->points.back().rotated(row.center(), -15);
    EXPECT_NEAR(end.y, row.center().y, 1e-6);
    EXPECT_NEAR(std::abs(end.x - row.center().x), row.width / 2, 1e-6);
}

TEST(TurnedWhole, AFixedEndIsOnItsBoxAsTurned)
{
    // In a fixed view, a line's `from` and `to` are fractions of its boxes before their turns.
    auto drawn = [](const std::string& more) {
        return lay_out(R"(model {
  shop = system "Shop" {
    cart = container "Cart"
    orders = container "Orders"
  }
  buyer = person "Buyer"
  buy = buyer -> shop.cart
  inner = shop.cart -> shop.orders
}
style relationship { edgeStyle orthogonalEdgeStyle }
view v {
  include *
  layout fixed
  pin shop at 0, 0 size 300, 200
  pin shop.cart at 20, 40 size 100, 40
  pin shop.orders at 180, 140 size 100, 40
  pin buyer at 500, 80 size 60, 60
  rotate shop 30
  route inner from 0.5, 1 to 0, 0.5
)" + more + "}\n");
    };
    auto at = [](const Geometry& g, std::string_view id, Point port) {
        const Box& box = *g.nodes.find(id);
        const double* turn = g.rotations.find(id);
        return box.at(port).rotated(box.center(), turn ? *turn : 0);
    };
    auto near = [](Point p, Point expected) {
        return std::hypot(p.x - expected.x, p.y - expected.y) < 0.01;
    };
    for (const std::string turn : { "", "  rotate shop.cart 10\n" }) {
        // From a side of the upright box: round the boxes, to the turned one's outline.
        Geometry g = drawn(turn + "  route buy from 0.5, 0\n");
        EXPECT_TRUE(g.ignored_hints.empty());
        EXPECT_EQ(*g.rotations.find("shop.cart"), turn.empty() ? 30 : 40);
        const auto& out = g.edges.find("buy")->points;
        EXPECT_EQ(out.front(), (Point { 530, 80 }));
        EXPECT_EQ(out[1].x, 530); // straight up from its top
        EXPECT_LT(out[1].y, 80);
        EXPECT_NEAR(
            off_outline(out.back(), *g.nodes.find("shop.cart"), *g.rotations.find("shop.cart")), 0,
            0.1);
        // The line inside keeps both its ends, turned with their boxes.
        const auto& inner = g.edges.find("inner")->points;
        EXPECT_TRUE(near(inner.front(), at(g, "shop.cart", { 0.5, 1 })));
        EXPECT_TRUE(near(inner.back(), at(g, "shop.orders", { 0, 0.5 })));
        // An end fixed on the turned box.
        g = drawn(turn + "  route buy from 0.5, 0 to 1, 0.5\n");
        const auto& both = g.edges.find("buy")->points;
        EXPECT_EQ(both.front(), (Point { 530, 80 }));
        EXPECT_TRUE(near(both.back(), at(g, "shop.cart", { 1, 0.5 })));
    }
}

TEST(TurnedWhole, AnEndAtAPortOrARowIsNotFixedElsewhere)
{
    auto drawn = [](const std::string& more) {
        return test::layout_with_libraries(test::parsed_model(R"(import "er"
model {
  customer = er:entity "Customer" {
    id = er:attribute "id"
    name = er:attribute "name"
  }
  api = container "API" { http = port }
  buyer = person "Buyer"
  row = customer.id -> buyer
  call = buyer -> api.http
}
style relationship { edgeStyle orthogonalEdgeStyle }
view v {
  include *
  layout fixed
  pin customer at 0, 0 size 200, 120
  pin api at 700, 0 size 120, 60
  pin buyer at 400, 300 size 60, 60
  rotate customer 15
  rotate api 30
)" + more + "}\n"),
            "v");
    };
    const Geometry free = drawn("");
    // As in an upright table, a route that only fixes the ends of a row's line does nothing.
    const Geometry g = drawn("  route row from 0, 0 to 1, 1\n  route call to 0, 0\n");
    EXPECT_EQ(g.edges.find("row")->points, free.edges.find("row")->points);
    EXPECT_EQ(g.edges.find("call")->points, free.edges.find("call")->points);
    ASSERT_EQ(g.ignored_hints.size(), 1u);
    EXPECT_EQ(std::get<RouteHint>(g.ignored_hints[0]).relationship, "row");
    // Its bends are kept.
    const Geometry bent = drawn("  route row via 300, 250 from 0, 0 to 1, 1\n");
    EXPECT_TRUE(bent.ignored_hints.empty());
    EXPECT_NE(std::ranges::find(bent.edges.find("row")->points, Point { 300, 250 }),
        bent.edges.find("row")->points.end());
}

TEST(TurnedWhole, ARouteFromARowOfAnUprightTableIsReportedOnce)
{
    // Its table's rows and the turned element at its other end both leave it out.
    const Geometry g = test::layout_with_libraries(test::parsed_model(R"(import "er"
model {
  customer = er:entity "Customer" { id = er:attribute "id" }
  shop = system "Shop" { cart = container "Cart" }
  row = customer.id -> shop.cart
}
view v {
  include *
  layout fixed
  pin customer at 0, 0 size 200, 120
  pin shop at 400, 0 size 300, 200
  pin shop.cart at 20, 40 size 100, 40
  rotate shop 30
  route row from 0, 0 to 1, 1
}
)"),
        "v");
    ASSERT_EQ(g.ignored_hints.size(), 1u);
    EXPECT_EQ(std::get<RouteHint>(g.ignored_hints[0]).relationship, "row");
}

TEST(TurnedWhole, SaysWhatTiesItsInsideToTheOutside)
{
    const Geometry g = lay_out(std::string(kShop) + R"(  align shop.cart buyer horizontally
  align shop.cart shop.orders horizontally
  rotate shop 20
}
)");
    ASSERT_EQ(g.ignored_hints.size(), 1u);
    const auto* align = std::get_if<AlignHint>(&g.ignored_hints.front());
    ASSERT_TRUE(align);
    EXPECT_EQ(align->elements, (std::vector<ElementId> { "shop.cart", "buyer" }));
}

TEST(TurnedWhole, ALineOnALineInsideItIsDrawnFromTheOutside)
{
    const Geometry g = lay_out(R"(model {
  shop = system "Shop" {
    a = container "A"
    b = container "B"
  }
  ab = shop.a -> shop.b
  c = container "C"
  n = c -> ab
}
view v {
  include *
  rotate shop 90
}
)");
    const EdgeRoute* on = g.edges.find("ab");
    const EdgeRoute* line = g.edges.find("n");
    ASSERT_TRUE(on && line);
    double nearest = 1e9;
    for (std::size_t i = 1; i < on->points.size(); ++i) {
        nearest = std::min(
            nearest, line->points.back().distance_to_segment(on->points[i - 1], on->points[i]));
    }
    EXPECT_NEAR(nearest, 0, 1e-6);
}

TEST(TurnedWhole, AGroupRoundItsMembersIsNotTurnedAndSays)
{
    const Geometry g = lay_out(R"(model {
  lane = process "Lane"
  a = process "A" in lane
  b = process "B" in lane
}
view v {
  include *
  rotate lane 90
}
)");
    EXPECT_FALSE(g.rotations.contains("lane"));
    EXPECT_EQ(g.ignored_hints.size(), 1u);
}

TEST(TurnedWhole, WhatIsOnALineIntoItFollowsTheLine)
{
    // `z` on a line on a line that ends inside, `y` on a line from outside, `m` a line on that one.
    const Geometry g = lay_out(R"(model {
  shop = system "Shop" {
    a = container "A"
    b = container "B"
  }
  c = container "C"
  ab = shop.a -> shop.b
  n = c -> ab
  l = c -> shop.b "buys"
  m = shop.a -> l
  z = component "Z" on n
  y = component "Y" on l
}
view v {
  include *
  rotate shop 90
}
)");
    auto off_line = [&](Point p, const char* line) {
        const auto& on = g.edges.find(line)->points;
        double nearest = 1e9;
        for (std::size_t i = 1; i < on.size(); ++i) {
            nearest = std::min(nearest, p.distance_to_segment(on[i - 1], on[i]));
        }
        return nearest;
    };
    for (const auto& [element, line] :
        std::array<std::array<const char*, 2>, 2> { { { "z", "n" }, { "y", "l" } } }) {
        const auto* attached = g.attachments.find(element);
        ASSERT_TRUE(attached) << element;
        EXPECT_NEAR(
            std::min(off_line(attached->front(), line), off_line(attached->back(), line)), 0, 1e-6)
            << element;
    }
    ASSERT_TRUE(g.edges.contains("m"));
    EXPECT_NEAR(off_line(g.edges.find("m")->points.back(), "l"), 0, 1e-6);
}

TEST(TurnedWhole, ALineOnOneInsideItDrawnAsConnectorsIsDrawn)
{
    const Geometry g = lay_out(R"(model {
  shop = system "Shop" {
    a = container "A"
    b = container "B"
  }
  ab = shop.a -> shop.b
  c = container "C"
  n = c -> ab
}
view v {
  include *
  connector "A" ab
  rotate shop 90
}
)");
    EXPECT_TRUE(g.edges.contains("n"));
}

TEST(TurnedWhole, APortFacesItsLineHoweverItIsTurned)
{
    for (const int degrees : { 0, 90, 180, -90, 165 }) {
        SCOPED_TRACE(degrees);
        const Geometry g = lay_out(R"(model {
  shop = system "Shop" {
    api = container "API" {
      http = port "HTTP"
    }
  }
  user = person "User"
  user -> shop.api.http "uses"
}
view v {
  include *
  rotate shop )"
            + std::to_string(degrees) + "\n}\n");
        // The user is above, so the port is on top of its owner as drawn.
        const Point port = g.nodes.find("shop.api.http")->center(),
                    api = g.nodes.find("shop.api")->center();
        EXPECT_LT(g.nodes.find("user")->center().y, api.y);
        EXPECT_LT(port.y, api.y - std::abs(port.x - api.x));
    }
}

TEST(TurnedWhole, APinInsideCountsFromItsCornerBeforeTheTurn)
{
    const std::string source
        = std::string(kShop) + "  pin shop.cart at 40, 100\n  rotate shop 90\n";
    for (const char* algorithm : { "layered", "tree", "grid", "radial", "force", "fixed" }) {
        SCOPED_TRACE(algorithm);
        const Geometry g = lay_out(source + "  layout " + algorithm + "\n}\n");
        EXPECT_TRUE(g.ignored_hints.empty());
        const Box& shop = *g.nodes.find("shop");
        const Box cart = upright_beside(g, "shop", *g.nodes.find("shop.cart"));
        EXPECT_NEAR(cart.x - shop.x, 40, 1e-6);
        EXPECT_NEAR(cart.y - shop.y, 100, 1e-6);
    }
}

TEST(TurnedWhole, KeepsTheOrderOfThePreviousLayoutInside)
{
    const Model model = test::parsed_model(R"(model {
  shop = system "Shop" {
    a = container "A"
    b = container "B"
    c = container "C"
    a -> b
    a -> c
  }
  user = person "User"
  user -> shop.a
}
view v {
  include *
  rotate shop 90
}
)");
    const ResolvedView view = test::ok(resolve_view(model, "v"));
    const Measure measure = create_measure();
    const Geometry fresh = layout_nodes(view, measure);
    const Geometry again = layout_nodes(view, measure, &fresh);
    for (const auto& id : fresh.nodes.keys()) {
        EXPECT_EQ(*again.nodes.find(id), *fresh.nodes.find(id)) << id;
    }
    // With b and c the other way round before, and in the text as they are now, they stay so.
    Geometry swapped = fresh;
    swapped.nodes.set("shop.b", *fresh.nodes.find("shop.c"));
    swapped.nodes.set("shop.c", *fresh.nodes.find("shop.b"));
    std::swap(swapped.layers.at("shop.b").across, swapped.layers.at("shop.c").across);
    const Geometry kept = layout_nodes(view, measure, &swapped);
    const bool b_first = inside(fresh, "shop", "shop.b").x < inside(fresh, "shop", "shop.c").x;
    EXPECT_EQ(inside(kept, "shop", "shop.b").x < inside(kept, "shop", "shop.c").x, !b_first);
}

// Each turned level takes up to 1.41 times the room of what is in it: with no limit, 300 levels at
// 45 degrees are wider than a double counts pixels, and clipping a line to that box never ended.
TEST(TurnedWhole, NestedDeeperThanEightIsLeftUprightAndSays)
{
    constexpr int kDeep = 300;
    std::string source = "model {\n", id, turns;
    for (int i = 0; i < kDeep; ++i) {
        source += "n = system \"N\" {\n";
        id += i ? ".n" : "n";
        turns += "  rotate " + id + " 45\n";
    }
    source += "leaf = system \"L\"\n" + std::string(kDeep, '}') + "\ntop = system \"T\"\ntop -> "
        + id + ".leaf\n}\nview v {\n  include *\n" + turns + "}\n";
    const Geometry g = lay_out(source);
    EXPECT_EQ(g.ignored_hints.size(), static_cast<std::size_t>(kDeep - 8));
    EXPECT_EQ(*g.rotations.find("n.n"), 90);
    // Eight times 45 degrees is a whole turn, so what is deeper is drawn upright.
    EXPECT_FALSE(g.rotations.contains(id));
    EXPECT_TRUE(g.edges.contains("top->" + id + ".leaf"));
    EXPECT_LT(g.width, 1e6);
}

TEST(TurnedWhole, ATableOrAPortsOwnerDeeperThanEightIsLeftUprightAndSays)
{
    for (const bool table : { true, false }) {
        SCOPED_TRACE(table);
        std::string source = "import \"er\"\nmodel {\n", id, turns;
        for (int i = 0; i < 8; ++i) {
            source += "n = system \"N\" {\n";
            id += i ? ".n" : "n";
            turns += "  rotate " + id + " 45\n";
        }
        source += table ? "leaf = er:entity \"L\" { p = er:attribute \"P\" }\n"
                        : "leaf = system \"L\" { p = port \"P\" }\n";
        const Model model = test::parsed_model(source + std::string(8, '}') + "\n}\nview v {\n"
            + "  include *\n" + turns + "  rotate " + id + ".leaf 90\n}\n");
        const Geometry g = test::layout_with_libraries(model, "v");
        EXPECT_EQ(g.ignored_hints.size(), 1u);
        EXPECT_FALSE(g.rotations.contains(id + ".leaf"));
        EXPECT_FALSE(g.rotations.contains(id + ".leaf.p"));
    }
}

TEST(TurnedWhole, ALineIntoAnElementTooLargeToMeasureIsStillDrawn)
{
    const std::string huge(308, '9');
    const Geometry g = lay_out(R"(model {
  shop = system "Shop" {
    a = container "A"
  }
  c = container "C"
  c -> shop.a
}
view v {
  include *
  size shop.a )"
        + huge + ", " + huge + R"(
  rotate shop 45
}
)");
    EXPECT_TRUE(g.nodes.contains("shop.a"));
}

TEST(TurnedWhole, ALineIntoItGoesRoundALargeBoxAmongManySmallOnes)
{
    // A bar across the way from `top` to `e0`, its middle far to the right, and 40 small boxes
    // whose middles are all nearer to that line.
    std::string model = "model {\n  top = system \"T\"\n  shop = system \"S\" {\n"
                        "    bar = container \"B\"\n",
                pins = "  pin top at 0, -300 size 60, 40\n  pin shop at -600, 0 size 3200, 700\n"
                       "  pin shop.bar at -100, 100 size 2400, 40\n";
    for (int i = 0; i <= 40; ++i) {
        const std::string id = "e" + std::to_string(i);
        model += "    " + id + " = container \"E\"\n";
        pins += "  pin shop." + id + " at "
            + (i == 0 ? "0, 600"
                      : std::to_string(i % 2 ? -120 : 100) + ", " + std::to_string(150 + 10 * i))
            + " size 60, 8\n";
    }
    const Model parsed = test::parsed_model(model
        + "  }\n  top -> shop.e0\n}\nstyle relationship {\n  edgeStyle orthogonalEdgeStyle\n}\n"
          "view v {\n  include *\n  layout fixed\n"
        + pins + "}\n");
    // The step that routes lines into a turned element, on upright boxes placed by hand.
    Geometry g = test::ok(layout(test::ok(resolve_view(parsed, "v")), create_measure()));
    LayoutGraph graph;
    LayoutEdge line;
    line.id = "line";
    line.source = "top";
    line.target = "shop.e0";
    line.routing = EdgeRouting::Orthogonal;
    graph.edges.push_back(line);
    std::vector<std::string> leaves;
    for (const auto& id : g.nodes.keys()) {
        if (id != "shop") {
            leaves.push_back(id);
        }
    }
    route_fixed_lines(g, graph, { }, leaves, 24);
    const Box& bar = *g.nodes.find("shop.bar");
    const auto& points = g.edges.find("line")->points;
    ASSERT_GE(points.size(), 2u);
    for (std::size_t i = 1; i < points.size(); ++i) {
        const Point a = points[i - 1], b = points[i];
        const Box run { std::min(a.x, b.x), std::min(a.y, b.y), std::abs(a.x - b.x),
            std::abs(a.y - b.y) };
        EXPECT_FALSE(run.overlaps(bar)) << i;
    }
}

// Each line into the element is routed round its nearest boxes only: round all of them, four times
// the lines took over sixty times as long.
TEST(TurnedWhole, ManyLinesIntoItTakeTimeInTheirNumber)
{
    auto seconds = [](int lines) {
        std::string source = "model {\n  top = system \"T\"\n  shop = system \"S\" {\n";
        for (int i = 0; i < lines; ++i) {
            source += "    e" + std::to_string(i) + " = container \"E\"\n";
        }
        source += "  }\n";
        for (int i = 0; i < lines; ++i) {
            source += "  top -> shop.e" + std::to_string(i) + "\n";
        }
        const Model model
            = test::parsed_model(source + "}\nview v {\n  include *\n  rotate shop 30\n}\n");
        const ResolvedView view = test::ok(resolve_view(model, "v"));
        double best = 1e9;
        for (int run = 0; run < 3; ++run) {
            const auto start = std::chrono::steady_clock::now();
            EXPECT_EQ(
                layout_nodes(view, create_measure()).edges.size(), static_cast<std::size_t>(lines));
            const std::chrono::duration<double> took = std::chrono::steady_clock::now() - start;
            best = std::min(best, took.count());
        }
        return best;
    };
    const double small = seconds(25), large = seconds(100);
    EXPECT_LT(large, 12 * small + 0.05) << small << " s for 25 lines, " << large << " s for 100";
}

TEST(TurnedWhole, ParentsInACycleAreLeftUpright)
{
    ResolvedView view;
    view.view.id = "v";
    view.view.layout.algorithm = "grid";
    Element a, b;
    a.id = "a";
    a.kind = "system";
    a.parent = "b";
    b.id = "b";
    b.kind = "system";
    b.parent = "a";
    view.elements = { a, b };
    view.view.hints = { RotateHint { "a", 30 }, RotateHint { "b", 30 } };
    EXPECT_TRUE(layout_nodes(view, create_measure()).rotations.empty());
}

TEST(TurnedWhole, IsUprightWithoutItsTurns)
{
    const std::string source = std::string(kShop) + "  rotate shop 30\n";
    auto view = test::ok(resolve_view(test::parsed_model(source + "}\n"), "v"));
    drop_turns(view.view);
    const Geometry g = test::ok(layout(view, create_measure()));
    EXPECT_TRUE(g.rotations.empty());
    EXPECT_EQ(
        *g.nodes.find("shop.cart"), *lay_out(std::string(kShop) + "}\n").nodes.find("shop.cart"));
}

TEST(TurnedWhole, IsDrawnTurnedWithItsTitle)
{
    const std::string svg
        = test::render(test::parsed_model(std::string(kShop) + "  rotate shop 30\n}\n"), "v");
    for (const char* id : { "shop", "shop.cart", "shop.orders" }) {
        EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", id), "transform=\"rotate(30 "))
            << id;
    }
    EXPECT_FALSE(test::contains(test::item_svg(svg, "dd-node", "buyer"), "rotate(30"));
}

TEST(TurnedWhole, BendsInAPinnedNestedOneTakeNoSecondLayout)
{
    const std::string source = R"(model {
  zone = system "Zone" {
    shop = container "Shop" {
      a = component "A"
      b = component "B"
      a -> b
    }
  }
}
view v {
  include *
  layout fixed
  pin zone at 50, 80
  pin zone.shop at 100, 120
  pin zone.shop.a at 40, 60
  pin zone.shop.b at 300, 260
  rotate zone 20
  rotate zone.shop 30
  route zone.shop.a -> zone.shop.b via 500, 290
}
)";
    auto layouts = [](const std::string& text) {
        const Model model = test::parsed_model(text);
        const ResolvedView view = test::ok(resolve_view(model, "v"));
        const Measure measure = create_measure();
        int count = 0;
        static_cast<void>(layout_turned(view, measure, turned_wholes(view, measure), nullptr,
            [&](const ResolvedView& frame, const Geometry* previous) {
                ++count;
                return layout_nodes(frame, measure, previous);
            }));
        return count;
    };
    EXPECT_EQ(layouts(source), 3); // the page, the zone and the shop
    // Without a pin, only a layout tells where the zone is.
    std::string loose = source;
    loose.replace(loose.find("  pin zone at 50, 80\n"), 21, "");
    EXPECT_EQ(layouts(loose), 6);
}

} // namespace turned_test
