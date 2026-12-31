// A nested element's `pin … at` is measured from the corner of the box drawn round it: how each
// layout draws it, what the canvas writes when it moves, sizes, fits or reparents a container and
// what is inside, and what an import writes.

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/io/bpmn.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/io/structurizr.hpp"
#include "diadraw/layout/layout.hpp"
#include "helpers.hpp"

namespace nested_pins_test {

using namespace dd;
using dd::editor::Session;

namespace {

    /// A view `v` of a container with two children and a neighbour, its body `lines`.
    std::string shop(const std::string& lines)
    {
        return R"(model {
  shop = system "Shop" {
    web = container "Web"
    db = container "Orders"
    web -> db
  }
  pay = system "Payments"
  shop -> pay
}

view v {
  include *
)" + lines + "}\n";
    }

    Geometry drawn(Session& session) { return test::ok(session.render("v")).geometry; }

    Box box(const Geometry& g, std::string_view id)
    {
        const Box* found = g.nodes.find(id);
        if (!found) {
            ADD_FAILURE() << id << " is not drawn";
            return { };
        }
        return *found;
    }

    /// Where `id` is drawn from the corner of `container`.
    Point inside(const Geometry& g, std::string_view id, std::string_view container)
    {
        const Box a = box(g, id), b = box(g, container);
        return { a.x - b.x, a.y - b.y };
    }

    /// The lines of the text that place something, without their indent.
    std::vector<std::string> placing(const Session& session)
    {
        std::vector<std::string> out;
        const std::string& text = session.source();
        for (std::size_t at = 0; at < text.size();) {
            const std::size_t end = std::min(text.find('\n', at), text.size());
            std::string line = text.substr(at, end - at);
            line.erase(0,
                line.find_first_not_of(' ') == std::string::npos ? line.size()
                                                                 : line.find_first_not_of(' '));
            if (line.starts_with("pin ") || line.starts_with("route ")) {
                out.push_back(line);
            }
            at = end + 1;
        }
        return out;
    }

    using Lines = std::vector<std::string>;

    void expect_near(Point a, Point b)
    {
        EXPECT_NEAR(a.x, b.x, 0.01);
        EXPECT_NEAR(a.y, b.y, 0.01);
    }

} // namespace

TEST(NestedPins, EveryLayoutMeasuresThemFromTheContainer)
{
    for (const std::string name : { "layered", "tree", "grid", "radial", "force", "fixed" }) {
        SCOPED_TRACE(name);
        Session session(shop("  layout " + name + R"(
  pin shop.web at 40, 60
  pin shop at -350, -180
)"));
        const Geometry g = drawn(session);
        expect_near({ box(g, "shop").x, box(g, "shop").y }, { -350, -180 });
        expect_near(inside(g, "shop.web", "shop"), { 40, 60 });
        EXPECT_TRUE(g.ignored_hints.empty());
        // A container without a pin of its own: from where the layout puts it.
        Session free(shop("  layout " + name + "\n  pin shop.web at 60, 80\n"));
        const Geometry h = drawn(free);
        EXPECT_TRUE(h.ignored_hints.empty());
        expect_near(inside(h, "shop.web", "shop"), { 60, 80 });
        EXPECT_TRUE(box(h, "shop.web").within(box(h, "shop")));
    }
}

TEST(NestedPins, OneInsideAnotherAddsUp)
{
    for (const std::string name : { "layered", "fixed" }) {
        SCOPED_TRACE(name);
        Session session(R"(model {
  a = system "A" {
    b = container "B" {
      c = component "C"
    }
  }
}

view v {
  include *
  layout )" + name
            + R"(
  pin a.b.c at 30, 50
  pin a.b at 20, 40
  pin a at 100, 100
}
)");
        const Geometry g = drawn(session);
        const Box c = box(g, "a.b.c");
        expect_near({ c.x, c.y }, { 150, 190 });
        EXPECT_TRUE(g.ignored_hints.empty());
    }
}

TEST(NestedPins, AGroupBlockIsNotWhatTheyAreMeasuredFrom)
{
    Session session(R"(model {
  shop = system "Shop" {
    group "Front" {
      web = container "Web"
      app = container "App"
    }
    db = container "Orders"
  }
}

view v {
  include *
  pin shop.web at 50, 90
  pin shop at 0, 0
}
)");
    const Geometry g = drawn(session);
    expect_near(inside(g, "shop.web", "shop"), { 50, 90 });
    expect_near({ box(g, "shop").x, box(g, "shop").y }, { 0, 0 });
    EXPECT_TRUE(g.ignored_hints.empty());
}

TEST(NestedPins, APinnedContainerKeepsItsCornerWhenAChildSticksOutOfIt)
{
    // `web` goes left of `db`, where the layout had the container's edge: the container is larger,
    // and still at its point.
    for (const std::string side : { "left of", "above", "below", "right of" }) {
        SCOPED_TRACE(side);
        Session session(shop("  pin shop.web " + side + " shop.db\n  pin shop at 300, 100\n"));
        const Geometry g = drawn(session);
        expect_near({ box(g, "shop").x, box(g, "shop").y }, { 300, 100 });
        EXPECT_TRUE(box(g, "shop.web").within(box(g, "shop")));
        EXPECT_TRUE(box(g, "shop.db").within(box(g, "shop")));
        EXPECT_TRUE(g.ignored_hints.empty());
    }
    // One that a pin inside is measured from takes the pinned child along.
    Session both(
        shop("  pin shop.web left of shop.db\n  pin shop.cache at 200, 200\n  pin shop at 0, 0\n"));
    std::string text = both.source();
    text.insert(text.find("    web -> db"), "    cache = container \"Cache\"\n");
    both.set_source(text);
    const Geometry g = drawn(both);
    expect_near(inside(g, "shop.cache", "shop"), { 200, 200 });
    EXPECT_TRUE(box(g, "shop.web").within(box(g, "shop")));
    EXPECT_TRUE(g.ignored_hints.empty());
}

