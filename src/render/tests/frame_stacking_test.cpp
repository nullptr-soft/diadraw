// A frame pinned on a node that comes before it and is round it: the node goes under the frame
// instead of hiding it from the front layer, whether the frame's body is filled or not.

#include <gtest/gtest.h>

#include <string>

#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace frame_stacking_test {

using namespace dd;

namespace {

    /// `zone` round `sd`, a frame with `look`, and `beside` clear of both; `order` lists them.
    std::string stacked(const std::string& order, const std::string& look)
    {
        const auto r = test::parse_clean("model {\n" + order
            + "}\n\nview v {\n  include *\n  layout fixed\n"
            + "  pin zone at 0, 0 size 400, 300\n  pin sd at 20, 40 size 300, 200\n"
            + "  pin beside at 500, 0 size 100, 60\n}\n\nstyle sd { shape frame" + look + " }\n");
        return test::render(r.model, "v");
    }

    std::size_t at(const std::string& svg, const std::string& id)
    {
        const auto i = svg.find("data-id=\"" + id + "\"");
        EXPECT_NE(i, std::string::npos) << id << "\n" << svg;
        return i;
    }

} // namespace

TEST(FrameStacking, ANodeRoundALaterFrameGoesUnderIt)
{
    const std::string order
        = "  zone = process \"Zone\"\n  beside = process \"Beside\"\n  sd = process \"sd\"\n";
    for (const std::string look : { "", " bodyFill \"#eeeeee\"" }) {
        const std::string svg = stacked(order, look);
        EXPECT_LT(at(svg, "zone"), at(svg, "sd")) << look;
        // A node that holds no frame stays in front.
        EXPECT_LT(at(svg, "sd"), at(svg, "beside")) << look;
    }
}

TEST(FrameStacking, ANodeRoundAnEarlierFrameStaysInFront)
{
    const std::string order
        = "  sd = process \"sd\"\n  zone = process \"Zone\"\n  beside = process \"Beside\"\n";
    const std::string svg = stacked(order, "");
    EXPECT_LT(at(svg, "sd"), at(svg, "zone"));
}

} // namespace frame_stacking_test
