// An element with children and compartment lines is drawn as a solid frame: its name, its
// compartments, then its children under them, for UML's containers, its classes and a document's
// kinds alike. Without lines it keeps the drawing it had.

#include <gtest/gtest.h>

#include <string>

#include "diadraw/base/text_metrics.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace container_compartments_test {

using namespace dd;

namespace {

    Model parsed(const std::string& before, const std::string& model,
        const std::string& view_lines = "", const std::string& styles = "")
    {
        return test::parse_clean("import \"uml\"\n" + before + "model {\n" + model + "}\n" + styles
            + "view v {\n  include **\n" + view_lines + "}\n")
            .model;
    }

    std::string node_svg(const Model& model, const std::string& id)
    {
        return test::item_svg(test::render_with_libraries(model, "v"), "dd-node", id);
    }

    /// How far `child`'s top is under `parent`'s.
    double depth(const Model& model, const std::string& parent, const std::string& child)
    {
        const Geometry g = test::layout_with_libraries(model, "v");
        const Box *outer = g.nodes.find(parent), *inner = g.nodes.find(child);
        if (!outer || !inner) {
            ADD_FAILURE() << "no box for " << parent << " or " << child;
            return 0;
        }
        return inner->y - outer->y;
    }

    double width_of(const Model& model, const std::string& id)
    {
        const Geometry g = test::layout_with_libraries(model, "v");
        const Box* box = g.nodes.find(id);
        return box ? box->width : 0;
    }

    bool shows(const std::string& svg, const std::string& text)
    {
        return svg.find(">" + text + "</text>") != std::string::npos;
    }

} // namespace

TEST(ContainerCompartments, AStateShowsItsBehaviourAboveItsSubstates)
{
    const std::string kids = " {\n    one = uml:state \"One\"\n  }\n";
    const Model bare = parsed("", "  s = uml:state \"Active\"" + kids);
    const Model model = parsed("",
        "  s = uml:state \"Active\" behavior \"entry / start()\" behavior \"exit / stop()\""
            + kids);
    const std::string node = node_svg(model, "s");
    EXPECT_TRUE(shows(node, "entry / start()")) << node;
    EXPECT_TRUE(shows(node, "exit / stop()")) << node;
    // Two lines of 16 and 8 round them.
    EXPECT_NEAR(depth(model, "s", "s.one") - depth(bare, "s", "s.one"), 40, 0.01);
}

TEST(ContainerCompartments, AClassShowsItsMembersInASolidFrame)
{
    const Model model = parsed("",
        "  order = uml:class \"Order\" attribute \"id: UUID\" method \"pay()\" {\n"
        "    line = uml:class \"Line\"\n  }\n");
    const std::string node = node_svg(model, "order");
    EXPECT_TRUE(shows(node, "id: UUID")) << node;
    EXPECT_TRUE(shows(node, "pay()")) << node;
    EXPECT_EQ(node.find("stroke-dasharray"), std::string::npos) << node;
    EXPECT_EQ(node.find("dd-miniature"), std::string::npos) << node;
    // The body, its rect, is unfilled; the head is a path of its own in the class's colour.
    const auto body = node.find("<rect");
    ASSERT_NE(body, std::string::npos) << node;
    EXPECT_LT(node.find("fill=\"none\"", body), node.find("/>", body)) << node;
    // 28 for the name, 24 for each compartment, and the padding.
    EXPECT_NEAR(depth(model, "order", "order.line"), 28 + 24 + 24 + 20, 0.01);
}

TEST(ContainerCompartments, AClassWithoutMembersKeepsItsBoundary)
{
    const std::string node = node_svg(
        parsed("", "  order = uml:class \"Order\" {\n    line = uml:class \"Line\"\n  }\n"),
        "order");
    EXPECT_NE(node.find("stroke-dasharray"), std::string::npos) << node;
    EXPECT_NE(node.find("dd-miniature"), std::string::npos) << node;
}