TEST(NestedPins, WhatAPinnedChildLandsOnMovesOffIt)
{
    const Geometry laid = [] {
        Session session(shop(""));
        return drawn(session);
    }();
    const Point db = inside(laid, "shop.db", "shop");
    Session session(shop("  pin shop.web at " + std::to_string(static_cast<int>(db.x)) + ", "
        + std::to_string(static_cast<int>(db.y)) + "\n"));
    const Geometry g = drawn(session);
    expect_near(inside(g, "shop.web", "shop"),
        { static_cast<double>(static_cast<int>(db.x)),
            static_cast<double>(static_cast<int>(db.y)) });
    EXPECT_FALSE(box(g, "shop.web").overlaps(box(g, "shop.db")));
    EXPECT_TRUE(box(g, "shop.db").within(box(g, "shop")));
}

TEST(NestedPins, DraggingAContainerTakesAPinnedChildAlong)
{
    // Its pin is measured from the container, so it does not hold the container in place.
    for (const std::string name : { "layered", "tree", "grid", "radial", "force" }) {
        SCOPED_TRACE(name);
        Session session(shop("  layout " + name + "\n  pin shop.web at 40, 60\n"));
        const Geometry before = drawn(session);
        Box to = box(before, "shop");
        to.x = -350;
        to.y = -180;
        ASSERT_TRUE(test::ok(session.drop("v", "shop", to, true)));
        EXPECT_EQ(placing(session), (Lines { "pin shop.web at 40, 60", "pin shop at -350, -180" }));
        const Geometry after = drawn(session);
        EXPECT_TRUE(after.ignored_hints.empty());
        expect_near({ box(after, "shop").x, box(after, "shop").y }, { -350, -180 });
        expect_near(inside(after, "shop.web", "shop"), { 40, 60 });
        // And again, from there.
        to.x = 10;
        ASSERT_TRUE(test::ok(session.drop("v", "shop", to, true)));
        EXPECT_EQ(placing(session), (Lines { "pin shop.web at 40, 60", "pin shop at 10, -180" }));
        EXPECT_TRUE(drawn(session).ignored_hints.empty());
    }
}

TEST(NestedPins, ADropWritesWhereItIsInItsContainer)
{
    for (const std::string name : { "layered", "fixed" }) {
        SCOPED_TRACE(name);
        Session session(shop("  layout " + name + "\n  pin shop at 92, 124 size 400, 300\n"));
        if (name == "layered") {
            session.set_source(shop("  pin shop at 92, 124\n"));
        }
        const Geometry before = drawn(session);
        Box to = box(before, "shop.web");
        to.x = 92 + 70;
        to.y = 124 + 95;
        const auto hint = test::ok(session.drop_hint("v", "shop.web", to, true));
        ASSERT_TRUE(hint);
        ASSERT_TRUE(test::ok(session.drop("v", "shop.web", to, true)));
        EXPECT_TRUE(test::contains(session.source(), "  pin shop.web at 70, 95\n"))
            << session.source();
        const auto* at = std::get_if<PinAtHint>(&*hint);
        ASSERT_TRUE(at);
        EXPECT_EQ(at->x, 70);
        EXPECT_EQ(at->y, 95);
        const Geometry after = drawn(session);
        expect_near({ box(after, "shop.web").x, box(after, "shop.web").y }, { to.x, to.y });
        expect_near({ box(after, "shop").x, box(after, "shop").y }, { 92, 124 });
        EXPECT_TRUE(after.ignored_hints.empty());
    }
}

TEST(NestedPins, APortsPinFollowsItsOwner)
{
    for (const std::string name : { "layered", "fixed" }) {
        SCOPED_TRACE(name);
        Session session(R"(model {
  a = system "A" {
    in = port
  }
}

view v {
  include *
  layout )" + name
            + R"(
  pin a at 100, 100
  pin a.in at -6, 20
}
)");
        const Geometry before = drawn(session);
        const Point was = inside(before, "a.in", "a");
        EXPECT_NEAR(box(before, "a.in").center().x, 100, 0.01);
        Box to = box(before, "a");
        to.x += 300;
        ASSERT_TRUE(test::ok(session.drop("v", "a", to, true)));
        EXPECT_EQ(placing(session), (Lines { "pin a at 400, 100", "pin a.in at -6, 20" }));
        expect_near(inside(drawn(session), "a.in", "a"), was);
        // Dragged itself, it is written from its owner's corner.
        Box port = box(drawn(session), "a.in");
        port.y = 130;
        ASSERT_TRUE(test::ok(session.drop("v", "a.in", port, true)));
        const std::string line = placing(session).back();
        EXPECT_TRUE(line.ends_with(", 30")) << line;
        EXPECT_TRUE(drawn(session).ignored_hints.empty());
    }
}

