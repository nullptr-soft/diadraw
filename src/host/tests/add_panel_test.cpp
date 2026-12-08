// The Add panel every native shell shows: its search and the picture of each entry.

#include <gtest/gtest.h>

#include <algorithm>
#include <vector>

#include "host/document.hpp"

using dd::host::add_choice_heading;
using dd::host::add_choice_icon;
using dd::host::add_choice_matches;
using dd::host::add_choices;
using dd::host::AddChoice;

TEST(AddPanel, TheBuiltInKindsAreBasicAndALibrarysKindsUnderTheirGroupAndSection) {
  EXPECT_EQ(add_choice_heading({"process", "process", "", ""}), "Basic");
  EXPECT_EQ(add_choice_heading({"flowchart:loop", "Loop", "Flowchart", "Flow control"}), "Flowchart · Flow control");
  EXPECT_EQ(add_choice_heading({"x:y", "Y", "X", ""}), "X");
}

namespace {

/// Whether every point of every path of `icon`, through the transforms in force, lies on its page
/// (with `slack` for a stroke drawn on the edge).
bool inside_page(const dd::draw::DisplayList& icon, double slack) {
  std::vector<dd::draw::Matrix> saved;
  dd::draw::Matrix m = icon.root;
  for (const auto& item : icon.items) {
    if (item.kind == dd::draw::Item::Save) saved.push_back(m);
    if (item.kind == dd::draw::Item::Restore && !saved.empty()) {
      m = saved.back();
      saved.pop_back();
    }
    if (item.kind == dd::draw::Item::Transform) m = m * item.matrix;
    if (item.kind != dd::draw::Item::Path) continue;
    for (const auto& segment : item.path) {
      int points = segment.op == dd::draw::Segment::Cubic ? 3 : segment.op == dd::draw::Segment::Close ? 0 : 1;
      for (int i = 0; i < points; ++i) {
        auto p = m.apply(segment.p[i]);
        if (p.x < -slack || p.y < -slack || p.x > icon.width + slack || p.y > icon.height + slack) return false;
      }
    }
  }
  return true;
}

}  // namespace

TEST(AddPanel, SearchFindsAnEntryByItsLabelValueGroupOrSectionInAnyCase) {
  AddChoice loop{"flowchart:loop", "Loop", "Flowchart", "Flow control"};
  EXPECT_TRUE(add_choice_matches(loop, ""));
  EXPECT_TRUE(add_choice_matches(loop, "loop"));
  EXPECT_TRUE(add_choice_matches(loop, "LOO"));
  EXPECT_TRUE(add_choice_matches(loop, "flowchart:"));
  EXPECT_TRUE(add_choice_matches(loop, "chart"));
  EXPECT_TRUE(add_choice_matches(loop, "control"));
  EXPECT_FALSE(add_choice_matches(loop, "database"));
  EXPECT_TRUE(add_choice_matches({"database", "database", "", ""}, "Data"));
  // Spaces around what is typed are not meant; the heading as the panel shows it is searched too.
  EXPECT_TRUE(add_choice_matches(loop, "  loop "));
  EXPECT_TRUE(add_choice_matches(loop, "Flowchart · Flow"));
  EXPECT_TRUE(add_choice_matches({"database", "database", "", ""}, "basic"));
  EXPECT_FALSE(add_choice_matches(loop, "lo op"));
}

TEST(AddPanel, EveryEntryHasAPictureThatFitsTheSizeAsked) {
  for (const auto& choice : add_choices()) {
    SCOPED_TRACE(choice.value);
    auto icon = add_choice_icon(choice.value, 32);
    // An exclusive arc is drawn across lines, so alone it is nothing: the panel shows its name.
    if (choice.value == "er:arc") {
      EXPECT_FALSE(icon);
      continue;
    }
    ASSERT_TRUE(icon);
    EXPECT_EQ(icon->width, 32);
    EXPECT_EQ(icon->height, 32);
    EXPECT_TRUE(inside_page(*icon, 1));
    // Something is drawn, and none of it is the page's background.
    EXPECT_TRUE(std::any_of(icon->items.begin(), icon->items.end(), [](const dd::draw::Item& i) {
      return i.kind == dd::draw::Item::Path || i.kind == dd::draw::Item::Label;
    }));
    EXPECT_TRUE(std::none_of(icon->items.begin(), icon->items.end(), [](const dd::draw::Item& i) {
      return i.kind == dd::draw::Item::Path && i.owner.empty() && i.paint.fill;
    }));
  }
}

TEST(AddPanel, APictureIsTheElementScaledDownEvenly) {
  auto small = add_choice_icon("process", 20);
  auto large = add_choice_icon("process", 40);
  ASSERT_TRUE(small && large);
  // Drawn once per size: asking again gives the same picture.
  EXPECT_EQ(add_choice_icon("process", 20), small);
  EXPECT_DOUBLE_EQ(small->root.a, small->root.d);
  EXPECT_LT(small->root.a, 1);
  EXPECT_DOUBLE_EQ(large->root.a, 2 * small->root.a);
}

TEST(AddPanel, AKindThatDrawsOnlyItsNameIsNamedAfterItsEntry) {
  auto icon = add_choice_icon("uml:generalizationset", 32);
  ASSERT_TRUE(icon);
  EXPECT_TRUE(std::any_of(icon->items.begin(), icon->items.end(), [](const dd::draw::Item& i) {
    return i.kind == dd::draw::Item::Label && i.text.content == "Generalization set";
  }));
}

TEST(AddPanel, AValueThatIsNoEntryHasNoPicture) {
  EXPECT_FALSE(add_choice_icon("uml:nosuchkind", 32));
  EXPECT_FALSE(add_choice_icon("", 32));
  EXPECT_FALSE(add_choice_icon("process", 0));
}