TEST(ContainerCompartments, ADocumentsKindShowsItsLines)
{
    // On a built-in kind, and on UML kinds with a container drawing: a frame and a folder.
    const Model model = parsed("kind store = database { compartment tables }\n"
                               "kind service = uml:component { compartment offers }\n"
                               "kind module = uml:package { compartment owner }\n",
        "  a = store \"Store\" tables \"orders\" {\n    x = container \"X\"\n  }\n"
        "  b = service \"Shop\" offers \"IOrders\" {\n    y = uml:component \"Y\"\n  }\n"
        "  c = module \"Core\" owner \"Ann\" {\n    z = uml:class \"Z\"\n  }\n");
    EXPECT_TRUE(shows(node_svg(model, "a"), "orders"));
    EXPECT_TRUE(shows(node_svg(model, "b"), "IOrders"));
    EXPECT_TRUE(shows(node_svg(model, "c"), "Ann"));
}

TEST(ContainerCompartments, TheFrameIsAsWideAsItsLongestLine)
{
    const std::string line = "attribute: a line that is a good deal longer than the child is wide";
    const double least = text_width(line, default_theme().font_size);
    for (const char* kind : { "uml:class \"A\" attribute", "uml:state \"A\" behavior" }) {
        const Model model = parsed("",
            "  a = " + std::string(kind) + " \"" + line + "\" {\n    b = uml:state \"B\"\n  }\n");
        EXPECT_GE(width_of(model, "a"), least) << kind;
    }
}

TEST(ContainerCompartments, TheNamesFontSizeMovesAUmlContainersLinesOnly)
{
    const std::string kids = " {\n    b = uml:state \"B\"\n  }\n";
    auto grows = [&](const std::string& element) {
        const std::string text = "  a = " + element + kids;
        return depth(parsed("", text, "", "style a { fontSize 33 }\n"), "a", "a.b")
            - depth(parsed("", text), "a", "a.b");
    };
    EXPECT_GT(grows("uml:state \"A\" behavior \"do / x()\""), 10);
    // A class box's name keeps the theme's size, with children as without.
    EXPECT_NEAR(grows("uml:class \"A\" attribute \"x\""), 0, 0.01);
}

TEST(ContainerCompartments, WithoutItsKindsTextAFrameIsShorter)
{
    const std::string text
        = "  a = uml:datatype \"A\" attribute \"x\" {\n    b = uml:class \"B\"\n  }\n";
    const Model model = parsed("", text);
    const Model plain = parsed("", text, "", "style a { kindText false }\n");
    EXPECT_TRUE(shows(node_svg(model, "a"),
        "\xC2\xAB"
        "dataType\xC2\xBB"));
    EXPECT_FALSE(shows(node_svg(plain, "a"),
        "\xC2\xAB"
        "dataType\xC2\xBB"));
    EXPECT_NEAR(depth(model, "a", "a.b") - depth(plain, "a", "a.b"), 12, 0.01);
}

TEST(ContainerCompartments, InAFixedViewAPinInsideStillCountsFromTheFramesCorner)
{
    // Only what has no pin starts under the name (24.25) and the line (24): a pin is a place the
    // document asks for.
    const std::string text
        = "  a = uml:state \"A\" behavior \"do / x()\" {\n    b = uml:state \"B\"\n  }\n";
    const Model model = parsed("", text, "  layout fixed\n  pin a at 100, 100\n");
    EXPECT_NEAR(depth(model, "a", "a.b"), 24.25 + 24 + 20, 0.01);
    const Model pinned
        = parsed("", text, "  layout fixed\n  pin a at 100, 100\n  pin a.b at 20, 30\n");
    EXPECT_NEAR(depth(pinned, "a", "a.b"), 30, 0.01);
}

