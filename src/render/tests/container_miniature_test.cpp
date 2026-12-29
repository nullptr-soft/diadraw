// A container drawn as a dashed boundary shows its own shape in miniature in its top right corner,
// as far in as a UML component's icon, so that a database that holds others still reads as one;
// it is as wide as its title and that miniature.

#include <gtest/gtest.h>

#include <string>
#include <string_view>

#include "diadraw/base/json.hpp"
#include "diadraw/base/text_metrics.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace container_miniature_test {

using namespace dd;

namespace {

    constexpr std::string_view kMiniature = "class=\"dd-miniature\"";

    Model parsed(const std::string& model, const std::string& styles = "",
        const std::string& imports = "", const std::string& view_lines = "")
    {
        return dd::test::parse_clean(imports + "model {\n" + model + "}\n" + styles
            + "\nview v {\n  include *\n" + view_lines + "}\n")
            .model;
    }

    double width_of(const Model& model, const std::string& id)
    {
        const Geometry g = dd::test::layout_with_libraries(model, "v");
        const Box* box = g.nodes.find(id);
        if (!box) {
            ADD_FAILURE() << "no box for " << id;
            return 0;
        }
        return box->width;
    }

    double title_width(const std::string& title)
    {
        return text_width(title, default_theme().small_font_size, Face::InterSemiBold);
    }

    /// The SVG of `id`'s node in the view, laid out and drawn with the built-in libraries.
    std::string node_svg(const Model& model, const std::string& id)
    {
        return dd::test::item_svg(dd::test::render_with_libraries(model, "v"), "dd-node", id);
    }

    /// The miniature in `node`, from its group to its end; empty without one.
    std::string miniature_of(const std::string& node)
    {
        const auto at = node.find(kMiniature);
        return at == std::string::npos ? std::string() : node.substr(at);
    }

} // namespace

TEST(ContainerMiniature, ShowsADatabasesCylinderInTheTopRightCorner)
{
    const Model model = parsed(R"(  db = database "Orders" {
    t = container "Table"
  }
)");
    const std::string node = node_svg(model, "db");
    const std::string mini = miniature_of(node);
    ASSERT_FALSE(mini.empty()) << node;
    const Geometry g = dd::test::layout_with_libraries(model, "v");
    const Box* box = g.nodes.find("db");
    ASSERT_NE(box, nullptr);
    // The cylinder's outline starts at its left side, a cap's depth down, 22 wide and 6 in from
    // the corner: M(right - 6 - 22),(top + 6 + its cap).
    const double x = box->x + box->width - 6 - 22;
    EXPECT_NE(mini.find("M" + coordinate_string(x) + ","), std::string::npos) << mini;
    // In the database's own colours, not the boundary's.
    EXPECT_NE(mini.find("fill=\"#3b82f6\""), std::string::npos) << mini;
}

TEST(ContainerMiniature, ShowsAStyleBlocksShape)
{
    const Model model = parsed(R"(  edge = container "Edge" {
    cdn = container "CDN"
  }
)",
        "style edge { shape hexagon }");
    const std::string mini = miniature_of(node_svg(model, "edge"));
    ASSERT_FALSE(mini.empty());
    EXPECT_NE(mini.find("<polygon"), std::string::npos) << mini;
}

TEST(ContainerMiniature, ShowsAClasssBoxWithItsNameCompartment)
{
    const Model model = parsed(R"(  outer = uml:class "Outer" {
    inner = uml:class "Inner"
  }
)",
        "", "import \"uml\"\n");
    const std::string mini = miniature_of(node_svg(model, "outer"));
    ASSERT_FALSE(mini.empty());
    EXPECT_NE(mini.find("<path d=\"M"), std::string::npos) << mini; // the line under the name
}

TEST(ContainerMiniature, LeavesAPlainBoxWithoutOne)
{
    // A system is a box, as its boundary is: a miniature would say nothing.
    const std::string node = node_svg(parsed(R"(  shop = system "Shop" {
    web = container "Web"
  }
)"),
        "shop");
    EXPECT_EQ(node.find(kMiniature), std::string::npos) << node;
}

TEST(ContainerMiniature, IsAsWideAsItsTitleAndMiniature)
{
    // A long title over a narrow child: the boundary grows to hold the title, then the miniature
    // 8 after it and 6 in from the right side.
    const Model model = parsed(R"(  db = database "A database with a very long name indeed" {
    t = container "T"
  }
)");
    const Geometry g = dd::test::layout_with_libraries(model, "v");
    const Box* box = g.nodes.find("db");
    ASSERT_NE(box, nullptr);
    const double title = text_width("A database with a very long name indeed [Database]",
        default_theme().small_font_size, Face::InterSemiBold);
    EXPECT_GE(box->width, 10 + title + 8 + 22 + 6);
    EXPECT_FALSE(miniature_of(node_svg(model, "db")).empty());
}

