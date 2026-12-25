#include "diadraw/canvas/canvas.hpp"
#include "diadraw/layout/layout.hpp"
#include "helpers.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace canvas_test {

using dd::canvas::Canvas;
using dd::canvas::Edit;
using dd::canvas::Modifiers;

constexpr const char* kSource = R"(model {
  user = person "Customer"
  shop = system "Shop"
  db = database "Orders"
  user -> shop "browses"
}

view main {
  include *
  layout layered direction down
}
)";

/// A canvas showing kSource's view, with every callback logged.
struct CanvasTest : ::testing::Test {
    dd::editor::Session session { kSource };
    Canvas canvas;
    std::vector<std::string> log;

    void SetUp() override
    {
        auto r = session.render("main");
        ASSERT_TRUE(r);
        canvas.show(*r);
        auto& c = canvas.callbacks;
        c.selected = [&](const dd::editor::Selection& s) {
            std::string line = "select";
            for (const auto& e : s.elements) {
                line += " " + e;
            }
            for (const auto& e : s.relationships) {
                line += " " + e;
            }
            log.push_back(line);
        };
        c.dropped = [&](const std::string& id, const dd::Box&, bool freeform) {
            log.push_back("drop " + id + (freeform ? " freeform" : ""));
        };
        c.connected = [&](const std::string& a, const std::string& b) {
            log.push_back("connect " + a + " " + b);
        };
        c.reconnected
            = [&](const std::string& id, dd::editor::End end, const std::string& element) {
                  log.push_back("reconnect " + id
                      + (end == dd::editor::End::Source ? " source " : " target ") + element);
              };
        c.renamed = [&](const std::string& id, const std::string& name) {
            log.push_back("rename " + id + " " + name);
        };
        c.relabelled = [&](const std::string& id, const std::optional<std::string>& label) {
            log.push_back("relabel " + id + " " + label.value_or("-"));
        };
        c.deleted = [&](const dd::editor::Selection& s) {
            log.push_back("delete " + std::to_string(s.elements.size()));
        };
        c.name_of = [](const std::string& id) { return "name of " + id; };
        c.label_of = [](const std::string&) { return std::string("browses"); };
    }

    dd::Point center(const std::string& id)
    {
        auto p = canvas.center_of(id);
        EXPECT_TRUE(p);
        return p.value_or(dd::Point { });
    }
    void click(dd::Point p, Modifiers m = { })
    {
        canvas.press(p.x, p.y, 1, m);
        canvas.release(p.x, p.y, m);
    }
    void drag(dd::Point a, dd::Point b, Modifiers m = { })
    {
        canvas.press(a.x, a.y, 1, m);
        for (int i = 1; i <= 5; ++i) {
            canvas.drag(a.x + (b.x - a.x) * i / 5, a.y + (b.y - a.y) * i / 5, m);
        }
        canvas.release(b.x, b.y, m);
    }
};

TEST_F(CanvasTest, ClickSelectsAndShiftAdds)
{
    click(center("shop"));
    click(center("db"), { .shift = true });
    click(center("shop"), { .shift = true });
    click({ 1, 1 });
    EXPECT_EQ(
        log, (std::vector<std::string> { "select shop", "select shop db", "select db", "select" }));
}

TEST_F(CanvasTest, SmallMovesAreClicksAndDragsDrop)
{
    auto p = center("db");
    drag(p, { p.x + 2, p.y });
    EXPECT_EQ(log, (std::vector<std::string> { "select db" }));
    drag(p, { p.x + 200, p.y });
    EXPECT_EQ(log.back(), "drop db freeform");
    drag(p, { p.x + 200, p.y }, { .snap = true });
    EXPECT_EQ(log.back(), "drop db");
}

TEST_F(CanvasTest, ADropKeepsTheModifierItsPreviewShowed)
{
    // Option let go a moment before the button: the drop is still placed by the neighbours.
    auto p = center("db");
    canvas.press(p.x, p.y, 1, { .snap = true });
    canvas.drag(p.x + 100, p.y, { .snap = true });
    canvas.drag(p.x + 200, p.y, { .snap = true });
    canvas.release(p.x + 200, p.y, { });
    EXPECT_EQ(log.back(), "drop db");
}

TEST_F(CanvasTest, OverlayShowsGhostWhileDragging)
{
    auto p = center("db");
    click(p);
    // Selection outline, connect handle, four resize corners, the rotate handle and its stalk.
    auto idle = canvas.overlay().items.size();
    EXPECT_EQ(idle, 8u);
    canvas.press(p.x, p.y, 1, { });
    canvas.drag(p.x + 100, p.y, { });
    EXPECT_EQ(canvas.overlay().items.size(), 2u); // outline and ghost; the handle hides
    canvas.release(p.x + 100, p.y, { });
}

TEST_F(CanvasTest, HandleConnects)
{
    click(center("shop"));
    auto h = canvas.handle_point();
    ASSERT_TRUE(h);
    drag(*h, center("db"));
    EXPECT_EQ(log.back(), "connect shop db");
}

TEST_F(CanvasTest, DraggingAnEndOfASelectedLineReconnectsIt)
{
    EXPECT_FALSE(canvas.end_point(dd::editor::End::Target)); // nothing selected: no handles
    auto l = canvas.label_point("user->shop");
    ASSERT_TRUE(l);
    click(*l);
    EXPECT_EQ(log.back(), "select user->shop");
    EXPECT_EQ(canvas.overlay().items.size(), 3u); // the highlighted line and a handle on each end
    auto target = canvas.end_point(dd::editor::End::Target);
    auto source = canvas.end_point(dd::editor::End::Source);
    ASSERT_TRUE(target && source);

    drag(*target, center("db"));
    EXPECT_EQ(log.back(), "reconnect user->shop target db");
    drag(*source, center("db"));
    EXPECT_EQ(log.back(), "reconnect user->shop source db");

    // Dropping on either end's own element, or on nothing, changes nothing.
    auto before = log.size();
    drag(*target, center("shop"));
    drag(*target, center("user"));
    drag(*target, { 1, 1 });
    EXPECT_EQ(log.size(), before);
}

TEST_F(CanvasTest, ReconnectShowsTheLineFollowingThePointer)
{
    click(*canvas.label_point("user->shop"));
    auto target = canvas.end_point(dd::editor::End::Target);
    ASSERT_TRUE(target);
    auto db = center("db");
    canvas.press(target->x, target->y, 1, { });
    canvas.drag(db.x, db.y, { });
    // The highlighted line, the dashed line to the pointer, the ghost on db and the source's
    // handle.
    EXPECT_EQ(canvas.overlay().items.size(), 4u);
    canvas.release(db.x, db.y, { });
}

TEST_F(CanvasTest, DoubleClickEditsNodesAndEdges)
{
    std::optional<Edit> edit;
    auto p = center("db");
    canvas.press(p.x, p.y, 2, { }, &edit);
    ASSERT_TRUE(edit);
    EXPECT_EQ(edit->id, "db");
    EXPECT_EQ(edit->value, "name of db");
    canvas.commit_edit(*edit, "  name of db "); // unchanged: nothing
    canvas.commit_edit(*edit, "Order store");
    canvas.commit_edit(*edit, " \n "); // emptied: an empty label, which draws no name
    auto l = canvas.label_point("user->shop");
    ASSERT_TRUE(l);
    canvas.press(l->x, l->y, 2, { }, &edit);
    ASSERT_TRUE(edit);
    EXPECT_TRUE(edit->relationship);
    canvas.commit_edit(*edit, "");
    EXPECT_EQ(log,
        (std::vector<std::string> {
            "rename db Order store", "rename db ", "relabel user->shop -" }));
}

TEST_F(CanvasTest, ANameEditTakesSeveralLines)
{
    std::optional<Edit> edit;
    auto p = center("db");
    canvas.press(p.x, p.y, 2, { }, &edit);
    ASSERT_TRUE(edit);
    EXPECT_TRUE(edit->multiline());
    // Native fields give line breaks as \r\n or \r; the name keeps them as \n.
    canvas.commit_edit(*edit, "Order\r\nstore\rarchive\n");
    auto l = canvas.label_point("user->shop");
    ASSERT_TRUE(l);
    canvas.press(l->x, l->y, 2, { }, &edit);
    ASSERT_TRUE(edit);
    EXPECT_FALSE(edit->multiline());
    canvas.commit_edit(*edit, "buys\r\nfrom\r"); // pasted line breaks are normalised here too
    EXPECT_EQ(log,
        (std::vector<std::string> {
            "rename db Order\nstore\narchive", "relabel user->shop buys\nfrom" }));
}

TEST_F(CanvasTest, DeleteAndEscape)
{
    EXPECT_FALSE(canvas.delete_selection());
    click(center("user"));
    EXPECT_TRUE(canvas.delete_selection());
    EXPECT_EQ(log, (std::vector<std::string> { "select user", "select", "delete 1" }));
}

TEST_F(CanvasTest, ZoomKeepsPointsOnTheirNodes)
{
    canvas.set_zoom(2.5);
    auto p = center("shop");
    EXPECT_EQ(canvas.node_at(canvas.to_user(p.x, p.y), false), "shop");
    canvas.set_zoom(100);
    EXPECT_EQ(canvas.zoom(), 8);
}

TEST_F(CanvasTest, ZoomToFitFitsTheWholeDrawingInTheRoomGiven)
{
    const double w = canvas.width(), h = canvas.height(); // at zoom 1
    ASSERT_GT(w, 0);
    ASSERT_GT(h, 0);
    // The narrower of the two sides decides, with a view pixel to spare.
    EXPECT_DOUBLE_EQ(canvas.fit_zoom(w / 2 + 1, h + 1), 0.5);
    EXPECT_DOUBLE_EQ(canvas.fit_zoom(w * 3 + 1, h * 2 + 1), 2);
    // It does not depend on the zoom the canvas has now.
    canvas.set_zoom(4);
    EXPECT_DOUBLE_EQ(canvas.fit_zoom(w / 2 + 1, h + 1), 0.5);
    canvas.set_zoom(canvas.fit_zoom(w / 2, h));
    EXPECT_LE(canvas.width(), w / 2 - 1 + 1e-9);
    EXPECT_LE(canvas.height(), h - 1 + 1e-9);
    // Kept between 10% and 800%.
    EXPECT_EQ(canvas.fit_zoom(w / 20, h / 20), Canvas::kMinZoom);
    EXPECT_EQ(canvas.fit_zoom(w * 1000, h * 1000), Canvas::kMaxZoom);
    // No room, or nothing drawn: the zoom stays.
    const double zoom = canvas.zoom();
    EXPECT_EQ(canvas.fit_zoom(1, h), zoom);
    EXPECT_EQ(canvas.fit_zoom(w, -1), zoom);
    canvas.clear();
    EXPECT_EQ(canvas.fit_zoom(w, h), zoom);
}

TEST_F(CanvasTest, LaidOutViewsResizeAndTurnNodesButHaveNoBendHandles)
{
    EXPECT_FALSE(canvas.fixed());
    click(center("shop"));
    EXPECT_EQ(canvas.resize_points().size(), 4u);
    EXPECT_TRUE(canvas.rotate_point());
    auto l = canvas.label_point("user->shop");
    ASSERT_TRUE(l);
    click(*l);
    EXPECT_EQ(log.back(), "select user->shop");
    EXPECT_TRUE(canvas.bend_points().empty());
}

TEST_F(CanvasTest, WithTheGridShownALaidOutResizeKeepsWholeSteps)
{
    // A layout places the node, so only its size is written: whole grid steps, the smallest one
    // step.
    std::vector<dd::Box> sizes;
    canvas.callbacks.resized = [&](const std::string&, const dd::Box& b) { sizes.push_back(b); };
    canvas.set_grid(10);
    click(center("shop"));
    auto c = canvas.resize_points()[2];
    double unit = 1 / canvas.units_per_pixel();
    drag(c, { c.x + 23 * unit, c.y + 7 * unit });
    ASSERT_EQ(sizes.size(), 1u);
    EXPECT_EQ(std::fmod(sizes[0].width, 10), 0);
    EXPECT_EQ(std::fmod(sizes[0].height, 10), 0);
    click(center("shop"));
    c = canvas.resize_points()[2];
    drag(c, { c.x - 1000 * unit, c.y - 1000 * unit });
    ASSERT_EQ(sizes.size(), 2u);
    EXPECT_EQ(sizes[1].width, 10);
    EXPECT_EQ(sizes[1].height, 10);
}

constexpr const char* kFixedSource = R"(model {
  a = process "A"
  b = process "B"
  pay = a -> b
}

view v {
  include *
  layout fixed
  pin a at 0, 0 size 100, 50
  pin b at 300, 0 size 100, 50
  route pay via 200, 150
}
)";

