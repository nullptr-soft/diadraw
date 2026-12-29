// A view's `layout`: each part is optional, and the printer leaves out what is the default (the
// view's default algorithm, `direction down`, an unset spacing).

#include <gtest/gtest.h>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "helpers.hpp"

namespace view_layout_test {

using namespace dd;
using namespace dd::dsl;
using Ids = std::vector<std::string>;
using test::summary;

namespace {

    const char* const kModel = R"(model {
  a = person "A"
  b = system "B"
  a -> b
  pay = scenario { a -> b "pay" }
}
)";

    const View& view(const ParseResult& r, const std::string& id)
    {
        const View* v = r.model.views.find(id);
        EXPECT_TRUE(v) << id;
        static const View none;
        return v ? *v : none;
    }

} // namespace

TEST(ViewLayout, TheAlgorithmCanBeLeftOut)
{
    auto r = parse(std::string(kModel) + R"(
view right {
  layout direction right
}

view roomy {
  layout spacing 60
}

view both {
  layout spacing 60 direction up
}

view boxes of pay {
  layout layered
}
)");
    EXPECT_TRUE(summary(r).empty()) << testing::PrintToString(summary(r));
    EXPECT_EQ(view(r, "right").layout, (LayoutOptions { "layered", Direction::Right, { } }));
    EXPECT_EQ(view(r, "roomy").layout, (LayoutOptions { "layered", Direction::Down, 60.0 }));
    EXPECT_EQ(view(r, "both").layout, (LayoutOptions { "layered", Direction::Up, 60.0 }));
    EXPECT_EQ(view(r, "boxes").layout.algorithm, "layered");
}

TEST(ViewLayout, TheDefaultsAreNotPrinted)
{
    auto r = parse(std::string(kModel) + R"(
view spelled {
  include *
  layout layered direction down
}

view right {
  include *
  layout layered direction right spacing 40
}

view tree {
  include *
  layout tree direction down
}

view sequence of pay {
  layout sequence
}

view boxes of pay {
  layout layered direction down
}
)");
    ASSERT_TRUE(summary(r).empty()) << testing::PrintToString(summary(r));
    EXPECT_EQ(print_layout(view(r, "spelled")), "");
    EXPECT_EQ(print_layout(view(r, "right")), "layout direction right spacing 40");
    EXPECT_EQ(print_layout(view(r, "tree")), "layout tree");
    EXPECT_EQ(print_layout(view(r, "sequence")), "");
    EXPECT_EQ(print_layout(view(r, "boxes")), "layout layered");
    const std::string printed = print(r.model);
    EXPECT_TRUE(test::contains(printed, "view spelled {\n  include *\n}")) << printed;
    EXPECT_TRUE(test::contains(printed, "view sequence of pay {\n}")) << printed;
    EXPECT_TRUE(test::contains(printed, "view boxes of pay {\n  layout layered\n}")) << printed;
    // The short form reads back as the same layouts.
    auto again = parse(printed);
    for (const char* id : { "spelled", "right", "tree", "sequence", "boxes" }) {
        EXPECT_EQ(view(again, id).layout, view(r, id).layout) << id;
    }
}

TEST(ViewLayout, AWrongDirectionWithoutAnAlgorithmIsNamed)
{
    auto r = parse(std::string(kModel) + R"(
view v {
  layout direction sideways
}
)");
    EXPECT_EQ(summary(r),
        (Ids { "9:20 error Unknown direction \"sideways\"; write right, left, down or up" }));
    EXPECT_EQ(view(r, "v").layout.direction, Direction::Down);
}

TEST(ViewLayout, ASequenceSaysItTakesNoDirectionOrSpacing)
{
    auto r = parse(std::string(kModel) + R"(
view v of pay {
  layout direction right spacing 40
}

view cut {
  layout direction
}

view slip {
  layout right
}

view down of pay {
  layout direction down
}

view wrapped {
  layout direction
    right
}

view spacedbelow {
  layout
    spacing 60
}

view treebelow {
  layout
    tree
}
)");
    EXPECT_EQ(summary(r),
        (Ids {
            "9:10 warning A sequence has no direction: its messages always run down; `layout "
            "layered` draws the scenario on the boxes",
            "9:26 warning A sequence takes no `spacing`: its lifelines and messages are spaced by "
            "their labels; `layout layered` draws the scenario on the boxes",
            "13:10 error Say which way after `direction`: right, left, down or up",
            "17:10 warning Unknown layout \"right\"; a direction follows the word direction, as "
            "`layout direction right`; using layered (known: layered, tree, grid, radial, force, "
            "fixed, sequence)",
        }))
        << testing::PrintToString(summary(r));
    // A value on the next line is read, as after an algorithm.
    EXPECT_EQ(view(r, "wrapped").layout.direction, Direction::Right);
    EXPECT_EQ(view(r, "spacedbelow").layout, (LayoutOptions { "layered", Direction::Down, 60.0 }));
    EXPECT_EQ(view(r, "treebelow").layout.algorithm, "tree");
    // A scenario's view without an algorithm stays a sequence.
    EXPECT_EQ(view(r, "v").layout, (LayoutOptions { "sequence", Direction::Right, 40.0 }));
    // The algorithm a `layout` cut short does not change: the view's default.
    EXPECT_EQ(view(r, "cut").layout.algorithm, "layered");
}

} // namespace view_layout_test
