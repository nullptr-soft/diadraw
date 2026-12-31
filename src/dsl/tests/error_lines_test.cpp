// What an edit of the canvas does to the lines of a text that have an error.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/model/model.hpp"
#include "diadraw/model/operations.hpp"
#include "helpers.hpp"

namespace error_lines_test {

using namespace dd;
using namespace dd::dsl;
using test::contains;

namespace {

    std::ptrdiff_t error_count(const ParseResult& r)
    {
        return std::ranges::count(r.diagnostics, Severity::Error, &Diagnostic::severity);
    }

    /// `op` on `source` is refused, for the error on line `line`.
    void expect_refused(const std::string& source, const Operation& op, int line)
    {
        const auto r = parse(source);
        ASSERT_GT(error_count(r), 0) << source;
        const auto update = update_source(source, op, &r);
        ASSERT_FALSE(update.ok()) << source << "\n→\n" << update->source;
        EXPECT_TRUE(contains(update.error().message,
            "The text could not keep this edit while line " + std::to_string(line)
                + " has an error: "))
            << source << "\n"
            << update.error().message;
    }

} // namespace

// The parser reports a statement cut short where the text goes on: on the line after it.
TEST(ErrorLines, AStepAfterAHalfTypedOneGoesAlone)
{
    for (const std::string half : { "note \"Check with Bob\" over", "a ->", "x =", "activate",
             "note \"why\"", "a", "a -> zed", "b ->", "alt" }) {
        const std::string before = "model {\n  a = process\n";
        const std::string head = "  s = scenario \"S\" { // steps\n    // First.\n";
        const std::string rest = "    a -> a \"end\" // stays\n  }\n}\n";
        const std::string source = before + "  b = process\n" + head
            + "    a -> b \"ask\" // one\n    " + half + " // half\n    b -> a \"answer\" // two\n"
            + rest;
        const auto r = parse(source);
        ASSERT_GT(error_count(r), 0) << half;
        const auto update = update_source(source, op::RemoveElement { "b" }, &r);
        ASSERT_TRUE(update.ok()) << half << ": " << update.error().message;
        EXPECT_TRUE(update->minimal) << half;
        EXPECT_EQ(update->source, before + head + "    " + half + " // half\n" + rest);
    }
}

TEST(ErrorLines, StepsGoFromBlocksAndCommentsThatSpanLines)
{
    const std::string source = R"(model {
  a = process
  b = process
  s = scenario "S" {
    /* What Bob
       is asked. */
    loop "x" { a -> b "one" }
    note """
      To
      all
      """ over a
    note """
      Bob
      only
      """ over b
    m = a -> a "sent" // m
    alt "ok" { // frame
      b -> a
    } else "no" { /* two
      lines */ a -> b
      time "1" at n // waits for n
      time "2" at m
    }
    k = a -> b // k goes
    duration "3" from m to k // with it
  }
}
)";
    const auto r = parse(source);
    ASSERT_EQ(error_count(r), 1);
    const auto update = test::ok(update_source(source, op::RemoveElement { "b" }, &r));
    EXPECT_TRUE(update.minimal);
    EXPECT_EQ(update.source, R"(model {
  a = process
  s = scenario "S" {
    /* What Bob
       is asked. */
    loop "x" { }
    note """
      To
      all
      """ over a
    m = a -> a "sent" // m
    alt "ok" { // frame
    } else "no" { /* two
      lines */
      time "1" at n // waits for n
      time "2" at m
    }
  }
}
)");
}