/// A canvas showing a fixed view, logging resizes and reroutes in diagram units.
struct FixedCanvasTest : ::testing::Test {
    dd::editor::Session session { kFixedSource };
    Canvas canvas;
    std::vector<std::string> log;

    static std::string num(double v) { return std::to_string(static_cast<int>(std::lround(v))); }

    void SetUp() override
    {
        auto r = session.render("v");
        ASSERT_TRUE(r);
        canvas.show(*r);
        canvas.set_zoom(2);
        canvas.callbacks.resized = [&](const std::string& id, const dd::Box& b) {
            log.push_back("resize " + id + " " + num(b.x) + "," + num(b.y) + " " + num(b.width)
                + "x" + num(b.height));
        };
        canvas.callbacks.rerouted
            = [&](const std::string& id, const std::vector<dd::Point>& points) {
                  std::string line = "route " + id;
                  for (const auto& p : points) {
                      line += " " + num(p.x) + "," + num(p.y);
                  }
                  log.push_back(line);
              };
        canvas.callbacks.dropped
            = [&](const std::string& id, const dd::Box&, bool) { log.push_back("drop " + id); };
        canvas.callbacks.rotated = [&](const std::string& id, double degrees) {
            log.push_back("rotate " + id + " " + num(degrees));
        };
        canvas.callbacks.fitted = [&](const std::string& id) { log.push_back("fit " + id); };
    }

    /// A diagram point in view coordinates.
    dd::Point at(double x, double y) { return canvas.to_view(x, y); }
    void click(dd::Point p)
    {
        canvas.press(p.x, p.y, 1, { });
        canvas.release(p.x, p.y, { });
    }
    void drag(dd::Point a, dd::Point b, Modifiers m = { })
    {
        canvas.press(a.x, a.y, 1, m);
        for (int i = 1; i <= 5; ++i) {
            canvas.drag(a.x + (b.x - a.x) * i / 5, a.y + (b.y - a.y) * i / 5, m);
        }
        canvas.release(b.x, b.y, m);
    }
};

TEST_F(FixedCanvasTest, CornersResizeTheSelectedNode)
{
    EXPECT_TRUE(canvas.fixed());
    click(at(50, 25));
    auto corners = canvas.resize_points();
    ASSERT_EQ(corners.size(), 4u);
    drag(corners[2], at(140, 70)); // bottom right
    EXPECT_EQ(log.back(), "resize a 0,0 140x70");
    drag(corners[0], at(-20, 10)); // top left: the bottom right stays
    EXPECT_EQ(log.back(), "resize a -20,10 120x40");
    drag(corners[1], at(-500, -500)); // past the opposite corner: the smallest box
    EXPECT_EQ(log.back(), "resize a 0,-500 10x550");
    // The body of the node still moves it.
    drag(at(50, 25), at(80, 25));
    EXPECT_EQ(log.back(), "drop a");
}

TEST_F(FixedCanvasTest, DoubleClickingACornerFitsTheNode)
{
    click(at(50, 25));
    auto corner = canvas.resize_points()[2];
    canvas.press(corner.x, corner.y, 1, { });
    canvas.release(corner.x, corner.y, { });
    std::optional<Edit> edit;
    canvas.press(corner.x, corner.y, 2, { }, &edit);
    canvas.release(corner.x, corner.y, { });
    EXPECT_EQ(log.back(), "fit a");
    EXPECT_FALSE(edit);
    // A double-click on the body still renames.
    log.clear();
    canvas.press(at(50, 25).x, at(50, 25).y, 2, { }, &edit);
    canvas.release(at(50, 25).x, at(50, 25).y, { });
    EXPECT_TRUE(log.empty());
    EXPECT_TRUE(edit);
}

TEST_F(FixedCanvasTest, DoubleClickingNearTheCornerOfAnUnselectedNodeRenamesIt)
{
    // Seen from far away the handles' grip covers much of a small box; an unselected node shows no
    // handles, so a double-click on it renames it whatever the first click selected.
    canvas.set_zoom(0.25);
    dd::Point p = at(4, 4);
    std::optional<Edit> edit;
    // AppKit: one press per click, with its count.
    click(p);
    canvas.press(p.x, p.y, 2, { }, &edit);
    canvas.release(p.x, p.y, { });
    EXPECT_TRUE(edit);
    // gtkmm and WinUI: the second click is a single press too, then the double-click comes.
    canvas.set_selection({ });
    canvas.set_double_click_repeats_press(true);
    edit.reset();
    click(p);
    click(p);
    canvas.press(p.x, p.y, 2, { }, &edit);
    EXPECT_TRUE(edit);
    EXPECT_EQ(std::count(log.begin(), log.end(), "fit a"), 0);
}

TEST_F(FixedCanvasTest, DoubleClickingACornerFitsWhenTheSecondClickRepeatsThePress)
{
    click(at(50, 25));
    auto corner = canvas.resize_points()[2];
    canvas.set_double_click_repeats_press(true);
    click(corner);
    click(corner);
    canvas.press(corner.x, corner.y, 2, { });
    EXPECT_EQ(log.back(), "fit a");
    // A third click on the handle does nothing, and opens no rename field.
    log.clear();
    std::optional<Edit> edit;
    canvas.press(corner.x, corner.y, 3, { }, &edit);
    EXPECT_FALSE(edit);
    EXPECT_TRUE(log.empty());
}

TEST_F(FixedCanvasTest, AClickRightAfterAResizeDoesNotFit)
{
    click(at(50, 25));
    auto corner = canvas.resize_points()[2];
    drag(corner, at(140, 70));
    EXPECT_EQ(log.back(), "resize a 0,0 140x70");
    // The handle has not moved, as the shell has not re-rendered yet. AppKit order:
    canvas.press(corner.x, corner.y, 2, { });
    // gtkmm and WinUI order, where the drag's press would otherwise count as the first click:
    canvas.set_double_click_repeats_press(true);
    drag(corner, at(140, 70));
    click(corner);
    canvas.press(corner.x, corner.y, 2, { });
    EXPECT_EQ(std::count(log.begin(), log.end(), "fit a"), 0);
}

TEST_F(FixedCanvasTest, ShiftKeepsTheProportionsOfAResize)
{
    click(at(50, 25)); // a is 100x50
    auto corners = canvas.resize_points();
    drag(corners[2], at(300, 60), { .shift = true }); // the wider stretch leads
    EXPECT_EQ(log.back(), "resize a 0,0 300x150");
    drag(corners[0], at(20, 40), { .shift = true }); // top left in: the bottom right stays
    EXPECT_EQ(log.back(), "resize a 20,10 80x40");
    drag(corners[0], at(1000, 1000),
        { .shift = true }); // past the opposite corner: the smallest box
    EXPECT_EQ(log.back(), "resize a 80,40 20x10");
}

TEST_F(FixedCanvasTest, AShiftResizeIgnoresTheGridAndKeepsItsPreview)
{
    canvas.set_grid(20);
    click(at(50, 25));
    auto c = canvas.resize_points()[2];
    drag(c, at(130, 60), { .shift = true }); // 130x65: in proportion, off the grid
    EXPECT_EQ(log.back(), "resize a 0,0 130x65");
    // Shift let go just before the button: what is written is what the preview showed.
    auto to = at(300, 60);
    canvas.press(c.x, c.y, 1, { .shift = true });
    for (int i = 1; i <= 5; ++i) {
        canvas.drag(c.x + (to.x - c.x) * i / 5, c.y + (to.y - c.y) * i / 5, { .shift = true });
    }
    canvas.release(to.x, to.y, { });
    EXPECT_EQ(log.back(), "resize a 0,0 300x150");
}

TEST_F(FixedCanvasTest, OverlayShowsCornersAndTheNewSizeWhileResizing)
{
    click(at(50, 25));
    // Outline, connect handle, four corners, rotate handle and stalk.
    EXPECT_EQ(canvas.overlay().items.size(), 8u);
    auto c = canvas.resize_points()[2];
    canvas.press(c.x, c.y, 1, { });
    canvas.drag(c.x + 40, c.y + 40, { });
    auto items = canvas.overlay().items;
    EXPECT_EQ(items.size(), 3u); // outline, ghost and its size; the handles hide
    EXPECT_EQ(items.back().kind, dd::draw::Item::Label);
    EXPECT_EQ(items.back().text.content, "size 120 \u00d7 70");
    canvas.release(c.x + 40, c.y + 40, { });
}

TEST_F(FixedCanvasTest, BendPointsMoveAddAndGo)
{
    auto l = canvas.label_point("pay");
    ASSERT_TRUE(l);
    click(*l);
    auto handles = canvas.bend_points();
    ASSERT_EQ(handles.size(), 3u); // one bend point, two segment middles
    drag(handles[0], at(200, 200));
    EXPECT_EQ(log.back(), "route pay 200,200");
    // A segment's middle adds a bend point there.
    drag(handles[2], at(260, 120));
    EXPECT_EQ(log.back(), "route pay 200,150 260,120");
    // A small press is a click: nothing.
    canvas.press(handles[0].x, handles[0].y, 1, { });
    canvas.release(handles[0].x + 2, handles[0].y, { });
    EXPECT_EQ(log.size(), 2u);
}

TEST(FixedCanvas, DraggingABendOfASpreadLineWritesTheOtherBendsAsWritten)
{
    // Both lines run down x = 200 from y = 100, so they are drawn side by side, 1 px either way.
    dd::editor::Session session { R"(model {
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
)" };
    auto r = session.render("v");
    ASSERT_TRUE(r);
    const auto* drawn = r->geometry.edges.find("ab");
    ASSERT_NE(drawn, nullptr);
    ASSERT_GE(drawn->points.size(), 3u);
    EXPECT_NE(drawn->points[1].y, 100); // spread
    Canvas canvas;
    canvas.show(*r);
    std::vector<std::vector<dd::Point>> written;
    canvas.callbacks.rerouted = [&](const std::string&, const std::vector<dd::Point>& points) {
        written.push_back(points);
    };
    canvas.set_selection({ { }, { "ab" } });
    auto handles = canvas.bend_points();
    ASSERT_GE(handles.size(), 2u);
    // The handles are on the bends as written, and dragging the last writes the first unchanged.
    const auto first = canvas.to_view(200, 100);
    EXPECT_NEAR(handles[0].x, first.x, 1e-9);
    EXPECT_NEAR(handles[0].y, first.y, 1e-9);
    const auto from = handles[1], to = canvas.to_view(240, 300);
    canvas.press(from.x, from.y, 1, { });
    for (int i = 1; i <= 5; ++i) {
        canvas.drag(from.x + (to.x - from.x) * i / 5, from.y + (to.y - from.y) * i / 5, { });
    }
    canvas.release(to.x, to.y, { });
    ASSERT_EQ(written.size(), 1u);
    ASSERT_EQ(written[0].size(), 2u);
    EXPECT_EQ(written[0][0], (dd::Point { 200, 100 }));
    EXPECT_EQ(written[0][1], (dd::Point { 240, 300 }));
}

TEST(FixedCanvas, APerpendicularLinesStubsAreNotBendPoints)
{
    // pay leaves the bottom of a and enters the bottom of b, 16-pixel stubs from their middles:
    // its one bend point and the two segments between the stubs' tips have handles, the stubs none.
    dd::editor::Session session { std::string("style pay { edgeStyle perpendicular }\n")
        + kFixedSource };
    auto r = session.render("v");
    ASSERT_TRUE(r);
    Canvas canvas;
    canvas.show(*r);
    std::vector<std::string> log;
    canvas.callbacks.rerouted = [&](const std::string& id, const std::vector<dd::Point>& points) {
        std::string line = "route " + id;
        for (const auto& p : points) {
            line += " " + std::to_string(std::lround(p.x)) + "," + std::to_string(std::lround(p.y));
        }
        log.push_back(line);
    };
    auto l = canvas.label_point("pay");
    ASSERT_TRUE(l);
    canvas.press(l->x, l->y, 1, { });
    canvas.release(l->x, l->y, { });
    auto handles = canvas.bend_points();
    ASSERT_EQ(handles.size(), 3u);
    const auto bend = canvas.to_view(200, 150);
    EXPECT_NEAR(handles[0].x, bend.x, 1e-9);
    EXPECT_NEAR(handles[0].y, bend.y, 1e-9);
    const auto to = canvas.to_view(200, 200);
    canvas.press(handles[0].x, handles[0].y, 1, { });
    for (int i = 1; i <= 5; ++i) {
        canvas.drag(handles[0].x + (to.x - handles[0].x) * i / 5,
            handles[0].y + (to.y - handles[0].y) * i / 5, { });
    }
    canvas.release(to.x, to.y, { });
    ASSERT_FALSE(log.empty());
    EXPECT_EQ(log.back(), "route pay 200,200");
}

