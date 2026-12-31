// Edits from the canvas inside a turned container: each lands where it is on the screen, whatever
// the text has to say for it.

#include <gtest/gtest.h>

#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/editor/editor.hpp"
#include "diadraw/layout/layout.hpp"
#include "helpers.hpp"

namespace turned_edit_test {

using namespace dd;
using dd::editor::Session;

namespace {

    Geometry drawn(Session& session) { return test::ok(session.render("v")).geometry; }

    Box box(const Geometry& g, std::string_view id)
    {
        const Box* b = g.nodes.find(id);
        EXPECT_NE(b, nullptr) << id;
        return b ? *b : Box { };
    }

    void expect_near(Point a, Point b, double within = 1)
    {
        EXPECT_NEAR(a.x, b.x, within);
        EXPECT_NEAR(a.y, b.y, within);
    }

    void expect_near(const Box& a, const Box& b, double within = 1)
    {
        expect_near(Point { a.x, a.y }, { b.x, b.y }, within);
        EXPECT_NEAR(a.width, b.width, within);
        EXPECT_NEAR(a.height, b.height, within);
    }

    /// A shop turned by 30° in a zone turned by `zone`, every box pinned, and a bent line in it.
    std::string fixed_shop(const std::string& zone)
    {
        return R"(model {
  zone = system "Zone" {
    shop = container "Shop" {
      a = component "A"
      b = component "B"
      a -> b
      shop -> b
    }
  }
}

view v {
  include *
  layout fixed
  pin zone at 50, 80 size 900, 700
  pin zone.shop at 100, 120 size 500, 400
  pin zone.shop.a at 40, 60 size 100, 60
  pin zone.shop.b at 300, 260 size 100, 60
  rotate zone )"
            + zone + R"(
  rotate zone.shop 30
  route zone.shop.a -> zone.shop.b via 500, 290
}
)";
    }

    constexpr std::string_view kLine = "zone.shop.a->zone.shop.b";

    /// A route's bends: its points without the ends.
    std::vector<Point> bends(const Geometry& g, std::string_view line)
    {
        const EdgeRoute* route = g.edges.find(line);
        EXPECT_NE(route, nullptr) << line;
        return route && route->points.size() > 2
            ? std::vector<Point>(route->points.begin() + 1, route->points.end() - 1)
            : std::vector<Point> { };
    }

} // namespace

TEST(TurnedEdit, ABendTurnsWithTheBoxesItIsAmong)
{
    // Turning the shop or the zone moves the bend with the boxes: it keeps its place among them.
    auto from_a = [](const std::string& source) {
        Session session(source);
        const Geometry g = drawn(session);
        const Point a = box(g, "zone.shop.a").center();
        const std::vector<Point> at = bends(g, kLine);
        EXPECT_EQ(at.size(), 1U);
        const double* turn = g.rotations.find("zone.shop.a");
        return at.empty() ? Point { }
                          : Point { at[0].x - a.x, at[0].y - a.y }.rotated({ }, turn ? -*turn : 0);
    };
    std::string upright = fixed_shop("0");
    upright.replace(upright.find("  rotate zone.shop 30\n"), 22, "");
    const Point as_written = from_a(upright);
    // The page's 500, 290 less the middle of `a`: 50 + 100 + 40 + 50 and 80 + 120 + 60 + 30.
    expect_near(as_written, { 260, 0 });
    for (const std::string zone : { "0", "20", "-115" }) {
        expect_near(from_a(fixed_shop(zone)), as_written, 1e-6);
        // Boxes the page places too.
        for (const std::string pin : { "  pin zone at 50, 80 size 900, 700\n",
                 "  pin zone.shop at 100, 120 size 500, 400\n" }) {
            std::string source = fixed_shop(zone), plain = upright;
            source.replace(source.find(pin), pin.size(), "");
            plain.replace(plain.find(pin), pin.size(), "");
            expect_near(from_a(source), from_a(plain), 1e-6);
        }
    }
}

