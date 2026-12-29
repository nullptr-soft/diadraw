// The web's named colours and reading hex (base/color.hpp).

#include <gtest/gtest.h>

#include "diadraw/base/color.hpp"

namespace color_test {

using namespace dd;

TEST(Colors, ListsTheWebsNamedColoursInOrder)
{
    const auto names = named_colors();
    ASSERT_EQ(names.size(), 148u);
    EXPECT_EQ(names.front().name, "aliceblue");
    EXPECT_EQ(names.back().name, "yellowgreen");
}

TEST(Colors, ReadsANameInAnyCase)
{
    EXPECT_EQ(named_color("aliceblue"), 0xf0f8ffU);
    EXPECT_EQ(named_color("ForestGreen"), 0x228b22U);
    EXPECT_EQ(named_color("REBECCAPURPLE"), 0x663399U);
    EXPECT_EQ(named_color("lightgoldenrodyellow"), 0xfafad2U);
    EXPECT_EQ(named_color("grey"), named_color("gray"));
    EXPECT_FALSE(named_color("forrestgreen"));
    EXPECT_FALSE(named_color("transparent"));
    EXPECT_FALSE(named_color(""));
    EXPECT_FALSE(named_color("lightgoldenrodyellowish"));
}

TEST(Colors, ReadsHexAndNames)
{
    EXPECT_EQ(color_rgb("#dae8fc"), 0xdae8fcU);
    EXPECT_EQ(color_rgb(" #DAE8FC "), 0xdae8fcU);
    EXPECT_EQ(color_rgb("#abc"), 0xaabbccU);
    EXPECT_EQ(color_rgb("#abcd"), 0xaabbccU);
    EXPECT_EQ(color_rgb("#dae8fc80"), 0xdae8fcU);
    EXPECT_EQ(color_rgb("navy"), 0x000080U);
    EXPECT_FALSE(color_rgb("#12345"));
    EXPECT_FALSE(color_rgb("#ggg"));
    EXPECT_FALSE(color_rgb("dae8fc"));
    EXPECT_FALSE(color_rgb("none"));
    EXPECT_FALSE(color_rgb("rgb(1,2,3)"));
    EXPECT_FALSE(color_rgb("#"));
    EXPECT_FALSE(color_rgb(""));
}

TEST(Colors, WritesANameAsADocumentDoes)
{
    EXPECT_EQ(written_color("#LightGray"), "lightgray");
    EXPECT_EQ(written_color("ForestGreen"), "forestgreen");
    EXPECT_EQ(written_color("#DAE8FC"), "#DAE8FC");
    EXPECT_EQ(written_color("#Business"), "#Business");
    EXPECT_EQ(written_color(""), "");
}

TEST(Colors, WritesHex)
{
    EXPECT_EQ(hex_color(0xf0f8ffU), "#f0f8ff");
    EXPECT_EQ(hex_color(0x000080U), "#000080");
    EXPECT_EQ(hex_color(0), "#000000");
}

TEST(Colors, APlainPaintNamesNothingToFetch)
{
    for (const char* paint : { "", "#dae8fc", "forestgreen", "none", "currentColor", "rgb(1, 2, 3)",
             "RGBA(1 2 3 / 50%)", "light-dark(#fff, rgb(0,0,0))", "hsl(calc(20 + 1), 5%, 5%)",
             "color-mix(in srgb, red 9%, var(--accent, blue))", "a word" }) {
        EXPECT_TRUE(is_plain_paint(paint)) << paint;
    }
    for (const char* paint :
        { "url(a)", "URL(a)", " url(#p)", "url(", "red url(a)", "light-dark(red, url(a))",
            "image-set(\"a\" 1x)", "src(\"a\")", "-x-image(a)", "xrgb(1)", "u\\72l(a)", "(a)" }) {
        EXPECT_FALSE(is_plain_paint(paint)) << paint;
    }
}

} // namespace color_test
