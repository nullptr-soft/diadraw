// draw.io's UML shapes, frames and lines, read and written back: their looks and defaults,
// dash patterns, double lines and lines that leave a shape perpendicularly.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/io/drawio_stencil.hpp"
#include "diadraw/io/import.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "drawio_test_helpers.hpp"
#include "helpers.hpp"
#include "io_test_helpers.hpp"

namespace drawio_shapes_test {

using namespace dd;
using namespace dd::io;
using test::io_helpers::text_y;

namespace {

    // draw.io's fig3: UML shapes with their draw.io looks.
    const char* kUmlShapes = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
  <mxCell id="0"/><mxCell id="1" parent="0"/>
  <mxCell id="block" parent="1" value="Block" vertex="1"
    style="verticalAlign=top;align=left;spacingTop=8;spacingLeft=2;spacingRight=12;shape=cube;size=10;direction=south;fontStyle=4;html=1;whiteSpace=wrap;">
    <mxGeometry height="120" width="180" x="50" y="70" as="geometry"/></mxCell>
  <mxCell id="comp" parent="1" value="&amp;laquo;Annotation&amp;raquo;&lt;br/&gt;&lt;b&gt;Component&lt;/b&gt;" vertex="1"
    style="html=1;dropTarget=0;whiteSpace=wrap;">
    <mxGeometry height="90" width="180" x="280" y="70" as="geometry"/></mxCell>
  <mxCell id="icon" parent="comp" style="shape=module;jettyWidth=8;jettyHeight=4;" value="" vertex="1">
    <mxGeometry height="20" relative="1" width="20" x="1" as="geometry"><mxPoint x="-27" y="7" as="offset"/></mxGeometry>
  </mxCell>
  <mxCell id="mod" parent="1" value="Module" vertex="1"
    style="shape=module;align=left;spacingLeft=20;align=center;verticalAlign=top;whiteSpace=wrap;html=1;">
    <mxGeometry height="50" width="100" x="280" y="190" as="geometry"/></mxCell>
  <mxCell id="pkg" parent="1" value="package" vertex="1"
    style="shape=folder;fontStyle=1;spacingTop=10;tabWidth=40;tabHeight=14;tabPosition=left;html=1;whiteSpace=wrap;">
    <mxGeometry height="80" width="130" x="540" y="70" as="geometry"/></mxCell>
  <mxCell id="note" parent="1" value="Comment1 body" vertex="1"
    style="shape=note2;boundedLbl=1;whiteSpace=wrap;html=1;size=25;verticalAlign=top;align=center;fillColor=#d5e8d4;strokeColor=#82b366;">
    <mxGeometry height="90" width="180" x="70" y="290" as="geometry"/></mxCell>
</root></mxGraphModel></diagram></mxfile>)";

} // namespace

