// Library art in the display list: what items draw, and what is offered as a picture.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <string>

#include "diadraw/render/display_list.hpp"

namespace display_list_test {

using namespace dd::draw;

namespace {
    DisplayList list_of(const std::string& body)
    {
        auto list = display_list_from_svg(
            "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"100\" height=\"50\">" + body
            + "</svg>");
        EXPECT_TRUE(list);
        return list.value_or(DisplayList { });
    }

    std::ptrdiff_t count(const DisplayList& list, Item::Kind kind)
    {
        return std::count_if(list.items.begin(), list.items.end(),
            [&](const Item& item) { return item.kind == kind; });
    }
}

TEST(DisplayList, OffersArtBeyondItemsAsAPictureInItsPlace)
{
    const auto list = list_of("<g><svg x=\"5\" y=\"6\" width=\"20\" height=\"10\">"
                              "<text>H<tspan baseline-shift=\"sub\">2</tspan>O</text>"
                              "<svg width=\"4\" height=\"4\"><rect width=\"4\" height=\"4\" "
                              "fill=\"url(#g)\"/></svg></svg></g><rect width=\"3\" height=\"3\"/>");
    ASSERT_EQ(list.pictures.size(), 1U); // the art nested in it is part of it
    // As it was written: the text is still in order.
    EXPECT_NE(list.pictures[0].find("H<tspan baseline-shift=\"sub\">2</tspan>O"), std::string::npos)
        << list.pictures[0];
    const auto at = std::find_if(list.items.begin(), list.items.end(),
        [](const Item& item) { return item.kind == Item::Picture; });
    ASSERT_NE(at, list.items.end());
    EXPECT_EQ(at->rect[0], 3); // two units of room around the art
    EXPECT_EQ(at->rect[2], 24);
    // Without the items it replaces, every Save still has its Restore.
    int open = 0;
    std::size_t skip = 0;
    for (const Item& item : list.items) {
        if (skip > 0) {
            --skip;
            continue;
        }
        open += item.kind == Item::Save ? 1 : item.kind == Item::Restore ? -1 : 0;
        ASSERT_GE(open, 0);
        skip = item.kind == Item::Picture ? item.replaces : 0;
    }
    EXPECT_EQ(open, 0);
    EXPECT_EQ(
        count(list, Item::Path), 2); // the art's own, for a host without pictures, and the last
}

TEST(DisplayList, DrawsPlainArtWithItems)
{
    const auto list
        = list_of("<svg width=\"9\" height=\"9\"><defs><linearGradient id=\"unused\"/>"
                  "</defs><switch><path d=\"M0 0L9 9\" opacity=\"0.5\"/></switch></svg>");
    EXPECT_TRUE(list.pictures.empty());
    EXPECT_EQ(count(list, Item::Picture), 0);
}

TEST(DisplayList, ClipsArtUnlessItsOverflowIsVisible)
{
    const std::string rest = " width=\"9\" height=\"9\"><rect width=\"99\" height=\"9\"/></svg>";
    EXPECT_EQ(count(list_of("<svg" + rest), Item::Clip), 1);
    EXPECT_EQ(count(list_of("<svg overflow=\"visible\"" + rest), Item::Clip), 0);
}

TEST(DisplayList, KeepsOnePictureForAMarkerHoweverOftenItIsDrawn)
{
    std::string art
        = "<svg width=\"9\" height=\"9\"><defs><marker id=\"m\"><svg width=\"3\" "
          "height=\"3\"><rect filter=\"url(#f)\" width=\"3\" height=\"3\"/></svg></marker>"
          "</defs>";
    for (int i = 0; i < 200; ++i) {
        art += "<path d=\"M0 0L9 9\" marker-end=\"url(#m)\"/>";
    }
    EXPECT_EQ(list_of(art + "</svg>").pictures.size(), 1U);
}

} // namespace display_list_test