TEST_F(FixedCanvasTest, WithTheGridShownGesturesLandOnIt)
{
    canvas.callbacks.dropped = [&](const std::string& id, const dd::Box& b, bool freeform) {
        log.push_back(
            "drop " + id + " " + num(b.x) + "," + num(b.y) + (freeform ? "" : " by neighbours"));
    };
    canvas.set_grid(20);
    // A move puts the top-left corner on the nearest grid point.
    drag(at(50, 25), at(83, 52));
    EXPECT_EQ(log.back(), "drop a 40,20");
    // Option/Alt asks for a placement by the neighbours: the layout decides, so no snapping.
    canvas.press(at(50, 25).x, at(50, 25).y, 1, { });
    canvas.drag(at(83, 52).x, at(83, 52).y, { .snap = true });
    canvas.release(at(83, 52).x, at(83, 52).y, { .snap = true });
    EXPECT_EQ(log.back(), "drop a 33,27 by neighbours");
    // A resize in a fixed view puts the dragged corner on a grid point.
    click(at(50, 25));
    drag(canvas.resize_points()[2], at(147, 73));
    EXPECT_EQ(log.back(), "resize a 0,0 140x80");
    // A bend point lands on one.
    click(*canvas.label_point("pay"));
    drag(canvas.bend_points()[0], at(207, 193));
    EXPECT_EQ(log.back(), "route pay 200,200");
    // Hidden again, gestures go where they are let go.
    canvas.set_grid(0);
    drag(at(50, 25), at(83, 52));
    EXPECT_EQ(log.back(), "drop a 33,27");
}

/// Logs where each plain drop lands, in whole diagram units.
void log_drops(FixedCanvasTest& t)
{
    t.canvas.callbacks.dropped = [&t](const std::string& id, const dd::Box& b, bool freeform) {
        t.log.push_back("drop " + id + " " + FixedCanvasTest::num(b.x) + ","
            + FixedCanvasTest::num(b.y) + (freeform ? "" : " by neighbours"));
    };
}

TEST_F(FixedCanvasTest, GuidesAreOffUntilTurnedOn)
{
    log_drops(*this);
    EXPECT_FALSE(canvas.guides());
    drag(at(50, 25), at(348, 105)); // a's left at 298, 2 from b's
    EXPECT_EQ(log.back(), "drop a 298,80");
}

TEST_F(FixedCanvasTest, WithGuidesADropLinesUpWithAnotherNode)
{
    log_drops(*this);
    canvas.set_guides(true);
    // At 200% the reach is 6 view pixels, 3 diagram units: 2 off b's left edge snaps onto it.
    drag(at(50, 25), at(348, 105));
    EXPECT_EQ(log.back(), "drop a 300,80");
    // 4 off is out of reach at this zoom…
    drag(at(50, 25), at(346, 105));
    EXPECT_EQ(log.back(), "drop a 296,80");
    // …and within it at 50%, where 6 view pixels are 12 units.
    canvas.set_zoom(0.5);
    drag(at(50, 25), at(346, 105));
    EXPECT_EQ(log.back(), "drop a 300,80");
}

TEST_F(FixedCanvasTest, AGuideWinsOverTheGridOnItsAxisOnly)
{
    log_drops(*this);
    canvas.set_guides(true);
    canvas.set_grid(20);
    drag(at(50, 25), at(348, 108)); // x by b's left edge, y by the grid (83 → 80)
    EXPECT_EQ(log.back(), "drop a 300,80");
    canvas.set_grid(7);
    drag(
        at(50, 25), at(348, 108)); // 298 would go to 294 on a 7-unit grid; the guide puts it at 300
    EXPECT_EQ(log.back(), "drop a 300,84");
}

TEST_F(FixedCanvasTest, CommandOrCtrlHeldDropsWithoutGuidesOrGrid)
{
    log_drops(*this);
    canvas.set_guides(true);
    canvas.set_grid(20);
    drag(at(50, 25), at(348, 108), { .toggle = true });
    EXPECT_EQ(log.back(), "drop a 298,83");
    // What is written is what the preview showed, whatever is held as the button comes up.
    auto from = at(50, 25), to = at(348, 108);
    canvas.press(from.x, from.y, 1, { });
    for (int i = 1; i <= 5; ++i) {
        canvas.drag(
            from.x + (to.x - from.x) * i / 5, from.y + (to.y - from.y) * i / 5, { .toggle = true });
    }
    canvas.release(to.x, to.y, { });
    EXPECT_EQ(log.back(), "drop a 298,83");
}

TEST_F(FixedCanvasTest, TheOverlayDrawsTheGuidesWhileDragging)
{
    canvas.set_guides(true);
    auto from = at(50, 25), to = at(348, 105);
    canvas.press(from.x, from.y, 1, { });
    canvas.drag((from.x + to.x) / 2, (from.y + to.y) / 2, { });
    EXPECT_TRUE(canvas.active_guides().empty()); // halfway, nothing lines up
    canvas.drag(to.x, to.y, { });
    // As wide as b, a lines up with its left edge, centre and right edge at once.
    ASSERT_EQ(canvas.active_guides().size(), 3u);
    const dd::canvas::Guide& g = canvas.active_guides()[0];
    EXPECT_TRUE(g.vertical);
    EXPECT_EQ(g.at, 300);
    EXPECT_EQ(g.from, 0); // b's top
    EXPECT_EQ(g.to, 130); // a's bottom, where it is dragged
    EXPECT_EQ(g.marks.size(), 4u);
    EXPECT_EQ(canvas.active_guides()[1].at, 350);
    EXPECT_EQ(canvas.active_guides()[1].marks.size(), 2u); // a centre: one cross at each middle
    // Each line with its crosses as one path, in the guides' colour: a line (move, line) and a
    // cross (two of them) for each mark.
    auto items = canvas.overlay().items;
    std::vector<const dd::draw::Item*> guide_items;
    for (const auto& i : items) {
        if (i.paint.stroke && i.paint.stroke->r > 0.8 && i.paint.stroke->g < 0.2) {
            guide_items.push_back(&i);
        }
    }
    ASSERT_EQ(guide_items.size(), 3u);
    EXPECT_EQ(guide_items[0]->path.size(), 2 + 4 * 4u);
    EXPECT_EQ(guide_items[1]->path.size(), 2 + 4 * 2u);
    canvas.release(to.x, to.y, { });
    EXPECT_TRUE(canvas.active_guides().empty());
}

TEST_F(FixedCanvasTest, TheGuidesShowWhereTheGridPutsTheBox)
{
    canvas.set_guides(true);
    canvas.set_grid(20);
    auto from = at(50, 25), to = at(348, 108); // x by b's left edge, y by the grid (83 → 80)
    canvas.press(from.x, from.y, 1, { });
    canvas.drag(to.x, to.y, { });
    ASSERT_FALSE(canvas.active_guides().empty());
    const dd::canvas::Guide& g = canvas.active_guides()[0];
    EXPECT_EQ(g.at, 300);
    EXPECT_EQ(g.to, 130); // a's bottom where it lands, not 133
    EXPECT_NE(std::find(g.marks.begin(), g.marks.end(), dd::Point { 300, 80 }), g.marks.end());
    canvas.release(to.x, to.y, { });
}

TEST_F(FixedCanvasTest, ADropByTheNeighboursIgnoresTheGuides)
{
    log_drops(*this);
    canvas.set_guides(true);
    auto from = at(50, 25), to = at(348, 105);
    canvas.press(from.x, from.y, 1, { });
    canvas.drag(to.x, to.y, { .snap = true });
    EXPECT_TRUE(canvas.active_guides().empty());
    canvas.release(to.x, to.y, { .snap = true });
    EXPECT_EQ(log.back(), "drop a 298,80 by neighbours");
}

constexpr const char* kThreeSource = R"(model {
  a = process "A"
  b = process "B"
  c = process "C"
  shop = system "Shop" {
    web = container "Web"
  }
}

view v {
  include *
  layout fixed
  pin a at 0, 0 size 100, 50
  pin b at 0, 100 size 100, 50
  pin c at 400, 300 size 60, 40
  pin shop at 600, 0 size 200, 200
  pin shop.web at 620, 40 size 80, 40
  note "Remember" at 0, 400
}
)";

TEST(CanvasGuides, SeveralNodesLineUpByTheBoxAroundThem)
{
    dd::editor::Session session { kThreeSource };
    Canvas canvas;
    auto r = session.render("v");
    ASSERT_TRUE(r);
    canvas.show(*r);
    canvas.set_guides(true);
    std::vector<std::pair<std::vector<std::string>, dd::Point>> moves;
    canvas.callbacks.moved = [&](const std::vector<std::string>& ids, const dd::Point& offset) {
        moves.emplace_back(ids, offset);
    };
    auto at = [&](double x, double y) { return canvas.to_view(x, y); };
    auto a = at(50, 25), b = at(50, 125);
    canvas.press(a.x, a.y, 1, { });
    canvas.release(a.x, a.y, { });
    canvas.press(b.x, b.y, 1, { .shift = true });
    canvas.release(b.x, b.y, { .shift = true });
    ASSERT_EQ(canvas.selection().elements.size(), 2u);
    // Together they are 0..100 across; moved 402 right, their left edge is 2 off c's (400).
    auto to = at(50 + 402, 25 + 3);
    canvas.press(a.x, a.y, 1, { });
    for (int i = 1; i <= 5; ++i) {
        canvas.drag(a.x + (to.x - a.x) * i / 5, a.y + (to.y - a.y) * i / 5, { });
    }
    // Neither of them lines up with the other, which moves along.
    for (const auto& g : canvas.active_guides()) {
        EXPECT_FALSE(!g.vertical && g.at == 100);
    }
    canvas.release(to.x, to.y, { });
    ASSERT_EQ(moves.size(), 1u);
    EXPECT_EQ(moves[0].second.x, 400);
}

TEST(CanvasGuides, ANodeDoesNotLineUpWithWhatIsInsideItButDoesWithItsContainer)
{
    dd::editor::Session session { kThreeSource };
    Canvas canvas;
    auto r = session.render("v");
    ASSERT_TRUE(r);
    canvas.show(*r);
    canvas.set_guides(true);
    std::vector<dd::Box> drops;
    canvas.callbacks.dropped
        = [&](const std::string&, const dd::Box& b, bool) { drops.push_back(b); };
    canvas.callbacks.reparented = [&](const std::string&, const std::string&, const dd::Box& b,
                                      bool) { drops.push_back(b); };
    auto at = [&](double x, double y) { return canvas.to_view(x, y); };
    // shop's left 600, web's left 620: dragged so its left is at 618, shop lines up with nothing
    // (web moves with it), and stays at 618.
    auto from = at(700, 10), to = at(718, 160);
    canvas.press(from.x, from.y, 1, { });
    for (int i = 1; i <= 5; ++i) {
        canvas.drag(from.x + (to.x - from.x) * i / 5, from.y + (to.y - from.y) * i / 5, { });
    }
    canvas.release(to.x, to.y, { });
    ASSERT_EQ(drops.size(), 1u);
    EXPECT_EQ(std::lround(drops[0].x), 618);
    // web, dragged so its left is 3 off its container's left (602 → 600), lines up with it.
    from = at(660, 60);
    to = at(660 - 18 + 0.5, 60 + 100);
    canvas.press(from.x, from.y, 1, { });
    for (int i = 1; i <= 5; ++i) {
        canvas.drag(from.x + (to.x - from.x) * i / 5, from.y + (to.y - from.y) * i / 5, { });
    }
    canvas.release(to.x, to.y, { });
    ASSERT_EQ(drops.size(), 2u);
    EXPECT_EQ(std::lround(drops[1].x), 600);
}

TEST(CanvasGuides, ANoteLinesUpWithTheNodes)
{
    dd::editor::Session session { kThreeSource };
    Canvas canvas;
    auto r = session.render("v");
    ASSERT_TRUE(r);
    canvas.show(*r);
    canvas.set_guides(true);
    std::vector<dd::Point> moved;
    canvas.callbacks.decoration_moved
        = [&](std::size_t, const dd::Point& p) { moved.push_back(p); };
    const dd::Box* note = canvas.decoration_box(0);
    ASSERT_TRUE(note);
    auto from = canvas.decoration_point(0);
    ASSERT_TRUE(from);
    // Moved so its left is 3 right of c's left (400).
    auto to = dd::Point { from->x + (403 - note->x) / canvas.units_per_pixel(), from->y };
    canvas.press(from->x, from->y, 1, { });
    for (int i = 1; i <= 5; ++i) {
        canvas.drag(from->x + (to.x - from->x) * i / 5, from->y, { });
    }
    canvas.release(to.x, to.y, { });
    ASSERT_EQ(moved.size(), 1u);
    EXPECT_EQ(moved[0].x, 400);
}

constexpr const char* kBesideSource = R"(model {
  a = process "A"
  b = process "B"
}

