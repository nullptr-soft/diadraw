// A port's name: outside its owner by default, inside it with `labelAt inside`.

#include <gtest/gtest.h>

#include <string>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace port_name_test {

using namespace dd;

namespace {

    /// The SVG of a fixed view of a box at 100, 100 with a port named "HTTP" on `side`, styled
    /// with `look`.
    std::string drawn(const std::string& side, const std::string& look = "")
    {
        const Model m = test::parse_clean(
            "model {\n  a = component \"A\" {\n    http = port \"HTTP\"\n  }\n}\n\nview v {\n"
            "  include *\n  layout fixed\n  pin a at 100, 100 size 200, 100\n}\n\nstyle a.http { "
            "side "
            + side + " " + look + " }\n")
                            .model;
        return test::render(m, "v");
    }

    /// The x and the anchor of the `<text>` that draws `name`.
    std::string text_of(const std::string& svg, const std::string& name)
    {
        const auto end = svg.find(">" + name + "</text>");
        if (end == std::string::npos) {
            return "";
        }
        const auto start = svg.rfind("<text", end);
        return svg.substr(start, end - start);
    }

    double attribute(const std::string& tag, const std::string& name)
    {
        const auto at = tag.find(" " + name + "=\"");
        return at == std::string::npos ? -1 : std::stod(tag.substr(at + name.size() + 3));
    }

} // namespace

TEST(PortName, IsOutsideItsOwnerByDefault)
{
    for (const std::string look : { "", "labelAt outside" }) {
        const std::string west = text_of(drawn("west", look), "HTTP");
        ASSERT_FALSE(west.empty());
        EXPECT_LT(attribute(west, "x"), 100) << look; // left of the box
        const std::string east = text_of(drawn("east", look), "HTTP");
        EXPECT_GT(attribute(east, "x"), 300) << look;
    }
}

TEST(PortName, GoesInsideItsOwnerWithLabelAtInside)
{
    const std::string west = text_of(drawn("west", "labelAt inside"), "HTTP");
    ASSERT_FALSE(west.empty());
    EXPECT_GT(attribute(west, "x"), 100);
    EXPECT_TRUE(test::contains(west, "text-anchor=\"start\""));
    const std::string east = text_of(drawn("east", "labelAt inside"), "HTTP");
    EXPECT_LT(attribute(east, "x"), 300);
    EXPECT_TRUE(test::contains(east, "text-anchor=\"end\""));
    // Under a port on the top, over one on the bottom, centred on it.
    const std::string north = text_of(drawn("north", "labelAt inside"), "HTTP");
    EXPECT_GT(attribute(north, "y"), 100);
    EXPECT_TRUE(test::contains(north, "text-anchor=\"middle\""));
    const std::string south = text_of(drawn("south", "labelAt inside"), "HTTP");
    EXPECT_LT(attribute(south, "y"), 200);
    EXPECT_GT(attribute(south, "y"), 150);
}

TEST(PortName, InsideTakesTheOwnersTextColour)
{
    const std::string inside = text_of(
        drawn("west", "labelAt inside }\nstyle a { fill \"#000000\" fontColor \"#ffffff\""),
        "HTTP");
    EXPECT_TRUE(test::contains(inside, "fill=\"#ffffff\"")) << inside;
}

} // namespace port_name_test