TEST(TurnedEdit, ABendGoesWhereItIsDragged)
{
    for (const std::string zone : { "0", "20", "-115" }) {
        SCOPED_TRACE(zone);
        Session session(fixed_shop(zone));
        std::vector<Point> to = bends(drawn(session), kLine);
        ASSERT_EQ(to.size(), 1U);
        // What it was drawn at is what the text says already.
        EXPECT_FALSE(test::ok(session.reroute("v", RelationshipId(kLine), to)));
        to.front() = { to.front().x + 40, to.front().y - 25 };
        to.push_back({ to.front().x + 30, to.front().y + 70 });
        ASSERT_TRUE(test::ok(session.reroute("v", RelationshipId(kLine), to)));
        const std::vector<Point> now = bends(drawn(session), kLine);
        ASSERT_EQ(now.size(), 2U);
        expect_near(now[0], to[0]);
        expect_near(now[1], to[1]);
    }
}

TEST(TurnedEdit, ABendOfALineFromTheContainerToWhatIsInItGoesWhereItIsDragged)
{
    Session session(fixed_shop("20"));
    const Point middle = box(drawn(session), "zone.shop").center();
    const Point to { middle.x + 30, middle.y - 60 };
    ASSERT_TRUE(test::ok(session.reroute("v", "zone.shop->zone.shop.b", { to })));
    const std::vector<Point> now = bends(drawn(session), "zone.shop->zone.shop.b");
    ASSERT_EQ(now.size(), 1U);
    expect_near(now[0], to);
}

TEST(TurnedEdit, ABendOfALineOnALineGoesWhereItIsDragged)
{
    // Drawn with the line it ends on: in the shop, or where one of the ends is outside, round it.
    // An off-page connector is at the one end that the view shows.
    std::string source = fixed_shop("20");
    const std::string line = "      a -> b\n";
    source.replace(source.find(line), line.size(),
        "      calls = a -> b\n      c = component\n      asks = c -> calls\n"
        "      notes = calls -> asks\n      sends = b -> far\n      tells = c -> sends\n");
    const std::string shop_end = "    }\n  }\n}\n";
    source.replace(source.find(shop_end), shop_end.size(),
        "    }\n    d = container\n    seen = d -> calls\n  }\n  e = system\n  logs = e -> "
        "seen\n  far = system\n}\n");
    const std::string pin = "  rotate zone 20\n";
    source.insert(source.find(pin),
        "  pin zone.shop.c at 60, 280 size 100, 60\n  pin zone.d at 700, 560 size 120, 80\n"
        "  pin e at 1100, 700 size 120, 80\n  exclude far\n  connector \"P\" sends\n");
    const std::string route = "zone.shop.a -> zone.shop.b via";
    source.replace(source.find(route), route.size(), "calls via");
    for (const std::string id : { "asks", "notes", "seen", "logs", "tells" }) {
        SCOPED_TRACE(id);
        Session session(source);
        ASSERT_TRUE(session.parsed().diagnostics.empty())
            << session.parsed().diagnostics[0].message;
        const Point middle = box(drawn(session), "zone.shop").center();
        const std::vector<Point> to { { middle.x + 30, middle.y - 60 },
            { middle.x + 55, middle.y + 40 } };
        ASSERT_TRUE(test::ok(session.reroute("v", id, to)));
        const std::vector<Point> now = bends(drawn(session), id);
        ASSERT_EQ(now.size(), 2U);
        expect_near(now[0], to[0]);
        expect_near(now[1], to[1]);
        // The shop resized, what is in it stays where it is drawn.
        const Box shop = box(drawn(session), "zone.shop");
        ASSERT_TRUE(test::ok(session.resize(
            "v", "zone.shop", { shop.x, shop.y, shop.width + 120, shop.height + 60 })));
        ASSERT_EQ(bends(drawn(session), id).size(), 2U);
        expect_near(bends(drawn(session), id)[0], to[0], 1.5);
        expect_near(bends(drawn(session), id)[1], to[1], 1.5);
    }
}

TEST(TurnedEdit, ABoxResizedInATurnedContainerIsDrawnAsDragged)
{
    for (const std::string zone : { "0", "20", "-115" }) {
        // Pinned with a size, and with one that what is in it decides.
        for (const std::string size : { " size 500, 400", "" }) {
            SCOPED_TRACE(zone + size);
            std::string source = fixed_shop(zone);
            const std::string pin = "at 100, 120 size 500, 400";
            source.replace(source.find(pin), pin.size(), "at 100, 120" + size);
            Session session(source);
            const Box was = box(drawn(session), "zone.shop.b");
            const Box to { was.x + 13, was.y + 40, was.width + 60, was.height + 90 };
            ASSERT_TRUE(test::ok(session.resize("v", "zone.shop.b", to)));
            expect_near(box(drawn(session), "zone.shop.b"), to, 1.5);
        }
    }
}