view v {
  include *
  layout fixed
  pin a at 0, 0 size 100, 50
  pin b at 300, 0 size 100, 50
  rotate b 90
  note "Beside" right of a
}
)";

TEST(CanvasGuides, ATurnedNodeLinesUpByItsTurnedBox)
{
    dd::editor::Session session { kBesideSource };
    Canvas canvas;
    auto r = session.render("v");
    ASSERT_TRUE(r);
    canvas.show(*r);
    canvas.set_guides(true);
    std::vector<dd::Box> drops;
    canvas.callbacks.dropped
        = [&](const std::string&, const dd::Box& b, bool) { drops.push_back(b); };
    auto at = [&](double x, double y) { return canvas.to_view(x, y); };
    // b turned a quarter is 50 wide, from 325 to 375: a's left 2 short of it snaps onto it.
    auto from = at(50, 25), to = at(50 + 327, 25 + 300);
    canvas.press(from.x, from.y, 1, { });
    for (int i = 1; i <= 5; ++i) {
        canvas.drag(from.x + (to.x - from.x) * i / 5, from.y + (to.y - from.y) * i / 5, { });
    }
    canvas.release(to.x, to.y, { });
    ASSERT_EQ(drops.size(), 1u);
    EXPECT_EQ(std::lround(drops[0].x), 325);
}

TEST(CanvasGuides, ANodeDoesNotLineUpWithANotePlacedBesideIt)
{
    dd::editor::Session session { kBesideSource };
    Canvas canvas;
    auto r = session.render("v");
    ASSERT_TRUE(r);
    canvas.show(*r);
    canvas.set_guides(true);
    const dd::Box* note = canvas.decoration_box(0);
    ASSERT_TRUE(note);
    const double left = note->x;
    std::vector<dd::Box> drops;
    canvas.callbacks.dropped
        = [&](const std::string&, const dd::Box& b, bool) { drops.push_back(b); };
    auto at = [&](double x, double y) { return canvas.to_view(x, y); };
    // The note goes with a, so a's left 2 past where the note is now stays there.
    auto from = at(50, 25), to = at(50 + left + 2, 25 + 300);
    canvas.press(from.x, from.y, 1, { });
    for (int i = 1; i <= 5; ++i) {
        canvas.drag(from.x + (to.x - from.x) * i / 5, from.y + (to.y - from.y) * i / 5, { });
    }
    EXPECT_TRUE(canvas.active_guides().empty());
    canvas.release(to.x, to.y, { });
    ASSERT_EQ(drops.size(), 1u);
    EXPECT_EQ(std::lround(drops[0].x), std::lround(left + 2));
}

TEST_F(FixedCanvasTest, TheBackdropHoldsTheBackgroundAndTheGrid)
{
    auto full = canvas.list()->items.size();
    for (const auto& item : canvas.list()->items) {
        if (item.kind == dd::draw::Item::Path) {
            break;
        }
        EXPECT_NE(item.kind, dd::draw::Item::Transform);
    }
    EXPECT_TRUE(canvas.backdrop(800, 600).items.empty()); // no grid, nothing to paint
    canvas.set_grid(10);
    // The background moves from the list to the backdrop, under minor and major lines.
    EXPECT_EQ(canvas.list()->items.size(), full - 1);
    auto backdrop = canvas.backdrop(800, 600).items;
    ASSERT_EQ(backdrop.size(), 3u);
    EXPECT_TRUE(backdrop[0].owner.empty());
    EXPECT_TRUE(backdrop[0].paint.fill);
    // It is the page's background, spread over the whole area: it comes before any transform.
    double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
    for (const auto& seg : backdrop[0].path) {
        x0 = std::min(x0, seg.p[0].x), y0 = std::min(y0, seg.p[0].y);
        x1 = std::max(x1, seg.p[0].x), y1 = std::max(y1, seg.p[0].y);
    }
    auto area_from = canvas.to_user(0, 0), area_to = canvas.to_user(800, 600);
    EXPECT_LE(x0, std::min(0.0, area_from.x));
    EXPECT_LE(y0, std::min(0.0, area_from.y));
    EXPECT_GE(x1, std::max(400.0, area_to.x));
    EXPECT_GE(y1, std::max(50.0, area_to.y));
    // At zoom 2 the lines are a pixel (half a unit) wide, every 10 units across the whole area.
    EXPECT_DOUBLE_EQ(backdrop[1].paint.stroke_width, 0.5);
    auto from = canvas.to_user(0, 0), to = canvas.to_user(800, 600);
    auto lines = [](const dd::draw::Item& i) { return i.path.size() / 2; };
    std::size_t expected = 0;
    for (double x = std::ceil(from.x / 10) * 10; x <= to.x; x += 10) {
        ++expected;
    }
    for (double y = std::ceil(from.y / 10) * 10; y <= to.y; y += 10) {
        ++expected;
    }
    EXPECT_EQ(lines(backdrop[1]) + lines(backdrop[2]), expected);
    // Zoomed far out the minor lines go, then all of them.
    canvas.set_zoom(0.5);
    EXPECT_EQ(canvas.backdrop(800, 600).items.size(), 2u);
    canvas.set_zoom(0.1);
    EXPECT_EQ(canvas.backdrop(800, 600).items.size(), 1u);
}

TEST_F(FixedCanvasTest, ABendDraggedOntoTheLineBetweenItsNeighboursGoes)
{
    auto route = session.render("v")->geometry.edges.find("pay")->points;
    ASSERT_EQ(route.size(), 3u);
    click(*canvas.label_point("pay"));
    auto handles = canvas.bend_points();
    // Halfway along the line from where the edge leaves to where it arrives, give or take a pixel.
    drag(handles[0], at((route[0].x + route[2].x) / 2, (route[0].y + route[2].y) / 2 + 1));
    EXPECT_EQ(log.back(), "route pay");
}

TEST_F(FixedCanvasTest, TheRotateHandleTurnsAndSnapsToFifteenDegrees)
{
    click(at(50, 25));
    auto h = canvas.rotate_point();
    ASSERT_TRUE(h);
    // The handle, carried `degrees` clockwise about the centre of `a` (50, 25).
    auto carried = [&](double degrees) {
        auto u = canvas.to_user(h->x, h->y);
        auto q = u.rotated({ 50, 25 }, degrees);
        return at(q.x, q.y);
    };
    drag(*h, carried(90));
    EXPECT_EQ(log.back(), "rotate a 90");
    // 3° off 45 snaps to it; 7° off does not.
    drag(*h, carried(48));
    EXPECT_EQ(log.back(), "rotate a 45");
    drag(*h, carried(-38));
    EXPECT_EQ(log.back(), "rotate a -38");
}

constexpr const char* kTurnedSource = R"(model {
  a = process "A"
  b = process "B"
}

view v {
  include *
  layout fixed
  pin a at 0, 0 size 100, 50
  pin b at 300, 0 size 100, 50
  rotate a 90
}
)";

TEST(TurnedCanvas, HitsResizesAndHandlesFollowTheTurn)
{
    dd::editor::Session session { kTurnedSource };
    Canvas canvas;
    auto r = session.render("v");
    ASSERT_TRUE(r);
    canvas.show(*r);
    EXPECT_EQ(canvas.rotation_of("a"), 90);
    // Turned upright, `a` covers x 25..75 and y -25..75: (50, 70) is on it, (90, 25) is not.
    EXPECT_EQ(canvas.node_at({ 50, 70 }, false), "a");
    EXPECT_FALSE(canvas.node_at({ 90, 25 }, false));
    std::vector<std::string> log;
    canvas.callbacks.resized = [&](const std::string& id, const dd::Box& b) {
        log.push_back(id + " " + std::to_string(std::lround(b.x)) + ","
            + std::to_string(std::lround(b.y)) + " " + std::to_string(std::lround(b.width)) + "x"
            + std::to_string(std::lround(b.height)));
    };
    auto at = [&](double x, double y) { return canvas.to_view(x, y); };
    canvas.press(at(50, 25).x, at(50, 25).y, 1, { });
    canvas.release(at(50, 25).x, at(50, 25).y, { });
    auto corners = canvas.resize_points();
    ASSERT_EQ(corners.size(), 4u);
    // The box's own bottom-right corner is drawn at the bottom left once turned a quarter.
    auto br = canvas.to_user(corners[2].x, corners[2].y);
    EXPECT_NEAR(br.x, 25, 1e-6);
    EXPECT_NEAR(br.y, 75, 1e-6);
    // Dragging it 20 down makes the box 20 longer (its own width); its top-left corner, drawn at
    // the top right, stays where it is.
    auto c = corners[2];
    auto to = at(25, 95);
    canvas.press(c.x, c.y, 1, { });
    for (int i = 1; i <= 5; ++i) {
        canvas.drag(c.x + (to.x - c.x) * i / 5, c.y + (to.y - c.y) * i / 5, { });
    }
    canvas.release(to.x, to.y, { });
    ASSERT_EQ(log.size(), 1u);
    EXPECT_EQ(log.back(), "a -10,10 120x50");
    // With Shift the height follows in proportion, and the same corner stays put on screen.
    canvas.press(c.x, c.y, 1, { .shift = true });
    for (int i = 1; i <= 5; ++i) {
        canvas.drag(c.x + (to.x - c.x) * i / 5, c.y + (to.y - c.y) * i / 5, { .shift = true });
    }
    canvas.release(to.x, to.y, { .shift = true });
    ASSERT_EQ(log.size(), 2u);
    EXPECT_EQ(log.back(), "a -15,5 120x60");
    // The connect handle turns with the node (off its own right edge, now below it), well clear of
    // the corner grips and the rotate handle.
    auto h = canvas.handle_point();
    auto turn = canvas.rotate_point();
    ASSERT_TRUE(h && turn);
    auto hu = canvas.to_user(h->x, h->y);
    EXPECT_NEAR(hu.x, 50, 1e-6);
    EXPECT_NEAR(hu.y, 85, 1e-6);
    auto tu = canvas.to_user(turn->x, turn->y);
    for (const auto& grip : canvas.resize_points()) {
        auto cu = canvas.to_user(grip.x, grip.y);
        EXPECT_GT(std::hypot(cu.x - hu.x, cu.y - hu.y), 20);
        EXPECT_GT(std::hypot(cu.x - tu.x, cu.y - tu.y), 15);
    }
}

TEST_F(CanvasTest, OnlyAFiniteStepShowsTheGrid)
{
    for (double step : { -1.0, 0.0, std::nan(""), std::numeric_limits<double>::infinity() }) {
        canvas.set_grid(10);
        canvas.set_grid(step);
        EXPECT_EQ(canvas.grid(), 0) << step;
    }
    canvas.set_grid(2.5);
    EXPECT_EQ(canvas.grid(), 2.5);
}

TEST_F(CanvasTest, ALaidOutResizeOnAFineGridKeepsTheSmallestSizeInWholeSteps)
{
    // A step of 3 does not divide the smallest size (10): the smallest box is four steps.
    std::vector<dd::Box> sizes;
    canvas.callbacks.resized = [&](const std::string&, const dd::Box& b) { sizes.push_back(b); };
    canvas.set_grid(3);
    click(center("shop"));
    auto c = canvas.resize_points()[2];
    double unit = 1 / canvas.units_per_pixel();
    drag(c, { c.x - 1000 * unit, c.y - 1000 * unit });
    ASSERT_EQ(sizes.size(), 1u);
    EXPECT_EQ(sizes[0].width, 12);
    EXPECT_EQ(sizes[0].height, 12);
}

TEST_F(CanvasTest, AShiftResizeInALaidOutViewKeepsTheRatioNotGridSteps)
{
    std::vector<dd::Box> sizes;
    canvas.callbacks.resized = [&](const std::string&, const dd::Box& b) { sizes.push_back(b); };
    canvas.set_grid(7);
    click(center("shop"));
    auto corners = canvas.resize_points();
    auto tl = canvas.to_user(corners[0].x, corners[0].y);
    auto br = canvas.to_user(corners[2].x, corners[2].y);
    double w = br.x - tl.x, h = br.y - tl.y;
    double unit = 1 / canvas.units_per_pixel();
    drag(corners[2], { corners[2].x + 0.5 * w * unit, corners[2].y }, { .shift = true });
    ASSERT_EQ(sizes.size(), 1u);
    EXPECT_NEAR(sizes[0].width, 1.5 * w, 1e-6);
    EXPECT_NEAR(sizes[0].height, 1.5 * h, 1e-6);
}

TEST_F(FixedCanvasTest, ASmallResizeFromAnOffGridCornerEndsOnTheGrid)
{
    // `b` was pinned before the grid showed, off its points; shrunk as far as it goes, its dragged
    // corner stays on a grid point at least the smallest size away.
    dd::editor::Session off { R"(model {
  a = process "A"
}

view v {
  include *
  layout fixed
  pin a at 3, 3 size 100, 50
}
)" };
    auto r = off.render("v");
    ASSERT_TRUE(r);
    canvas.show(*r);
    canvas.set_grid(5);
    click(at(50, 25));
    drag(canvas.resize_points()[2], at(4, 4));
    EXPECT_EQ(log.back(), "resize a 3,3 12x12");
}