TEST(Drawio, ImportsUmlShapesWithTheirDrawioLooks)
{
    ImportResult r = import_drawio(kUmlShapes);
    const Model drawn = test::as_drawn(r.model);
    EXPECT_TRUE(r.report.dropped.empty());
    ASSERT_TRUE(r.report.unknown_styles);
    for (const auto& [key, count] : *r.report.unknown_styles) {
        ADD_FAILURE() << "unknown style key " << key;
    }
    auto style = [&](const std::string& id, const std::string& key) -> std::string {
        const Element* e = drawn.elements.find(id);
        if (!e || !e->style) {
            return "<none>";
        }
        const std::string* v = e->style->find(key);
        return v ? *v : "<none>";
    };
    // The HTML label: entities decoded, the line break kept, the bold second line noted, and the
    // label centred although the box holds the icon.
    const Element& comp = *drawn.elements.find("Annotation");
    EXPECT_EQ(comp.name, "«Annotation»\nComponent");
    EXPECT_EQ(style("Annotation", "lineFontStyles"), "0,1");
    EXPECT_EQ(style("Annotation", "verticalAlign"), "middle");
    // The icon is a module, at its spot on the box's top right corner.
    const Element& icon = *drawn.elements.find("Annotation.module");
    EXPECT_EQ(icon.shape, std::optional<std::string>("module"));
    EXPECT_EQ(style("Annotation.module", "jettyWidth"), "8");
    // It is an adornment: anchored on the box's top right corner, with a size but no pin of its
    // own.
    EXPECT_EQ(style("Annotation.module", "anchor"), "1,0");
    EXPECT_EQ(style("Annotation.module", "anchorOffset"), "-27,7");
    const View& main_view = *r.model.views.find("Main");
    for (const auto& h : main_view.hints) {
        if (const auto* pin = std::get_if<PinAtHint>(&h)) {
            EXPECT_NE(pin->element, "Annotation.module");
        }
    }
    EXPECT_NE(std::find(main_view.hints.begin(), main_view.hints.end(),
                  LayoutHint { SizeHint { "Annotation.module", 20, 20 } }),
        main_view.hints.end());
    EXPECT_EQ(style("Block", "direction"), "south");
    EXPECT_EQ(style("Block", "size"), "10");
    EXPECT_EQ(style("Block", "spacingTop"), "8");
    EXPECT_EQ(style("package", "tabPosition"), "left");
    // The note is the view's note, in its colours where draw.io drew it.
    EXPECT_FALSE(drawn.elements.find("Comment1_body"));
    ASSERT_EQ(main_view.decorations.size(), 1u);
    const Decoration& comment = main_view.decorations.front();
    EXPECT_EQ(comment.kind, DecorationKind::Note);
    EXPECT_EQ(comment.text, std::optional<std::string>("Comment1 body"));
    EXPECT_EQ(comment.at, (std::optional<Point>(Point { 20, 220 })));
    ASSERT_TRUE(comment.style);
    EXPECT_EQ(*comment.style->find("fill"), "#d5e8d4");
    EXPECT_EQ(*comment.style->find("stroke"), "#82b366");

    auto view = dd::test::ok(resolve_view(r.model, "Main"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const Box* at = geometry.nodes.find("Annotation.module");
    ASSERT_NE(at, nullptr);
    EXPECT_EQ(at->x, 383);
    EXPECT_EQ(at->y, 7);

    const std::string svg = render_svg(view, geometry);
    auto node = [&](const std::string& id) { return dd::test::item_svg(svg, "dd-node", id); };
    // The cube turned south: its depth at the top right, 10 deep; the label below the depth.
    const std::string block = node("Block");
    EXPECT_NE(
        block.find("<path d=\"M180,0 L10,0 L0,10 L0,120 L170,120 L180,110 Z\""), std::string::npos)
        << block;
    EXPECT_GT(text_y(block, "Block"), 10);
    // The component: the first line plain, the second bold, both in the middle of the box.
    const std::string component = node("Annotation");
    ASSERT_TRUE(dd::test::contains(component, ">«Annotation»</text>")) << component;
    const auto first = component.rfind("<text ", component.find(">«Annotation»</text>"));
    EXPECT_EQ(component.substr(first, component.find("</text>", first) - first).find("font-weight"),
        std::string::npos);
    EXPECT_TRUE(
        dd::test::contains(component, "font-weight=\"600\" fill=\"#000000\">Component</text>"))
        << component;
    EXPECT_GT(text_y(component, "Component"), 45);
    EXPECT_LT(text_y(component, "«Annotation»"), 45);
    // Modules: two jetties out of the left edge, the body half a jetty in.
    EXPECT_TRUE(dd::test::contains(node("Module"),
        "<path d=\"M240,120 L330,120 L330,170 L240,170 L240,160 L230,160 "
        "L230,150 L240,150 L240,140 L230,140 L230,130 L240,130 Z\""))
        << node("Module");
    EXPECT_TRUE(
        dd::test::contains(node("Annotation.module"), "<path d=\"M387,7 L403,7 L403,27 L387,27"))
        << node("Annotation.module");
    // Exported, it is draw.io's relative geometry again, and comes back as the same adornment.
    const std::string drawio
        = export_drawio(r.model, { DrawioPage { "Main", geometry.nodes, geometry.edges } });
    EXPECT_TRUE(dd::test::contains(drawio,
        "<mxGeometry x=\"1\" y=\"0\" width=\"20\" height=\"20\" relative=\"1\" "
        "as=\"geometry\"><mxPoint x=\"-27\" y=\"7\" as=\"offset\"/></mxGeometry>"))
        << drawio;
    ImportResult again = import_drawio(drawio);
    const Model again_drawn = test::as_drawn(again.model);
    const Element* icon_again = again_drawn.elements.find("Annotation.module");
    ASSERT_NE(icon_again, nullptr);
    ASSERT_TRUE(icon_again->style && icon_again->style->find("anchorOffset"));
    EXPECT_EQ(*icon_again->style->find("anchorOffset"), "-27,7");
    // The package: a square tab on the left.
    EXPECT_TRUE(
        dd::test::contains(node("package"), "<path d=\"M490,14 H490 V0 H530 V14 H620 V80 H490 Z\""))
        << node("package");
}

TEST(Drawio, FillsInDrawiosDefaultsForCubesNotesAndFolders)
{
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="c" value="cube" vertex="1" parent="1" style="shape=cube;"><mxGeometry x="0" y="0" width="100" height="80" as="geometry"/></mxCell>
    <mxCell id="n" value="note" vertex="1" parent="1" style="shape=note;"><mxGeometry x="200" y="0" width="100" height="80" as="geometry"/></mxCell>
    <mxCell id="f" value="folder" vertex="1" parent="1" style="shape=folder;"><mxGeometry x="400" y="0" width="100" height="80" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    ImportResult r = import_drawio(xml);
    const Model drawn = test::as_drawn(r.model);
    auto style = [&](const std::string& id, const std::string& key) -> std::string {
        const Element* e = drawn.elements.find(id);
        const std::string* v = e && e->style ? e->style->find(key) : nullptr;
        return v ? *v : "<none>";
    };
    EXPECT_EQ(style("cube", "direction"), "east");
    EXPECT_EQ(style("cube", "size"), "20");
    EXPECT_FALSE(drawn.elements.find("note1")); // the page's note is its view's
    EXPECT_EQ(style("folder", "tabWidth"), "60");
    EXPECT_EQ(style("folder", "tabHeight"), "20");
    EXPECT_EQ(style("folder", "tabPosition"), "right");
    auto view = dd::test::ok(resolve_view(r.model, "Main"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const std::string svg = render_svg(view, geometry);
    // draw.io's cube has its depth at the top left; its folder has the tab on the right.
    EXPECT_TRUE(dd::test::contains(dd::test::item_svg(svg, "dd-node", "cube"),
        "<path d=\"M0,0 L80,0 L100,20 L100,80 L20,80 L0,60 Z\""))
        << svg;
    EXPECT_TRUE(dd::test::contains(dd::test::item_svg(svg, "dd-node", "folder"),
        "<path d=\"M400,20 H440 V0 H500 V20 H500 V80 H400 Z\""))
        << svg;
}

TEST(Drawio, DrawsShapeKeysThatMakeNoSenseTheDefaultWay)
{
    // Negative sizes and an unknown direction leave DiaDraw's own shapes; a name edited to another
    // number of lines takes the element's font style.
    auto r = dsl::parse(R"(theme drawio
model {
  c = process "C" prop "drawio.id" "d1"
  f = process "F" prop "drawio.id" "d2"
  m = process "M" prop "drawio.id" "d3"
  n = process "one\ntwo\nthree" tag "plain" prop "drawio.id" "d4"
}
view v {
  include *
  layout fixed
  pin c at 0, 0 size 100, 60
  pin f at 200, 0 size 100, 60
  pin m at 400, 0 size 100, 60
  pin n at 0, 200 size 100, 80
}
style c { shape cube size -5 direction up }
style f { shape folder tabWidth -1 tabHeight NaN }
style m { shape module jettyWidth -3 jettyHeight abc }
style tag "plain" { rounded false }
style n { lineFontStyles 0, 1 }
)");
    // The words where sizes go are reported, and drawn the default way all the same.
    ASSERT_EQ(r.diagnostics.size(), 2u);
    EXPECT_EQ(r.diagnostics[0].message, "\"tabHeight\" takes a number, not \"NaN\"");
    EXPECT_EQ(r.diagnostics[1].message, "\"jettyHeight\" takes a number, not \"abc\"");
    auto view = dd::test::ok(resolve_view(r.model, "v"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const std::string svg = render_svg(view, geometry);
    auto node = [&](const std::string& id) { return dd::test::item_svg(svg, "dd-node", id); };
    EXPECT_TRUE(
        dd::test::contains(node("c"), "<polygon points=\"0,9 9,0 100,0 100,51 91,60 0,60\""))
        << node("c");
    EXPECT_TRUE(dd::test::contains(node("f"), " l-6,-8 ")) << node("f");
    // The default jetties, 20 × 10.
    EXPECT_TRUE(
        dd::test::contains(node("m"), "<path d=\"M410,0 L500,0 L500,60 L410,60 L410,40 L400,40"))
        << node("m");
    EXPECT_FALSE(dd::test::contains(node("n"), "font-weight")) << node("n");
}

TEST(Drawio, ExportsModulesAndShapeKeysWrittenInTheDsl)
{
    auto r = dsl::parse(R"(theme drawio
model {
  m = process "M" prop "drawio.id" "d1"
  c = process "C" prop "drawio.id" "d2"
}
view v {
  include *
  layout fixed
  pin m at 0, 0 size 100, 50
  pin c at 200, 0 size 100, 50
}
style m { shape module jettyWidth 8 jettyHeight 4 }
style c { shape cube direction north size 12 boundedLbl true }
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
    auto view = dd::test::ok(resolve_view(r.model, "v"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const std::string svg = render_svg(view, geometry);
    // North: the cube's depth at the bottom left.
    EXPECT_TRUE(dd::test::contains(dd::test::item_svg(svg, "dd-node", "c"),
        "<path d=\"M200,50 L288,50 L300,38 L300,0 L212,0 L200,12 Z\""))
        << svg;
    const std::string drawio
        = export_drawio(r.model, { DrawioPage { "v", geometry.nodes, geometry.edges } });
    EXPECT_TRUE(dd::test::contains(
        drawio, "shape=module;whiteSpace=wrap;html=1;jettyWidth=8;jettyHeight=4;"))
        << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "direction=north")) << drawio;
    ImportResult again = import_drawio(drawio);
    const Model back = test::as_drawn(again.model);
    const Element* m = back.elements.find("M");
    ASSERT_NE(m, nullptr);
    EXPECT_EQ(m->shape, std::optional<std::string>("module"));
}

TEST(Drawio, APerpendicularLineGoesToDrawioThroughItsStubsAndComesBackWithout)
{
    auto r = dsl::parse(R"(style ab { edgeStyle perpendicular }
model {
  a = process "A"
  b = process "B"
  ab = a -> b
}
view v {
  include *
  layout fixed
  pin a at 420, 0 size 240, 120
  pin b at 0, 240 size 240, 160
}
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
    auto view = dd::test::ok(resolve_view(r.model, "v"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const std::string drawio
        = export_drawio(r.model, { DrawioPage { "v", geometry.nodes, geometry.edges } });
    // draw.io has no such style and draws the line through its waypoints: the stubs' tips.
    EXPECT_TRUE(dd::test::contains(drawio, "edgeStyle=perpendicular;")) << drawio;
    EXPECT_TRUE(dd::test::contains(drawio,
        "<Array as=\"points\"><mxPoint x=\"540\" y=\"136\"/><mxPoint x=\"256\" "
        "y=\"320\"/></Array>"))
        << drawio;
    // Imported again, the tips are not bend points: the layout adds them, and the line is the same.
    ImportResult again = import_drawio(drawio);
    ASSERT_EQ(again.model.relationships.size(), 1u);
    const std::string id = again.model.relationships.begin()->id;
    for (const auto& v : again.model.views) {
        for (const auto& h : v.hints) {
            if (const auto* route = std::get_if<RouteHint>(&h)) {
                EXPECT_TRUE(route->points.empty()) << drawio;
            }
        }
    }
    auto view_again = dd::test::ok(resolve_view(again.model, again.model.views.begin()->id));
    auto geometry_again = dd::test::ok(layout(view_again, create_measure()));
    const EdgeRoute* route = geometry_again.edges.find(id);
    ASSERT_NE(route, nullptr);
    EXPECT_EQ(route->points, geometry.edges.find("ab")->points);
}

TEST(Drawio, APerpendicularLineExportedWithoutStubsKeepsItsBendPoints)
{
    // A line that ends on a line has no stubs; its waypoints are all bend points, and come back.
    auto r = dsl::parse(R"(style n { edgeStyle perpendicular }
model {
  a = process "A"
  b = process "B"
  c = process "C"
  ab = a -> b
  n = c -> ab
}
view v {
  include *
  layout fixed
  pin a at 0, 0 size 100, 50
  pin b at 400, 0 size 100, 50
  pin c at 800, 400 size 100, 50
  route n via 900, 500 400, 560 200, 560
}
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
    auto view = dd::test::ok(resolve_view(r.model, "v"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const std::string drawio
        = export_drawio(r.model, { DrawioPage { "v", geometry.nodes, geometry.edges } });
    ImportResult again = import_drawio(drawio);
    std::size_t bends = 0;
    for (const auto& v : again.model.views) {
        for (const auto& h : v.hints) {
            if (const auto* route = std::get_if<RouteHint>(&h)) {
                bends = std::max(bends, route->points.size());
            }
        }
    }
    EXPECT_EQ(bends, 3u) << drawio;
}

TEST(Drawio, APerpendicularLinesStubsAreMarkedSoATurnedEndsTipIsNotTakenForABend)
{
    // The export writes no turn, so the tip at a turned box is no tip of the unturned box: only
    // the mark says which waypoints are tips.
    auto r = dsl::parse(R"(style relationship { edgeStyle perpendicular }
model {
  a = process "A"
  b = process "B"
  a -> b
}
view v {
  include *
  layout fixed
  pin a at 500, 100 size 240, 80
  pin b at 80, 320 size 240, 160
  rotate b 90
}
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
    auto view = dd::test::ok(resolve_view(r.model, "v"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const std::string drawio
        = export_drawio(r.model, { DrawioPage { "v", geometry.nodes, geometry.edges } });
    EXPECT_NE(drawio.find("diadrawStubs=1"), std::string::npos) << drawio;
    ImportResult again = import_drawio(drawio);
    for (const auto& v : again.model.views) {
        for (const auto& h : v.hints) {
            EXPECT_EQ(std::get_if<RouteHint>(&h), nullptr) << drawio;
        }
    }
    // The mark is the layout's to say again: the kept style does not carry it.
    for (const auto& rel : again.model.relationships) {
        if (const std::string* kept = rel.properties.find("drawio.style")) {
            EXPECT_EQ(kept->find("diadrawStubs"), std::string::npos) << *kept;
        }
    }
}

TEST(Drawio, PerpendicularLinesDrawnApartComeBackWithTheBendsTheyWereGiven)
{
    // ab and ac share the run down x = 200, so they are drawn a pixel either side of it; the
    // export writes the bends as written, and the import reads the same routes back.
    auto r = dsl::parse(R"(style relationship { edgeStyle perpendicular }
model {
  a = process "A"
  b = process "B"
  c = process "C"
  ab = a -> b
  ac = a -> c
}
view v {
  include *
  layout fixed
  pin a at 0, 0 size 100, 50
  pin b at 300, 275 size 100, 50
  pin c at 300, 375 size 100, 50
  route ab via 200, 66 200, 300
  route ac via 200, 66 200, 400
}
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
    auto view = dd::test::ok(resolve_view(r.model, "v"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    ASSERT_FALSE(geometry.edges.find("ab")->routed.empty()); // drawn apart
    const std::string drawio
        = export_drawio(r.model, { DrawioPage { "v", geometry.nodes, geometry.edges } });
    ImportResult again = import_drawio(drawio);
    std::vector<std::vector<Point>> routes;
    for (const auto& v : again.model.views) {
        for (const auto& h : v.hints) {
            if (const auto* route = std::get_if<RouteHint>(&h)) {
                routes.push_back(route->points);
            }
        }
    }
    ASSERT_EQ(routes.size(), 2u) << drawio;
    EXPECT_EQ(routes[0], (std::vector<Point> { { 200, 66 }, { 200, 300 } })) << drawio;
    EXPECT_EQ(routes[1], (std::vector<Point> { { 200, 66 }, { 200, 400 } })) << drawio;
}

TEST(Drawio, AQueueComesBackAsAQueue)
{
    auto r = dsl::parse(R"(model {
  bus = queue "Events"
  db = database "Orders"
}
view v {
  include *
  layout fixed
  pin bus at 0, 0 size 100, 50
  pin db at 200, 0 size 100, 50
}
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
    auto view = dd::test::ok(resolve_view(r.model, "v"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const std::string drawio
        = export_drawio(r.model, { DrawioPage { "v", geometry.nodes, geometry.edges } });
    ImportResult again = import_drawio(drawio);
    const Model back = test::as_drawn(again.model);
    const Element* bus = back.elements.find("Events");
    ASSERT_NE(bus, nullptr) << drawio;
    EXPECT_EQ(bus->kind, "queue");
    EXPECT_EQ(bus->shape, std::optional<std::string>("queue"));
    const Element* db = again.model.elements.find("Orders");
    ASSERT_NE(db, nullptr);
    EXPECT_EQ(db->kind, "database");

    // draw.io's own cylinder, stood on its end the other way, is a queue too.
    ImportResult north = import_drawio(R"(<mxfile><diagram name="Main"><mxGraphModel><root>
<mxCell id="0"/><mxCell id="1" parent="0"/>
<mxCell id="q" value="Jobs" style="shape=cylinder;direction=north;" vertex="1" parent="1">
<mxGeometry x="0" y="0" width="100" height="50" as="geometry"/></mxCell>
</root></mxGraphModel></diagram></mxfile>)");
    const Element* jobs = north.model.elements.find("Jobs");
    ASSERT_NE(jobs, nullptr);
    EXPECT_EQ(jobs->kind, "queue");
}

TEST(Drawio, ImportsThePushPinFlatInItsHeadsFirstColour)
{
    const auto page = [](const std::string& label, const std::string& style) {
        return "<mxfile><diagram name=\"p\"><mxGraphModel><root><mxCell id=\"0\"/>"
               "<mxCell id=\"1\" parent=\"0\"/><mxCell id=\"pin\" value=\""
            + label + "\" style=\"shape=mxgraph.ios.iPin;" + style
            + "\" vertex=\"1\" parent=\"1\"><mxGeometry x=\"10\" y=\"10\" width=\"10\" "
              "height=\"25\" as=\"geometry\"/></mxCell></root></mxGraphModel></diagram></mxfile>";
    };
    // fillColor is a key draw.io's pin does not read.
    const ImportResult r = import_drawio(page("",
        "fillColor=#ffffff;fillColor2=#00dd00;fillColor3=#004400;strokeColor=#006600;"
        "pinStemColor=#666666;"));
    // The import always gives both lists: empty, nothing was unknown.
    ASSERT_TRUE(r.report.unknown_shapes && r.report.unknown_styles);
    EXPECT_TRUE(r.report.unknown_shapes->empty());
    EXPECT_TRUE(r.report.unknown_styles->empty());
    Model drawn = test::as_drawn(r.model);
    ASSERT_EQ(drawn.elements.size(), 1u);
    const Element& pin = *drawn.elements.begin();
    EXPECT_EQ(pin.shape, "pushpin");
    ASSERT_TRUE(pin.style);
    EXPECT_EQ(*pin.style->find("fill"), "#00dd00");
    EXPECT_EQ(*pin.style->find("stroke"), "#006600");
    EXPECT_FALSE(pin.style->find("verticalLabelPosition"));

    // draw.io's defaults: a black head, and a label over the pin.
    drawn = test::as_drawn(import_drawio(page("Here", "")).model);
    const Element& bare = *drawn.elements.begin();
    ASSERT_TRUE(bare.style);
    EXPECT_EQ(*bare.style->find("fill"), "#000000");
    EXPECT_EQ(*bare.style->find("verticalLabelPosition"), "middle");

    // Words that are no colour, and an empty value, are draw.io's default too.
    for (const char* head : { "", "default", "inherit", "swimlane" }) {
        const Model m = test::as_drawn(
            import_drawio(page("", "fillColor2=" + std::string(head) + ";")).model);
        ASSERT_EQ(m.elements.size(), 1u);
        ASSERT_TRUE(m.elements.begin()->style);
        EXPECT_EQ(*m.elements.begin()->style->find("fill"), "#000000") << head;
    }
}

TEST(Drawio, ExportsAPushPinWithOneColourInBothOfItsHeadsKeys)
{
    const auto exported = [](const std::string& look) {
        const Model model = dsl::parse("model {\n  p = process \"Here\"\n}\nview Main {\n"
                                       "  include p\n}\nstyle p {\n  shape pushpin\n"
            + look + "}\n")
                                .model;
        return test::drawio_pages::exported_drawio(model);
    };
    const std::string text = exported("  fill \"#dd0000\"\n  stroke \"#660000\"\n");
    for (const char* key : { "shape=mxgraph.ios.iPin;", "fillColor2=#dd0000;",
             "fillColor3=#dd0000;", "strokeColor=#660000", "pinStemColor=#660000;" }) {
        EXPECT_TRUE(test::contains(text, key)) << key << "\n" << text;
    }
    EXPECT_FALSE(test::contains(text, "fillColor=")) << text;
    const Model back = test::as_drawn(import_drawio(text).model);
    ASSERT_EQ(back.elements.size(), 1u);
    const Element& pin = *back.elements.begin();
    ASSERT_TRUE(pin.style && pin.style->find("fill") && pin.style->find("verticalLabelPosition"));
    EXPECT_EQ(pin.shape, "pushpin");
    EXPECT_EQ(*pin.style->find("fill"), "#dd0000");
    EXPECT_EQ(*pin.style->find("verticalLabelPosition"), "bottom");

    // Without a colour of its own the head is white; `none` stays unpainted.
    EXPECT_TRUE(test::contains(exported(""), "fillColor2=#ffffff;fillColor3=#ffffff;"));
    EXPECT_TRUE(test::contains(exported("  fill none\n"), "fillColor2=none;fillColor3=none;"));

    // The name is not wrapped to the narrow cell.
    EXPECT_FALSE(test::contains(text, "whiteSpace")) << text;

    // A name placed over the pin is centred there in draw.io too, not at its top.
    const std::string over = exported("  verticalLabelPosition middle\n");
    EXPECT_TRUE(test::contains(over, "verticalLabelPosition=middle;")) << over;
    EXPECT_FALSE(test::contains(over, "verticalAlign=top")) << over;
}

TEST(Drawio, ImportsTheDashPatternOfShapesAndDashedEdges)
{
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="A" style="rounded=0;dashed=1;dashPattern=1 3;" vertex="1" parent="1">
      <mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="B" style="rounded=0;" vertex="1" parent="1">
      <mxGeometry x="200" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="e" style="endArrow=open;dashed=1;dashPattern=1 3;" edge="1" parent="1" source="a" target="b">
      <mxGeometry relative="1" as="geometry"/></mxCell>
    <mxCell id="s" style="endArrow=open;dashPattern=1 3;" edge="1" parent="1" source="b" target="a">
      <mxGeometry relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    ImportResult r = import_drawio(xml);
    const Model drawn = test::as_drawn(r.model);
    const Element& a = *drawn.elements.find("A");
    ASSERT_TRUE(a.style);
    ASSERT_NE(a.style->find("dashed"), nullptr);
    EXPECT_EQ(*a.style->find("dashed"), "1");
    ASSERT_NE(a.style->find("dashPattern"), nullptr);
    EXPECT_EQ(*a.style->find("dashPattern"), "1 3");
    ASSERT_EQ(r.model.relationships.size(), 2u);
    const Relationship* dashed = dd::test::drawio_pages::edge(drawn, "e");
    ASSERT_TRUE(dashed && dashed->style && dashed->style->find("dashed"));
    EXPECT_EQ(*dashed->style->find("dashed"), "1");
    ASSERT_NE(dashed->style->find("dashPattern"), nullptr);
    EXPECT_EQ(*dashed->style->find("dashPattern"), "1 3");
    // draw.io draws no pattern on a solid line, so none comes over.
    const Relationship* solid = dd::test::drawio_pages::edge(drawn, "s");
    ASSERT_TRUE(solid);
    EXPECT_TRUE(!solid->style || !solid->style->find("dashPattern"));
    // The pattern is drawn, and goes back to draw.io with the line.
    auto view = dd::test::ok(resolve_view(r.model, "Main"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const std::string svg
        = dd::test::item_svg(render_svg(view, geometry), "dd-edge", escape_xml(dashed->id));
    EXPECT_NE(svg.find("stroke-dasharray=\"1 3\""), std::string::npos) << svg;
    const std::string back
        = export_drawio(r.model, { DrawioPage { "Main", geometry.nodes, geometry.edges } });
    EXPECT_NE(back.find("dashPattern=1 3"), std::string::npos) << back;
}

// draw.io's double line (shape=link) draws no arrowheads, whatever its style names.
TEST(Drawio, ImportsADoubleLineWithoutArrowheads)
{
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="A" style="rounded=0;" vertex="1" parent="1">
      <mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="B" style="rounded=0;" vertex="1" parent="1">
      <mxGeometry x="200" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="e" style="shape=link;html=1;startArrow=classic;endArrow=block;endFill=1;" edge="1" parent="1" source="a" target="b">
      <mxGeometry relative="1" as="geometry"/></mxCell>
    <mxCell id="d" style="shape=link;html=1;" edge="1" parent="1" source="b" target="a">
      <mxGeometry relative="1" as="geometry"><mxPoint x="210" y="40" as="sourcePoint"/></mxGeometry></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    ImportResult r = import_drawio(xml);
    const Model drawn = test::as_drawn(r.model);
    for (const char* id : { "e", "d" }) {
        const Relationship* line = dd::test::drawio_pages::edge(drawn, id);
        ASSERT_TRUE(line && line->style) << id;
        ASSERT_NE(line->style->find("double"), nullptr) << id;
        EXPECT_EQ(*line->style->find("double"), "1") << id;
        ASSERT_NE(line->style->find("endArrow"), nullptr) << id;
        EXPECT_EQ(*line->style->find("endArrow"), "none") << id;
        for (const char* k : { "startArrow", "startFill", "endFill" }) {
            EXPECT_EQ(line->style->find(k), nullptr) << id << k;
        }
        EXPECT_FALSE(line->bidirectional) << id;
    }
    // It goes back to draw.io as it came.
    const std::string back = dd::test::drawio_pages::exported_drawio(r.model);
    EXPECT_NE(back.find("shape=link;html=1;startArrow=classic"), std::string::npos) << back;
}

// A BPMN conversation link is a double line its kind draws.
TEST(Drawio, LeavesAConversationLinksDoubleLineToItsKind)
{
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="Buy" style="shape=mxgraph.bpmn.conversation2;perimeter=hexagonPerimeter2;bpmnConversationType=conv;" vertex="1" parent="1">
      <mxGeometry x="10" y="20" width="40" height="35" as="geometry"/></mxCell>
    <mxCell id="p" value="Buyer" style="swimlane;html=1;horizontal=0;startSize=20;" vertex="1" parent="1">
      <mxGeometry x="200" y="20" width="300" height="100" as="geometry"/></mxCell>
    <mxCell id="l" style="shape=link;html=1;endArrow=none;" edge="1" parent="1" source="a" target="p">
      <mxGeometry relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    ImportResult r = import_drawio(xml);
    const Relationship* link = dd::test::drawio_pages::edge(r.model, "l");
    ASSERT_TRUE(link);
    EXPECT_EQ(link->kind, std::optional<std::string>("bpmn:conversationlink"));
    EXPECT_TRUE(!link->style || !link->style->find("double"));
}

// A double line's arrowheads are not drawn, so they say no UML end, flowchart kind or direction.
TEST(Drawio, ReadsNoEndsOrKindFromADoubleLinesArrowheads)
{
    using dd::test::drawio_pages::edge;
    using dd::test::drawio_pages::page;
    using dd::test::drawio_pages::vertex;
    auto line = [](const std::string& id, const std::string& from, const std::string& to,
                    const std::string& style) {
        return "<mxCell id=\"" + id + "\" style=\"" + style + "\" edge=\"1\" parent=\"1\" source=\""
            + from + "\" target=\"" + to
            + "\"><mxGeometry relative=\"1\" as=\"geometry\"/></mxCell>";
    };
    ImportResult uml = import_drawio(page(vertex("a", "A", "rounded=0;", 10, 20, 80, 40)
        + vertex("b", "B", "rounded=0;", 200, 20, 80, 40)
        + line("d", "a", "b", "shape=link;html=1;startArrow=diamondThin;startFill=1;")
        + line("x", "a", "b", "shape=link;html=1;endArrow=cross;")));
    const Model uml_drawn = test::as_drawn(uml.model);
    for (const char* id : { "d", "x" }) {
        const Relationship* r = edge(uml_drawn, id);
        ASSERT_TRUE(r && r->style) << id;
        EXPECT_FALSE(r->kind) << id;
        EXPECT_EQ(r->source_end.aggregation, Aggregation::None) << id;
        EXPECT_FALSE(r->target_end.navigable) << id;
        ASSERT_NE(r->style->find("endArrow"), nullptr) << id;
        EXPECT_EQ(*r->style->find("endArrow"), "none") << id;
        EXPECT_EQ(r->style->find("startArrow"), nullptr) << id;
    }
    // With multiplicities at its ends it is an association, still without arrowheads.
    ImportResult ends = import_drawio(page(vertex("a", "A", "rounded=0;", 10, 20, 80, 40)
        + vertex("b", "B", "rounded=0;", 200, 20, 80, 40)
        + line("m", "a", "b", "shape=link;html=1;")
        + R"(<mxCell id="m1" value="1" vertex="1" connectable="0" parent="m" style="edgeLabel;html=1;"><mxGeometry x="-1" relative="1" as="geometry"/></mxCell>)"
          R"(<mxCell id="m2" value="*" vertex="1" connectable="0" parent="m" style="edgeLabel;html=1;"><mxGeometry x="1" relative="1" as="geometry"/></mxCell>)"));
    const Model ends_drawn = test::as_drawn(ends.model);
    const Relationship* assoc = edge(ends_drawn, "m");
    ASSERT_TRUE(assoc && assoc->style);
    EXPECT_EQ(assoc->kind, std::optional<std::string>("uml:associates"));
    EXPECT_EQ(assoc->source_end.multiplicity, std::optional<std::string>("1"));
    EXPECT_EQ(assoc->target_end.multiplicity, std::optional<std::string>("*"));
    ASSERT_NE(assoc->style->find("endArrow"), nullptr);
    EXPECT_EQ(*assoc->style->find("endArrow"), "none");
    // A flowchart line: no kind from its arrowheads, and an annotation, turned to run from its
    // comment, takes no arrowheads with it.
    const std::string stencil = "shape=mxgraph.flowchart.";
    ImportResult flow = import_drawio(page(vertex("p", "Step", stencil + "process;", 10, 20, 80, 40)
        + vertex("t", "Tape", stencil + "sequential_data;", 200, 20, 80, 40)
        + vertex("n", "Note", stencil + "annotation_1;", 200, 120, 80, 40)
        + line("c", "p", "t", "shape=link;html=1;endArrow=doubleBlock;")
        + line("a", "p", "n", "shape=link;html=1;dashed=1;endArrow=none;")));
    const Model flow_drawn = test::as_drawn(flow.model);
    const Relationship* carry = edge(flow_drawn, "c");
    ASSERT_TRUE(carry);
    EXPECT_FALSE(carry->kind);
    ASSERT_TRUE(carry->style && carry->style->find("endArrow"));
    EXPECT_EQ(*carry->style->find("endArrow"), "none");
    const Relationship* note = edge(flow_drawn, "a");
    ASSERT_TRUE(note && note->style);
    EXPECT_EQ(note->kind, std::optional<std::string>("fc:annotates"));
    EXPECT_EQ(note->style->find("startArrow"), nullptr);
    EXPECT_FALSE(note->bidirectional);
}

TEST(Drawio, ImportsAUmlFrameWithItsNameInATab)
{
    // draw.io's fig1: the fill colours the name tab; the frame itself stays unfilled.
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="f" parent="1" value="frame" vertex="1"
      style="shape=umlFrame;whiteSpace=wrap;html=1;pointerEvents=0;fillColor=#ffcc99;strokeColor=#36393d;">
      <mxGeometry height="200" width="320" x="80" y="120" as="geometry"/></mxCell>
    <mxCell id="g" parent="1" value="sd a much longer name" vertex="1" style="shape=umlFrame;">
      <mxGeometry height="100" width="300" x="80" y="400" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    ImportResult r = import_drawio(xml);
    const Model drawn = test::as_drawn(r.model);
    const Element& f = *drawn.elements.find("frame");
    EXPECT_EQ(f.shape, std::optional<std::string>("frame"));
    ASSERT_TRUE(f.style && f.style->find("fill"));
    EXPECT_EQ(*f.style->find("fill"), "#ffcc99");

    auto view = dd::test::ok(resolve_view(r.model, "Main"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const std::string svg = render_svg(view, geometry);
    auto node = [&](const std::string& id) { return dd::test::item_svg(svg, "dd-node", id); };
    const std::string frame = node("frame");
    // An unfilled outline that takes clicks in its empty parts, then the 60 × 30 tab with its
    // corner cut.
    EXPECT_NE(frame.find("<rect x=\"0\" y=\"0\" width=\"320\" height=\"200\" fill=\"none\" "
                         "stroke=\"#36393d\""),
        std::string::npos)
        << frame;
    EXPECT_NE(frame.find("pointer-events=\"all\""), std::string::npos);
    EXPECT_NE(
        frame.find("<path d=\"M0,0 H60 V15 L50,30 H0 Z\" fill=\"#ffcc99\""), std::string::npos)
        << frame;
    // The name sits in the tab, not in the middle of the frame.
    EXPECT_NE(frame.find(">frame</text>"), std::string::npos);
    EXPECT_EQ(frame.find("y=\"100\""), std::string::npos) << frame;
    // A longer name widens the tab instead of spilling out of it.
    const std::string longer = node("sd_a_much_longer_name");
    EXPECT_EQ(longer.find(" H140 "), std::string::npos) << longer;
    EXPECT_NE(longer.find("<path d=\"M0,280 H"), std::string::npos) << longer;
}

TEST(Drawio, DrawsAUmlFrameOverTheBoxItIsStackedOn)
{
    // A filled rectangle with a umlFrame stacked on it, inside its bounds: the rectangle goes under
    // the frame instead of hiding it from the front layer. One stacked on the frame still hides
    // it, as in draw.io, and a box beside the frame stays in front.
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="r" parent="1" value="under" vertex="1" style="rounded=0;whiteSpace=wrap;html=1;dashed=1;">
      <mxGeometry height="180" width="300" x="240" y="350" as="geometry"/></mxCell>
    <mxCell id="b" parent="1" value="beside" vertex="1" style="rounded=0;html=1;">
      <mxGeometry height="40" width="80" x="600" y="350" as="geometry"/></mxCell>
    <mxCell id="f" parent="1" value="frame" vertex="1" style="shape=umlFrame;whiteSpace=wrap;html=1;pointerEvents=0;">
      <mxGeometry height="90" width="260" x="260" y="390" as="geometry"/></mxCell>
    <mxCell id="o" parent="1" value="cover" vertex="1" style="rounded=0;html=1;">
      <mxGeometry height="200" width="400" x="700" y="300" as="geometry"/></mxCell>
    <mxCell id="g" parent="1" value="hidden" vertex="1" style="shape=umlFrame;html=1;">
      <mxGeometry height="50" width="100" x="720" y="320" as="geometry"/></mxCell>
    <mxCell id="t" parent="1" value="top" vertex="1" style="rounded=0;html=1;">
      <mxGeometry height="200" width="400" x="700" y="300" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    ImportResult r = import_drawio(xml);
    auto view = dd::test::ok(resolve_view(r.model, "Main"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const std::string svg = render_svg(view, geometry);
    const auto at = [&](const std::string& id) {
        const auto i = svg.find("data-id=\"" + id + "\"");
        EXPECT_NE(i, std::string::npos) << id << "\n" << svg;
        return i;
    };
    const auto under = at("under"), beside = at("beside"), frame = at("frame"), cover = at("cover"),
               hidden = at("hidden"), top = at("top");
    EXPECT_LT(under, frame);
    EXPECT_LT(frame, beside);
    EXPECT_LT(cover, hidden);
    EXPECT_LT(hidden, top);
}

TEST(Drawio, ImportsAUmlFramesTabSizeAndBodyFill)
{
    // A umlFrame's `width` and `height` size its tab whatever the name; swimlaneFillColor fills its
    // body (`default` white, `none` nothing) and fillColor the tab.
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="f1" parent="1" value="one" vertex="1"
      style="shape=umlFrame;whiteSpace=wrap;html=1;pointerEvents=0;fillColor=#FF0000;swimlaneFillColor=default;">
      <mxGeometry height="150" width="240" x="80" y="120" as="geometry"/></mxCell>
    <mxCell id="f2" parent="1" value="two" vertex="1"
      style="shape=umlFrame;whiteSpace=wrap;html=1;fillColor=#FF0000;swimlaneFillColor=none;width=110;height=70;">
      <mxGeometry height="150" width="240" x="360" y="120" as="geometry"/></mxCell>
    <mxCell id="f3" parent="1" value="three" vertex="1"
      style="shape=umlFrame;whiteSpace=wrap;html=1;fillColor=#00FF00;swimlaneFillColor=#FF8000;width=160;height=20;">
      <mxGeometry height="150" width="240" x="80" y="310" as="geometry"/></mxCell>
    <mxCell id="f4" parent="1" value="four" vertex="1"
      style="shape=umlFrame;whiteSpace=wrap;html=1;swimlaneFillColor=none;width=130;height=30;strokeWidth=3;">
      <mxGeometry height="150" width="240" x="360" y="310" as="geometry"/></mxCell>
    <mxCell id="f5" parent="1" value="five" vertex="1" style="shape=umlFrame;width=2;height=4;">
      <mxGeometry height="100" width="100" x="80" y="500" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    ImportResult r = import_drawio(xml);
    const Model drawn = test::as_drawn(r.model);
    const Element& two = *drawn.elements.find("two");
    ASSERT_TRUE(two.style);
    EXPECT_EQ(*two.style->find("tabWidth"), "110");
    EXPECT_EQ(*two.style->find("tabHeight"), "70");
    EXPECT_EQ(*two.style->find("bodyFill"), "none");
    if (r.report.unknown_styles) {
        for (const auto& [key, n] : *r.report.unknown_styles) {
            ADD_FAILURE() << "unknown style key " << key;
        }
    }

    auto view = dd::test::ok(resolve_view(r.model, "Main"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const std::string svg = render_svg(view, geometry);
    auto node = [&](const std::string& id) { return dd::test::item_svg(svg, "dd-node", id); };
    const std::string one = node("one");
    EXPECT_NE(one.find("<rect x=\"0\" y=\"0\" width=\"240\" height=\"150\" fill=\"#ffffff\""),
        std::string::npos)
        << one;
    EXPECT_NE(one.find("<path d=\"M0,0 H60 V15 L50,30 H0 Z\" fill=\"#FF0000\""), std::string::npos)
        << one;
    const std::string second = node("two");
    EXPECT_NE(second.find("<rect x=\"280\" y=\"0\" width=\"240\" height=\"150\" fill=\"none\""),
        std::string::npos)
        << second;
    EXPECT_NE(second.find("<path d=\"M280,0 H390 V55 L380,70 H280 Z\" fill=\"#FF0000\""),
        std::string::npos)
        << second;
    const std::string three = node("three");
    EXPECT_NE(three.find("<rect x=\"0\" y=\"190\" width=\"240\" height=\"150\" fill=\"#FF8000\""),
        std::string::npos)
        << three;
    // A tab shallower than draw.io's default keeps its corner cut 15 deep.
    EXPECT_NE(three.find("<path d=\"M0,190 H160 V195 L150,210 H0 Z\" fill=\"#00FF00\""),
        std::string::npos)
        << three;
    const std::string four = node("four");
    EXPECT_NE(
        four.find(
            "<path d=\"M280,190 H410 V205 L400,220 H280 Z\" fill=\"#ffffff\" stroke=\"#000000\" "
            "stroke-width=\"3\""),
        std::string::npos)
        << four;
    // A tab is at least draw.io's 10 × 15.
    EXPECT_NE(node("five").find("<path d=\"M0,380 H10 V380 L0,395 H0 Z\""), std::string::npos)
        << node("five");

    // Back in draw.io the frames keep their own style; one written in the DSL maps the keys back.
    auto doc = dsl::parse(R"(model {
  sd = process "sd"
}
view v {
  include sd
}
style sd { shape frame tabWidth 120 tabHeight 24 bodyFill "#eeeeee" }
)");
    ASSERT_TRUE(doc.diagnostics.empty()) << doc.diagnostics.front().message;
    auto v2 = dd::test::ok(resolve_view(doc.model, "v"));
    auto g2 = dd::test::ok(layout(v2, create_measure()));
    const std::string drawio = export_drawio(doc.model, { DrawioPage { "v", g2.nodes, g2.edges } });
    EXPECT_NE(drawio.find("width=120;"), std::string::npos) << drawio;
    EXPECT_NE(drawio.find("height=24;"), std::string::npos) << drawio;
    EXPECT_NE(drawio.find("swimlaneFillColor=#eeeeee;"), std::string::npos) << drawio;
    ImportResult again = import_drawio(drawio);
    const Model back = test::as_drawn(again.model);
    const Element* sd = back.elements.find("sd");
    ASSERT_TRUE(sd && sd->style);
    EXPECT_EQ(*sd->style->find("tabWidth"), "120");
    EXPECT_EQ(*sd->style->find("tabHeight"), "24");
    EXPECT_EQ(*sd->style->find("bodyFill"), "#eeeeee");
}

TEST(Drawio, ImportsAUmlFramesOddValuesSafely)
{
    // draw.io's `default` body is white; a size that is not a number, or is negative, leaves the
    // tab fitting the name; a colour is escaped; `height` on another shape is still reported.
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="f1" parent="1" value="one" vertex="1" style="shape=umlFrame;swimlaneFillColor=default;width=abc;height=-5;">
      <mxGeometry height="150" width="240" x="0" y="0" as="geometry"/></mxCell>
    <mxCell id="f2" parent="1" value="two" vertex="1" style="shape=umlFrame;swimlaneFillColor=a&quot;&lt;b;width=1e2;height=+20;">
      <mxGeometry height="150" width="240" x="300" y="0" as="geometry"/></mxCell>
    <mxCell id="r" parent="1" value="box" vertex="1" style="rounded=0;height=3;">
      <mxGeometry height="40" width="80" x="0" y="200" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    ImportResult r = import_drawio(xml);
    const Model drawn = test::as_drawn(r.model);
    EXPECT_EQ(*drawn.elements.find("one")->style->find("bodyFill"), "#ffffff");
    ASSERT_TRUE(r.report.unknown_styles);
    EXPECT_EQ(r.report.unknown_styles->size(), 1u);
    EXPECT_EQ(r.report.unknown_styles->front().first, "height");
    EXPECT_EQ(r.report.unknown_styles->front().second, 1);

    auto view = dd::test::ok(resolve_view(r.model, "Main"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const std::string svg = render_svg(view, geometry);
    EXPECT_FALSE(drawn.elements.find("one")->style->find("tabWidth"));
    EXPECT_FALSE(drawn.elements.find("one")->style->find("tabHeight"));
    EXPECT_FALSE(drawn.elements.find("two")->style->find("tabWidth"));
    EXPECT_FALSE(drawn.elements.find("two")->style->find("tabHeight"));
    const std::string one = dd::test::item_svg(svg, "dd-node", "one");
    EXPECT_NE(one.find("<rect x=\"0\" y=\"0\" width=\"240\" height=\"150\" fill=\"#ffffff\""),
        std::string::npos)
        << one;
    EXPECT_NE(one.find("<path d=\"M0,0 H60 V15 L50,30 H0 Z\""), std::string::npos) << one;
    const std::string two = dd::test::item_svg(svg, "dd-node", "two");
    EXPECT_NE(two.find("fill=\"a&quot;&lt;b\""), std::string::npos) << two;
}

TEST(Drawio, DrawsAFilledFrameUnderWhatItHolds)
{
    // A lifeline written before a frame with a filled body is not hidden by it, and neither is a
    // smaller frame inside it; `bodyFill default` is unset, so unfilled. A container frame's tab
    // takes its sizes.
    // A filled frame stays over a filled container and a filled box around it.
    auto r = dsl::parse(R"(model {
  a = process "A"
  inner = process "inner"
  sd = process "sd"
  plain = process "plain"
  box = process "Box" {
    x = process "X"
  }
  sys = system "S" {
    f = process "f"
  }
}
view v {
  include a inner sd plain box box.x sys sys.f
  layout fixed
  pin a at 40, 40 size 100, 200
  pin inner at 20, 20 size 200, 250
  pin sd at 0, 0 size 400, 300
  pin plain at 500, 0 size 200, 120
  box "Zone" around sd { fill "#ffcccc" }
  note "a note" right of inner
}
style a { shape lifeline }
style inner { shape frame bodyFill "#dddddd" }
style sd { shape frame bodyFill "#eeeeee" }
style plain { shape frame bodyFill default }
style box { shape frame tabWidth 150 tabHeight 20 }
style sys { fill "#f0f0f0" }
style sys.f { shape frame bodyFill "#ffdddd" }
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
    auto view = dd::test::ok(resolve_view(r.model, "v"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const std::string svg = render_svg(view, geometry);
    const auto sd = svg.find("data-id=\"sd\"");
    const auto inner = svg.find("data-id=\"inner\"");
    const auto a = svg.find("data-id=\"a\"");
    const auto around = svg.find("dd-decoration dd-box");
    const auto sys = svg.find("data-id=\"sys\"");
    const auto f = svg.find("data-id=\"sys.f\"");
    for (auto at : { sd, inner, a, around, sys, f }) {
        ASSERT_NE(at, std::string::npos) << svg;
    }
    EXPECT_LT(around, sd);
    EXPECT_LT(sd, inner);
    EXPECT_LT(inner, a);
    EXPECT_LT(sys, f);
    // A note's connector is drawn over the filled frames it crosses.
    const auto connector = svg.find("dd-note-connector");
    ASSERT_NE(connector, std::string::npos) << svg;
    EXPECT_LT(sd, connector);
    EXPECT_LT(inner, connector);

    // A box written before the one around the frame, around something the frame holds, does not
    // move the frame under the outer box.
    auto boxes = dsl::parse(R"(model {
  a = process "A"
  sd = process "sd"
}
view v {
  include a sd
  layout fixed
  pin sd at 0, 0 size 400, 300
  pin a at 40, 40 size 100, 100
  box "Inner" around a
  box "Outer" around sd { fill "#ffcccc" }
}
style sd { shape frame bodyFill "#eeeeee" }
)");
    ASSERT_TRUE(boxes.diagnostics.empty()) << boxes.diagnostics.front().message;
    auto bv = dd::test::ok(resolve_view(boxes.model, "v"));
    const std::string bsvg = render_svg(bv, dd::test::ok(layout(bv, create_measure())));
    const auto outer = bsvg.find(">Outer<");
    const auto inner_box = bsvg.find(">Inner<");
    const auto frame = bsvg.find("data-id=\"sd\"");
    for (auto at : { outer, inner_box, frame }) {
        ASSERT_NE(at, std::string::npos) << bsvg;
    }
    EXPECT_LT(outer, frame);
    EXPECT_LT(frame, inner_box);

    // Nor does a group drawn after a box the frame holds: the group moves under the frame, and the
    // box stays over it.
    auto later = dsl::parse(R"(model {
  group "G" {
    sd = process "sd"
    a = process "A"
  }
}
view v {
  include **
  layout fixed
  pin sd at 0, 0 size 400, 300
  pin a at 40, 40 size 100, 100
  box "Inner" around a
}
style sd { shape frame bodyFill "#eeeeee" }
)");
    ASSERT_TRUE(later.diagnostics.empty()) << later.diagnostics.front().message;
    auto lv = dd::test::ok(resolve_view(later.model, "v"));
    const std::string lsvg = render_svg(lv, dd::test::ok(layout(lv, create_measure())));
    const auto group = lsvg.find("class=\"dd-group\"");
    const auto sd2 = lsvg.find("data-id=\"sd\"");
    const auto inner2 = lsvg.find(">Inner<");
    for (auto at : { group, sd2, inner2 }) {
        ASSERT_NE(at, std::string::npos) << lsvg;
    }
    EXPECT_LT(group, sd2);
    EXPECT_LT(sd2, inner2);

    // A filled container written after the frame and pinned around it stays under it, and a box
    // elsewhere in that container keeps its place whether or not the frame has a body fill.
    auto order_of = [&](const std::string& body) {
        auto doc = dsl::parse(R"(model {
  sd = process "sd"
  c = system "C" {
    x = process "X"
    y = process "Y"
  }
}
view v {
  include **
  layout fixed
  pin c at 0, 0 size 800, 500
  pin c.x at 60, 100 size 100, 60
  pin c.y at 500, 100 size 100, 60
  pin sd at 20, 40 size 300, 300
  box "Held" around c.x
  box "Other" around c.y
}
style c { shape swimlane fill "#ccddff" }
style sd { shape frame )"
            + body + R"( }
)");
        EXPECT_TRUE(doc.diagnostics.empty());
        auto rv = dd::test::ok(resolve_view(doc.model, "v"));
        const std::string out = render_svg(rv, dd::test::ok(layout(rv, create_measure())));
        return std::array<std::size_t, 4> { out.find("data-id=\"c\""), out.find("data-id=\"sd\""),
            out.find(">Other<"), out.find(">Held<") };
    };
    const auto filled = order_of("bodyFill \"#eeeeee\"");
    const auto unfilled = order_of("");
    for (auto at : filled) {
        ASSERT_NE(at, std::string::npos);
    }
    for (auto at : unfilled) {
        ASSERT_NE(at, std::string::npos);
    }
    EXPECT_LT(filled[0], filled[1]);
    EXPECT_LT(filled[1], filled[3]);
    EXPECT_EQ(filled[2] < filled[0], unfilled[2] < unfilled[0]);

    EXPECT_NE(dd::test::item_svg(svg, "dd-node", "plain").find("height=\"120\" fill=\"none\""),
        std::string::npos)
        << dd::test::item_svg(svg, "dd-node", "plain");
    const Box* b = geometry.nodes.find("box");
    ASSERT_NE(b, nullptr);
    // The tab's path runs from the frame's corner to 150 right of it.
    const std::string tab = dd::test::item_svg(svg, "dd-node", "box");
    const auto m = tab.find("<path d=\"M");
    ASSERT_NE(m, std::string::npos) << tab;
    const double x0 = std::stod(tab.substr(m + 10));
    const auto h = tab.find(" H", m);
    ASSERT_NE(h, std::string::npos) << tab;
    const double x1 = std::stod(tab.substr(h + 2));
    EXPECT_DOUBLE_EQ(x0, b->x);
    EXPECT_DOUBLE_EQ(x1 - x0, 150);

    // DiaDraw's unfilled `default` body goes to draw.io as no fill, not draw.io's white.
    const std::string drawio
        = export_drawio(r.model, { DrawioPage { "v", geometry.nodes, geometry.edges } });
    EXPECT_NE(drawio.find("swimlaneFillColor=none"), std::string::npos) << drawio;
    EXPECT_EQ(drawio.find("swimlaneFillColor=default"), std::string::npos) << drawio;
}

TEST(Drawio, DrawsFramesWrittenInTheDslAndExportsThemAsUmlFrames)
{
    auto r = dsl::parse(R"(style sd { shape frame }
style loose { shape frame }
style sys { shape frame }
model {
  sd = process "sd"
  loose = process "Loose"
  a = process "A"
  b = process "B"
  sys = system "Billing platform\nwith a long name" {
    api = container "API"
  }
  a -> b "calls"
}
view v {
  include sd loose a b sys sys.api
  layout fixed
  pin sd at 0, 0 size 400, 200
  pin a at 40, 60
  pin b at 240, 60
  pin sys at 220, 208
}
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
    auto view = dd::test::ok(resolve_view(r.model, "v"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const std::string svg = render_svg(view, geometry);
    // A leaf frame is drawn behind the nodes and the edges inside it, so they keep their clicks.
    const auto frame_at = svg.find("data-id=\"sd\"");
    ASSERT_NE(frame_at, std::string::npos);
    EXPECT_LT(frame_at, svg.find("data-id=\"a\""));
    EXPECT_LT(frame_at, svg.find("class=\"dd-edge\""));
    EXPECT_NE(dd::test::item_svg(svg, "dd-node", "sd").find("<path d=\"M0,0 H60 V15 L50,30 H0 Z\""),
        std::string::npos)
        << svg;
    // A frame is measured large enough to hold things.
    const Box* loose = geometry.nodes.find("loose");
    ASSERT_NE(loose, nullptr);
    EXPECT_EQ(loose->width, 200);
    EXPECT_EQ(loose->height, 120);
    const Box* sys = geometry.nodes.find("sys");
    ASSERT_NE(sys, nullptr);
    // A container frame keeps its name on one line in a tab no deeper than the room above its
    // children.
    const std::string container = dd::test::item_svg(svg, "dd-node", "sys");
    EXPECT_NE(container.find(">Billing platform with a long name</text>"), std::string::npos)
        << container;
    const Box* api = geometry.nodes.find("sys.api");
    ASSERT_NE(api, nullptr);
    EXPECT_GE(api->y, sys->y + 30);
    // The tab fits the name although the child leaves the frame narrower.
    EXPECT_EQ(sys->x, 220);
    EXPECT_EQ(sys->y, 208);
    EXPECT_EQ(sys->width, 160);
    EXPECT_NE(container.find("<path d=\"M220,208 H445 V223 L435,238 H220 Z\""), std::string::npos)
        << container;
    // Past the frame the tab takes no clicks, as on the native canvases, and the picture's bounds
    // take it in, so exports do not cut it off.
    EXPECT_NE(container.find("H220 Z\" fill=\"#1d4ed8\" stroke=\"#1e40af\" stroke-width=\"1.5\" "
                             "pointer-events=\"none\"/>"),
        std::string::npos)
        << container;
    EXPECT_NE(svg.find("viewBox=\"-20 -20 485 "), std::string::npos) << svg.substr(0, 200);
    EXPECT_NE(container.find("<g pointer-events=\"none\"><text"), std::string::npos) << container;

    // draw.io gets them back as UML frames.
    const std::string drawio
        = export_drawio(r.model, { DrawioPage { "v", geometry.nodes, geometry.edges } });
    EXPECT_NE(drawio.find("shape=umlFrame"), std::string::npos) << drawio;
    ImportResult again = import_drawio(drawio);
    const Model back = test::as_drawn(again.model);
    const Element* sd = back.elements.find("sd");
    ASSERT_NE(sd, nullptr);
    EXPECT_EQ(sd->shape, std::optional<std::string>("frame"));
}

namespace {

    /// The page of the view `name` of `model` as draw.io.
    std::string exported(const Model& model, const std::string& name)
    {
        auto view = dd::test::ok(resolve_view(model, name));
        auto geometry = dd::test::ok(layout(view, create_measure()));
        return export_drawio(model, { DrawioPage { name, geometry.nodes, geometry.edges } });
    }

    /// The `mxCell` tag of the cell `id`, attributes only.
    std::string cell_tag(const std::string& drawio, const std::string& id)
    {
        const auto at = drawio.find("<mxCell id=\"" + id + "\"");
        return at == std::string::npos ? "" : drawio.substr(at, drawio.find('>', at) - at);
    }

    // Two boxes, each with a component icon on its corner, and lines with fixed ends.
    const char* kBoxesWithIcons = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
  <mxCell id="0"/><mxCell id="1" parent="0"/>
  <mxCell id="a" value="«Annotation»&lt;br&gt;&lt;b&gt;One&lt;/b&gt;" vertex="1" parent="1" style="html=1;dropTarget=0;whiteSpace=wrap;">
    <mxGeometry x="20" width="140" height="50" as="geometry"/></mxCell>
  <mxCell id="ai" value="" vertex="1" parent="a" style="shape=module;jettyWidth=8;jettyHeight=4;">
    <mxGeometry x="1" width="20" height="20" relative="1" as="geometry"><mxPoint x="-27" y="7" as="offset"/></mxGeometry></mxCell>
  <mxCell id="b" value="Two" vertex="1" parent="1" style="html=1;whiteSpace=wrap;">
    <mxGeometry x="20" y="120" width="140" height="50" as="geometry"/></mxCell>
  <mxCell id="ab" value="go" edge="1" parent="1" source="a" target="b" style="edgeStyle=orthogonalEdgeStyle;html=1;exitX=0.3333;exitY=1;entryX=1;entryY=0.5;fontSize=14;fontColor=#FF0000;fontStyle=2;">
    <mxGeometry relative="1" as="geometry"><Array as="points"><mxPoint x="180" y="25"/><mxPoint x="180" y="145"/></Array></mxGeometry></mxCell>
</root></mxGraphModel></diagram></mxfile>)";

} // namespace

// Imported without draw.io's own properties, so the export has only DiaDraw's looks to go by.
TEST(Drawio, ExportsAnImportWithoutPropertiesAsItCame)
{
    DrawioOptions options;
    options.keep_properties = false;
    const ImportResult r = import_drawio(kBoxesWithIcons, options);
    const std::string drawio = exported(r.model, "Main");

    // An icon on its corner makes a box no container: no fold button, and the text in the middle.
    const std::string box = cell_tag(drawio, "Annotation");
    EXPECT_FALSE(dd::test::contains(box, "container=1")) << box;
    EXPECT_TRUE(dd::test::contains(box, "verticalAlign=middle;")) << box;
    EXPECT_FALSE(dd::test::contains(box, "verticalAlign=top")) << box;
    // The bold second line is markup in the label.
    EXPECT_TRUE(dd::test::contains(box, "value=\"«Annotation»&lt;br&gt;&lt;b&gt;One&lt;/b&gt;\""))
        << box;
    // The line keeps its fixed ends and its label's look.
    const auto at = drawio.find("exitX=");
    ASSERT_NE(at, std::string::npos) << drawio;
    EXPECT_TRUE(dd::test::contains(
        drawio, "exitX=0.3333;exitY=1;exitDx=0;exitDy=0;entryX=1;entryY=0.5;entryDx=0;entryDy=0;"))
        << drawio;
    for (const char* key : { "fontSize=14;", "fontColor=#FF0000;", "fontStyle=2;" }) {
        EXPECT_TRUE(dd::test::contains(drawio, key)) << key << "\n" << drawio;
    }

    // And so a second trip changes nothing.
    const ImportResult again = import_drawio(drawio, options);
    EXPECT_EQ(exported(again.model, "Main"), drawio);
}

// A box with shapes in it is a container, its text where the renderer draws it.
TEST(Drawio, ExportsABoxHoldingShapesAsAContainerWithItsNameWhereItIsDrawn)
{
    DrawioOptions options;
    options.keep_properties = false;
    const ImportResult r = import_drawio(
        test::io_helpers::drawio_page(
            test::io_helpers::vertex("p", "Mid", "html=1;whiteSpace=wrap;", 0, 0, 200, 100)
            + test::io_helpers::vertex("c", "C", "html=1;", 20, 60, 60, 30, "p")),
        options);
    const std::string mid = cell_tag(exported(r.model, "Main"), "Mid");
    EXPECT_TRUE(dd::test::contains(mid, "container=1;")) << mid;
    EXPECT_TRUE(dd::test::contains(mid, "verticalAlign=middle;")) << mid;
    EXPECT_FALSE(dd::test::contains(mid, "verticalAlign=top")) << mid;

    // One made in DiaDraw is drawn as a boundary, titled at its top whatever a block says.
    const auto own = dd::test::parse_clean(R"(model {
  top = process "Top" { a = process "A" }
}
view v { include * }
style top { verticalAlign middle }
)");
    const std::string top = cell_tag(exported(own.model, "v"), "top");
    EXPECT_TRUE(dd::test::contains(top, "verticalAlign=top;")) << top;
    EXPECT_FALSE(dd::test::contains(top, "verticalAlign=middle")) << top;
}

TEST(Drawio, ExportsTextThatLooksLikeMarkupAsText)
{
    const auto r = dd::test::parse_clean(R"(model {
  a = process "List<T> & co"
  b = process "B"
  a -> b "<<delegate>>"
  b -> a source "in<T>"
}
view v { include * }
)");
    const std::string drawio = exported(r.model, "v");
    EXPECT_TRUE(
        dd::test::contains(cell_tag(drawio, "a"), "value=\"List&amp;lt;T&amp;gt; &amp;amp; co\""))
        << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "value=\"&amp;lt;&amp;lt;delegate&amp;gt;&amp;gt;\""))
        << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "value=\"in&amp;lt;T&amp;gt;\"")) << drawio;
    const ImportResult back = import_drawio(drawio);
    EXPECT_EQ(back.model.elements.begin()->name, "List<T> & co");
    EXPECT_EQ(back.model.relationships.begin()->label, std::optional<std::string>("<<delegate>>"));
}

TEST(Drawio, ExportsTheKeywordsOfAClassWithoutRows)
{
    const auto r = dd::test::parse_clean(R"(import "uml"
model {
  a = uml:class ":Account" classifier "component"
}
view v { include * }
)");
    const std::string a = cell_tag(exported(r.model, "v"), "a");
    EXPECT_TRUE(dd::test::contains(a, "value=\"«component»&lt;br&gt;:Account\"")) << a;
}

TEST(Drawio, ExportsNoStyleKeysHiddenInAValue)
{
    const auto r = dsl::parse(R"(model {
  a = process "A"
  b = process "B"
  a -> b
}
view v { include * }
style a { fontColor "red;image=x" }
style relationship { fontColor "red;image=x" }
)");
    const std::string drawio = exported(r.model, "v");
    EXPECT_FALSE(dd::test::contains(drawio, "image=x")) << drawio;
}

TEST(Drawio, ExportsTheFontStylesInsideAName)
{
    const auto r = dd::test::parse_clean(R"(theme drawio
model {
  runs = process "a<b & é\nd"
  whole = process "one\ntwo"
  stale = process "one\ntwo\nthree"
  wrong = process "abc"
  kept = process "one\ntwo" prop "drawio.label" "one<br>two"
}
view v {
  include *
  layout fixed
  pin runs at 0, 0 size 100, 60
  pin whole at 200, 0 size 100, 60
  pin stale at 400, 0 size 100, 60
  pin wrong at 600, 0 size 100, 60
  pin kept at 800, 0 size 100, 60
}
style runs { fontRuns "1:3,7:0,1:12" }
style whole { fontStyle 5 lineFontStyles 1, 2 }
style stale { fontStyle 1 lineFontStyles 0, 1 }
style wrong { fontRuns "9:1" }
style kept { fontStyle 1 lineFontStyles 1, 1 }
)");
    const std::string drawio = exported(r.model, "v");
    // The text's own markup is escaped, a line break is one code point.
    const std::string runs = cell_tag(drawio, "runs");
    EXPECT_TRUE(dd::test::contains(runs,
        "value=\"&lt;b&gt;&lt;i&gt;a&lt;/i&gt;&lt;/b&gt;&amp;lt;b &amp;amp; "
        "é&lt;br&gt;&lt;u&gt;&lt;s&gt;d&lt;/s&gt;&lt;/u&gt;\""))
        << runs;
    // The tags say all of it, so the cell's own fontStyle adds nothing to them.
    const std::string whole = cell_tag(drawio, "whole");
    EXPECT_TRUE(dd::test::contains(
        whole, "value=\"&lt;b&gt;one&lt;/b&gt;&lt;br&gt;&lt;i&gt;two&lt;/i&gt;\""))
        << whole;
    EXPECT_TRUE(dd::test::contains(whole, "fontStyle=0;")) << whole;
    // Styles that no longer fit the name are left out, as they are when it is drawn.
    const std::string stale = cell_tag(drawio, "stale");
    EXPECT_TRUE(dd::test::contains(stale, "value=\"one&#10;two&#10;three\"")) << stale;
    EXPECT_TRUE(dd::test::contains(stale, "fontStyle=1;")) << stale;
    EXPECT_TRUE(dd::test::contains(cell_tag(drawio, "wrong"), "value=\"abc\""));
    // A label kept from draw.io has no tags of ours, so the cell keeps its fontStyle.
    const std::string kept = cell_tag(drawio, "kept");
    EXPECT_TRUE(dd::test::contains(kept, "fontStyle=1;")) << kept;
}

} // namespace drawio_shapes_test