TEST(NestedPins, MovingAContainerWithItsChildrenWritesOnePin)
{
    for (const std::string name : { "layered", "fixed" }) {
        SCOPED_TRACE(name);
        Session session(shop("  layout " + name + R"(
  pin shop at 0, 0 size 400, 300
  pin shop.web at 40, 60
  pin shop.db at 200, 60
  pin pay at 600, 0
)"));
        const Geometry before = drawn(session);
        ASSERT_TRUE(test::ok(session.move("v", { "shop", "shop.web", "pay" }, { 25, 35 })));
        EXPECT_EQ(placing(session),
            (Lines { "pin shop at 25, 35 size 400, 300", "pin shop.web at 40, 60",
                "pin shop.db at 200, 60", "pin pay at 625, 35" }));
        const Geometry after = drawn(session);
        for (const char* id : { "shop", "shop.web", "shop.db", "pay" }) {
            const Box a = box(before, id), b = box(after, id);
            expect_near({ b.x - a.x, b.y - a.y }, { 25, 35 });
        }
    }
}

TEST(NestedPins, AFixedContainerWithoutAPinIsPlacedAsABoxWithoutOne)
{
    Session session(shop(R"(  layout fixed
  pin shop.web at 40, 60 size 100, 50
  pin shop.db at 300, 60 size 100, 50
  pin pay at 600, 0 size 100, 50
  route shop.web -> shop.db via 200, 20
)"));
    const Geometry before = drawn(session);
    // In the row under what is pinned, and as large as what it holds asks for.
    const Box was = box(before, "shop");
    expect_near({ was.x, was.y }, { 0, 90 });
    EXPECT_EQ(was.width, 300 + 100 + kContainerPadding);
    EXPECT_EQ(was.height, 60 + 50 + kContainerPadding);
    expect_near(inside(before, "shop.web", "shop"), { 40, 60 });
    // Dragged, it is pinned, and what it holds goes along, its pins as they are.
    Box to = was;
    to.x += 100;
    to.y += 200;
    ASSERT_TRUE(test::ok(session.drop("v", "shop", to, true)));
    EXPECT_EQ(placing(session),
        (Lines { "pin shop.web at 40, 60 size 100, 50", "pin shop.db at 300, 60 size 100, 50",
            "pin pay at 600, 0 size 100, 50", "route shop.web -> shop.db via 300, 220",
            "pin shop at 100, 290" }));
    const Geometry after = drawn(session);
    for (const char* id : { "shop", "shop.web", "shop.db" }) {
        const Box a = box(before, id), b = box(after, id);
        EXPECT_EQ(b, (Box { a.x + 100, a.y + 200, a.width, a.height })) << id;
    }
}

TEST(NestedPins, WhatHasNoPinInAFixedContainerGoesUnderWhatHas)
{
    Session session(shop("  layout fixed\n  pin shop at 100, 100\n  pin shop.web at 40, 60\n"));
    const Geometry g = drawn(session);
    const Box web = box(g, "shop.web"), db = box(g, "shop.db");
    EXPECT_EQ(db.x, 100 + kContainerPadding);
    EXPECT_GT(db.y, web.y + web.height);
    EXPECT_TRUE(db.within(box(g, "shop")));
    // Without any pin inside, they stand under its name.
    Session none(shop("  layout fixed\n  pin shop at 100, 100\n"));
    const Geometry h = drawn(none);
    EXPECT_EQ(box(h, "shop.web").y, 100 + container_padding(ContainerHeader::Top).top);
    EXPECT_EQ(box(h, "shop.web").y, box(h, "shop.db").y);
    EXPECT_FALSE(box(h, "shop.web").overlaps(box(h, "shop.db")));
}

TEST(NestedPins, AGroupBlockInAFixedViewIsDrawnRoundItsMembers)
{
    Session session(R"(model {
  shop = system "Shop" {
    group "Front" {
      web = container "Web"
      app = container "App"
    }
    db = container "Orders"
  }
}

view v {
  include *
  layout fixed
  pin shop at 100, 100
  pin shop.web at 50, 90
  pin shop.app at 250, 90
}
)");
    const Geometry g = drawn(session);
    expect_near(inside(g, "shop.web", "shop"), { 50, 90 });
    const Box front = box(g, "group:shop/Front");
    EXPECT_TRUE(box(g, "shop.web").within(front));
    EXPECT_TRUE(box(g, "shop.app").within(front));
    EXPECT_FALSE(box(g, "shop.db").overlaps(front));
    EXPECT_TRUE(front.within(box(g, "shop")));
}

TEST(NestedPins, ATurnedContainersPinsAreMeasuredBeforeTheTurn)
{
    for (const std::string name : { "layered", "fixed" }) {
        SCOPED_TRACE(name);
        Session session(shop("  layout " + name
            + "\n  pin shop at 100, 100\n  pin shop.web at 40, 60\n  rotate shop 90\n"));
        const Geometry g = drawn(session);
        EXPECT_TRUE(g.ignored_hints.empty());
        const Point at = pin_point(g, "shop.web", box(g, "shop.web"));
        expect_near(at, { 40, 60 });
        // A quarter turn clockwise: right of the corner is down on the page.
        Box to = box(g, "shop.web");
        to.y += 30;
        ASSERT_TRUE(test::ok(session.drop("v", "shop.web", to, true)));
        const Geometry after = drawn(session);
        expect_near({ box(after, "shop.web").x, box(after, "shop.web").y }, { to.x, to.y });
        const Point now = pin_point(after, "shop.web", box(after, "shop.web"));
        EXPECT_GT(now.x, 60);
    }
}

TEST(NestedPins, SizingAFixedContainerLeavesWhatItHoldsInPlace)
{
    Session session(shop(R"(  layout fixed
  pin shop at 100, 100 size 400, 300
  pin shop.web at 40, 60
  pin shop.db at 200, 60
)"));
    const Geometry before = drawn(session);
    // From its top-left corner, then from its bottom-right one.
    ASSERT_TRUE(test::ok(session.resize("v", "shop", Box { 80, 70, 420, 330 })));
    EXPECT_EQ(placing(session),
        (Lines { "pin shop at 80, 70 size 420, 330", "pin shop.web at 60, 90",
            "pin shop.db at 220, 90" }));
    (void)drawn(session);
    ASSERT_TRUE(test::ok(session.resize("v", "shop", Box { 80, 70, 500, 400 })));
    EXPECT_EQ(placing(session),
        (Lines { "pin shop at 80, 70 size 500, 400", "pin shop.web at 60, 90",
            "pin shop.db at 220, 90" }));
    const Geometry after = drawn(session);
    for (const char* id : { "shop.web", "shop.db" }) {
        EXPECT_EQ(box(after, id), box(before, id));
    }
    // Fitted, it keeps its corner and is as large as they ask for.
    ASSERT_TRUE(test::ok(session.fit("v", { "shop" })));
    EXPECT_EQ(placing(session),
        (Lines { "pin shop at 80, 70", "pin shop.web at 60, 90", "pin shop.db at 220, 90" }));
    const Geometry fitted = drawn(session);
    EXPECT_EQ(box(fitted, "shop.web"), box(before, "shop.web"));
    const Box shop = box(fitted, "shop"), db = box(fitted, "shop.db");
    expect_near({ shop.x, shop.y }, { 80, 70 });
    EXPECT_EQ(shop.x + shop.width, db.x + db.width + kContainerPadding);
    EXPECT_FALSE(test::ok(session.fit("v", { "shop" })));
}

TEST(NestedPins, AMoveIntoAnotherContainerLandsInAFixedView)
{
    const std::string pins = R"(  layout fixed
  pin a at 0, 0 size 300, 300
  pin a.box at 40, 50 size 150, 150
  pin a.box.leaf at 20, 40 size 60, 40
  pin b at 500, 100 size 600, 300
)";
    Session session(R"(model {
  a = system "A" {
    box = container "Box" {
      leaf = component "Leaf"
    }
  }
  b = system "B" {
    y = container "Y"
  }
}

view v {
  include *
)" + pins
        + R"(}

view w {
  include *
)" + pins
        + "}\n");
    const Geometry before = drawn(session);
    const auto moved
        = test::ok(session.reparent("v", "a.box", ElementId("b"), Box { 530, 160, 150, 150 }));
    ASSERT_TRUE(moved);
    EXPECT_EQ(moved->id, "b.box");
    // Here it is where it was dropped, with what it holds; another view gives it its default place
    // in the new container, as large as it was.
    const Geometry here = drawn(session);
    expect_near({ box(here, "b.box").x, box(here, "b.box").y }, { 530, 160 });
    expect_near(inside(here, "b.box.leaf", "b.box"), { 20, 40 });
    const Geometry there = test::ok(session.render("w")).geometry;
    EXPECT_FALSE(
        test::contains(session.source().substr(session.source().find("view w")), "b.box at"));
    const Box b = box(there, "b"), moved_there = box(there, "b.box");
    EXPECT_EQ(moved_there, (Box { moved_there.x, box(there, "b.y").y, 150, 150 }));
    EXPECT_TRUE(moved_there.within(b));
    expect_near(inside(there, "b.box.leaf", "b.box"), { 20, 40 });
    // Out to the top level, and back where it came from.
    ASSERT_TRUE(test::ok(session.reparent("v", "b.box", std::nullopt, Box { 40, 50, 150, 150 })));
    const Geometry out = drawn(session);
    EXPECT_EQ(box(out, "box"), box(before, "a.box"));
    EXPECT_EQ(box(out, "box.leaf"), box(before, "a.box.leaf"));
}

