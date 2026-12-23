// The predefined styles every built-in theme gives the colour tags (`tag "blue"`), and how they
// sit over an item's kind.

#include <gtest/gtest.h>

#include <algorithm>
#include <string>

#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace tag_looks_test {

using namespace dd;

namespace {

    const std::vector<std::string> kColourTags { "grey", "red", "orange", "yellow", "green", "teal",
        "blue", "purple", "pink" };

    std::vector<std::string> tags_of(const std::vector<TagLook>& looks)
    {
        std::vector<std::string> out;
        for (const auto& l : looks) {
            out.push_back(l.tag);
        }
        return out;
    }

} // namespace

TEST(TagLooks, EveryBuiltInThemeOffersTheColourTagsForElementsAndLines)
{
    for (const auto& name : theme_names()) {
        SCOPED_TRACE(name);
        const auto looks = tag_looks(*find_theme(name));
        // `external` is coloured by every theme, but it says what an element is: not offered.
        EXPECT_EQ(tags_of(looks), kColourTags);
        for (const auto& look : looks) {
            EXPECT_TRUE(look.element.find("fill") && look.element.find("stroke")
                && look.element.find("fontColor"))
                << look.tag;
            EXPECT_TRUE(look.line.find("stroke") && look.line.find("fontColor")) << look.tag;
        }
    }
}

TEST(TagLooks, DarkThemesTakeDarkFills)
{
    auto fill = [](const char* theme, const char* tag) {
        const auto looks = tag_looks(*find_theme(theme));
        return *std::ranges::find(looks, std::string(tag), &TagLook::tag)->element.find("fill");
    };
    EXPECT_EQ(fill("default", "blue"), "#dbeafe");
    EXPECT_EQ(fill("ocean", "blue"), "#dbeafe");
    EXPECT_EQ(fill("dark", "blue"), "#1e3a8a");
    EXPECT_EQ(fill("terminal", "blue"), "#1e3a8a");
}

TEST(TagLooks, ADeclaredThemeAddsItsOwnAfterItsBases)
{
    auto parsed = test::parse_clean(R"(theme brand extends dark {
  style tag "critical" { fill "#ff0000" strokeWidth 3 }
  style relationship tag "critical" { stroke "#ff0000" }
  style tag "blue" { fill "#000080" }
}
theme brand
model { a = process "A" }
)");
    auto theme = resolve_theme("brand", parsed.model.themes);
    ASSERT_TRUE(theme);
    const auto looks = tag_looks(*theme);
    EXPECT_EQ(looks.back().tag, "critical");
    EXPECT_EQ(*looks.back().element.find("strokeWidth"), "3");
    EXPECT_EQ(*looks.back().line.find("stroke"), "#ff0000");
    // The theme's own rule for a colour tag keeps the tag in its place and changes its look.
    auto blue = std::ranges::find(looks, std::string("blue"), &TagLook::tag);
    EXPECT_EQ(*blue->element.find("fill"), "#000080");
    EXPECT_EQ(*blue->element.find("stroke"), "#60a5fa");
}

TEST(TagLooks, AColourTagColoursAnElementAndALine)
{
    auto parsed = test::parse_clean(R"(model {
  a = process "A" tag "blue"
  b = process "B"
  a -> b tag "red"
}
view v { include * }
)");
    const std::string svg = test::render(parsed.model, "v");
    const std::string a = test::item_svg(svg, "dd-node", "a");
    EXPECT_NE(a.find("fill=\"#dbeafe\""), std::string::npos) << a;
    EXPECT_NE(a.find("stroke=\"#2563eb\""), std::string::npos) << a;
    EXPECT_NE(a.find("fill=\"#1e3a8a\""), std::string::npos) << a; // its label
    EXPECT_EQ(test::item_svg(svg, "dd-node", "b").find("#dbeafe"), std::string::npos);
    const std::string line = test::item_svg(svg, "dd-edge", "a-&gt;b");
    EXPECT_NE(line.find("stroke=\"#dc2626\""), std::string::npos) << line;
}

