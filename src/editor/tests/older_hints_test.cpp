// The older hints an edit contradicts: they change with the edit (Session::settle_hints), so that
// it leaves none unmet that was met before.

#include <algorithm>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "diadraw/editor/editor.hpp"
#include "helpers.hpp"

namespace older_hints_test {

using namespace dd;
using dd::editor::Session;

namespace {

    /// A view `v`, its body `lines`, of a container and boxes beside it.
    std::string shop(const std::string& lines)
    {
        return R"(model {
  s = system "Shop" {
    x = container "Web"
    y = container "API"
    x -> y
  }
  a = process "A"
  b = process "B"
  a -> b
  a -> s
}

view v {
  include *
)" + lines + "}\n";
    }

    /// Three boxes side by side below a fourth.
    std::string row(const std::string& lines)
    {
        return R"(model {
  r = process "R"
  a = process "A"
  b = process "B"
  c = process "C"
  r -> a
  r -> b
  r -> c
}

view v {
  include *
)" + lines + "}\n";
    }

    std::vector<LayoutHint> unmet(Session& session)
    {
        return test::ok(session.render("v")).geometry.ignored_hints;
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

    /// The view's hints with `edit` made, which leaves none unmet and is one change.
    template <class Edit> std::vector<LayoutHint> after(const std::string& source, const Edit& edit)
    {
        Session session(source);
        EXPECT_TRUE(session.parsed().diagnostics.empty());
        EXPECT_TRUE(unmet(session).empty()) << source;
        std::vector<std::string> undo;
        session.set_listener([&](const editor::SessionEvent& e) { undo.emplace_back(e.before); });
        edit(session);
        EXPECT_EQ(undo, std::vector { source });
        EXPECT_TRUE(unmet(session).empty()) << session.source();
        const View* view = session.model().views.find("v");
        return view ? view->hints : std::vector<LayoutHint> { };
    }

} // namespace

TEST(OlderHints, ABoxDraggedPastItsOrderLeavesTheOrder)
{
    const auto hints = after(row("  order b a c\n"), [](Session& s) {
        Box b = box(s, "b");
        b.x += 500;
        ASSERT_TRUE(test::ok(s.drop("v", "b", b, true)));
    });
    ASSERT_EQ(hints.size(), 2U);
    EXPECT_EQ(hints[0], LayoutHint(OrderHint { { "a", "c" } }));
    EXPECT_TRUE(std::holds_alternative<PinAtHint>(hints[1]));
}

TEST(OlderHints, ABoxDraggedPastItsOrderLeavesTheOthersWhereTheyWere)
{
    Session session(row("  order b a c\n"));
    const Box a = box(session, "a"), c = box(session, "c");
    Box b = box(session, "b");
    b.x += 500;
    ASSERT_TRUE(test::ok(session.drop("v", "b", b, true)));
    EXPECT_NEAR(box(session, "a").x, a.x, 1);
    EXPECT_NEAR(box(session, "c").x, c.x, 1);
    EXPECT_GT(box(session, "b").x, c.x);
}

TEST(OlderHints, ABoxDraggedPastOneOrderStaysInAnother)
{
    const auto hints = after(row("  order b a c\n  order b c\n"), [](Session& s) {
        Box b = box(s, "b");
        b.x = (box(s, "a").x + box(s, "c").x) / 2;
        b.y += 200;
        ASSERT_TRUE(test::ok(s.drop("v", "b", b, true)));
    });
    ASSERT_EQ(hints.size(), 3U);
    EXPECT_EQ(hints[0], LayoutHint(OrderHint { { "a", "c" } }));
    EXPECT_EQ(hints[1], LayoutHint(OrderHint { { "b", "c" } }));
}

TEST(OlderHints, AnOrderLosesWhatIsDroppedPastItAndWhatIsNoLongerDrawn)
{
    const auto hints = after(row("  order b a c\n"), [](Session& s) {
        const Box b = box(s, "b");
        ASSERT_TRUE(s.apply(op::Batch { {
            op::AddHint { "v", PinAtHint { "b", b.x + 500, b.y, { }, { } }, { } },
            op::SetSelectors { "v", { "*" }, { "a" } },
        } }));
    });
    ASSERT_EQ(hints.size(), 1U);
    EXPECT_TRUE(std::holds_alternative<PinAtHint>(hints[0]));
}