TEST(NestedPins, ABpmnExportPlacesThemOnThePage)
{
    // The process has no pin: its place comes from the layout.
    Session session(R"(import "bpmn"
model {
  order = bpmn:subprocess "Order" {
    pay = bpmn:task "Pay"
  }
  start = bpmn:start
}

view v {
  include *
  layout fixed
  pin start at 0, 0 size 36, 36
  pin order.pay at 40, 60 size 100, 80
}
)");
    const Box pay = box(drawn(session), "order.pay");
    const std::string xml = io::export_bpmn(session.model(), io::fixed_pages(session.model()));
    const auto back = io::import_bpmn(xml);
    Session again(dsl::print(back.model));
    const Geometry g = test::ok(again.render(back.model.views.begin()->id)).geometry;
    bool found = false;
    for (const std::string& id : g.nodes.keys()) {
        if (g.nodes.find(id)->width == 100 && g.nodes.find(id)->height == 80) {
            found = true;
            EXPECT_EQ(*g.nodes.find(id), pay) << xml;
        }
    }
    EXPECT_TRUE(found) << xml;
}

TEST(NestedPins, AnImportWritesThemFromTheirContainers)
{
    const auto imported = io::import_drawio(R"(<mxGraphModel><root><mxCell id="0"/>
<mxCell id="1" parent="0"/>
<mxCell id="top" value="Top" style="rounded=0;" vertex="1" parent="1">
<mxGeometry x="0" y="0" width="80" height="40" as="geometry"/></mxCell>
<mxCell id="box" value="Box" style="swimlane;" vertex="1" parent="1">
<mxGeometry x="200" y="100" width="300" height="200" as="geometry"/></mxCell>
<mxCell id="in" value="Inside" style="rounded=0;" vertex="1" parent="box">
<mxGeometry x="30" y="50" width="80" height="40" as="geometry"/></mxCell>
</root></mxGraphModel>)");
    const std::string text = dsl::print(imported.model);
    EXPECT_TRUE(test::contains(text, "at 200, 100 size 300, 200")) << text;
    EXPECT_TRUE(test::contains(text, "at 30, 50 size 80, 40")) << text;
}

