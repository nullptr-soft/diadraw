// Kinds carry the rest of their notation: a pool's or a lane's name down its side, a
// relationship's classifiers drawn with or without a label (in angle quotes for a UML kind), a
// library kind's default size and the activity nodes that draw no name.

#include <gtest/gtest.h>

#include <algorithm>

#include "diadraw/base/json.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/io/bpmn.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace kind_notation_test {

using namespace dd;

namespace {

    Geometry laid_out(const Model& model, std::string_view view_id = "default")
    {
        return test::layout_with_libraries(model, view_id);
    }

    /// A node's box; a zero box (with a failure) when the layout has none.
    Box box(const Geometry& g, const std::string& id)
    {
        const Box* b = g.nodes.find(id);
        EXPECT_TRUE(b) << "no box for " << id;
        return b ? *b : Box { };
    }

    /// The view's page, laid out as a host lays it out.
    io::DrawioPage page(const Model& model, std::string_view view_id = "default")
    {
        Geometry g = laid_out(model, view_id);
        return io::DrawioPage { std::string(view_id), g.nodes, g.edges, g.lanes };
    }

    std::string drawio(const Model& model, std::string_view view_id = "default")
    {
        return io::export_drawio(model, { page(model, view_id) }, test::builtin_art(model));
    }

    const char* const kPool = R"(import "bpmn" as bpmn
model {
  shop = bpmn:pool "Shop" {
    sales = bpmn:lane "Sales"
    t = bpmn:task "Take order" in sales
  }
}
)";

} // namespace

// ── Pools and lanes ──────────────────────────────────────────────────────────────────────────

TEST(KindNotation, APoolOrALaneHasItsNameDownTheSide)
{
    Model model = test::parsed_model(kPool);
    std::string svg = test::render_with_libraries(model, "default");
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "shop"), "rotate(-90")) << svg;
    // A lane is a band across the flow: down the side of a flow that goes right.
    {
        Model m = test::parsed_model(
            std::string(kPool) + "view v {\n  include **\n  layout layered direction right\n}\n");
        std::string right = test::render_with_libraries(m, "v");
        for (const char* id : { "shop", "shop.sales" }) {
            EXPECT_TRUE(test::contains(test::item_svg(right, "dd-node", id), "rotate(-90"))
                << id << "\n"
                << right;
        }
    }
    // The pool leaves room for its name on the left, not on top; its lane, a band of the flow,
    // holds the task and leaves room for its own name where the flow puts it.
    for (const std::string algorithm : { "layered", "layered direction up",
             "layered direction right", "layered direction left", "grid", "tree" }) {
        Model m = test::parsed_model(
            std::string(kPool) + "view v {\n  include **\n  layout " + algorithm + "\n}\n");
        Geometry g = laid_out(m, "v");
        const Box pool = box(g, "shop");
        const Box lane = box(g, "shop.sales");
        const Box task = box(g, "shop.t");
        EXPECT_GE(lane.x, pool.x + 30) << algorithm;
        EXPECT_LE(lane.y, pool.y + 20) << algorithm;
        EXPECT_GE(task.x, lane.x) << algorithm;
        EXPECT_GE(task.y, lane.y) << algorithm;
        EXPECT_LE(task.x + task.width, lane.x + lane.width) << algorithm;
        EXPECT_LE(task.y + task.height, lane.y + lane.height) << algorithm;
        EXPECT_LE(lane.x + lane.width, pool.x + pool.width) << algorithm;
        EXPECT_LE(lane.y + lane.height, pool.y + pool.height) << algorithm;
        // A lane across a flow that goes right is a row, its name down its left side; grid and tree
        // draw no bands, so a lane keeps its kind's name down the side there too.
        if (algorithm.ends_with("right") || algorithm.ends_with("left") || algorithm == "grid"
            || algorithm == "tree") {
            EXPECT_GE(task.x, lane.x + 30) << algorithm;
        } else {
            EXPECT_GE(task.y, lane.y + 30) << algorithm;
        }
    }
    // The BPMN export says so; a lane is as the layout placed it, a column of a flow that goes
    // down.
    std::string xml = io::export_bpmn(model, { page(model) });
    EXPECT_TRUE(test::contains(xml, "bpmnElement=\"shop\" isHorizontal=\"true\"")) << xml;
    EXPECT_TRUE(test::contains(xml, "bpmnElement=\"shop_sales\" isHorizontal=\"false\"")) << xml;
    EXPECT_TRUE(test::contains(drawio(model), "horizontal=1;")) << drawio(model);
    Model right = test::parsed_model(
        std::string(kPool) + "view v {\n  include **\n  layout layered direction right\n}\n");
    xml = io::export_bpmn(right, { page(right, "v") });
    EXPECT_TRUE(test::contains(xml, "bpmnElement=\"shop_sales\" isHorizontal=\"true\"")) << xml;
}