TEST(OlderHints, ABoxPutBesideAPinnedOneWithNoRoomThereTakesItsPin)
{
    const auto hints
        = after(shop("  layout layered direction down\n  pin s.x at 20, 42\n"), [](Session& s) {
              ASSERT_TRUE(
                  s.apply(op::AddHint { "v", PinHint { "s.y", Placement::LeftOf, "s.x" }, { } }));
          });
    EXPECT_EQ(hints, std::vector { LayoutHint(PinHint { "s.y", Placement::LeftOf, "s.x" }) });
}

TEST(OlderHints, AnOrderTheDragKeepsStays)
{
    const auto hints = after(row("  order a b c\n"), [](Session& s) {
        Box c = box(s, "c");
        c.x += 200;
        ASSERT_TRUE(test::ok(s.drop("v", "c", c, true)));
    });
    ASSERT_EQ(hints.size(), 2U);
    EXPECT_EQ(hints[0], LayoutHint(OrderHint { { "a", "b", "c" } }));
}

TEST(OlderHints, TwoBoxesPinnedBesideEachOtherKeepTheLastPin)
{
    const auto hints = after(shop("  pin b right of a\n"), [](Session& s) {
        ASSERT_TRUE(s.apply(op::AddHint { "v", PinHint { "a", Placement::RightOf, "b" }, { } }));
    });
    EXPECT_EQ(hints, std::vector<LayoutHint>({ PinHint { "a", Placement::RightOf, "b" } }));
}

TEST(OlderHints, TurningAContainerUntiesWhatIsInsideFromWhatIsOutside)
{
    for (const std::string tie :
        { "  order b s.x\n", "  align a s.x vertically\n", "  pin b right of s.x\n" }) {
        SCOPED_TRACE(tie);
        const auto hints
            = after(shop(tie), [](Session& s) { ASSERT_TRUE(test::ok(s.rotate("v", "s", 30))); });
        EXPECT_EQ(hints, std::vector<LayoutHint>({ RotateHint { "s", 30 } }));
    }
    // What is said about the inside alone turns with it.
    const auto hints = after(shop("  align s.x s.y vertically\n"),
        [](Session& s) { ASSERT_TRUE(test::ok(s.rotate("v", "s", 30))); });
    EXPECT_EQ(hints.size(), 2U);
}

TEST(OlderHints, WhatAViewStopsDrawingTakesItsHintsAlong)
{
    const auto excluded = after(shop("  pin b at 272, 198\n  size b 200, 90\n"),
        [](Session& s) { ASSERT_TRUE(s.apply(op::SetSelectors { "v", { "*" }, { "b" } })); });
    EXPECT_TRUE(std::ranges::none_of(
        excluded, [](const LayoutHint& h) { return std::holds_alternative<PinAtHint>(h); }));
    const auto scoped = after(shop("  pin b at 272, 198\n  pin s.x at 40, 47\n"), [](Session& s) {
        ASSERT_TRUE(s.apply(op::SetViewOf { "v", ElementId("s"), std::nullopt }));
    });
    EXPECT_EQ(scoped, std::vector<LayoutHint>({ PinAtHint { "s.x", 40, 47, { }, { } } }));
    // Of three lined up, the two still drawn stay so.
    const auto aligned = after(row("  align a b c horizontally\n"),
        [](Session& s) { ASSERT_TRUE(s.apply(op::SetSelectors { "v", { "*" }, { "b" } })); });
    EXPECT_EQ(aligned, std::vector<LayoutHint>({ AlignHint { { "a", "c" }, Axis::Horizontal } }));
}

TEST(OlderHints, ARouteGoesWhenItsLineIsMovedToATablesRow)
{
    Session session(R"(import "er"

model {
  c = er:entity "Customer" {
    id = er:attribute "id"
  }
  o = er:entity "Order"
  k = o -[er:relates]-> c
}

view v {
  include *
  layout fixed
  pin c at 0, 0
  pin o at 400, 200
  route k via 300, 40 300, 200
}
)",
        test::builtin_art);
    ASSERT_TRUE(session.parsed().diagnostics.empty()) << session.parsed().diagnostics[0].message;
    ASSERT_TRUE(unmet(session).empty());
    ASSERT_TRUE(test::ok(session.reconnect("k", editor::End::Target, Endpoint { "c.id" })));
    EXPECT_TRUE(unmet(session).empty());
    EXPECT_FALSE(test::contains(session.source(), "route")) << session.source();
}

