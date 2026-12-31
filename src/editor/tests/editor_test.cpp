// Port of packages/editor/src/editor.test.ts, plus the Session facade.

#include "diadraw/editor/editor.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <limits>
#include <map>

#include "diadraw/dsl/names.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "helpers.hpp"

namespace editor_test {

using namespace dd;
using namespace dd::editor;

namespace {

    Box box(double x, double y) { return { x, y, 100, 50 }; }

    Geometry sample_geometry()
    {
        Geometry g;
        g.width = 500;
        g.height = 300;
        g.nodes.set("a", box(0, 0));
        g.nodes.set("b", box(200, 0));
        g.nodes.set("c", box(0, 150));
        return g;
    }

    const std::vector<ElementId> kCandidates { "a", "b", "c" };

    Model sample_model()
    {
        Model m;
        m.elements.set("s", make_element("s", "system"));
        m.elements.set("s.a", make_element("s.a", "container", { }, "s"));
        m.elements.set("b", make_element("b", "process"));
        m.elements.set("c", make_element("c", "process"));
        m.relationships.set("b->c", make_relationship("b->c", { "b" }, { "c" }));
        m.relationships.set("b->s.a", make_relationship("b->s.a", { "b" }, { "s.a" }));
        View v = make_view("v");
        v.hints = { PinHint { "c", Placement::Below, "b" }, OrderHint { { "b", "c" } },
            AlignHint { { "b", "c" }, Axis::Horizontal } };
        m.views.set("v", v);
        return m;
    }

    const char* const kSource = R"(model {
  b = process "B"   // start
  c = process "C"
  b -> c
}

view v {
  include *
  pin c below b   // dragged
}
)";

} // namespace

TEST(HintForDrop, AlignsWhenTheDropLinesUpWithANeighbour)
{
    auto g = sample_geometry();
    EXPECT_EQ(hint_for_drop(g, "c", box(205, 80), kCandidates),
        (LayoutHint { AlignHint { { "b", "c" }, Axis::Vertical } }));
    EXPECT_EQ(hint_for_drop(g, "c", box(400, 5), kCandidates),
        (LayoutHint { AlignHint { { "b", "c" }, Axis::Horizontal } }));
}

TEST(HintForDrop, PinsBesideTheNearestNeighbourOnTheSideItWasDropped)
{
    auto g = sample_geometry();
    EXPECT_EQ(hint_for_drop(g, "c", box(260, 90), kCandidates),
        (LayoutHint { PinHint { "c", Placement::Below, "b" } }));
    EXPECT_EQ(hint_for_drop(g, "a", box(330, 40), kCandidates),
        (LayoutHint { PinHint { "a", Placement::RightOf, "b" } }));
}

TEST(HintForDrop, PinsAtCoordinatesInFreeformMode)
{
    auto g = sample_geometry();
    EXPECT_EQ(hint_for_drop(g, "a", Box { 12.4, 30.6, 100, 50 }, kCandidates, true),
        (LayoutHint { PinAtHint { "a", 12, 31, std::nullopt, std::nullopt } }));
}

namespace {

    // A row of three across a downward flow, and `d` in the row below.
    Geometry row_geometry()
    {
        Geometry g;
        g.nodes.set("a", box(0, 0));
        g.nodes.set("b", box(200, 0));
        g.nodes.set("c", box(400, 0));
        g.nodes.set("d", box(200, 150));
        return g;
    }

    const DropLayer kRow { Direction::Down, { "a", "b", "c", "d" }, false };

} // namespace

TEST(HintForDrop, OrdersANodeDroppedElsewhereInItsLayer)
{
    auto g = row_geometry();
    // Between `a` and `b`, a little off its row but still in its band.
    EXPECT_EQ(order_for_drop(g, "c", box(90, 20), kRow), (OrderHint { { "a", "c", "b" } }));
    // Past either end, past two: with the ones it passed.
    EXPECT_EQ(order_for_drop(g, "a", box(500, 0), kRow), (OrderHint { { "b", "c", "a" } }));
    EXPECT_EQ(order_for_drop(g, "c", box(-80, 0), kRow), (OrderHint { { "c", "a", "b" } }));
    EXPECT_EQ(order_for_drop(g, "a", box(260, 0), kRow), (OrderHint { { "b", "a", "c" } }));
    // Its own place, out of its band, or no mates: nothing.
    EXPECT_EQ(order_for_drop(g, "b", box(250, 0), kRow), std::nullopt);
    EXPECT_EQ(order_for_drop(g, "c", box(90, 120), kRow), std::nullopt);
    EXPECT_EQ(order_for_drop(g, "d", box(500, 150), kRow), std::nullopt);
    EXPECT_EQ(order_for_drop(g, "c", box(90, 0), DropLayer { Direction::Down, { "c" }, false }),
        std::nullopt);
    EXPECT_EQ(
        order_for_drop(g, "c", Box { std::numeric_limits<double>::quiet_NaN(), 0, 100, 50 }, kRow),
        std::nullopt);
    // With a sideways flow the layers are columns: `d` goes above `b`.
    EXPECT_EQ(order_for_drop(g, "d", box(200, -60),
                  DropLayer { Direction::Right, { "a", "b", "c", "d" }, false }),
        (OrderHint { { "d", "b" } }));
    // One layer whatever the drop's place along the flow (a sequence view's lifelines).
    EXPECT_EQ(order_for_drop(
                  g, "a", box(300, 400), DropLayer { Direction::Down, { "a", "b", "c" }, true }),
        (OrderHint { { "b", "a", "c" } }));
}

TEST(HintForDrop, OrdersBeforeAligning)
{
    auto g = row_geometry();
    EXPECT_EQ(hint_for_drop(g, "c", box(90, 0), { "a", "b", "c", "d" }, false, kRow),
        (LayoutHint { OrderHint { { "a", "c", "b" } } }));
    // Without a layer, or at its own place in it, the drop lines up with its row as before.
    EXPECT_EQ(hint_for_drop(g, "c", box(90, 0), { "a", "b", "c", "d" }),
        (LayoutHint { AlignHint { { "a", "c" }, Axis::Horizontal } }));
    // With a layer, lined up across the flow: no axis, one layer whichever way the view flows.
    EXPECT_EQ(hint_for_drop(g, "c", box(500, 0), { "a", "b", "c", "d" }, false, kRow),
        (LayoutHint { AlignHint { { "b", "c" }, Axis::Across } }));
    // Out of its layer, a pin as before.
    EXPECT_EQ(hint_for_drop(g, "c", box(60, 90), { "a", "b", "c", "d" }, false, kRow),
        (LayoutHint { PinHint { "c", Placement::Below, "a" } }));
}

TEST(HintForDrop, PinsANodeDroppedPastEveryLayerFirstOrLast)
{
    auto g = row_geometry();
    DropLayer layered = kRow;
    layered.ends = true;
    // Wholly above the row, or wholly below `d`: the first or the last layer.
    EXPECT_EQ(hint_for_drop(g, "c", box(400, -120), { "a", "b", "c", "d" }, false, layered),
        (LayoutHint { PinEndHint { { "c" }, FlowEnd::First } }));
    EXPECT_EQ(hint_for_drop(g, "a", box(0, 260), { "a", "b", "c", "d" }, false, layered),
        (LayoutHint { PinEndHint { { "a" }, FlowEnd::Last } }));
    EXPECT_EQ(flow_end_for_drop(g, "d", box(-300, 150), layered), std::nullopt);
    // Flowing right, past the left of every box: first. A layout without layers to pin: a pin.
    DropLayer sideways { Direction::Right, { "a", "b", "c", "d" }, false, true };
    EXPECT_EQ(flow_end_for_drop(g, "b", box(-200, 300), sideways),
        (PinEndHint { { "b" }, FlowEnd::First }));
    EXPECT_EQ(hint_for_drop(g, "c", box(400, -120), { "a", "b", "c", "d" }, false, kRow),
        (LayoutHint { PinHint { "c", Placement::RightOf, "b" } }));
    // Within its own band, though past the others: `d` lines up with `c` along the flow, with the
    // axis written.
    EXPECT_EQ(hint_for_drop(g, "d", box(400, 150), { "a", "b", "c", "d" }, false, layered),
        (LayoutHint { AlignHint { { "c", "d" }, Axis::Vertical } }));
}

namespace {

    Model order_model(std::vector<LayoutHint> hints)
    {
        Model m;
        for (const char* id : { "a", "b", "c", "d", "x", "y" }) {
            m.elements.set(id, make_element(id, "process"));
        }
        View v = make_view("v");
        v.hints = std::move(hints);
        m.views.set("v", v);
        return m;
    }

    std::vector<LayoutHint> placed(const Model& m, const ElementId& id, OrderHint order)
    {
        auto op = dd::test::ok(ViewEdit(m, "v").place(id, LayoutHint { std::move(order) }));
        return dd::test::apply_ok(m, op).views.find("v")->hints;
    }

} // namespace

TEST(Gestures, ANewPlaceTakesTheElementOutOfItsPinAtAnEnd)
{
    auto place = [](const Model& m, const ElementId& id, LayoutHint hint) {
        auto op = dd::test::ok(ViewEdit(m, "v").place(id, std::move(hint)));
        return dd::test::apply_ok(m, op).views.find("v")->hints;
    };
    // Pinned with another: the other stays pinned, and the new place is written.
    EXPECT_EQ(place(order_model({ PinEndHint { { "a", "c" }, FlowEnd::First } }), "c",
                  PinHint { "c", Placement::Below, "b" }),
        (std::vector<LayoutHint> {
            PinEndHint { { "a" }, FlowEnd::First }, PinHint { "c", Placement::Below, "b" } }));
    // Alone, first then last: one line, rewritten where it stands.
    EXPECT_EQ(
        place(order_model({ PinEndHint { { "c" }, FlowEnd::First }, OrderHint { { "a", "b" } } }),
            "c", PinEndHint { { "c" }, FlowEnd::Last }),
        (std::vector<LayoutHint> {
            PinEndHint { { "c" }, FlowEnd::Last }, OrderHint { { "a", "b" } } }));
    // Moved along its layer, it stays first.
    EXPECT_EQ(place(order_model({ PinEndHint { { "c" }, FlowEnd::First } }), "c",
                  OrderHint { { "c", "a" } }),
        (std::vector<LayoutHint> {
            PinEndHint { { "c" }, FlowEnd::First }, OrderHint { { "c", "a" } } }));
    // Named twice and nothing else: the whole line is its own, never left without a name.
    EXPECT_EQ(place(order_model({ PinEndHint { { "c", "c" }, FlowEnd::First } }), "c",
                  PinHint { "c", Placement::Below, "b" }),
        (std::vector<LayoutHint> { PinHint { "c", Placement::Below, "b" } }));
}

TEST(Gestures, ADropAtAnEndClearsAnOlderPinItContradicts)
{
    Session session(R"(model {
  a = process "A"
  b = process "B"
  c = process "C"
  a -> b
  a -> c
}

view v {
  include *
  layout layered down
  pin c above b
}
)");
    const auto r = dd::test::ok(session.render("v"));
    const Box a = *r.geometry.nodes.find("a");
    const Box b = *r.geometry.nodes.find("b");
    // Above every box: `b` goes to the first layer, where `c` cannot be above it.
    ASSERT_TRUE(
        dd::test::ok(session.drop("v", "b", Box { b.x, a.y - 400, b.width, b.height }, false)));
    EXPECT_NE(session.source().find("pin b first"), std::string::npos);
    EXPECT_EQ(session.source().find("pin c above b"), std::string::npos);
    EXPECT_TRUE(dd::test::ok(session.render("v")).geometry.ignored_hints.empty());
}

namespace {

    /// A view of three elements with a tag, and one without, that says `lines`.
    std::string tagged_view(const std::string& lines)
    {
        return R"(model {
  top = process "Top"
  a = process "A" tag "db"
  b = process "B" tag "db"
  c = process "C" tag "db"
  top -> a
  top -> b
  top -> c
}

view v {
  include *
)" + lines + "}\n";
    }

    /// What the view says once `id` is dropped `dx`, `dy` from where it is, and that every hint is
    /// met.
    std::string after_drop(
        const std::string& lines, const ElementId& id, double dx, double dy, bool freeform)
    {
        Session session(tagged_view(lines));
        Box to = *dd::test::ok(session.render("v")).geometry.nodes.find(id);
        to.x += dx;
        to.y += dy;
        EXPECT_TRUE(dd::test::ok(session.drop("v", id, to, freeform)));
        EXPECT_TRUE(dd::test::ok(session.render("v")).geometry.ignored_hints.empty())
            << session.source();
        const std::string text = session.source();
        return text.substr(text.find("include *\n") + 10);
    }

} // namespace

TEST(Gestures, ADropOfWhatASelectorPicksNamesTheOthers)
{
    // Above everything: first, so no longer last with the rest.
    EXPECT_EQ(after_drop("  pin tag \"db\" last\n", "b", 0, -400, false),
        "  pin a c last\n  pin b first\n}\n");
    // At a point.
    const std::string at = after_drop("  pin tag \"db\" last\n", "b", 0, 300, true);
    EXPECT_NE(at.find("  pin a c last\n"), std::string::npos) << at;
    EXPECT_EQ(at.find("tag"), std::string::npos) << at;
    // An `align` with a selector keeps the others in line.
    const std::string aligned = after_drop("  align tag \"db\"\n", "b", 0, -400, false);
    EXPECT_NE(aligned.find("  align a c\n"), std::string::npos) << aligned;
    // What the selector does not pick leaves it as it is.
    const std::string other = after_drop("  pin tag \"db\" last\n", "top", 200, 0, true);
    EXPECT_NE(other.find("  pin tag \"db\" last\n"), std::string::npos) << other;
}

TEST(Gestures, MovingSeveralOfWhatASelectorPicksNamesTheOthers)
{
    Session session(tagged_view("  pin tag \"db\" last\n  align tag \"db\"\n"));
    dd::test::ok(session.render("v"));
    ASSERT_TRUE(dd::test::ok(session.move("v", { "a", "b" }, { 0, 250 })));
    const std::string& text = session.source();
    EXPECT_NE(text.find("  pin c last\n"), std::string::npos) << text;
    EXPECT_EQ(text.find("tag \"db\"\n", text.find("view v")), std::string::npos) << text;
    EXPECT_TRUE(dd::test::ok(session.render("v")).geometry.ignored_hints.empty()) << text;
}

TEST(Gestures, AnUnmetHintWithASelectorIsReportedAsWritten)
{
    // `a` cannot be both beside `top` and last with the others.
    Session session(tagged_view("  pin tag \"db\" last\n  pin a above top\n"));
    const auto r = dd::test::ok(session.render("v"));
    const auto& hints = session.model().views.find("v")->hints;
    ASSERT_FALSE(r.geometry.ignored_hints.empty());
    for (const LayoutHint& h : r.geometry.ignored_hints) {
        EXPECT_NE(std::ranges::find(hints, h), hints.end());
    }
}

TEST(Gestures, LinesThatPickTheSameAreEachReportedAsWritten)
{
    // Two `align`s of the same boxes, one by tag: both unmet, and each reported.
    Session session(R"(model {
  a = process tag "db"
  b = process tag "db"
  a -> b
}
view v {
  include *
  align tag "db" vertically
  align a b vertically
  align a b horizontally
}
)");
    const auto r = dd::test::ok(session.render("v"));
    const auto& hints = session.model().views.find("v")->hints;
    const auto& ignored = r.geometry.ignored_hints;
    auto reported = [&](std::size_t i) { return std::ranges::count(ignored, hints[i]); };
    EXPECT_FALSE(ignored.empty());
    EXPECT_EQ(reported(0), reported(1));
    EXPECT_EQ(static_cast<std::size_t>(reported(0) + reported(1) + reported(2)), ignored.size());
}

TEST(Gestures, ABoxMovedToAPointIsInNoLayer)
{
    // What is pinned last or first stays so, whatever box is put past it.
    auto moved = [](const std::string& pin, const ElementId& id, Point by) {
        Session session("model {\n  a = process\n  b = process\n  e = process\n  a -> b\n"
                        "  b -> e\n}\nview v {\n  include *\n  "
            + pin + "\n}\n");
        dd::test::ok(session.render("v"));
        EXPECT_TRUE(dd::test::ok(session.move("v", { id }, by)));
        EXPECT_NE(session.source().find(pin), std::string::npos) << session.source();
        EXPECT_TRUE(dd::test::ok(session.render("v")).geometry.ignored_hints.empty())
            << session.source();
    };
    moved("pin b last", "e", { 300, 500 });
    moved("pin b last", "a", { 300, 500 });
    moved("pin b first", "a", { 300, -200 });
}

TEST(Gestures, APinAtAnEndLetsGoOfWhatAnEditPutsElsewhere)
{
    // `b` goes below `a`, or in one layer with what is there, so it is first no longer.
    auto edited = [](const std::string& pins, const LayoutHint& hint) {
        const std::string head = "model {\n  a = process\n  b = process tag \"db\"\n  c = process\n"
                                 "  d = process tag \"db\"\n  a -> c\n}\nview v {\n  include *\n";
        Session session(head + pins + "}\n");
        EXPECT_TRUE(dd::test::ok(session.render("v")).geometry.ignored_hints.empty());
        EXPECT_TRUE(session.apply(op::AddHint { "v", hint, std::nullopt }));
        EXPECT_TRUE(dd::test::ok(session.render("v")).geometry.ignored_hints.empty())
            << session.source();
        return session.source().substr(head.size());
    };
    const PinHint below { "b", Placement::Below, "a" };
    const AlignHint beside { { "b", "c" }, Axis::Across };
    EXPECT_EQ(edited("  pin b first\n", below), "  pin b below a\n}\n");
    EXPECT_EQ(edited("  pin b d first\n", below), "  pin d first\n  pin b below a\n}\n");
    EXPECT_EQ(edited("  pin tag \"db\" first\n", below), "  pin d first\n  pin b below a\n}\n");
    EXPECT_EQ(edited("  pin tag \"db\" first\n  pin c below a\n", beside),
        "  pin d first\n  pin c below a\n  align b c\n}\n");
}

TEST(Gestures, AnElementThatJoinsALineByItsTagLeavesNoHintUnmet)
{
    // `top` is above the others by its pin, so it cannot be last with them.
    Session session(tagged_view("  pin tag \"db\" last\n  pin top above a\n"));
    ASSERT_TRUE(dd::test::ok(session.render("v")).geometry.ignored_hints.empty());
    Element top = *session.model().elements.find("top");
    top.tags = { "db" };
    ASSERT_TRUE(session.apply(op::UpdateElement { top }));
    EXPECT_TRUE(dd::test::ok(session.render("v")).geometry.ignored_hints.empty())
        << session.source();
    EXPECT_NE(session.source().find("  pin top above a\n"), std::string::npos) << session.source();
    EXPECT_NE(session.source().find("  pin a b c last\n"), std::string::npos) << session.source();
}

TEST(Gestures, ALinePastTheLimitStaysAsItIsWritten)
{
    // The first lines pick as many as the view's tags may; `tag "b"` places nothing.
    std::string source = "model {\n  x = process tag \"b\"\n  y = process tag \"b\"\n";
    for (int i = 0; i < 1000; ++i) {
        source += "  e" + std::to_string(i) + " = process tag \"a\"\n";
    }
    source += "}\nview v {\n  include *\n  layout fixed\n";
    for (std::size_t i = 0; i < HintNames::kLimit / 1000; ++i) {
        source += "  align tag \"a\"\n";
    }
    source += "  align tag \"b\"\n}\n";
    const auto parsed = dsl::parse(source);
    const auto placed
        = dd::test::ok(ViewEdit(parsed.model, "v").place("x", PinAtHint { "x", 1, 2, { }, { } }));
    const Model after = dd::test::ok(apply_operation(parsed.model, placed));
    const auto& hints = after.views.find("v")->hints;
    EXPECT_NE(std::ranges::find(hints, LayoutHint { AlignHint { { "tag:b" }, Axis::Across } }),
        hints.end());
}

TEST(Gestures, ResizingWhatALibrarysKindPicksNamesTheOthers)
{
    // `c4:container` picks a kind built on it, which the library says.
    const std::string source = R"(import "c4"
model {
  a = c4:database tag "x"
  b = c4:database tag "x"
  c = c4:database tag "x"
}
view v {
  include *
  layout fixed
  pin a at 0, 0
  pin b at 300, 0
  pin c at 600, 0
  align c4:container tag "x" horizontally
}
)";
    Session session(source, [](const Model&) {
        LibraryArt art;
        art.kinds = [](const std::string& kind) -> std::optional<KindArt> {
            if (kind != "c4:database") {
                return std::nullopt;
            }
            KindArt out;
            out.base = "c4:container";
            return out;
        };
        return art;
    });
    dd::test::ok(session.render("v"));
    ASSERT_TRUE(dd::test::ok(session.resize("v", "a", { 0, 0, 200, 200 })));
    EXPECT_NE(session.source().find("  align b c horizontally\n"), std::string::npos)
        << session.source();
}