TEST(KindNotation, HorizontalOnePutsAPoolsNameBackOnTop)
{
    Model model = test::parsed_model(std::string(kPool)
        + "style bpmn:pool { horizontal true }\nview v {\n  include **\n  layout layered direction "
          "right\n}\n");
    std::string svg = test::render_with_libraries(model, "v");
    EXPECT_FALSE(test::contains(test::item_svg(svg, "dd-node", "shop"), "rotate(-90")) << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "shop.sales"), "rotate(-90")) << svg;
    Geometry g = laid_out(model, "v");
    EXPECT_GE(box(g, "shop.sales").y, box(g, "shop").y + 32);
    EXPECT_LE(box(g, "shop.sales").x, box(g, "shop").x + 20);
    std::string xml = io::export_bpmn(model, { page(model, "v") });
    EXPECT_TRUE(test::contains(xml, "isHorizontal=\"false\"")) << xml;
}

// ── Classifiers on a relationship ────────────────────────────────────────────────────────────

TEST(KindNotation, ARelationshipsClassifiersAreDrawnWithoutALabel)
{
    Model model = test::parsed_model(R"(import "uml" as uml
kind uses = uml:depends { }
model {
  a = uml:usecase "A"
  b = uml:usecase "B"
  c = uml:usecase "C"
  d = container "D"
  a -[uml:depends]-> b classifier "call"
  c -[uml:depends]-> a "when needed" classifier "create"
  b -> d classifier "HTTPS"
  c -[uses]-> d classifier "use"
}
)");
    std::string svg = test::render_with_libraries(model, "default");
    auto edge = [&](const std::string& id) { return test::item_svg(svg, "dd-edge", id); };
    EXPECT_TRUE(test::contains(edge("a-&gt;b"),
        ">\xC2\xAB"
        "call\xC2\xBB</text>"))
        << svg;
    EXPECT_TRUE(test::contains(edge("c-&gt;a"), ">when needed</text>")) << svg;
    EXPECT_TRUE(test::contains(edge("c-&gt;a"),
        ">\xC2\xAB"
        "create\xC2\xBB</text>"))
        << svg;
    EXPECT_TRUE(test::contains(edge("b-&gt;d"), ">[HTTPS]</text>")) << svg;
    // A declared kind built on a UML one draws its classifiers as UML does.
    EXPECT_TRUE(test::contains(edge("c-&gt;d"), ">\xC2\xABuse\xC2\xBB</text>")) << svg;
    // The layout leaves room for the line on its own.
    Geometry g = laid_out(model);
    ASSERT_TRUE(g.edges.find("a->b"));
    EXPECT_TRUE(g.edges.find("a->b")->label.has_value());
}

TEST(KindNotation, TheAngleQuotesGoByTheLibraryWhateverItsAlias)
{
    Model model = test::parsed_model(R"(import "uml" as u
model {
  a = u:usecase "A"
  b = u:usecase "B"
  a -[u:includes]-> b
}
view v {
  include *
  layout fixed
  pin a at 0, 0
  pin b at 300, 0
}
)");
    std::string svg = test::render_with_libraries(model, "v");
    EXPECT_TRUE(
        test::contains(test::item_svg(svg, "dd-edge", "a-&gt;b"), "\xC2\xABinclude\xC2\xBB"))
        << svg;
    // draw.io gets the same line as the label's.
    EXPECT_TRUE(test::contains(drawio(model, "v"), "value=\"\xC2\xABinclude\xC2\xBB\""))
        << drawio(model, "v");
}