TEST(ContainerCompartments, ItsBodyTakesBodyFill)
{
    const Model model
        = parsed("", "  a = uml:class \"A\" attribute \"x\" {\n    b = uml:class \"B\"\n  }\n", "",
            "style a { bodyFill \"#123456\" }\n");
    EXPECT_NE(node_svg(model, "a").find("fill=\"#123456\""), std::string::npos);
    const KindResolver kinds = test::builtin_art(model).kinds;
    const Element* a = model.elements.find("a");
    ASSERT_NE(a, nullptr);
    EXPECT_TRUE(takes_body_fill(*a, true, model.kinds, kinds));
    EXPECT_FALSE(takes_body_fill(*a, false, model.kinds, kinds));
    Element bare = *a;
    bare.compartments.clear();
    EXPECT_FALSE(takes_body_fill(bare, true, model.kinds, kinds));
    // A folder a style block gives is not the kind's own outline: the frame, with a body.
    Element folder = *a;
    folder.shape = "folder";
    EXPECT_TRUE(takes_body_fill(folder, true, model.kinds, kinds));
    // One its kind gives is, and has none.
    const Model stage = parsed("kind stage = process {\n  shape octagon\n  compartment note\n}\n",
        "  s = stage \"S\" note \"x\" {\n    t = process \"T\"\n  }\n");
    Element octagon = *stage.elements.find("s");
    apply_declared_kind(stage.kinds, octagon); // as resolve_view gives it
    EXPECT_FALSE(takes_body_fill(octagon, true, stage.kinds, kinds));
}

TEST(ContainerCompartments, ChildrenStartUnderTheLastLineInEveryDrawing)
{
    const std::string kinds = "kind module = uml:package { compartment note }\n"
                              "kind host = uml:node { compartment note }\n"
                              "kind service = uml:component { compartment note }\n"
                              "kind store = database { compartment note }\n";
    for (const std::string& head :
        { std::string("uml:state \"A\" behavior"), std::string("uml:class \"A\" attribute"),
            std::string("module \"A\" note"), std::string("host \"A\" note"),
            std::string("service \"A\" note"), std::string("store \"A\" note") }) {
        const std::string text
            = "  a = " + head + " \"the last line\" {\n    b = task \"B\"\n  }\n";
        for (const char* imported : { "import \"uml\"\n", "" }) {
            // Without the import the kinds are unknown (a warning), but still drawn by their names.
            const Model model = dsl::parse(std::string(imported) + kinds + "model {\n" + text
                + "}\nview v {\n  include **\n}\n")
                                    .model;
            const Geometry g = test::layout_with_libraries(model, "v");
            const Box* child = g.nodes.find("a.b");
            ASSERT_NE(child, nullptr) << head;
            const std::string svg = test::render_with_libraries(model, "v");
            const auto line = test::item_svg(svg, "dd-node", "a");
            const auto at = line.find(">the last line</text>");
            ASSERT_NE(at, std::string::npos) << head << line;
            const auto y = line.rfind(" y=\"", at);
            ASSERT_NE(y, std::string::npos);
            EXPECT_LT(std::stod(line.substr(y + 4)) + 8, child->y) << head << imported;
        }
    }
}

TEST(ContainerCompartments, AsATableItsRowsPlaceIsNotTakenByItsLines)
{
    // The lines of an element a style block makes a table are not drawn yet (see the backlog), and
    // so not over its children either.
    const Model model = parsed("",
        "  a = uml:state \"A\" behavior \"do / x()\" {\n    b = uml:state \"B\"\n  }\n", "",
        "style a { shape table }\n");
    EXPECT_FALSE(shows(node_svg(model, "a"), "do / x()"));
}

TEST(ContainerCompartments, AC4NodeKeepsItsInstanceCount)
{
    const std::string head = "import \"c4\"\nkind host = c4:node { compartment owner }\nmodel {\n"
                             "  a = host \"Web\" instances \"3\" owner \"Ann\"";
    for (const char* kids : { "", " {\n    b = container \"B\"\n  }" }) {
        const Model model
            = test::parse_clean(head + kids + "\n}\nview v {\n  include **\n}\n").model;
        const std::string node = node_svg(model, "a");
        EXPECT_TRUE(shows(node, "Ann")) << node;
        EXPECT_TRUE(shows(node, "x3")) << node;
    }
}

namespace {

