// draw.io's BPMN shapes read as the bpmn library's kinds with their facts: tasks, events,
// gateways, pools, lanes, boundary events and choreographies. (drawio_bpmn_test checks the
// mapping against draw.io's palette entry by entry.)

#include <gtest/gtest.h>

#include <algorithm>
#include <set>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/io/import.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"
#include "io_test_helpers.hpp"

namespace drawio_bpmn_import_test {

using namespace dd;
using namespace dd::io;
using test::io_helpers::cell;
using test::io_helpers::drawio_page;
using test::io_helpers::edge;
using test::io_helpers::line;
using test::io_helpers::vertex;

namespace {

    const char* const kBpmnTask = "shape=mxgraph.bpmn.task2;whiteSpace=wrap;rectStyle=rounded;size="
                                  "10;html=1;container=1;expand=0;collapsible=0;";
    std::string bpmn_event(const std::string& outline, const std::string& symbol)
    {
        return "shape=mxgraph.bpmn.event;html=1;verticalLabelPosition=bottom;verticalAlign=top;"
               "align=center;"
               "perimeter=ellipsePerimeter;outlineConnect=0;aspect=fixed;outline="
            + outline + ";symbol=" + symbol + ";";
    }
    const char* const kBpmnFlow = "edgeStyle=elbowEdgeStyle;html=1;endArrow=block;endFill=1;";