TEST_F(FixedCanvasTest, TheListKeepsItsBackgroundWhileTheGridIsHidden)
{
    auto full = canvas.list()->items.size();
    canvas.set_grid(10);
    EXPECT_EQ(canvas.list()->items.size(), full - 1);
    canvas.set_grid(0);
    EXPECT_EQ(canvas.list()->items.size(), full);
    // A new render while the grid shows leaves the background out too.
    canvas.set_grid(10);
    canvas.show(*session.render("v"));
    EXPECT_EQ(canvas.list()->items.size(), full - 1);
    canvas.show(*session.render("v"));
    canvas.set_grid(0);
    canvas.show(*session.render("v"));
    EXPECT_EQ(canvas.list()->items.size(), full);
}

TEST_F(FixedCanvasTest, FarFromTheOriginTheGridIsExactOrNotDrawn)
{
    auto far
        = [&](const std::string& x) {
              dd::editor::Session session { R"(model {
  a = process "A"
}

view v {
  include *
  layout fixed
  pin a at )" + x + R"(, 0 size 100, 50
}
)" };
              auto r = session.render("v");
              if (!r) {
                  ADD_FAILURE() << "render failed for x = "
                                << x; // a lambda returning a value cannot ASSERT
                  return std::vector<double> { };
              }
              canvas.show(*r);
              canvas.set_grid(10);
              // Where the vertical lines are: they run down the area, so their ends differ in y
              // (far out, a horizontal line's ends can share an x).
              std::vector<double> at;
              for (const auto& item : canvas.backdrop(800, 600).items) {
                  if (item.paint.stroke && !item.paint.fill) { // a line, not the background
                      for (std::size_t i = 0; i + 1 < item.path.size(); i += 2) {
                          if (item.path[i].p[0].y != item.path[i + 1].p[0].y) {
                              at.push_back(item.path[i].p[0].x);
                          }
                      }
                  }
              }
              return at;
          };
    // Within 2^53 steps of the origin every vertical line is drawn once.
    auto near = far("1000000000000000");
    ASSERT_FALSE(near.empty());
    std::sort(near.begin(), near.end());
    EXPECT_EQ(std::adjacent_find(near.begin(), near.end()), near.end());
    // Past that a double cannot tell neighbouring lines apart (and `x += step` used to never end):
    // no vertical lines.
    EXPECT_TRUE(far("-100000000000000000000").empty());
}

TEST(CanvasBackdrop, OnADarkBackgroundTheLinesAreLight)
{
    dd::editor::Session session { R"(model {
  a = process "A"
}

theme dark

view v {
  include *
  layout fixed
  pin a at 0, 0 size 100, 50
}
)" };
    Canvas canvas;
    canvas.show(*session.render("v"));
    canvas.set_grid(10);
    auto items = canvas.backdrop(800, 600).items;
    ASSERT_GE(items.size(), 2u);
    const auto& ink = *items.back().paint.stroke;
    EXPECT_EQ(ink.r, 1);
    EXPECT_EQ(ink.g, 1);
    EXPECT_EQ(ink.b, 1);
}

// ── Selecting several items and moving them together ──

TEST_F(CanvasTest, CommandClickTogglesNodesAndLines)
{
    click(center("shop"));
    click(center("db"), { .toggle = true });
    auto l = canvas.label_point("user->shop");
    ASSERT_TRUE(l);
    click(*l, { .toggle = true });
    click(*l, { .shift = true }); // a second time: out again, not in twice
    click(center("shop"), { .toggle = true });
    EXPECT_EQ(log,
        (std::vector<std::string> { "select shop", "select shop db", "select shop db user->shop",
            "select shop db", "select db" }));
}

TEST_F(CanvasTest, SelectAllTakesEveryNodeAndLine)
{
    EXPECT_TRUE(canvas.select_all());
    const auto& s = canvas.selection();
    EXPECT_EQ(s.elements.size(), 3u);
    EXPECT_EQ(s.relationships, (std::vector<std::string> { "user->shop" }));
    EXPECT_TRUE(canvas.delete_selection());
    EXPECT_EQ(log.back(), "delete 3");
}

TEST_F(CanvasTest, ClickingEmptyCanvasStillClearsTheSelection)
{
    click(center("shop"));
    click({ 1, 1 });
    click({ 1, 1 }, { .shift = true }); // with Shift, a click on nothing keeps what is selected
    EXPECT_EQ(log, (std::vector<std::string> { "select shop", "select" }));
}

TEST_F(FixedCanvasTest, ABandSelectsWhatItWhollyEncloses)
{
    std::vector<std::string> selected;
    canvas.callbacks.selected = [&](const dd::editor::Selection& s) {
        std::string line;
        for (const auto& e : s.elements) {
            line += e + " ";
        }
        for (const auto& e : s.relationships) {
            line += e + " ";
        }
        selected.push_back(line);
    };
    // Around a only: b, and the line that ends on b, stay out.
    drag(at(-10, -10), at(150, 100));
    EXPECT_EQ(selected.back(), "a ");
    // Around everything, the line's bend point included.
    drag(at(-10, -10), at(450, 200));
    EXPECT_EQ(selected.back(), "a b pay ");
    // A band drawn up and to the left works the same; one over only part of b takes nothing.
    drag(at(150, 100), at(-10, -10));
    EXPECT_EQ(selected.back(), "a ");
    drag(at(350, -10), at(450, 100), { .shift = true });
    EXPECT_EQ(selected.back(), "a ");
    // With Shift (or Command) it adds.
    drag(at(290, -10), at(450, 100), { .toggle = true });
    EXPECT_EQ(selected.back(), "a b ");
}

TEST_F(FixedCanvasTest, ABandShowsWhatItWouldSelectWhileDragging)
{
    auto a = at(-10, -10), b = at(450, 200);
    canvas.press(a.x, a.y, 1, { });
    canvas.drag(b.x, b.y, { });
    // The band, an outline on each node and the highlighted line; no handles.
    EXPECT_EQ(canvas.overlay().items.size(), 4u);
    EXPECT_TRUE(canvas.selection().elements.empty()); // reported only on release
    canvas.release(b.x, b.y, { });
    EXPECT_EQ(canvas.selection().elements.size(), 2u);
}

TEST_F(FixedCanvasTest, DraggingOneOfSeveralSelectedNodesMovesThemAll)
{
    canvas.callbacks.moved = [&](const std::vector<std::string>& ids, const dd::Point& offset) {
        std::string line = "move";
        for (const auto& id : ids) {
            line += " " + id;
        }
        log.push_back(line + " " + num(offset.x) + "," + num(offset.y));
    };
    click(at(50, 25));
    canvas.press(at(350, 25).x, at(350, 25).y, 1, { .shift = true });
    canvas.release(at(350, 25).x, at(350, 25).y, { .shift = true });
    ASSERT_EQ(canvas.selection().elements.size(), 2u);
    auto from = at(50, 25), to = at(80, 45);
    canvas.press(from.x, from.y, 1, { });
    canvas.drag(to.x, to.y, { });
    // Two outlines, two ghosts and the label.
    EXPECT_EQ(canvas.overlay().items.size(), 5u);
    canvas.release(to.x, to.y, { });
    EXPECT_EQ(log.back(), "move a b 30,20");
    // Option does not ask a group to be placed by its neighbours: it still lands where let go.
    drag(at(50, 25), at(60, 25), { .snap = true });
    EXPECT_EQ(log.back(), "move a b 10,0");
    // With the grid, the grabbed node's corner lands on it and the others keep their places by it.
    canvas.set_grid(25);
    drag(at(50, 25), at(65, 25));
    EXPECT_EQ(log.back(), "move a b 25,0");
}

TEST_F(FixedCanvasTest, AGroupMoveThatEndsWhereItStartedWritesNothing)
{
    int moves = 0;
    canvas.callbacks.moved = [&](const std::vector<std::string>&, const dd::Point&) { ++moves; };
    canvas.select_all();
    canvas.set_grid(50);
    drag(at(50, 25), at(57, 25)); // past the threshold, but the corner snaps back to 0, 0
    EXPECT_EQ(moves, 0);
}

TEST_F(FixedCanvasTest, DraggingANodeOutsideTheSelectionMovesItAlone)
{
    int moves = 0;
    canvas.callbacks.moved = [&](const std::vector<std::string>&, const dd::Point&) { ++moves; };
    click(at(50, 25));
    drag(at(350, 25), at(380, 25)); // b was not selected: the press selects it alone, and it drops
    EXPECT_EQ(moves, 0);
    EXPECT_EQ(log.back(), "drop b");
}

TEST_F(CanvasTest, AClickOnOneOfSeveralSelectedSelectsItAlone)
{
    click(center("shop"));
    click(center("db"), { .shift = true });
    auto p = center("db");
    canvas.press(p.x, p.y, 1, { });
    EXPECT_EQ(canvas.selection().elements.size(),
        2u); // still both while the button is down: a drag moves both
    canvas.release(p.x, p.y, { });
    EXPECT_EQ(log.back(), "select db");
}

TEST(CanvasConnectors, AConnectorStandsForItsLine)
{
    dd::editor::Session session { R"(model {
  a = process "A"
  b = process "B"
  go = a -> b "go"
}
view main { connector "1" go }
)" };
    auto r = session.render("main");
    ASSERT_TRUE(r);
    Canvas canvas;
    canvas.show(*r);
    std::vector<std::string> selected;
    canvas.callbacks.selected = [&](const dd::editor::Selection& s) {
        selected.push_back(s.relationships.empty() ? "-" : s.relationships.front());
    };
    // Clicking the connector at the target selects the line.
    auto at = canvas.center_of("connector:target:go");
    ASSERT_TRUE(at);
    canvas.press(at->x, at->y, 1, { });
    canvas.release(at->x, at->y, { });
    ASSERT_EQ(canvas.selection().relationships, (std::vector<std::string> { "go" }));
    // Its parts are outlined: both short lines and both connectors.
    EXPECT_EQ(canvas.overlay().items.size(), 4u);
    // Showing the view again keeps the line selected.
    canvas.show(*r);
    EXPECT_EQ(canvas.selection().relationships, (std::vector<std::string> { "go" }));
    EXPECT_EQ(selected, (std::vector<std::string> { "go" }));
    // Select-all and a band round the whole drawing pick it too.
    canvas.select_all();
    EXPECT_EQ(canvas.selection().relationships, (std::vector<std::string> { "go" }));
    canvas.escape();
    auto from = canvas.to_view(-50, -50);
    auto to = canvas.to_view(2000, 2000);
    canvas.press(from.x, from.y, 1, { });
    for (int i = 1; i <= 5; ++i) {
        canvas.drag(from.x + (to.x - from.x) * i / 5, from.y + (to.y - from.y) * i / 5, { });
    }
    canvas.release(to.x, to.y, { });
    EXPECT_EQ(canvas.selection().relationships, (std::vector<std::string> { "go" }));
    // Its label is edited where the source's part draws it.
    auto label = canvas.label_point("go");
    ASSERT_TRUE(label);
    std::optional<Edit> edit;
    canvas.press(label->x, label->y, 2, { }, &edit);
    ASSERT_TRUE(edit);
    EXPECT_EQ(edit->id, "go");
    EXPECT_TRUE(edit->relationship);
}

/// A fixed view with a port on `b` (14 units square, centred on b's east edge at 400, 25).
constexpr const char* kPortSource = R"(model {
  a = process "A"
  b = component "B" {
    http = port "HTTP"
    grpc = port "gRPC"
  }
  c = process "C"
  a -> c
  c -> b.http
}

view v {
  include *
  layout fixed
  pin a at 0, 0 size 100, 50
  pin b at 300, 0 size 100, 50
  pin c at 0, 200 size 100, 50
  style b.http { side east }
  style b.grpc { side south }
}
)";

/// A canvas showing kPortSource, logging reconnects as "<line> <end's element>".
struct PortCanvasTest : ::testing::Test {
    dd::editor::Session session { kPortSource };
    Canvas canvas;
    std::vector<std::string> log;