TEST(Gestures, MovingABoxIntoAContainerTakesItOutOfItsPinAtAnEnd)
{
    auto reparented = [](const std::string& pins) {
        Session session(R"(model {
  a = process "A"
  b = process "B"
  x = system "X" {
    y = process "Y"
  }
  a -> b
}

view v {
  include *
  layout layered down
)" + pins + "}\n");
        static_cast<void>(dd::test::ok(session.render("v")));
        EXPECT_TRUE(dd::test::ok(session.reparent("v", "b", ElementId("x"), std::nullopt)));
        return session.source();
    };
    // Named with another: the other stays pinned.
    const std::string with_a = reparented("  pin b a first\n");
    EXPECT_NE(with_a.find("pin a first"), std::string::npos);
    EXPECT_EQ(with_a.find("b first"), std::string::npos);
    // Alone: the line goes.
    EXPECT_EQ(reparented("  pin b last\n").find("last"), std::string::npos);
}

TEST(Gestures, MovingSeveralBoxesTakesThemOutOfTheirPinAtAnEnd)
{
    Geometry g;
    for (const char* id : { "a", "b", "c", "d" }) {
        g.nodes.set(id, box(0, 0));
    }
    auto moved = [&](std::vector<LayoutHint> hints, const std::vector<ElementId>& ids) {
        const Model m = order_model(std::move(hints));
        auto op = dd::test::ok(ViewEdit(m, "v").move(g, ids, { 10, 0 }));
        if (!op) {
            ADD_FAILURE() << "no operation";
            return std::vector<LayoutHint> { };
        }
        return dd::test::apply_ok(m, *op).views.find("v")->hints;
    };
    // One of two moves: the other stays pinned.
    EXPECT_EQ(moved({ PinEndHint { { "a", "c" }, FlowEnd::First } }, { "c" }),
        (std::vector<LayoutHint> { PinEndHint { { "a" }, FlowEnd::First },
            PinAtHint { "c", 10, 0, std::nullopt, std::nullopt } }));
    // Both move: the line goes.
    EXPECT_EQ(moved({ PinEndHint { { "a", "c" }, FlowEnd::Last } }, { "a", "c" }),
        (std::vector<LayoutHint> { PinAtHint { "a", 10, 0, std::nullopt, std::nullopt },
            PinAtHint { "c", 10, 0, std::nullopt, std::nullopt } }));
}

TEST(Gestures, AnOrderGoesIntoTheOrderThatNamedTheElement)
{
    // Between neighbours the line orders next to each other.
    EXPECT_EQ(placed(order_model({ OrderHint { { "a", "b", "c", "d" } } }), "c",
                  OrderHint { { "a", "c", "b" } }),
        (std::vector<LayoutHint> { OrderHint { { "a", "c", "b", "d" } } }));
    // After its last, the next neighbour with it; before its first, the one before with it.
    EXPECT_EQ(placed(order_model({ OrderHint { { "a", "c", "b" } } }), "c",
                  OrderHint { { "b", "c", "d" } }),
        (std::vector<LayoutHint> { OrderHint { { "a", "b", "c", "d" } } }));
    EXPECT_EQ(placed(order_model({ OrderHint { { "a", "c", "b" } } }), "c",
                  OrderHint { { "d", "c", "a" } }),
        (std::vector<LayoutHint> { OrderHint { { "d", "c", "a", "b" } } }));
    EXPECT_EQ(
        placed(order_model({ OrderHint { { "a", "c", "b" } } }), "c", OrderHint { { "b", "c" } }),
        (std::vector<LayoutHint> { OrderHint { { "a", "b", "c" } } }));
    EXPECT_EQ(placed(order_model({ OrderHint { { "c", "a" } } }), "c", OrderHint { { "c", "a" } }),
        (std::vector<LayoutHint> { OrderHint { { "c", "a" } } }));
    // Past two, into a line that orders them.
    EXPECT_EQ(placed(order_model({ OrderHint { { "a", "b", "c", "d" } } }), "a",
                  OrderHint { { "b", "c", "a", "d" } }),
        (std::vector<LayoutHint> { OrderHint { { "b", "c", "a", "d" } } }));
}

TEST(Gestures, AnOrderTakesTheElementOutOfTheOtherOrdersAndReplacesItsPins)
{
    // Neither neighbour fits the line that named it: it loses `c`, and the order is a line of its
    // own. The pin along the (downward) flow still holds and stays; the pin across it and the `at`
    // go.
    EXPECT_EQ(
        placed(
            order_model({ OrderHint { { "x", "c", "y" } }, PinHint { "c", Placement::Below, "a" },
                PinHint { "c", Placement::RightOf, "a" }, PinAtHint { "c", 1, 2, { }, { } } }),
            "c", OrderHint { { "a", "c", "b" } }),
        (std::vector<LayoutHint> { OrderHint { { "x", "y" } },
            PinHint { "c", Placement::Below, "a" }, OrderHint { { "a", "c", "b" } } }));
    // One left with fewer than two names goes; an `order` that does not name it stays. An `align`
    // along the row stays; one across it loses `c`.
    EXPECT_EQ(
        placed(order_model({ OrderHint { { "c", "x" } }, OrderHint { { "x", "y" } },
                   OrderHint { { "y", "c", "d" } }, AlignHint { { "c", "d" }, Axis::Horizontal },
                   AlignHint { { "x", "c", "y" }, Axis::Vertical },
                   AlignHint { { "c", "d" }, Axis::Vertical } }),
            "c", OrderHint { { "a", "c", "b" } }),
        (std::vector<LayoutHint> { OrderHint { { "x", "y" } }, OrderHint { { "y", "d" } },
            AlignHint { { "c", "d" }, Axis::Horizontal },
            AlignHint { { "x", "y" }, Axis::Vertical }, OrderHint { { "a", "c", "b" } } }));
    // A line that would not order the ones it passed takes nothing in: `order c a d` without `b`.
    EXPECT_EQ(placed(order_model({ OrderHint { { "c", "a", "d" } } }), "a",
                  OrderHint { { "b", "c", "a", "d" } }),
        (std::vector<LayoutHint> {
            OrderHint { { "c", "d" } }, OrderHint { { "b", "c", "a", "d" } } }));
    // Only the last that names it takes it back in; the earlier ones lose it.
    EXPECT_EQ(
        placed(order_model({ OrderHint { { "x", "c", "y" } }, OrderHint { { "a", "c", "b" } } }),
            "c", OrderHint { { "b", "c", "d" } }),
        (std::vector<LayoutHint> {
            OrderHint { { "x", "y" } }, OrderHint { { "a", "b", "c", "d" } } }));
}

TEST(Gestures, AnEditToAViewTheModelLacksSaysSo)
{
    Model m = sample_model();
    const ViewEdit edit(m, "nope");
    auto placed = edit.place("c", PinHint { "c", Placement::RightOf, "b" });
    ASSERT_FALSE(placed.ok());
    EXPECT_EQ(placed.error().message, "View \"nope\" not found");
    auto sized = edit.size("c", Size { 10, 10 });
    ASSERT_FALSE(sized.ok());
    EXPECT_EQ(sized.error().message, "View \"nope\" not found");
    EXPECT_EQ(edit.connector_label("a->b"), std::nullopt);
    EXPECT_EQ(edit.free_connector_label(), "A");
}

TEST(Gestures, ReplaceTheHintsThatPlaceTheDraggedElement)
{
    Model m = sample_model();
    auto op = dd::test::ok(ViewEdit(m, "v").place("c", PinHint { "c", Placement::RightOf, "b" }));
    Model after = dd::test::apply_ok(m, op);
    EXPECT_EQ(after.views.find("v")->hints,
        (std::vector<LayoutHint> {
            OrderHint { { "b", "c" } }, PinHint { "c", Placement::RightOf, "b" } }));
}

TEST(Gestures, CreateElementsWithFreshIds)
{
    Model m = sample_model();
    EXPECT_EQ(m.fresh_element_id("process"), "process1");
    EXPECT_EQ(create_operation(m, "container", std::string("s")).id, "s.container1");
}

TEST(Gestures, FreshIdsSkipKindsAndMessagesAtAnyLevel)
{
    // The text refuses a library's alias (`c4`) as an element's last name at any level, and an
    // element named like a message.
    auto parsed = dsl::parse(R"(import "c4"
model {
  s = system "S" {
    c1 = container
    c2 = container
    c3 = container
  }
  flow = scenario {
    c5 = s.c1 -> s.c2 "go"
  }
}
)");
    EXPECT_EQ(parsed.model.fresh_element_id("c", std::string("s")), "s.c6");
}

TEST(Gestures, FreshIdsCountAcrossTheWholeModel)
{
    // A new element's name is no other element's anywhere, so it can later move into any
    // container: here `person1` inside the process keeps the next top-level one from taking it.
    auto parsed = dsl::parse(R"(model {
  process1 = process "New process" {
    person1 = person "New person"
  }
}
)");
    EXPECT_EQ(parsed.model.fresh_element_id("person"), "person2");
    EXPECT_EQ(parsed.model.fresh_element_id("person", std::string("process1")), "process1.person2");
    EXPECT_EQ(
        parsed.model.fresh_element_id("process", std::string("process1")), "process1.process2");
}

TEST(Gestures, FreshIdsSkipLineAndScenarioNamesAnywhere)
{
    auto parsed = dsl::parse(R"(model {
  a = system "A"
  b = system "B" {
    person1 = a -> b "uses"
  }
  c = system "C" {
    person2 = scenario {
      a -> b "go"
    }
  }
}
)");
    EXPECT_EQ(parsed.model.fresh_element_id("person"), "person3");
}

TEST(Gestures, ConnectWithTheIdTheTextWillProduce)
{
    auto op = connect_operation(sample_model(), { "b" }, { "c" });
    EXPECT_EQ(std::get<op::AddRelationship>(op).relationship.id, "b->c#2");
}

TEST(Gestures, ConnectAFlowchartCommentAttachesIt)
{
    // What the flowchart library's `connects` says, under the document's alias.
    const std::vector<LineConnection> connects { { "f.annotates", { "f.comment" }, { } } };
    Model m;
    m.libraries = std::vector<LibraryUse> { { "flowchart", "^1", "f" } };
    for (auto [id, kind] :
        { std::pair { "note", "f.comment" }, { "step", "process" }, { "other", "process" } }) {
        Element e;
        e.id = id;
        e.kind = kind;
        m.elements.set(id, e);
    }
    auto from
        = std::get<op::AddRelationship>(connect_operation(m, { "note" }, { "step" }, { }, connects))
              .relationship;
    EXPECT_EQ(from.kind, std::optional<std::string>("f.annotates"));
    EXPECT_EQ(from.source.element, "note");
    // Drawn to the comment, the line still runs from it.
    auto to
        = std::get<op::AddRelationship>(connect_operation(m, { "step" }, { "note" }, { }, connects))
              .relationship;
    EXPECT_EQ(to.kind, std::optional<std::string>("f.annotates"));
    EXPECT_EQ(to.source.element, "note");
    EXPECT_EQ(to.target.element, "step");
    EXPECT_EQ(to.id, "note->step");
    auto plain = std::get<op::AddRelationship>(
        connect_operation(m, { "step" }, { "other" }, { }, connects))
                     .relationship;
    EXPECT_EQ(plain.kind, std::nullopt);
    // Without connections (libraries that declare none), a plain line.
    EXPECT_EQ(std::get<op::AddRelationship>(connect_operation(m, { "note" }, { "step" }))
                  .relationship.kind,
        std::nullopt);
}

TEST(Gestures, ConnectToALineTakesOnlyAKindThatNamesNoTarget)
{
    const std::vector<LineConnection> connects { { "f.flows", { "process" }, { "process" } },
        { "f.annotates", { "f.comment" }, { } } };
    Model m;
    m.libraries = std::vector<LibraryUse> { { "flowchart", "^1", "f" } };
    for (auto [id, kind] :
        { std::pair { "note", "f.comment" }, { "step", "process" }, { "other", "process" } }) {
        Element e;
        e.id = id;
        e.kind = kind;
        m.elements.set(id, e);
    }
    m.relationships.set("next", make_relationship("next", { "step" }, { "other" }));
    const Endpoint next { { }, "next" };
    auto drawn = [&](const Endpoint& from, const Endpoint& to) {
        return std::get<op::AddRelationship>(connect_operation(m, from, to, { }, connects))
            .relationship;
    };
    EXPECT_EQ(drawn({ "note" }, next).kind, std::optional<std::string>("f.annotates"));
    EXPECT_EQ(drawn({ "note" }, next).id, "note->next");
    EXPECT_EQ(drawn(next, { "note" }).source.element, "note"); // it still runs from the comment
    EXPECT_EQ(drawn({ "step" }, next).kind, std::nullopt);
}

TEST(Gestures, DeleteOutermostElementsAndOnlyRelationshipsThatSurviveThem)
{
    Model m = sample_model();
    auto op = delete_operation(m, { { "s", "s.a" }, { "b->s.a", "b->c" } });
    ASSERT_TRUE(op.has_value());
    EXPECT_EQ(*op,
        (Operation {
            op::Batch { { op::RemoveRelationship { "b->c" }, op::RemoveElement { "s" } } } }));
    EXPECT_FALSE(delete_operation(m, { }).has_value());
}

TEST(Session, DeletingDecorationsRemovesTheirLinesBeforeTheElements)
{
    Session session(R"(model {
  a = process "A"
  b = process "B"
}

view v {
  include *
  note "On A" below a
  text "Title"
  // the key
  legend below b
}
)");
    // The note goes with `a` too: the decorations are removed first, the last one first, so each
    // index still names its own.
    Selection selection { { "a" }, { } };
    selection.decorations = { 0, 2, 0 };
    auto op = delete_operation(session.model(), selection, "v");
    ASSERT_TRUE(op.has_value());
    EXPECT_EQ(*op,
        (Operation { op::Batch { { op::RemoveDecoration { "v", 2 }, op::RemoveDecoration { "v", 0 },
            op::RemoveElement { "a" } } } }));
    // Without the view, or past its decorations, nothing is removed for them.
    Selection decorations;
    decorations.decorations = { 1, 7 };
    EXPECT_FALSE(delete_operation(session.model(), decorations).has_value());
    EXPECT_EQ(delete_operation(session.model(), decorations, "v"),
        (std::optional<Operation> { op::RemoveDecoration { "v", 1 } }));
    auto removed = dd::test::ok(session.remove(selection, "v"));
    ASSERT_TRUE(removed.has_value());
    EXPECT_TRUE(removed->minimal);
    EXPECT_EQ(session.source(), R"(model {
  b = process "B"
}

view v {
  include *
  text "Title"
  // the key
}
)");
}

TEST(Session, MovingADecorationPinsItWhereItLands)
{
    Session session(R"(model {
  a = process "A"
  b = process "B"
}

view v {
  include *
  note memo "On A" below a // why
  box "Both" around a b
  note "Sized" at 10, 10 size 80, 40
}
)");
    auto moved = dd::test::ok(session.move_decoration("v", 0, { 120.4, -39.6 }));
    ASSERT_TRUE(moved.has_value());
    EXPECT_TRUE(moved->minimal);
    EXPECT_NE(session.source().find("  note memo \"On A\" at 120, -40 // why\n"), std::string::npos)
        << session.source();
    // Its size stays.
    ASSERT_TRUE(dd::test::ok(session.move_decoration("v", 2, { 20, 30 })).has_value());
    EXPECT_NE(session.source().find("  note \"Sized\" at 20, 30 size 80, 40\n"), std::string::npos)
        << session.source();
    // A box around elements goes with them; a drop where it is changes nothing.
    EXPECT_FALSE(dd::test::ok(session.move_decoration("v", 1, { 0, 0 })).has_value());
    EXPECT_FALSE(dd::test::ok(session.move_decoration("v", 2, { 20, 30 })).has_value());
    // A note with empty text moves too.
    Session blank("model {\n  a = process\n}\n\nview v {\n  include *\n  note \"\" below a\n}\n");
    ASSERT_TRUE(dd::test::ok(blank.move_decoration("v", 0, { 40, 40 })).has_value());
    EXPECT_NE(blank.source().find("  note \"\" at 40, 40\n"), std::string::npos) << blank.source();
    EXPECT_FALSE(session.move_decoration("v", 9, { 0, 0 }));
    EXPECT_FALSE(session.move_decoration("v", 0, { std::nan(""), 0 }));
}

TEST(Session, ResizingADecorationKeepsWhereItGoes)
{
    Session session(R"(model {
  a = process "A"
  b = process "B"
}

view v {
  include *
  note memo "On A" right of a // why
  box "Both" around a b
  text "Title"
  box "Free" at 10, 10 size 80, 40 { dashed false }
  memo -> b
}
)");
    const auto line = [&](std::string_view word) {
        const std::string& text = session.source();
        const std::size_t from = text.find(word);
        return text.substr(from, text.find('\n', from) - from);
    };
    // Its size goes after its side: the layout places it there again, still joined to a.
    const auto sized = dd::test::ok(session.resize_decoration("v", 0, { 300.2, -7, 200.4, 79.6 }));
    ASSERT_TRUE(sized.has_value());
    EXPECT_TRUE(sized->minimal);
    EXPECT_EQ(line("note"), "note memo \"On A\" right of a size 200, 80 // why");
    // One the view places by itself too; at a point, the corner is the box's.
    dd::test::ok(session.resize_decoration("v", 2, { 0, 0, 300, 40 }));
    EXPECT_EQ(line("text"), "text \"Title\" size 300, 40");
    dd::test::ok(session.resize_decoration("v", 3, { -4.6, 10, 95, 0.2 }));
    EXPECT_EQ(line("box \"Free\""), "box \"Free\" at -5, 10 size 95, 1 { dashed false }");
    // The same again, a box around elements and an arrow stay.
    EXPECT_FALSE(dd::test::ok(session.resize_decoration("v", 0, { 0, 0, 200, 80 })).has_value());
    EXPECT_FALSE(dd::test::ok(session.resize_decoration("v", 1, { 0, 0, 9, 9 })).has_value());
    EXPECT_FALSE(dd::test::ok(session.resize_decoration("v", 4, { 0, 0, 9, 9 })).has_value());
    EXPECT_FALSE(session.resize_decoration("v", 9, { 0, 0, 9, 9 }));
    EXPECT_FALSE(session.resize_decoration("v", 0, { 0, 0, std::nan(""), 9 }));
    EXPECT_FALSE(session.resize_decoration("none", 0, { 0, 0, 9, 9 }));

    // Fitted to its content, it has no size; a box has nothing to fit.
    dd::test::ok(session.fit_decoration("v", 0));
    EXPECT_EQ(line("note"), "note memo \"On A\" right of a // why");
    EXPECT_FALSE(dd::test::ok(session.fit_decoration("v", 0)).has_value());
    EXPECT_FALSE(dd::test::ok(session.fit_decoration("v", 3)).has_value());
    EXPECT_FALSE(session.fit_decoration("v", 9));
    EXPECT_TRUE(session.parsed().diagnostics.empty());
}

TEST(Session, ADecorationDroppedOnAnElementIsAttachedToItsSide)
{
    Session session(R"(model {
  a = process "A"
  b = process "B"
}

view v {
  include *
  note "N" at 40, 60 size 200, 80 { fill "#fee" } // why
  legend
  box "Free" at 10, 10 size 80, 40
}
)");
    const auto attached = dd::test::ok(session.attach_decoration("v", 0, "a", Placement::RightOf));
    ASSERT_TRUE(attached.has_value());
    EXPECT_TRUE(attached->minimal);
    EXPECT_NE(
        session.source().find("  note \"N\" right of a size 200, 80 { fill \"#fee\" } // why\n"),
        std::string::npos)
        << session.source();
    const auto drawn = drawn_decorations(dd::test::ok(session.render("v")));
    EXPECT_EQ(drawn.at(0).follows, (std::vector<ElementId> { "a" }));
    EXPECT_FALSE(drawn.at(0).pinned);
    EXPECT_TRUE(drawn.at(2).pinned);
    EXPECT_EQ(drawn.at(0).box.width, 200);
    // Another side, and another element.
    dd::test::ok(session.attach_decoration("v", 0, "a", Placement::Below));
    dd::test::ok(session.attach_decoration("v", 1, "b", Placement::Above));
    EXPECT_NE(session.source().find("  note \"N\" below a size 200, 80 {"), std::string::npos);
    EXPECT_NE(session.source().find("  legend above b\n"), std::string::npos) << session.source();
    // Where it is already, and a box at a place, stay.
    EXPECT_FALSE(
        dd::test::ok(session.attach_decoration("v", 0, "a", Placement::Below)).has_value());
    EXPECT_FALSE(
        dd::test::ok(session.attach_decoration("v", 2, "a", Placement::Below)).has_value());
    EXPECT_FALSE(session.attach_decoration("v", 0, "nope", Placement::Below));
    EXPECT_FALSE(session.attach_decoration("v", 9, "a", Placement::Below));
}