    /// The fact called `name` of an element or a line, as its values.
    std::vector<std::string> fact_of(const Facts& facts, std::string_view name)
    {
        const Fact* f = find_fact(facts, name);
        return f ? f->values : std::vector<std::string> { };
    }

} // namespace

TEST(DrawioBpmn, ReadsTasksEventsGatewaysAndDataAsBpmnKindsWithFacts)
{
    const std::string xml
        = drawio_page(vertex("s", "", bpmn_event("eventNonint", "timer"), 0, 0, 40, 40)
            + vertex("t", "Review", std::string(kBpmnTask) + "taskMarker=user;isLoopStandard=1;",
                100, 0, 120, 80)
            + vertex("g", "",
                "shape=mxgraph.bpmn.gateway2;html=1;outline=none;symbol=none;gwType=exclusive;",
                300, 0, 50, 50)
            + vertex("d", "Order [approved]",
                "shape=mxgraph.bpmn.data2;html=1;bpmnTransferType=input;isCollection=1;", 100, 150,
                40, 60)
            + vertex("x", "Done", "rounded=1;whiteSpace=wrap;html=1;", 400, 0, 80, 40)
            + edge("f1", "", kBpmnFlow, "s", "t") + edge("f2", "", kBpmnFlow, "t", "g")
            + edge("ok", "approved", std::string(kBpmnFlow) + "startArrow=diamondThin;startFill=0;",
                "g", "x")
            + edge("no", "", std::string(kBpmnFlow) + "startArrow=dash;startFill=0;", "g", "t")
            + edge("da", "", "dashed=1;endArrow=open;html=1;", "d", "t"));
    ImportResult r = import_drawio(xml);
    const Element* start = cell(r.model, "s");
    ASSERT_NE(start, nullptr);
    EXPECT_EQ(start->kind, "bpmn:start");
    EXPECT_EQ(fact_of(start->facts, "trigger"), (std::vector<std::string> { "timer" }));
    EXPECT_EQ(fact_of(start->facts, "interrupting"), (std::vector<std::string> { "false" }));
    EXPECT_FALSE(start->shape); // the kind draws it
    const Element* task = cell(r.model, "t");
    EXPECT_EQ(task->kind, "bpmn:usertask");
    EXPECT_EQ(task->name, "Review");
    EXPECT_EQ(fact_of(task->facts, "loop"), (std::vector<std::string> { "standard" }));
    EXPECT_EQ(cell(r.model, "g")->kind, "bpmn:exclusive");
    const Element* data = cell(r.model, "d");
    EXPECT_EQ(data->kind, "bpmn:datainput");
    EXPECT_EQ(data->name, "Order");
    EXPECT_EQ(fact_of(data->facts, "collection"), (std::vector<std::string> { "true" }));
    ASSERT_TRUE(find_fact(data->facts, "state"));
    EXPECT_EQ(find_fact(data->facts, "state")->values, (std::vector<std::string> { "approved" }));
    EXPECT_EQ(find_fact(data->facts, "state")->value_kind, FactValueKind::Text);
    // A plain shape on a BPMN page stays what it was.
    EXPECT_FALSE(cell(r.model, "x")->kind.starts_with("bpmn:"));

    EXPECT_FALSE(line(r.model, "f1")->kind); // a sequence flow is a plain line
    EXPECT_TRUE(line(r.model, "f1")->facts.empty());
    const Relationship* ok = line(r.model, "ok");
    EXPECT_FALSE(ok->kind);
    ASSERT_TRUE(find_fact(ok->facts, "condition"));
    EXPECT_EQ(find_fact(ok->facts, "condition")->values, (std::vector<std::string> { "approved" }));
    EXPECT_EQ(find_fact(ok->facts, "condition")->value_kind, FactValueKind::Text);
    EXPECT_EQ(
        ok->label, std::optional<std::string>("approved")); // the line's name, which BPMN shows
    EXPECT_FALSE(ok->bidirectional); // the mini-diamond is the condition's, not an arrowhead
    EXPECT_EQ(
        fact_of(line(r.model, "no")->facts, "default"), (std::vector<std::string> { "true" }));
    EXPECT_FALSE(line(r.model, "no")->bidirectional);
    EXPECT_EQ(line(r.model, "da")->kind, std::optional<std::string>("bpmn:dataassociation"));
}

TEST(DrawioBpmn, ReadsLinesBetweenPoolsAndArtifacts)
{
    const std::string xml = drawio_page(
        vertex("p", "Buyer", "swimlane;html=1;horizontal=0;startSize=20;", 0, 0, 400, 200)
        + vertex("l", "Desk", "swimlane;html=1;horizontal=0;startSize=20;", 20, 0, 380, 200, "p")
        + vertex("t", "Order", std::string(kBpmnTask) + "taskMarker=send;", 60, 40, 120, 80, "l")
        + "<mxCell id=\"b\" value=\"\" style=\"" + bpmn_event("boundInt", "timer")
        + "\" vertex=\"1\" parent=\"t\"><mxGeometry x=\"1\" y=\"1\" width=\"30\" height=\"30\" "
          "relative=\"1\" "
          "as=\"geometry\"><mxPoint x=\"-40\" y=\"-15\" as=\"offset\"/></mxGeometry></mxCell>"
        + vertex("q", "Seller", "swimlane;html=1;horizontal=0;startSize=20;", 0, 300, 400, 200)
        + vertex("n", "Note",
            "shape=mxgraph.flowchart.annotation_2;align=left;labelPosition=right;html=1;", 500, 0,
            50, 80)
        + edge("m", "",
            "dashed=1;dashPattern=8 "
            "4;endArrow=blockThin;endFill=1;startArrow=oval;startFill=0;html=1;",
            "t", "q")
        + "<mxCell id=\"a\" value=\"see\" style=\"dashed=1;dashPattern=1 "
          "2;endArrow=none;startArrow=open;exitX=1;html=1;\" "
          "edge=\"1\" parent=\"1\" source=\"n\" target=\"t\"><mxGeometry x=\"0.5\" y=\"10\" "
          "relative=\"1\" "
          "as=\"geometry\"/></mxCell>");
    ImportResult r = import_drawio(xml);
    EXPECT_EQ(cell(r.model, "p")->kind, "bpmn:pool");
    EXPECT_EQ(cell(r.model, "l")->kind, "bpmn:lane");
    EXPECT_EQ(cell(r.model, "l")->parent, cell(r.model, "p")->id);
    EXPECT_EQ(cell(r.model, "t")->kind, "bpmn:sendtask");
    // A lane's flow nodes are its pool's children, `in` the lane, as BPMN's own importer writes
    // them.
    EXPECT_EQ(cell(r.model, "t")->parent, cell(r.model, "p")->id);
    EXPECT_EQ(cell(r.model, "t")->member_of, (std::vector<ElementId> { cell(r.model, "l")->id }));
    // A boundary event on one sits beside it, in the pool too.
    EXPECT_EQ(cell(r.model, "b")->on, cell(r.model, "t")->id);
    EXPECT_EQ(cell(r.model, "b")->parent, cell(r.model, "p")->id);
    EXPECT_EQ(cell(r.model, "n")->kind, "bpmn:annotation");
    EXPECT_EQ(line(r.model, "m")->kind, std::optional<std::string>("bpmn:messageflow"));
    // An association drawn with its arrow at its start runs the other way.
    const Model drawn = test::as_drawn(r.model);
    const Relationship* a = line(drawn, "a");
    EXPECT_EQ(a->kind, std::optional<std::string>("bpmn:association"));
    EXPECT_EQ(fact_of(a->facts, "towards"), (std::vector<std::string> { "target" }));
    EXPECT_EQ(a->source.element, cell(r.model, "t")->id);
    EXPECT_EQ(a->target.element, cell(r.model, "n")->id);
    // Its arrow is `towards`'s to draw, not its own style's, so that an edit to the fact shows.
    ASSERT_TRUE(a->style);
    for (const char* k : { "startArrow", "endArrow", "startFill", "endFill" }) {
        EXPECT_FALSE(a->style->find(k)) << k;
    }
    EXPECT_FALSE(line(r.model, "m")->style && line(r.model, "m")->style->find("startArrow"));
    // Its draw.io style and its label's spot are turned around with it.
    EXPECT_EQ(*a->properties.find("drawio.style"),
        "dashed=1;dashPattern=1 2;startArrow=none;endArrow=open;entryX=1;html=1;");
    EXPECT_EQ(*a->style->find("labelAt"), "-0.5,-10");
    // A message flow's oval is its notation: the flow goes one way.
    EXPECT_FALSE(line(r.model, "m")->bidirectional);
}

TEST(DrawioBpmn, DrawsGatewaysAndFlowsFromTheirKindsAndFacts)
{
    const std::string gateway = "shape=mxgraph.bpmn.gateway2;html=1;outline=none;symbol=none;";
    const std::string xml = drawio_page(vertex("plain", "", gateway, 0, 0, 50, 50)
        + vertex("x", "", gateway + "gwType=exclusive;", 200, 0, 50, 50)
        + vertex("odd", "", "shape=mxgraph.bpmn.gateway2;html=1;outline=end;symbol=message;", 400,
            0, 50, 50)
        + vertex("t", "Next", kBpmnTask, 200, 200, 120, 80)
        + edge("c", "approved", std::string(kBpmnFlow) + "startArrow=diamondThin;startFill=0;", "x",
            "t")
        + edge("d", "", std::string(kBpmnFlow) + "startArrow=dash;startFill=0;", "plain", "t"));
    ImportResult r = import_drawio(xml);
    const Model drawn = test::as_drawn(r.model);
    // draw.io's plain diamond and a diamond BPMN does not define are an exclusive gateway with its
    // marker hidden, as BPMN's own importer writes one.
    for (const char* id : { "plain", "odd" }) {
        const Element* g = cell(drawn, id);
        ASSERT_NE(g, nullptr);
        EXPECT_EQ(g->kind, "bpmn:exclusive");
        ASSERT_TRUE(g->style) << id;
        EXPECT_EQ(*g->style->find("gatewayMarker"), "0");
    }
    EXPECT_FALSE(cell(drawn, "x")->style && cell(drawn, "x")->style->find("gatewayMarker"));
    // A sequence flow's diamond and slash are its facts' to draw: not in its own style.
    for (const char* id : { "c", "d" }) {
        const Relationship* flow = line(drawn, id);
        ASSERT_NE(flow, nullptr);
        EXPECT_FALSE(flow->style && flow->style->find("startArrow")) << id;
    }

    const std::string svg = dd::test::render_with_libraries(r.model, "Main");
    const std::string marked = dd::test::item_svg(svg, "dd-node", cell(drawn, "x")->id);
    const std::string plain = dd::test::item_svg(svg, "dd-node", cell(drawn, "plain")->id);
    const std::string odd = dd::test::item_svg(svg, "dd-node", cell(drawn, "odd")->id);
    ASSERT_FALSE(marked.empty());
    // The X is the only path a gateway draws inside its diamond.
    auto paths = [](const std::string& node) {
        std::size_t n = 0;
        for (std::size_t at = node.find("<path"); at != std::string::npos;
            at = node.find("<path", at + 1)) {
            ++n;
        }
        return n;
    };
    EXPECT_GT(paths(marked), paths(plain)) << marked << "\n"
                                           << plain << "\n"
                                           << dsl::print(r.model);
    EXPECT_EQ(paths(plain), paths(odd));
}

TEST(DrawioBpmn, PutsEveryLaneOnMembershipHoweverDrawioNestsIt)
{
    // A pool with a lane that holds two lanes (BPMN's child lane set), and a stacked lane: draw.io
    // nests each task in its lane, and BPMN keeps it in the pool, `in` the lane.
    const std::string lane = "swimlane;html=1;horizontal=0;startSize=20;";
    const std::string inside = "<mxCell id=\"b\" value=\"\" style=\""
        + bpmn_event("boundInt", "timer")
        + "\" vertex=\"1\" parent=\"t\"><mxGeometry x=\"1\" y=\"1\" width=\"30\" height=\"30\" "
          "relative=\"1\" "
          "as=\"geometry\"><mxPoint x=\"-40\" y=\"-15\" as=\"offset\"/></mxGeometry></mxCell>";
    const std::string xml = drawio_page(vertex("p", "Shop", lane, 0, 0, 600, 400)
        + vertex("l", "Sales", lane, 20, 0, 580, 200, "p")
        + vertex("s1", "Desk", lane, 20, 0, 560, 100, "l")
        + vertex("t", "Quote", kBpmnTask, 60, 10, 120, 80, "s1") + inside
        + vertex("s2", "Phone", lane, 20, 100, 560, 100, "l")
        + vertex("u", "Call", kBpmnTask, 60, 10, 120, 80, "s2")
        + vertex("k", "Stock", lane + "childLayout=stackLayout;", 20, 200, 580, 200, "p")
        + vertex("w", "Pick", kBpmnTask, 60, 40, 120, 80, "k")
        + edge("f", "", kBpmnFlow, "t", "w"));
    ImportResult r = import_drawio(xml);
    const ElementId pool = cell(r.model, "p")->id;
    for (const char* id : { "l", "s1", "s2", "k" }) {
        EXPECT_EQ(cell(r.model, id)->kind, "bpmn:lane") << id;
    }
    EXPECT_EQ(cell(r.model, "s1")->parent, cell(r.model, "l")->id);
    for (const auto& [id, in] :
        { std::pair { "t", "s1" }, std::pair { "u", "s2" }, std::pair { "w", "k" } }) {
        EXPECT_EQ(cell(r.model, id)->parent, pool) << id;
        EXPECT_EQ(cell(r.model, id)->member_of, (std::vector<ElementId> { cell(r.model, in)->id }))
            << id;
    }
    // The boundary event on a task in a lane is in the lane too, as one drawn loose over it is.
    EXPECT_EQ(cell(r.model, "b")->parent, pool);
    EXPECT_EQ(cell(r.model, "b")->member_of, (std::vector<ElementId> { cell(r.model, "s1")->id }));
    const std::string text = dsl::print(r.model);
    SCOPED_TRACE(text);
    for (const auto& d : dsl::parse(text).diagnostics) {
        EXPECT_NE(d.severity, dsl::Severity::Error) << d.message;
    }
}

TEST(DrawioBpmn, ASecondCellWithAKeptCellsIdGivesNoKind)
{
    const std::string inside = "<mxCell id=\"x\" value=\"\" style=\""
        + bpmn_event("boundInt", "timer")
        + "\" vertex=\"1\" parent=\"t\"><mxGeometry x=\"1\" y=\"1\" width=\"30\" height=\"30\" "
          "relative=\"1\" "
          "as=\"geometry\"><mxPoint x=\"-40\" y=\"-15\" as=\"offset\"/></mxGeometry></mxCell>";
    const std::string xml = drawio_page(vertex("x", "Ship", kBpmnTask, 300, 0, 120, 80)
        + vertex("t", "Pay", kBpmnTask, 0, 0, 120, 80) + inside);
    ImportResult r = import_drawio(xml);
    const Element* kept = cell(r.model, "x");
    ASSERT_NE(kept, nullptr);
    EXPECT_EQ(kept->kind, "bpmn:task");
    EXPECT_FALSE(kept->on);
}

TEST(Cost, BpmnBoundaryEventsAttachWithNoLookupPerPair)
{
    // Each activity's box is worked out once, not per boundary event: n tasks, each with a boundary
    // event drawn as the page's child: half on their task's edge, half on no activity.
    auto page = [](int n) {
        std::string cells;
        for (int i = 0; i < n; ++i) {
            const int column = i % 20, row = i / 20;
            const double x = 200.0 * column, y = 200.0 * row;
            const std::string id = std::to_string(i);
            cells += vertex("t" + id, "Task " + id, kBpmnTask, x, y, 120, 80);
            cells += vertex("b" + id, "", bpmn_event("boundInt", "timer"), i % 2 ? x + 105 : x + 60,
                i % 2 ? y + 65 : y + 120, 30, 30);
        }
        return drawio_page(cells);
    };
    {
        const Model few = import_drawio(page(2)).model;
        EXPECT_EQ(cell(few, "b1")->on, cell(few, "t1")->id);
        EXPECT_FALSE(cell(few, "b0")->on);
    }
    auto timed = [&](int n) {
        const std::string text = page(n);
        return test::fastest_seconds(
            [&] { EXPECT_FALSE(import_drawio(text).model.elements.empty()); });
    };
    const double small = timed(50), large = timed(200);
    EXPECT_LT(large, 9 * small + 0.005) << small << " s for 50, " << large << " s for 200";
}

TEST(DrawioBpmn, AttachesBoundaryEventsToTheirActivity)
{
    const std::string inside = "<mxCell id=\"b\" value=\"\" style=\""
        + bpmn_event("boundInt", "error")
        + "\" vertex=\"1\" parent=\"t\"><mxGeometry x=\"1\" y=\"1\" width=\"30\" height=\"30\" "
          "relative=\"1\" "
          "as=\"geometry\"><mxPoint x=\"-40\" y=\"-15\" as=\"offset\"/></mxGeometry></mxCell>";
    const std::string xml = drawio_page(
        vertex("t", "Pay", std::string(kBpmnTask) + "taskMarker=service;", 100, 100, 120, 80)
        + inside + vertex("u", "Ship", kBpmnTask, 400, 100, 120, 80)
        + vertex("c", "", bpmn_event("boundNonint", "message"), 500, 165, 30, 30)
        + vertex("f", "", bpmn_event("boundInt", "timer"), 900, 900, 30, 30));
    ImportResult r = import_drawio(xml);
    const Element* on_pay = cell(r.model, "b");
    ASSERT_NE(on_pay, nullptr);
    EXPECT_EQ(on_pay->kind, "bpmn:boundary");
    // Holding its boundary event does not make the task a sub-process.
    EXPECT_EQ(cell(r.model, "t")->kind, "bpmn:servicetask");
    EXPECT_EQ(on_pay->on, cell(r.model, "t")->id);
    EXPECT_FALSE(on_pay->parent); // beside its activity, not inside it
    EXPECT_FALSE(on_pay->style && on_pay->style->find("anchor"));
    EXPECT_EQ(fact_of(on_pay->facts, "trigger"), (std::vector<std::string> { "error" }));
    const Element* on_ship = cell(r.model, "c");
    EXPECT_EQ(on_ship->on, cell(r.model, "u")->id);
    EXPECT_EQ(fact_of(on_ship->facts, "interrupting"), (std::vector<std::string> { "false" }));
    EXPECT_FALSE(cell(r.model, "f")->on);
    EXPECT_NE(std::find_if(r.report.notes.begin(), r.report.notes.end(),
                  [](const std::string& n) {
                      return n.find("attached to none: f") != std::string::npos;
                  }),
        r.report.notes.end());
    // The event drawn inside its task is placed where draw.io drew it.
    bool pinned = false;
    for (const auto& h : r.model.views.begin()->hints) {
        if (const auto* pin = std::get_if<PinAtHint>(&h); pin && pin->element == on_pay->id) {
            pinned = true;
            EXPECT_EQ(pin->x, 80);
            EXPECT_EQ(pin->y, 65);
        }
    }
    EXPECT_TRUE(pinned);
}

TEST(DrawioBpmn, ReadsAChoreographyAsOneElementWithItsParticipants)
{
    const std::string band = "shape=mxgraph.basic.rect;html=1;whiteSpace=wrap;";
    const std::string xml = drawio_page(vertex("p", "Buyer", "swimlane;html=1;", 0, 400, 400, 100)
        + vertex("c", "",
            "rounded=1;whiteSpace=wrap;html=1;childLayout=stackLayout;horizontalStack=0;", 0, 0,
            120, 120)
        + vertex("c1", "Seller", band + "fillColor=#C0C0C0;", 0, 0, 120, 20, "c")
        + vertex(
            "c2", "Order", std::string(kBpmnTask) + "isLoopMultiParallel=1;", 0, 20, 120, 80, "c")
        + vertex("c3", "Buyer", band + "fillColor=#ffffff;", 0, 100, 120, 20, "c")
        + vertex("s", "", bpmn_event("standard", "general"), 300, 0, 40, 40)
        + edge("f", "", kBpmnFlow, "s", "c2"));
    ImportResult r = import_drawio(xml);
    const Element* c = cell(r.model, "c");
    ASSERT_NE(c, nullptr);
    EXPECT_EQ(c->kind, "bpmn:choreographytask");
    EXPECT_EQ(c->name, "Order");
    EXPECT_FALSE(cell(r.model, "c1")); // the bands and the task are drawn parts of it
    EXPECT_FALSE(cell(r.model, "c2"));
    EXPECT_EQ(fact_of(c->facts, "loop"), (std::vector<std::string> { "parallel" }));
    // Buyer is the page's pool; Seller, drawn only as a band, a pool that no view shows.
    const std::vector<std::string> participants = fact_of(c->facts, "party");
    ASSERT_EQ(participants.size(), 2u);
    EXPECT_EQ(participants[1], cell(r.model, "p")->id);
    const Element* seller = r.model.elements.find(participants[0]);
    ASSERT_NE(seller, nullptr);
    EXPECT_EQ(seller->kind, "bpmn:pool");
    EXPECT_EQ(seller->name, "Seller");
    EXPECT_EQ(fact_of(c->facts, "initiator"), (std::vector<std::string> { participants[1] }));
    EXPECT_EQ(find_fact(c->facts, "initiator")->value_kind, FactValueKind::Element);
    const auto& include = r.model.views.begin()->include;
    EXPECT_EQ(std::count(include.begin(), include.end(), seller->id), 0);
    // A line drawn to the inner task is drawn to the choreography.
    EXPECT_EQ(line(r.model, "f")->target.element, c->id);
}

TEST(DrawioBpmn, GivesAnEventSubProcessItsStartEvent)
{
    const std::string xml = drawio_page(vertex("e", "Cancel",
        std::string(kBpmnTask) + "bpmnShapeType=subprocess;outline=eventNonint;symbol=message;", 0,
        0, 200, 120));
    ImportResult r = import_drawio(xml);
    const Element* sub = cell(r.model, "e");
    ASSERT_NE(sub, nullptr);
    EXPECT_EQ(sub->kind, "bpmn:eventsubprocess");
    const Element* start = nullptr;
    for (const auto& el : r.model.elements) {
        if (el.parent == sub->id) {
            start = &el;
        }
    }
    ASSERT_NE(start, nullptr);
    EXPECT_EQ(start->kind, "bpmn:start");
    EXPECT_EQ(fact_of(start->facts, "trigger"), (std::vector<std::string> { "message" }));
    EXPECT_EQ(fact_of(start->facts, "interrupting"), (std::vector<std::string> { "false" }));
}

TEST(DrawioBpmn, WritesWhatItReadsAsDslThatReadsBack)
{
    const std::string band = "shape=mxgraph.basic.rect;html=1;whiteSpace=wrap;";
    const std::string inside = "<mxCell id=\"b\" value=\"\" style=\""
        + bpmn_event("boundNonint", "timer")
        + "\" vertex=\"1\" parent=\"t\"><mxGeometry x=\"1\" y=\"1\" width=\"30\" height=\"30\" "
          "relative=\"1\" "
          "as=\"geometry\"><mxPoint x=\"-40\" y=\"-15\" as=\"offset\"/></mxGeometry></mxCell>";
    const std::string xml = drawio_page(vertex("p", "Buyer", "swimlane;html=1;", 0, 600, 400, 100)
        + vertex("t", "Pay", std::string(kBpmnTask) + "taskMarker=user;isLoopMultiSeq=1;", 100, 100,
            120, 80)
        + inside
        + vertex("g", "",
            "shape=mxgraph.bpmn.gateway2;html=1;outline=none;symbol=none;gwType=exclusive;", 300,
            100, 50, 50)
        + vertex("d", "Order [paid]", "shape=mxgraph.bpmn.data2;html=1;", 100, 300, 40, 60)
        + vertex("c", "",
            "rounded=1;whiteSpace=wrap;html=1;childLayout=stackLayout;horizontalStack=0;", 400, 300,
            120, 120)
        + vertex("c1", "Seller", band + "fillColor=#C0C0C0;", 0, 0, 120, 20, "c")
        + vertex("c2", "Ship", kBpmnTask, 0, 20, 120, 80, "c")
        + vertex("c3", "Buyer", band, 0, 100, 120, 20, "c") + edge("f", "", kBpmnFlow, "t", "g")
        + edge(
            "ok", "big", std::string(kBpmnFlow) + "startArrow=diamondThin;startFill=0;", "g", "c2")
        + edge("da", "", "dashed=1;endArrow=open;html=1;", "d", "t"));
    ImportResult r = import_drawio(xml);
    const std::string text = dsl::print(r.model);
    SCOPED_TRACE(text);
    auto back = dsl::parse(text);
    // Until the bpmn library declares its kinds, they and their facts are only warned about.
    for (const auto& d : back.diagnostics) {
        EXPECT_EQ(d.severity, dsl::Severity::Warning) << d.message;
    }
    EXPECT_EQ(dsl::print(back.model), text);
    for (const char* id : { "t", "b", "d", "c" }) {
        const Element* read = cell(back.model, id);
        ASSERT_NE(read, nullptr) << id;
        EXPECT_EQ(read->kind, cell(r.model, id)->kind) << id;
        // Until then, too, an element-valued fact reads back as words: compare names and values.
        auto plain = [](const Facts& facts) {
            std::vector<std::pair<std::string, std::vector<std::string>>> out;
            for (const Fact& f : facts) {
                out.emplace_back(f.name, f.values);
            }
            return out;
        };
        EXPECT_EQ(plain(read->facts), plain(cell(r.model, id)->facts)) << id;
        EXPECT_EQ(read->on, cell(r.model, id)->on) << id;
    }
    EXPECT_EQ(line(back.model, "ok")->facts, line(r.model, "ok")->facts);
}

TEST(DrawioBpmn, MadeUpElementsTakeNoCellsIdAndAreNotExported)
{
    // Cells whose ids are the ones the import would make up for a start event and a party.
    const std::string band = "shape=mxgraph.basic.rect;html=1;whiteSpace=wrap;";
    const std::string xml = drawio_page(
        vertex("e", "Cancel",
            std::string(kBpmnTask) + "bpmnShapeType=subprocess;outline=eventInt;symbol=error;", 0,
            0, 200, 120)
        + vertex("e#start", "Mine", "rounded=1;", 300, 0, 80, 40)
        + vertex("party:Seller", "Seller", "rounded=1;", 300, 100, 80, 40)
        + vertex("c", "",
            "rounded=1;whiteSpace=wrap;html=1;childLayout=stackLayout;horizontalStack=0;", 0, 300,
            120, 120)
        + vertex("c1", "Seller", band + "fillColor=#C0C0C0;", 0, 0, 120, 20, "c")
        + vertex("c2", "Ship", kBpmnTask, 0, 20, 120, 80, "c")
        + vertex("c3", "Buyer", band, 0, 100, 120, 20, "c"));
    ImportResult r = import_drawio(xml);
    const Element* mine = cell(r.model, "e#start");
    ASSERT_NE(mine, nullptr);
    EXPECT_EQ(mine->name, "Mine");
    const Element* start = nullptr;
    for (const auto& el : r.model.elements) {
        if (el.parent == cell(r.model, "e")->id) {
            start = &el;
        }
    }
    ASSERT_NE(start, nullptr);
    EXPECT_NE(start->id, mine->id);
    EXPECT_EQ(start->kind, "bpmn:start");
    const std::vector<std::string> parties = fact_of(cell(r.model, "c")->facts, "party");
    ASSERT_EQ(parties.size(), 2u);
    EXPECT_NE(parties[0], cell(r.model, "party:Seller")->id);
    EXPECT_EQ(r.model.elements.find(parties[0])->kind, "bpmn:pool");
    // Each shape in the view once.
    const auto& include = r.model.views.begin()->include;
    EXPECT_EQ(std::set<std::string>(include.begin(), include.end()).size(), include.size());

    // draw.io draws the start event as its event sub-process's corner marker: no shape of its own.
    auto view = dd::test::ok(resolve_view(r.model, r.model.views.begin()->id));
    auto g = dd::test::ok(layout(view, create_measure()));
    const std::string drawio
        = export_drawio(r.model, { DrawioPage { r.model.views.begin()->id, g.nodes, g.edges } });
    EXPECT_EQ(drawio.find("id=\"" + start->id + "\""), std::string::npos);
    EXPECT_NE(drawio.find("Mine"), std::string::npos);
}

TEST(DrawioBpmn, KeepsAConditionsSpotAndExportsItAsTheLinesText)
{
    const std::string cond = "<mxCell id=\"ok\" value=\"big\" style=\"" + std::string(kBpmnFlow)
        + "startArrow=diamondThin;startFill=0;\" edge=\"1\" parent=\"1\" source=\"g\" "
          "target=\"t\"><mxGeometry x=\"-0.5\" "
          "y=\"10\" relative=\"1\" as=\"geometry\"><mxPoint x=\"4\" y=\"6\" "
          "as=\"offset\"/></mxGeometry></mxCell>";
    const std::string xml = drawio_page(
        vertex("g", "",
            "shape=mxgraph.bpmn.gateway2;html=1;outline=none;symbol=none;gwType=exclusive;", 0, 0,
            50, 50)
        + vertex("t", "Ship", kBpmnTask, 200, 0, 120, 80)
        + vertex("e", "Cancel",
            std::string(kBpmnTask) + "bpmnShapeType=subprocess;outline=eventInt;symbol=error;", 0,
            200, 200, 120)
        + cond);
    ImportResult r = import_drawio(xml);
    const Model as_seen = test::as_drawn(r.model);
    const Relationship* ok = line(as_seen, "ok");
    ASSERT_TRUE(ok && ok->style);
    EXPECT_EQ(ok->label, std::optional<std::string>("big"));
    EXPECT_EQ(ok->style->find("labelAt") ? *ok->style->find("labelAt") : "", "-0.5,10");
    EXPECT_EQ(ok->style->find("labelOffset") ? *ok->style->find("labelOffset") : "", "4,6");
    const Element* sub = cell(as_seen, "e");
    const Element* start = nullptr;
    for (const auto& el : as_seen.elements) {
        if (el.parent == sub->id) {
            start = &el;
        }
    }
    ASSERT_NE(start, nullptr);

    // The start event prints and reads back with its mark.
    auto back = dsl::parse(dsl::print(r.model));
    for (const auto& d : back.diagnostics) {
        EXPECT_EQ(d.severity, dsl::Severity::Warning) << d.message;
    }
    const Element* start_back = back.model.elements.find(start->id);
    ASSERT_NE(start_back, nullptr);
    EXPECT_EQ(start_back->properties.find(kDrawioDerivedProperty)
            ? *start_back->properties.find(kDrawioDerivedProperty)
            : "",
        "1");

    auto drawio_of = [](const Model& m) {
        auto view = dd::test::ok(resolve_view(m, m.views.begin()->id));
        auto g = dd::test::ok(layout(view, create_measure()));
        return export_drawio(m, { DrawioPage { m.views.begin()->id, g.nodes, g.edges } });
    };
    const std::string drawio = drawio_of(r.model);
    EXPECT_NE(drawio.find("value=\"big\""), std::string::npos) << drawio;
    EXPECT_EQ(drawio.find("id=\"" + start->id + "\""), std::string::npos);

    // A line drawn to the start event gives it a shape of its own, so the line has an end.
    Model with_line = r.model;
    with_line.relationships.set("to_start",
        make_relationship("to_start", Endpoint { cell(as_seen, "t")->id, std::nullopt },
            Endpoint { start->id, std::nullopt }));
    const std::string drawn = drawio_of(with_line);
    EXPECT_NE(drawn.find("id=\"" + start->id + "\""), std::string::npos);
    // Read back, the sub-process holds that one start event, not another made for its marker.
    ImportResult again = import_drawio(drawn);
    const Model again_drawn = test::as_drawn(again.model);
    const Element* sub_again = nullptr;
    for (const auto& el : again_drawn.elements) {
        if (el.kind == "bpmn:eventsubprocess") {
            sub_again = &el;
        }
    }
    ASSERT_NE(sub_again, nullptr);
    int starts = 0;
    for (const auto& el : again_drawn.elements) {
        if (el.parent == sub_again->id && el.kind == "bpmn:start") {
            ++starts;
        }
    }
    EXPECT_EQ(starts, 1) << drawn;
}

TEST(DrawioBpmn, APageThatBorrowsOnlyAnEndEventIsNotBpmn)
{
    // draw.io's UML activity template: partitions, plain actions and BPMN's terminate end event.
    const std::string xml
        = drawio_page(vertex("p", "Lane 1", "swimlane;html=1;startSize=20;", 0, 0, 300, 400)
            + vertex("a", "Act", "rounded=1;whiteSpace=wrap;html=1;", 40, 40, 120, 40, "p")
            + vertex("f", "", bpmn_event("end", "terminate"), 80, 300, 30, 30, "p"));
    ImportResult r = import_drawio(xml);
    EXPECT_FALSE(cell(r.model, "p")->kind.starts_with("bpmn:"));
    EXPECT_EQ(cell(r.model, "f")->kind, "bpmn:end");
}

} // namespace drawio_bpmn_import_test
