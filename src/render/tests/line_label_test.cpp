// A line's label: each line of a label written over several stands on its own, and an imported
// line's label is black, as draw.io draws it.

#include <gtest/gtest.h>

#include <string>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace line_label_test {

using namespace dd;

namespace {

    /// The SVG of a fixed view of two boxes and a line between them labelled `label` (as the DSL
    /// writes it), with `look` after the label.
    std::string drawn(const std::string& label, const std::string& look = "")
    {
        const Model m = test::parse_clean(
            "model {\n  a = process \"A\"\n  b = process \"B\"\n  a -> b \"" + label + "\"" + look
            + "\n}\n\nview v {\n  include *\n  layout fixed\n  pin a at 0, 0 size 80, 40\n"
              "  pin b at 0, 300 size 80, 40\n}\n")
                            .model;
        return test::render(m, "v");
    }

    /// How many times `needle` is in `haystack`.
    std::size_t count(const std::string& haystack, const std::string& needle)
    {
        std::size_t n = 0;
        for (auto at = haystack.find(needle); at != std::string::npos;
            at = haystack.find(needle, at + 1)) {
            ++n;
        }
        return n;
    }

} // namespace

TEST(LineLabel, DrawsEachLineOfALabelOnItsOwn)
{
    const std::string svg = drawn("this is\\na multi-line\\nlabel");
    EXPECT_TRUE(test::contains(svg, ">this is</text>"));
    EXPECT_TRUE(test::contains(svg, ">a multi-line</text>"));
    EXPECT_TRUE(test::contains(svg, ">label</text>"));
    EXPECT_EQ(count(svg, ">a multi-line</text>"), 1U);
    // One line is drawn as before: alone, in the middle of its box.
    EXPECT_TRUE(test::contains(drawn("writes"), ">writes</text>"));
}

TEST(LineLabel, DrawsAnImportedLinesLabelInBlack)
{
    const std::string svg
        = drawn("x", " style \"edgeStyle=orthogonalEdgeStyle\" prop \"drawio.id\" \"e\"");
    EXPECT_TRUE(test::contains(svg, "fill=\"#000000\">x</text>"));
}

TEST(LineLabel, DrawsALabelInItsFontFamilyOnABoxForItsColours)
{
    // An imported line's family falls back on draw.io's fonts.
    EXPECT_TRUE(
        test::contains(drawn("x", " style \"fontFamily=Courier New\" prop \"drawio.id\" \"e\""),
            "font-family=\"Courier New, Helvetica"));
    // An imported line's black label sits on draw.io's white, whatever the theme.
    const std::string svg
        = drawn("x", " style \"edgeStyle=orthogonalEdgeStyle\" prop \"drawio.id\" \"e\"");
    EXPECT_TRUE(test::contains(svg, "fill=\"#ffffff\" fill-opacity=\"0.85\"")) << svg;
}

} // namespace line_label_test