TEST(Session, DrawingAnArrowNamesTheDecorationsItJoins)
{
    Session session(R"(model {
  a = process "A"
  b = process "B"
}

view v {
  include *
  note "On A" below a
  note memo "Memo"
  text "Title"
}
)");
    // From an unnamed note to an element: the note is given a name, then the arrow is added.
    auto drawn = dd::test::ok(
        session.draw_arrow("v", ArrowTarget { .decoration = 0 }, ArrowTarget { .element = "b" }));
    EXPECT_NE(session.source().find("  note note1 \"On A\" below a\n"), std::string::npos)
        << session.source();
    EXPECT_NE(session.source().find("  text \"Title\"\n  note1 -> b\n"), std::string::npos)
        << session.source();
    // From an element to a named note: its name as it is.
    dd::test::ok(
        session.draw_arrow("v", ArrowTarget { .element = "a" }, ArrowTarget { .decoration = 1 }));
    EXPECT_NE(session.source().find("  a -> memo\n"), std::string::npos) << session.source();
    // Between two unnamed ones in one go, each with a name of its own.
    dd::test::ok(
        session.draw_arrow("v", ArrowTarget { .decoration = 2 }, ArrowTarget { .decoration = 1 }));
    EXPECT_NE(session.source().find("  text text1 \"Title\"\n"), std::string::npos)
        << session.source();
    EXPECT_NE(session.source().find("  text1 -> memo\n"), std::string::npos) << session.source();
    EXPECT_TRUE(session.parsed().diagnostics.empty());
    // Not between two elements, to an arrow, or from a decoration to itself.
    EXPECT_FALSE(
        session.draw_arrow("v", ArrowTarget { .element = "a" }, ArrowTarget { .element = "b" }));
    EXPECT_FALSE(
        session.draw_arrow("v", ArrowTarget { .decoration = 1 }, ArrowTarget { .decoration = 3 }));
    EXPECT_FALSE(
        session.draw_arrow("v", ArrowTarget { .decoration = 1 }, ArrowTarget { .decoration = 1 }));
    // An arrow is not dragged.
    EXPECT_FALSE(dd::test::ok(session.move_decoration("v", 3, { 10, 10 })).has_value());
}

TEST(Session, ANoteNamedForAnArrowDoesNotTakeOneWithAnError)
{
    const std::string source = R"(// Shop
model {
  a = process // one
  b = process
}

view v {
  include *
  note "N" below a // why
  text t "T"
  note1 -> a // was for a note that is gone
  t -> b
}
)";
    const auto edited
        = [&](std::initializer_list<std::pair<std::string_view, std::string_view>> changes) {
              std::string text = source;
              for (const auto& [from, to] : changes) {
                  text.replace(text.find(from), from.size(), to);
              }
              return text;
          };
    Session drawing(source);
    dd::test::ok(
        drawing.draw_arrow("v", ArrowTarget { .decoration = 0 }, ArrowTarget { .element = "b" }));
    EXPECT_EQ(drawing.source(),
        edited({ { "note \"N\"", "note note2 \"N\"" },
            { "  t -> b\n", "  t -> b\n  note2 -> b\n" } }));
    // Nor the arrow's own name, or one it writes with a dot.
    for (const std::string_view broken : { "note1 = zed -> a", "a -> .note1" }) {
        const std::string text = edited({ { "note1 -> a", broken } });
        Session beside(text);
        dd::test::ok(beside.draw_arrow(
            "v", ArrowTarget { .decoration = 0 }, ArrowTarget { .element = "b" }));
        EXPECT_EQ(beside.source(),
            edited({ { "note1 -> a", broken }, { "note \"N\"", "note note2 \"N\"" },
                { "  t -> b\n", "  t -> b\n  note2 -> b\n" } }));
    }
    Session moving(source);
    dd::test::ok(moving.reconnect_arrow("v", 2, End::Source, ArrowTarget { .decoration = 0 }));
    EXPECT_EQ(moving.source(),
        edited({ { "note \"N\"", "note note2 \"N\"" }, { "  t -> b", "  note2 -> b" } }));
}

TEST(Session, ReconnectingAnArrowRewritesItWhereItStands)
{
    Session session(R"(model {
  a = process "A"
  b = process "B"
}

view v {
  include *
  note memo "Memo"
  memo -> a // why
  text "Title"
}
)");
    auto moved = dd::test::ok(
        session.reconnect_arrow("v", 1, End::Target, ArrowTarget { .element = "b" }));
    ASSERT_TRUE(moved.has_value());
    EXPECT_TRUE(moved->minimal);
    EXPECT_NE(session.source().find("  memo -> b // why\n"), std::string::npos) << session.source();
    // Its start onto an unnamed text, which is named.
    dd::test::ok(session.reconnect_arrow("v", 1, End::Source, ArrowTarget { .decoration = 2 }));
    EXPECT_NE(session.source().find("  text1 -> b // why\n"), std::string::npos)
        << session.source();
    // Onto where it is: nothing. Onto an element at its decoration end: refused, since both ends
    // would then be elements.
    EXPECT_FALSE(
        dd::test::ok(session.reconnect_arrow("v", 1, End::Target, ArrowTarget { .element = "b" }))
            .has_value());
    EXPECT_FALSE(session.reconnect_arrow("v", 1, End::Source, ArrowTarget { .element = "a" }));
    EXPECT_FALSE(session.reconnect_arrow("v", 0, End::Source, ArrowTarget { .element = "a" }));
}

TEST(Session, DeletingADecorationRemovesTheArrowsAtIt)
{
    Session session(R"(model {
  a = process "A"
}

view v {
  include *
  memo -> a
  note memo "Memo"
  text t "Title"
  t -> memo
  t -> a
}
)");
    Selection selection;
    selection.decorations = { 1 };
    // The arrows go first: a decoration cannot be removed while an arrow ends at it.
    const Model before = session.model();
    auto op = delete_operation(before, selection, "v");
    ASSERT_TRUE(op.has_value());
    EXPECT_EQ(dd::test::apply_ok(before, *op).views.find("v")->decorations.size(), 2u);
    ASSERT_TRUE(dd::test::ok(session.remove(selection, "v")).has_value());
    EXPECT_EQ(session.source(), R"(model {
  a = process "A"
}

view v {
  include *
  text t "Title"
  t -> a
}
)");
}

TEST(Session, DeletingAGroupRemovesItsBlockWithWhatItDeclares)
{
    Session session(R"(model {
  a = process "A"
  group "Outer" {
    b = process "B"
    group "Inner" {
      c = process "C"
    }
  }
  a -> b
}

view v {
  include *
}
)");
    Selection selection;
    selection.groups = { "Outer" };
    auto op = delete_operation(session.model(), selection);
    ASSERT_TRUE(op.has_value());
    EXPECT_EQ(*op,
        (Operation { op::Batch { { op::RemoveElement { "b" }, op::RemoveElement { "c" },
            op::RemoveGroup { "Outer/Inner" }, op::RemoveGroup { "Outer" } } } }));
    auto removed = dd::test::ok(session.remove(selection));
    ASSERT_TRUE(removed.has_value());
    EXPECT_TRUE(removed->minimal);
    EXPECT_EQ(session.source(), R"(model {
  a = process "A"
}

view v {
  include *
}
)");
    EXPECT_TRUE(session.model().groups.empty());
}

TEST(Session, DeletingAGroupKeepsALineWrittenInIt)
{
    Session session(R"(model {
  a = process "A"
  d = process "D"
  group "G" {
    b = process "B"
    a -> d
  }
}

view v {
  include *
}
)");
    Selection selection;
    selection.groups = { "G" };
    auto removed = dd::test::ok(session.remove(selection));
    ASSERT_TRUE(removed.has_value());
    EXPECT_FALSE(session.model().elements.contains("b"));
    EXPECT_TRUE(session.model().relationships.contains("a->d"));
    EXPECT_TRUE(session.model().groups.empty());
}

TEST(Session, DeletingSiblingGroupsOfOneNameKeepsTheOneLeftOut)
{
    Session session(R"(model {
  group "G" {
    a = process "A"
  }
  group "G" {
    b = process "B"
  }
  group "G" {
  }
}

view v {
  include *
}
)");
    Selection selection;
    selection.groups = { "G", "G#2" };
    auto removed = dd::test::ok(session.remove(selection));
    ASSERT_TRUE(removed.has_value());
    EXPECT_TRUE(removed->minimal);
    EXPECT_EQ(session.source(), R"(model {
  group "G" {
  }
}

view v {
  include *
}
)");
}

TEST(Cost, DrawnGroupsTakeTimeInTheViewsSize)
{
    // Groups in groups, each with elements in elements: a scan of the elements per group would be
    // quadratic.
    auto source = [](int n) {
        std::string model = "model {\n";
        for (int i = 0; i < n; ++i) {
            const std::string k = std::to_string(i);
            model += "  group \"G" + k + "\" {\n    group \"H\" {\n      s" + k
                + " = system {\n        x = process\n      }\n";
            model += "      t" + k + " = process\n    }\n  }\n";
        }
        return model + "}\n\nview v {\n  include *\n  layout fixed\n}\n";
    };
    auto seconds = [&](int n) {
        Session session(source(n));
        auto r = dd::test::ok(session.render("v"));
        double best = 1e9;
        for (int run = 0; run < 3; ++run) {
            auto start = std::chrono::steady_clock::now();
            auto groups = drawn_groups(r);
            best = std::min(best,
                std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
            EXPECT_EQ(groups.size(), static_cast<std::size_t>(2 * n));
        }
        return best;
    };
    double small = seconds(100), large = seconds(400);
    // Four times the groups: linear is about 4 times, quadratic about 16.
    EXPECT_LT(large, 10 * small + 0.005) << small << " s for 100, " << large << " s for 400";
}

TEST(Session, DrawnGroupsListWhatADragOfThemMoves)
{
    Session session(R"(model {
  a = process "A"
  group "G" {
    s = system "S" {
      x = process "X"
    }
    group "H" {
      y = process "Y"
    }
  }
}

view v {
  include *
}
)");
    auto r = dd::test::ok(session.render("v"));
    auto groups = drawn_groups(r);
    ASSERT_EQ(groups.size(), 2u);
    EXPECT_EQ(groups[0].id, "G");
    EXPECT_EQ(groups[0].name, "G");
    EXPECT_EQ(groups[0].node, group_node_id("G"));
    EXPECT_EQ(groups[0].members, (std::vector<ElementId> { "s", "s.x", "y" }));
    EXPECT_EQ(groups[0].elements, (std::vector<ElementId> { "s" }));
    EXPECT_EQ(groups[0].parent, std::nullopt);
    EXPECT_EQ(groups[1].id, "G/H");
    EXPECT_EQ(groups[1].elements, (std::vector<ElementId> { "y" }));
    EXPECT_EQ(groups[1].parent, "G");
    EXPECT_EQ(groups[1].members, (std::vector<ElementId> { "y" }));
}

TEST(Gestures, OfferOnlyTheElementsInTheSameBoxAsDropReferences)
{
    // s holds s.a; g is a group drawn round b.
    LayoutGraph graph;
    auto node = [&](std::string id, std::optional<std::string> parent) {
        LayoutNode n;
        n.id = std::move(id);
        n.parent = std::move(parent);
        graph.nodes.push_back(std::move(n));
    };
    node("s", std::nullopt);
    node("s.a", "s");
    node("g", std::nullopt);
    node("b", "g");
    node("c", std::nullopt);
    const std::vector<ElementId> visible { "s", "s.a", "b", "c" };
    // At the top level, a container is a reference and what it holds, or a group holds, is not.
    EXPECT_EQ(drop_candidates(graph, visible, "c"), (std::vector<ElementId> { "s" }));
    // Inside it, only what else it holds: here nothing.
    EXPECT_EQ(drop_candidates(graph, visible, "s.a"), (std::vector<ElementId> { }));
    // A port is none.
    EXPECT_EQ(drop_candidates(graph, visible, "c", NameSet { "s" }), (std::vector<ElementId> { }));
}

TEST(Session, ADragReplacesTheOldPinWithTheNewHint)
{
    Session session(kSource);
    auto op = dd::test::ok(
        ViewEdit(session.model(), "v").place("c", AlignHint { { "b", "c" }, Axis::Vertical }));
    auto r = dd::test::ok(session.apply(op));
    EXPECT_TRUE(r.minimal);
    EXPECT_TRUE(dd::test::contains(r.source, "  include *\n  align b c vertically\n}"));
    EXPECT_TRUE(dd::test::contains(r.source, "// start"));
}

TEST(Session, CheckNotationAddsAndTakesOutItsWarningsWithoutParsingAgain)
{
    // The parse's own warning, for the unknown kind, stays throughout.
    Session session(R"(import "uml"
model {
  a = container "A"
  b = container "B"
  c = uml:class "C"
  x = nosuchkind "X"
}
)");
    EXPECT_FALSE(session.check_notation());
    ASSERT_EQ(session.parsed().diagnostics.size(), 1u);
    const std::string own = session.parsed().diagnostics[0].message;
    const auto parses = session.parse_count();
    session.set_check_notation(true);
    ASSERT_EQ(session.parsed().diagnostics.size(), 2u);
    EXPECT_EQ(session.parsed().diagnostics[0].line, 5);
    EXPECT_EQ(session.parse_count(), parses);
    // An edit keeps it on: the text's update says so too.
    auto created = dd::test::ok(session.create("container"));
    EXPECT_EQ(created.second.result.diagnostics.size(), 2u);
    EXPECT_EQ(session.parsed().diagnostics.size(), 2u);
    session.set_source(session.source() + "model { d = uml:class \"D\" }\n");
    EXPECT_EQ(session.parsed().diagnostics.size(), 3u);
    // Turned off, the parse's own are back, and only they.
    session.set_check_notation(false);
    ASSERT_EQ(session.parsed().diagnostics.size(), 1u);
    EXPECT_EQ(session.parsed().diagnostics[0].message, own);
}

TEST(Session, ConnectCreateAndDeleteRoundTripThroughTheText)
{
    Session session(kSource);
    EXPECT_TRUE(dd::test::ok(session.connect("c", "b", std::string("back"))).minimal);
    auto [id, created] = dd::test::ok(session.create("decision"));
    EXPECT_EQ(id, "decision1");
    EXPECT_TRUE(created.minimal);
    auto removed = dd::test::ok(session.remove({ { "b" }, { } }));
    ASSERT_TRUE(removed.has_value());
    EXPECT_TRUE(removed->minimal);
    EXPECT_EQ(session.source(), R"(model {
  c = process "C"
  decision1 = decision "New decision"
}

view v {
  include *
}
)");
}

namespace {

    /// `line` as an end of another line.
    Endpoint on_line(std::string line) { return Endpoint { { }, std::move(line) }; }

    /// `text` with its one `from` as `to`.
    std::string replaced(std::string text, std::string_view from, std::string_view to)
    {
        const std::size_t at = text.find(from);
        EXPECT_TRUE(at != std::string::npos && text.find(from, at + 1) == std::string::npos)
            << from;
        return at == std::string::npos ? text : text.replace(at, from.size(), to);
    }

    const char* const kCalls = R"(model {
  a = process "A"
  b = process "B"
  c = process "C" {
    // its own line
    c -> a "asks"
  }
  a -> b "calls the shop"  // often
  a -> b
  named = b -> a
}

view v {
  include *
  layout fixed
  route c -> a via 5, 5 to 0.5, 1
}
)";

} // namespace

// A line with an error that names what is not there would be about the new thing of that name.
TEST(Session, WhatIsNewTakesNoNameThatALineWithAnErrorWaitsFor)
{
    const std::string source = "model {\n  a = process\n  b = process\n  a -> b\n"
                               "  process1 -> b // one\n  interface1 -> b // two\n"
                               "  a_b -> b // three\n  x -> scenario1 // four\n}\n"
                               "view v {\n  include *\n}\n";
    auto errors = [](const Session& s) {
        return std::ranges::count(
            s.parsed().diagnostics, dsl::Severity::Error, &dsl::Diagnostic::severity);
    };
    Session session(source);
    ASSERT_EQ(errors(session), 4);
    const auto created = dd::test::ok(session.create("process"));
    EXPECT_EQ(created.first, "process2");
    const auto interface = dd::test::ok(session.add_interface("a", true, "v"));
    EXPECT_EQ(interface.first, "interface2");
    const auto line = dd::test::ok(session.connect(Endpoint { "b" }, on_line("a->b")));
    EXPECT_TRUE(line.minimal);
    EXPECT_TRUE(dd::test::contains(session.source(), "  a_b2 = a -> b\n")) << session.source();
    EXPECT_EQ(fresh_scenario_id(
                  session.model(), dsl::names_on_error_lines(session.source(), session.parsed())),
        "scenario2");
    EXPECT_EQ(errors(session), 4) << session.source();
    for (const std::string note : { "one", "two", "three", "four" }) {
        EXPECT_TRUE(dd::test::contains(session.source(), " // " + note + "\n")) << note;
    }
    // A half-typed line too, whose error is reported on the line after it.
    Session half("model {\n  a = process\n  process1 ->\n  scenario1 =\n  a -> a\n}\n"
                 "view v {\n  include *\n}\n");
    EXPECT_EQ(dd::test::ok(half.create("process")).first, "process2");
    EXPECT_EQ(
        fresh_scenario_id(half.model(), dsl::names_on_error_lines(half.source(), half.parsed())),
        "scenario2");
}

// The hints that placed it where it was go with the move, or the move is refused.
TEST(Session, AMoveBesideAnErrorInItsHintsIsRefused)
{
    const std::string head = "model {\n  a = process\n  b = process\n  sys = system {\n"
                             "    d = container\n  }\n}\nview v {\n  include *\n";
    const Box dropped { 300, 300, 100, 60 };
    Session session(head + "  pin a right of b zz // one\n  pin b below a // two\n}\n");
    const std::string before = session.source();
    const auto moved = session.reparent("v", "b", ElementId("sys"), dropped);
    ASSERT_FALSE(moved.ok()) << session.source();
    EXPECT_TRUE(dd::test::contains(moved.error().message, "while line 10 has an error: "))
        << moved.error().message;
    EXPECT_EQ(session.source(), before);
    // An error that is not about it is not in the way.
    Session other(head + "  rotate sys 3 zz // one\n  pin b below a // two\n}\n");
    ASSERT_TRUE(dd::test::ok(other.reparent("v", "b", ElementId("sys"), dropped)));
    EXPECT_FALSE(dd::test::contains(other.source(), "// two")) << other.source();
    EXPECT_TRUE(dd::test::contains(other.source(), "  rotate sys 3 zz // one\n"));
}

TEST(LinesToLines, ANewLineEndsOnANamedLineByItsName)
{
    Session session(kCalls);
    auto update
        = dd::test::ok(session.connect(Endpoint { "c" }, on_line("named"), std::string("checks")));
    EXPECT_TRUE(update.minimal);
    EXPECT_TRUE(update.renamed_lines.empty());
    EXPECT_EQ(session.source(),
        replaced(kCalls, "  named = b -> a\n", "  named = b -> a\n  c -> named \"checks\"\n"));
    EXPECT_EQ(session.model().relationships.find("c->named")->target, on_line("named"));
    // It starts on one too.
    dd::test::ok(session.connect(on_line("named"), Endpoint { "c" }));
    EXPECT_TRUE(dd::test::contains(session.source(), "\n  named -> c\n")) << session.source();
}

TEST(LinesToLines, ALineWithoutANameTakesOneForIt)
{
    Session session(kCalls);
    dd::test::ok(session.render("v"));
    // From its label, and the line beside it moves up to the id it leaves.
    auto update = dd::test::ok(session.connect(Endpoint { "c" }, on_line("a->b")));
    EXPECT_TRUE(update.minimal);
    EXPECT_EQ(session.source(),
        replaced(replaced(kCalls, "  a -> b \"calls", "  calls_the_shop = a -> b \"calls"),
            "  named = b -> a\n", "  named = b -> a\n  c -> calls_the_shop\n"));
    EXPECT_EQ(update.renamed_lines,
        (std::vector<op::RenameRelationships::Rename> {
            { "a->b", "calls_the_shop" }, { "a->b#2", "a->b" } }));
    EXPECT_EQ(dsl::apply_edits(kCalls, update.edits), session.source());
    // Without a label, from its ends.
    dd::test::ok(session.connect(Endpoint { "c" }, on_line("a->b")));
    EXPECT_TRUE(dd::test::contains(session.source(), "\n  a_b = a -> b\n")) << session.source();
    EXPECT_TRUE(dd::test::contains(session.source(), "\n  c -> a_b\n")) << session.source();
}

TEST(LinesToLines, AnEndMovesOntoALine)
{
    Session session(kCalls);
    // The line is declared in a block, before the one it goes to; its route lets the end go.
    auto moved = dd::test::ok(session.reconnect("c->a", End::Target, on_line("a->b")));
    ASSERT_TRUE(moved.has_value());
    EXPECT_TRUE(moved->update.minimal);
    EXPECT_EQ(moved->id, "c->calls_the_shop");
    EXPECT_TRUE(session.model().relationships.contains(moved->id));
    std::string expected
        = replaced(kCalls, "    c -> a \"asks\"\n", "    c -> calls_the_shop \"asks\"\n");
    expected = replaced(expected, "  a -> b \"calls", "  calls_the_shop = a -> b \"calls");
    expected = replaced(
        expected, "  route c -> a via 5, 5 to 0.5, 1\n", "  route c -> calls_the_shop via 5, 5\n");
    EXPECT_EQ(session.source(), expected);
    // Back on an element.
    moved = dd::test::ok(session.reconnect(moved->id, End::Target, Endpoint { "b" }));
    ASSERT_TRUE(moved.has_value());
    EXPECT_EQ(moved->id, "c->b");
    EXPECT_TRUE(dd::test::contains(session.source(), "\n    c -> b \"asks\"\n"));
    // Where it is already: nothing.
    dd::test::ok(session.reconnect("c->b", End::Target, on_line("named")));
    const std::string before = session.source();
    EXPECT_FALSE(dd::test::ok(session.reconnect("c->named", End::Target, on_line("named"))));
    EXPECT_EQ(session.source(), before);
}