TEST(NestedPins, AContainerTheViewLeavesOutTakesWhatIsInItOutOfTheOnesAround)
{
    const std::string model = "model {\n  a = system {\n    b = container {\n      c = component\n"
                              "    }\n  }\n}\n\n";
    for (const std::string layout : { "", "  layout fixed\n" }) {
        Session session(model + "view v {\n  include a a.b.c\n" + layout
            + "  pin a at 100, 100 size 200, 150\n  pin a.b.c at 40, 400\n}\n");
        const Geometry g = drawn(session);
        EXPECT_EQ(box(g, "a.b.c").x, 40) << layout;
        EXPECT_EQ(box(g, "a.b.c").y, 400) << layout;
    }
}

TEST(NestedPins, AnImportDrawsWhatAPageLeavesTheContainerOfOutWhereThePageHasIt)
{
    const auto imported = io::import_structurizr(R"({ "name": "W",
"model": { "softwareSystems": [ { "id": "1", "name": "Sys", "containers": [
  { "id": "2", "name": "Web", "components": [ { "id": "3", "name": "Ctrl" } ] } ] } ] },
"views": { "systemLandscapeViews": [ { "key": "land", "elements": [
  { "id": "1", "x": 1000, "y": 1000 }, { "id": "3", "x": 300, "y": 200 } ] } ] } })");
    const std::string text = dsl::print(imported.model);
    ASSERT_FALSE(imported.model.views.empty()) << text;
    Session session(text);
    const Geometry g = test::ok(session.render(imported.model.views.begin()->id)).geometry;
    const Box ctrl = box(g, "Sys.Web.Ctrl");
    EXPECT_EQ(ctrl.x, 300) << text;
    EXPECT_EQ(ctrl.y, 200) << text;
}

TEST(NestedPins, AnImportPinsAContainerThePageHasNoPlaceFor)
{
    // The view lists the system without saying where it is.
    const auto imported = io::import_structurizr(R"({ "name": "W",
"model": { "softwareSystems": [ { "id": "1", "name": "Sys", "containers": [
  { "id": "2", "name": "Web" }, { "id": "3", "name": "Data" } ] } ] },
"views": { "containerViews": [ { "key": "box", "softwareSystemId": "1", "elements": [
  { "id": "1" }, { "id": "2", "x": 300, "y": 400 }, { "id": "3", "x": 700, "y": 200 } ] } ] } })");
    const std::string text = dsl::print(imported.model);
    Session session(text);
    const Geometry g = test::ok(session.render(imported.model.views.begin()->id)).geometry;
    expect_near({ box(g, "Sys.Web").x, box(g, "Sys.Web").y }, { 300, 400 });
    expect_near({ box(g, "Sys.Data").x, box(g, "Sys.Data").y }, { 700, 200 });
    EXPECT_TRUE(box(g, "Sys.Web").within(box(g, "Sys"))) << text;
    EXPECT_TRUE(box(g, "Sys.Data").within(box(g, "Sys"))) << text;
    EXPECT_TRUE(test::contains(text, "pin Sys at ")) << text;
}

TEST(NestedPins, WhatAnAdornmentHoldsCountsFromWhereItStands)
{
    // A bar on the bottom edge of a box, with a button in it: a page places the button, not the
    // bar.
    const auto imported = io::import_drawio(R"(<mxGraphModel><root>
<mxCell id="0"/><mxCell id="1" parent="0"/>
<mxCell id="b" value="Box" style="rounded=0;html=1;" vertex="1" parent="1">
  <mxGeometry x="100" y="50" width="300" height="200" as="geometry"/></mxCell>
<mxCell id="bar" value="" style="rounded=0;html=1;resizable=0;" vertex="1" parent="b">
  <mxGeometry y="1" width="200" height="50" relative="1" as="geometry">
    <mxPoint y="-50" as="offset"/></mxGeometry></mxCell>
<mxCell id="ok" value="OK" style="rounded=0;html=1;" vertex="1" parent="bar">
  <mxGeometry x="130" y="10" width="60" height="30" as="geometry"/></mxCell>
</root></mxGraphModel>)");
    const std::string text = dsl::print(imported.model);
    Session session(text);
    const std::string view = imported.model.views.begin()->id;
    const Geometry g = test::ok(session.render(view)).geometry;
    std::string bar, button;
    for (const std::string& id : g.nodes.keys()) {
        if (const double width = g.nodes.find(id)->width; width == 200) {
            bar = id;
        } else if (width == 60) {
            button = id;
        }
    }
    ASSERT_FALSE(bar.empty() || button.empty()) << text;
    EXPECT_EQ(box(g, bar), (Box { 0, 150, 200, 50 })) << text;
    EXPECT_EQ(box(g, button), (Box { 130, 160, 60, 30 })) << text;
    EXPECT_TRUE(test::contains(text, "at 130, 10 size 60, 30")) << text;
}

TEST(NestedPins, ABoxThatIsNotFiniteResizesNothing)
{
    Session session(shop("  layout fixed\n  pin shop at 100, 100 size 400, 300\n"
                         "  pin shop.web at 40, 60\n"));
    const std::string before = session.source();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    EXPECT_FALSE(session.resize("v", "shop", Box { nan, 10, 400, 300 }));
    EXPECT_FALSE(session.resize("v", "shop", Box { 10, 10, 400, nan }));
    EXPECT_EQ(session.source(), before);
}

TEST(NestedPins, ADropLandsWhereItIsLetGoThoughItsContainerMovesForIt)
{
    // Without `a` among the boxes it lays out, the layout puts the corner of `p` elsewhere.
    const std::string source = R"(model {
  p = system {
    a = container
    b = container
  }
  q = system
}