// The statement is read up to what is wrong: deleting it alone would leave the rest of its line.
TEST(ErrorLines, ALineIsNotCutInTwo)
{
    auto text = [](const std::string& line) {
        return "model {\n  a = process\n  b = process\n  sys = system {\n    c = container\n  }\n"
               "}\nview v {\n  include *\n  "
            + line + " // why\n  pin a below sys\n}\n";
    };
    for (const std::string line : { "note n \"Ask Bob\" below b, a", "note n \"N\" below b zz" }) {
        expect_refused(text(line), op::RemoveDecoration { "v", 0 }, 10);
        expect_refused(text(line), op::RemoveElement { "b" }, 10);
    }
    for (const std::string line : { "pin b at 10, 20px", "rotate b 30 deg",
             "pin b right of a nowhere", "size b 10, 20, 30", "align a b, sys row" }) {
        expect_refused(text(line), op::RemoveHint { "v", 0 }, 10);
        expect_refused(text(line), op::RemoveElement { "b" }, 10);
    }
    // Hiding `b` takes it out of the lists.
    for (const std::string line :
        { "include b,sys", "include b -> sys", "include b \"x\"", "include b { }" }) {
        expect_refused(text(line), op::SetSelectors { "v", { "*" }, { } }, 10);
    }
    expect_refused(text("exclude b,sys"), op::SetSelectors { "v", { "*" }, { } }, 10);
}

// A clause on a line of its own is about the statement above: with that gone, about another.
TEST(ErrorLines, AClauseIsNotLeftWithoutItsStatement)
{
    const std::string source = "model {\n  a = process\n  b = process // B\n    // why\n"
                               "    description\n    classifier \"Java\" // about b\n"
                               "  sys = system {\n    d = container\n  }\n  a -> b \"x\"\n"
                               "    description\n    tag\n}\n";
    const auto r = parse(source);
    ASSERT_GE(error_count(r), 2);
    expect_refused(source, op::RemoveElement { "b" }, 5);
    expect_refused(source, op::MoveElement { "b", ElementId("sys"), { }, { }, { }, { } }, 5);
    expect_refused(source, op::RemoveRelationship { "a->b" }, 11);
    // With their statement they stay as they are.
    op::ChangeElementId rename;
    rename.id = "b";
    rename.to = "q";
    rename.name = "q";
    rename.relationships = { { "a->b", "a->q" } };
    const auto update = test::ok(update_source(source, rename, &r));
    EXPECT_TRUE(contains(update.source,
        "  q = process // B\n    // why\n    description\n    classifier \"Java\" // about b\n"))
        << update.source;
    EXPECT_TRUE(test::ok(update_source(source, op::RemoveElement { "sys.d" }, &r)).minimal);
}

// As many errors as before are not the same errors.
TEST(ErrorLines, AnErrorInPlaceOfAnotherIsNew)
{
    auto text = [](const std::string& in_model, const std::string& in_view) {
        return "model {\n  a = process\n  b = process\n  sys = system {\n    c = container\n  }\n"
            + in_model + "}\nview v {\n  include *\n" + in_view + "}\n";
    };
    expect_refused(text("", "  pin sys.c right of zed\n"), op::RemoveElement { "sys.c" }, 10);
    expect_refused(text("  b -> zed\n", ""), op::RemoveElement { "b" }, 7);
    // An element of its name in a container is not the one that the line names.
    expect_refused("model {\n  c = process\n  sys = system {\n    c = container\n  }\n"
                   "  c -> zed\n}\n",
        op::RemoveElement { "c" }, 6);
    expect_refused(text("", "  pin b\n"), op::RemoveElement { "b" }, 10);
    expect_refused(text("", "  note n \"N\"\n  n -> qq\n"), op::RemoveDecoration { "v", 0 }, 11);
    // The new name would go on with the one that is not finished.
    Element d;
    d.id = "d";
    d.kind = "process";
    d.name = "D";
    expect_refused("model {\n  sys = system\n}\nview v {\n  include sys. // half\n}\n",
        op::Batch { { op::AddElement { d }, op::SetSelectors { "v", { "sys", "d" }, { } } } }, 5);
}