    /// The dashed box of the compartment in a node's corner.
    Box corner_box(const std::string& node)
    {
        const auto dash = node.find("stroke-dasharray=\"4 3\"");
        if (dash == std::string::npos) {
            ADD_FAILURE() << "no corner in " << node;
            return { };
        }
        const auto rect = node.rfind("<rect x=\"", dash);
        auto number = [&](const char* key) {
            const auto at = node.find(key, rect);
            if (at == std::string::npos) {
                ADD_FAILURE() << "no" << key << " in " << node;
                return 0.0;
            }
            return std::stod(node.substr(at + std::string_view(key).size()));
        };
        return { number(" x=\""), number(" y=\""), number(" width=\""), number(" height=\"") };
    }

} // namespace

TEST(ContainerCompartments, AUmlContainerShowsTheOneInItsCorner)
{
    // One the uml kind has, or one the declared kind adds.
    for (const auto& [base, corner] : { std::pair { "component", "provided" },
             { "package", "param" }, { "node", "param" }, { "artifact", "param" } }) {
        SCOPED_TRACE(base);
        const std::string kind = std::string("kind k = uml:") + base + " {\n  compartment " + corner
            + " \"\" { placement corner }\n  compartment other\n}\n";
        auto model = [&](const std::string& lines, const std::string& kids) {
            return parsed(kind, "  a = k \"Shop\"" + lines + kids + "\n");
        };
        const std::string kids = " {\n    b = uml:class \"B\"\n  }";
        const std::string wide = "a line that is a good deal longer than the child is wide";
        const std::string lines
            = std::string(" ") + corner + " \"One\" " + corner + " \"" + wide + "\"";
        const Model held = model(lines, kids);
        const std::string node = node_svg(held, "a");
        EXPECT_TRUE(shows(node, "One")) << node;
        EXPECT_TRUE(shows(node, wide)) << node;
        const Box dashed = corner_box(node);
        const Geometry g = test::layout_with_libraries(held, "v");
        ASSERT_TRUE(g.nodes.find("a") && g.nodes.find("a.b"));
        const Box& box = *g.nodes.find("a");
        EXPECT_GE(dashed.x, box.x);
        EXPECT_GE(dashed.y, box.y);
        EXPECT_LE(dashed.x + dashed.width, box.x + box.width + 0.01);
        EXPECT_LE(dashed.y + dashed.height, g.nodes.find("a.b")->y);
        // Another one comes under the name, and so under the corner.
        const Model both = model(lines + " other \"Two\"", kids);
        EXPECT_TRUE(shows(node_svg(both, "a"), "Two"));
        // Two lines of 16 and 8 round them, over all the rest.
        const Model rest = model(" other \"Two\"", kids);
        EXPECT_NEAR(depth(both, "a", "a.b") - depth(rest, "a", "a.b"), 40, 0.01);
    }
}

TEST(ContainerCompartments, AStatesCornerFollowsItsRoundOne)
{
    const Model model = parsed(
        "kind k = uml:state {\n  compartment param { placement corner }\n}\n",
        "  a = k \"Active\" param \"T\" behavior \"do / x()\" {\n    b = uml:state \"B\"\n  }\n");
    const std::string node = node_svg(model, "a");
    EXPECT_TRUE(shows(node, "T")) << node;
    const auto dash = node.find("stroke-dasharray=\"4 3\"");
    ASSERT_NE(dash, std::string::npos) << node;
    EXPECT_EQ(node.compare(node.rfind('<', dash), 5, "<path"), 0) << node;
}

TEST(ContainerCompartments, AComponentsIconIsUnderTheOneInItsCorner)
{
    for (const char* kids : { "", " {\n    b = uml:class \"B\"\n  }" }) {
        const Model model = parsed(
            "kind k = uml:component {\n  compartment provided \"\" { placement corner }\n}\n",
            std::string("  a = k \"Shop\" provided \"IOne\" provided \"ITwo\"") + kids + "\n");
        const std::string node = node_svg(model, "a");
        const Box dashed = corner_box(node);
        // The icon's three boxes are the ones with this width of line.
        const auto thin
            = node.find(" stroke-width=\"1\"/>", node.find("<rect x=\"", node.find("4 3")));
        ASSERT_NE(thin, std::string::npos) << node;
        const double icon
            = std::stod(node.substr(node.find(" y=\"", node.rfind("<rect x=\"", thin)) + 4));
        EXPECT_GT(icon, dashed.y + dashed.height) << node;
    }
}