TEST(LinesToLines, AnEndMovesOntoAParallelLineThatTakesAName)
{
    // Naming the first makes the second `a->b`: it is that line which moves, not the first.
    Session session(kCalls);
    auto moved = dd::test::ok(session.reconnect("a->b#2", End::Target, on_line("a->b")));
    ASSERT_TRUE(moved.has_value());
    EXPECT_TRUE(moved->update.minimal);
    EXPECT_EQ(moved->id, "a->calls_the_shop");
    EXPECT_TRUE(dd::test::contains(session.source(),
        "  calls_the_shop = a -> b \"calls the shop\"  // often\n  a -> calls_the_shop\n"))
        << session.source();
}

TEST(LinesToLines, WhatCannotBeSaidIsRefusedAndTheTextStays)
{
    Session session(kCalls);
    dd::test::ok(session.connect(Endpoint { "c" }, on_line("named")));
    const std::string before = session.source();
    // On itself, nothing; on a line that ends on it, an error, and neither line takes a name.
    EXPECT_FALSE(dd::test::ok(session.reconnect("named", End::Source, on_line("named"))));
    auto ring = session.reconnect("named", End::Source, on_line("c->named"));
    ASSERT_FALSE(ring.ok());
    EXPECT_TRUE(dd::test::contains(
        ring.error().message, "cannot end on itself or on a line that ends on it"))
        << ring.error().message;
    EXPECT_FALSE(session.connect(Endpoint { "c" }, on_line("nothing")).ok());
    EXPECT_FALSE(session.connect(Endpoint { "nothing" }, on_line("a->b")).ok());
    // Both ends on one line would be drawn as a point.
    EXPECT_FALSE(session.reconnect("c->named", End::Source, on_line("named")).ok());
    EXPECT_FALSE(session.connect(on_line("named"), on_line("named")).ok());
    EXPECT_FALSE(session.connect(on_line("a->b"), on_line("a->b")).ok());
    EXPECT_EQ(session.source(), before);
}

TEST(LinesToLines, ANameThatFindsAnElementFirstIsRefused)
{
    // `enrol` is a line, and in `a` the element `a.enrol`.
    const std::string source = R"(// head comment
model {
  a = container "A" {
    enrol = process "E"
    x = process "X"
    x -> b "hi"  // tail
  }
  b = container "B"
  enrol = a -> b
  y = process "Y"
  y -> b
}

view v of a {
  include *
}
)";
    Session session(source);
    auto inside = session.reconnect("a.x->b", End::Target, on_line("enrol"));
    ASSERT_FALSE(inside.ok());
    EXPECT_EQ(inside.error().message,
        "A line cannot end on the line \"enrol\" here: that name finds the element \"a.enrol\" "
        "first; give one of them another name");
    EXPECT_EQ(session.source(), source);
    // At the top level the name is the line's, for a new line from inside `a` too.
    EXPECT_TRUE(dd::test::ok(session.connect(Endpoint { "a.x" }, on_line("enrol"))).minimal);
    auto outside = dd::test::ok(session.reconnect("y->b", End::Target, on_line("enrol")));
    ASSERT_TRUE(outside.has_value());
    EXPECT_TRUE(outside->update.minimal);
    EXPECT_TRUE(dd::test::contains(session.source(), "\n  y -> enrol\n")) << session.source();
    EXPECT_TRUE(dd::test::contains(session.source(), "// tail")) << session.source();
}

TEST(LinesToLines, AViewWhereTheNameFindsAnElementGoesByTheMovedLinesName)
{
    // The view is of `a`, where `enrol` is an element, and routes the moved line by its ends.
    const std::string source = R"(// head
model {
  a = container "A" {
    enrol = process "E"
    x = process "X"
  }
  b = container "B"
  enrol = a -> b "e"
  a.x -> b "says hi"  // tail
}

view v of a {
  include x b
  layout fixed
  route x -> b via 1, 1
}
)";
    Session session(source);
    auto moved = dd::test::ok(session.reconnect("a.x->b", End::Target, on_line("enrol")));
    ASSERT_TRUE(moved.has_value());
    EXPECT_TRUE(moved->update.minimal);
    EXPECT_EQ(moved->id, "says_hi");
    std::string expected = replaced(source, "  a.x -> b \"says", "  says_hi = a.x -> enrol \"says");
    expected = replaced(expected, "  route x -> b via", "  route says_hi via");
    EXPECT_EQ(session.source(), expected);
    EXPECT_EQ(moved->update.renamed_lines,
        (std::vector<op::RenameRelationships::Rename> { { "a.x->b", "says_hi" } }));
    // Without a label, the name says where the line goes now.
    const std::string bare = replaced(source, " \"says hi\"", "");
    session.set_source(bare);
    moved = dd::test::ok(session.reconnect("a.x->b", End::Target, on_line("enrol")));
    ASSERT_TRUE(moved.has_value());
    EXPECT_EQ(moved->id, "x_enrol");
    EXPECT_TRUE(dd::test::contains(session.source(), "\n  route x_enrol via 1, 1\n"))
        << session.source();
}

TEST(LinesToLines, ALineTakesNoNameThatAViewsRouteWouldReadAsAnElement)
{
    const std::string source = R"(model {
  a = container "A" {
    enrol = process "E"
    x = process "X"
  }
  b = container "B"
  calls = a -> b
  a.x -> calls "says"
}

view all {
  include *
  layout fixed
  route a.x -> calls via 10, 20
}

view v of a {
  include *
  include b
  layout fixed
  route x -> calls via 300, 200
}
)";
    Session session(source);
    const Relationship calls = *session.model().relationships.find("calls");
    auto taken = update_relationship_operation(session.model(), calls, "enrol");
    ASSERT_FALSE(taken.ok());
    EXPECT_EQ(taken.error().message,
        "View \"v\" routes or connects a line that ends on this one, and \"enrol\" is the element "
        "\"a.enrol\" there: use another name, or name that line first");
    // The Name field says it while the name is typed.
    const auto problems = relationship_problems(session.model(), calls, "enrol");
    ASSERT_EQ(problems.size(), 1u);
    EXPECT_EQ(problems[0].message, taken.error().message);
    EXPECT_TRUE(relationship_problems(session.model(), calls, "asks").empty());
    // Once that line has a name the view goes by it, and in the other view the name is the line's.
    const std::string named = replaced(source, "  a.x -> calls \"says\"", "  says = a.x -> calls");
    for (const std::string& free : { replaced(replaced(named, "route a.x -> calls", "route says"),
                                         "route x -> calls", "route says"),
             replaced(source, "  route x -> calls via 300, 200\n", "") }) {
        session.set_source(free);
        ASSERT_TRUE(session.parsed().diagnostics.empty())
            << session.parsed().diagnostics[0].message;
        auto op = update_relationship_operation(
            session.model(), *session.model().relationships.find("calls"), "enrol");
        ASSERT_TRUE(op.ok()) << op.error().message;
        ASSERT_TRUE(op->has_value());
        EXPECT_TRUE(dd::test::ok(session.apply(**op)).minimal);
    }
}

TEST(LinesToLines, ABendInAViewWhereTheNameFindsAnElementNamesTheLine)
{
    const std::string source = R"(// head
model {
  a = container "A" {
    enrol = process "E"
    x = process "X"
  }
  b = container "B"
  enrol = a -> b "e"
  a.x -> enrol "says"  // tail
}

view v of a {
  include *
  include b
  layout fixed
}

view all {
  include *
  layout fixed
}
)";
    Session session(source);
    const std::string named = replaced(source, "  a.x -> enrol", "  says = a.x -> enrol");
    auto bent = dd::test::ok(session.reroute("v", "a.x->enrol", { { 300, 200 } }));
    ASSERT_TRUE(bent.has_value());
    EXPECT_TRUE(bent->minimal);
    EXPECT_EQ(bent->renamed_lines,
        (std::vector<op::RenameRelationships::Rename> { { "a.x->enrol", "says" } }));
    EXPECT_EQ(session.source(),
        replaced(named, "  include b\n  layout fixed\n",
            "  include b\n  layout fixed\n  route says via 300, 200\n"));
    // The name stays while the route needs it.
    Relationship says = *session.model().relationships.find("says");
    auto unnamed = update_relationship_operation(session.model(), says, std::nullopt);
    ASSERT_FALSE(unnamed.ok());
    EXPECT_EQ(unnamed.error().message,
        "View \"v\" routes or connects this line, and \"enrol\", which it ends on, is the element "
        "\"a.enrol\" there, so it keeps a name");
    // As connectors too; clearing what is not there names nothing.
    session.set_source(source);
    EXPECT_FALSE(dd::test::ok(session.set_connector("v", "a.x->enrol", std::nullopt)));
    EXPECT_EQ(session.source(), source);
    dd::test::ok(session.set_connector("v", "a.x->enrol", "K"));
    EXPECT_TRUE(dd::test::contains(session.source(), "\n  connector \"K\" says\n"))
        << session.source();
    // Where the name finds the line, the view goes by the ends.
    session.set_source(source);
    dd::test::ok(session.reroute("all", "a.x->enrol", { { 300, 200 } }));
    EXPECT_EQ(session.source(),
        replaced(source, "  layout fixed\n}\n\nview all {\n  include *\n  layout fixed\n",
            "  layout fixed\n}\n\nview all {\n  include *\n  layout fixed\n"
            "  route a.x -> enrol via 300, 200\n"));
}

TEST(Session, TellsItsListenerAboutEveryChange)
{
    Session session(kSource);
    std::vector<std::string> heard;
    session.set_listener([&](const SessionEvent& e) {
        if (e.kind == SessionEvent::Kind::Libraries) {
            heard.push_back("libraries");
            return;
        }
        EXPECT_EQ(session.source() == std::string(e.before), false);
        heard.push_back(e.update ? "update" : "text");
    });
    session.set_source(kSource + std::string("\n"));
    dd::test::ok(session.connect("c", "b"));
    session.refresh_libraries();
    session.set_listener({ });
    session.set_source(kSource);
    EXPECT_EQ(heard, (std::vector<std::string> { "text", "update", "libraries" }));
}

TEST(Session, RendersViewsAndTurnsADropIntoAHint)
{
    Session session(kSource);
    auto rendered = dd::test::ok(session.render("v"));
    EXPECT_TRUE(rendered.geometry.nodes.contains("b"));
    EXPECT_TRUE(dd::test::contains(rendered.scene.content, "data-id=\"b\""));
    const Box b = *rendered.geometry.nodes.find("b");
    // Drop `c` well to the right of `b`, level with it: an alignment, across the flow, so one
    // layer.
    auto update = dd::test::ok(session.drop("v", "c", Box { b.x + 400, b.y, b.width, b.height }));
    ASSERT_TRUE(update.has_value());
    EXPECT_TRUE(dd::test::contains(session.source(), "  align b c\n")) << session.source();
    EXPECT_FALSE(dd::test::contains(session.source(), "pin c below b"));
}

TEST(Session, ADropElsewhereInItsLayerWritesAnOrderTheLayoutFollows)
{
    Session session("model {\n  a = process \"A\"\n  b = process \"B\"\n  c = process \"C\"\n  d = "
                    "process \"D\"\n"
                    "  a -> b\n  a -> c\n  a -> d\n}\n\nview v {\n  include *\n}\n");
    auto rendered = dd::test::ok(session.render("v"));
    std::vector<std::pair<double, ElementId>> row;
    for (const char* id : { "b", "c", "d" }) {
        row.emplace_back(rendered.geometry.nodes.find(id)->x, id);
    }
    std::sort(row.begin(), row.end());
    const ElementId first = row.front().second, last = row.back().second;
    const Box from = *rendered.geometry.nodes.find(last);
    const Box before = *rendered.geometry.nodes.find(first);
    const ElementId middle = row[1].second;
    // The last of the row dropped before the first: it passed both.
    auto update = dd::test::ok(
        session.drop("v", last, Box { before.x - 80, from.y + 5, from.width, from.height }));
    ASSERT_TRUE(update.has_value());
    EXPECT_TRUE(dd::test::contains(
        session.source(), "  include *\n  order " + last + " " + first + " " + middle + "\n}"))
        << session.source();
    auto after = dd::test::ok(session.render("v"));
    EXPECT_LT(after.geometry.nodes.find(last)->x, after.geometry.nodes.find(first)->x);
    EXPECT_TRUE(after.geometry.ignored_hints.empty());
}

TEST(Session, ADraggedBoxsRowIsWorkedOutAgainAfterAnEdit)
{
    const std::string row
        = "model {\n  a = process \"A\"\n  b = process \"B\"\n  c = process \"C\"\n"
          "  a -> b\n  a -> c\n}\n\nview v {\n  include *\n}\n";
    Session session(row);
    const Box c = *dd::test::ok(session.render("v")).geometry.nodes.find("c");
    // Before the edit, only `b` shares the row; after it, `d` too.
    (void)dd::test::ok(
        session.drop_hint("v", "c", Box { c.x + 400, c.y, c.width, c.height }, false));
    std::string more = row;
    more.replace(more.find("}\n\nview"), 1, "  d = process \"D\"\n  a -> d\n}");
    session.set_source(more);
    auto g = dd::test::ok(session.render("v")).geometry;
    const Box b = *g.nodes.find("b");
    const Box d = *g.nodes.find("d");
    const Box c2 = *g.nodes.find("c");
    // To the far end from where it is: past `d` when `d` is on that side.
    const bool rightmost = c2.x > b.x && c2.x > d.x;
    const double to = rightmost ? std::min(b.x, d.x) - 400 : std::max(b.x, d.x) + 400;
    auto hint
        = dd::test::ok(session.drop_hint("v", "c", Box { to, c2.y, c2.width, c2.height }, false));
    ASSERT_TRUE(hint && std::holds_alternative<OrderHint>(*hint));
    const auto& names = std::get<OrderHint>(*hint).elements;
    EXPECT_EQ(rightmost ? names.front() : names.back(), "c");
    if (rightmost || d.x > c2.x) {
        EXPECT_NE(std::ranges::find(names, "d"), names.end()) << testing::PrintToString(names);
    }
}

TEST(Session, ALifelineDroppedAmongTheOthersIsReordered)
{
    Session session("model {\n  a = person \"A\"\n  b = system \"B\"\n  c = system \"C\"\n"
                    "  pay = scenario {\n    a -> b \"pay\"\n    b -> c \"charge\"\n  }\n}\n\n"
                    "view s of pay {\n  layout sequence\n}\n");
    auto rendered = dd::test::ok(session.render("s"));
    const Box a = *rendered.geometry.nodes.find("a");
    const Box c = *rendered.geometry.nodes.find("c");
    // A plain drag, let go far below the heads: still a reorder, never a pin a sequence ignores.
    auto update = dd::test::ok(
        session.drop("s", "c", Box { a.x - 60, c.y + 200, c.width, c.height }, true));
    ASSERT_TRUE(update.has_value());
    EXPECT_TRUE(dd::test::contains(session.source(), "  layout sequence\n  order c a b\n}"))
        << session.source();
    auto after = dd::test::ok(session.render("s"));
    EXPECT_LT(after.geometry.nodes.find("c")->x, after.geometry.nodes.find("a")->x);
    // Dropped again between `a` and `b`, it goes into the same line.
    const Box a2 = *after.geometry.nodes.find("a");
    const Box b2 = *after.geometry.nodes.find("b");
    const Box c2 = *after.geometry.nodes.find("c");
    const double between = (a2.x + a2.width / 2 + b2.x + b2.width / 2) / 2;
    ASSERT_TRUE(dd::test::ok(
        session.drop("s", "c", Box { between - c2.width / 2, c2.y, c2.width, c2.height }, true)));
    EXPECT_TRUE(dd::test::contains(session.source(), "  layout sequence\n  order a c b\n}"))
        << session.source();
    // At its own place, nothing is written.
    const Box c3 = *dd::test::ok(session.render("s")).geometry.nodes.find("c");
    EXPECT_FALSE(dd::test::ok(
        session.drop("s", "c", Box { c3.x + 5, c3.y + 300, c3.width, c3.height }, true)));
}

TEST(Session, ALifelineDroppedPastTwoOthersLandsThere)
{
    Session session("model {\n  a = person \"A\"\n  b = system \"B\"\n  c = system \"C\"\n"
                    "  pay = scenario {\n    a -> b \"pay\"\n    b -> c \"charge\"\n  }\n}\n\n"
                    "view s of pay {\n  layout sequence\n}\n");
    auto rendered = dd::test::ok(session.render("s"));
    const Box a = *rendered.geometry.nodes.find("a");
    const Box c = *rendered.geometry.nodes.find("c");
    ASSERT_TRUE(
        dd::test::ok(session.drop("s", "a", Box { c.x + 200, a.y, a.width, a.height }, true)));
    EXPECT_TRUE(dd::test::contains(session.source(), "  layout sequence\n  order b c a\n}"))
        << session.source();
    auto after = dd::test::ok(session.render("s")).geometry;
    EXPECT_LT(after.nodes.find("b")->x, after.nodes.find("c")->x);
    EXPECT_LT(after.nodes.find("c")->x, after.nodes.find("a")->x);
}

TEST(Session, AnOrderRewrittenKeepsTheNamesAsWritten)
{
    Session session(R"(model {
  shop = system "Shop" {
    web = container "Web"
    api = container "API"
    db = container "DB"
  }
}

view inside of shop {
  include *
  order web api db  // the row
}
)");
    auto op = dd::test::ok(ViewEdit(session.model(), "inside")
            .place("shop.db", OrderHint { { "shop.web", "shop.db", "shop.api" } }));
    ASSERT_TRUE(dd::test::ok(session.apply(op)).minimal);
    EXPECT_TRUE(dd::test::contains(session.source(), "  order web db api  // the row\n"))
        << session.source();
}

TEST(Session, OnlyBoxesOfTheSameContainerAndLanesShareALayer)
{
    // `pack` is in another lane than `bill`, and the lanes themselves are no mates.
    Session lanes(R"(kind partition = group { shape swimlane }
model {
  finance = partition "Finance"
  logistics = partition "Logistics"
  start = process "Start" in finance
  bill = process "Bill" in finance
  pack = process "Pack" in logistics
  ship = process "Ship" in logistics
  audit = process "Audit" in finance
  start -> bill
  start -> audit
  start -> pack
  pack -> ship
}

view v {
  include *
}
)");
    auto g = dd::test::ok(lanes.render("v")).geometry;
    bool ordered = false;
    for (const char* id : { "bill", "pack" }) {
        const Box b = *g.nodes.find(id);
        for (double dx : { -300.0, -150.0, 150.0, 300.0 }) {
            auto hint = dd::test::ok(
                lanes.drop_hint("v", id, Box { b.x + dx, b.y, b.width, b.height }, false));
            if (const auto* order = hint ? std::get_if<OrderHint>(&*hint) : nullptr) {
                ordered = true;
                for (const auto& e : order->elements) {
                    EXPECT_TRUE(e == id || (std::string(id) == "bill" ? e == "audit" : e == "ship"))
                        << id << " " << e;
                }
            }
        }
    }
    // Across its own lane's row, a box is ordered with the one beside it there.
    for (const char* id : { "bill", "audit" }) {
        const Box b = *g.nodes.find(id);
        for (const char* other : { "bill", "audit" }) {
            const Box o = *g.nodes.find(other);
            if (std::string_view(other) == id) {
                continue;
            }
            ASSERT_NEAR(o.y, b.y, 1) << "bill and audit share a row";
            const double past = o.x > b.x ? o.x + o.width : o.x - b.width;
            auto hint = dd::test::ok(
                lanes.drop_hint("v", id, Box { past, b.y, b.width, b.height }, false));
            if (hint && std::holds_alternative<OrderHint>(*hint)) {
                ordered = true;
            }
        }
    }
    EXPECT_TRUE(ordered) << "no drop in a lane wrote an order";
    // A grouped box's mates are its group's: `c` dragged over `a` and `b` passes none of them.
    Session grouped(R"(model {
  group "Left" {
    a = process "A"
    b = process "B"
  }
  group "Right" {
    c = process "C"
    d = process "D"
  }
}

view v {
  include *
}
)");
    auto gg = dd::test::ok(grouped.render("v")).geometry;
    const Box c = *gg.nodes.find("c");
    const Box a = *gg.nodes.find("a");
    auto hint
        = dd::test::ok(grouped.drop_hint("v", "c", Box { a.x, c.y, c.width, c.height }, false));
    if (const auto* order = hint ? std::get_if<OrderHint>(&*hint) : nullptr) {
        for (const auto& e : order->elements) {
            EXPECT_TRUE(e == "c" || e == "d") << e;
        }
    }
}