TEST(TagLooks, AColourTagGoesOverALibraryKindsOwnColoursAndUnderTheDocumentsBlocks)
{
    auto parsed = test::parse_clean(R"(use "cmmn@^1"
style tag "green" { stroke "#000000" }
model {
  s = cmmn:stage "S" tag "blue"
  t = cmmn:stage "T"
  u = cmmn:stage "U" tag "green"
}
view v { include * }
)");
    const std::string svg = test::render_with_libraries(parsed.model, "v");
    const std::string s = test::item_svg(svg, "dd-node", "s");
    EXPECT_NE(s.find("fill=\"#dbeafe\""), std::string::npos) << s;
    EXPECT_NE(s.find("stroke=\"#2563eb\""), std::string::npos) << s;
    const std::string t = test::item_svg(svg, "dd-node", "t");
    EXPECT_NE(t.find("fill=\"#ffffff\""), std::string::npos) << t;
    EXPECT_EQ(t.find("#dbeafe"), std::string::npos) << t;
    // The document's block wins the key it sets; the theme's tag keeps the others.
    const std::string u = test::item_svg(svg, "dd-node", "u");
    EXPECT_NE(u.find("stroke=\"#000000\""), std::string::npos) << u;
    EXPECT_NE(u.find("fill=\"#dcfce7\""), std::string::npos) << u;
}

// A colour tag's text colour is for text on its fill: a person's name, drawn on the canvas under
// the figure, keeps the theme's labelText, unless the document's own block sets one.
TEST(TagLooks, ALabelOnTheCanvasKeepsTheThemesLabelColour)
{
    auto parsed = test::parse_clean(R"(style tag "red" { fontColor "#00aa00" }
model {
  u = person "User" tag "blue"
  w = person "Who" tag "red"
}
view v { include * }
)");
    const std::string svg = test::render(parsed.model, "v");
    const std::string u = test::item_svg(svg, "dd-node", "u");
    EXPECT_NE(u.find("fill=\"#dbeafe\""), std::string::npos) << u; // the figure takes the fill
    EXPECT_NE(u.find("fill=\"#1f2937\">User<"), std::string::npos) << u;
    const std::string w = test::item_svg(svg, "dd-node", "w");
    EXPECT_NE(w.find("fill=\"#00aa00\">Who<"), std::string::npos) << w;
}

// A predefined style takes the tag step: over the document's `*` and kind blocks, for elements
// and lines, and under a block that names the item.
TEST(TagLooks, APredefinedStyleGoesOverTheDocumentsGeneralBlocks)
{
    auto parsed = test::parse_clean(R"(style * { fill "#111111" }
style process { stroke "#222222" }
style relationship { stroke "#333333" }
style b { fill "#444444" }
model {
  a = process "A" tag "blue"
  b = process "B" tag "blue"
  a -> b tag "red"
}
view v { include * }
)");
    const std::string svg = test::render(parsed.model, "v");
    const std::string a = test::item_svg(svg, "dd-node", "a");
    EXPECT_NE(a.find("fill=\"#dbeafe\""), std::string::npos) << a;
    EXPECT_NE(a.find("stroke=\"#2563eb\""), std::string::npos) << a;
    const std::string b = test::item_svg(svg, "dd-node", "b");
    EXPECT_NE(b.find("fill=\"#444444\""), std::string::npos) << b;
    const std::string line = test::item_svg(svg, "dd-edge", "a-&gt;b");
    EXPECT_NE(line.find("stroke=\"#dc2626\""), std::string::npos) << line;
}