TEST(TurnedEdit, WhatIsInATurnedContainerStaysWhenItIsResized)
{
    for (const std::string zone : { "0", "20", "-115" }) {
        SCOPED_TRACE(zone);
        Session session(fixed_shop(zone));
        const Geometry was = drawn(session);
        const Box shop = box(was, "zone.shop");
        const Box to { shop.x - 60, shop.y + 17, shop.width + 140, shop.height + 30 };
        ASSERT_TRUE(test::ok(session.resize("v", "zone.shop", to)));
        const Geometry now = drawn(session);
        expect_near(box(now, "zone.shop"), to);
        expect_near(box(now, "zone.shop.a"), box(was, "zone.shop.a"));
        expect_near(box(now, "zone.shop.b"), box(was, "zone.shop.b"));
        ASSERT_EQ(bends(now, kLine).size(), 1U);
        expect_near(bends(now, kLine)[0], bends(was, kLine)[0]);
    }
}

TEST(TurnedEdit, BendsStayWithTheirBoxesWhenTheContainerRoundThemGrows)
{
    // The zone has no size of its own, so its middle moves with what is in it.
    std::string source = fixed_shop("20");
    source.replace(source.find(" size 900, 700"), 14, "");
    for (const bool pinned : { true, false }) {
        SCOPED_TRACE(pinned);
        if (!pinned) {
            source.replace(source.find("  pin zone at 50, 80\n"), 21, "");
        }
        Session session(source);
        const Geometry was = drawn(session);
        const Box shop = box(was, "zone.shop");
        const std::vector<Point> bend = bends(was, kLine);
        ASSERT_EQ(bend.size(), 1U);
        // Resized, what is in it stays.
        const Box to { shop.x - 60, shop.y + 17, shop.width + 300, shop.height + 200 };
        ASSERT_TRUE(test::ok(session.resize("v", "zone.shop", to)));
        Geometry now = drawn(session);
        EXPECT_GT(box(now, "zone").width, box(was, "zone").width + 50);
        expect_near(box(now, "zone.shop"), to, 1.5);
        expect_near(box(now, "zone.shop.b"), box(was, "zone.shop.b"), 1.5);
        ASSERT_EQ(bends(now, kLine).size(), 1U);
        expect_near(bends(now, kLine)[0], bend[0], 1.5);
        // Moved, it goes along: as the shop, and as the two boxes of the line.
        for (const std::vector<ElementId>& ids : { std::vector<ElementId> { "zone.shop" },
                 std::vector<ElementId> { "zone.shop.a", "zone.shop.b" } }) {
            session.set_source(source);
            static_cast<void>(drawn(session));
            ASSERT_TRUE(test::ok(session.move("v", ids, Point { 150, 220 })));
            now = drawn(session);
            const Box a = box(was, "zone.shop.a"), a_now = box(now, "zone.shop.a");
            expect_near(Point { a_now.x, a_now.y }, { a.x + 150, a.y + 220 }, 2);
            ASSERT_EQ(bends(now, kLine).size(), 1U);
            expect_near(bends(now, kLine)[0], { bend[0].x + 150, bend[0].y + 220 }, 2);
        }
    }
}

