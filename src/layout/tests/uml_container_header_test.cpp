// A UML element that holds others keeps its children clear of the header it draws its keyword line
// and name in, by as much as of its sides and bottom, and is as wide as that header.

#include <algorithm>
#include <gtest/gtest.h>
#include <string>
#include <string_view>

#include "diadraw/base/text_metrics.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace uml_container_header_test {

using namespace dd;

namespace {

    constexpr double kPadding = kContainerPadding;
    constexpr double kDepth = 10; // the uml library's node, device and execution environment
    constexpr double kInset = 4; // text_block's, above the title
    constexpr double kIndent = 10 + kInset; // where a title starts, off a folder
    constexpr double kName = 13 * 1.25; // a line of the name, in the default theme
    constexpr double kKeyword = 11 * 1.25; // a keyword line

    Model parsed(const std::string& model, const std::string& view_lines = "",
        const std::string& styles = "")
    {
        return dd::test::parse_clean("import \"uml\"\n\nmodel {\n" + model + "}\n" + styles
            + "\nview default {\n  include *\n" + view_lines + "}\n")
            .model;
    }

    Geometry lay_out(const std::string& model, const std::string& view_lines = "",
        const std::string& styles = "")
    {
        return dd::test::layout_with_libraries(parsed(model, view_lines, styles), "default");
    }

    /// A model of one `kind` named `name` that holds one class.
    std::string holding_a_class(std::string_view kind, std::string_view name)
    {
        return "  outer = " + std::string(kind) + " \"" + std::string(name)
            + "\" {\n    inner = uml:class \"Inner\"\n  }\n";
    }

    struct Gaps {
        double top = 0, left = 0, bottom = 0, right = 0;
    };

    /// How far `inner` is from each side of `outer`.
    Gaps gaps(const Geometry& g, const std::string& outer = "outer",
        const std::string& inner = "outer.inner")
    {
        const Box* o = g.nodes.find(outer);
        const Box* i = g.nodes.find(inner);
        if (!o || !i) {
            ADD_FAILURE() << "no box for " << outer << " or " << inner;
            return { };
        }
        return { i->y - o->y, i->x - o->x, o->y + o->height - (i->y + i->height),
            o->x + o->width - (i->x + i->width) };
    }

    double width_of(const Geometry& g, const std::string& id)
    {
        const Box* b = g.nodes.find(id);
        if (!b) {
            ADD_FAILURE() << "no box for " << id;
            return 0;
        }
        return b->width;
    }

    double name_width(const std::string& name) { return text_width(name, 13, Face::InterSemiBold); }

} // namespace

TEST(UmlContainerHeader, KeepsAChildAsFarBelowTheTitleAsOffTheFace)
{
    // A device's «device» and its name, on its face under its depth: the child keeps as far below
    // them as off the face's sides and bottom, which leaves the depth on the right.
    const Gaps device = gaps(lay_out(holding_a_class("uml:device", "Phone")));
    EXPECT_DOUBLE_EQ(device.left, kPadding);
    EXPECT_DOUBLE_EQ(device.bottom, kPadding);
    EXPECT_DOUBLE_EQ(device.right, kPadding + kDepth);
    EXPECT_DOUBLE_EQ(device.top, kDepth + kInset + kKeyword + kName + kPadding);
    // A node has no keyword line.
    const Gaps node = gaps(lay_out(holding_a_class("uml:node", "Server")));
    EXPECT_DOUBLE_EQ(node.top, kDepth + kInset + kName + kPadding);
    // Nor a title in a small font, which starts at the top of the face as well.
    const Gaps small = gaps(
        lay_out(holding_a_class("uml:node", "Server"), "", "style outer {\n  fontSize 8\n}\n"));
    EXPECT_DOUBLE_EQ(small.top, kDepth + kInset + 8 * 1.25 + kPadding);
    // An artifact has no depth.
    const Gaps artifact = gaps(lay_out(holding_a_class("uml:artifact", "app.jar")));
    EXPECT_DOUBLE_EQ(artifact.top, kInset + kKeyword + kName + kPadding);
    EXPECT_DOUBLE_EQ(artifact.right, kPadding);
}

TEST(UmlContainerHeader, PutsTheDepthWhereTheDirectionTurnsIt)
{
    // Turned north, a node's depth is at its bottom left, and its size sets how deep it is.
    const Gaps node = gaps(lay_out(holding_a_class("uml:node", "Server"), "",
        "style outer {\n  direction north\n  size 16\n}\n"));
    EXPECT_DOUBLE_EQ(node.top, kInset + kName + kPadding);
    EXPECT_DOUBLE_EQ(node.bottom, kPadding + 16);
    EXPECT_DOUBLE_EQ(node.left, kPadding + 16);
    EXPECT_DOUBLE_EQ(node.right, kPadding);
}

TEST(UmlContainerHeader, KeepsAChildAsFarUnderAStatesLineAsOffItsSides)
{
    // The line under a state's name is 8 below it (text_block's insets), at least 24 down.
    const Gaps state = gaps(lay_out(holding_a_class("uml:state", "Playing")));
    EXPECT_DOUBLE_EQ(state.left, kPadding);
    EXPECT_DOUBLE_EQ(state.top, kName + 2 * kInset + kPadding);
    const Gaps small = gaps(
        lay_out(holding_a_class("uml:state", "Playing"), "", "style outer {\n  fontSize 8\n}\n"));
    EXPECT_DOUBLE_EQ(small.top, 24 + kPadding);
}