TEST(ContainerCompartments, AShapeWithoutASquareCornerHasTheCornersUnderItsName)
{
    const std::string kind
        = "kind k = uml:collaboration {\n  compartment param { placement corner }\n}\n";
    const std::string kids = " {\n    b = uml:class \"B\"\n  }\n";
    const Model model = parsed(kind, "  a = k \"Sale\" param \"T\"" + kids);
    const std::string node = node_svg(model, "a");
    EXPECT_LT(node.find(">Sale<"), node.find(">T<")) << node;
    EXPECT_TRUE(shows(node, "T")) << node;
    EXPECT_EQ(node.find("stroke-dasharray=\"4 3\""), std::string::npos) << node;
}

TEST(ContainerCompartments, ACornerStaysInABoxPinnedSmall)
{
    for (const char* base : { "component", "package", "node" }) {
        const Model model = parsed(std::string("kind k = uml:") + base
                + " {\n  compartment param { placement corner }\n}\n",
            "  a = k \"Small\" param \"One\" param \"A much longer line\" param \"Three\" {\n"
            "    b = uml:class \"B\"\n  }\n",
            "  layout fixed\n  pin a at 100, 100 size 60, 40\n");
        const std::string node = node_svg(model, "a");
        const Box dashed = corner_box(node);
        EXPECT_GE(dashed.x, 100) << base;
        EXPECT_LE(dashed.x + dashed.width, 160.01) << base;
        EXPECT_LE(dashed.y + dashed.height, 140.01) << base;
    }
}

TEST(ContainerCompartments, ACornerIsRoundWhereItsBoxIs)
{
    const Model model
        = parsed("kind k = uml:component {\n  compartment param { placement corner }\n}\n",
            "  a = k \"Shop\" param \"T\" {\n    b = uml:class \"B\"\n  }\n", "",
            "style a { rounded true }\n");
    const std::string node = node_svg(model, "a");
    const auto dash = node.find("stroke-dasharray=\"4 3\"");
    ASSERT_NE(dash, std::string::npos) << node;
    EXPECT_EQ(node.compare(node.rfind('<', dash), 5, "<path"), 0) << node;
}

TEST(ContainerCompartments, AModelsTriangleIsBesideTheOneInItsCorner)
{
    const Model model
        = parsed("kind k = uml:model {\n  compartment param { placement corner }\n}\n",
            "  a = k \"Sales\" param \"T\" {\n    b = uml:class \"B\"\n  }\n");
    const std::string node = node_svg(model, "a");
    const Box dashed = corner_box(node);
    const auto triangle = node.find("<path d=\"M", node.find("4 3"));
    ASSERT_NE(triangle, std::string::npos) << node;
    const double x = std::stod(node.substr(triangle + 10)); // its top
    const double y = std::stod(node.substr(node.find(',', triangle) + 1));
    EXPECT_LT(x, dashed.x) << node;
    EXPECT_GT(y, dashed.y) << node;
    EXPECT_LT(y, dashed.y + dashed.height) << node;
}

TEST(ContainerCompartments, ABoxPinnedWithANegativeSizeKeepsItsNameAtItsTop)
{
    for (const char* kind : { "uml:component", "k" }) {
        const Model model = parsed(
            "kind k = uml:component {\n  compartment provided \"\" { placement corner }\n}\n",
            std::string("  a = ") + kind
                + " \"A\" provided \"IOne\" {\n    b = uml:class \"B\"\n  }\n",
            "  layout fixed\n  pin a at 0, 0 size 80, -40\n");
        const std::string node = node_svg(model, "a");
        EXPECT_EQ(node.find("stroke-dasharray"), std::string::npos) << node;
        const auto name = node.rfind("<text", node.find(">A</text>"));
        ASSERT_NE(name, std::string::npos) << node;
        EXPECT_GT(std::stod(node.substr(node.find(" y=\"", name) + 4)), -21) << node;
    }
}

} // namespace container_compartments_test
