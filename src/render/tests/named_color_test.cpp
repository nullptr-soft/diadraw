// The PDF writer's display list reads every web colour name, not only a few (base/color.hpp).

#include <gtest/gtest.h>

#include <optional>
#include <string>

#include "diadraw/render/display_list.hpp"

namespace named_color_test {

using namespace dd;

namespace {

    /// The fill the display list gives a rectangle filled with `color`.
    std::optional<draw::Rgb> fill_of(const std::string& color)
    {
        auto list = draw::display_list_from_svg(
            R"(<svg xmlns="http://www.w3.org/2000/svg" width="10" height="10" viewBox="0 0 10 10">)"
            R"(<rect width="10" height="10" fill=")"
            + color + R"("/></svg>)");
        if (!list) {
            return std::nullopt;
        }
        for (const auto& item : list->items) {
            if (item.kind == draw::Item::Path) {
                return item.paint.fill;
            }
        }
        return std::nullopt;
    }

} // namespace

TEST(NamedColors, ThePdfDrawsEveryWebColourName)
{
    auto aliceblue = fill_of("aliceblue");
    ASSERT_TRUE(aliceblue);
    EXPECT_DOUBLE_EQ(aliceblue->r, 240 / 255.0);
    EXPECT_DOUBLE_EQ(aliceblue->g, 248 / 255.0);
    EXPECT_DOUBLE_EQ(aliceblue->b, 1);
    auto forest = fill_of("ForestGreen");
    ASSERT_TRUE(forest);
    EXPECT_DOUBLE_EQ(forest->r, 34 / 255.0);
    EXPECT_DOUBLE_EQ(forest->g, 139 / 255.0);
    EXPECT_DOUBLE_EQ(forest->b, 34 / 255.0);
    auto hex = fill_of("#abc");
    ASSERT_TRUE(hex);
    EXPECT_DOUBLE_EQ(hex->b, 204 / 255.0);
    EXPECT_FALSE(fill_of("none"));
}

} // namespace named_color_test
