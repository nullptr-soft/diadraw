// `layout of api direction right`: a container's own direction in a view. It lowers to a
// DirectionHint, prints back, follows a rename, and says when it has no effect.

#include <gtest/gtest.h>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/model/json.hpp"
#include "helpers.hpp"

namespace container_layout_test {

using namespace dd;
using namespace dd::dsl;
using Ids = std::vector<std::string>;
using test::summary;

namespace {

const char* const kShop = R"(model {
  shop = system "Shop" {
    web = container "Web"
    api = container "API"
    web -> api
  }
  lone = person "Lone"
}
)";

}  // namespace

TEST(ContainerLayout, LowersToADirectionAndPrintsBack) {
  auto r = parse(std::string(kShop) + R"(
view all {
  layout layered direction down
  layout of shop direction right
}

view inside of shop {
  include **
  layout of shop direction up
}
)");
  EXPECT_TRUE(summary(r).empty()) << testing::PrintToString(summary(r));
  const View* all = r.model.views.find("all");
  ASSERT_TRUE(all);
  EXPECT_EQ(all->layout.direction, Direction::Down);
  ASSERT_EQ(all->hints.size(), 1u);
  EXPECT_EQ(all->hints[0], (LayoutHint{DirectionHint{"shop", Direction::Right}}));
  EXPECT_EQ(print_hint(all->hints[0], r.model), "layout of shop direction right");
  auto again = parse(print(r.model));
  ASSERT_TRUE(again.model.views.find("all") && again.model.views.find("inside") && r.model.views.find("inside"));
  EXPECT_EQ(again.model.views.find("all")->hints, all->hints);
  EXPECT_EQ(again.model.views.find("inside")->hints, r.model.views.find("inside")->hints);
  // And through the JSON form.
  const auto j = to_json(all->hints[0]);
  EXPECT_EQ(test::ok(hint_from_json(j)), all->hints[0]);
}

TEST(ContainerLayout, SaysWhatItCannotDo) {
  auto r = parse(std::string(kShop) + R"(
view v {
  layout of shop
  layout of shop direction right spacing 40
  layout of shop direction left
  layout of lone direction up
  layout of nothing direction up
  layout of shop direction sideways
  layout of
}

view tree {
  layout tree
  layout of shop direction right
}
)");
  EXPECT_EQ(summary(r), (Ids{
                            "11:3 error Say which way the container's children flow, as `layout of shop direction right`",
                            "12:34 warning A container's `layout` sets only its direction; spacing is the view's, on "
                            "its own `layout` line",
                            "13:3 warning The view already has a `layout` for \"shop\"; the last one wins",
                            "14:3 warning View \"v\" draws no child of \"lone\", so its direction moves nothing",
                            "15:13 error Unknown element \"nothing\"",
                            "16:28 error Unknown direction \"sideways\"; write right, left, down or up",
                            "18:1 error Expected the container whose children it lays out, as `layout of api "
                            "direction right`, found \"}\"",
                            "22:3 warning Only the layered layout flows a container its own way; this view's `tree` "
                            "flows every container the view's way",
                        }));
}

TEST(ContainerLayout, SaysWhenTheViewDoesNotDrawTheContainerOrAnythingInIt) {
  auto r = parse(std::string(kShop) + R"(
view scoped of shop {
  layout of shop direction right
}

view without {
  include lone
  layout of shop direction right
}

view empty {
  exclude shop.web shop.api
  layout of shop direction right
}
)");
  EXPECT_EQ(summary(r), (Ids{
                            "11:3 warning The view draws \"shop\"'s children, not \"shop\": its direction is the "
                            "view's, `layout layered direction right`",
                            "16:3 warning View \"without\" does not draw \"shop\", so its direction moves nothing",
                            "21:3 warning View \"empty\" draws no child of \"shop\", so its direction moves nothing",
                        }));
}

TEST(ContainerLayout, ALineCutShortDoesNotTakeTheNextOne) {
  auto r = parse(std::string(kShop) + R"(
view v {
  layout of shop direction
  pin shop.web above shop.api
  layout layered spacing 60
}

view s of shop {
  layout layered spacing 60
  layout of shop direction right
}
)");
  const View* v = r.model.views.find("v");
  ASSERT_TRUE(v);
  ASSERT_EQ(v->hints.size(), 1u);
  EXPECT_TRUE(std::holds_alternative<PinHint>(v->hints[0]));
  ASSERT_EQ(summary(r).size(), 2u) << testing::PrintToString(summary(r));
  EXPECT_EQ(summary(r)[0], "11:18 error Say which way after `direction`: right, left, down or up");
  // The view's own scope: the advice keeps the `layout` line the view has.
  EXPECT_EQ(summary(r)[1], "18:3 warning The view draws \"shop\"'s children, not \"shop\": its direction is the "
                           "view's, `direction right` in the view's `layout`");
}

TEST(ContainerLayout, FollowsARenameAndGoesWithItsContainer) {
  const std::string source = std::string(kShop) + "\nview v {\n  layout of shop direction right\n}\n";
  auto parsed = parse(source);
  auto renamed = test::ok(update_source(source, op::ChangeElementId{"shop", "store", {}, {}, std::nullopt}, &parsed));
  EXPECT_NE(renamed.source.find("layout of store direction right"), std::string::npos) << renamed.source;
  auto removed = test::ok(update_source(source, op::RemoveElement{"shop"}, &parsed));
  EXPECT_EQ(removed.source.find("layout of"), std::string::npos) << removed.source;
}

}  // namespace container_layout_test
