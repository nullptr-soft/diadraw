// draw.io's sequence diagrams: lifelines and the messages between them, routed as draw.io routes
// them, written back, and a page of only a sequence diagram read as a scenario.

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/io/import.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/display_list.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"
#include "io_test_helpers.hpp"

namespace drawio_sequence_test {

using namespace dd;
using namespace dd::io;
using test::io_helpers::drawio_page;
using test::io_helpers::edge_label;
using test::io_helpers::line;
using test::io_helpers::text_y;
using test::io_helpers::vertex;

namespace {

    // draw.io's fig5: a UML sequence diagram. Lifelines (one an actor) hold activation bars; the
    // messages use sequenceEdgeStyle, with fixed ends (entryDy=5), a stale waypoint, a self-call
    // whose points are in its lifeline's coordinates, and labels placed along the line. Its
    // caption, which no scenario has, keeps the page as drawn.
    const char* kSequence = R"(<mxfile><diagram name="Page-1"><mxGraphModel>
<root>
        <mxCell id="0" />
        <mxCell id="1" parent="0" />
        <mxCell id="caption" value="Fig. 5" style="text;" vertex="1" parent="1"><mxGeometry x="0" y="0" width="60" height="20" as="geometry" /></mxCell>
        <mxCell id="P3U-mCGFSPQ3Qx7CZUNc-1" parent="1" style="shape=umlLifeline;perimeter=lifelinePerimeter;whiteSpace=wrap;html=1;container=1;dropTarget=0;collapsible=0;recursiveResize=0;outlineConnect=0;portConstraint=eastwest;newEdgeStyle={&quot;edgeStyle&quot;:&quot;sequenceEdgeStyle&quot;,&quot;libavoidRouting&quot;:0,&quot;curved&quot;:0,&quot;rounded&quot;:0};" value=":Object" vertex="1">
          <mxGeometry height="300" width="100" x="170" y="80" as="geometry" />
        </mxCell>
        <mxCell id="P3U-mCGFSPQ3Qx7CZUNc-7" parent="P3U-mCGFSPQ3Qx7CZUNc-1" style="html=1;points=[[0,0,0,0,5],[0,1,0,0,-5],[1,0,0,0,5],[1,1,0,0,-5]];perimeter=orthogonalPerimeter;outlineConnect=0;targetShapes=umlLifeline;portConstraint=eastwest;newEdgeStyle={&quot;edgeStyle&quot;:&quot;sequenceEdgeStyle&quot;,&quot;libavoidRouting&quot;:0,&quot;curved&quot;:0,&quot;rounded&quot;:0};" value="" vertex="1">
          <mxGeometry height="220" width="10" x="45" y="70" as="geometry" />
        </mxCell>
        <mxCell id="P3U-mCGFSPQ3Qx7CZUNc-10" parent="P3U-mCGFSPQ3Qx7CZUNc-1" style="html=1;points=[[0,0,0,0,5],[0,1,0,0,-5],[1,0,0,0,5],[1,1,0,0,-5]];perimeter=orthogonalPerimeter;outlineConnect=0;targetShapes=umlLifeline;portConstraint=eastwest;newEdgeStyle={&quot;edgeStyle&quot;:&quot;sequenceEdgeStyle&quot;,&quot;libavoidRouting&quot;:0,&quot;curved&quot;:0,&quot;rounded&quot;:0};" value="" vertex="1">
          <mxGeometry height="40" width="10" x="55" y="170" as="geometry" />
        </mxCell>
        <mxCell id="P3U-mCGFSPQ3Qx7CZUNc-11" edge="1" parent="P3U-mCGFSPQ3Qx7CZUNc-1" source="P3U-mCGFSPQ3Qx7CZUNc-7" style="html=1;align=left;spacingLeft=2;endArrow=block;edgeStyle=sequenceEdgeStyle;libavoidRouting=0;curved=0;rounded=0;defaultLabelBackgroundColor=page;labelPadding=0 4;" target="P3U-mCGFSPQ3Qx7CZUNc-10" value="self call">
          <mxGeometry relative="1" y="5" as="geometry">
            <mxPoint as="offset" />
            <Array as="points">
              <mxPoint x="85.00000000000011" y="149.9999999999999" />
              <mxPoint x="85.00000000000011" y="179.9999999999999" />
            </Array>
            <mxPoint x="70" y="150" as="sourcePoint" />
          </mxGeometry>
        </mxCell>
        <mxCell id="P3U-mCGFSPQ3Qx7CZUNc-2" parent="1" style="shape=umlLifeline;perimeter=lifelinePerimeter;whiteSpace=wrap;html=1;container=1;dropTarget=0;collapsible=0;recursiveResize=0;outlineConnect=0;portConstraint=eastwest;newEdgeStyle={&quot;edgeStyle&quot;:&quot;sequenceEdgeStyle&quot;,&quot;libavoidRouting&quot;:0,&quot;curved&quot;:0,&quot;rounded&quot;:0};participant=umlActor;" value="" vertex="1">
          <mxGeometry height="300" width="20" x="90" y="80" as="geometry" />
        </mxCell>
        <mxCell id="P3U-mCGFSPQ3Qx7CZUNc-3" parent="1" style="shape=umlLifeline;perimeter=lifelinePerimeter;whiteSpace=wrap;html=1;container=1;dropTarget=0;collapsible=0;recursiveResize=0;outlineConnect=0;portConstraint=eastwest;newEdgeStyle={&quot;edgeStyle&quot;:&quot;sequenceEdgeStyle&quot;,&quot;libavoidRouting&quot;:0,&quot;curved&quot;:0,&quot;rounded&quot;:0};" value=":Object" vertex="1">
          <mxGeometry height="310" width="100" x="330" y="80" as="geometry" />
        </mxCell>
        <mxCell id="P3U-mCGFSPQ3Qx7CZUNc-12" parent="P3U-mCGFSPQ3Qx7CZUNc-3" style="html=1;points=[[0,0,0,0,5],[0,1,0,0,-5],[1,0,0,0,5],[1,1,0,0,-5]];perimeter=orthogonalPerimeter;outlineConnect=0;targetShapes=umlLifeline;portConstraint=eastwest;newEdgeStyle={&quot;edgeStyle&quot;:&quot;sequenceEdgeStyle&quot;,&quot;libavoidRouting&quot;:0,&quot;curved&quot;:0,&quot;rounded&quot;:0};" value="" vertex="1">
          <mxGeometry height="50" width="10" x="45" y="230" as="geometry" />
        </mxCell>
        <mxCell id="P3U-mCGFSPQ3Qx7CZUNc-8" edge="1" parent="1" source="P3U-mCGFSPQ3Qx7CZUNc-2" style="html=1;verticalAlign=bottom;endArrow=block;edgeStyle=sequenceEdgeStyle;libavoidRouting=0;curved=0;rounded=0;entryX=0;entryY=0;entryDx=0;entryDy=5;defaultLabelBackgroundColor=page;labelPadding=0 4;" target="P3U-mCGFSPQ3Qx7CZUNc-7" value="dispatch">
          <mxGeometry relative="1" x="0.1861" as="geometry">
            <Array as="points">
              <mxPoint x="167.5" y="155" />
            </Array>
            <mxPoint x="120" y="155" as="sourcePoint" />
          </mxGeometry>
        </mxCell>
        <mxCell id="P3U-mCGFSPQ3Qx7CZUNc-9" edge="1" parent="1" source="P3U-mCGFSPQ3Qx7CZUNc-7" style="html=1;verticalAlign=bottom;endArrow=open;dashed=1;endSize=8;edgeStyle=sequenceEdgeStyle;libavoidRouting=0;curved=0;rounded=0;exitX=0;exitY=1;exitDx=0;exitDy=-5;defaultLabelBackgroundColor=page;labelPadding=0 4;" target="P3U-mCGFSPQ3Qx7CZUNc-2" value="return">
          <mxGeometry relative="1" x="-0.1688" as="geometry">
            <Array as="points">
              <mxPoint x="167.5" y="225" />
            </Array>
            <mxPoint x="120" y="225" as="targetPoint" />
          </mxGeometry>
        </mxCell>
        <mxCell id="P3U-mCGFSPQ3Qx7CZUNc-13" edge="1" parent="1" source="P3U-mCGFSPQ3Qx7CZUNc-7" style="html=1;verticalAlign=bottom;startArrow=oval;endArrow=block;startSize=8;edgeStyle=sequenceEdgeStyle;libavoidRouting=0;curved=0;rounded=0;entryX=0;entryY=0;entryDx=0;entryDy=5;defaultLabelBackgroundColor=page;labelPadding=0 4;" target="P3U-mCGFSPQ3Qx7CZUNc-12" value="dispatch">
          <mxGeometry relative="1" x="0.44" as="geometry">
            <Array as="points">
              <mxPoint x="332.5000000000001" y="314.9999999999999" />
            </Array>
            <mxPoint x="290" y="315" as="sourcePoint" />
          </mxGeometry>
        </mxCell>
      </root>
</mxGraphModel></diagram></mxfile>)";