TEST(Session, ABoxDrawnRoundItsMembersIsNoMate)
{
    // `team` is drawn round `a` and `b` (they are `in` it), and no layer holds it.
    Session session(R"(model {
  team = system "Team"
  z = process "Z"
  a = process "A" in team
  b = process "B" in team
  x = process "X"
  y = process "Y"
  z -> a
  z -> b
  z -> x
  z -> y
}

view v {
  include *
}
)");
    auto g = dd::test::ok(session.render("v")).geometry;
    bool ordered_with_member = false;
    for (const char* id : { "a", "b", "x", "y" }) {
        const Box b = *g.nodes.find(id);
        for (double dx : { -480.0, -360.0, -240.0, -120.0, 120.0, 240.0, 360.0, 480.0 }) {
            auto hint = dd::test::ok(
                session.drop_hint("v", id, Box { b.x + dx, b.y, b.width, b.height }, false));
            if (const auto* order = hint ? std::get_if<OrderHint>(&*hint) : nullptr) {
                EXPECT_EQ(std::ranges::find(order->elements, "team"), order->elements.end())
                    << id << " " << dx;
                // The members share the row with the others: a box drawn round them splits no
                // layer.
                const bool member = id[0] == 'a' || id[0] == 'b';
                for (const auto& e : order->elements) {
                    if (e != id && (e == "a" || e == "b") != member) {
                        ordered_with_member = true;
                    }
                }
            }
        }
    }
    EXPECT_TRUE(ordered_with_member) << "no drop ordered a member with a box outside the group";
    // Nor is it ordered itself.
    const Box team = *g.nodes.find("team");
    auto own = dd::test::ok(session.drop_hint(
        "v", "team", Box { team.x + 300, team.y, team.width, team.height }, false));
    EXPECT_FALSE(own && std::holds_alternative<OrderHint>(*own));
}

TEST(Session, AnAlignAcrossTheRowLosesTheBoxAndKeepsItsNames)
{
    Session session(R"(model {
  shop = system "Shop" {
    web = container "Web"
    api = container "API"
    db = container "DB"
  }
}

view inside of shop {
  include *
  align web api db vertically
}
)");
    auto op = dd::test::ok(ViewEdit(session.model(), "inside")
            .place("shop.db", OrderHint { { "shop.db", "shop.web" } }));
    ASSERT_TRUE(dd::test::ok(session.apply(op)).minimal);
    EXPECT_TRUE(dd::test::contains(session.source(), "  align web api vertically\n"))
        << session.source();
}

TEST(Session, ADropInADocumentWithoutViewsWritesTheView)
{
    // No `view` block: the canvas shows the implied default view, so the drop writes that view.
    Session session("model {\n  user = person \"Customer\"\n  shop = system \"Shop\"\n  user -> "
                    "shop \"browses\"\n}\n");
    const Box shop = *dd::test::ok(session.render("default")).geometry.nodes.find("shop");
    Box to { shop.x + 300, shop.y + 200, shop.width, shop.height };
    auto update = dd::test::ok(session.drop("default", "shop", to, true));
    ASSERT_TRUE(update.has_value());
    EXPECT_TRUE(dd::test::contains(session.source(), "view default {"));
    EXPECT_TRUE(dd::test::contains(session.source(), "pin shop at"));
    EXPECT_TRUE(dd::test::contains(session.source(), "user -> shop \"browses\""));
    const Box after = *dd::test::ok(session.render("default")).geometry.nodes.find("shop");
    EXPECT_NEAR(after.x, to.x, 1);
    EXPECT_NEAR(after.y, to.y, 1);
}

TEST(Session, AnExactDropInALaidOutViewLandsWhereItWasLetGo)
{
    // The canvas's plain drag: the node stays where it is dropped, the layout arranges the rest.
    Session session(kSource);
    const Box b = *dd::test::ok(session.render("v")).geometry.nodes.find("b");
    Box to { b.x + 400, b.y + 300, b.width, b.height };
    auto update = dd::test::ok(session.drop("v", "b", to, true));
    ASSERT_TRUE(update.has_value());
    auto rendered = dd::test::ok(session.render("v"));
    const Box after = *rendered.geometry.nodes.find("b");
    EXPECT_NEAR(after.x, to.x, 1);
    EXPECT_NEAR(after.y, to.y, 1);
}

// ── Fixed views: resizing nodes and dragging bend points ──

namespace {

    const char* const kFixed = R"(model {
  a = process "A"
  b = process "B"
  pay = a -> b "pays"
  a -> b
}

view v {
  include *
  layout fixed
  pin a at 40, 40   // the source
  pin b at 300, 40 size 120, 60
  route pay via 200, 0 from 1, 0.5
  note "Draft" at 0, 200
}
)";

} // namespace

TEST(FixedView, AResizeWritesTheSizeIntoThePinWhereItStands)
{
    Session session(kFixed);
    auto r = dd::test::ok(session.resize("v", "a", Box { 30.4, 40, 150.6, 70 }));
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(r->minimal);
    EXPECT_TRUE(dd::test::contains(
        session.source(), "  pin a at 30, 40 size 151, 70   // the source\n  pin b"));
    auto rendered = dd::test::ok(session.render("v"));
    EXPECT_EQ(*rendered.geometry.nodes.find("a"), (Box { 30, 40, 151, 70 }));
    // The same box again changes nothing.
    EXPECT_FALSE(dd::test::ok(session.resize("v", "a", Box { 30, 40, 151, 70 })).has_value());
}

TEST(FixedView, AResizeOfAnUnpinnedNodeAddsAPin)
{
    Session session(kFixed);
    ASSERT_TRUE(dd::test::ok(session.resize("v", "b", Box { 300, 40, 100, 50 })).has_value());
    ASSERT_TRUE(dd::test::ok(session.resize("v", "a", Box { 0, 0, 80, 40 })).has_value());
    EXPECT_TRUE(dd::test::contains(session.source(), "pin b at 300, 40 size 100, 50\n"));
    EXPECT_TRUE(dd::test::contains(session.source(), "pin a at 0, 0 size 80, 40"));
}

TEST(FixedView, FittingDropsThePinnedSizeAndKeepsThePlace)
{
    Session session(kFixed);
    const Box natural = *dd::test::ok(session.render("v")).geometry.nodes.find("a");
    ASSERT_TRUE(dd::test::ok(session.resize("v", "a", Box { 30, 40, 300, 200 })).has_value());
    auto r = dd::test::ok(session.fit("v", { "a", "b" }));
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(dd::test::contains(
        session.source(), "  pin a at 30, 40   // the source\n  pin b at 300, 40\n  route"));
    auto rendered = dd::test::ok(session.render("v"));
    EXPECT_EQ(*rendered.geometry.nodes.find("a"), (Box { 30, 40, natural.width, natural.height }));
    // Already fitted: nothing to change.
    EXPECT_FALSE(dd::test::ok(session.fit("v", { "a", "b" })).has_value());
    EXPECT_FALSE(session.fit("v", { "nope" }).ok());
    EXPECT_FALSE(session.fit("nope", { "a" }).ok());
}

TEST(FixedView, FittingAContainerMakesItAsLargeAsItsChildrenAsk)
{
    Session session(R"(model {
  shop = system "Shop" {
    web = container "Web"
  }
}

view v {
  include *
  layout fixed
  pin shop at 0, 0 size 600, 400
  size shop 500, 500
  pin shop.web at 100, 120
}
)");
    ASSERT_TRUE(dd::test::ok(session.fit("v", { "shop" })).has_value());
    EXPECT_FALSE(dd::test::contains(session.source(), "size"));
    EXPECT_TRUE(
        dd::test::contains(session.source(), "  pin shop at 0, 0\n  pin shop.web at 100, 120\n}"));
    auto rendered = dd::test::ok(session.render("v"));
    const Box& shop = *rendered.geometry.nodes.find("shop");
    const Box& web = *rendered.geometry.nodes.find("shop.web");
    EXPECT_EQ(web, (Box { 100, 120, web.width, web.height }));
    EXPECT_EQ(shop, (Box { 0, 0, 100 + web.width + 20, 120 + web.height + 20 }));
}

TEST(FixedView, AMoveIsAlwaysExactAndKeepsTheSize)
{
    Session session(kFixed);
    dd::test::ok(session.render("v"));
    // Dropped right next to `a`, which a layered view would turn into an alignment.
    auto r = dd::test::ok(session.drop("v", "b", Box { 400.2, 41, 120, 60 }));
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(dd::test::contains(session.source(), "  pin b at 400, 41 size 120, 60\n  route"));
}

TEST(LaidOutView, AResizeWritesASizeTheLayoutKeeps)
{
    Session session(kSource);
    auto r = dd::test::ok(session.resize("v", "b", Box { 12, 7, 200.4, 90 }));
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(
        dd::test::contains(session.source(), "  pin c below b   // dragged\n  size b 200, 90\n}"));
    auto rendered = dd::test::ok(session.render("v"));
    EXPECT_EQ(rendered.geometry.nodes.find("b")->width, 200);
    EXPECT_EQ(rendered.geometry.nodes.find("b")->height, 90);
    // Again: rewritten where it stands; the same size changes nothing.
    ASSERT_TRUE(dd::test::ok(session.resize("v", "b", Box { 0, 0, 180, 60 })).has_value());
    EXPECT_TRUE(dd::test::contains(session.source(), "  size b 180, 60\n}"));
    EXPECT_FALSE(dd::test::ok(session.resize("v", "b", Box { 0, 0, 180, 60 })).has_value());
    // Bend points still need a fixed view.
    EXPECT_FALSE(session.reroute("v", "b->c", { { 1, 2 } }).ok());
}

TEST(FixedView, FittingAContainerWithoutASizeChangesOnlyWhatHasOne)
{
    Session session(R"(model {
  shop = system "Shop" {
    web = container "Web"
  }
}

view v {
  include *
  layout fixed
  pin shop at 0, 0
  pin shop.web at 100, 120 size 300, 200
}
)");
    // A container pinned without a size is as large as its children ask already.
    EXPECT_FALSE(dd::test::ok(session.fit("v", { "shop" })).has_value());
    ASSERT_TRUE(dd::test::ok(session.fit("v", { "shop", "shop.web" })).has_value());
    EXPECT_TRUE(
        dd::test::contains(session.source(), "  pin shop at 0, 0\n  pin shop.web at 100, 120\n}"));
    EXPECT_FALSE(dd::test::ok(session.fit("v", { "shop", "shop.web" })).has_value());
}

TEST(LaidOutView, FittingRemovesTheSizeInOneStep)
{
    Session session(kSource);
    const Box natural = *dd::test::ok(session.render("v")).geometry.nodes.find("b");
    ASSERT_TRUE(dd::test::ok(session.resize("v", "b", Box { 0, 0, 300, 200 })).has_value());
    std::string sized = session.source();
    // Two sizes for one element (typed by hand): both go, as one update.
    sized.replace(sized.find("  size b 300, 200\n"), 0, "  size b 10, 10\n");
    session.set_source(sized);
    auto r = dd::test::ok(session.fit("v", { "b" }));
    ASSERT_TRUE(r.has_value());
    EXPECT_FALSE(dd::test::contains(session.source(), "size b"));
    EXPECT_TRUE(dd::test::contains(session.source(), "  pin c below b   // dragged\n}"));
    auto rendered = dd::test::ok(session.render("v"));
    EXPECT_EQ(rendered.geometry.nodes.find("b")->width, natural.width);
    EXPECT_EQ(rendered.geometry.nodes.find("b")->height, natural.height);
    EXPECT_FALSE(dd::test::ok(session.fit("v", { "b", "c" })).has_value());
}

TEST(LaidOutView, ARotationIsWrittenRewrittenAndRemoved)
{
    Session session(kSource);
    ASSERT_TRUE(dd::test::ok(session.rotate("v", "b", 30.04)).has_value());
    EXPECT_TRUE(dd::test::contains(session.source(), "  rotate b 30\n}"));
    auto rendered = dd::test::ok(session.render("v"));
    ASSERT_TRUE(rendered.geometry.rotations.find("b"));
    EXPECT_EQ(*rendered.geometry.rotations.find("b"), 30);
    EXPECT_TRUE(dd::test::contains(rendered.scene.content, "transform=\"rotate(30 "));
    ASSERT_TRUE(dd::test::ok(session.rotate("v", "b", 405)).has_value()); // 405° is 45°
    EXPECT_TRUE(dd::test::contains(session.source(), "  rotate b 45\n}"));
    EXPECT_FALSE(dd::test::ok(session.rotate("v", "b", 45)).has_value());
    ASSERT_TRUE(dd::test::ok(session.rotate("v", "b", 360)).has_value());
    EXPECT_FALSE(dd::test::contains(session.source(), "rotate"));
}

TEST(LaidOutView, ATurnedNodeTakesTheRoomOfItsTurnedShape)
{
    Session session(kSource);
    dd::test::ok(session.rotate("v", "b", 90));
    auto r = dd::test::ok(session.render("v"));
    Box b = *r.geometry.nodes.find("b");
    Box c = *r.geometry.nodes.find("c");
    // The box stays the unturned shape; the layout made room for the turned one, so `c` below it
    // starts lower than with an upright `b`.
    Session upright(kSource);
    auto u = dd::test::ok(upright.render("v"));
    EXPECT_EQ(b.width, u.geometry.nodes.find("b")->width);
    EXPECT_GT(c.y - u.geometry.nodes.find("c")->y, (b.width - b.height) / 2 - 1);
    // The line from b to c meets b's turned outline: its bottom edge, turned, is b's half width
    // below the centre.
    const auto& points = r.geometry.edges.find("b->c")->points;
    EXPECT_NEAR(points.front().y, b.y + b.height / 2 + b.width / 2, 0.05);
}

TEST(FixedView, DraggedBendPointsRewriteTheRouteByItsNameAndKeepWhereItLeaves)
{
    Session session(kFixed);
    auto r = dd::test::ok(session.reroute("v", "pay", { { 210.4, -10 }, { 250, -10 } }));
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(r->minimal);
    EXPECT_TRUE(dd::test::contains(
        session.source(), "  route pay via 210, -10 250, -10 from 1, 0.5\n  note"));
    EXPECT_FALSE(
        dd::test::ok(session.reroute("v", "pay", { { 210, -10 }, { 250, -10 } })).has_value());
}

TEST(FixedView, AnUnnamedEdgeAmongOthersBetweenItsEndsIsNamedForItsRoute)
{
    Session session(kFixed);
    auto r = dd::test::ok(session.reroute("v", "a->b", { { 100, 150 } }));
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(r->minimal);
    // `pay` joins a and b too, so `route a -> b` would not say which line: the line takes a name.
    EXPECT_TRUE(dd::test::contains(session.source(), "  pay = a -> b \"pays\"\n  a_b = a -> b\n}"));
    EXPECT_TRUE(dd::test::contains(session.source(), "  route a_b via 100, 150\n}"));
    auto rendered = dd::test::ok(session.render("v"));
    ASSERT_NE(rendered.geometry.edges.find("a_b"), nullptr);
    const auto& points = rendered.geometry.edges.find("a_b")->points;
    ASSERT_EQ(points.size(), 3u);
    EXPECT_EQ(points[1], (Point { 100, 150 }));
}

TEST(FixedView, NamingALineForItsRouteReportsTheIdsThatMove)
{
    // Naming "x" makes "y" the first unnamed line, `a->b`: a selection of `a->b` must move to `x`.
    Session session(R"(model {
  a = process
  b = process
  pay = a -> b "pays"
  a -> b "x"
  a -> b "y"
}

view v {
  include *
  layout fixed
}
)");
    dd::test::ok(session.render("v"));
    auto r = dd::test::ok(session.reroute("v", "a->b", { { 100, 150 } }));
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(r->minimal);
    EXPECT_TRUE(dd::test::contains(session.source(), "  x = a -> b \"x\"\n"));
    EXPECT_EQ(r->renamed_lines,
        (std::vector<op::RenameRelationships::Rename> { { "a->b", "x" }, { "a->b#2", "a->b" } }));
    Selection selected = follow_line_renames(Selection { { }, { "a->b" } }, r->renamed_lines);
    EXPECT_EQ(selected.relationships, (std::vector<RelationshipId> { "x" }));
    // The last layout follows too: the rerouted line keeps its geometry under its name.
    auto rendered = dd::test::ok(session.render("v"));
    ASSERT_NE(rendered.geometry.edges.find("x"), nullptr);
    EXPECT_EQ(rendered.geometry.edges.find("x")->points[1], (Point { 100, 150 }));
}

TEST(FixedView, ReconnectingOntoARoutedPairReportsTheMovedLinesId)
{
    Session session(R"(model {
  a = process
  b = process
  c = process
  a -> b "first"
  a -> c "second"
}

view v {
  include *
  layout fixed
  route a -> b via 5, 5
}
)");
    auto r = dd::test::ok(session.reconnect("a->c", End::Target, Endpoint { "b" }));
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(r->update.minimal);
    // "first" took a name for its route; the moved line is the one unnamed line from a to b.
    EXPECT_TRUE(dd::test::contains(session.source(), "  first = a -> b \"first\"\n"));
    EXPECT_EQ(r->id, "a->b");
    EXPECT_EQ(session.model().relationships.find(r->id)->label, "second");
}

TEST(FixedView, AnOlderNumberedRouteStaysAsWrittenWhenAnotherLineIsRouted)
{
    // `route a -> b #2` is an error now; routing the line elsewhere names it and leaves the old
    // route, its comment and the rest of the text as they were.
    const std::string text = R"(model {
  a = process  // keep me
  b = process
  a -> b "x"
  a -> b "y"
}

view v {
  include *
  layout fixed
  route a -> b #2 via 5, 5
}

view w {
  include *
  layout fixed
}
)";
    Session session(text);
    auto r = dd::test::ok(session.reroute("w", "a->b#2", { { 100, 150 } }));
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(r->minimal);
    EXPECT_TRUE(dd::test::contains(session.source(), "  a = process  // keep me\n"));
    EXPECT_TRUE(dd::test::contains(session.source(), "  y = a -> b \"y\"\n"));
    EXPECT_TRUE(dd::test::contains(session.source(), "  route a -> b #2 via 5, 5\n"));
    EXPECT_TRUE(dd::test::contains(session.source(), "  route y via 100, 150\n"));
}

TEST(FixedView, RemovingEveryBendPointDropsAPlainRoute)
{
    Session session(kFixed);
    dd::test::ok(session.reroute("v", "a->b", { { 100, 150 } }));
    ASSERT_TRUE(dd::test::ok(session.reroute("v", "a_b", { })).has_value());
    EXPECT_FALSE(dd::test::contains(session.source(), "route a_b"));
    EXPECT_FALSE(dd::test::ok(session.reroute("v", "a_b", { })).has_value());
    // A route that says where the edge leaves stays, without its bend points.
    ASSERT_TRUE(dd::test::ok(session.reroute("v", "pay", { })).has_value());
    EXPECT_TRUE(dd::test::contains(session.source(), "  route pay from 1, 0.5\n"));
    EXPECT_FALSE(session.reroute("v", "nope", { }).ok());
}

TEST(FixedView, AnEndDraggedAlongItsBoxIsFixedInTheRoute)
{
    Session session(kFixed);
    // The end the route already fixes, and its other end; the bends stay.
    auto r = dd::test::ok(session.fix_end("v", "pay", End::Source, Point { 0.5, 1 }));
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(r->minimal);
    EXPECT_TRUE(dd::test::contains(session.source(), "from 0.5, 1\n  note")) << session.source();
    r = dd::test::ok(session.fix_end("v", "pay", End::Target, Point { 0, 1.0 / 3 }));
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(r->minimal);
    EXPECT_TRUE(dd::test::contains(session.source(), "from 0.5, 1 to 0, 0.3333\n  note"));
    const auto bends = dd::test::ok(session.render("v")).geometry.edges.find("pay")->points;
    EXPECT_GT(bends.size(), 2u);
    // Nothing when the route says so already.
    EXPECT_FALSE(
        dd::test::ok(session.fix_end("v", "pay", End::Target, Point { 0, 0.3333 })).has_value());
    // Letting both go leaves the bends.
    ASSERT_TRUE(dd::test::ok(session.fix_end("v", "pay", End::Source, std::nullopt)).has_value());
    ASSERT_TRUE(dd::test::ok(session.fix_end("v", "pay", End::Target, std::nullopt)).has_value());
    EXPECT_FALSE(dd::test::ok(session.fix_end("v", "pay", End::Target, std::nullopt)).has_value());
    EXPECT_FALSE(dd::test::contains(session.source(), " from "));
    EXPECT_TRUE(dd::test::contains(session.source(), "  route pay via "));
}

TEST(FixedView, FixingTheEndOfALineWithoutARouteAddsOneAndLettingItGoTakesItAway)
{
    const std::string text = R"(model {
  a = process
  b = process
  a -> b  // the one
}

view v {
  include *
  layout fixed
  pin a at 0, 0 size 100, 50
  pin b at 300, 0 size 100, 50
}
)";
    Session session(text);
    auto r = dd::test::ok(session.fix_end("v", "a->b", End::Source, Point { 1, 0.2 }));
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(r->minimal);
    EXPECT_TRUE(dd::test::contains(session.source(), "  route a -> b from 1, 0.2\n}"));
    EXPECT_EQ(dd::test::ok(session.render("v")).geometry.edges.find("a->b")->points.front(),
        (Point { 100, 10 }));
    ASSERT_TRUE(dd::test::ok(session.fix_end("v", "a->b", End::Source, std::nullopt)).has_value());
    EXPECT_EQ(session.source(), text);
}