TEST(KindNotation, DrawioWritesTheClassifiersUnderTheLabel)
{
    Model model = test::parsed_model(R"(model {
  a = container "A"
  b = container "B"
  a -> b "calls" classifier "HTTPS"
}
view v {
  include *
  layout fixed
  pin a at 0, 0
  pin b at 300, 0
}
)");
    EXPECT_TRUE(test::contains(drawio(model, "v"), "value=\"calls&#10;[HTTPS]\""))
        << drawio(model, "v");
}

// ── Sizes and names ──────────────────────────────────────────────────────────────────────────

TEST(KindNotation, ALibraryKindHasItsOwnSize)
{
    Model model = test::parsed_model(R"(import "uml" as uml
model {
  api = uml:interface "API"
  user = uml:actor "User"
  begin = uml:initial
  done = uml:final
  big = uml:interface "Big"
}
view v {
  include *
  size big 40, 40
}
)");
    Geometry g = laid_out(model, "v");
    auto size_of
        = [&](const std::string& id) { return std::pair { box(g, id).width, box(g, id).height }; };
    EXPECT_EQ(size_of("api"), std::pair(24.0, 24.0));
    EXPECT_EQ(size_of("user"), std::pair(48.0, 64.0));
    EXPECT_EQ(size_of("begin"), std::pair(28.0, 28.0)); // a circle without a name
    EXPECT_EQ(size_of("done"), std::pair(32.0, 32.0));
    EXPECT_EQ(size_of("big"), std::pair(40.0, 40.0)); // the view's size wins
}

TEST(KindNotation, ActivityNodesDrawNoNameUnlessGivenOne)
{
    Model model = test::parsed_model(R"(import "uml" as uml
model {
  begin = uml:initial
  named = uml:initial "Start"
  split = uml:fork
  done = uml:final
  begin -> split
  split -> done
}
view v {
  include *
  layout fixed
  pin begin at 0, 0
  pin named at 0, 100
  pin split at 100, 0
  pin done at 300, 0
}
)");
    std::string svg = test::render_with_libraries(model, "v");
    for (const char* id : { "begin", "split", "done" }) {
        EXPECT_FALSE(test::contains(test::item_svg(svg, "dd-node", id), "<text")) << id << "\n"
                                                                                  << svg;
    }
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "named"), ">Start</text>")) << svg;
    std::string xml = drawio(model, "v");
    EXPECT_FALSE(test::contains(xml, "value=\"begin\"")) << xml;
    EXPECT_FALSE(test::contains(xml, "value=\"done\"")) << xml;
    EXPECT_TRUE(test::contains(xml, "value=\"Start\"")) << xml;
}

TEST(KindNotation, AManifestKindsSizeAndNameAreChecked)
{
    auto issues
        = library::validate_manifest(*Json::parse(R"({"name":"x","version":"1.0.0","license":"MIT",
    "kinds":{"a":{"base":"rect","width":24},"b":{"base":"rect","width":-1,"height":4},"c":{"base":"rect","hideName":"yes"}}})"));
    std::vector<std::string> messages;
    for (const auto& i : issues) {
        messages.push_back(i.message);
    }
    auto has = [&](const std::string& m) {
        return std::find(messages.begin(), messages.end(), m) != messages.end();
    };
    EXPECT_TRUE(has("width and height go together"));
    EXPECT_TRUE(has("width must be a positive number"));
    EXPECT_TRUE(has("hideName must be true or false"));
}

TEST(KindNotation, AFixedViewFitsAPoolRoundItsSideHeader)
{
    // The pool has no size, so the fixed layout fits it round what it holds.
    Model model = test::parsed_model(std::string(kPool) + R"(view v {
  include **
  layout fixed
  pin shop at 100, 50
}
)");
    Geometry g = laid_out(model, "v");
    double left = 1e9, top = 1e9;
    for (const char* id : { "shop.sales", "shop.t" }) {
        left = std::min(left, box(g, id).x);
        top = std::min(top, box(g, id).y);
    }
    EXPECT_EQ(box(g, "shop").x, 100);
    EXPECT_EQ(left, 100 + 46);
    EXPECT_EQ(top, 50 + 20);
}