TEST(TurnedEdit, BendsGoWithABoxIntoATurnedContainerThatGrows)
{
    Session session(R"(model {
  zone = system "Zone" {
    c = component "C"
  }
  box = container "Box" {
    a = component "A"
    b = component "B"
    a -> b
  }
}

view v {
  include *
  layout fixed
  pin zone at 50, 80
  pin zone.c at 20, 20 size 80, 50
  pin box at 700, 100 size 300, 250
  pin box.a at 20, 40 size 80, 50
  pin box.b at 180, 160 size 80, 50
  rotate zone 30
  route box.a -> box.b via 950, 160
}
)");
    // Where the bend is from the middle of the box, before the turn.
    auto bend = [&](const std::string& in) {
        const Geometry g = drawn(session);
        const std::vector<Point> at = bends(g, in + "box.a->" + in + "box.b");
        EXPECT_EQ(at.size(), 1U);
        const Point c = box(g, in + "box").center();
        const double* turn = g.rotations.find(in + "box");
        return at.empty() ? Point { }
                          : Point { at[0].x - c.x, at[0].y - c.y }.rotated({ }, turn ? -*turn : 0);
    };
    const Point was = bend("");
    const double width = box(drawn(session), "zone").width;
    ASSERT_TRUE(
        test::ok(session.reparent("v", "box", ElementId("zone"), Box { 200, 300, 300, 250 })));
    EXPECT_GT(box(drawn(session), "zone").width, width + 100);
    expect_near(bend("zone."), was, 1.5);
}

TEST(TurnedEdit, ADropBesideANeighbourGoesByTheContainersOwnSides)
{
    // Turned a quarter, what is right on the page is up in the container.
    const std::string source = R"(model {
  shop = system "Shop" {
    a = container "A"
    b = container "B"
    a -> b
  }
}

view v {
  include *
  layout layered down
  rotate shop 90
}
)";
    Session session(source);
    const Geometry g = drawn(session);
    const Box a = box(g, "shop.a");
    // `b`, below `a` in the shop, is left of it on the page.
    EXPECT_LT(box(g, "shop.b").center().x, a.center().x - 40);
    // The line a drop of `b` that far from `a` adds.
    auto hint = [&](double x, double y) {
        Session dropped(source);
        static_cast<void>(drawn(dropped));
        EXPECT_TRUE(test::ok(
            dropped.drop("v", "shop.b", Box { a.x + x, a.y + y, a.width, a.height }, false)));
        const std::string& text = dropped.source();
        const std::size_t at = text.find("rotate shop 90\n") + 17;
        return at < text.size() ? text.substr(at, text.find('\n', at) - at) : std::string();
    };
    // Before or after every box of the shop along its flow (up or down in it), the drop pins `b`
    // at that end of the shop's layers; in line with `a` across the flow, in its layer.
    EXPECT_EQ(hint(300, 100), "pin shop.b first");
    EXPECT_EQ(hint(-300, 100), "pin shop.b last");
    EXPECT_EQ(hint(100, 300), "pin shop.b first");
    EXPECT_EQ(hint(0, 300), "align shop.a shop.b");
    EXPECT_EQ(hint(-300, 0), "pin shop.b last");

    // A tree has no ends to pin to: the same drops pin beside `a`, or line up with it.
    const std::string tree
        = std::string(source).replace(source.find("layout layered down"), 19, "layout tree down");
    auto tree_hint = [&](double x, double y) {
        Session dropped(tree);
        const Box at = box(drawn(dropped), "shop.a");
        EXPECT_TRUE(test::ok(
            dropped.drop("v", "shop.b", Box { at.x + x, at.y + y, at.width, at.height }, false)));
        const std::string& text = dropped.source();
        const std::size_t from = text.find("rotate shop 90\n") + 17;
        return from < text.size() ? text.substr(from, text.find('\n', from) - from) : std::string();
    };
    EXPECT_EQ(tree_hint(300, 100), "pin shop.b above shop.a");
    EXPECT_EQ(tree_hint(-300, 100), "pin shop.b below shop.a");
    EXPECT_EQ(tree_hint(100, 300), "pin shop.b right of shop.a");
    EXPECT_EQ(tree_hint(0, 300), "align shop.a shop.b");
    EXPECT_EQ(tree_hint(-300, 0), "align shop.a shop.b vertically");
}

TEST(TurnedEdit, ADropAlongALayerOfATurnedContainerOrdersIt)
{
    Session session(R"(model {
  shop = system "Shop" {
    a = container "A"
    b = container "B"
    c = container "C"
    a -> b
    a -> c
  }
}

view v {
  include *
  layout layered down
  rotate shop 90
}
)");
    const Geometry g = drawn(session);
    const Box b = box(g, "shop.b"), c = box(g, "shop.c");
    EXPECT_NEAR(b.center().x, c.center().x, 1); // a row of the shop is a column on the page
    const double past = c.center().y > b.center().y ? 60 : -60;
    ASSERT_TRUE(
        test::ok(session.drop("v", "shop.b", Box { b.x, c.y + past, b.width, b.height }, false)));
    EXPECT_TRUE(test::contains(session.source(), "order ")) << session.source();
    const Geometry now = drawn(session);
    EXPECT_TRUE(now.ignored_hints.empty());
    EXPECT_NE(box(now, "shop.b").center().y > box(now, "shop.c").center().y, past < 0);
}