TEST(OlderHints, AResizeInAFixedViewTakesOverTheSize)
{
    for (const bool pinned : { false, true }) {
        SCOPED_TRACE(pinned ? "pinned" : "not pinned");
        const std::string pin = "  pin b at 300, 0\n";
        const auto hints = after(shop("  layout fixed\n  size a 180, 80\n  size b 200, 90\n"
                                     + (pinned ? pin : "") + "  pin s at 0, 200\n"),
            [](Session& s) {
                const Box b = box(s, "b");
                ASSERT_TRUE(test::ok(s.resize("v", "b", { b.x, b.y, 160, 70 })));
                EXPECT_TRUE(s.parsed().diagnostics.empty()) << s.source();
                const Box now = box(s, "b");
                EXPECT_EQ((Size { now.width, now.height }), (Size { 160, 70 }));
            });
        ASSERT_EQ(hints.size(), 3U);
        EXPECT_EQ(hints[0], LayoutHint(SizeHint { "a", 180, 80 }));
        EXPECT_TRUE(std::ranges::any_of(hints, [](const LayoutHint& h) {
            const auto* at = std::get_if<PinAtHint>(&h);
            return at && at->element == "b" && at->width == 160 && at->height == 70;
        }));
    }
}

TEST(OlderHints, OneUnmetBeforeTheEditStays)
{
    // Typed so, and about the box that is dragged, renamed and moved into a container.
    Session session(shop("  pin b right of a\n  pin b left of a\n"));
    const auto before = unmet(session);
    ASSERT_EQ(before.size(), 1U);
    ASSERT_TRUE(test::ok(session.rename_element("a", "first")));
    EXPECT_EQ(unmet(session).size(), 1U) << session.source();
    Box s = box(session, "s");
    s.y += 200;
    ASSERT_TRUE(test::ok(session.drop("v", "s", s, true)));
    EXPECT_EQ(session.model().views.find("v")->hints.size(), 3U) << session.source();
    EXPECT_EQ(unmet(session).size(), 1U);
}

TEST(OlderHints, ATypedConflictStaysWhenItsBoxesMoveTogether)
{
    Session session(shop("  pin b right of a\n  pin b left of a\n"));
    ASSERT_EQ(unmet(session).size(), 1U);
    op::MoveElement a { "a", ElementId("s"), { }, { }, { }, { } };
    op::MoveElement b { "b", ElementId("s"), { }, { }, { }, { } };
    ASSERT_TRUE(session.apply(op::Batch { { a, b } }));
    EXPECT_EQ(session.model().views.find("v")->hints.size(), 2U) << session.source();
    EXPECT_EQ(unmet(session).size(), 1U);
}

TEST(OlderHints, AParticipantWithoutMessagesLeavesTheOrder)
{
    Session session(R"(model {
  a = system "A"
  b = system "B"
  c = system "C"
  a -> b
  b -> c
  s = scenario "S" {
    a -> b "one"
    b -> c "two"
  }
}

view v of s {
  order c b a
  size c 200, 80
}
)");
    ASSERT_TRUE(session.parsed().diagnostics.empty()) << session.parsed().diagnostics[0].message;
    ASSERT_TRUE(unmet(session).empty());
    ASSERT_TRUE(test::ok(session.edit_steps("s", editor::StepEdit::Remove, 1U)));
    // Its size too, which the layout does not report.
    EXPECT_EQ(session.model().views.find("v")->hints,
        std::vector<LayoutHint>({ OrderHint { { "b", "a" } } }))
        << session.source();
}

TEST(OlderHints, ALineWhoseEndIsNotDrawnTakesItsRouteAlong)
{
    const auto hints
        = after(shop("  layout fixed\n  pin s at 0, 200\n  pin a at 0, 0\n  pin b at 300, 0\n"
                     "  route a -> b via 200, 90\n"),
            [](Session& s) { ASSERT_TRUE(s.apply(op::SetSelectors { "v", { "*" }, { "b" } })); });
    EXPECT_EQ(hints.size(), 2U);
}

