// Moving an element by one place in the text (Session::reorder): the lines each way writes, what it
// passes, the ids that follow, and what the view shows at once. A table's rows are in
// src/host/tests/er_rows_test.cpp.

#include <algorithm>
#include <cstddef>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "diadraw/dsl/patch.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/model/json.hpp"
#include "helpers.hpp"

namespace reorder_test {

using namespace dd;
using dd::editor::Reorder;
using dd::editor::Session;

namespace {

    constexpr std::string_view kView = "\nview v {\n  include **\n}\n";

    /// A document with these lines in its model, drawn whole.
    std::string drawn(std::string_view lines)
    {
        return "model {\n" + std::string(lines) + "}\n" + std::string(kView);
    }

    /// Moves `id` `way`. The text reads back as the model of the edit and only its own lines
    /// change; empty when there is nothing to pass.
    std::optional<std::string> moved(Session& session, const ElementId& id, Reorder way)
    {
        test::ok(session.render("v"));
        const std::string before = session.source();
        const auto done = test::ok(session.reorder("v", id, way));
        if (!done) {
            EXPECT_EQ(session.source(), before);
            return std::nullopt;
        }
        const dsl::SourceUpdate& update = done->update;
        EXPECT_TRUE(update.minimal) << update.source;
        EXPECT_EQ(dsl::apply_edits(before, update.edits), update.source);
        EXPECT_EQ(session.source(), update.source);
        const Model read = dsl::parse(update.source).model;
        EXPECT_EQ(to_json(read).dump(), to_json(session.model()).dump()) << update.source;
        return update.source;
    }

    /// The model's lines of `drawn(lines)` with `id` moved `way`.
    std::string lines_of(std::string_view lines, const ElementId& id, Reorder way)
    {
        Session session(drawn(lines));
        const auto text = moved(session, id, way);
        if (!text) {
            return "nothing";
        }
        const std::size_t head = std::string_view("model {\n").size();
        return text->substr(head, text->size() - head - 2 - kView.size());
    }