view v {
  include *
  pin q at 100, 100
}
)";
    for (const bool moved : { false, true }) {
        Session session(source);
        const Box from = box(drawn(session), "p.a");
        if (moved) {
            ASSERT_TRUE(
                test::ok(session.move("v", { "p.a" }, Point { 50 - from.x, 500 - from.y })));
        } else {
            ASSERT_TRUE(
                test::ok(session.drop("v", "p.a", Box { 50, 500, from.width, from.height }, true)));
        }
        const Box to = box(drawn(session), "p.a");
        EXPECT_NEAR(to.x, 50, 0.5) << session.source();
        EXPECT_NEAR(to.y, 500, 0.5) << session.source();
    }
}

TEST(NestedPins, TheDrawingAfterADropIsTheOneTheTextGives)
{
    // The layout a pin was corrected with is drawn: the same as laying the text out.
    for (const std::string name : { "layered", "tree", "grid", "radial", "force", "fixed" }) {
        SCOPED_TRACE(name);
        const std::string source = shop("  layout " + name + "\n  pin pay at 400, 20\n");
        Session session(source), again(source);
        const Box from = box(drawn(session), "shop.web");
        static_cast<void>(drawn(again));
        const Box to { from.x + 73, from.y + 191, from.width, from.height };
        const std::size_t before = session.layout_count();
        ASSERT_TRUE(test::ok(session.drop("v", "shop.web", to, true)));
        again.set_source(session.source());
        const auto ahead = test::ok(session.render("v")), fresh = test::ok(again.render("v"));
        EXPECT_EQ(ahead.geometry.nodes, fresh.geometry.nodes);
        EXPECT_EQ(ahead.scene.content, fresh.scene.content);
        // Where the first pin lands, a drop and the render after it lay the view out once. A force
        // layout moves the container, and a fixed one is checked without its lines.
        if (name != "force" && name != "fixed") {
            EXPECT_EQ(session.layout_count(), before + 1);
        }
        // It is drawn once: what changes the view after the drop is laid out.
        ASSERT_TRUE(test::ok(session.drop("v", "shop.web", from, true)));
        const std::string dropped = session.source();
        session.set_source(source);
        again.set_source(source);
        EXPECT_EQ(drawn(session).nodes, drawn(again).nodes) << dropped;
    }
}

TEST(NestedPins, WhatChangesAfterADropIsLaidOutAgain)
{
    const std::string source = shop("  pin shop.web at 40, 60\n");
    // By another edit before the render, with an id out of the model that the drop replaces.
    Session session(source), again(source);
    static_cast<void>(drawn(session));
    static_cast<void>(drawn(again));
    const std::string_view view = session.model().views.begin()->id;
    ASSERT_TRUE(test::ok(session.move(view, { "shop.web" }, Point { 37, 91 })));
    ASSERT_TRUE(test::ok(session.resize("v", "pay", Box { 0, 0, 300, 200 })));
    again.set_source(session.source());
    EXPECT_EQ(drawn(session).nodes, drawn(again).nodes);
    // By a listener that hears of the drop.
    Session heard(source);
    static_cast<void>(drawn(heard));
    bool told = false;
    heard.set_listener([&](const editor::SessionEvent&) {
        if (!std::exchange(told, true)) {
            heard.set_source(source);
        }
    });
    ASSERT_TRUE(test::ok(heard.move("v", { "shop.web" }, Point { 37, 91 })));
    expect_near(inside(drawn(heard), "shop.web", "shop"), { 40, 60 });
}

TEST(NestedPins, ABoxDroppedInAContainerWithoutAPinLandsThere)
{
    Session session(R"(model {
  a = system "A"
  b = system "B" {
    y = container "Y"
  }
}

view v {
  include *
  layout fixed
  pin a at 0, 0 size 160, 80
}
)");
    const Box b = box(drawn(session), "b");
    const Box to { b.x + 200, b.y + 90, 160, 80 };
    ASSERT_TRUE(test::ok(session.reparent("v", "a", ElementId("b"), to)));
    const Geometry g = drawn(session);
    // Without `a` beside it, the row `b` stands in goes up to the top of the page.
    EXPECT_LT(box(g, "b").y, b.y);
    expect_near({ box(g, "b.a").x, box(g, "b.a").y }, { to.x, to.y });
}

TEST(NestedPins, BendsFollowTheirBoxesInATurnedContainer)
{
    const std::string source = R"(model {
  shop = system "Shop" {
    web = container "Web"
    db = container "Orders"
    web -> db
  }
  pay = system "Payments"
}

view v {
  include *
  layout fixed
  pin shop at 0, 0 size 400, 400
  pin shop.web at 40, 60 size 80, 40
  pin shop.db at 240, 260 size 80, 40
  pin pay at 600, 0 size 200, 200
  rotate shop 90
  route shop.web -> shop.db via 280, 80
}
)";
    // 60 to the right on the page is 60 up in the container before its turn.
    Session session(source);
    static_cast<void>(drawn(session));
    ASSERT_TRUE(test::ok(session.move("v", { "shop.web", "shop.db" }, Point { 60, 0 })));
    EXPECT_TRUE(test::contains(session.source(), "pin shop.web at 40, 0 ")) << session.source();
    EXPECT_TRUE(test::contains(session.source(), "via 280, 20\n")) << session.source();
    // The container's own move is on the page.
    session.set_source(source);
    ASSERT_TRUE(test::ok(session.move("v", { "shop" }, Point { 60, 0 })));
    EXPECT_TRUE(test::contains(session.source(), "via 340, 80\n")) << session.source();
}

