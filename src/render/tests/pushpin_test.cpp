// The push pin (base shape `pushpin`): a flat head on a needle in a small box, its name below it.

#include <gtest/gtest.h>

#include <string>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace pushpin_test {

using namespace dd;

namespace {

    Model pin_named(const std::string& name, const std::string& look = "")
    {
        return dd::test::parse_clean("model {\n  p = container \"" + name
            + "\"\n}\nstyle p {\n  shape pushpin\n" + look + "}\nview v {\n  include *\n}\n")
            .model;
    }

    Box box_of(const Model& model)
    {
        const Geometry g = dd::test::layout_with_libraries(model, "v");
        const Box* box = g.nodes.find("p");
        if (!box) {
            ADD_FAILURE() << "no box for the pin";
            return { };
        }
        return *box;
    }

    std::string svg_of(const Model& model)
    {
        return dd::test::item_svg(dd::test::render_with_libraries(model, "v"), "dd-node", "p");
    }

    /// The y of the first text in `svg`.
    double text_y(const std::string& svg)
    {
        const auto text = svg.find("<text");
        const auto at = text == std::string::npos ? text : svg.find(" y=\"", text);
        if (at == std::string::npos) {
            ADD_FAILURE() << "no text in " << svg;
            return 0;
        }
        return std::stod(svg.substr(at + 4));
    }

} // namespace

TEST(Pushpin, IsABaseShapeWithAHeadANeedleAndAClickableBox)
{
    EXPECT_TRUE(is_base_shape("pushpin"));
    const std::string svg = shape_svg("pushpin", Box { 0, 0, 10, 25 }, "fill=\"#dd0000\"");
    EXPECT_NE(svg.find("<ellipse cx=\"5\" cy=\"5\" rx=\"5\" ry=\"5\" fill=\"#dd0000\"/>"),
        std::string::npos)
        << svg;
    EXPECT_NE(svg.find("d=\"M5,10 V25\""), std::string::npos) << svg;
    EXPECT_NE(svg.find("pointer-events=\"all\""), std::string::npos) << svg;
    // A box of no size draws no number that is none.
    EXPECT_EQ(
        shape_svg("pushpin", Box { 0, 0, 0, 0 }, "fill=\"none\"").find("nan"), std::string::npos);
}

TEST(Pushpin, IsSmallWhateverItsName)
{
    for (const char* name : { "", "A rather long pin name here" }) {
        const Box box = box_of(pin_named(name));
        EXPECT_EQ(box.width, 16) << name;
        EXPECT_EQ(box.height, 40) << name;
    }
}

TEST(Pushpin, WritesItsNameBelowUnlessItsStyleSaysOtherwise)
{
    const Model below = pin_named("Here");
    const Box box = box_of(below);
    EXPECT_GT(text_y(svg_of(below)), box.y + box.height);

    const Model over = pin_named("Here", "  verticalLabelPosition middle\n");
    const Box over_box = box_of(over);
    EXPECT_LT(text_y(svg_of(over)), over_box.y + over_box.height);
}

} // namespace pushpin_test