TEST(TurnedEdit, OnlyWhatARotateTurnsIsOfferedToTurn)
{
    auto fixed = [](const std::string& source) {
        Session session(source);
        const auto r = test::ok(session.render("v"));
        return editor::unturnable(r);
    };
    const std::string model = R"(model {
  shop = system "Shop" {
    web = container "Web" {
      door = port
    }
  }
  europe = system "Europe"
  pay = system "Payments" in europe
  shop -> pay
}

view v {
  include *
  include shop.web.door
)";
    EXPECT_EQ(fixed(model + "}\n"), (std::vector<ElementId> { "shop.web.door", "europe" }));
    EXPECT_EQ(fixed(model + "  layout sequence\n}\n").size(), 5U);
}

TEST(TurnedEdit, AContainerInEightTurnedOnesIsNotOfferedToTurn)
{
    std::string open = "model {\n", close, turns, id;
    std::vector<ElementId> ids;
    for (int i = 0; i < 10; ++i) {
        open += "n" + std::to_string(i) + " = component {\n";
        close += "}\n";
        id += (i ? ".n" : "n") + std::to_string(i);
        ids.push_back(id);
        if (i < 8) {
            turns += "  rotate " + id + " 10\n";
        }
    }
    const std::string text = open + "leaf = component\n" + close + "}\nview v {\n  include **\n";
    Session session(text + turns + "}\n");
    const auto r = test::ok(session.render("v"));
    EXPECT_EQ(editor::unturnable(r), (std::vector<ElementId> { ids[8], ids[9] }));
    // As the layout has it: the ninth turn is ignored, a leaf's is not.
    for (const auto& [turned, ignored] :
        { std::pair { ids[8], 1U }, std::pair { ids[9] + ".leaf", 0U } }) {
        Session more(text + turns + "  rotate " + turned + " 10\n}\n");
        EXPECT_EQ(drawn(more).ignored_hints.size(), ignored) << turned;
    }
    Session none(text + "}\n");
    const auto upright = test::ok(none.render("v"));
    EXPECT_TRUE(editor::unturnable(upright).empty());
}

TEST(Cost, ATurnedContainerIsResizedInLinearTime)
{
    // Every bend in it is written again, also of lines that each end on the one before.
    auto seconds = [](int boxes, bool on_lines) {
        std::string elements, hints;
        for (int i = 0; i < boxes; ++i) {
            const std::string id = "b" + std::to_string(i);
            const int x = 40 + 200 * (i % 30), y = 60 + 120 * (i / 30);
            const std::string line = "l" + std::to_string(i);
            const std::string to = !on_lines ? id : i == 0 ? "b1" : "l" + std::to_string(i - 1);
            elements += "    " + id + " = component\n    " + line + " = " + id + " -> " + to + "\n";
            hints += "  pin shop." + id + " at " + std::to_string(x) + ", " + std::to_string(y)
                + " size 100, 60\n  route " + line + " via " + std::to_string(x + 130) + ", "
                + std::to_string(y + 80) + "\n";
        }
        const std::string source = "model {\n  shop = system \"Shop\" {\n" + elements
            + "  }\n}\n\nview v {\n  include *\n  layout fixed\n  pin shop at 0, 0\n" + hints
            + "  rotate shop 30\n}\n";
        Session session(source);
        return test::fastest_seconds([&] {
            const Box shop = box(drawn(session), "shop");
            EXPECT_TRUE(test::ok(session.resize(
                "v", "shop", Box { shop.x, shop.y, shop.width + 100, shop.height + 100 })));
        });
    };
    for (const bool on_lines : { false, true }) {
        const double small = seconds(100, on_lines), large = seconds(1600, on_lines);
        EXPECT_LT(large, 40 * small + 0.01)
            << small << " s for 100, " << large << " s for 1600, on lines: " << on_lines;
    }
}

} // namespace turned_edit_test