TEST(NestedPins, BendsFollowABoxOutOfATurnedContainer)
{
    Session session(R"(model {
  shop = system "Shop" {
    box = container "Box" {
      a = component "A"
      b = component "B"
      a -> b
    }
  }
  pay = system "Payments"
}

view v {
  include *
  layout fixed
  pin shop at 0, 0 size 400, 400
  pin shop.box at 100, 0 size 200, 200
  pin shop.box.a at 10, 40 size 40, 20
  pin shop.box.b at 140, 140 size 40, 20
  pin pay at 600, 0 size 200, 200
  rotate shop 90
  route shop.box.a -> shop.box.b via 260, 50
}
)");
    // Its middle is at 200, 100 before the turn of the shop and at 300, 200 after it.
    const Box box_now = box(drawn(session), "shop.box");
    expect_near(box_now.center(), { 300, 200 });
    ASSERT_TRUE(
        test::ok(session.reparent("v", "shop.box", std::nullopt, Box { 500, 500, 200, 200 })));
    EXPECT_TRUE(test::contains(session.source(), "pin box at 500, 500 ")) << session.source();
    // From 160, 50 off the corner of the box on, as before.
    EXPECT_TRUE(test::contains(session.source(), "via 660, 550\n")) << session.source();
}

TEST(NestedPins, BendsFollowABoxOutOfTurnedContainersInEachOther)
{
    // The shop is turned with the zone it is in, and once more on its own.
    Session session(R"(model {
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
  pin zone at 0, 0 size 600, 600
  pin zone.shop at 100, 200 size 200, 200
  pin zone.shop.a at 10, 40 size 40, 20
  pin zone.shop.b at 140, 140 size 40, 20
  rotate zone 90
  rotate zone.shop 45
  route zone.shop.a -> zone.shop.b via 260, 250
}
)");
    // The middle of the shop is at 200, 300 before the turns and at 300, 200 after them.
    expect_near(box(drawn(session), "zone.shop").center(), { 300, 200 });
    ASSERT_TRUE(
        test::ok(session.reparent("v", "zone.shop", std::nullopt, Box { 700, 500, 200, 200 })));
    EXPECT_TRUE(test::contains(session.source(), "pin shop at 700, 500 ")) << session.source();
    EXPECT_TRUE(test::contains(session.source(), "via 860, 550\n")) << session.source();
}

TEST(NestedPins, APinBesideDoesNotPushTheCornerPinsAreMeasuredFrom)
{
    // Left of `web` there is no room in the shop: `db` stays apart from it, and the pin is
    // reported.
    for (const std::string name : { "layered", "grid" }) {
        SCOPED_TRACE(name);
        Session session(shop(
            "  layout " + name + "\n  pin shop.web at 40, 60\n  pin shop.db left of shop.web\n"));
        const Geometry g = drawn(session);
        expect_near(inside(g, "shop.web", "shop"), { 40, 60 });
        EXPECT_FALSE(box(g, "shop.web").overlaps(box(g, "shop.db")));
        EXPECT_TRUE(box(g, "shop.db").within(box(g, "shop")));
        ASSERT_EQ(g.ignored_hints.size(), 1U);
        EXPECT_TRUE(std::holds_alternative<PinHint>(g.ignored_hints.front()));
        // With room, it goes there.
        Session wide(shop(
            "  layout " + name + "\n  pin shop.web at 440, 60\n  pin shop.db left of shop.web\n"));
        const Geometry h = drawn(wide);
        EXPECT_TRUE(h.ignored_hints.empty());
        EXPECT_LT(box(h, "shop.db").x, box(h, "shop.web").x);
        // A larger box below or right of it would be past the left or the top to be centred on it.
        // The pin says only the side: the shop grows to hold the box, and `web` keeps its point.
        for (const std::string beside : { "size shop.db 300, 60\n  pin shop.db below shop.web\n",
                 "size shop.db 120, 300\n  pin shop.db right of shop.web\n" }) {
            Session larger(shop("  layout " + name + "\n  pin shop.web at 40, 60\n  " + beside));
            const Geometry l = drawn(larger);
            EXPECT_TRUE(l.ignored_hints.empty()) << beside;
            expect_near(inside(l, "shop.web", "shop"), { 40, 60 });
            EXPECT_FALSE(box(l, "shop.web").overlaps(box(l, "shop.db"))) << beside;
        }
    }
}

TEST(NestedPins, ABoxWithAPinOfItsOwnIsNotPushedAside)
{
    for (const std::string name : { "layered", "tree", "grid", "radial", "force" }) {
        // Two pinned boxes over each other, of one container and of two.
        for (const std::string pins : {
                 "  pin shop.web at 40, 60\n  pin shop.db at 45, 70\n",
                 "  pin shop at 0, 0\n  pin shop.web at 40, 60\n  pin pay at 45, 65\n",
             }) {
            SCOPED_TRACE(name + "\n" + pins);
            Session session(shop("  layout " + name + "\n" + pins));
            const Geometry g = drawn(session);
            EXPECT_TRUE(g.ignored_hints.empty());
            expect_near(inside(g, "shop.web", "shop"), { 40, 60 });
        }
        SCOPED_TRACE(name);
        // What has no pin makes room, also in a container that has one: for a box beside it in the
        // container, and for one dropped on the container from outside. `grid` and `force` push
        // everything inside the same way there, which the container's point then takes back.
        Session sibling(
            shop("  layout " + name + "\n  pin shop at 0, 0\n  pin shop.web at 20, 116\n"));
        const Geometry g = drawn(sibling);
        EXPECT_TRUE(g.ignored_hints.empty());
        expect_near(inside(g, "shop.web", "shop"), { 20, 116 });
        EXPECT_FALSE(box(g, "shop.web").overlaps(box(g, "shop.db")));

        Session outside(shop("  layout " + name + "\n  pin shop at 0, 0\n  pin pay at -60, 40\n"));
        const Geometry h = drawn(outside);
        EXPECT_TRUE(h.ignored_hints.empty());
        expect_near(inside(h, "pay", "shop"), { -60, 40 });
        if (name != "grid" && name != "force") {
            EXPECT_FALSE(box(h, "pay").overlaps(box(h, "shop.web")));
            EXPECT_FALSE(box(h, "pay").overlaps(box(h, "shop.db")));
        }
    }
}