TEST(FixedView, OnlyAnEndTheRoutePlacesIsFixed)
{
    const std::string text = R"(model {
  a = process {
    p = port
  }
  b = process
  a.p -> b
  loop = b -> b
  first = a -> b
  first -> b
}

view v {
  include *
  layout fixed
}

view w {
  include *
}
)";
    Session session(text);
    const Point at { 0, 0.5 };
    // An end at a port stays at the port; the other end of its line can be fixed.
    EXPECT_FALSE(dd::test::ok(session.fix_end("v", "a.p->b", End::Source, at)).has_value());
    // A line from an element to itself, and one that ends on a line, take no `from` and `to`.
    EXPECT_FALSE(dd::test::ok(session.fix_end("v", "loop", End::Source, at)).has_value());
    const auto& lines = session.model().relationships;
    const auto on_line = std::ranges::find_if(
        lines, [](const Relationship& r) { return r.source.relationship.has_value(); });
    ASSERT_NE(on_line, lines.end());
    EXPECT_FALSE(dd::test::ok(session.fix_end("v", on_line->id, End::Target, at)).has_value());
    // Fractions of the box only, in a fixed view only, of a line there is.
    for (const Point& off : { Point { -0.1, 0.5 }, Point { 0.5, 1.1 },
             Point { std::numeric_limits<double>::quiet_NaN(), 0.5 } }) {
        EXPECT_FALSE(session.fix_end("v", "first", End::Source, off).ok());
    }
    EXPECT_FALSE(session.fix_end("w", "first", End::Source, at).ok());
    EXPECT_FALSE(session.fix_end("v", "nope", End::Source, at).ok());
    EXPECT_EQ(session.source(), text);
    ASSERT_TRUE(dd::test::ok(session.fix_end("v", "a.p->b", End::Target, at)).has_value());
    EXPECT_TRUE(dd::test::contains(session.source(), "  route a.p -> b to 0, 0.5\n"));
}

TEST(FixedView, TheRowsOfATableKeepTheirLinesEnds)
{
    Session session(R"(kind entity = group { shape table }
kind attribute = component { shape row }
model {
  t = entity "T" {
    id = attribute "id"
  }
  b = process
  t.id -> b
}

view v {
  include *
  layout fixed
}
)");
    const auto drawn = dd::test::ok(session.render("v"));
    ASSERT_EQ(drawn.geometry.row_tables.count("t.id"), 1u);
    for (End end : { End::Source, End::Target }) {
        EXPECT_FALSE(
            dd::test::ok(session.fix_end("v", "t.id->b", end, Point { 0, 0.5 })).has_value());
    }
    EXPECT_EQ(drawn.placed_ends,
        (std::vector<std::pair<RelationshipId, End>> {
            { "t.id->b", End::Source }, { "t.id->b", End::Target } }));
}

TEST(FixedView, TheEndTheLinesOfACategorySetShareStaysAtItsCircle)
{
    // A specialization's lines share their target, a union's their source; `d` is not in a set.
    const std::string text = R"(kind specialization = group { shape category }
model {
  a = process
  b = process
  c = process
  is = specialization
  of = specialization
  a1 = a -> c in is
  b1 = b -> c in is
  c1 = c -> a in of
  c2 = c -> b in of
  d = a -> b
}

view v {
  include *
  layout fixed
}

view w {
  include *
}
)";
    Session session(text);
    const auto drawn = dd::test::ok(session.render("v"));
    EXPECT_EQ(drawn.placed_ends,
        (std::vector<std::pair<RelationshipId, End>> { { "a1", End::Target }, { "b1", End::Target },
            { "c1", End::Source }, { "c2", End::Source } }));
    EXPECT_TRUE(dd::test::ok(session.render("w")).placed_ends.empty()); // laid out, none is fixed
    const Point at { 0, 0.5 };
    for (const auto& [line, end] : drawn.placed_ends) {
        EXPECT_FALSE(dd::test::ok(session.fix_end("v", line, end, at)).has_value()) << line;
    }
    EXPECT_EQ(session.source(), text);
    EXPECT_TRUE(dd::test::ok(session.fix_end("v", "a1", End::Source, at)).has_value());
    EXPECT_TRUE(dd::test::ok(session.fix_end("v", "c1", End::Target, at)).has_value());
}

TEST(FixedView, AReconnectedEndIsLetGoInEveryView)
{
    const std::string text = R"(model {
  a = process
  b = process
  c = process {
    p = port
  }
  line = a -> b
  a -> c
}

view v {
  include *
  layout fixed
  route line via 150, 90 from 1, 0.25 to 0, 0.5
  route a -> c to 0, 0.75
}

view w {
  include *
  layout fixed
  route line to 0.5, 0  // the top
}
)";
    Session session(text);
    // Its other end, its bends and other lines stay; a route with nothing left goes.
    auto moved = dd::test::ok(session.reconnect("line", End::Target, Endpoint { "c" }));
    ASSERT_TRUE(moved.has_value());
    EXPECT_TRUE(moved->update.minimal);
    EXPECT_EQ(moved->id, "line");
    EXPECT_TRUE(dd::test::contains(session.source(), "  line = a -> c\n"));
    EXPECT_TRUE(dd::test::contains(session.source(), "  route line via 150, 90 from 1, 0.25\n"));
    EXPECT_FALSE(dd::test::contains(session.source(), "route line to"));
    // A line named by its ends takes its new ones, and at a port the port stays where it was.
    session.set_source(text);
    const auto before = dd::test::ok(session.render("v")).geometry;
    moved = dd::test::ok(session.reconnect("a->c", End::Target, Endpoint { "c.p" }));
    ASSERT_TRUE(moved.has_value());
    EXPECT_EQ(moved->id, "a->c.p");
    EXPECT_FALSE(dd::test::contains(session.source(), "0.75"));
    const auto after = dd::test::ok(session.render("v")).geometry;
    EXPECT_EQ(*after.nodes.find("c.p"), *before.nodes.find("c.p"));
    // Without a fixed end there it is one change, as before.
    session.set_source(text);
    moved = dd::test::ok(session.reconnect("a->c", End::Source, Endpoint { "b" }));
    ASSERT_TRUE(moved.has_value());
    EXPECT_TRUE(dd::test::contains(session.source(), "  route b -> c to 0, 0.75\n"));
}

TEST(FixedView, NamesTheOutlinesOfTheElementsDrawnInsideTheirBoxes)
{
    Session session(R"(model {
  a = process
  d = decision
  e = system
  c = system
}
style e { shape ellipse }
style c { shape circle }

view v {
  include *
  layout fixed
}
)");
    const auto drawn = dd::test::ok(session.render("v"));
    EXPECT_EQ(drawn.outlines,
        (std::vector<std::pair<ElementId, NodeOutline>> { { "d", NodeOutline::Rhombus },
            { "e", NodeOutline::Ellipse }, { "c", NodeOutline::Circle } }));
    // Only a fixed view's ends are dragged along them.
    View added;
    added.id = "w";
    dd::test::ok(session.apply(op::AddView { added }));
    EXPECT_TRUE(dd::test::ok(session.render("w")).outlines.empty());
}

TEST(FixedView, AScopedPinKeepsTheNameAsWritten)
{
    Session session(R"(model {
  shop = system "Shop" {
    web = container "Web"
  }
}

view inside of shop {
  include *
  layout fixed
  pin web at 0, 0
}
)");
    ASSERT_TRUE(
        dd::test::ok(session.resize("inside", "shop.web", Box { 0, 0, 90, 40 })).has_value());
    EXPECT_TRUE(dd::test::contains(session.source(), "  pin web at 0, 0 size 90, 40\n"));
}

// ── Moving several elements together ──

TEST(FixedView, MovingSeveralElementsPinsEachAndShiftsTheRoutesBetweenThem)
{
    Session session(kFixed);
    dd::test::ok(session.render("v"));
    auto r = dd::test::ok(session.move("v", { "a", "b" }, Point { 30.4, -20 }));
    ASSERT_TRUE(r.has_value());
    // One change: both pins rewritten where they stand (b keeps its size), and the route whose two
    // ends moved follows them, keeping where it leaves its source.
    EXPECT_TRUE(dd::test::contains(session.source(), "  pin a at 70, 20   // the source\n"));
    EXPECT_TRUE(dd::test::contains(session.source(), "  pin b at 330, 20 size 120, 60\n"));
    EXPECT_TRUE(dd::test::contains(session.source(), "route pay via 230, -20 from 1, 0.5\n"));
    auto rendered = dd::test::ok(session.render("v"));
    EXPECT_EQ(rendered.geometry.nodes.find("b")->x, 330);
    EXPECT_EQ(rendered.geometry.nodes.find("b")->y, 20);
}

TEST(FixedView, MovingOneEndOfARouteLeavesItsBendPoints)
{
    Session session(kFixed);
    dd::test::ok(session.render("v"));
    ASSERT_TRUE(dd::test::ok(session.move("v", { "a" }, Point { 0, 100 })).has_value());
    EXPECT_TRUE(dd::test::contains(session.source(), "pin a at 40, 140"));
    EXPECT_TRUE(dd::test::contains(session.source(), "route pay via 200, 0 from 1, 0.5\n"));
}

TEST(Session, MovingSeveralElementsInALaidOutViewPinsEachWhereItLands)
{
    Session session(kSource);
    auto before = dd::test::ok(session.render("v")).geometry;
    ASSERT_TRUE(dd::test::ok(session.move("v", { "b", "c", "b" }, Point { 0, 300 })).has_value());
    auto after = dd::test::ok(session.render("v")).geometry;
    // `pin c below b` gives way to c's own pin.
    EXPECT_FALSE(dd::test::contains(session.source(), "pin c below b"));
    for (const char* id : { "b", "c" }) {
        EXPECT_NEAR(after.nodes.find(id)->x, before.nodes.find(id)->x, 1) << id;
        EXPECT_NEAR(after.nodes.find(id)->y, before.nodes.find(id)->y + 300, 1) << id;
    }
}

TEST(Session, AMoveByNothingOrOfNothingKnownChangesNothing)
{
    Session session(kFixed);
    dd::test::ok(session.render("v"));
    std::string source = session.source();
    EXPECT_FALSE(dd::test::ok(session.move("v", { "a", "b" }, Point { 0, 0 })).has_value());
    EXPECT_FALSE(dd::test::ok(session.move("v", { "nope" }, Point { 10, 0 })).has_value());
    EXPECT_EQ(session.source(), source);
    EXPECT_FALSE(session.move("missing", { "a" }, Point { 10, 0 }));
}

TEST(Session, AMoveByAnOffsetThatIsNotFiniteFails)
{
    Session session(kFixed);
    dd::test::ok(session.render("v"));
    std::string source = session.source();
    EXPECT_FALSE(session.move("v", { "a" }, Point { std::nan(""), 0 }));
    EXPECT_FALSE(session.move("v", { "a" }, Point { 0, std::numeric_limits<double>::infinity() }));
    EXPECT_EQ(session.source(), source);
}

TEST(FixedView, MovingHundredsOfElementsIsOneMinimalPatch)
{
    // Every pin is rewritten where it stands, in one pass over the text.
    std::string source = "model {\n";
    for (int i = 0; i < 300; ++i) {
        source += "  n" + std::to_string(i) + " = process \"N\"\n";
    }
    for (int i = 1; i < 300; ++i) {
        source += "  n" + std::to_string(i - 1) + " -> n" + std::to_string(i) + "\n";
    }
    source += "}\n\nview v {\n  include *\n  layout fixed\n";
    for (int i = 0; i < 300; ++i) {
        source += "  pin n" + std::to_string(i) + " at " + std::to_string(i * 10) + ", 0  // n"
            + std::to_string(i) + "\n";
    }
    for (int i = 1; i < 300; ++i) {
        source += "  route n" + std::to_string(i - 1) + " -> n" + std::to_string(i) + " via "
            + std::to_string(i * 10) + ", 50\n";
    }
    source += "}\n";
    Session session(source);
    dd::test::ok(session.render("v"));
    std::vector<ElementId> all;
    for (int i = 0; i < 300; ++i) {
        all.push_back("n" + std::to_string(i));
    }
    auto r = dd::test::ok(session.move("v", all, Point { 5, 7 }));
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(r->minimal);
    EXPECT_TRUE(dd::test::contains(session.source(), "  pin n0 at 5, 7  // n0\n"));
    EXPECT_TRUE(dd::test::contains(session.source(), "  pin n299 at 2995, 7  // n299\n"));
    EXPECT_TRUE(dd::test::contains(session.source(), "  route n298 -> n299 via 2995, 57\n"));
}

TEST(Session, AGroupMoveRemovesTheRelativeHintsOfEveryMovedElementOnce)
{
    // `align b c` places both: it goes once, and each gets its own pin.
    Session session(R"(model {
  a = process "A"
  b = process "B"
  c = process "C"
}

view v {
  include *
  align b c horizontally
  pin a below b
}
)");
    dd::test::ok(session.render("v"));
    ASSERT_TRUE(dd::test::ok(session.move("v", { "a", "b", "c" }, Point { 10, 10 })).has_value());
    EXPECT_FALSE(dd::test::contains(session.source(), "align"));
    EXPECT_FALSE(dd::test::contains(session.source(), "below"));
    for (const char* id : { "a", "b", "c" }) {
        EXPECT_TRUE(dd::test::contains(session.source(), std::string("pin ") + id + " at")) << id;
    }
}

TEST(FixedView, AnUnpinnedContainerThatMovesIsPinnedAndTakesItsChildrenAlong)
{
    const char* source = R"(model {
  shop = system "Shop" {
    web = container "Web"
    api = container "API"
  }
  db = database "DB"
}

view v {
  include *
  layout fixed
  pin shop.web at 40, 60
  pin shop.api at 240, 60
  pin db at 500, 60
}
)";
    // With what it holds selected too, or some of it, or none.
    using Ids = std::vector<ElementId>;
    for (const Ids& ids : { Ids { "shop", "shop.web", "shop.api", "db" },
             Ids { "shop", "shop.web", "db" }, Ids { "db", "shop" } }) {
        Session session(source);
        const Geometry before = dd::test::ok(session.render("v")).geometry;
        ASSERT_TRUE(dd::test::ok(session.move("v", ids, Point { 100, 50 })).has_value());
        EXPECT_TRUE(dd::test::contains(session.source(), "  pin shop at 100, "));
        EXPECT_TRUE(dd::test::contains(
            session.source(), "  pin shop.web at 40, 60\n  pin shop.api at 240, 60\n"));
        const Geometry after = dd::test::ok(session.render("v")).geometry;
        for (const char* id : { "shop", "shop.web", "shop.api", "db" }) {
            const Box was = *before.nodes.find(id);
            EXPECT_EQ(
                *after.nodes.find(id), (Box { was.x + 100, was.y + 50, was.width, was.height }))
                << id;
        }
    }
}

namespace {

    /// A view of `n` processes in a row, placed by `placement(i)` (empty: placed by the layout
    /// alone).
    std::string many(
        int n, const std::string& layout, const std::function<std::string(int)>& placement)
    {
        std::string source = "model {\n";
        for (int i = 0; i < n; ++i) {
            source += "  n" + std::to_string(i) + " = process \"N\"\n";
        }
        source += "}\n\nview v {\n  include *\n  layout " + layout + "\n";
        for (int i = 0; i < n; ++i) {
            if (auto line = placement(i); !line.empty()) {
                source += "  " + line + "\n";
            }
        }
        return source + "}\n";
    }

    std::vector<ElementId> all_of(int n)
    {
        std::vector<ElementId> ids;
        for (int i = 0; i < n; ++i) {
            ids.push_back("n" + std::to_string(i));
        }
        return ids;
    }

} // namespace

TEST(Session, MovingHundredsOfUnpinnedElementsAppendsTheirPinsInOrder)
{
    Session session(many(200, "fixed", [](int) { return std::string(); }));
    dd::test::ok(session.render("v"));
    auto r = dd::test::ok(session.move("v", all_of(200), Point { 5, 7 }));
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(r->minimal);
    auto first = session.source().find("  pin n0 at ");
    auto second = session.source().find("  pin n1 at ");
    auto last = session.source().find("  pin n199 at ");
    ASSERT_NE(first, std::string::npos);
    EXPECT_LT(first, second);
    EXPECT_LT(second, last);
    // Appended where the view ends, the last one just before its closing brace.
    auto close = session.source().find("\n}\n", last);
    EXPECT_EQ(session.source().find('\n', last), close);
}

TEST(Session, MovingHundredsOfRelativelyPlacedElementsRemovesEveryOldHint)
{
    Session session(many(200, "layered", [](int i) {
        return i ? "pin n" + std::to_string(i) + " below n" + std::to_string(i - 1) : std::string();
    }));
    dd::test::ok(session.render("v"));
    auto r = dd::test::ok(session.move("v", all_of(200), Point { 5, 7 }));
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(r->minimal);
    EXPECT_FALSE(dd::test::contains(session.source(), "below"));
    EXPECT_TRUE(dd::test::contains(session.source(), "pin n199 at "));
}

TEST(Session, RelativeHintsAllGoInAGroupMove)
{
    Session session(R"(model {
  a = process "A"
  b = process "B"
  c = process "C"
}

view v {
  include *
  pin b below a
  pin c below b
}
)");
    dd::test::ok(session.render("v"));
    ASSERT_TRUE(dd::test::ok(session.move("v", { "b", "c" }, Point { 10, 0 })).has_value());
    EXPECT_FALSE(dd::test::contains(session.source(), "below"));
    EXPECT_TRUE(dd::test::contains(session.source(), "pin b at "));
    EXPECT_TRUE(dd::test::contains(session.source(), "pin c at "));
}

TEST(FixedView, AMoveThatRoundsToNothingChangesNothing)
{
    Session session(kFixed);
    dd::test::ok(session.render("v"));
    // `b` is pinned where it is drawn; `a` is pinned too, so a fifth of a unit rewrites nothing.
    EXPECT_FALSE(dd::test::ok(session.move("v", { "a", "b" }, Point { 0.2, 0 })).has_value());
}

TEST(Views, AddRenameAndRemoveThroughTheText)
{
    Session session(kSource);
    EXPECT_TRUE(session.model().fresh_view_id() == "view1");
    auto added = dd::test::ok(add_view_operation(session.parsed().model, "inside", "b"));
    (void)dd::test::ok(session.apply(added));
    EXPECT_TRUE(dd::test::contains(session.source(), "\n\nview inside of b {\n  include *\n}\n"));
    EXPECT_TRUE((session.model().views.keys() == std::vector<std::string> { "v", "inside" }));

    auto renamed = dd::test::ok(rename_view_operation(session.parsed().model, "v", "overview"));
    ASSERT_TRUE(renamed.has_value());
    (void)dd::test::ok(session.apply(*renamed));
    EXPECT_TRUE(dd::test::contains(
        session.source(), "view overview {\n  include *\n  pin c below b   // dragged\n}"));
    EXPECT_TRUE(
        (session.model().views.keys() == std::vector<std::string> { "overview", "inside" }));
    EXPECT_FALSE(dd::test::ok(rename_view_operation(session.parsed().model, "inside", "inside"))
            .has_value());

    (void)dd::test::ok(
        session.apply(dd::test::ok(remove_view_operation(session.parsed().model, "inside"))));
    EXPECT_FALSE(dd::test::contains(session.source(), "view inside"));
    EXPECT_TRUE((session.model().views.keys() == std::vector<std::string> { "overview" }));
}

TEST(Views, MoveInTheTextAndLeaveWhatEachDraws)
{
    const std::string source = "model {\n  a = person\n  b = system\n"
                               "  login = scenario {\n    a -> b \"x\"\n  }\n}\n"
                               "// All of it.\nview v {\n  include *\n}\nview w {\n"
                               "  include a\n}\n";
    Session session(source);
    // The text does not write the first one, the view of the scenario.
    EXPECT_EQ(session.model().views.keys(), (std::vector<std::string> { "login", "v", "w" }));
    const std::string drawn = dd::test::ok(session.export_svg("w"));
    const auto update = dd::test::ok(session.move_view("w", "v"));
    EXPECT_TRUE(update.minimal);
    EXPECT_EQ(session.source(),
        "model {\n  a = person\n  b = system\n  login = scenario {\n    a -> b \"x\"\n  }\n}\n"
        "view w {\n  include a\n}\n// All of it.\nview v {\n  include *\n}\n");
    EXPECT_EQ(session.model().views.keys(), (std::vector<std::string> { "login", "w", "v" }));
    EXPECT_EQ(dd::test::ok(session.export_svg("w")), drawn);
    (void)dd::test::ok(session.move_view("w", "v"));
    EXPECT_EQ(session.source(), source);
}

TEST(Views, OnlyThoseOfTheTextMoveInIt)
{
    Session session("model {\n  a = person\n  b = system\n  login = scenario {\n    a -> b \"x\"\n"
                    "  }\n}\nview v {\n  include *\n}\n");
    const std::string before = session.source();
    EXPECT_FALSE(session.move_view("login", "v").ok());
    EXPECT_FALSE(session.move_view("v", "login").ok());
    EXPECT_FALSE(session.move_view("v", "nope").ok());
    EXPECT_FALSE(session.move_view("v", "v").ok());
    EXPECT_EQ(session.source(), before);
    // A comment on several lines ends on its line, so no patch moves it alone.
    const std::string tight = "/* All\n   of it. */ view v {\n  include *\n}\nview w {\n"
                              "  include a\n}\nmodel {\n  a = person\n}\n";
    Session shared(tight);
    EXPECT_EQ(shared.move_view("w", "v").error().message,
        "View \"w\" cannot move there in the text as it is written: move it in the text");
    EXPECT_EQ(shared.source(), tight);
}

