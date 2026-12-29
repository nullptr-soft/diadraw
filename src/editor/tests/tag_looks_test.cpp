// The inspector's predefined styles: the swatches a view's theme offers and the tag a click gives.

#include <gtest/gtest.h>

#include <string>

#include "diadraw/editor/editor.hpp"
#include "helpers.hpp"

namespace editor_tag_looks_test {

using namespace dd;
using namespace dd::editor;

namespace {

    constexpr const char* kSource = R"(model {
  a = process "A" tag "legacy"
  b = process "B" tag "red"
  a -> b
}

view v {
  include *
}

view night {
  theme dark
  include *
}
)";

    const StyleSwatch* swatch(const std::vector<StyleSwatch>& swatches, const std::string& tag)
    {
        for (const auto& s : swatches) {
            if (s.tag == tag) {
                return &s;
            }
        }
        return nullptr;
    }

} // namespace

TEST(StyleSwatches, SwatchesComeFromTheViewsThemeAndSayWhatTheSelectionHas)
{
    Session session(kSource);
    const auto light = style_swatches(session.model(), { { "b" }, { } }, session.tag_looks("v"));
    ASSERT_NE(swatch(light, "blue"), nullptr);
    EXPECT_EQ(
        *swatch(light, "blue"), (StyleSwatch { "blue", "#dbeafe", "#2563eb", "#1e3a8a", false }));
    EXPECT_TRUE(swatch(light, "red")->on);
    const auto dark
        = style_swatches(session.model(), { { "a", "b" }, { } }, session.tag_looks("night"));
    EXPECT_EQ(swatch(dark, "blue")->fill, "#1e3a8a");
    EXPECT_FALSE(swatch(dark, "red")->on); // `a` has not got it
    EXPECT_TRUE(session.tag_looks("nowhere").empty());
}

TEST(StyleSwatches, AClickSwapsTheColourTagAndKeepsTheOthers)
{
    Session session(kSource);
    auto added = test::ok(session.set_tag_look("v", { { "a", "b" }, { "a->b" } }, "blue"));
    ASSERT_TRUE(added);
    EXPECT_EQ(session.source(), R"(model {
  a = process "A" tag "legacy" tag "blue"
  b = process "B" tag "blue"
  a -> b tag "blue"
}

view v {
  include *
}

view night {
  theme dark
  include *
}
)");
    // Again on what has it: taken off.
    ASSERT_TRUE(test::ok(session.set_tag_look("v", { { "b" }, { "a->b" } }, "blue")));
    EXPECT_TRUE(test::contains(session.source(), "  b = process \"B\"\n  a -> b\n"));
    EXPECT_TRUE(test::contains(session.source(), "tag \"legacy\" tag \"blue\""));
    // Nothing to change.
    EXPECT_FALSE(test::ok(session.set_tag_look("v", { }, "blue")));
}

TEST(StyleSwatches, AClickKeepsATagThatSaysWhatTheItemIsAndALookThatSetsOtherKeys)
{
    Session session(R"(theme brand extends default {
  style tag "legacy" { dashed true }
  style tag "critical" { fill "#fee2e2" strokeWidth 3 }
  style relationship tag "late" { stroke "#ff0000" }
}
theme brand
model {
  pay = system "Payments" tag "external" tag "legacy" tag "critical"
  shop = system "Shop"
  shop -> pay
}
view v { include * }
)");
    const auto looks = session.tag_looks("v");
    const auto swatches = style_swatches(session.model(), { { "pay" }, { } }, looks);
    EXPECT_EQ(swatch(swatches, "external"), nullptr); // coloured by the theme, not a look to pick
    ASSERT_NE(swatch(swatches, "legacy"), nullptr);
    EXPECT_EQ(swatch(swatches, "late"), nullptr); // a look for lines only
    EXPECT_TRUE(swatch(swatches, "critical")->on);
    const auto line = style_swatches(session.model(), { { }, { "shop->pay" } }, looks);
    EXPECT_NE(swatch(line, "late"), nullptr);
    EXPECT_EQ(swatch(line, "legacy"), nullptr); // a look for elements only
    // `critical` says more than a colour (a wide outline): a click never takes it off, and as it
    // sets the fill too, which would hide blue's, the click says so.
    const auto refused = session.set_tag_look("v", { { "pay" }, { } }, "blue");
    ASSERT_FALSE(refused.ok());
    EXPECT_TRUE(test::contains(refused.error().message, "\"critical\"")) << refused.error().message;
    // Without it, blue goes on, beside `external` and `legacy`, which only dashes the box.
    Session plain(R"(theme brand extends default {
  style tag "legacy" { dashed true }
}
theme brand
model {
  pay = system "Payments" tag "external" tag "legacy" tag "red"
}
view v { include * }
)");
    ASSERT_TRUE(test::ok(plain.set_tag_look("v", { { "pay" }, { } }, "blue")));
    EXPECT_TRUE(test::contains(
        plain.source(), R"(pay = system "Payments" tag "external" tag "legacy" tag "blue")"))
        << plain.source();
}