TEST(NestedPins, AnImportKeepsCoordinatesTooLargeToRound)
{
    const auto imported = io::import_drawio(R"(<mxGraphModel><root><mxCell id="0"/>
<mxCell id="1" parent="0"/>
<mxCell id="box" value="Box" style="swimlane;" vertex="1" parent="1">
<mxGeometry x="0" y="0" width="300" height="200" as="geometry"/></mxCell>
<mxCell id="in" value="Inside" style="rounded=0;" vertex="1" parent="box">
<mxGeometry x="1e306" y="50" width="80" height="40" as="geometry"/></mxCell>
</root></mxGraphModel>)");
    int pins = 0;
    for (const LayoutHint& h : imported.model.views.begin()->hints) {
        if (const auto* at = std::get_if<PinAtHint>(&h)) {
            ++pins;
            EXPECT_TRUE(std::isfinite(at->x) && std::isfinite(at->y)) << at->element;
        }
    }
    EXPECT_EQ(pins, 2);
}

TEST(NestedPins, AChainOfGroupsAsLongAsTheTextMakesItIsDrawn)
{
    // Each group is `in` the next one: no depth of blocks limits how many.
    constexpr int kGroups = 20000;
    std::string source = "model {\n  x = component in g0\n";
    for (int i = 0; i < kGroups; ++i) {
        source += "  g" + std::to_string(i) + " = component in g" + std::to_string(i + 1) + "\n";
    }
    source += "  g" + std::to_string(kGroups)
        + " = component\n}\n\nview v {\n  include *\n  layout fixed\n}\n";
    const auto parsed = dsl::parse(source);
    const auto view = resolve_view(parsed.model, "v");
    ASSERT_TRUE(view);
    const Geometry g = layout_nodes(*view, default_measure());
    EXPECT_TRUE(box(g, "x").within(box(g, "g0")));
    EXPECT_TRUE(box(g, "g0").within(box(g, "g" + std::to_string(kGroups))));
    EXPECT_NEAR(inside(g, "g0", "g" + std::to_string(kGroups)).x, 20.0 * kGroups, 1);
}

TEST(Cost, AFixedLayoutIsLinearInTheDepthOfItsContainers)
{
    // As a model read from JSON may have them: `loop` nodes hold each other in a cycle, or 0 for a
    // chain with an end. Each `group` block holds a box of its own.
    auto nested = [](int count, int loop, bool blocks) {
        LayoutGraph graph;
        for (int i = 0; i < count; ++i) {
            LayoutNode node { .id = "n" + std::to_string(i), .width = 80, .height = 40 };
            node.block = blocks;
            if (loop > 0) {
                node.parent = "n" + std::to_string(i % loop == loop - 1 ? i - loop + 1 : i + 1);
            } else if (i + 1 < count) {
                node.parent = "n" + std::to_string(i + 1);
            }
            if (blocks) {
                graph.nodes.push_back({ .id = "leaf" + std::to_string(i),
                    .width = 80,
                    .height = 40,
                    .parent = node.id });
            }
            graph.nodes.push_back(std::move(node));
        }
        return graph;
    };
    constexpr int kSmall = 1000, kLarge = 8000;
    for (const bool blocks : { false, true }) {
        for (const int loop : { 0, 2, kSmall }) {
            SCOPED_TRACE((blocks ? "blocks, loop " : "containers, loop ") + std::to_string(loop));
            auto seconds = [&](int count) {
                const LayoutGraph graph = nested(count, loop, blocks);
                return test::fastest_seconds(
                    [&] { EXPECT_EQ(fixed_layout(graph, { }).nodes.size(), graph.nodes.size()); });
            };
            const double small = seconds(kSmall), large = seconds(kLarge);
            EXPECT_LT(large, 20 * small + 0.01) << small << " s, " << large << " s";
        }
    }
}

TEST(Cost, NestedPinsOfManyPagesAreConvertedInLinearTime)
{
    auto file = [](int pages) {
        std::string out = "<mxfile>";
        for (int i = 0; i < pages; ++i) {
            const std::string n = std::to_string(i);
            out += "<diagram id=\"d" + n + "\" name=\"P" + n
                + "\"><mxGraphModel><root><mxCell id=\"0\"/><mxCell id=\"1\" parent=\"0\"/>"
                  "<mxCell id=\"b\" value=\"Box"
                + n
                + "\" style=\"swimlane;\" vertex=\"1\" parent=\"1\"><mxGeometry x=\"200\" "
                  "y=\"100\" "
                  "width=\"300\" height=\"200\" as=\"geometry\"/></mxCell><mxCell id=\"c\" "
                  "value=\"In"
                + n
                + "\" vertex=\"1\" parent=\"b\"><mxGeometry x=\"30\" y=\"50\" width=\"80\" "
                  "height=\"40\" as=\"geometry\"/></mxCell></root></mxGraphModel></diagram>";
        }
        return out + "</mxfile>";
    };
    auto seconds = [&](int pages) {
        const std::string source = file(pages);
        return test::fastest_seconds(
            [&] { EXPECT_FALSE(io::import_drawio(source).model.views.empty()); });
    };
    const double small = seconds(250), large = seconds(1000);
    EXPECT_LT(large, 8 * small + 0.01) << small << " s for 250, " << large << " s for 1000";
}

} // namespace nested_pins_test