TEST(ContainerMiniature, StaysOutOfAHeaderRowAChildReachesInto)
{
    // A pinned child covers the title, which the boundary moves along its header row: the
    // miniature, which cannot know where the title lands, is left out.
    const Model model = parsed(R"(  db = database "Orders" {
    a = container "A"
    b = container "B"
  }
)",
        "", "",
        "  layout fixed\n  pin db at 0, 0 size 200, 120\n  pin db.a at 4, 2 size 76, 40\n"
        "  pin db.b at 100, 50 size 60, 40\n");
    const std::string node = node_svg(model, "db");
    EXPECT_EQ(node.find(kMiniature), std::string::npos) << node;
}

TEST(ContainerMiniature, IsLeftOutWhereTheTitleWouldReachIt)
{
    // A fixed box too narrow for the title, the gap and the miniature.
    const Model narrow = parsed(R"(  db = database "Orders with a long name" {
    a = container "A"
  }
)",
        "", "",
        "  layout fixed\n  pin db at 0, 0 size 150, 120\n  pin db.a at 20, 60 size 60, 40\n");
    EXPECT_EQ(node_svg(narrow, "db").find(kMiniature), std::string::npos);
}

TEST(ContainerMiniature, LeavesAKindsCornerDrawingAlone)
{
    // An AWS region shows its flag in the top left corner, and no miniature.
    const std::string node = node_svg(parsed(R"(  r = aws:region "Region" {
    c = container "C"
  }
)",
                                          "", "import \"aws\"\n"),
        "r");
    EXPECT_EQ(node.find(kMiniature), std::string::npos) << node;
}

TEST(ContainerMiniature, IsAsWideAsTheTitleWithoutItsKindsText)
{
    // `kindText false` leaves "[Database]" out of the title, and its room with it.
    const std::string name = "A database with a very long name indeed";
    const std::string model = "  db = database \"" + name + "\" {\n    t = container \"T\"\n  }\n";
    const double with = width_of(parsed(model), "db");
    const double without = width_of(parsed(model, "style db {\n  kindText false\n}\n"), "db");
    EXPECT_LT(without, with);
    EXPECT_GE(without, 10 + title_width(name) + 8 + 22 + 6);
}

TEST(ContainerMiniature, KeepsABoundaryWithoutOneAsWideAsItsTitle)
{
    // A BPMN subprocess draws its label inside its drawing on its own, and a plain boundary with
    // children: as wide as its title, with 10 on each side.
    const std::string name = "Subprocess with quite a long name indeed";
    const Model model
        = parsed("  sp = bpmn:subprocess \"" + name + "\" {\n    t = bpmn:task \"Do\"\n  }\n", "",
            "import \"bpmn\"\n");
    EXPECT_GE(width_of(model, "sp"), title_width(name) + 20);
}

TEST(ContainerMiniature, ShowsAStyleBlocksOctagonOrFolder)
{
    // A style block's octagon draws a boundary, with its miniature and room for both.
    const std::string edge = "An octagon container with a rather long name";
    const Model octagon
        = parsed("  edge = container \"" + edge + "\" {\n    c = container \"C\"\n  }\n",
            "style edge {\n  shape octagon\n}\n");
    EXPECT_GE(width_of(octagon, "edge"), title_width(edge + " [Container]") + 10 + 8 + 22 + 6);
    EXPECT_FALSE(miniature_of(node_svg(octagon, "edge")).empty());
}

TEST(ContainerMiniature, LeavesAnOctagonADocumentsKindGivesAlone)
{
    // A kind of the document's drawn as an octagon keeps it round its children, with its name in
    // it: no boundary, so no miniature, and no boundary's room for its title and one.
    const std::string name = "A stage with a fairly long name that is longer than its child";
    const Model model
        = dd::test::parse_clean("kind stage {\n  shape octagon\n}\nmodel {\n  s = stage \"" + name
            + "\" {\n    c = container \"C\"\n  }\n}\nview v {\n  include *\n}\n")
              .model;
    const std::string node = node_svg(model, "s");
    EXPECT_EQ(node.find(kMiniature), std::string::npos) << node;
    EXPECT_NE(node.find("<polygon"), std::string::npos) << node;
    // A boundary would be at least its title, 10 before it and a miniature's room after it.
    EXPECT_LT(width_of(model, "s"), 10 + title_width(name) + 8 + 22 + 6);
}

TEST(ContainerMiniature, MeasuresALibraryKindsTitleAsItIsDrawn)
{
    // A Google Cloud product with no label of its own is named by its kind's label; a style
    // block's cylinder puts a boundary round its child, with the miniature after that title, and
    // without the kind's text that title alone.
    const Model model = parsed(R"(  ad = gcp:managedad {
    c = container "C"
  }
  ad2 = gcp:managedad {
    c = container "C"
  }
)",
        "style ad {\n  shape cylinder\n}\nstyle ad2 {\n  shape cylinder\n  kindText false\n}\n",
        "import \"gcp\"\n");
    for (const char* id : { "ad", "ad2" }) {
        EXPECT_FALSE(miniature_of(node_svg(model, id)).empty()) << id;
    }
}

} // namespace container_miniature_test