TEST(UmlContainerHeader, IsAsWideAsItsName)
{
    // The name is far wider than the class it holds: the node grows to hold it beside its depth.
    const std::string name = "A very long execution environment name";
    const Geometry g = lay_out(holding_a_class("uml:executionenvironment", name));
    EXPECT_GE(width_of(g, "outer"), name_width(name) + 2 * kIndent + kDepth);
    // Its child keeps its place under the name.
    EXPECT_DOUBLE_EQ(gaps(g).left, kPadding);
}

TEST(UmlContainerHeader, LeavesRoomForAComponentsIcon)
{
    const std::string name = "A very long component name";
    const Geometry g = lay_out(holding_a_class("uml:component", name));
    // The name from its indent, then the icon with its inset on each side.
    EXPECT_GE(width_of(g, "outer"), name_width(name) + kIndent + 16 + 2 * 6);
}

TEST(UmlContainerHeader, IsAsWideAsTheClassifiersLeftWithoutTheKindsText)
{
    // `kindText false` drops «device», not the classifiers on the same line.
    const std::string classifier = "a very very long classifier that is wide";
    const Geometry g = lay_out("  outer = uml:device \"D\" classifier \"" + classifier
            + "\" {\n    inner = uml:class \"Inner\"\n  }\n",
        "", "style outer {\n  kindText false\n}\n");
    EXPECT_GE(width_of(g, "outer"), text_width("«" + classifier + "»", 11, Face::Inter));
}

TEST(UmlContainerHeader, StaysAsWideAsItsNameWhenAChildIsPinned)
{
    // Pinning one child moves it, and the container is fitted round them again: it stays as wide
    // as its name.
    const std::string name = "A very long execution environment name here";
    const std::string model = "  outer = uml:executionenvironment \"" + name + R"(" {
    a = uml:class "A"
    b = uml:class "B"
    c = uml:class "C"
  }
  outer.a -> outer.b
  outer.b -> outer.c
)";
    const Geometry pinned = lay_out(model, "  pin outer.c above outer.a\n");
    EXPECT_GE(width_of(pinned, "outer"), name_width(name) + 2 * kIndent + kDepth);
}

TEST(UmlContainerHeader, ReportsASizeTooNarrowForItsName)
{
    // Neither wide nor tall enough: the size is ignored, and said to be, though only its name
    // makes the container wider than it.
    const std::string name = "A very long execution environment name";
    const Geometry g
        = lay_out(holding_a_class("uml:executionenvironment", name), "  size outer 200, 40\n");
    EXPECT_GE(width_of(g, "outer"), name_width(name) + 2 * kIndent + kDepth);
    EXPECT_EQ(g.ignored_hints.size(), 1U);
}

TEST(UmlContainerHeader, KeepsAGroupsMembersClearOfItsTitle)
{
    // An element `in` a device is laid out in it as in a group: the device's depth and title keep
    // it as far off as a child.
    const std::string name = "A very long device name for grouping";
    const Geometry g
        = lay_out("  outer = uml:device \"" + name + "\"\n  a = uml:class \"A\" in outer\n");
    const Gaps group = gaps(g, "outer", "a");
    EXPECT_DOUBLE_EQ(group.top, kDepth + kInset + kKeyword + kName + kPadding);
    EXPECT_GE(group.right, kPadding + kDepth);
    EXPECT_GE(width_of(g, "outer"), name_width(name) + 2 * kIndent + kDepth);
}

TEST(UmlContainerHeader, PutsAModelsTriangleOnItsBodyAsFarInAsAComponentsIcon)
{
    // On its own and holding a class, a model's triangle is 6 below the top of the body under its
    // tab.
    const Model model = parsed(R"(  leaf = uml:model "Leaf"
  outer = uml:model "Parent" {
    inner = uml:class "Inner"
  }
)");
    const Geometry g = dd::test::layout_with_libraries(model, "default");
    const std::string svg = dd::test::render_with_libraries(model, "default");
    // uml_marks draws the triangle last, as a path from its apex.
    auto apex_y = [&](const std::string& id) {
        const std::string node = dd::test::item_svg(svg, "dd-node", id);
        const auto mark = node.rfind("<path d=\"M");
        if (mark == std::string::npos) {
            ADD_FAILURE() << "no triangle on " << id;
            return 0.0;
        }
        return std::stod(node.substr(node.find(',', mark) + 1));
    };
    const Box* leaf = g.nodes.find("leaf");
    ASSERT_NE(leaf, nullptr);
    // The default folder's 8 px tab; the SVG writes two decimals.
    EXPECT_NEAR(apex_y("leaf"), leaf->y + 8 + 6, 0.01);
    const Box* outer = g.nodes.find("outer");
    ASSERT_NE(outer, nullptr);
    // A container's tab fits its name.
    EXPECT_NEAR(apex_y("outer"), outer->y + std::max(kFolderTabMin, kName + 2 * kInset) + 6, 0.01);
}

} // namespace uml_container_header_test