TEST(StyleSwatches, AnItemThatKeepsADrawioLookOffersNone)
{
    Session session(R"(theme drawio
model {
  a = process "A" tag "blue rect" prop "drawio.id" "2"
}
style tag "blue rect" { fill "#dae8fc" }
view v { include * }
style a { fill "#dae8fc" }
)");
    EXPECT_TRUE(style_swatches(session.model(), { { "a" }, { } }, session.tag_looks("v")).empty());
    EXPECT_FALSE(session.set_tag_look("v", { { "a" }, { } }, "blue").ok());
}

// What the draw.io importer writes most: no inline style, a tag block for the look.
TEST(StyleSwatches, AnImportDrawnByItsTagBlockOffersNone)
{
    Session session(R"(theme drawio
model {
  a = process "A" tag "blue ellipse" prop "drawio.id" "2"
  b = process "B" prop "drawio.id" "3"
}
style tag "blue ellipse" { fill "#dae8fc" }
view v { include * }
)");
    EXPECT_TRUE(style_swatches(session.model(), { { "a" }, { } }, session.tag_looks("v")).empty());
    // An imported item with no look of its own is the theme's to draw.
    EXPECT_FALSE(style_swatches(session.model(), { { "b" }, { } }, session.tag_looks("v")).empty());
}

// The swatches and the click judge a selection the same way: an import in it is left as it is.
TEST(StyleSwatches, AMixedSelectionTagsOnlyWhatTheThemeDraws)
{
    Session session(R"(theme drawio
model {
  a = process "A" tag "blue"
  i = process "I" tag "box" prop "drawio.id" "2"
}
view v { include * }
style tag "box" { fill "#dae8fc" }
)");
    const auto swatches
        = style_swatches(session.model(), { { "a", "i" }, { } }, session.tag_looks("v"));
    EXPECT_TRUE(swatch(swatches, "blue")->on);
    ASSERT_TRUE(test::ok(session.set_tag_look("v", { { "a", "i" }, { } }, "blue")));
    EXPECT_TRUE(test::contains(session.source(), "a = process \"A\"\n")) << session.source();
    EXPECT_TRUE(test::contains(session.source(), "\"I\" tag \"box\" prop")) << session.source();
}

TEST(StyleSwatches, ATagTheThemeDoesNotStyleOrAnItemNotThereIsRefused)
{
    Session session(kSource);
    EXPECT_FALSE(session.set_tag_look("v", { { "a" }, { } }, "legacy").ok());
    EXPECT_FALSE(session.set_tag_look("v", { { "nope" }, { } }, "blue").ok());
    // A look for lines only does nothing to an element.
    Session lines(R"(theme brand extends default {
  style relationship tag "late" { stroke "#ff0000" }
}
theme brand
model {
  a = process "A"
}
view v { include * }
)");
    EXPECT_FALSE(lines.set_tag_look("v", { { "a" }, { } }, "late").ok());
}

} // namespace editor_tag_looks_test