    void SetUp() override
    {
        auto r = session.render("v");
        ASSERT_TRUE(r);
        canvas.show(*r);
        canvas.callbacks.reconnected
            = [&](const std::string& id, dd::editor::End, const std::string& element) {
                  log.push_back(id + " " + element);
              };
    }
    /// Drags `end` of `line` to `to`; what it reconnected to, or "" when nothing.
    std::string drop(const std::string& line, dd::editor::End end, dd::Point to)
    {
        canvas.set_selection({ { }, { line } });
        auto from = canvas.end_point(end);
        EXPECT_TRUE(from);
        if (!from) {
            return "";
        }
        auto before = log.size();
        canvas.press(from->x, from->y, 1, { });
        canvas.drag(from->x + 40, from->y + 40, { }); // past the drag threshold, then to `to`
        canvas.drag(to.x, to.y, { });
        canvas.release(to.x, to.y, { });
        return log.size() > before ? log.back() : "";
    }
    [[nodiscard]] dd::Point center(const std::string& id) const
    {
        return canvas.center_of(id).value_or(dd::Point { });
    }
};

TEST_F(PortCanvasTest, DroppingAnEndOnAPortAttachesItToThePort)
{
    ASSERT_TRUE(canvas.center_of("b.http"));
    EXPECT_EQ(drop("a->c", dd::editor::End::Target, center("b.http")), "a->c b.http");
    // A port is small: a drop just beside it, on its owner or off it, takes it too.
    auto port = center("b.http");
    EXPECT_EQ(drop("a->c", dd::editor::End::Target, { port.x - 10, port.y }), "a->c b.http");
    EXPECT_EQ(drop("a->c", dd::editor::End::Target, { port.x + 10, port.y + 3 }), "a->c b.http");
    // Away from the ports, the owner.
    auto b = center("b");
    EXPECT_EQ(drop("a->c", dd::editor::End::Target, { b.x - 30, b.y }), "a->c b");
}

TEST_F(PortCanvasTest, AnEndOnAPortMovesToAnotherPortButStaysWhenDroppedOnItsOwner)
{
    EXPECT_EQ(drop("c->b.http", dd::editor::End::Target, center("b.grpc")), "c->b.http b.grpc");
    auto b = center("b");
    EXPECT_EQ(drop("c->b.http", dd::editor::End::Target, { b.x - 30, b.y }), "");
    EXPECT_EQ(drop("c->b.http", dd::editor::End::Target, center("b.http")), "");
}

TEST_F(PortCanvasTest, AnEndCannotGoOnThePortsOfTheOtherEndsElement)
{
    // c -> b.http: its source cannot go on b, nor on b's other port.
    EXPECT_EQ(drop("c->b.http", dd::editor::End::Source, center("b.grpc")), "");
    EXPECT_EQ(drop("c->b.http", dd::editor::End::Source, center("b")), "");
    EXPECT_EQ(drop("c->b.http", dd::editor::End::Source, center("a")), "c->b.http a");
}

TEST_F(PortCanvasTest, AClickOnAnEndBesideAPortMovesNothing)
{
    // A line into b from the east ends on b's east edge, where b.http sits.
    dd::editor::Session east { R"(model {
  b = component "B" {
    http = port "HTTP"
  }
  a = process "A"
  a -> b
}

view v {
  include *
  layout fixed
  pin b at 0, 0 size 100, 50
  pin a at 300, 0 size 100, 50
  style b.http { side east }
}
)" };
    auto r = east.render("v");
    ASSERT_TRUE(r);
    canvas.show(*r);
    canvas.set_selection({ { }, { "a->b" } });
    auto end = canvas.end_point(dd::editor::End::Target);
    ASSERT_TRUE(end);
    canvas.press(end->x, end->y, 1, { });
    canvas.release(end->x, end->y, { });
    EXPECT_TRUE(log.empty());
    // Nor does one whose pointer moves a pixel or two, as a mouse does.
    canvas.press(end->x, end->y, 1, { });
    canvas.drag(end->x + 2, end->y + 1, { });
    canvas.release(end->x + 2, end->y + 1, { });
    EXPECT_TRUE(log.empty());
    // A drag onto the port does take it.
    EXPECT_EQ(drop("a->b", dd::editor::End::Target, center("b.http")), "a->b b.http");
}

namespace {

    constexpr const char* kContainers = R"(model {
  shop = system "Shop" {
    web = container "Web app"
    db = database "Orders"
    door = port
  }
  edge = system "Edge" {
    cdn = container "CDN"
  }
  loose = person "Loose"
}

view main {
  include *
  layout fixed
  pin shop at 0, 0 size 320, 200
  pin shop.web at 30, 60 size 110, 60
  pin shop.db at 180, 60 size 110, 60
  pin edge at 420, 0 size 320, 240
  pin edge.cdn at 450, 60 size 110, 60
  pin loose at 0, 400
}
)";

    /// A canvas on kContainers that logs drops and reparents.
    struct ReparentTest : ::testing::Test {
        dd::editor::Session session { kContainers };
        Canvas canvas;
        std::vector<std::string> log;

        void SetUp() override
        {
            auto r = session.render("main");
            ASSERT_TRUE(r);
            canvas.show(*r);
            canvas.callbacks.dropped
                = [&](const std::string& id, const dd::Box&, bool) { log.push_back("drop " + id); };
            canvas.callbacks.reparented
                = [&](const std::string& id, const std::string& parent, const dd::Box&, bool) {
                      log.push_back("reparent " + id + " into " + (parent.empty() ? "-" : parent));
                  };
        }

        /// Drags `id` by (dx, dy) diagram units from its middle (center_of is in view coordinates).
        void drag(const std::string& id, double dx, double dy)
        {
            auto c = canvas.center_of(id);
            ASSERT_TRUE(c);
            const double scale = 1 / canvas.units_per_pixel();
            const dd::Point a = *c;
            const dd::Point b { c->x + dx * scale, c->y + dy * scale };
            canvas.press(a.x, a.y, 1, { });
            for (int i = 1; i <= 5; ++i) {
                canvas.drag(a.x + (b.x - a.x) * i / 5, a.y + (b.y - a.y) * i / 5, { });
            }
            canvas.release(b.x, b.y, { });
        }
    };

    TEST_F(ReparentTest, DropOverAnotherContainerMovesIntoIt)
    {
        drag("shop.web", 430, 80);
        EXPECT_EQ(log, std::vector<std::string> { "reparent shop.web into edge" });
    }

    TEST_F(ReparentTest, DropOffItsContainerTakesItOut)
    {
        drag("shop.web", 0, 300);
        EXPECT_EQ(log, std::vector<std::string> { "reparent shop.web into -" });
    }

    TEST_F(ReparentTest, DropInsideItsOwnContainerOnlyMovesIt)
    {
        drag("shop.web", 20, 60);
        EXPECT_EQ(log, std::vector<std::string> { "drop shop.web" });
    }

    TEST_F(ReparentTest, ATopLevelBoxGoesIntoAContainerAndAContainerNotIntoItself)
    {
        drag("loose", 500, -330);
        EXPECT_EQ(log, std::vector<std::string> { "reparent loose into edge" });
        // The pointer over the container's own child: still no container to go into but its own.
        EXPECT_EQ(canvas.reparent_target("shop", { 85, 90 }), std::nullopt);
        EXPECT_EQ(canvas.reparent_target("shop.door", { 500, 100 }), std::nullopt); // a port stays
    }

    TEST_F(ReparentTest, OverlayNamesTheContainer)
    {
        const auto a = *canvas.center_of("shop.web");
        const double scale = 1 / canvas.units_per_pixel();
        const dd::Point b { a.x + 430 * scale, a.y + 80 * scale };
        canvas.press(a.x, a.y, 1, { });
        canvas.drag(b.x, b.y, { });
        bool named = false;
        for (const auto& item : canvas.overlay().items) {
            if (item.kind == dd::draw::Item::Label && item.text.content == "into edge") {
                named = true;
            }
        }
        EXPECT_TRUE(named);
    }

} // namespace

namespace {

    TEST(ReparentAdornment, AnAdornmentOnlyMovesAndItsParentTakesNothing)
    {
        dd::editor::Session session(R"(model {
  comp = process "Component" style "whiteSpace=wrap" prop "drawio.id" "2" {
    icon = process "" shape module style "anchor=1,0;anchorOffset=-27,7" prop "drawio.id" "3"
  }
  other = process "Other"
}

view v {
  include *
  layout fixed
  pin comp at 170, 180 size 180, 90
  size comp.icon 20, 20
  pin other at 600, 180
}
)");
        auto r = session.render("v");
        ASSERT_TRUE(r);
        Canvas canvas;
        canvas.show(*r);
        canvas.callbacks.reparented
            = [](const std::string&, const std::string&, const dd::Box&, bool) { };
        // The icon dragged far off its box, and another box dropped on the box with the icon.
        EXPECT_EQ(canvas.reparent_target("comp.icon", { 700, 600 }), std::nullopt);
        EXPECT_EQ(canvas.reparent_target("other", { 260, 225 }), std::nullopt);
    }

} // namespace

using dd::canvas::AccessibleItem;

namespace {

    const AccessibleItem* find_item(const std::vector<AccessibleItem>& items,
        AccessibleItem::Kind kind, const std::string& id = "", std::size_t corner = 0)
    {
        auto it = std::find_if(items.begin(), items.end(), [&](const AccessibleItem& i) {
            return i.kind == kind && i.id == id && i.corner == corner;
        });
        return it == items.end() ? nullptr : &*it;
    }

} // namespace

TEST_F(CanvasTest, AccessibleItemsAreTheElementsAndLinesWherePressesTakeThem)
{
    const auto items = canvas.accessible_items();
    ASSERT_EQ(items.size(), 4u); // three elements, one line, no handles
    for (const char* id : { "user", "shop", "db" }) {
        const auto* item = find_item(items, AccessibleItem::Kind::Element, id);
        ASSERT_TRUE(item) << id;
        EXPECT_EQ(item->name, std::string("name of ") + id);
        EXPECT_FALSE(item->selected);
        EXPECT_GT(item->bounds.width, 0);
        EXPECT_GT(item->bounds.height, 0);
        const auto c = item->bounds.center();
        EXPECT_NEAR(c.x, center(id).x, 1e-9);
        EXPECT_NEAR(c.y, center(id).y, 1e-9);
    }
    const auto* line = find_item(items, AccessibleItem::Kind::Line, "user->shop");
    ASSERT_TRUE(line);
    EXPECT_EQ(line->name, "browses");
    const auto at = canvas.label_point("user->shop");
    ASSERT_TRUE(at);
    EXPECT_NEAR(line->bounds.center().x, at->x, 1e-9);
    EXPECT_NEAR(line->bounds.center().y, at->y, 1e-9);
    // A press in the line's middle takes it.
    click(line->bounds.center());
    EXPECT_EQ(log.back(), "select user->shop");
}

TEST_F(CanvasTest, AccessibleItemsShowTheSelectionsHandles)
{
    click(center("shop"));
    auto items = canvas.accessible_items();
    const auto* shop = find_item(items, AccessibleItem::Kind::Element, "shop");
    const auto* db = find_item(items, AccessibleItem::Kind::Element, "db");
    ASSERT_TRUE(shop && db);
    EXPECT_TRUE(shop->selected);
    EXPECT_FALSE(db->selected);
    const auto corners = canvas.resize_points();
    ASSERT_EQ(corners.size(), 4u);
    for (std::size_t i = 0; i < corners.size(); ++i) {
        const auto* corner = find_item(items, AccessibleItem::Kind::Corner, "", i);
        ASSERT_TRUE(corner) << i;
        EXPECT_NEAR(corner->bounds.center().x, corners[i].x, 1e-9);
        EXPECT_NEAR(corner->bounds.center().y, corners[i].y, 1e-9);
    }
    EXPECT_TRUE(find_item(items, AccessibleItem::Kind::RotateHandle));
    EXPECT_FALSE(find_item(items, AccessibleItem::Kind::SourceEnd));
    // Dragging the connect handle from its middle to another element connects them.
    const auto* handle = find_item(items, AccessibleItem::Kind::ConnectHandle);
    ASSERT_TRUE(handle);
    const auto from = handle->bounds.center();
    EXPECT_NEAR(from.x, canvas.handle_point()->x, 1e-9);
    drag(from, center("db"));
    EXPECT_EQ(log.back(), "connect shop db");

    // A selected line has its two ends, and no element handles.
    click(*canvas.label_point("user->shop"));
    items = canvas.accessible_items();
    const auto* line = find_item(items, AccessibleItem::Kind::Line, "user->shop");
    ASSERT_TRUE(line);
    EXPECT_TRUE(line->selected);
    EXPECT_FALSE(find_item(items, AccessibleItem::Kind::ConnectHandle));
    EXPECT_FALSE(find_item(items, AccessibleItem::Kind::Corner));
    const auto* target = find_item(items, AccessibleItem::Kind::TargetEnd);
    ASSERT_TRUE(target);
    ASSERT_TRUE(find_item(items, AccessibleItem::Kind::SourceEnd));
    EXPECT_NEAR(target->bounds.center().x, canvas.end_point(dd::editor::End::Target)->x, 1e-9);
}