    const RouteHint* route_of(const View& view, const std::string& relationship)
    {
        for (const auto& h : view.hints) {
            if (const auto* r = std::get_if<RouteHint>(&h); r && r->relationship == relationship) {
                return r;
            }
        }
        return nullptr;
    }

} // namespace

TEST(Drawio, ImportsLifelinesWithAHeadAndADashedLine)
{
    ImportResult r = import_drawio(kSequence);
    const Model drawn = test::as_drawn(r.model);
    const Element* object = drawn.elements.find("Object");
    const Element* actor = drawn.elements.find("umlLifeline");
    ASSERT_TRUE(object && actor);
    EXPECT_EQ(object->shape, std::optional<std::string>("lifeline"));
    EXPECT_EQ(actor->shape, std::optional<std::string>("lifeline"));
    ASSERT_TRUE(actor->style && actor->style->find("participant"));
    EXPECT_EQ(*actor->style->find("participant"), "umlActor");

    auto view = dd::test::ok(resolve_view(r.model, "Page_1"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const std::string svg = render_svg(view, geometry);
    const std::string lifeline = dd::test::item_svg(svg, "dd-node", "Object");
    // The 40 deep head with the name in it, and a dashed line from under it to the bottom.
    EXPECT_NE(lifeline.find("<path d=\"M220,120 V380\" fill=\"none\""), std::string::npos)
        << lifeline;
    EXPECT_NE(lifeline.find("stroke-dasharray=\"3 3\""), std::string::npos) << lifeline;
    EXPECT_NE(
        lifeline.find("<rect x=\"170\" y=\"80\" width=\"100\" height=\"40\""), std::string::npos)
        << lifeline;
    EXPECT_NE(lifeline.find(">:Object</text>"), std::string::npos) << lifeline;
    EXPECT_LT(std::abs(text_y(lifeline, ":Object") - 100), 8) << lifeline;
    // The actor's head is a stick figure, not a box.
    const std::string figure = dd::test::item_svg(svg, "dd-node", "umlLifeline");
    EXPECT_NE(figure.find("<circle"), std::string::npos) << figure;
    EXPECT_NE(figure.find("<path d=\"M100,120 V380\""), std::string::npos) << figure;
    EXPECT_EQ(figure.find("height=\"40\""), std::string::npos) << figure;
    // Lifelines go behind their activation bars, and the native canvases read the dashes.
    EXPECT_LT(svg.find("data-id=\"Object\""), svg.find("data-id=\"Object.shape_\""));
    auto list = draw::display_list_from_svg(svg);
    ASSERT_TRUE(list);
    bool dashed_line = false;
    for (const auto& item : list->items) {
        if (item.kind == draw::Item::Path && item.owner == "Object" && !item.paint.dash.empty()) {
            dashed_line = true;
        }
    }
    EXPECT_TRUE(dashed_line);
}

TEST(Drawio, RoutesSequenceMessagesAsDrawioDoes)
{
    ImportResult r = import_drawio(kSequence);
    const View& v = *r.model.views.find("Page_1");
    // Fractions of the bars and lifelines, so the messages stay on them when they move.
    const RouteHint* call = route_of(v, "umlLifeline_shape_");
    ASSERT_NE(call, nullptr);
    EXPECT_TRUE(call->points.empty());
    EXPECT_EQ(call->exit, (Point { 0.5, 0.25 }));
    EXPECT_EQ(call->entry, (Point { 0, 0.0227 }));

    auto view = dd::test::ok(resolve_view(r.model, "Page_1"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    auto points = [&](const std::string& id) {
        const EdgeRoute* route = geometry.edges.find(id);
        std::vector<std::pair<double, double>> out;
        if (route) {
            for (const auto& p : route->points) {
                out.emplace_back(std::round(p.x * 10) / 10, std::round(p.y * 10) / 10);
            }
        }
        return out;
    };
    using Points = std::vector<std::pair<double, double>>;
    // (The ends are kept as fractions to four places, so they land within a hundredth of a pixel.)
    // From the actor's line to the bar's fixed point 5 below its top, straight across.
    EXPECT_EQ(points("umlLifeline_shape_"), (Points { { 100, 155 }, { 215, 155 } }));
    // The return leaves 5 above the bar's bottom; its stale waypoint (y 225) does not count.
    EXPECT_EQ(points("shape__umlLifeline"), (Points { { 215, 365 }, { 100, 365 } }));
    // To the other lifeline's bar, from the side of this one facing it.
    EXPECT_EQ(points("shape__shape_"), (Points { { 225, 315 }, { 375, 315 } }));
    // The self-call: a loop out to the right, its waypoints moved by its lifeline's position.
    EXPECT_EQ(points("shape__shape_2"),
        (Points { { 225, 230 }, { 255, 230 }, { 255, 260 }, { 235, 260 } }));

    // Labels where draw.io puts them: above the line (verticalAlign=bottom), at their spot along
    // it.
    const EdgeRoute* dispatch = geometry.edges.find("umlLifeline_shape_");
    ASSERT_TRUE(dispatch && dispatch->label);
    EXPECT_NEAR(dispatch->label->x + dispatch->label->width / 2, 168.2, 0.1);
    EXPECT_NEAR(dispatch->label->y + dispatch->label->height, 153, 0.01);
    const EdgeRoute* back = geometry.edges.find("shape__umlLifeline");
    ASSERT_TRUE(back && back->label);
    EXPECT_NEAR(back->label->x + back->label->width / 2, 167.2, 0.1);
    // "self call" starts right of the loop's middle leg (align=left, 5 px off the line).
    const EdgeRoute* self = geometry.edges.find("shape__shape_2");
    ASSERT_TRUE(self && self->label);
    EXPECT_EQ(self->label->x, 262);
    EXPECT_NEAR(self->label->y + self->label->height / 2, 240, 0.01);

    // The oval start of the second dispatch is drawn.
    const std::string svg = render_svg(view, geometry);
    const std::string second = dd::test::item_svg(svg, "dd-edge", "shape__shape_");
    EXPECT_NE(second.find("marker-start=\"url(#dd-m-oval-f-"), std::string::npos) << second;
}

TEST(Drawio, RoutesSequenceMessagesWithoutFixedEnds)
{
    // Both ends float: the waypoint gives the y, kept where both ends reach. Without one it is
    // halfway between the centres. More than one waypoint is a hand-drawn route, kept as it is.
    // (The caption keeps the page as drawn, not a scenario.)
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="caption" value="Caption" style="text;" vertex="1" parent="1"><mxGeometry x="400" y="0" width="60" height="20" as="geometry"/></mxCell>
    <mxCell id="a" value="A" vertex="1" parent="1" style="shape=umlLifeline;perimeter=lifelinePerimeter;container=1;">
      <mxGeometry x="0" y="0" width="100" height="300" as="geometry"/></mxCell>
    <mxCell id="b" value="B" vertex="1" parent="1" style="shape=umlLifeline;perimeter=lifelinePerimeter;container=1;size=60;">
      <mxGeometry x="200" y="0" width="100" height="200" as="geometry"/></mxCell>
    <mxCell id="m1" value="one" edge="1" parent="1" source="a" target="b" style="edgeStyle=sequenceEdgeStyle;">
      <mxGeometry relative="1" as="geometry"><Array as="points"><mxPoint x="150" y="100"/></Array></mxGeometry></mxCell>
    <mxCell id="m2" value="two" edge="1" parent="1" source="a" target="b" style="edgeStyle=sequenceEdgeStyle;">
      <mxGeometry relative="1" as="geometry"><Array as="points"><mxPoint x="150" y="250"/></Array></mxGeometry></mxCell>
    <mxCell id="m3" value="three" edge="1" parent="1" source="b" target="a" style="edgeStyle=sequenceEdgeStyle;">
      <mxGeometry relative="1" as="geometry"/></mxCell>
    <mxCell id="m4" value="four" edge="1" parent="1" source="a" target="b" style="edgeStyle=sequenceEdgeStyle;">
      <mxGeometry relative="1" as="geometry"><Array as="points"><mxPoint x="120" y="80"/><mxPoint x="180" y="90"/></Array></mxGeometry></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    ImportResult r = import_drawio(xml);
    const View& v = *r.model.views.find("Main");
    const RouteHint* one = route_of(v, "A->B");
    ASSERT_NE(one, nullptr);
    EXPECT_EQ(one->exit, (Point { 0.5, 0.3333 }));
    EXPECT_EQ(one->entry, (Point { 0.5, 0.5 }));
    // Below B's bottom: clamped to it.
    const RouteHint* two = route_of(v, "A->B#2");
    ASSERT_NE(two, nullptr);
    EXPECT_EQ(two->exit, (Point { 0.5, 0.6667 }));
    EXPECT_EQ(two->entry, (Point { 0.5, 1 }));
    // Halfway between the centres (150 and 100).
    const RouteHint* three = route_of(v, "B->A");
    ASSERT_NE(three, nullptr);
    EXPECT_EQ(three->exit, (Point { 0.5, 0.625 }));
    EXPECT_EQ(three->entry, (Point { 0.5, 0.4167 }));
    const RouteHint* four = route_of(v, "A->B#3");
    ASSERT_NE(four, nullptr);
    EXPECT_EQ(four->points, (std::vector<Point> { { 120, 80 }, { 180, 90 } }));
    EXPECT_FALSE(four->exit);
    // In the text, the three lines from A to B are named after their labels, and the routes name
    // them: `route A -> B` would not say which. The one line from B to A stays by its ends.
    const std::string text = dsl::print(r.model);
    for (const char* line :
        { "one = A -> B \"one\"", "two = A -> B \"two\"", "four = A -> B \"four\"", "route one ",
            "route two ", "route four ", "route B -> A " }) {
        EXPECT_NE(text.find(line), std::string::npos) << line << "\n" << text;
    }
    EXPECT_EQ(text.find(" #"), std::string::npos) << text;
    const dsl::ParseResult back = dsl::parse(text);
    EXPECT_TRUE(back.diagnostics.empty()) << back.diagnostics[0].message;
    EXPECT_EQ(back.model.views.find("Main")->hints.size(), v.hints.size());
}

TEST(Drawio, RoutesPinnedSelfAndOutOfReachMessages)
{
    // Bars on lifeline A (x 0) and B (x 200); the routes come back as fractions of the bars.
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="A" value="A" vertex="1" parent="1" style="shape=umlLifeline;container=1;">
      <mxGeometry x="0" y="0" width="100" height="300" as="geometry"/></mxCell>
    <mxCell id="B" value="B" vertex="1" parent="1" style="shape=umlLifeline;container=1;">
      <mxGeometry x="200" y="0" width="100" height="300" as="geometry"/></mxCell>
    <mxCell id="a1" value="a1" vertex="1" parent="A" style="perimeter=orthogonalPerimeter;">
      <mxGeometry x="45" y="50" width="10" height="100" as="geometry"/></mxCell>
    <mxCell id="a2" value="a2" vertex="1" parent="A" style="perimeter=orthogonalPerimeter;">
      <mxGeometry x="55" y="90" width="10" height="30" as="geometry"/></mxCell>
    <mxCell id="c1" value="c1" vertex="1" parent="A" style="perimeter=orthogonalPerimeter;">
      <mxGeometry x="45" y="20" width="10" height="20" as="geometry"/></mxCell>
    <mxCell id="b1" value="b1" vertex="1" parent="B" style="perimeter=orthogonalPerimeter;">
      <mxGeometry x="45" y="150" width="10" height="50" as="geometry"/></mxCell>
    <mxCell id="both" value="both" edge="1" parent="1" source="a1" target="b1"
      style="edgeStyle=sequenceEdgeStyle;exitX=1;exitY=0;exitDy=10;entryX=0;entryY=0;entryDy=10;">
      <mxGeometry x="0.5" y="1e300" relative="1" as="geometry"/></mxCell>
    <mxCell id="reach" value="reach" edge="1" parent="1" source="a1" target="b1"
      style="edgeStyle=sequenceEdgeStyle;entryX=0;entryY=1;">
      <mxGeometry relative="1" as="geometry"/></mxCell>
    <mxCell id="apart" value="apart" edge="1" parent="1" source="c1" target="b1" style="edgeStyle=sequenceEdgeStyle;">
      <mxGeometry relative="1" as="geometry"/></mxCell>
    <mxCell id="self" value="self" edge="1" parent="1" source="a1" target="a2" style="edgeStyle=sequenceEdgeStyle;">
      <mxGeometry relative="1" as="geometry"/></mxCell>
    <mxCell id="pinned" value="pinned" edge="1" parent="A" source="a1" target="a2"
      style="edgeStyle=sequenceEdgeStyle;entryX=1;entryY=0;entryDy=5;">
      <mxGeometry relative="1" as="geometry"><Array as="points"><mxPoint x="90" y="70"/></Array></mxGeometry></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    ImportResult r = import_drawio(xml);
    const Model drawn = test::as_drawn(r.model);
    const View& v = *r.model.views.find("Main");
    auto route = [&](const std::string& drawio_id) -> const RouteHint* {
        for (const auto& rel : drawn.relationships) {
            if (const std::string* id = rel.properties.find("drawio.id"); id && *id == drawio_id) {
                return route_of(v, rel.id);
            }
        }
        return nullptr;
    };
    auto check = [&](const std::string& id, std::vector<Point> via, Point exit, Point entry) {
        const RouteHint* h = route(id);
        ASSERT_NE(h, nullptr) << id;
        EXPECT_EQ(h->points, via) << id;
        EXPECT_EQ(h->exit, exit) << id;
        EXPECT_EQ(h->entry, entry) << id;
    };
    // Both ends pinned: the pins are the message.
    check("both", { }, { 1, 0.1 }, { 0, 0.2 });
    // A pin out of the other end's reach: a straight line from that end's nearest point.
    check("reach", { }, { 1, 1 }, { 0, 1 });
    // Ends that share no y: a straight line between them.
    check("apart", { }, { 1, 1 }, { 0, 0 });
    // A self-call without waypoints leaves at the bar's middle and comes back 30 lower, 30 out.
    check("self", { { 85, 100 }, { 85, 130 } }, { 1, 0.5 }, { 1, 1 });
    // A pinned target gives the loop's return; the waypoint (in A's coordinates) its way out.
    check("pinned", { { 90, 70 }, { 90, 95 } }, { 1, 0.2 }, { 1, 0.1667 });

    // A huge label y is bounded on import, so the spot along the line survives.
    const Relationship* both = nullptr;
    for (const auto& rel : drawn.relationships) {
        if (const std::string* id = rel.properties.find("drawio.id"); id && *id == "both") {
            both = &rel;
        }
    }
    ASSERT_TRUE(both && both->style);
    auto anchor = label_anchor_of(both->style);
    ASSERT_TRUE(anchor);
    EXPECT_EQ(anchor->along, 0.5);
    EXPECT_EQ(anchor->away, 1e6);
}

TEST(Drawio, ReadsABadLifelineSizeAsDrawiosDefault)
{
    // A negative or unreadable head size is 40 for the messages as for the drawing. (The caption
    // keeps the page as drawn, not a scenario.)
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="caption" value="Caption" style="text;" vertex="1" parent="1"><mxGeometry x="400" y="0" width="60" height="20" as="geometry"/></mxCell>
    <mxCell id="l" value="L" vertex="1" parent="1" style="shape=umlLifeline;size=-5;">
      <mxGeometry x="0" y="0" width="100" height="300" as="geometry"/></mxCell>
    <mxCell id="m" value="M" vertex="1" parent="1" style="shape=umlLifeline;size=abc;">
      <mxGeometry x="200" y="0" width="100" height="300" as="geometry"/></mxCell>
    <mxCell id="e" value="early" edge="1" parent="1" source="l" target="m" style="edgeStyle=sequenceEdgeStyle;">
      <mxGeometry relative="1" as="geometry"><Array as="points"><mxPoint x="150" y="10"/></Array></mxGeometry></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    ImportResult r = import_drawio(xml);
    const RouteHint* h = route_of(*r.model.views.find("Main"), "L->M");
    ASSERT_NE(h, nullptr);
    EXPECT_EQ(h->exit, (Point { 0.5, 0.1333 }));
    EXPECT_EQ(h->entry, (Point { 0.5, 0.1333 }));
    auto view = dd::test::ok(resolve_view(r.model, "Main"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const std::string svg = render_svg(view, geometry);
    EXPECT_NE(dd::test::item_svg(svg, "dd-node", "L").find("width=\"100\" height=\"40\""),
        std::string::npos)
        << svg;
    EXPECT_NE(dd::test::item_svg(svg, "dd-node", "M").find("width=\"100\" height=\"40\""),
        std::string::npos)
        << svg;
}

TEST(Drawio, DrawsADashedLifelineWithOneDashPattern)
{
    // dashed=1 dashes the head and the line through the paint; the line takes no second pattern,
    // which would make the SVG invalid.
    auto r = dsl::parse(R"(theme drawio
model {
  a = process "A" prop "drawio.id" "d1"
  b = process "B" prop "drawio.id" "d2"
}
view v {
  include *
  layout fixed
  pin a at 0, 0 size 100, 300
  pin b at 200, 0 size 100, 300
}
style a { shape lifeline dashed true }
style b { shape lifeline lifelineDashed false }
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
    auto view = dd::test::ok(resolve_view(r.model, "v"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const std::string svg = render_svg(view, geometry);
    const std::string a = dd::test::item_svg(svg, "dd-node", "a");
    const auto line = a.find("<path d=\"M50,40 V300\"");
    ASSERT_NE(line, std::string::npos) << a;
    const std::string path = a.substr(line, a.find("/>", line) - line);
    const auto first = path.find("stroke-dasharray=");
    ASSERT_NE(first, std::string::npos) << path;
    EXPECT_EQ(path.find("stroke-dasharray=", first + 1), std::string::npos) << path;
    // lifelineDashed=0 draws the line solid.
    const std::string b = dd::test::item_svg(svg, "dd-node", "b");
    EXPECT_NE(b.find("<path d=\"M250,40 V300\""), std::string::npos) << b;
    EXPECT_EQ(b.find("stroke-dasharray"), std::string::npos) << b;
}

TEST(Drawio, ExportsLifelinesAndMessagesBackToDrawio)
{
    // DSL lifelines go out as umlLifeline; a straight message keeps its y in one waypoint and its
    // label's spot in its geometry, so draw.io draws it where it was.
    auto r = dsl::parse(R"(theme drawio
model {
  a = process "A" prop "drawio.id" "d1"
  b = process "B" prop "drawio.id" "d2"
  caption = process "Caption" prop "drawio.id" "d4"
  a_b = a -> b "call" prop "drawio.id" "d3"
}
view v {
  include *
  layout fixed
  pin a at 0, 0 size 100, 300
  pin b at 200, 0 size 100, 300
  pin caption at 400, 0 size 80, 40
  route a -> b from 0.5, 0.5 to 0.5, 0.5
}
style a { shape lifeline participant umlActor }
style b { shape lifeline }
style a_b { edgeStyle sequenceEdgeStyle verticalAlign bottom labelAt 0.25, 3 labelOffset 1, 2 }
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
    auto view = dd::test::ok(resolve_view(r.model, "v"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const std::string drawio
        = export_drawio(r.model, { DrawioPage { "v", geometry.nodes, geometry.edges } });
    EXPECT_NE(drawio.find("shape=umlLifeline;perimeter=lifelinePerimeter;"), std::string::npos)
        << drawio;
    EXPECT_NE(drawio.find("participant=umlActor;"), std::string::npos) << drawio;
    EXPECT_NE(drawio.find("verticalAlign=bottom;"), std::string::npos) << drawio;
    EXPECT_NE(
        drawio.find(
            "<mxGeometry x=\"0.25\" y=\"3\" relative=\"1\" as=\"geometry\"><Array as=\"points\">"
            "<mxPoint x=\"150\" y=\"150\"/></Array><mxPoint x=\"1\" y=\"2\" "
            "as=\"offset\"/></mxGeometry>"),
        std::string::npos)
        << drawio;
    // The caption keeps the page as drawn when it is read back (not a scenario).
    ImportResult again = import_drawio(drawio);
    const Model drawn = test::as_drawn(again.model);
    const Relationship* call = drawn.relationships.find("A_B");
    ASSERT_TRUE(call && call->style);
    ASSERT_TRUE(call->style->find("labelAt") && call->style->find("labelOffset"));
    EXPECT_EQ(*call->style->find("labelAt"), "0.25,3");
    EXPECT_EQ(*call->style->find("labelOffset"), "1,2");
    const RouteHint* back = route_of(*again.model.views.find("v"), "A_B");
    ASSERT_NE(back, nullptr);
    EXPECT_EQ(back->exit, (Point { 0.5, 0.5 }));
    EXPECT_EQ(back->entry, (Point { 0.5, 0.5 }));
}

TEST(Drawio, ExportsAScenarioAsDrawiosSequenceDiagram)
{
    // Each participant a lifeline as tall as the view's, its bars and destruction inside it, the
    // messages between bars and lifelines through one waypoint, and the frame and note.
    auto r = dsl::parse(R"(model {
  user = person "User"
  web = component "Web"
  db = component "DB"
  login = scenario "Log in" {
    user -> web "log in"
    activate web
    alt "known" {
      web -> db "find"
      db --> web "row"
    } else "unknown" {
      web ->> db "audit"
    }
    note "checks the hash" right of web
    web --> user "ok"
    deactivate web
    found -> db "tick"
    destroy db
  }
}
view v of login {
  include user web db
}
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
    auto view = dd::test::ok(resolve_view(r.model, "v"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    ASSERT_TRUE(geometry.sequence);
    const std::string drawio = export_drawio(r.model,
        { DrawioPage { "v", geometry.nodes, geometry.edges, { }, false, geometry.sequence } });
    auto count = [&](std::string_view part) {
        std::size_t n = 0;
        for (auto at = drawio.find(part); at != std::string::npos; at = drawio.find(part, at + 1)) {
            ++n;
        }
        return n;
    };
    EXPECT_EQ(count("shape=umlLifeline;"), 3u) << drawio;
    EXPECT_EQ(count("participant=umlActor;"), 1u) << drawio;
    EXPECT_EQ(count("perimeter=orthogonalPerimeter;"), 1u) << drawio;
    EXPECT_EQ(count("shape=umlDestroy;"), 1u) << drawio;
    EXPECT_EQ(count("edgeStyle=sequenceEdgeStyle;"), 6u) << drawio;
    EXPECT_EQ(count("shape=umlFrame;"), 1u) << drawio;
    EXPECT_EQ(count("shape=note;"), 1u) << drawio;
    EXPECT_NE(drawio.find("value=\"[unknown]\""), std::string::npos) << drawio;
    // The bar sits in web's lifeline, and the call into it ends on it.
    EXPECT_NE(drawio.find("id=\"web-bar\" value=\"\""), std::string::npos) << drawio;
    EXPECT_NE(drawio.find("vertex=\"1\" parent=\"web\"><mxGeometry"), std::string::npos) << drawio;
    EXPECT_NE(drawio.find("value=\"log in\" "
                          "style=\"html=1;verticalAlign=bottom;edgeStyle=sequenceEdgeStyle;"
                          "libavoidRouting=0;curved=0;rounded=0;endArrow=block;\" "
                          "edge=\"1\" parent=\"1\" source=\"user\" target=\"web-bar\""),
        std::string::npos)
        << drawio;
    // A reply is dashed with an open head; a found message starts from a dot at a loose point.
    EXPECT_NE(drawio.find("value=\"row\" "
                          "style=\"html=1;verticalAlign=bottom;edgeStyle=sequenceEdgeStyle;"
                          "libavoidRouting=0;curved=0;rounded=0;dashed=1;"
                          "endArrow=open;endSize=8;\""),
        std::string::npos)
        << drawio;
    EXPECT_NE(drawio.find("startArrow=oval;startFill=1;\" edge=\"1\" parent=\"1\" "
                          "target=\"db\"><mxGeometry relative=\"1\" "
                          "as=\"geometry\"><mxPoint"),
        std::string::npos)
        << drawio;

    // Read back, the page keeps its six messages, as lines or as a scenario's steps.
    ImportResult again = import_drawio(drawio);
    std::size_t messages = 0;
    for (const auto& rel : again.model.relationships) {
        if (const std::string* style = rel.properties.find("drawio.style");
            style && style->find("sequenceEdgeStyle") != std::string::npos) {
            ++messages;
        }
    }
    for (const auto& sc : again.model.scenarios) {
        for (const auto& step : sc.steps) {
            messages += std::holds_alternative<SequenceMessage>(step) ? 1 : 0;
        }
    }
    EXPECT_EQ(messages, 6u);

    // A participant named as a cell the export makes up keeps its id; a name with markup is
    // escaped; a create, a self-call, a lost message and a ref are written as draw.io draws them.
    auto more = dsl::parse(R"(model {
  frame = component "A <b> & c" prop "link" "https://example.com" prop "id" "x" prop "a b" "1"
    prop "a_b" "2"
  b = component "B"
  c = component "C"
  s = scenario {
    frame -> new b "make"
    b -> b "self"
    b -> lost "gone"
    ref "Log in" over frame b
    opt "maybe" {
      frame -> b "poke"
    }
    group "named" {
      frame -> c "hi"
    }
  }
}
style b { fill "#ff0000" }
style c { shape actor }
view v of s {
  include frame b c
}
)");
    ASSERT_TRUE(more.diagnostics.empty()) << more.diagnostics.front().message;
    auto more_view = dd::test::ok(resolve_view(more.model, "v"));
    auto more_geometry = dd::test::ok(layout(more_view, create_measure()));
    const std::string xml = export_drawio(more.model,
        { DrawioPage {
            "v", more_geometry.nodes, more_geometry.edges, { }, false, more_geometry.sequence } });
    // Its link goes on its object, and its `id` property does not write the attribute twice.
    EXPECT_NE(xml.find("<object label=\"A &amp;lt;b&amp;gt; &amp;amp; c\" id=\"frame\" "
                       "link=\"https://example.com\""),
        std::string::npos)
        << xml;
    EXPECT_EQ(xml.find("id=\"x\""), std::string::npos) << xml;
    // A participant's look and shape from its style block.
    const auto b_cell = xml.find("<mxCell id=\"b\"");
    ASSERT_NE(b_cell, std::string::npos) << xml;
    EXPECT_NE(xml.substr(b_cell, xml.find('>', b_cell) - b_cell).find("fillColor=#ff0000;"),
        std::string::npos)
        << xml;
    const auto c_cell = xml.find("<mxCell id=\"c\"");
    ASSERT_NE(c_cell, std::string::npos) << xml;
    EXPECT_NE(xml.substr(c_cell, xml.find('>', c_cell) - c_cell).find("participant=umlActor;"),
        std::string::npos)
        << xml;
    // A group frame: its tab says group, its label is a guard.
    EXPECT_NE(xml.find("value=\"group\" style=\"shape=umlFrame;"), std::string::npos) << xml;
    EXPECT_NE(xml.find("value=\"[named]\""), std::string::npos) << xml;
    EXPECT_NE(xml.find("value=\"opt\" style=\"shape=umlFrame;"), std::string::npos) << xml;
    EXPECT_NE(xml.find("value=\"[maybe]\""), std::string::npos) << xml;
    EXPECT_NE(xml.find("value=\"ref\" style=\"shape=umlFrame;"), std::string::npos) << xml;
    EXPECT_NE(xml.find("value=\"Log in\""), std::string::npos) << xml;
    // The create is dashed with an open head; the lost message ends in a dot at a loose point.
    EXPECT_NE(xml.find("value=\"make\" "
                       "style=\"html=1;verticalAlign=bottom;edgeStyle=sequenceEdgeStyle;"
                       "libavoidRouting=0;curved=0;rounded=0;dashed=1;"),
        std::string::npos)
        << xml;
    EXPECT_NE(xml.find("endArrow=oval;endFill=1;\" edge=\"1\" parent=\"1\" source=\"b"),
        std::string::npos)
        << xml;
    EXPECT_NE(xml.find("as=\"targetPoint\"/><Array as=\"points\">"), std::string::npos) << xml;
    // The self-call goes out and back through two waypoints.
    const auto self = xml.find("value=\"self\"");
    ASSERT_NE(self, std::string::npos);
    const std::string self_cell = xml.substr(self, xml.find("</mxCell>", self) - self);
    std::size_t waypoints = 0;
    for (auto at = self_cell.find("<mxPoint"); at != std::string::npos;
        at = self_cell.find("<mxPoint", at + 1)) {
        ++waypoints;
    }
    EXPECT_EQ(waypoints, 2u) << self_cell;
    // Two keys that map to one attribute name write it once.
    const auto a_b = xml.find(" a_b=\"");
    ASSERT_NE(a_b, std::string::npos) << xml;
    EXPECT_EQ(xml.find(" a_b=\"", a_b + 1), std::string::npos) << xml;

    // Read back, the participant keeps its link and every message stays attached to its lifelines.
    ImportResult back = import_drawio(xml);
    ASSERT_TRUE(back.report.dropped.empty()) << back.report.dropped.front().message;
    bool linked = false;
    for (const auto& e : back.model.elements) {
        if (const std::string* link = e.properties.find("link");
            link && *link == "https://example.com") {
            linked = true;
        }
    }
    EXPECT_TRUE(linked);
    // The messages come back as the scenario's (or as lines, if the page is kept as drawn).
    std::vector<std::string> labels;
    auto attached = [&](const ElementId& id) {
        EXPECT_TRUE(id.empty() || back.model.elements.find(id) != nullptr) << id;
    };
    for (const auto& rel : back.model.relationships) {
        if (const std::string* style = rel.properties.find("drawio.style");
            style && style->find("sequenceEdgeStyle") != std::string::npos) {
            labels.push_back(rel.label.value_or(""));
            attached(rel.source.element);
            attached(rel.target.element);
        }
    }
    for (const auto& sc : back.model.scenarios) {
        for (const auto& step : sc.steps) {
            if (const auto* m = std::get_if<SequenceMessage>(&step)) {
                labels.push_back(m->label.value_or(""));
                attached(m->from);
                attached(m->to);
            }
        }
    }
    EXPECT_EQ(labels, (std::vector<std::string> { "make", "self", "gone", "poke", "hi" }));
}

namespace {

    /// A UML message from `source` to `target` (either may be empty: a found or lost message) whose
    /// one waypoint, and its loose end, are at `y`.
    std::string sequence_message(const std::string& id, const std::string& value,
        const std::string& style, const std::string& source, const std::string& target, double y)
    {
        return "<mxCell id=\"" + id + "\" value=\"" + value
            + "\" style=\"edgeStyle=sequenceEdgeStyle;" + style + "\" edge=\"1\" parent=\"1\""
            + (source.empty() ? "" : " source=\"" + source + "\"")
            + (target.empty() ? "" : " target=\"" + target + "\"")
            + "><mxGeometry relative=\"1\" as=\"geometry\"><mxPoint x=\"0\" y=\""
            + js_number_string(y) + "\" as=\"" + (source.empty() ? "sourcePoint" : "targetPoint")
            + "\"/><Array as=\"points\"><mxPoint x=\"0\" y=\"" + js_number_string(y)
            + "\"/></Array></mxGeometry></mxCell>";
    }

    const std::string kLifeline = "shape=umlLifeline;perimeter=lifelinePerimeter;container=1;";
    const std::string kBar = "html=1;perimeter=orthogonalPerimeter;targetShapes=umlLifeline;";

    /// The steps of a scenario as text, one per step.
    std::vector<std::string> step_texts(const Scenario& scenario)
    {
        std::vector<std::string> out;
        for (const auto& step : scenario.steps) {
            if (const auto* m = std::get_if<SequenceMessage>(&step)) {
                std::string arrow = m->style == MessageStyle::Reply ? "-->"
                    : m->style == MessageStyle::Async               ? "->>"
                                                                    : "->";
                std::string from = m->from_end == dd::MessageEnd::Found ? "found" : m->from;
                std::string to = m->to_end == dd::MessageEnd::Lost ? "lost" : m->to;
                out.push_back(from + " " + arrow + (m->create ? " new " : " ") + to + " "
                    + m->label.value_or(""));
            } else if (const auto* a = std::get_if<SequenceActivation>(&step)) {
                out.push_back((a->activate ? "activate " : "deactivate ") + a->element);
            } else if (const auto* d = std::get_if<SequenceDestroy>(&step)) {
                out.push_back("destroy " + d->element);
            } else {
                out.push_back("?");
            }
        }
        return out;
    }

} // namespace

TEST(Drawio, ReadsAPageOfOnlyASequenceDiagramAsAScenario)
{
    // Lifelines with an activation bar, messages between them (a call into the bar's top, a
    // return out of its foot, asynchronous ones, one with its label on a cell of its own, a found
    // and a lost one), a lifeline created by a message into its head and one destroyed at the end.
    const std::string xml = drawio_page(
        // Written out of their order across the page, which the participants take.
        vertex("b", ":Server", kLifeline, 200, 0, 100, 400)
        + vertex("a", "", kLifeline + "participant=umlActor;", 0, 0, 100, 400)
        + vertex("c", ":Session", kLifeline, 400, 140, 100, 200)
        + vertex("bar", "", kBar, 45, 60, 10, 200, "b")
        + vertex("x", "", "shape=umlDestroy;", 35, 180, 30, 30, "c")
        + sequence_message(
            "m1", "login", "endArrow=block;entryX=0;entryY=0;entryDy=5;", "a", "bar", 0)
        + sequence_message("m2", "", "endArrow=open;", "bar", "c", 160)
        + edge_label("m2l", "m2", "open", 0.2)
        + sequence_message("m3", "ping", "endArrow=open;", "bar", "c", 250)
        + sequence_message(
            "m4", "ok", "dashed=1;endArrow=open;exitX=0;exitY=1;exitDy=-5;", "bar", "a", 0)
        + sequence_message("m5", "tick", "endArrow=block;", "", "b", 30)
        + sequence_message("m6", "bye", "endArrow=block;", "a", "", 380));
    ImportResult r = import_drawio(xml);
    const Model drawn = test::as_drawn(r.model);
    const Scenario* scenario = r.model.scenarios.find("Main");
    ASSERT_NE(scenario, nullptr);
    // The participants, as the PlantUML importer writes them.
    const Element* actor = drawn.elements.find("lifeline");
    const Element* server = drawn.elements.find("Server");
    const Element* session = drawn.elements.find("Session");
    ASSERT_TRUE(actor && server && session);
    EXPECT_EQ(actor->kind, "person");
    EXPECT_EQ(actor->shape, std::optional<std::string>("actor"));
    EXPECT_EQ(server->kind, "component");
    EXPECT_EQ(server->shape, std::optional<std::string>("rect"));
    EXPECT_EQ(server->name, ":Server");
    EXPECT_TRUE(r.model.relationships.empty());
    const View& view = *r.model.views.find("Main");
    EXPECT_EQ(view.scenario, std::optional<ElementId>("Main"));
    EXPECT_EQ(view.layout.algorithm, "sequence");
    // The view draws every participant, in the order across the page, which is not the order the
    // steps first name them (the found message is to the server).
    EXPECT_TRUE(view.include.empty());
    EXPECT_EQ(view.hints,
        (std::vector<LayoutHint> { OrderHint { { "lifeline", "Server", "Session" } } }));
    EXPECT_EQ(step_texts(*scenario),
        (std::vector<std::string> {
            "found -> Server tick",
            "lifeline -> Server login",
            "activate Server",
            "Server ->> new Session open",
            "Server ->> Session ping",
            "Server --> lifeline ok",
            "deactivate Server",
            "destroy Session",
            "lifeline -> lost bye",
        }));
    // Printed and read again, it is the same scenario.
    auto again = dsl::parse(dsl::print(r.model));
    ASSERT_TRUE(again.diagnostics.empty()) << again.diagnostics.front().message;
    ASSERT_TRUE(again.model.scenarios.find("Main"));
    EXPECT_EQ(again.model.scenarios.find("Main")->steps, scenario->steps);
    dd::test::ok(resolve_view(again.model, "Main"));
}

TEST(Drawio, ReadsASequenceDiagramScenarioOnlyWhenItIsAllItHolds)
{
    // Lifelines that start together, or a hand's slip apart: a message at their heads' foot
    // creates neither.
    for (double b_top : { 0.0, 2.0 }) {
        ImportResult together
            = import_drawio(drawio_page(vertex("a", "A", kLifeline, 0, 0, 100, 300)
                + vertex("b", "B", kLifeline, 200, b_top, 100, 300)
                + sequence_message("m", "first", "", "a", "b", 10)));
        ASSERT_TRUE(together.model.scenarios.find("Main"));
        EXPECT_EQ(step_texts(*together.model.scenarios.find("Main")),
            (std::vector<std::string> { "A -> B first" }))
            << b_top;
        // The report says the page was read as a scenario.
        EXPECT_TRUE(std::ranges::any_of(together.report.notes, [](const std::string& n) {
            return n.find("1 pages that draw only a sequence diagram were read as scenarios, with "
                          "1 messages")
                != std::string::npos;
        }));
    }

    // A destruction drawn inside its bar ends the bar; a coloured bar is noted as a look not kept.
    ImportResult inside = import_drawio(drawio_page(vertex("a", "A", kLifeline, 0, 0, 100, 300)
        + vertex("b", "B", kLifeline, 200, 0, 100, 300)
        + vertex("bar", "", kBar + "fillColor=#f8cecc;", 45, 80, 10, 120, "b")
        + vertex("x", "",
            "shape=umlDestroy;whiteSpace=wrap;html=1;strokeWidth=3;targetShapes=umlLifeline;", 35,
            180, 30, 30, "b")
        + sequence_message("m", "go", "entryX=0;entryY=0;entryDy=5;", "a", "bar", 0)));
    ASSERT_TRUE(inside.model.scenarios.find("Main"));
    EXPECT_EQ(step_texts(*inside.model.scenarios.find("Main")),
        (std::vector<std::string> { "A -> B go", "activate B", "deactivate B", "destroy B" }));
    EXPECT_TRUE(inside.report.dropped.empty());
    EXPECT_TRUE(std::ranges::any_of(inside.report.notes, [](const std::string& n) {
        return n.find("colours, fonts, widths and end marks") != std::string::npos;
    }));

    // draw.io's own destruction, on a page with no colours, is no look lost.
    ImportResult stock = import_drawio(drawio_page(vertex("a", "A", kLifeline, 0, 0, 100, 300)
        + vertex("b", "B", kLifeline, 200, 0, 100, 300)
        + vertex("x", "",
            "shape=umlDestroy;whiteSpace=wrap;html=1;strokeWidth=3;targetShapes=umlLifeline;", 35,
            250, 30, 30, "b")
        + sequence_message("m", "go", "endArrow=block;", "a", "b", 100)));
    ASSERT_TRUE(stock.model.scenarios.find("Main"));
    EXPECT_FALSE(std::ranges::any_of(stock.report.notes,
        [](const std::string& n) { return n.find("are not kept") != std::string::npos; }));

    // A bar of negative height is read safely.
    ImportResult negative = import_drawio(drawio_page(vertex("a", "A", kLifeline, 0, 0, 100, 300)
        + vertex("b", "B", kLifeline, 200, 0, 100, 300)
        + vertex("bar", "", kBar, 45, 80, 10, -100, "b")
        + sequence_message("m", "go", "", "a", "bar", 100)));
    ASSERT_TRUE(negative.model.scenarios.find("Main"));
    EXPECT_EQ(step_texts(*negative.model.scenarios.find("Main")),
        (std::vector<std::string> { "A -> B go", "activate B", "deactivate B" }));

    // A destruction with steps after it on its lifeline cannot be written, and the report says so.
    ImportResult early = import_drawio(drawio_page(vertex("a", "A", kLifeline, 0, 0, 100, 300)
        + vertex("b", "B", kLifeline, 200, 0, 100, 300)
        + vertex("x", "", "shape=umlDestroy;", 35, 60, 30, 30, "b")
        + sequence_message("m", "late", "", "a", "b", 200)));
    ASSERT_TRUE(early.model.scenarios.find("Main"));
    EXPECT_EQ(step_texts(*early.model.scenarios.find("Main")),
        (std::vector<std::string> { "A -> B late" }));
    EXPECT_FALSE(early.report.dropped.empty());

    // Anything a scenario has no place for keeps the page as drawn: its lifelines stay pinned
    // boxes and its messages lines.
    auto kept = [](const std::string& extra, const std::string& message_style = "") {
        ImportResult r = import_drawio(drawio_page(vertex("a", "A", kLifeline, 0, 0, 100, 300)
            + vertex("b", "B", kLifeline, 200, 0, 100, 300) + extra
            + sequence_message("m", "call", message_style, "a", "b", 100)));
        const Model drawn = test::as_drawn(r.model);
        const Element* a = drawn.elements.find("A");
        return r.model.scenarios.empty() && a && a->shape == std::optional<std::string>("lifeline")
            && drawn.relationships.find("A->B");
    };
    EXPECT_TRUE(kept(vertex("n", "Note", "shape=note;", 400, 0, 80, 40))) << "a note";
    EXPECT_TRUE(kept(vertex("o", "", "ellipse;", 45, 50, 10, 10, "b"))) << "a marker on a lifeline";
    EXPECT_TRUE(kept(vertex("l", "busy", kBar, 45, 50, 10, 100, "b"))) << "a bar with a label";
    EXPECT_TRUE(kept("<mxCell id=\"bad\" value=\"\" style=\"" + kBar
        + "\" vertex=\"1\" parent=\"b\"><mxGeometry x=\"45\" y=\"abc\" width=\"10\" height=\"100\" "
          "as=\"geometry\"/></mxCell>"))
        << "a bar at no y";
    EXPECT_TRUE(kept(vertex("b", "B", kLifeline, 400, 0, 100, 300))) << "a repeated id";
    EXPECT_TRUE(kept(edge_label("end", "m", "1..*", -1))) << "a label at a message's end";
    EXPECT_TRUE(kept(sequence_message("m", "again", "", "a", "b", 200))) << "a repeated message id";
    EXPECT_TRUE(kept("<UserObject label=\"call\" tooltip=\"why\" id=\"u\"><mxCell "
                     "style=\"edgeStyle=sequenceEdgeStyle;\" "
                     "edge=\"1\" parent=\"1\" source=\"a\" target=\"b\"><mxGeometry relative=\"1\" "
                     "as=\"geometry\"/>"
                     "</mxCell></UserObject>"))
        << "a message with custom data";
}

TEST(Drawio, KeepsTheSpotOfALabelCellOnALine)
{
    // A label dragged off the middle of a line is a cell of its own on the line (edgeLabel), with
    // its spot in its geometry: along the line, off it, and an offset.
    const std::string xml = drawio_page(vertex("a", "", "rounded=1;", 100, 150, 120, 60)
        + vertex("b", "", "rounded=1;", 400, 220, 120, 60)
        + R"(<mxCell id="e" edge="1" parent="1" source="a" target="b" style="edgeStyle=orthogonalEdgeStyle;entryX=0;entryY=0.5;">)"
          R"(<mxGeometry relative="1" as="geometry"/></mxCell>)"
          R"(<mxCell id="l" value="moved" style="edgeLabel;html=1;" vertex="1" connectable="0" parent="e">)"
          R"(<mxGeometry x="0.0174" y="3" relative="1" as="geometry"><mxPoint x="27" y="53" as="offset"/></mxGeometry></mxCell>)");
    ImportResult r = import_drawio(xml);
    const Model drawn = test::as_drawn(r.model);
    const Relationship* e = line(drawn, "e");
    ASSERT_TRUE(e && e->style);
    EXPECT_EQ(e->label, std::optional<std::string>("moved"));
    ASSERT_TRUE(e->style->find("labelAt"));
    EXPECT_EQ(*e->style->find("labelAt"), "0.0174,3");
    ASSERT_TRUE(e->style->find("labelOffset"));
    EXPECT_EQ(*e->style->find("labelOffset"), "27,53");
    // Two label cells make one label, which has no one spot: it goes in the middle as before.
    const std::string two = drawio_page(vertex("a", "", "rounded=1;", 100, 150, 120, 60)
        + vertex("b", "", "rounded=1;", 400, 220, 120, 60)
        + R"(<mxCell id="e" edge="1" parent="1" source="a" target="b" style=""><mxGeometry relative="1" as="geometry"/></mxCell>)"
          R"(<mxCell id="l1" value="one" style="edgeLabel;" vertex="1" parent="e"><mxGeometry x="0.5" relative="1" as="geometry"/></mxCell>)"
          R"(<mxCell id="l2" value="two" style="edgeLabel;" vertex="1" parent="e"><mxGeometry x="-0.5" relative="1" as="geometry"/></mxCell>)");
    ImportResult r2 = import_drawio(two);
    const Model r2_drawn = test::as_drawn(r2.model);
    const Relationship* e2 = line(r2_drawn, "e");
    ASSERT_TRUE(e2);
    EXPECT_FALSE(e2->style && e2->style->find("labelAt"));
    // The edge's own text keeps the edge's spot, beside a cell.
    const std::string own = drawio_page(vertex("a", "", "rounded=1;", 100, 150, 120, 60)
        + vertex("b", "", "rounded=1;", 400, 220, 120, 60)
        + R"(<mxCell id="e" value="own" edge="1" parent="1" source="a" target="b" style="">)"
          R"(<mxGeometry x="0.25" relative="1" as="geometry"/></mxCell>)"
          R"(<mxCell id="l" value="cell" style="edgeLabel;" vertex="1" parent="e"><mxGeometry x="-0.5" relative="1" as="geometry"/></mxCell>)");
    ImportResult r3 = import_drawio(own);
    const Model r3_drawn = test::as_drawn(r3.model);
    const Relationship* e3 = line(r3_drawn, "e");
    ASSERT_TRUE(e3 && e3->style && e3->style->find("labelAt"));
    EXPECT_EQ(*e3->style->find("labelAt"), "0.25");
    // A UML association whose own text is its source end's: the line's label is the cell, at its
    // spot.
    const std::string uml = drawio_page(vertex("a", "", "rounded=0;", 100, 150, 120, 60)
        + vertex("b", "", "rounded=0;", 400, 150, 120, 60)
        + R"(<mxCell id="e" value="1" edge="1" parent="1" source="a" target="b" style="endArrow=none;html=1;">)"
          R"(<mxGeometry x="-1" relative="1" as="geometry"/></mxCell>)"
          R"(<mxCell id="l" value="owns" style="edgeLabel;" vertex="1" parent="e"><mxGeometry x="0.3" y="-10" relative="1" as="geometry"/></mxCell>)");
    ImportResult r4 = import_drawio(uml);
    const Model r4_drawn = test::as_drawn(r4.model);
    const Relationship* e4 = line(r4_drawn, "e");
    ASSERT_TRUE(e4);
    EXPECT_EQ(e4->label, std::optional<std::string>("owns"));
    ASSERT_TRUE(e4->style && e4->style->find("labelAt"));
    EXPECT_EQ(*e4->style->find("labelAt"), "0.3,-10");
}

} // namespace drawio_sequence_test
