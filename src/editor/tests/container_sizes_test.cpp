// A container's `size` that does nothing: an edit on the canvas leaves none that it made so.

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "diadraw/editor/editor.hpp"
#include "helpers.hpp"

namespace container_sizes_test {

using namespace dd;
using dd::editor::Session;

namespace {

    /// Views `v` and `w` of a container with one child and a box beside it, the bodies' lines
    /// given.
    std::string shop(const std::string& lines, const std::string& other = "")
    {
        return R"(model {
  shop = system "Shop" {
    web = container "Web"
  }
  pay = system "Payments"
  shop -> pay
}

view v {
  include *
)" + lines + "}\n\nview w {\n  include *\n"
            + other + "}\n";
    }

    std::vector<LayoutHint> unmet(Session& session, std::string_view view = "v")
    {
        return test::ok(session.render(view)).geometry.ignored_hints;
    }

    std::vector<LayoutHint> hints(const Session& session, std::string_view view)
    {
        const View* found = session.model().views.find(view);
        if (!found) {
            ADD_FAILURE() << "no view " << view;
            return { };
        }
        return found->hints;
    }

    Box box(Session& session, std::string_view id)
    {
        const Geometry g = test::ok(session.render("v")).geometry;
        const Box* found = g.nodes.find(id);
        if (!found) {
            ADD_FAILURE() << id << " is not drawn";
            return { };
        }
        return *found;
    }

} // namespace

TEST(ContainerSizes, AResizeBelowTheContentWritesNoSize)
{
    for (const std::string layout : { "layered", "tree", "grid", "radial", "force", "fixed" }) {
        SCOPED_TRACE(layout);
        const std::string head = "  layout " + layout + "\n";
        Session plain(shop(head));
        const std::string before = plain.source();
        const Box own = box(plain, "shop");
        int changes = 0;
        plain.set_listener([&](const auto&) { ++changes; });
        if (layout != "fixed") { // there a resize pins the box, which takes the size as it is
            auto none = plain.resize("v", "shop", { own.x, own.y, 30, 20 });
            ASSERT_TRUE(none);
            EXPECT_FALSE(*none);
            EXPECT_EQ(plain.source(), before);
            EXPECT_EQ(changes, 0);
        }

        // A size it had goes, as fitting it would do; one that says something stays.
        Session sized(shop(head + "  size shop 500, 400\n"));
        const Box large = box(sized, "shop");
        ASSERT_TRUE(test::ok(sized.resize("v", "shop", { large.x, large.y, 520, 20 })));
        EXPECT_TRUE(unmet(sized).empty());
        if (layout == "fixed") {
            continue;
        }
        EXPECT_TRUE(test::contains(sized.source(), "size shop 520, 20\n")) << sized.source();
        changes = 0;
        sized.set_listener([&](const auto&) { ++changes; });
        ASSERT_TRUE(test::ok(sized.resize("v", "shop", { large.x, large.y, 30, 20 })));
        EXPECT_EQ(sized.source(), before);
        EXPECT_EQ(changes, 1);
        EXPECT_TRUE(unmet(sized).empty());
    }
}

TEST(ContainerSizes, ASizeTheContentOutgrowsGoesWithTheSameEdit)
{
    for (const std::string layout : { "layered", "tree", "grid", "radial", "force" }) {
        SCOPED_TRACE(layout);
        const std::string head = "  layout " + layout + "\n";
        Session session(shop(head + "  size shop 240, 180\n  size web 90, 60\n"));
        ASSERT_TRUE(unmet(session).empty());
        // Larger, but in the room there is.
        ASSERT_TRUE(test::ok(session.resize("v", "shop.web", { 0, 0, 130, 70 })));
        EXPECT_TRUE(test::contains(session.source(), "size shop 240, 180\n")) << session.source();
        const std::string before = session.source();
        std::vector<std::string> undo;
        session.set_listener([&](const editor::SessionEvent& e) { undo.emplace_back(e.before); });
        ASSERT_TRUE(test::ok(session.resize("v", "shop.web", { 0, 0, 400, 300 })));
        EXPECT_TRUE(unmet(session).empty());
        EXPECT_FALSE(test::contains(session.source(), "size shop ")) << session.source();
        EXPECT_TRUE(test::contains(session.source(), "web 400, 300\n")) << session.source();
        ASSERT_EQ(undo, std::vector { before }); // one change, which one undo takes back
    }
}

TEST(ContainerSizes, WhatIsAddedOrMovedIntoAContainerCanOutgrowIt)
{
    const std::string size = "  size shop 170, 110\n";
    for (const std::string edit : { "add", "move" }) {
        SCOPED_TRACE(edit);
        Session session(shop(size, size));
        ASSERT_TRUE(unmet(session, "w").empty());
        ASSERT_TRUE(unmet(session).empty());
        if (edit == "add") {
            Element more;
            more.id = "shop.more";
            more.kind = "container";
            more.name = "More";
            more.parent = "shop";
            ASSERT_TRUE(session.apply(op::AddElement { more }));
        } else {
            ASSERT_TRUE(test::ok(session.reparent("v", "pay", "shop")));
        }
        EXPECT_TRUE(unmet(session).empty());
        EXPECT_TRUE(hints(session, "v").empty()) << session.source();
        // Only the view on the canvas: another view's text does not change behind one's back.
        EXPECT_EQ(hints(session, "w").size(), 1U) << session.source();
    }
}