TEST_F(CanvasTest, AccessibleItemsFollowTheZoomAndAreGoneWhenCleared)
{
    const auto first = canvas.accessible_items();
    const auto* before = find_item(first, AccessibleItem::Kind::Element, "db");
    ASSERT_TRUE(before);
    const dd::Box at_one = before->bounds;
    canvas.set_zoom(2);
    const auto items = canvas.accessible_items();
    const auto* after = find_item(items, AccessibleItem::Kind::Element, "db");
    ASSERT_TRUE(after);
    EXPECT_NEAR(after->bounds.width, at_one.width * 2, 1e-9);
    EXPECT_NEAR(after->bounds.x, at_one.x * 2, 1e-9);
    canvas.clear();
    EXPECT_TRUE(canvas.accessible_items().empty());
}

// ── Groups ──

constexpr const char* kGroupSource = R"(model {
  user = person "Customer"
  group "Backend" {
    api = container "API"
    db = database "Orders"
  }
  shop = system "Shop" {
    group "Inner" {
      web = container "Web"
    }
  }
  user -> api "calls"
  api -> db "reads"
}

view main {
  include *
  layout layered direction down
}
)";

struct GroupCanvasTest : ::testing::Test {
    dd::editor::Session session { kGroupSource };
    Canvas canvas;
    std::vector<std::string> log;

    void SetUp() override
    {
        auto r = session.render("main");
        ASSERT_TRUE(r);
        canvas.show(*r);
        canvas.callbacks.selected = [&](const dd::editor::Selection& s) {
            std::string line = "select";
            for (const auto& e : s.elements) {
                line += " " + e;
            }
            for (const auto& e : s.relationships) {
                line += " " + e;
            }
            for (const auto& g : s.groups) {
                line += " group " + g;
            }
            log.push_back(line);
        };
        canvas.callbacks.moved = [&](const std::vector<std::string>& ids, const dd::Point&) {
            std::string line = "move";
            for (const auto& id : ids) {
                line += " " + id;
            }
            log.push_back(line);
        };
        canvas.callbacks.dropped
            = [&](const std::string& id, const dd::Box&, bool) { log.push_back("drop " + id); };
        canvas.callbacks.deleted = [&](const dd::editor::Selection& s) {
            std::string line = "delete";
            for (const auto& e : s.elements) {
                line += " " + e;
            }
            for (const auto& g : s.groups) {
                line += " group " + g;
            }
            log.push_back(line);
        };
    }

    /// A point in the group's box, off everything drawn in it: just inside its bottom-left corner.
    dd::Point empty_in(const std::string& group)
    {
        const dd::Box* b = canvas.group_box(group);
        EXPECT_TRUE(b);
        if (!b) {
            return { };
        }
        return canvas.to_view(b->x + 3, b->y + b->height - 3);
    }
    void click(dd::Point p, Modifiers m = { })
    {
        canvas.press(p.x, p.y, 1, m);
        canvas.release(p.x, p.y, m);
    }
};

TEST_F(GroupCanvasTest, AClickInAGroupOffItsElementsSelectsTheGroup)
{
    ASSERT_TRUE(canvas.group_box("Backend"));
    click(empty_in("Backend"));
    EXPECT_EQ(log.back(), "select group Backend");
    EXPECT_EQ(canvas.selection().groups, (std::vector<std::string> { "Backend" }));
    // An element in it still wins.
    click(*canvas.center_of("api"));
    EXPECT_EQ(log.back(), "select api");
    // Shift adds the group to the element, and takes it out again.
    click(empty_in("Backend"), { .shift = true });
    EXPECT_EQ(log.back(), "select api group Backend");
    click(empty_in("Backend"), { .toggle = true });
    EXPECT_EQ(log.back(), "select api");
}

TEST_F(GroupCanvasTest, AGroupInAContainerWinsOverTheContainer)
{
    ASSERT_TRUE(canvas.group_box("shop/Inner"));
    click(empty_in("shop/Inner"));
    EXPECT_EQ(log.back(), "select group shop/Inner");
    // Off the group, in the container, the container is selected.
    const dd::Box* inner = canvas.group_box("shop/Inner");
    auto c = canvas.center_of("shop");
    ASSERT_TRUE(c);
    const auto box = session.render("main")->geometry.nodes.find("shop");
    ASSERT_TRUE(box);
    ASSERT_GT(inner->x, box->x + 3);
    click(canvas.to_view(box->x + 2, box->y + box->height - 2));
    EXPECT_EQ(log.back(), "select shop");
}

TEST_F(GroupCanvasTest, ASelectedGroupIsOutlinedAndHasNoHandles)
{
    const auto before = canvas.overlay().items.size();
    click(empty_in("Backend"));
    EXPECT_EQ(canvas.overlay().items.size(), before + 1);
    EXPECT_TRUE(canvas.resize_points().empty());
    EXPECT_FALSE(canvas.rotate_point());
    EXPECT_FALSE(canvas.handle_point());
}

TEST_F(GroupCanvasTest, DraggingAGroupMovesWhatIsDrawnInIt)
{
    auto from = empty_in("Backend");
    canvas.press(from.x, from.y, 1, { });
    canvas.drag(from.x + 20, from.y + 10, { });
    canvas.drag(from.x + 40, from.y + 20, { });
    canvas.release(from.x + 40, from.y + 20, { });
    EXPECT_EQ(log.back(), "move api db");
}

TEST_F(GroupCanvasTest, DraggingAGroupWithItsContainerSelectedCarriesBoth)
{
    click(*canvas.center_of("user"));
    click(empty_in("Backend"), { .shift = true });
    auto from = empty_in("Backend");
    canvas.press(from.x, from.y, 1, { });
    canvas.drag(from.x + 40, from.y + 20, { });
    canvas.release(from.x + 40, from.y + 20, { });
    EXPECT_EQ(log.back(), "move user api db");
    // Dragging the element carries the group's too.
    auto u = *canvas.center_of("user");
    canvas.press(u.x, u.y, 1, { });
    canvas.drag(u.x + 40, u.y + 20, { });
    canvas.release(u.x + 40, u.y + 20, { });
    EXPECT_EQ(log.back(), "move user api db");
}

TEST_F(GroupCanvasTest, ABandAndSelectAllTakeGroupsAndDeleteReportsThem)
{
    const dd::Box* b = canvas.group_box("Backend");
    ASSERT_TRUE(b);
    // From below its bottom-right corner: the line into it comes in at the top.
    auto a = canvas.to_view(b->x + b->width + 2, b->y + b->height + 2),
         z = canvas.to_view(b->x - 2, b->y - 2);
    canvas.press(a.x, a.y, 1, { });
    canvas.drag(z.x, z.y, { });
    canvas.release(z.x, z.y, { });
    EXPECT_EQ(log.back(), "select api db api->db group Backend");
    canvas.select_all();
    EXPECT_EQ(canvas.selection().groups, (std::vector<std::string> { "Backend", "shop/Inner" }));
    click(empty_in("Backend"));
    EXPECT_TRUE(canvas.delete_selection());
    EXPECT_EQ(log.back(), "delete group Backend");
}

TEST_F(GroupCanvasTest, GroupsAreAccessibleItems)
{
    click(empty_in("Backend"));
    const auto items = canvas.accessible_items();
    auto it = std::find_if(items.begin(), items.end(), [](const auto& i) {
        return i.kind == dd::canvas::AccessibleItem::Kind::Group && i.id == "Backend";
    });
    ASSERT_NE(it, items.end());
    EXPECT_EQ(it->name, "Backend");
    EXPECT_TRUE(it->selected);
    // Its middle is the group's press point, which selects it (the box's middle is on a member).
    click({ }, { });
    const dd::Point at = it->bounds.center();
    EXPECT_NEAR(at.x, canvas.group_point("Backend")->x, 1e-9);
    EXPECT_NEAR(at.y, canvas.group_point("Backend")->y, 1e-9);
    click(at);
    EXPECT_EQ(log.back(), "select group Backend");
    click(*canvas.group_point("shop/Inner"));
    EXPECT_EQ(log.back(), "select group shop/Inner");
    // The points still press the group at another zoom.
    canvas.set_zoom(2);
    click(*canvas.group_point("Backend"));
    EXPECT_EQ(log.back(), "select group Backend");
}

TEST_F(GroupCanvasTest, TheSelectionKeepsAGroupWhileItIsDrawn)
{
    click(empty_in("Backend"));
    auto r = session.render("main");
    ASSERT_TRUE(r);
    canvas.show(*r);
    EXPECT_EQ(canvas.selection().groups, (std::vector<std::string> { "Backend" }));
}

constexpr const char* kDecorationSource = R"(model {
  api = container "API"
  db = container "DB"
  web = container "Web"
  api -> db "reads"
}

view main {
  include *
  layout layered direction down
  note memo "Cache for 5 minutes" right of api
  text "Title"
  box pci "PCI" around api db
  box free "Free" at 400, 300 size 120, 80
  legend below db
}
)";

struct DecorationCanvasTest : ::testing::Test {
    dd::editor::Session session { kDecorationSource };
    Canvas canvas;
    std::vector<std::string> log;

    void SetUp() override
    {
        auto r = session.render("main");
        ASSERT_TRUE(r);
        canvas.show(*r);
        canvas.callbacks.selected = [&](const dd::editor::Selection& s) {
            std::string line = "select";
            for (const auto& e : s.elements) {
                line += " " + e;
            }
            for (const auto& e : s.relationships) {
                line += " " + e;
            }
            for (auto d : s.decorations) {
                line += " decoration " + std::to_string(d);
            }
            log.push_back(line);
        };
        canvas.callbacks.decoration_moved = [&](std::size_t d, const dd::Point& at) {
            log.push_back("move decoration " + std::to_string(d) + " to "
                + std::to_string(std::lround(at.x)) + "," + std::to_string(std::lround(at.y)));
        };
        canvas.callbacks.dropped
            = [&](const std::string& id, const dd::Box&, bool) { log.push_back("drop " + id); };
        canvas.callbacks.deleted = [&](const dd::editor::Selection& s) {
            std::string line = "delete";
            for (const auto& e : s.elements) {
                line += " " + e;
            }
            for (auto d : s.decorations) {
                line += " decoration " + std::to_string(d);
            }
            log.push_back(line);
        };
    }

    void click(dd::Point p, Modifiers m = { })
    {
        canvas.press(p.x, p.y, 1, m);
        canvas.release(p.x, p.y, m);
    }
    void drag(dd::Point from, double dx, double dy, Modifiers m = { })
    {
        canvas.press(from.x, from.y, 1, m);
        canvas.drag(from.x + dx / 2, from.y + dy / 2, m);
        canvas.drag(from.x + dx, from.y + dy, m);
        canvas.release(from.x + dx, from.y + dy, m);
    }
    static std::string at(double x, double y)
    {
        return std::to_string(std::lround(x)) + "," + std::to_string(std::lround(y));
    }
};

TEST_F(DecorationCanvasTest, AClickOnANoteTextOrLegendSelectsIt)
{
    for (std::size_t d : { 0U, 1U, 4U }) {
        auto p = canvas.decoration_point(d);
        ASSERT_TRUE(p) << d;
        click(*p);
        EXPECT_EQ(log.back(), "select decoration " + std::to_string(d));
    }
    // Shift adds an element to the note, and Command/Ctrl takes the note out again.
    click(*canvas.decoration_point(0));
    click(*canvas.center_of("web"), { .shift = true });
    EXPECT_EQ(log.back(), "select web decoration 0");
    click(*canvas.decoration_point(0), { .toggle = true });
    EXPECT_EQ(log.back(), "select web");
}

TEST_F(DecorationCanvasTest, ABoxIsSelectedOffWhatItFrames)
{
    // Inside the box around api and db, off both: the box.
    auto p = canvas.decoration_point(2);
    ASSERT_TRUE(p);
    click(*p);
    EXPECT_EQ(log.back(), "select decoration 2");
    // What it frames still wins.
    click(*canvas.center_of("api"));
    EXPECT_EQ(log.back(), "select api");
    const dd::Box* free = canvas.decoration_box(3);
    ASSERT_TRUE(free);
    click(canvas.to_view(free->x + free->width / 2, free->y + free->height / 2));
    EXPECT_EQ(log.back(), "select decoration 3");
}

TEST_F(DecorationCanvasTest, ASelectedDecorationIsOutlinedAndHasNoHandles)
{
    const auto before = canvas.overlay().items.size();
    click(*canvas.decoration_point(0));
    EXPECT_EQ(canvas.overlay().items.size(), before + 1);
    EXPECT_TRUE(canvas.resize_points().empty());
    EXPECT_FALSE(canvas.rotate_point());
    EXPECT_FALSE(canvas.handle_point());
}