TEST(OlderHints, OnlyTheOneInTheWayGoes)
{
    // Wherever it is written among others that name the box too.
    for (const int above : { 0, 5, 14 }) {
        SCOPED_TRACE(above);
        std::string lines;
        for (int i = 0; i <= 14; ++i) {
            lines += i == above ? "  pin b right of a\n" : "  align a b c horizontally\n";
        }
        Session session(row(lines));
        ASSERT_TRUE(unmet(session).empty());
        const std::size_t before = session.layout_count();
        ASSERT_TRUE(
            session.apply(op::AddHint { "v", PinHint { "a", Placement::RightOf, "b" }, { } }));
        EXPECT_TRUE(unmet(session).empty());
        std::vector<LayoutHint> expected(14, AlignHint { { "a", "b", "c" }, Axis::Horizontal });
        expected.emplace_back(PinHint { "a", Placement::RightOf, "b" });
        EXPECT_EQ(session.model().views.find("v")->hints, expected) << session.source();
        EXPECT_LE(session.layout_count(), before + 15);
    }
}

TEST(OlderHints, EditingAViewThatIsNotShownLaysItOutOnce)
{
    const std::string source = row("  align a c horizontally\n")
        + "\nview w {\n  include *\n  align a c horizontally\n}\n";
    Session session(source);
    unmet(session);
    const std::size_t before = session.layout_count();
    ASSERT_TRUE(session.apply(op::SetSelectors { "w", { "*" }, { "b" } }));
    EXPECT_EQ(session.layout_count(), before + 1);

    // An off-page connector to what it does not draw is met.
    Session paged(row("") + "\nview w {\n  include *\n  exclude b\n  connector \"K\" r -> b\n}\n");
    unmet(paged);
    const std::size_t drawn = paged.layout_count();
    ASSERT_TRUE(
        paged.apply(op::AddHint { "w", AlignHint { { "a", "c" }, Axis::Horizontal }, { } }));
    EXPECT_EQ(paged.layout_count(), drawn + 1);
    EXPECT_EQ(paged.model().views.find("w")->hints.size(), 2U);
}

TEST(OlderHints, AHintNothingHelpsCostsTwoLayouts)
{
    // A box beside itself: no older hint is in its way, however many name it. One layout with the
    // edit, and one without any of them.
    std::string ties;
    for (int i = 0; i < 12; ++i) {
        ties += "  align b c horizontally\n"; // which names the box, and holds
    }
    Session session(row(ties));
    unmet(session);
    const std::size_t before = session.layout_count();
    const auto hints = session.model().views.find("v")->hints.size();
    ASSERT_TRUE(session.apply(op::AddHint { "v", PinHint { "b", Placement::RightOf, "b" }, { } }));
    EXPECT_EQ(session.model().views.find("v")->hints.size(), hints + 1);
    EXPECT_EQ(session.layout_count(), before + 2);
}

TEST(OlderHints, ChangingTheLayoutKeepsThemAll)
{
    const std::string hints = "  align a b vertically\n  order s.x s.y\n";
    Session session(shop("  layout layered direction right\n" + hints));
    unmet(session);
    LayoutOptions sequence;
    sequence.algorithm = "force";
    ASSERT_TRUE(session.apply(op::SetLayout { "v", sequence }));
    EXPECT_TRUE(test::contains(session.source(), hints)) << session.source();
}

TEST(OlderHints, AnEditThatContradictsNothingLaysTheViewOutOnce)
{
    Session session(row("  order b a c\n"));
    ASSERT_TRUE(unmet(session).empty());
    const std::size_t before = session.layout_count();
    Box r = box(session, "r");
    r.y -= 100;
    const std::size_t drawn = session.layout_count();
    ASSERT_GE(drawn, before);
    ASSERT_TRUE(test::ok(session.drop("v", "r", r, true)));
    ASSERT_TRUE(unmet(session).empty());
    EXPECT_EQ(session.layout_count(), drawn + 1);
}

TEST(Cost, HintsThatDoNotMatterToAnUnmetOneAreReadInLinearTime)
{
    auto seconds = [](int count) {
        std::string lines;
        for (int i = 0; i < count; ++i) {
            lines += i % 2 ? "  rotate r 0\n" : "  align r c vertically\n";
        }
        const std::string source = row(lines);
        return test::fastest_seconds(
            [&] {
                Session session(source);
                unmet(session);
                EXPECT_TRUE(session.apply(
                    op::AddHint { "v", PinHint { "a", Placement::RightOf, "a" }, { } }));
            },
            1);
    };
    const double small = seconds(250), large = seconds(1000);
    EXPECT_LT(large, 10 * small + 0.05) << small << " s for 250, " << large << " s for 1000";
}

} // namespace older_hints_test