TEST(ContainerSizes, OneTypedTooSmallStaysAndIsReported)
{
    const std::string size = "  size shop 30, 20\n";
    for (const bool drawn : { true, false }) {
        SCOPED_TRACE(drawn ? "drawn" : "typed since the view was drawn");
        Session session(drawn ? shop(size) : shop(""));
        unmet(session);
        if (!drawn) {
            session.set_source(shop(size));
        }
        ASSERT_TRUE(test::ok(session.resize("v", "pay", { 0, 0, 200, 100 })));
        EXPECT_TRUE(test::contains(session.source(), size)) << session.source();
        ASSERT_TRUE(test::ok(session.rename_element("shop", "store")));
        EXPECT_TRUE(test::contains(session.source(), "size store 30, 20\n")) << session.source();
        EXPECT_EQ(unmet(session).size(), 1U);
    }
}

TEST(ContainerSizes, ChangingTheLayoutKeepsThem)
{
    const std::string size = "  size shop 170, 110\n";
    LayoutOptions grid;
    grid.algorithm = "grid";
    LayoutOptions spaced;
    spaced.spacing = 300;
    for (const LayoutOptions& layout : { grid, spaced }) {
        Session session(shop(size));
        ASSERT_TRUE(unmet(session).empty());
        ASSERT_TRUE(session.apply(op::SetLayout { "v", layout }));
        EXPECT_TRUE(test::contains(session.source(), size)) << session.source();
    }
}

TEST(ContainerSizes, AResizeThatDoesNothingDoesNotWriteTheImpliedView)
{
    const std::string text
        = "model {\n  shop = system \"Shop\" {\n    web = container \"Web\"\n  }\n}\n";
    Session session(text);
    ASSERT_TRUE(session.render("default"));
    EXPECT_FALSE(test::ok(session.resize("default", "shop", { 0, 0, 30, 20 })));
    EXPECT_EQ(session.source(), text);
}

TEST(ContainerSizes, AnExportDoesNotChangeWhichViewIsLookedAt)
{
    const std::string size = "  size shop 170, 110\n";
    for (const std::string edit : { "add", "move", "resize" }) {
        SCOPED_TRACE(edit);
        Session session(edit == "resize" ? shop("") : shop(size, size));
        ASSERT_TRUE(unmet(session).empty());
        ASSERT_TRUE(session.export_svg("v"));
        ASSERT_TRUE(session.export_svg("w"));
        if (edit == "add") {
            Element more;
            more.id = "shop.more";
            more.kind = "container";
            more.name = "More";
            more.parent = "shop";
            ASSERT_TRUE(session.apply(op::AddElement { more }));
        } else if (edit == "move") {
            ASSERT_TRUE(test::ok(session.reparent("v", "pay", "shop")));
        } else {
            EXPECT_FALSE(test::ok(session.resize("v", "shop", { 0, 0, 30, 20 })));
        }
        EXPECT_TRUE(hints(session, "v").empty()) << session.source();
        EXPECT_EQ(hints(session, "w").size(), edit == "resize" ? 0U : 1U);
    }
}

TEST(ContainerSizes, AGestureIsLookedAtInItsOwnView)
{
    const std::string size = "  size shop 170, 110\n";
    Session resized(shop(""));
    unmet(resized, "w");
    unmet(resized, "v");
    EXPECT_FALSE(test::ok(resized.resize("w", "shop", { 0, 0, 30, 20 })));
    EXPECT_EQ(resized.source(), shop(""));

    // Moving a box into another changes the model, and here the hints of the view on the canvas.
    Session moved(shop(size, size + "  pin pay at 400, 20\n"));
    unmet(moved, "v");
    unmet(moved, "w");
    ASSERT_TRUE(test::ok(moved.reparent("v", "pay", "shop")));
    EXPECT_TRUE(hints(moved, "v").empty()) << moved.source();
    EXPECT_TRUE(test::contains(moved.source(), size)) << moved.source();
}

TEST(ContainerSizes, EditsBeforeTheNextDrawingShareTheirLayouts)
{
    // A size typed too small, so that each edit asks what did nothing before it.
    Session session(shop("  size shop 30, 20\n"));
    ASSERT_EQ(unmet(session).size(), 1U);
    const std::size_t before = session.layout_count();
    ASSERT_TRUE(test::ok(session.resize("v", "pay", { 0, 0, 200, 100 })));
    ASSERT_TRUE(test::ok(session.resize("v", "pay", { 0, 0, 220, 100 })));
    ASSERT_EQ(unmet(session).size(), 1U);
    EXPECT_EQ(session.layout_count(), before + 2);
}

TEST(ContainerSizes, AGestureLaysTheViewOutOnce)
{
    const std::string size = "  size shop 500, 400\n";
    for (const std::string edit : { "resize", "move", "move inside", "describe" }) {
        SCOPED_TRACE(edit);
        // The other view was drawn too, and has a size of its own.
        Session session(shop(size, size));
        unmet(session, "w");
        ASSERT_TRUE(unmet(session).empty());
        const std::size_t before = session.layout_count();
        if (edit == "resize") {
            ASSERT_TRUE(test::ok(session.resize("v", "shop.web", { 0, 0, 130, 70 })));
        } else if (edit == "move") {
            ASSERT_TRUE(test::ok(session.move("v", { "pay" }, { 0, 90 })));
        } else if (edit == "move inside") { // which lays the view out to see where the box lands
            ASSERT_TRUE(test::ok(session.move("v", { "shop.web" }, { 40, 30 })));
        } else {
            Element pay = *session.model().elements.find("pay");
            pay.description = "Takes money";
            ASSERT_TRUE(session.apply(op::UpdateElement { pay }));
        }
        const Geometry g = test::ok(session.render("v")).geometry;
        EXPECT_EQ(session.layout_count(), before + 1);
        EXPECT_TRUE(g.ignored_hints.empty());
        EXPECT_TRUE(test::contains(session.source(), size)) << session.source();
    }
}

} // namespace container_sizes_test