// Every theme tag rule but `external`'s takes the tag step, in the theme's own order: over the
// document's `*` and kind blocks, under its tag and kind-and-tag blocks. `external` stays in the
// theme's layer, under every block of the document.
TEST(TagLooks, AThemesTagRulesKeepTheirOrderUnderTheDocumentsTagBlocks)
{
    auto parsed = test::parse_clean(R"(theme brand extends default {
  style process tag "blue" { fill "#ff0000" }
  style tag "pci" { fill "#00ff00" }
  style process tag "pci" { fill "#0000ff" }
  style process tag "loud" { fill "#111111" }
  style process tag "hot" { fill "#222222" }
}
theme brand
style system { fill "#00ff00" }
style process { fill "#ff00ff" }
style tag "blue" { stroke "#123456" }
style tag "hot" { fill "#333333" }
style component tag "blue" { fill "#abcdef" }
model {
  s = system "S" tag "external"
  p = process "P" tag "blue"
  q = process "Q" tag "pci"
  r = process "R" tag "loud"
  h = process "H" tag "hot"
  c = component "C" tag "blue"
}
view v { include * }
)");
    const std::string svg = test::render(parsed.model, "v");
    auto has_fill = [&](const std::string& id, const std::string& fill) {
        const std::string item = test::item_svg(svg, "dd-node", id);
        EXPECT_NE(item.find("fill=\"" + fill + "\""), std::string::npos) << id << ": " << item;
    };
    has_fill("s", "#00ff00"); // the document's kind block over external's grey
    has_fill("p", "#ff0000"); // the theme's kind-and-tag rule over its own tag rule
    EXPECT_NE(test::item_svg(svg, "dd-node", "p").find("stroke=\"#123456\""), std::string::npos);
    has_fill("q", "#0000ff");
    has_fill("r", "#111111"); // with no kind-less rule for its tag, as high
    has_fill("h", "#333333"); // the document's tag block over the theme's kind-and-tag rule
    has_fill("c", "#abcdef");
}

// A label on the canvas takes the text colour the document gives the element without the
// predefined style (here its `*` block's), not the style's colour for text on its fill.
TEST(TagLooks, ACanvasLabelTakesTheDocumentsTextColourUnderAPredefinedStyle)
{
    auto parsed = test::parse_clean(R"(style * { fontColor "#ff00ff" }
model {
  u = person "User" tag "blue"
  a = process "A" tag "blue"
}
view v { include * }
)");
    const std::string svg = test::render(parsed.model, "v");
    const std::string u = test::item_svg(svg, "dd-node", "u");
    EXPECT_NE(u.find("fill=\"#ff00ff\">User<"), std::string::npos) << u;
    // Text on the fill is the style's: it wins over the `*` block.
    const std::string a = test::item_svg(svg, "dd-node", "a");
    EXPECT_NE(a.find("fill=\"#1e3a8a\""), std::string::npos) << a;
}

// An instance of an element with a colour tag is drawn in that colour, as the element is.
TEST(TagLooks, AnInstanceTakesThePredefinedStyleOfWhatItIsAnInstanceOf)
{
    auto parsed = test::parse_clean(R"(use "c4@^1"
model {
  shop = system "Shop" {
    api = container "API" tag "blue"
  }
  n = c4:node "Host" {
    a = c4:instance of shop.api
  }
}
view v { include c4:instance }
)");
    const std::string a
        = test::item_svg(test::render_with_libraries(parsed.model, "v"), "dd-node", "n.a");
    EXPECT_NE(a.find("fill=\"#dbeafe\""), std::string::npos) << a;
}

// Lines take the same order: the theme's kind-and-tag rule over the document's kind block, the
// document's tag block over it.
TEST(TagLooks, ALinesThemeTagRulesKeepTheirOrderUnderTheDocumentsTagBlocks)
{
    auto parsed = test::parse_clean(R"(theme brand extends default {
  style relationship async tag "hot" { stroke "#ff0000" }
  style relationship async tag "cold" { stroke "#0000ff" }
}
theme brand
style relationship async { stroke "#00ff00" }
style relationship tag "cold" { stroke "#123456" }
model {
  a = process "A"
  b = process "B"
  c = process "C"
  a ->> b tag "hot"
  b ->> c tag "cold"
}
view v { include * }
)");
    const std::string svg = test::render(parsed.model, "v");
    const std::string hot = test::item_svg(svg, "dd-edge", "a-&gt;b");
    EXPECT_NE(hot.find("stroke=\"#ff0000\""), std::string::npos) << hot;
    const std::string cold = test::item_svg(svg, "dd-edge", "b-&gt;c");
    EXPECT_NE(cold.find("stroke=\"#123456\""), std::string::npos) << cold;
}

} // namespace tag_looks_test