TEST(Scenarios, TakeATitleAndGiveItBack)
{
    const std::string source = "model {\n  a = person\n  shop = system {\n    b = container\n"
                               "    buy = scenario { // short\n      a -> b \"x\"\n    }\n  }\n}\n";
    Session session(source);
    const auto update = dd::test::ok(session.set_scenario_title("shop.buy", "  Buy it "));
    ASSERT_TRUE(update);
    EXPECT_TRUE(update->minimal);
    EXPECT_EQ(session.model().scenarios.find("shop.buy")->name, "Buy it");
    EXPECT_NE(session.source().find("buy = scenario \"Buy it\" { // short"), std::string::npos);
    EXPECT_FALSE(dd::test::ok(session.set_scenario_title("shop.buy", "Buy it")));
    ASSERT_TRUE(dd::test::ok(session.set_scenario_title("shop.buy", " ")));
    EXPECT_EQ(session.source(), source);
    EXPECT_FALSE(dd::test::ok(session.set_scenario_title("shop.buy", "")));
    EXPECT_EQ(
        session.set_scenario_title("shop", "x").error().message, "Scenario \"shop\" not found");
    EXPECT_EQ(session.source(), source);
}

TEST(Scenarios, GoWithTheirViews)
{
    Session session("model {\n  a = person\n  b = system\n  login = scenario {\n"
                    "    a -> b \"x\"\n  }\n}\nview login of login {\n}\n"
                    "view again of login {\n}\n");
    EXPECT_TRUE(dd::test::ok(session.remove_scenario("login")).minimal);
    EXPECT_EQ(session.source(), "model {\n  a = person\n  b = system\n}\n");
    // What is left is drawn in the view of a text without any.
    EXPECT_EQ(session.model().views.keys(), (std::vector<std::string> { "default" }));
    EXPECT_EQ(session.remove_scenario("login").error().message, "Scenario \"login\" not found");
}

TEST(Scenarios, OfAnotherFileStayAsTheyAre)
{
    Session session("import \"b.draw\"\nmodel {\n  c = person\n}\n");
    session.set_imports("/w/a.draw", [](const std::string&) -> std::optional<std::string> {
        return "model {\n  a = person\n  b = system\n  hi = scenario \"Hi\" { a -> b \"x\" }\n}\n";
    });
    ASSERT_TRUE(session.model().scenarios.contains("hi"));
    const std::string before = session.source();
    EXPECT_NE(
        session.set_scenario_title("hi", "New").error().message.find("b.draw"), std::string::npos);
    EXPECT_NE(session.remove_scenario("hi").error().message.find("b.draw"), std::string::npos);
    EXPECT_EQ(session.source(), before);
}

TEST(Session, ImportsAFileFromWhereTheTextIsNow)
{
    // The files fetched so far, by path: the web app gets them one at a time.
    std::map<std::string, std::string> files;
    const auto read = [&](const std::string& path) -> std::optional<std::string> {
        const auto at = files.find(path);
        return at == files.end() ? std::nullopt : std::optional(at->second);
    };
    Session session("model {\n}\n");
    session.set_imports("/old/people.draw", read);
    session.set_imports("/new/main.draw", read);
    const op::AddImport import { "people.draw" };
    EXPECT_FALSE(session.apply(import).ok());
    files["/new/people.draw"] = "import \"base.draw\"\nmodel {\n  ann = person\n  ann -> base\n}\n";
    EXPECT_FALSE(session.apply(import).ok());
    files["/new/base.draw"] = "model {\n  base = system\n}\n";
    EXPECT_TRUE(dd::test::ok(session.apply(import)).minimal);
    EXPECT_EQ(session.source(), "import \"people.draw\"\n\nmodel {\n}\n");
    EXPECT_TRUE(session.model().elements.contains("base"));
}

TEST(Views, RefuseBadNamesTakenNamesAndTheLastView)
{
    Session session(kSource);
    const Model& declared = session.parsed().model;
    EXPECT_FALSE(add_view_operation(declared, "v").ok());
    EXPECT_FALSE(add_view_operation(declared, "2nd").ok());
    EXPECT_FALSE(add_view_operation(declared, "with space").ok());
    EXPECT_FALSE(add_view_operation(declared, "").ok());
    EXPECT_FALSE(add_view_operation(declared, "x", "nope").ok());
    EXPECT_FALSE(rename_view_operation(declared, "v", "bad-name").ok());
    EXPECT_FALSE(rename_view_operation(declared, "nope", "w").ok());
    EXPECT_FALSE(remove_view_operation(declared, "v").ok());
    EXPECT_FALSE(remove_view_operation(declared, "nope").ok());
}

// Annotate: a note beside the one selected element, else at the point it was dropped at, else in
// its default place; a box around the selection, else at the point in a size of its own; a text and
// a legend in their default places.
TEST(Annotate, EachDecorationGoesWhereThePalettePutsIt)
{
    const std::string text
        = "model {\n  a = process\n  b = process\n}\n\nview v {\n  include *\n}\n";
    auto added = [&](DecorationKind kind, const std::vector<ElementId>& selected,
                     const std::optional<Point>& at = { }) {
        Session session(text);
        (void)dd::test::ok(session.apply(dd::test::ok(
            add_decoration_operation(session.parsed().model, "v", kind, selected, at))));
        return session.source();
    };
    auto expect = [](const std::string& source, const std::string& line) {
        EXPECT_TRUE(dd::test::contains(source, line)) << "missing: " << line << "in:\n" << source;
    };
    expect(added(DecorationKind::Note, { "a" }), "  note \"Note\" right of a\n");
    // The same element twice is still one element.
    expect(added(DecorationKind::Note, { "a", "a" }), "  note \"Note\" right of a\n");
    // Rounded as a drag rounds: halves towards positive infinity.
    expect(added(DecorationKind::Note, { }, Point { 40.4, -79.5 }), "  note \"Note\" at 40, -79\n");
    // Two selected elements: a note is beside one element, so it goes at the point...
    expect(added(DecorationKind::Note, { "a", "b" }, Point { 3, 4 }), "  note \"Note\" at 3, 4\n");
    // ...or, without one, stacks in its default place.
    expect(added(DecorationKind::Note, { "a", "b" }), "  note \"Note\"\n");
    expect(added(DecorationKind::Box, { "a", "b", "nope" }), "  box \"Box\" around a b\n");
    expect(added(DecorationKind::Box, { }, Point { 100, 50 }),
        "  box \"Box\" at 100, 50 size 240, 160\n");
    expect(added(DecorationKind::Box, { }), "  box \"Box\" at 0, 0 size 240, 160\n");
    expect(added(DecorationKind::Text, { "a" }), "  text \"Text\"\n");
    expect(added(DecorationKind::Legend, { "a" }), "  legend\n");
    Session session(text);
    const Model& model = session.parsed().model;
    EXPECT_FALSE(add_decoration_operation(model, "nope", DecorationKind::Note, { }).ok());
    // A point that is not finite would write a line that does not parse.
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    EXPECT_FALSE(
        add_decoration_operation(model, "v", DecorationKind::Note, { }, Point { nan, 0 }).ok());
    EXPECT_FALSE(
        add_decoration_operation(model, "v", DecorationKind::Box, { }, Point { 0, inf }).ok());
}

// A view the text does not write is written out with the decoration when the session applies it.
TEST(Annotate, TheImpliedViewIsWrittenOutInTheSameChange)
{
    Session session("model {\n  a = process\n}\n");
    auto op = dd::test::ok(
        add_decoration_operation(session.parsed().model, "default", DecorationKind::Note, { "a" }));
    (void)dd::test::ok(session.apply(op));
    EXPECT_TRUE(dd::test::contains(
        session.source(), "view default {\n  include *\n  note \"Note\" right of a\n}\n"))
        << session.source();
    // So is a scenario's own view, which no view of the text draws.
    Session scenario("model {\n  a = person\n  b = system\n  pay = scenario { a -> b \"pay\" "
                     "}\n}\n\nview v {\n}\n");
    auto noted = dd::test::ok(
        add_decoration_operation(scenario.parsed().model, "pay", DecorationKind::Text, { }));
    (void)dd::test::ok(scenario.apply(noted));
    EXPECT_TRUE(dd::test::contains(scenario.source(), "view pay of pay {")) << scenario.source();
    EXPECT_TRUE(dd::test::contains(scenario.source(), "  text \"Text\"\n")) << scenario.source();
}

TEST(Views, WithoutViewsTheImpliedDefaultIsWrittenOut)
{
    const std::string text = "model {\n  a = process\n}\n";
    Session session(text);
    // A new view next to the implied one keeps the implied one, now in the text.
    (void)dd::test::ok(
        session.apply(dd::test::ok(add_view_operation(session.parsed().model, "second"))));
    EXPECT_TRUE(
        dd::test::contains(session.source(), "view default {\n  include *\n}\n\nview second {"));
    EXPECT_TRUE((session.model().views.keys() == std::vector<std::string> { "default", "second" }));
    // A default view of its own cannot be added twice.
    Session fresh(text);
    EXPECT_FALSE(add_view_operation(fresh.parsed().model, "default").ok());
    // Renaming the implied view writes it under the new name.
    auto renamed = dd::test::ok(rename_view_operation(fresh.parsed().model, "default", "main"));
    ASSERT_TRUE(renamed.has_value());
    (void)dd::test::ok(fresh.apply(*renamed));
    EXPECT_TRUE(dd::test::contains(fresh.source(), "view main {"));
    EXPECT_TRUE((fresh.model().views.keys() == std::vector<std::string> { "main" }));
    // And the implied view is the only one: it cannot go.
    Session only(text);
    EXPECT_FALSE(remove_view_operation(only.parsed().model, "default").ok());
}

namespace {

    // Laid out fresh, the second text puts `a` right of `c`; laid out from the first text's layout,
    // where the lines put `a` on the left, it keeps it there. So a view that starts from its last
    // layout shows `a` left of `c`.
    const char* const kOrderFirst = "model {\n  p = process\n  q = process\n  c = process\n"
                                    "  a = process\n  p -> a\n  q -> c\n}\n";
    const char* const kOrderSecond = "model {\n  p = process\n  q = process\n  c = process\n"
                                     "  a = process\n  p -> a\n  p -> c\n}\n";

    bool a_left_of_c(const Geometry& g)
    {
        const Box* a = g.nodes.find("a");
        const Box* c = g.nodes.find("c");
        if (!a || !c) {
            dd::test::stop("a or c is not laid out");
        }
        return a->x < c->x;
    }

} // namespace

TEST(Views, ARenamedViewStartsFromItsLastLayout)
{
    for (bool declared : { true, false }) {
        std::string view = declared ? "\nview v {\n  include *\n}\n" : "";
        std::string id = declared ? "v" : "default";
        Session session(kOrderFirst + view);
        (void)dd::test::ok(session.render(id));
        session.set_source(kOrderSecond + view);
        auto renamed = dd::test::ok(rename_view_operation(session.parsed().model, id, "w"));
        ASSERT_TRUE(renamed.has_value());
        (void)dd::test::ok(session.apply(*renamed));
        EXPECT_TRUE(a_left_of_c(dd::test::ok(session.render("w")).geometry)) << id;
        // The same text laid out from nothing orders them the other way.
        Session fresh(session.source());
        EXPECT_FALSE(a_left_of_c(dd::test::ok(fresh.render("w")).geometry)) << id;
    }
}

TEST(FieldProblems, NameTheFieldsAnElementEditWouldRefuse)
{
    const std::string source
        = "model {\n  shop = system {\n    web = container\n    db = container\n  }\n}\n";
    auto parsed = dsl::parse(source);
    Element web = *parsed.model.elements.find("shop.web");
    EXPECT_TRUE(element_problems(source, parsed, web, "web").empty());
    EXPECT_EQ(element_problems(source, parsed, web, "db"),
        (std::vector<FieldProblem> { { "id", "There is already an element \"shop.db\"" } }));
    EXPECT_EQ(element_id_problem(source, parsed, "shop.web", "store"), std::nullopt);
    EXPECT_NE(element_id_problem(source, parsed, "shop.web", "9x"), std::nullopt);

    Element edited = web;
    edited.kind = "";
    edited.shape = "a.b.c";
    edited.style = Style { { "fill", "red;blue" } };
    auto problems = element_problems(source, parsed, edited, "web");
    ASSERT_EQ(problems.size(), 3U);
    EXPECT_EQ(problems[0].field, "kind");
    EXPECT_NE(problems[0].message.find("Every element has a kind"), std::string::npos);
    EXPECT_EQ(problems[1].field, "shape");
    EXPECT_EQ(problems[2],
        (FieldProblem { "style", "The value of style key \"fill\" cannot hold \";\"" }));
    edited.kind = "web app";
    EXPECT_NE(element_problems(source, parsed, edited, "web")[0].message.find("is not a kind"),
        std::string::npos);

    // A group whose kind, by its library, can't contain others.
    const std::string grouped = "import \"uml\"\nmodel {\n  a = process\n  who = uml:actor\n}\n";
    auto with_actor = dsl::parse(grouped);
    Element a = *with_actor.model.elements.find("a");
    a.member_of = { "who" };
    const KindResolver actor = [](const std::string&) {
        KindArt out;
        out.can_contain = false;
        return std::optional(out);
    };
    EXPECT_EQ(element_problems(grouped, with_actor, a, "a", actor),
        (std::vector<FieldProblem> { { "in",
            "\"who\" (uml:actor) can't contain other elements, so \"a\" can't be in it" } }));

    // An element that is gone has none.
    edited.id = "shop.gone";
    EXPECT_TRUE(element_problems(source, parsed, edited, "9x").empty());
}

// What decoration_name_problem lets through, the text can write, and reads back as that name.
TEST(FieldProblems, ADecorationsNameThatTheTextCannotSay)
{
    const std::string source = R"(model {
  shop = system {
    api = container
  }
  web = process
}
view v of shop {
  include *
  note memo "Memo"
  box "Box" around api
  legend key
  text t "T"
  link = memo -> api
}
)";
    const auto parsed = dsl::parse(source);
    ASSERT_TRUE(parsed.diagnostics.empty());
    const View& view = *parsed.model.views.find("v");
    const auto problem = [&](std::size_t index, std::string_view name) {
        auto found = decoration_name_problem(parsed.model, view, index, name);
        return found ? found->message : std::string();
    };
    EXPECT_EQ(problem(0, ""), "An arrow ends at \"memo\", so it keeps a name");
    EXPECT_EQ(problem(0, "t"), "The view already has a decoration named \"t\"");
    EXPECT_EQ(problem(0, "link"), "The view already has a decoration named \"link\"");
    EXPECT_EQ(problem(0, "api"),
        "\"api\" is the element \"shop.api\" in this view: name the note otherwise");
    EXPECT_EQ(
        problem(3, "web"), "\"web\" is the element \"web\" in this view: name the text otherwise");
    EXPECT_EQ(problem(0, "a b"),
        "\"a b\" is not a name: use letters, digits and _, not starting with a digit");
    EXPECT_EQ(problem(1, "around"), "\"around\" says where a box goes: name it otherwise");
    EXPECT_EQ(problem(2, "left"), "\"left\" says where a legend goes: name it otherwise");
    EXPECT_EQ(problem(2, "size"), "\"size\" says how large a legend is: name it otherwise");
    EXPECT_EQ(problem(9, "a b"), "");
    // A name is kept, given and taken away; every word but those above is one.
    EXPECT_EQ(problem(0, "memo"), "");
    EXPECT_EQ(problem(2, ""), "");
    EXPECT_EQ(problem(4, ""), "");
    const std::vector<std::string> words { "note", "text", "box", "legend", "below", "above",
        "left", "right", "of", "at", "around", "size", "style", "include", "layout", "true" };
    for (std::size_t index = 0; index < view.decorations.size(); ++index) {
        for (const std::string& word : words) {
            Decoration named = view.decorations[index];
            named.name = word;
            const auto renamed
                = dd::test::apply_ok(parsed.model, op::ReplaceDecoration { "v", index, named });
            const auto again = dsl::parse(dsl::print(renamed));
            const View* read = again.model.views.find("v");
            const bool reads = again.diagnostics.empty() && read
                && read->decorations == renamed.views.find("v")->decorations;
            EXPECT_EQ(problem(index, word).empty(), reads) << index << " " << word;
        }
    }
}

TEST(FieldProblems, NameTheFieldsARelationshipEditWouldRefuse)
{
    auto parsed
        = dsl::parse("model {\n  a = process\n  b = process\n  flow = a -> b\n  b -> a\n}\n");
    const Model& model = parsed.model;
    Relationship back = *model.relationships.find("b->a");
    EXPECT_TRUE(relationship_problems(model, back, std::nullopt).empty());
    EXPECT_TRUE(relationship_problems(model, back, "reply").empty());
    EXPECT_EQ(relationship_problems(model, back, "flow"),
        (std::vector<FieldProblem> {
            { "name", "Another relationship is already named \"flow\"" } }));
    EXPECT_EQ(relationship_problems(model, back, "2x").at(0).field, "name");
    EXPECT_TRUE(relationship_problems(model, *model.relationships.find("flow"), "flow").empty());
    back.style = Style { { "a=b", "1" } };
    EXPECT_EQ(relationship_problems(model, back, std::nullopt),
        (std::vector<FieldProblem> {
            { "style", "Style key \"a=b\" cannot hold \"=\" or \";\"" } }));
    back.id = "gone";
    EXPECT_TRUE(relationship_problems(model, back, "2x").empty());
}

namespace {