TEST(KindNotation, ABpmnFilesHorizontalPoolStaysHorizontal)
{
    const char* xml = R"(<?xml version="1.0" encoding="UTF-8"?>
<bpmn:definitions xmlns:bpmn="http://www.omg.org/spec/BPMN/20100524/MODEL" xmlns:bpmndi="http://www.omg.org/spec/BPMN/20100524/DI" xmlns:dc="http://www.omg.org/spec/DD/20100524/DC" id="d">
  <bpmn:collaboration id="c"><bpmn:participant id="p" name="Shop" processRef="pr"/></bpmn:collaboration>
  <bpmn:process id="pr"><bpmn:task id="t" name="Take order"/></bpmn:process>
  <bpmndi:BPMNDiagram id="dg"><bpmndi:BPMNPlane id="pl" bpmnElement="c">
    <bpmndi:BPMNShape id="p_di" bpmnElement="p" isHorizontal="false"><dc:Bounds x="0" y="0" width="300" height="200"/></bpmndi:BPMNShape>
    <bpmndi:BPMNShape id="t_di" bpmnElement="t"><dc:Bounds x="100" y="60" width="100" height="80"/></bpmndi:BPMNShape>
  </bpmndi:BPMNPlane></bpmndi:BPMNDiagram>
</bpmn:definitions>)";
    auto imported = io::import_bpmn(xml);
    const Model& model = imported.model;
    ASSERT_FALSE(model.views.empty());
    const std::string view = model.views.keys().front();
    std::string svg = test::render_with_libraries(model, view);
    EXPECT_FALSE(test::contains(test::item_svg(svg, "dd-node", "p"), "rotate(-90")) << svg;
    std::string out = io::export_bpmn(model, io::fixed_pages(model));
    EXPECT_TRUE(test::contains(out, "isHorizontal=\"false\"")) << out;
}

TEST(KindNotation, ADeclaredKindsHorizontalReachesTheBpmnExport)
{
    Model model = test::parsed_model(R"(import "bpmn" as bpmn
kind team = bpmn:pool { horizontal true }
model {
  shop = team "Shop" {
    t = bpmn:task "Take order"
  }
}
)");
    EXPECT_FALSE(test::contains(
        test::item_svg(test::render_with_libraries(model, "default"), "dd-node", "shop"),
        "rotate(-90"));
    Geometry g = laid_out(model);
    EXPECT_GE(box(g, "shop.t").y, box(g, "shop").y + 32);
    std::string xml = io::export_bpmn(model, { page(model) });
    EXPECT_TRUE(test::contains(xml, "isHorizontal=\"false\"")) << xml;
}

TEST(KindNotation, ADeclaredKindOnAnInitialNodeDrawsNoNameEither)
{
    Model model = test::parsed_model(R"(import "uml" as uml
kind go = uml:initial { }
model {
  begin = go
}
)");
    EXPECT_FALSE(test::contains(
        test::item_svg(test::render_with_libraries(model, "default"), "dd-node", "begin"),
        "<text"));
    EXPECT_FALSE(test::contains(drawio(model), "value=\"begin\"")) << drawio(model);
}

TEST(KindNotation, AMovedTaskRefitsItsPoolRoundItsSideHeader)
{
    // `a below b` moves a when the layout put it elsewhere; the constraints then refit the lane and
    // the pool round their children, leaving room for the names down their sides.
    Model model = test::parsed_model(R"(import "bpmn" as bpmn
model {
  shop = bpmn:pool "Shop" {
    sales = bpmn:lane "Sales"
    a = bpmn:task "A" in sales
    b = bpmn:task "B" in sales
    a -> b
  }
}
view v {
  include **
  layout layered direction right
  pin shop.a below shop.b
}
)");
    Geometry g = laid_out(model, "v");
    const Box lane = box(g, "shop.sales");
    // The pin held: the flow put a beside b, and the constraints moved it below.
    const Box a = box(g, "shop.a"), b = box(g, "shop.b");
    EXPECT_GE(a.y, b.y + b.height);
    for (const char* id : { "shop.a", "shop.b" }) {
        EXPECT_GE(box(g, id).x, lane.x + 30) << id;
    }
    EXPECT_GE(lane.x, box(g, "shop").x + 30);
}

} // namespace kind_notation_test