// The last name of a list that is not finished, which the parser reports on the next line.
TEST(ErrorLines, AListCutShortKeepsItsError)
{
    const std::string source
        = "model {\n  a = process\n  b = process\n  sys = system\n}\nview v {\n"
          "  include a b sys. // half\n  layout grid\n}\n";
    expect_refused(source, op::RemoveElement { "sys" }, 7);
    expect_refused(source, op::SetSelectors { "v", { "a", "b" }, { } }, 7);
    const auto r = parse(source);
    const auto update = test::ok(update_source(source, op::RemoveElement { "b" }, &r));
    EXPECT_TRUE(contains(update.source, "  include a sys. // half\n")) << update.source;
    // A line that is about what goes alone goes with it.
    std::string alone = source;
    alone.replace(alone.find("a b sys."), 8, "a\n  include sys.");
    const auto gone = test::ok(update_source(alone, op::RemoveElement { "sys" }));
    EXPECT_TRUE(contains(gone.source, "  include a\n  layout grid\n")) << gone.source;
    const auto hidden = test::ok(update_source(alone, op::SetSelectors { "v", { "a" }, { } }));
    EXPECT_TRUE(contains(hidden.source, "  include a\n  layout grid\n")) << hidden.source;
}

// The error stands on the list, and is not its own.
TEST(ErrorLines, AListAfterAHalfTypedLineGoesWhole)
{
    const std::string source = "model {\n  a = process\n  b = process\n}\nview v {\n  include *\n"
                               "  note n \"N\"\n  n ->\n  exclude b // not b\n  layout grid\n}\n";
    const auto r = parse(source);
    ASSERT_EQ(error_count(r), 1);
    const auto update = test::ok(update_source(source, op::RemoveElement { "b" }, &r));
    EXPECT_EQ(update.source,
        "model {\n  a = process\n}\nview v {\n  include *\n"
        "  note n \"N\"\n  n ->\n  layout grid\n}\n");
}

// What the parser says of it depends on what follows: a name after `note` reads as a declaration.
TEST(ErrorLines, AHalfTypedLineKeepsItsErrorWhateverFollows)
{
    Element c;
    c.id = "c";
    c.kind = "process";
    c.name = "C";
    for (const std::string half : { "note", "system", "a ->", "a", "x =", "x = process on" }) {
        const std::string source = "model {\n  a = process\n  " + half + " // half\n}\n";
        const auto r = parse(source);
        ASSERT_GT(error_count(r), 0) << half;
        const auto update = update_source(source, op::AddElement { c }, &r);
        ASSERT_TRUE(update.ok()) << half << ": " << update.error().message;
        EXPECT_EQ(update->source,
            "model {\n  a = process\n  " + half + " // half\n  c = process \"C\"\n}\n");
    }
}

// A block without its `}` is reported where the text goes on: another line once that one goes.
TEST(ErrorLines, ABlockThatIsNotClosedKeepsItsError)
{
    const std::string source = "model {\n  a = process\nview v {\n  include *\n}\nview w {\n"
                               "  include a // w\n}\n";
    const auto r = parse(source);
    ASSERT_EQ(error_count(r), 1);
    const auto update = test::ok(update_source(source, op::RemoveView { "v" }, &r));
    EXPECT_EQ(update.source, "model {\n  a = process\nview w {\n  include a // w\n}\n");
    const auto last = test::ok(update_source(update.source, op::RemoveView { "w" }));
    EXPECT_EQ(last.source, "model {\n  a = process\n");
}

// What a line with an error declares would be there once the element of its name goes.
TEST(ErrorLines, WhatHadTheNameOfWhatGoesDoesNotComeToLife)
{
    const std::string source = "model {\n  a = process\n  b = process\n  a = scenario \"S\" {\n"
                               "    b -> b // step\n  }\n}\n";
    expect_refused(source, op::RemoveElement { "a" }, 4);
}

// A line's own name, given for a route, is not one that a line with an error waits for.
TEST(ErrorLines, ALineIsNotGivenANameThatAnotherWaitsFor)
{
    const std::string source = "model {\n  a = process\n  b = process\n  a -> b\n  a -> b\n"
                               "  a_b -> a // waits\n}\nview v {\n  include *\n}\n";
    const auto r = parse(source);
    ASSERT_EQ(error_count(r), 1);
    const auto update = test::ok(update_source(
        source, op::AddHint { "v", RouteHint { "a->b", { { 10, 20 } }, { }, { } }, { } }, &r));
    EXPECT_TRUE(update.minimal);
    EXPECT_EQ(error_count(update.result), 1);
    EXPECT_TRUE(contains(update.source, "  a_b2 = a -> b\n")) << update.source;
}

} // namespace error_lines_test