    // draw.io's fig4: a component icon anchored on its box's top right corner.
    const char* kAdorned = R"(theme drawio
model {
  comp = process "Component" prop "drawio.id" "2" {
    icon = process "" prop "drawio.id" "3"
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
style comp { whiteSpace wrap }
style comp.icon { shape module anchor 1, 0 anchorOffset -27, 7 }
)";

} // namespace

TEST(FixedView, AnAdornmentStaysOnItsParentsCorner)
{
    Session session(kAdorned);
    auto rendered = dd::test::ok(session.render("v"));
    EXPECT_EQ(*rendered.geometry.nodes.find("comp.icon"), (Box { 323, 187, 20, 20 }));
    // Moved: the icon goes along, with no hint of its own.
    ASSERT_TRUE(dd::test::ok(session.drop("v", "comp", Box { 300, 250, 180, 90 })).has_value());
    EXPECT_FALSE(dd::test::contains(session.source(), "pin comp.icon"));
    rendered = dd::test::ok(session.render("v"));
    EXPECT_EQ(*rendered.geometry.nodes.find("comp.icon"), (Box { 453, 257, 20, 20 }));
    // Resized: still on the top right corner.
    ASSERT_TRUE(dd::test::ok(session.resize("v", "comp", Box { 300, 250, 260, 120 })).has_value());
    rendered = dd::test::ok(session.render("v"));
    EXPECT_EQ(*rendered.geometry.nodes.find("comp.icon"), (Box { 533, 257, 20, 20 }));
    // Moved together with another element: the icon follows its parent, not a pin.
    ASSERT_TRUE(dd::test::ok(session.move("v", { "comp", "comp.icon", "other" }, Point { 10, 10 }))
            .has_value());
    EXPECT_FALSE(dd::test::contains(session.source(), "pin comp.icon"));
    rendered = dd::test::ok(session.render("v"));
    EXPECT_EQ(*rendered.geometry.nodes.find("comp.icon"), (Box { 543, 267, 20, 20 }));
}

TEST(FixedView, AnAdornmentDraggedOrResizedKeepsItsParent)
{
    Session session(kAdorned);
    dd::test::ok(session.render("v"));
    // Dragged to the top left corner: its offset changes, it still hangs on the right edge.
    ASSERT_TRUE(dd::test::ok(session.drop("v", "comp.icon", Box { 175, 185, 20, 20 })).has_value());
    EXPECT_TRUE(dd::test::contains(session.source(), "anchor 1, 0 anchorOffset -175, 5"))
        << session.source();
    EXPECT_FALSE(dd::test::contains(session.source(), "pin comp.icon"));
    // Dropped where it is: nothing to change.
    dd::test::ok(session.render("v"));
    EXPECT_FALSE(
        dd::test::ok(session.drop("v", "comp.icon", Box { 175, 185, 20, 20 })).has_value());
    // Moved alone in a group move.
    ASSERT_TRUE(dd::test::ok(session.move("v", { "comp.icon" }, Point { 5, 0 })).has_value());
    EXPECT_TRUE(dd::test::contains(session.source(), "anchorOffset -170, 5")) << session.source();
    // Resized: the size goes into `size`, the corner into its offset.
    dd::test::ok(session.render("v"));
    ASSERT_TRUE(
        dd::test::ok(session.resize("v", "comp.icon", Box { 178, 185, 30, 24 })).has_value());
    EXPECT_TRUE(dd::test::contains(session.source(), "anchorOffset -172, 5")) << session.source();
    EXPECT_TRUE(dd::test::contains(session.source(), "size comp.icon 30, 24")) << session.source();
    auto rendered = dd::test::ok(session.render("v"));
    EXPECT_EQ(*rendered.geometry.nodes.find("comp.icon"), (Box { 178, 185, 30, 24 }));
}

TEST(FixedView, AnAdornmentsOffsetIsWrittenInTheBlockThatSaysIt)
{
    // One block says the anchor and a later one the offset: the drag changes the offset that is
    // read, so the icon goes where it is dropped.
    std::string source = kAdorned;
    const std::string both = "anchor 1, 0 anchorOffset -27, 7 }\n";
    source.replace(
        source.find(both), both.size(), "anchor 1, 0 }\nstyle comp.icon { anchorOffset -27, 7 }\n");
    Session session(source);
    dd::test::ok(session.render("v"));
    ASSERT_TRUE(dd::test::ok(session.drop("v", "comp.icon", Box { 175, 185, 20, 20 })).has_value());
    EXPECT_TRUE(dd::test::contains(session.source(), "anchor 1, 0 }\n")) << session.source();
    EXPECT_TRUE(dd::test::contains(session.source(), "{ anchorOffset -175, 5 }"))
        << session.source();
    const auto rendered = dd::test::ok(session.render("v"));
    EXPECT_EQ(*rendered.geometry.nodes.find("comp.icon"), (Box { 175, 185, 20, 20 }));
}

TEST(Cost, MovingManyAdornmentsReadsTheStyleBlocksOnce)
{
    // As a draw.io import has it: a block that names each of the children, which move together.
    // Reading every block again for every child made four times the children sixteen times the
    // work.
    auto seconds = [](int n) {
        std::string model = "theme drawio\nmodel {\n", pins, blocks;
        std::vector<ElementId> ids;
        for (int i = 0; i < n; ++i) {
            const std::string k = "b" + std::to_string(i);
            model += "  " + k + " = process {\n    icon = process \"\"\n  }\n";
            pins += "  pin " + k + " at " + std::to_string(i * 120) + ", 0 size 100, 60\n";
            blocks += "style " + k + ".icon { anchor 1, 0 anchorOffset -20, 4 }\n";
            ids.push_back(k + ".icon");
        }
        Session session(
            model + "}\nview v {\n  include *\n  layout fixed\n" + pins + "}\n" + blocks);
        const Geometry geometry = dd::test::ok(session.render("v")).geometry;
        const ViewEdit edit(session.model(), "v");
        return dd::test::fastest_seconds(
            [&] { (void)dd::test::ok(edit.move(geometry, ids, { 5, 5 })); });
    };
    const double small = seconds(100), large = seconds(400);
    EXPECT_LT(large, 9 * small + 0.002) << small << " s for 100, " << large << " s for 400";
}

TEST(FixedView, AnAdornmentDoesNotMakeItsParentAContainer)
{
    // Fitting the box keeps its pin: the icon on it does not make it wrap anything.
    Session session(kAdorned);
    dd::test::ok(session.render("v"));
    dd::test::ok(session.fit("v", { "comp" }));
    EXPECT_TRUE(dd::test::contains(session.source(), "pin comp at 170, 180")) << session.source();
    // An unpinned container moved together with its adornment and its child is the one pinned.
    Session moved(R"(theme drawio
model {
  sys = system "Sys" prop "drawio.id" "d1" {
    icon = process "" prop "drawio.id" "d2"
    a = process "A"
  }
}

view v {
  include *
  layout fixed
  pin sys.a at 100, 100 size 100, 40
  size sys.icon 20, 20
}
style sys { whiteSpace wrap }
style sys.icon { anchor 1, 0 anchorOffset -24, 4 }
)");
    auto before = dd::test::ok(moved.render("v"));
    const Box sys = *before.geometry.nodes.find("sys");
    ASSERT_TRUE(dd::test::ok(moved.move("v", { "sys", "sys.icon", "sys.a" }, Point { 50, 50 }))
            .has_value());
    EXPECT_TRUE(dd::test::contains(moved.source(), "pin sys at")) << moved.source();
    EXPECT_TRUE(dd::test::contains(moved.source(), "pin sys.a at 100, 100 size 100, 40\n"));
    EXPECT_FALSE(dd::test::contains(moved.source(), "pin sys.icon")) << moved.source();
    auto after = dd::test::ok(moved.render("v"));
    EXPECT_EQ(
        *after.geometry.nodes.find("sys"), (Box { sys.x + 50, sys.y + 50, sys.width, sys.height }));
    EXPECT_EQ(*after.geometry.nodes.find("sys.icon"),
        (Box { sys.x + 50 + sys.width - 24, sys.y + 54, 20, 20 }));
}

TEST(FixedView, DraggingAnAdornmentPreviewsNoPin)
{
    Session session(kAdorned);
    dd::test::ok(session.render("v"));
    EXPECT_FALSE(dd::test::ok(session.drop_hint("v", "comp.icon", Box { 175, 185, 20, 20 }, false))
            .has_value());
    EXPECT_TRUE(
        dd::test::ok(session.drop_hint("v", "comp", Box { 175, 185, 180, 90 }, false)).has_value());
}

TEST(FixedView, AResizeFromTheFarCornerKeepsAFractionalAnchorOffset)
{
    std::string source = kAdorned;
    source.replace(source.find("-27, 7"), 6, "-27.5, 7");
    Session session(source);
    auto rendered = dd::test::ok(session.render("v"));
    const Box icon = *rendered.geometry.nodes.find("comp.icon");
    ASSERT_TRUE(
        dd::test::ok(session.resize("v", "comp.icon", Box { icon.x, icon.y, 30, 30 })).has_value());
    EXPECT_TRUE(dd::test::contains(session.source(), "anchorOffset -27.5, 7")) << session.source();
    EXPECT_TRUE(dd::test::contains(session.source(), "size comp.icon 30, 30")) << session.source();
}

// A scenario no view draws is drawn in a view of its own, which is not in the text: a change to it
// writes it out first, and a rename renames that view, not another.
TEST(Views, AScenariosImpliedViewIsWrittenOutWhenChanged)
{
    const std::string with_views = "model {\n  a = person\n  b = system\n  pay = scenario { a -> b "
                                   "\"pay\" }\n}\n\nview v {\n}\n";
    Session session(with_views);
    ASSERT_TRUE((with_default_view(session.model()).views.keys()
        == std::vector<std::string> { "pay", "v" }));
    LayoutOptions layout;
    layout.algorithm = "sequence";
    layout.direction = Direction::Down;
    (void)dd::test::ok(session.apply(op::SetLayout { "pay", layout }));
    EXPECT_TRUE(dd::test::contains(session.source(), "view pay of pay {\n}")) << session.source();
    EXPECT_TRUE((session.model().views.keys() == std::vector<std::string> { "v", "pay" }));

    Session bare("model {\n  a = person\n  b = system\n  pay = scenario { a -> b \"pay\" }\n}\n");
    auto renamed = dd::test::ok(rename_view_operation(bare.parsed().model, "pay", "paying"));
    ASSERT_TRUE(renamed.has_value());
    (void)dd::test::ok(bare.apply(*renamed));
    // The view of everything stays drawn: it is written out too.
    EXPECT_TRUE((bare.model().views.keys() == std::vector<std::string> { "paying", "default" }))
        << bare.source();
    EXPECT_EQ(bare.model().views.find("paying")->scenario, std::optional<std::string>("pay"));
}

// The other two cases: a change in a document without views writes `default` too, so it stays
// drawn; a rename beside declared views writes only the scenario's view.
TEST(Views, AScenariosImpliedViewBesideOthersOrNone)
{
    Session bare("model {\n  a = person\n  b = system\n  pay = scenario { a -> b \"pay\" }\n}\n");
    LayoutOptions layout;
    layout.algorithm = "sequence";
    layout.direction = Direction::Down;
    (void)dd::test::ok(bare.apply(op::SetLayout { "pay", layout }));
    EXPECT_TRUE((bare.model().views.keys() == std::vector<std::string> { "pay", "default" }))
        << bare.source();

    Session with_views("model {\n  a = person\n  b = system\n  pay = scenario { a -> b \"pay\" "
                       "}\n}\n\nview v {\n}\n");
    auto renamed = dd::test::ok(rename_view_operation(with_views.parsed().model, "pay", "paying"));
    ASSERT_TRUE(renamed.has_value());
    (void)dd::test::ok(with_views.apply(*renamed));
    EXPECT_TRUE((with_views.model().views.keys() == std::vector<std::string> { "v", "paying" }))
        << with_views.source();
}

// ── Drawing a line as connectors (`connector "A" a -> b`) ──

namespace {

    const char* const kConnectors = R"(model {
  read = process "Read"
  post = process "Post"
  err = process "Error"
  read -> post
  retry = err -> read "retry"
  login = scenario { read -> post "hi" }
}

view v {
  route read -> post via 10, 10
  connector "A" retry
}

view s of login {
}
)";

} // namespace

TEST(ConnectorEdits, DrawingALineAsConnectorsReplacesItsRoutes)
{
    Session session(kConnectors);
    EXPECT_EQ(ViewEdit(session.model(), "v").free_connector_label(), "B");
    ASSERT_TRUE(dd::test::ok(session.set_connector("v", "read->post", "B")).has_value());
    EXPECT_FALSE(dd::test::contains(session.source(), "route read -> post"));
    EXPECT_TRUE(dd::test::contains(
        session.source(), "  connector \"A\" retry\n  connector \"B\" read -> post\n}"));
    EXPECT_EQ(ViewEdit(session.model(), "v").connector_label("read->post"), "B");
    EXPECT_EQ(ViewEdit(session.model(), "v").free_connector_label(), "C");
    // Again with the same label: nothing to change.
    EXPECT_FALSE(dd::test::ok(session.set_connector("v", "read->post", "B")).has_value());
}

TEST(ConnectorEdits, ANewLabelIsWrittenWhereTheConnectorStands)
{
    Session session(kConnectors);
    ASSERT_TRUE(dd::test::ok(session.set_connector("v", "retry", "R")).has_value());
    EXPECT_TRUE(dd::test::contains(
        session.source(), "  route read -> post via 10, 10\n  connector \"R\" retry\n}"));
    EXPECT_EQ(ViewEdit(session.model(), "v").free_connector_label(), "A");
}

TEST(ConnectorEdits, DrawingItAsALineAgainRemovesEveryConnectorOfTheLine)
{
    Session session(kConnectors);
    ASSERT_TRUE(dd::test::ok(session.set_connector("v", "retry", std::nullopt)).has_value());
    EXPECT_FALSE(dd::test::contains(session.source(), "connector"));
    EXPECT_EQ(ViewEdit(session.model(), "v").connector_label("retry"), std::nullopt);
    EXPECT_FALSE(dd::test::ok(session.set_connector("v", "retry", std::nullopt)).has_value());
    EXPECT_FALSE(dd::test::ok(session.set_connector("v", "read->post", std::nullopt)).has_value());
}

TEST(ConnectorEdits, OnlyTheLastOfSeveralConnectorsStays)
{
    Session session(R"(model {
  a = process
  b = process
  a -> b
}
view v {
  connector "A" a -> b
  route a -> b via 10, 10
  connector "B" a -> b
}
)");
    EXPECT_EQ(ViewEdit(session.model(), "v").connector_label("a->b"), "B");
    ASSERT_TRUE(dd::test::ok(session.set_connector("v", "a->b", "C")).has_value());
    EXPECT_EQ(session.model().views.find("v")->hints,
        (std::vector<LayoutHint> { ConnectorHint { "a->b", "C" } }));
    EXPECT_TRUE(session.parsed().diagnostics.empty());
}

TEST(ConnectorEdits, RefuseAnEmptyLabelASequenceViewAndWhatIsNotThere)
{
    Session session(kConnectors);
    EXPECT_FALSE(session.set_connector("v", "read->post", "").ok());
    EXPECT_FALSE(session.set_connector("s", "read->post", "A").ok());
    EXPECT_FALSE(session.set_connector("v", "nope", "A").ok());
    EXPECT_FALSE(session.set_connector("nope", "retry", "A").ok());
}

TEST(ConnectorEdits, FreeLabelsGoOnPastZ)
{
    std::string source = "model {\n";
    for (int i = 0; i < 27; ++i) {
        source += "  e" + std::to_string(i) + " = process\n";
    }
    for (int i = 0; i < 26; ++i) {
        source += "  l" + std::to_string(i) + " = e" + std::to_string(i) + " -> e"
            + std::to_string(i + 1) + "\n";
    }
    source += "}\nview v {\n";
    for (int i = 0; i < 26; ++i) {
        source += "  connector \"" + std::string(1, static_cast<char>('A' + i)) + "\" l"
            + std::to_string(i) + "\n";
    }
    source += "}\n";
    Session session(source);
    EXPECT_EQ(ViewEdit(session.model(), "v").free_connector_label(), "A1");
}

TEST(ConnectorEdits, ALabelIsQuotedAsTheTextNeeds)
{
    Session session(kConnectors);
    const std::string label = "say \"hi\" \\ there";
    ASSERT_TRUE(dd::test::ok(session.set_connector("v", "read->post", label)).has_value());
    EXPECT_EQ(ViewEdit(session.model(), "v").connector_label("read->post"), label);
    // Outside the macro: MSVC's preprocessor reads a \ before " in a raw string in a macro argument
    // as an escape (C2017).
    const std::string printed = R"(connector "say \"hi\" \\ there" read -> post)";
    EXPECT_TRUE(dd::test::contains(session.source(), printed));
    EXPECT_TRUE(session.parsed().diagnostics.empty());
    // Rewritten where it stands, quoted again.
    ASSERT_TRUE(dd::test::ok(session.set_connector("v", "retry", label + "!")).has_value());
    EXPECT_EQ(ViewEdit(session.model(), "v").connector_label("retry"), label + "!");
    EXPECT_TRUE(session.parsed().diagnostics.empty());
}

TEST(ConnectorEdits, AViewThatIsNotThereHasNoConnectors)
{
    Session session(kConnectors);
    EXPECT_EQ(ViewEdit(session.model(), "nope").connector_label("retry"), std::nullopt);
    EXPECT_EQ(ViewEdit(session.model(), "nope").free_connector_label(), "A");
}

// ── A port holds nothing ──

TEST(Ports, NothingIsCreatedInAPortWhoeverAsks)
{
    // Ports the document knows: the built-in kind and a kind built on it here.
    Session session("kind socket = port {}\n\nmodel {\n  api = component {\n    s = socket\n    "
                    "http = port\n  }\n}\n");
    for (const char* owner : { "api.s", "api.http" }) {
        auto r = session.create("port", std::string(owner));
        ASSERT_FALSE(r) << owner;
        EXPECT_NE(r.error().message.find("A port holds nothing"), std::string::npos);
    }
    EXPECT_TRUE(session.create("port", std::string("api")));
}

TEST(Ports, AKindALibraryBuildsOnPortHoldsNothingEither)
{
    // Only the libraries' kinds say that `lib.socket` is built on port.
    Session session("model {\n  api = component {\n    s = lib:socket\n  }\n}\n", [](const Model&) {
        LibraryArt art;
        art.kinds = [](const std::string& kind) -> std::optional<KindArt> {
            if (kind != "lib:socket") {
                return std::nullopt;
            }
            KindArt socket;
            socket.base = "port";
            return socket;
        };
        return art;
    });
    EXPECT_TRUE(session.is_port("api.s"));
    EXPECT_FALSE(session.is_port("api"));
    auto r = session.create("port", std::string("api.s"));
    ASSERT_FALSE(r);
    EXPECT_NE(r.error().message.find("A port holds nothing"), std::string::npos);
}

TEST(Containers, AnElementThatCannotContainOthersTakesNoneInTheEditor)
{
    // `lib:actor` says so in its library; `lib:crowd`, built on it, says it can.
    Session session("model {\n  alice = lib:actor\n  all = lib:crowd\n  bob = person\n"
                    "  shop = system {\n    web = container\n  }\n}\n\nview v {\n  include *\n}\n",
        [](const Model&) {
            LibraryArt art;
            art.kinds = [](const std::string& kind) -> std::optional<KindArt> {
                KindArt out;
                if (kind == "lib:actor") {
                    out.can_contain = false;
                } else if (kind == "lib:crowd") {
                    out.base = "lib:actor";
                    out.can_contain = true;
                } else {
                    return std::nullopt;
                }
                return out;
            };
            return art;
        });
    EXPECT_FALSE(session.can_contain("alice"));
    EXPECT_TRUE(session.can_contain("all"));
    EXPECT_FALSE(session.can_contain("bob"));
    EXPECT_FALSE(session.can_contain("nobody"));
    auto drawn = session.render("v");
    ASSERT_TRUE(drawn);
    EXPECT_EQ(session.closed_to_drops(*drawn), (std::vector<ElementId> { "alice", "bob" }));

    const std::string before = session.source();
    for (const char* owner : { "alice", "bob" }) {
        auto added = session.create("process", std::string(owner));
        ASSERT_FALSE(added) << owner;
        EXPECT_NE(added.error().message.find("can't contain other elements"), std::string::npos);
        auto moved = session.reparent("v", "shop.web", std::string(owner));
        ASSERT_FALSE(moved) << owner;
        EXPECT_NE(moved.error().message.find("can't contain other elements"), std::string::npos);
    }
    Element shop = *session.model().elements.find("shop");
    shop.kind = "lib:actor";
    auto changed = session.update_element(shop);
    ASSERT_FALSE(changed);
    EXPECT_NE(changed.error().message.find("so \"shop.web\" can't be in it: move it out first"),
        std::string::npos);
    // Nor is one put in it by `in`.
    Element inside = *session.model().elements.find("shop");
    inside.member_of = { "alice" };
    auto joined = session.update_element(inside);
    ASSERT_FALSE(joined);
    EXPECT_NE(joined.error().message.find("so \"shop\" can't be in it"), std::string::npos);
    EXPECT_EQ(session.source(), before);

    // Nor does a port on one become an element, or what others are `in` such a kind.
    Session grouped("model {\n  alice = person {\n    p = port\n  }\n  zone = system\n"
                    "  a = process in zone\n}\n");
    Element port = *grouped.model().elements.find("alice.p");
    port.kind = "process";
    auto freed = grouped.update_element(port);
    ASSERT_FALSE(freed);
    EXPECT_EQ(freed.error().message, "\"alice\" (person) can't contain other elements");
    Element zone = *grouped.model().elements.find("zone");
    zone.kind = "person";
    auto closed = grouped.update_element(zone);
    ASSERT_FALSE(closed);
    EXPECT_NE(closed.error().message.find("so \"a\" can't be in it"), std::string::npos);

    // A port goes on one, and an element into the kind that says it can.
    EXPECT_TRUE(session.create("port", std::string("alice")));
    EXPECT_TRUE(session.reparent("v", "shop.web", std::string("all")));
}

TEST(Create, ANewLibraryElementIsNamedAsASentenceSaysItsKind)
{
    EXPECT_EQ(new_element_name("a.initial1", "Initial node", true), "initial1");
    EXPECT_EQ(
        new_element_name("acceptevent1", "Accept event action", false), "New accept event action");
    EXPECT_EQ(new_element_name("x1", "UML class", false),
        "New UML class"); // an acronym keeps its capitals
    EXPECT_EQ(new_element_name("x1", "A", false), "New a");
    EXPECT_EQ(new_element_name("x1", "loop", false), "New loop");
    EXPECT_EQ(new_element_name("box1", "", false), "New box1"); // no label: the id's last part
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
}
view default {
  include *
)" + hints + "}\n";
    }

} // namespace

TEST(Session, ADropBesideAChildPinsAgainstItsContainer)
{
    // A tree has no first or last layer to pin to, which a layered view would write for a drop
    // below every box.
    Session session(people("  layout tree\n"));
    const auto r = dd::test::ok(session.render("default"));
    ASSERT_TRUE(r.geometry.nodes.contains("container1.person1"));
    ASSERT_TRUE(r.geometry.nodes.contains("person3"));
    const Box child = *r.geometry.nodes.find("container1.person1");
    const Box p = *r.geometry.nodes.find("person3");
    // Dropped right under the child, far below the container's other child.
    const Box dropped { child.x, child.y + child.height + 300, p.width, p.height };
    const auto hint = dd::test::ok(session.drop_hint("default", "person3", dropped, false));
    ASSERT_TRUE(hint);
    const auto* pin = std::get_if<PinHint>(&*hint);
    ASSERT_NE(pin, nullptr);
    EXPECT_EQ(pin->reference, "container1");
}

TEST(Session, ADropBelowEveryBoxOfALayeredViewPinsItLast)
{
    // The drop above, in the default layered layout: past every box along the flow.
    Session session(people(""));
    const auto r = dd::test::ok(session.render("default"));
    const Box child = *r.geometry.nodes.find("container1.person1");
    const Box p = *r.geometry.nodes.find("person3");
    const Box dropped { child.x, child.y + child.height + 300, p.width, p.height };
    const auto hint = dd::test::ok(session.drop_hint("default", "person3", dropped, false));
    ASSERT_TRUE(hint);
    EXPECT_EQ(*hint, LayoutHint(PinEndHint { { "person3" }, FlowEnd::Last }));
}

} // namespace editor_test