    /// The boxes of view `v`, from the left, that `ids` names.
    std::vector<ElementId> across(Session& session, std::vector<ElementId> ids)
    {
        const auto drawing = test::ok(session.render("v"));
        const auto left = [&](const ElementId& id) { return drawing.geometry.nodes.find(id)->x; };
        std::ranges::sort(ids, { }, left);
        return ids;
    }

} // namespace

TEST(Reorder, AShapesLinesPassThoseOfTheOneBeforeItOrAfterIt)
{
    constexpr std::string_view lines = "  // the first\n"
                                       "  a = process \"A\"   // beside a\n"
                                       "  b = process {\n"
                                       "    // inside\n"
                                       "    in_b = process\n"
                                       "  }\n"
                                       "  a -> b\n"
                                       "  c = process \"C\"\n";
    EXPECT_EQ(lines_of(lines, "b", Reorder::Up),
        "  b = process {\n    // inside\n    in_b = process\n  }\n"
        "  // the first\n  a = process \"A\"   // beside a\n  a -> b\n  c = process \"C\"\n");
    // Only its own lines move: the line between it and c stays where it is.
    EXPECT_EQ(lines_of(lines, "b", Reorder::Down),
        "  // the first\n  a = process \"A\"   // beside a\n  a -> b\n  c = process \"C\"\n"
        "  b = process {\n    // inside\n    in_b = process\n  }\n");
    EXPECT_EQ(lines_of(lines, "a", Reorder::Up), "nothing");
    EXPECT_EQ(lines_of(lines, "c", Reorder::Down), "nothing");
    EXPECT_EQ(lines_of(lines, "b.in_b", Reorder::Up), "nothing");
    EXPECT_EQ(lines_of(lines, "b.in_b", Reorder::Out), "nothing"); // not a table's row
    EXPECT_EQ(lines_of(lines, "nobody", Reorder::Up), "nothing");
}

TEST(Reorder, AShapePassesOneWithACommentInFrontOfItOnItsLine)
{
    constexpr std::string_view lines = "  // above a\n"
                                       "  /* a's */ a = process\n"
                                       "  /* b's */ b = process   // beside b\n";
    EXPECT_EQ(lines_of(lines, "b", Reorder::Up),
        "  /* b's */ b = process   // beside b\n  // above a\n  /* a's */ a = process\n");
    EXPECT_EQ(lines_of(lines, "a", Reorder::Down), lines_of(lines, "b", Reorder::Up));
}

// What cannot be written in place is refused, and the text stays as it is.
TEST(Reorder, AShapeAndACommentThatEndsOnItsLineStayTogether)
{
    const std::string source = drawn("  /* On two\n     lines. */ a = process\n  b = process\n");
    Session session(source);
    test::ok(session.render("v"));
    for (const auto& [id, way] : { std::pair("b", Reorder::Up), std::pair("a", Reorder::Down) }) {
        const auto refused = session.reorder("v", id, way);
        ASSERT_FALSE(refused);
        EXPECT_EQ(refused.error().message,
            "\"" + std::string(id)
                + "\" cannot move there in the text as it is written: move it in the text");
        EXPECT_EQ(session.source(), source);
    }
}

TEST(Reorder, PassesOnlyWhatTheViewDrawsBesideIt)
{
    const std::string source = "model {\n  a = process\n  b = process\n  c = process\n}\n\n"
                               "view v {\n  include a c\n}\n";
    Session session(source);
    EXPECT_EQ(moved(session, "c", Reorder::Up),
        "model {\n  c = process\n  a = process\n  b = process\n}\n\nview v {\n  include a c\n}\n");
    // The other way too: b stays where it is.
    EXPECT_EQ(moved(session, "c", Reorder::Down),
        "model {\n  a = process\n  c = process\n  b = process\n}\n\nview v {\n  include a c\n}\n");
    // The view does not draw b, and there is no such view as w.
    EXPECT_TRUE(session.reorders("v", "b").empty());
    EXPECT_TRUE(session.reorders("w", "a").empty());
}

TEST(Reorder, StaysInItsElementAndItsGroup)
{
    constexpr std::string_view lines = "  a = process\n"
                                       "  group \"G\" {\n"
                                       "    b = process\n"
                                       "    c = process\n"
                                       "  }\n"
                                       "  d = process\n";
    EXPECT_EQ(lines_of(lines, "b", Reorder::Up), "nothing");
    EXPECT_EQ(lines_of(lines, "c", Reorder::Down), "nothing");
    EXPECT_EQ(lines_of(lines, "c", Reorder::Up),
        "  a = process\n  group \"G\" {\n    c = process\n    b = process\n  }\n  d = process\n");
    // Past the group, to the shape it is drawn beside.
    EXPECT_EQ(lines_of(lines, "d", Reorder::Up),
        "  d = process\n  a = process\n  group \"G\" {\n    b = process\n    c = process\n  }\n");
    EXPECT_EQ(lines_of(lines, "a", Reorder::Down),
        "  group \"G\" {\n    b = process\n    c = process\n  }\n  d = process\n  a = process\n");
}

// A heading that stands apart is about the lines below it, whichever they are.
TEST(Reorder, LeavesAHeadingWhereItIs)
{
    constexpr std::string_view lines = "  // --- Front ---\n\n  a = process\n  b = process\n\n"
                                       "  // --- Back ---\n\n  c = process\n  d = process\n";
    EXPECT_EQ(lines_of(lines, "b", Reorder::Down),
        "  // --- Front ---\n\n  a = process\n\n"
        "  // --- Back ---\n\n  c = process\n  b = process\n  d = process\n");
    EXPECT_EQ(lines_of(lines, "c", Reorder::Up),
        "  // --- Front ---\n\n  a = process\n  c = process\n  b = process\n\n"
        "  // --- Back ---\n\n  d = process\n");
}

// The blank lines stand between the declarations as before, however far one goes.
TEST(Reorder, KeepsTheBlankLinesBetweenShapes)
{
    const std::string source
        = drawn("  a = process {\n    in_a = process\n  }\n\n  b = process\n \n\n  c = process\n");
    Session session(source);
    EXPECT_EQ(moved(session, "a", Reorder::Down),
        drawn("  b = process\n\n  a = process {\n    in_a = process\n  }\n \n\n  c = process\n"));
    EXPECT_EQ(moved(session, "a", Reorder::Down),
        drawn("  b = process\n\n  c = process\n \n\n  a = process {\n    in_a = process\n  }\n"));
    ASSERT_TRUE(moved(session, "a", Reorder::Up));
    EXPECT_EQ(moved(session, "a", Reorder::Up), source);
    // Past something else, one blank line goes along.
    EXPECT_EQ(
        lines_of("  a = process\n\n  b = process\n\n  a -> b\n\n  c = process\n", "c", Reorder::Up),
        "  a = process\n\n  c = process\n\n  b = process\n\n  a -> b\n");
    EXPECT_EQ(lines_of("  a = process\n\n  b = process\n\n  a -> b\n\n  c = process\n", "b",
                  Reorder::Down),
        "  a = process\n\n  a -> b\n\n  c = process\n\n  b = process\n");
}

TEST(Reorder, ACommentBesideAShapeGoesAlongToItsEnd)
{
    constexpr std::string_view lines
        = "  a = process /* one\n               two */\n  b = process\n";
    EXPECT_EQ(lines_of(lines, "a", Reorder::Down),
        "  b = process\n  a = process /* one\n               two */\n");
    EXPECT_EQ(lines_of(lines, "b", Reorder::Up), lines_of(lines, "a", Reorder::Down));
}

// An imported file's shapes are not in this text: nothing passes them, and they do not move.
TEST(Reorder, PassesOnlyWhatThisDocumentDeclares)
{
    Session session;
    session.set_imports("/main.draw", [](const std::string&) -> std::optional<std::string> {
        return "model {\n  c = process\n  d = process\n}\n";
    });
    session.set_source("import \"people.draw\"\n\n" + drawn("  a = process\n  b = process\n"));
    const auto drawing = test::ok(session.render("v"));
    ASSERT_TRUE(drawing.geometry.nodes.contains("c"));
    EXPECT_EQ(session.reorders("v", "a"), (std::vector<Reorder> { Reorder::Down }));
    EXPECT_EQ(session.reorders("v", "b"), (std::vector<Reorder> { Reorder::Up }));
    EXPECT_TRUE(session.reorders("v", "c").empty());
    EXPECT_TRUE(session.reorders("v", "d").empty());
}

TEST(Reorder, APortPassesOneOnItsSide)
{
    const std::string head = "style box.a { side west }\nstyle box.b { side north }\n"
                             "style box.c { side west }\n\nmodel {\n  box = process {\n";
    const std::string tail = "    in = process\n  }\n}\n" + std::string(kView);
    Session session(head + "    a = port\n    b = port\n    c = port\n" + tail);
    EXPECT_FALSE(moved(session, "box.b", Reorder::Up));
    EXPECT_FALSE(moved(session, "box.b", Reorder::Down));
    EXPECT_FALSE(moved(session, "box.in", Reorder::Up));
    EXPECT_EQ(moved(session, "box.c", Reorder::Up),
        head + "    c = port\n    a = port\n    b = port\n" + tail);
    const auto drawing = test::ok(session.render("v"));
    EXPECT_LT(drawing.geometry.nodes.find("box.c")->y, drawing.geometry.nodes.find("box.a")->y);
}

// Two lines between the same ends are told apart by their order in the text, so they change names
// when a declaration that holds one of them passes the other.
TEST(Reorder, TheLinesDeclaredInsideKeepWhatTheyAre)
{
    const std::string source = drawn("  a = process\n"
                                     "  b = process\n"
                                     "  a -> b \"one\"\n"
                                     "  c = process {\n"
                                     "    a -> b \"two\"\n"
                                     "  }\n");
    Session session(source);
    ASSERT_EQ(session.model().relationships.find("a->b#2")->label, "two");
    ASSERT_TRUE(moved(session, "c", Reorder::Up));
    EXPECT_EQ(session.model().relationships.find("a->b")->label, "two");
    EXPECT_EQ(session.model().relationships.find("a->b#2")->label, "one");
}

// A view keeps its shapes where they were across an edit; a change of places is the exception.
TEST(Reorder, AViewShowsTheNewOrderAtOnceAndUndoPutsItBack)
{
    const std::string source = drawn("  top = process\n"
                                     "  a = process\n"
                                     "  b = process\n"
                                     "  c = process\n"
                                     "  top -> a\n"
                                     "  top -> b\n"
                                     "  top -> c\n");
    Session session(source);
    const std::vector<ElementId> all { "a", "b", "c" };
    ASSERT_EQ(across(session, all), all);
    ASSERT_TRUE(moved(session, "c", Reorder::Up));
    EXPECT_EQ(across(session, all), (std::vector<ElementId> { "a", "c", "b" }));
    ASSERT_TRUE(moved(session, "c", Reorder::Up));
    EXPECT_EQ(across(session, all), (std::vector<ElementId> { "c", "a", "b" }));
    session.set_source(source); // as the app's Undo does
    EXPECT_EQ(across(session, all), all);
}

// The hints of a view say where a shape is, whatever the order of the text, so they stay.
TEST(Reorder, LeavesTheHintsOfTheViews)
{
    const std::string hints = "\nview v {\n  include **\n  order b a   // on purpose\n}\n\n"
                              "view w {\n  include **\n  layout fixed\n  pin a at 0, 0\n"
                              "  pin b at 200, 0\n}\n";
    Session session("model {\n  a = process\n  b = process\n}\n" + hints);
    const std::vector<ElementId> all { "a", "b" };
    const std::vector<ElementId> ordered { "b", "a" };
    ASSERT_EQ(across(session, all), ordered);
    EXPECT_EQ(
        moved(session, "a", Reorder::Down), "model {\n  b = process\n  a = process\n}\n" + hints);
    EXPECT_EQ(across(session, all), ordered);
    EXPECT_TRUE(test::ok(session.render("v")).geometry.ignored_hints.empty());
}

// A fixed view puts shapes without a pin in a row, in the order of the text. A hint that says
// otherwise once the order has changed goes with the move, and the undo brings both back.
TEST(Reorder, TakesOutAHintThatTheNewOrderContradicts)
{
    const std::string source = "model {\n  a = process\n  b = process\n}\n\n"
                               "view v {\n  include **\n  layout fixed\n  pin b right of a\n}\n";
    Session session(source);
    ASSERT_TRUE(test::ok(session.render("v")).geometry.ignored_hints.empty());
    EXPECT_EQ(moved(session, "a", Reorder::Down),
        "model {\n  b = process\n  a = process\n}\n\n"
        "view v {\n  include **\n  layout fixed\n}\n");
    EXPECT_TRUE(test::ok(session.render("v")).geometry.ignored_hints.empty());
    session.set_source(source);
    EXPECT_TRUE(test::ok(session.render("v")).geometry.ignored_hints.empty());
}

// The steps of a sequence order its lifelines, not the lines that declare the participants.
TEST(Reorder, HasNothingToDoInASequence)
{
    Session session("model {\n  a = process\n  b = process\n"
                    "  v = scenario \"S\" {\n    b -> a \"x\"\n  }\n}\n");
    test::ok(session.render("v"));
    EXPECT_TRUE(session.reorders("v", "a").empty());
    EXPECT_FALSE(moved(session, "a", Reorder::Down));
}

TEST(Reorder, GoesOnBesideAnErrorElsewhereInTheText)
{
    Session session(drawn("  a = process\n  b = process\n  a -> nobody\n"));
    EXPECT_EQ(
        moved(session, "b", Reorder::Up), drawn("  b = process\n  a = process\n  a -> nobody\n"));
}

// Up and then down is the order it started with, and no order of the lines leaves a hint unmet that
// the view had met.
TEST(Reorder, AnyShapeGoesUpAndComesBack)
{
    std::mt19937 random(12);
    auto below = [&](std::size_t n) { return static_cast<std::size_t>(random() % n); };
    auto name = [](std::size_t i) { return "n" + std::to_string(i); };
    int moves = 0;
    for (int round = 0; round < 8; ++round) {
        std::string lines;
        const std::size_t count = 4 + below(4);
        for (std::size_t i = 0; i < count; ++i) {
            lines += below(3) == 0 ? "  // about " + name(i) + "\n" : "";
            lines += "  " + name(i) + " = process" + (below(3) == 0 ? "   // beside\n" : "\n");
            if (i > 0 && below(4) != 0) {
                lines += "  " + name(below(i)) + " -> " + name(i) + "\n";
            }
        }
        const std::string source = "model {\n" + lines + "}\n\nview v {\n  include **\n  align n0 "
            + name(1 + below(count - 1)) + "\n}\n";
        Session session(source);
        const std::vector<ElementId> ids = session.model().elements.keys();
        for (const ElementId& id : ids) {
            if (!test::ok(session.render("v")).geometry.ignored_hints.empty()) {
                break;
            }
            if (!moved(session, id, Reorder::Up)) {
                EXPECT_EQ(id, ids.front());
                continue;
            }
            ++moves;
            EXPECT_TRUE(test::ok(session.render("v")).geometry.ignored_hints.empty())
                << session.source();
            ASSERT_TRUE(moved(session, id, Reorder::Down));
            EXPECT_EQ(dsl::parse(session.source()).model.elements.keys(), ids);
        }
    }
    EXPECT_GT(moves, 20);
}

} // namespace reorder_test
