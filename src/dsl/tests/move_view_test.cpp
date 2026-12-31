// op::MoveView: a view past another in the text, with its comments, and nothing else moved. The
// edges of a text that element moves share with it are here too.

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "diadraw/dsl/patch.hpp"
#include "diadraw/model/operations.hpp"
#include "helpers.hpp"

namespace move_view_test {

using namespace dd;

namespace {

    constexpr std::string_view kModel = "model {\n  a = system \"A\"\n}\n";

    /// The ids of the views of `source`, in the text's order.
    std::vector<std::string> views_of(const std::string& source)
    {
        std::vector<std::string> ids;
        for (const View& v : test::parse_clean(source).model.views) {
            ids.push_back(v.id);
        }
        return ids;
    }

    /// `source` with view `id` moved past `past`, as a patch; empty when it is no patch.
    std::string moved(const std::string& source, const std::string& id, const std::string& past)
    {
        const auto update = test::ok(dsl::update_source(source, op::MoveView { id, past }));
        EXPECT_EQ(dsl::apply_edits(source, update.edits), update.source);
        return update.minimal ? update.source : "";
    }

} // namespace

TEST(MoveView, PassesTheOtherWithItsComments)
{
    const std::string one = "// The first one.\nview one { // 1\n  include *\n} // end of 1\n";
    const std::string two = "// The second one,\n// on two lines.\nview two {\n  include a\n}\n";
    const std::string model(kModel);
    const std::string source = model + "\n" + one + "\n" + two;
    const std::string swapped = model + "\n" + two + "\n" + one;
    EXPECT_EQ(moved(source, "one", "two"), swapped);
    EXPECT_EQ(moved(source, "two", "one"), swapped);
    EXPECT_EQ(moved(swapped, "one", "two"), source);
    EXPECT_EQ(views_of(swapped), (std::vector<std::string> { "two", "one" }));
}

TEST(MoveView, LeavesWhatStandsBetween)
{
    const std::string source = "view one {\n  include *\n}\n\n" + std::string(kModel)
        + "\nstyle system {\n  fill \"#ff0000\"\n}\nview two {\n  include *\n}\nview three {\n"
          "  include a\n}\n";
    const std::string down = moved(source, "one", "two");
    EXPECT_EQ(down,
        std::string(kModel)
            + "\nstyle system {\n  fill \"#ff0000\"\n}\nview two {\n  include *\n}\n\nview one {\n"
              "  include *\n}\nview three {\n  include a\n}\n");
    const std::string first = moved(source, "three", "one");
    EXPECT_EQ(views_of(first), (std::vector<std::string> { "three", "one", "two" }));
    const std::string last = moved(source, "one", "three");
    EXPECT_EQ(views_of(last), (std::vector<std::string> { "two", "three", "one" }));
}

TEST(MoveView, KeepsATextWithoutALastLineBreak)
{
    const std::string model(kModel);
    const std::string one = "view one {\n  include *\n}", two = "view two {\n  include a\n}";
    const std::string source = model + one + "\n" + two;
    for (const std::string& text : { moved(source, "one", "two"), moved(source, "two", "one") }) {
        EXPECT_EQ(views_of(text), (std::vector<std::string> { "two", "one" })) << text;
        EXPECT_EQ(text, model + two + "\n" + one);
    } // Two blank lines above the last view, which moves over more than the view above it.
    EXPECT_EQ(moved(one + "\n" + model + "\n\n" + two, "two", "one"),
        two + "\n\n\n" + one + "\n" + model.substr(0, model.size() - 1));
}

TEST(MoveView, MovesInATextWithAnErrorElsewhere)
{
    const std::string source = "model {\n  a = system \"A\"\n  b =\n}\nview one {\n  include *\n}\n"
                               "view two {\n  include a\n}\n";
    const auto r = dsl::parse(source);
    const auto update = test::ok(dsl::update_source(source, op::MoveView { "two", "one" }, &r));
    EXPECT_EQ(update.source,
        "model {\n  a = system \"A\"\n  b =\n}\nview two {\n  include a\n}\nview one {\n"
        "  include *\n}\n");
}

TEST(MoveView, KeepsTheLineBreaksOfWindows)
{
    const std::string model = "model {\r\n  a = system \"A\"\r\n}\r\n";
    const std::string one = "// One.\r\nview one {\r\n  include *\r\n}";
    const std::string two = "view two {\r\n  include a\r\n}";
    for (const std::string& end : { std::string("\r\n"), std::string() }) {
        const std::string source = model + one + "\r\n\r\n" + two + end;
        const std::string swapped = model + two + "\r\n\r\n" + one + end;
        EXPECT_EQ(moved(source, "one", "two"), swapped);
        EXPECT_EQ(moved(source, "two", "one"), swapped);
        EXPECT_EQ(moved(swapped, "two", "one"), source);
    }
}

// The first view of a text has nothing above it, or a blank line that a view was moved from.
TEST(MoveView, MovesAtTheTopOfTheText)
{
    const std::string model(kModel);
    const std::string one = "// One.\nview one {\n  include *\n}\n";
    const std::string two = "view two {\n  include a\n}\n";
    EXPECT_EQ(
        moved(one + "\n" + model + "\n" + two, "one", "two"), model + "\n" + two + "\n" + one);
    EXPECT_EQ(moved(one + "\n\n" + model + two, "one", "two"), model + two + "\n\n" + one);
    EXPECT_EQ(moved("\n" + one + two + model, "one", "two"), "\n" + two + one + model);
    EXPECT_EQ(moved("\n" + one + two + model, "two", "one"), "\n" + two + one + model);
}

// What stands after a view without its `}` would become a part of it.
TEST(MoveView, StaysWhereABlockIsNotClosed)
{
    const std::string model(kModel);
    const std::string one = "view one {\n  include *\n}\n";
    for (const std::string& two : {
             std::string("view two {\n  include a\n"),
             std::string("view two {\n  note \"x\" {\n    fill \"#ff0000\"\n  }\n"),
             std::string("view two {\n  include a\n  /* not closed\n}\n"),
             std::string("view two {"),
         }) {
        const std::string source = model + one + two;
        const auto r = dsl::parse(source);
        ASSERT_TRUE(r.model.views.contains("two")) << source;
        for (const auto& move : { op::MoveView { "one", "two" }, op::MoveView { "two", "one" } }) {
            const auto update = dsl::update_source(source, move, &r);
            EXPECT_FALSE(update.ok() && update->minimal) << (update.ok() ? update->source : "");
        }
    }
}

// An element moved past another one follows the same rule.
TEST(MoveElement, StaysWhereABlockIsNotClosed)
{
    const std::string source = "model {\n  a = system \"A\"\n  b = system \"B\" {\n"
                               "    c = container \"C\"\n    /* not closed\n  }\n}\n";
    const auto r = dsl::parse(source);
    ASSERT_TRUE(r.model.elements.contains("b.c"));
    op::MoveElement down { "a", { }, { }, { }, { }, { } };
    down.after = "b";
    op::MoveElement up { "b", { }, { }, { }, { }, { } };
    up.before = "a";
    for (const auto& move : { down, up }) {
        const auto update = dsl::update_source(source, move, &r);
        EXPECT_FALSE(update.ok() && update->minimal) << (update.ok() ? update->source : "");
    }
}

// The body goes with its only element: that starts in the middle of a line, at the end of the text.
TEST(MoveElement, LeavesAContainerAtTheEndOfTheText)
{
    const std::string source = "model {\n  b = system\n  c = system { a = container }";
    const auto r = dsl::parse(source);
    op::MoveElement out { "c.a", { }, { }, { }, { }, { } };
    out.before = "c";
    const auto update = test::ok(dsl::update_source(source, out, &r));
    EXPECT_TRUE(update.minimal);
    EXPECT_EQ(update.source, "model {\n  b = system\n  a = container\n  c = system");
}

TEST(MoveView, IsNoPatchWhereACommentEndsOnTheViewsLine)
{
    const std::string source = "/* All of it,\n   whole. */ view one {\n  include *\n}\n"
                               "view two {\n  include a\n}\n"
        + std::string(kModel);
    EXPECT_EQ(moved(source, "one", "two"), "");
    EXPECT_EQ(moved(source, "two", "one"), "");
}

TEST(MoveView, NeedsTwoViewsOfTheDocument)
{
    const std::string source = std::string(kModel) + "view one {\n  include *\n}\n";
    EXPECT_FALSE(dsl::update_source(source, op::MoveView { "one", "nope" }).ok());
    EXPECT_FALSE(dsl::update_source(source, op::MoveView { "nope", "one" }).ok());
    EXPECT_FALSE(dsl::update_source(source, op::MoveView { "one", "one" }).ok());
}

} // namespace move_view_test