TEST_F(DecorationCanvasTest, DraggingANoteReportsWhereItLands)
{
    ASSERT_TRUE(canvas.decoration_box(0));
    const dd::Box box = *canvas.decoration_box(0);
    const double scale = 1 / canvas.units_per_pixel();
    drag(*canvas.decoration_point(0), 40 * scale, 20 * scale);
    EXPECT_EQ(log.back(), "move decoration 0 to " + at(box.x + 40, box.y + 20));
    // On the grid, with one shown.
    canvas.set_grid(50);
    drag(*canvas.decoration_point(0), 40 * scale, 20 * scale);
    EXPECT_EQ(log.back(),
        "move decoration 0 to "
            + at(std::round((box.x + 40) / 50) * 50, std::round((box.y + 20) / 50) * 50));
}

TEST_F(DecorationCanvasTest, ABoxAroundElementsDoesNotMoveADragInItDrawsABand)
{
    // From inside the box around api and db, a band over api's box selects api.
    const dd::Box* pci = canvas.decoration_box(2);
    const auto api = session.render("main")->geometry.nodes.find("api");
    ASSERT_TRUE(pci && api);
    const auto from = canvas.to_view(pci->x + 2, pci->y + 2);
    const auto to = canvas.to_view(api->x + api->width + 2, api->y + api->height + 2);
    canvas.press(from.x, from.y, 1, { });
    canvas.drag((from.x + to.x) / 2, (from.y + to.y) / 2, { });
    canvas.drag(to.x, to.y, { });
    canvas.release(to.x, to.y, { });
    EXPECT_EQ(log.back(), "select api");
    // Without a drag it selects the box.
    click(*canvas.decoration_point(2));
    EXPECT_EQ(log.back(), "select decoration 2");
    // With Shift the band adds what it encloses, and leaves the box as it was: out of the
    // selection when it was out, in when it was in.
    click(*canvas.center_of("web"));
    auto band = [&](Modifiers m) {
        canvas.press(from.x, from.y, 1, m);
        canvas.drag((from.x + to.x) / 2, (from.y + to.y) / 2, m);
        canvas.drag(to.x, to.y, m);
        canvas.release(to.x, to.y, m);
    };
    band({ .shift = true });
    EXPECT_EQ(log.back(), "select web api");
    click(*canvas.decoration_point(2), { .shift = true });
    EXPECT_EQ(log.back(), "select web api decoration 2");
    band({ .toggle = true });
    EXPECT_EQ(log.back(), "select web api decoration 2");
    // A box at a place moves.
    const dd::Box* free = canvas.decoration_box(3);
    ASSERT_TRUE(free);
    drag(canvas.to_view(free->x + free->width / 2, free->y + free->height / 2), 30, 0);
    EXPECT_EQ(log.back().rfind("move decoration 3 to ", 0), 0U) << log.back();
}

TEST_F(DecorationCanvasTest, ABandAndSelectAllTakeDecorationsAndDeleteReportsThem)
{
    canvas.select_all();
    EXPECT_EQ(canvas.selection().decorations, (std::vector<std::size_t> { 0, 1, 2, 3, 4 }));
    canvas.escape();
    // A band round the free box alone.
    const dd::Box* free = canvas.decoration_box(3);
    ASSERT_TRUE(free);
    auto a = canvas.to_view(free->x + free->width + 5, free->y + free->height + 5);
    auto b = canvas.to_view(free->x - 5, free->y - 5);
    canvas.press(a.x, a.y, 1, { });
    canvas.drag(b.x, b.y, { });
    canvas.release(b.x, b.y, { });
    EXPECT_EQ(canvas.selection().decorations, (std::vector<std::size_t> { 3 }));
    EXPECT_TRUE(canvas.delete_selection());
    EXPECT_EQ(log.back(), "delete decoration 3");
}

TEST_F(DecorationCanvasTest, DecorationsAreAccessibleItems)
{
    click(*canvas.decoration_point(0));
    std::vector<std::string> names;
    for (const auto& item : canvas.accessible_items()) {
        if (item.kind == AccessibleItem::Kind::Decoration) {
            names.push_back(item.id + " " + item.name + (item.selected ? " (selected)" : ""));
            // A press in its middle takes it.
            const dd::Point mid = item.bounds.center();
            EXPECT_EQ(canvas.hit(canvas.to_user(mid.x, mid.y)).decoration, std::stoul(item.id))
                << item.id;
        }
    }
    EXPECT_EQ(names,
        (std::vector<std::string> {
            "0 Cache for 5 minutes (selected)", "1 Title", "2 PCI", "3 Free", "4 Legend" }));
}

TEST_F(DecorationCanvasTest, TheSelectionKeepsADecorationWhileItIsDrawn)
{
    click(*canvas.decoration_point(4));
    auto r = session.render("main");
    ASSERT_TRUE(r);
    canvas.show(*r);
    EXPECT_EQ(canvas.selection().decorations, (std::vector<std::size_t> { 4 }));
    dd::editor::Session other {
        "model {\n  a = container \"A\"\n}\n\nview main {\n  include *\n}\n"
    };
    auto bare = other.render("main");
    ASSERT_TRUE(bare);
    canvas.show(*bare);
    EXPECT_TRUE(canvas.selection().decorations.empty());
}

TEST_F(DecorationCanvasTest, ADecorationIsNotKeptForAnotherOneAtItsIndex)
{
    // An index means something in its own view only: another view's note 0 is not the one chosen.
    dd::editor::Session two { std::string(kDecorationSource)
        + "\nview other {\n  include *\n  note \"Elsewhere\"\n}\n" };
    canvas.show(*two.render("main"));
    click(*canvas.decoration_point(0));
    ASSERT_EQ(canvas.selection().decorations, (std::vector<std::size_t> { 0 }));
    canvas.show(*two.render("other"));
    EXPECT_TRUE(canvas.selection().decorations.empty());
    // Nor is a note the text puts at its index; a drag (the same note, moved) keeps it.
    canvas.show(*two.render("main"));
    click(*canvas.decoration_point(0));
    std::string moved = kDecorationSource;
    moved.replace(moved.find("right of api"), 12, "at 10, 10");
    dd::editor::Session after_drag { moved };
    canvas.show(*after_drag.render("main"));
    EXPECT_EQ(canvas.selection().decorations, (std::vector<std::size_t> { 0 }));
    std::string inserted = kDecorationSource;
    inserted.insert(inserted.find("  note memo"), "  note \"New\"\n");
    dd::editor::Session after_edit { inserted };
    canvas.show(*after_edit.render("main"));
    EXPECT_TRUE(canvas.selection().decorations.empty());
}

namespace {

    // The highlight drawn for the selected line `bend` from a to b, with `style` given to it.
    std::vector<dd::draw::Segment> highlight_of_bend(
        const std::string& style, const std::string& route, std::vector<dd::Point>* points)
    {
        dd::editor::Session session { R"(model {
  a = process "A"
  b = process "B"
  bend = a -> b "pays"
}

style bend {
)" + style + R"(
}

view main {
  include *
  layout fixed
  pin a at 0, 0
  pin b at 300, 200
)" + route + R"(
}
)" };
        auto r = session.render("main");
        EXPECT_TRUE(r) << (r ? "" : r.error().message);
        if (!r) {
            return { };
        }
        const auto* drawn = r->geometry.edges.find("bend");
        EXPECT_NE(drawn, nullptr);
        if (!drawn) {
            return { };
        }
        *points = drawn->points;
        Canvas canvas;
        canvas.show(*r);
        canvas.set_selection({ { }, { "bend" } });
        const auto overlay = canvas.overlay();
        return overlay.items.empty() ? std::vector<dd::draw::Segment> { }
                                     : overlay.items.front().path;
    }

    bool has_curve(const std::vector<dd::draw::Segment>& path)
    {
        return std::any_of(path.begin(), path.end(),
            [](const auto& s) { return s.op == dd::draw::Segment::Cubic; });
    }

    // Where `path` starts and ends.
    std::pair<dd::Point, dd::Point> ends_of(const std::vector<dd::draw::Segment>& path)
    {
        const auto& last = path.back();
        return { path.front().p[0], last.op == dd::draw::Segment::Cubic ? last.p[2] : last.p[0] };
    }

} // namespace

TEST(CanvasOverlay, ACurvedLinesHighlightFollowsItsCurve)
{
    std::vector<dd::Point> points;
    const auto path = highlight_of_bend("  curved true", "  route bend via 150, 30", &points);
    ASSERT_FALSE(path.empty());
    ASSERT_GE(points.size(), 2u);
    // The line is drawn as a curve through its bend, so its highlight is one too, not a polyline.
    EXPECT_TRUE(has_curve(path));
    const auto [start, end] = ends_of(path);
    EXPECT_NEAR(start.x, points.front().x, 0.5);
    EXPECT_NEAR(start.y, points.front().y, 0.5);
    EXPECT_NEAR(end.x, points.back().x, 0.5);
    EXPECT_NEAR(end.y, points.back().y, 0.5);
}

TEST(CanvasOverlay, AStraightLinesHighlightRunsAlongIt)
{
    std::vector<dd::Point> points;
    const auto path = highlight_of_bend("  stroke \"#336699\"", "", &points);
    ASSERT_FALSE(path.empty());
    ASSERT_GE(points.size(), 2u);
    EXPECT_FALSE(has_curve(path));
    const auto [start, end] = ends_of(path);
    EXPECT_NEAR(start.x, points.front().x, 0.5);
    EXPECT_NEAR(start.y, points.front().y, 0.5);
    EXPECT_NEAR(end.x, points.back().x, 0.5);
    EXPECT_NEAR(end.y, points.back().y, 0.5);
}

// A line drawn without a stroke has only its arrowhead and its label in the drawing; its highlight
// is still its route, not the arrowhead's art or the label's box.
TEST(CanvasOverlay, AnUnstrokedLinesHighlightIsItsRoute)
{
    for (const std::string style : { "  strokeWidth 0\n  curved true",
             "  stroke none\n  curved true", "  stroke none\n  endArrow none\n  curved true" }) {
        SCOPED_TRACE(style);
        std::vector<dd::Point> points;
        const auto path = highlight_of_bend(style, "  route bend via 150, 30", &points);
        ASSERT_FALSE(path.empty());
        ASSERT_GE(points.size(), 2u);
        EXPECT_FALSE(has_curve(path));
        ASSERT_EQ(path.size(), points.size());
        for (std::size_t k = 0; k < points.size(); ++k) {
            EXPECT_NEAR(path[k].p[0].x, points[k].x, 0.01);
            EXPECT_NEAR(path[k].p[0].y, points[k].y, 0.01);
        }
    }
}

} // namespace canvas_test

namespace canvas_test {

namespace {

    constexpr const char* kInterfaces = R"(use "uml@^1" as uml

model {
  shop = uml:component "Shop"
  bank = uml:component "Bank"
  pay = uml:interface "Pay"
  need = uml:interface "Payment"
  bank -[uml:provides]-> pay
  shop -[uml:requires]-> need
}

view main {
  include *
  layout fixed
  pin shop at 0, 0 size 120, 60
  pin bank at 400, 0 size 120, 60
  pin pay at 300, 200
  pin need at 60, 200
}
)";

} // namespace

TEST(InterfaceJoin, ASocketDraggedOntoABallJoinsIt)
{
    // The uml library's art, as a host gives it: it says which interfaces are drawn as balls.
    dd::editor::Session session { kInterfaces,
        [](const dd::Model& m) { return dd::test::builtin_art(m); } };
    auto r = session.render("main");
    ASSERT_TRUE(r);
    EXPECT_EQ(dd::editor::joinable_interfaces(*r),
        (std::set<std::string, std::less<>> { "need", "pay" }));
    Canvas canvas;
    canvas.show(*r);
    std::vector<std::string> log;
    canvas.callbacks.dropped
        = [&](const std::string& id, const dd::Box&, bool) { log.push_back("drop " + id); };
    canvas.callbacks.reparented = [&](const std::string& id, const std::string&, const dd::Box&,
                                      bool) { log.push_back("reparent " + id); };
    canvas.callbacks.joined = [&](const std::string& dropped, const std::string& onto) {
        log.push_back("join " + dropped + " onto " + onto);
    };
    auto drag = [&](const std::string& from, dd::Point to) {
        auto a = canvas.center_of(from);
        ASSERT_TRUE(a);
        canvas.press(a->x, a->y, 1, { });
        for (int i = 1; i <= 5; ++i) {
            canvas.drag(a->x + (to.x - a->x) * i / 5, a->y + (to.y - a->y) * i / 5, { });
        }
        canvas.release(to.x, to.y, { });
    };
    auto pay = canvas.center_of("pay");
    ASSERT_TRUE(pay);
    drag("need", *pay);
    // A component is no interface: dragged onto a ball, it is only dropped there.
    drag("shop", *pay);
    EXPECT_EQ(log, (std::vector<std::string> { "join need onto pay", "drop shop" }));
}

} // namespace canvas_test
