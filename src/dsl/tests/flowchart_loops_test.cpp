// A flowchart's loops and predefined processes own their children: a loop is drawn round its body
// with its begin and end limits, and a predefined process is drawn closed except in a view of it,
// which draws its definition. From the document through view selection, layout, rendering and the
// draw.io export.

#include <gtest/gtest.h>

#include <cmath>
#include <set>
#include <string>

#include "diadraw/base/json.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace flowchart_loops_test {

using namespace dd;

namespace {

    const char* const kChart = R"(import "flowchart" as fc

model {
  begin = start "Start"
  each = fc:loop "For each line" {
    price = process "Price the line"
    post = fc:predefined "Post transaction" {
      check = decision "Credit OK?"
      write = process "Write ledger"
      check -> write "yes"
    }
    price -> post
  }
  done = end "End"
  begin -> each
  each -> done
}

view main {
  include *
}

view posting of each.post {
  include *
}
)";

    Model model_of(const std::string& source)
    {
        auto r = dsl::parse(source);
        for (const auto& d : r.diagnostics) {
            ADD_FAILURE() << d.line << ": " << d.message;
        }
        return r.model;
    }

    std::vector<std::string> element_ids(const ResolvedView& view)
    {
        std::vector<std::string> out;
        for (const auto& e : view.elements) {
            out.push_back(e.id);
        }
        return out;
    }

    Box box(const Geometry& g, const std::string& id)
    {
        const Box* b = g.nodes.find(id);
        EXPECT_TRUE(b) << "no box for " << id;
        return b ? *b : Box { };
    }

    // Whether the segment from p to q runs through the inside of b.
    bool crosses(Point p, Point q, const Box& b)
    {
        const double x0 = std::min(p.x, q.x), x1 = std::max(p.x, q.x), y0 = std::min(p.y, q.y),
                     y1 = std::max(p.y, q.y);
        return x0 < b.x + b.width - 1 && x1 > b.x + 1 && y0 < b.y + b.height - 1 && y1 > b.y + 1;
    }

    std::string drawio(const Model& model, std::string_view view_id)
    {
        Geometry g = test::layout_with_libraries(model, view_id);
        return io::export_drawio(model,
            { io::DrawioPage { std::string(view_id), g.nodes, g.edges } },
            test::builtin_art(model));
    }

} // namespace

TEST(FlowchartLoops, TheLibraryMarksThePredefinedProcessClosed)
{
    const LibraryArt art = test::builtin_art(model_of(kChart));
    auto predefined = art.kinds("fc:predefined");
    ASSERT_TRUE(predefined);
    EXPECT_TRUE(predefined->closed);
    EXPECT_EQ(predefined->outline, "process");
    auto loop = art.kinds("fc:loop");
    ASSERT_TRUE(loop);
    EXPECT_FALSE(loop->closed);
    EXPECT_EQ(loop->outline, "looplimit");
    // The model's checks, which have no LibrarySet, know it too.
    const KindBaseResolver builtin = library::builtin_kind_bases(model_of(kChart).libraries);
    EXPECT_TRUE(builtin.is_closed("fc:predefined"));
    EXPECT_FALSE(builtin.is_closed("fc:loop"));
    EXPECT_TRUE(kind_bases(art.kinds).is_closed("fc:predefined"));
}

TEST(FlowchartLoops, TheMainChartDrawsAPredefinedProcessClosed)
{
    const Model model = model_of(kChart);
    const LibraryArt art = test::builtin_art(model);
    auto main = test::ok(resolve_view(model, "main", kind_bases(art.kinds)));
    EXPECT_EQ(element_ids(main),
        (std::vector<std::string> { "begin", "each", "each.price", "each.post", "done" }));
    const std::string svg = test::render_with_libraries(model, "main");
    // As the predefined process symbol, its bars down each side, not as a boundary.
    const std::string post = test::item_svg(svg, "dd-node", "each.post");
    EXPECT_TRUE(test::contains(post, ">Post transaction</text>")) << post;
    EXPECT_FALSE(test::contains(post, "stroke-dasharray")) << post;
    EXPECT_TRUE(test::contains(post, "<rect")) << post;
    EXPECT_TRUE(test::contains(post, "<path d=\"M")) << post;
}

TEST(FlowchartLoops, AViewOfAPredefinedProcessDrawsItsDefinition)
{
    const Model model = model_of(kChart);
    auto posting
        = test::ok(resolve_view(model, "posting", kind_bases(test::builtin_art(model).kinds)));
    EXPECT_EQ(
        element_ids(posting), (std::vector<std::string> { "each.post.check", "each.post.write" }));
    ASSERT_EQ(posting.relationships.size(), 1U);
}

TEST(FlowchartLoops, ALoopIsDrawnRoundItsBodyWithItsLimits)
{
    const Model model = model_of(kChart);
    const std::string svg = test::render_with_libraries(model, "main");
    const std::string loop = test::item_svg(svg, "dd-node", "each");
    // The begin limit, the end limit and the loop's name in both.
    std::size_t polygons = 0;
    for (std::size_t at = loop.find("<polygon"); at != std::string::npos;
        at = loop.find("<polygon", at + 1)) {
        ++polygons;
    }
    EXPECT_EQ(polygons, 2U) << loop;
    std::size_t names = 0;
    for (std::size_t at = loop.find(">For each line</text>"); at != std::string::npos;
        at = loop.find(">For each line</text>", at + 1)) {
        ++names;
    }
    EXPECT_EQ(names, 2U) << loop;
    // The flow from the begin limit into the body and from the body to the end limit.
    EXPECT_TRUE(test::contains(loop, "class=\"dd-loop-flow\"")) << loop;
    // The body sits between the limits, clear of them.
    Geometry g = test::layout_with_libraries(model, "main");
    const Box outer = box(g, "each");
    for (const char* child : { "each.price", "each.post" }) {
        const Box inner = box(g, child);
        EXPECT_GE(inner.y, outer.y + kLoopLimitHeight + 10) << child;
        EXPECT_LE(inner.y + inner.height, outer.y + outer.height - kLoopLimitHeight - 10) << child;
    }
    // The lines into and out of the loop reach its limits.
    const EdgeRoute* in = g.edges.find("begin->each");
    ASSERT_TRUE(in);
    EXPECT_NEAR(in->points.back().y, outer.y, 1);
    const EdgeRoute* out = g.edges.find("each->done");
    ASSERT_TRUE(out);
    EXPECT_NEAR(out->points.front().y, outer.y + outer.height, 1);
}

TEST(FlowchartLoops, AnEmptyLoopIsItsBeginLimit)
{
    const Model model = model_of(R"(import "flowchart" as fc
model {
  each = fc:loop "For each line"
}
)");
    const std::string svg = test::render_with_libraries(with_default_view(model), "default");
    const std::string loop = test::item_svg(svg, "dd-node", "each");
    EXPECT_TRUE(test::contains(loop, "<polygon")) << loop;
    EXPECT_FALSE(test::contains(loop, "dd-loop-flow")) << loop;
}

TEST(FlowchartLoops, TheLimitsAreAsWideAsTheNameAndCentred)
{
    const LoopLimits at = loop_limits(Box { 10, 20, 400, 300 }, "Go", 14);
    EXPECT_EQ(at.begin.width, 120);
    EXPECT_EQ(at.begin.x, 10 + 140);
    EXPECT_EQ(at.begin.y, 20);
    EXPECT_EQ(at.begin.height, kLoopLimitHeight);
    EXPECT_EQ(at.end.x, at.begin.x);
    EXPECT_EQ(at.end.y + at.end.height, 320);
    // Never wider than the loop, nor deeper than half of it.
    const LoopLimits narrow = loop_limits(Box { 0, 0, 60, 40 }, "A long loop name", 14);
    EXPECT_EQ(narrow.begin.width, 60);
    EXPECT_EQ(narrow.begin.height, 20);
}

TEST(FlowchartLoops, DrawioGetsALoopAsAGroupWithTwoLoopLimits)
{
    const Model model = model_of(kChart);
    const std::string xml = drawio(model, "main");
    EXPECT_TRUE(test::contains(xml, "id=\"each\" value=\"\" style=\"group;container=1;\"")) << xml;
    EXPECT_TRUE(
        test::contains(xml, "id=\"each#begin\" value=\"For each line\" style=\"shape=loopLimit;"))
        << xml;
    EXPECT_TRUE(
        test::contains(xml, "id=\"each#end\" value=\"For each line\" style=\"shape=loopLimit;"))
        << xml;
    EXPECT_TRUE(test::contains(xml, "flipV=1;\" vertex=\"1\" parent=\"each\"")) << xml;
    // Lines go into the loop at its begin limit and leave it from its end limit.
    EXPECT_TRUE(test::contains(xml, "source=\"begin\" target=\"each#begin\"")) << xml;
    EXPECT_TRUE(test::contains(xml, "source=\"each#end\" target=\"done\"")) << xml;
    // A predefined process drawn closed goes as draw.io's own, not as a container.
    const auto post = xml.find("id=\"each.post\"");
    ASSERT_NE(post, std::string::npos);
    const std::string cell = xml.substr(post, xml.find("</mxCell>", post) - post);
    EXPECT_TRUE(test::contains(cell, "shape=process;")) << cell;
    EXPECT_FALSE(test::contains(cell, "container=1")) << cell;
}

TEST(FlowchartLoops, AManifestsClosedIsTrueOrFalse)
{
    const auto bad = Json::parse(
        R"({"name":"x","version":"1.0.0","license":"MIT","kinds":{"sub":{"base":"process","closed":"yes"}}})");
    ASSERT_TRUE(bad);
    bool reported = false;
    std::string all;
    for (const auto& issue : library::validate_manifest(*bad)) {
        reported = reported || (issue.error && issue.path == "kinds.sub.closed");
        all += issue.path.value_or("") + ": " + issue.message + "\n";
    }
    EXPECT_TRUE(reported) << all;
}

TEST(FlowchartLoops, LinesFromAnySideLandOnTheLimits)
{
    for (const char* direction : { "down", "right" }) {
        const Model model = model_of(std::string(R"(import "flowchart" as fc
model {
  a = start "Start"
  b = process "Other"
  each = fc:loop "For each line" {
    first = process "First"
    second = process "Second"
    first -> second
  }
  done = end "End"
  a -> each
  b -> each
  each -> done
  each.second -> b
}
view main {
  include *
  layout layered direction )")
            + direction + "\n}\n");
        Geometry g = test::layout_with_libraries(model, "main");
        const Box loop = box(g, "each");
        const double middle = loop.x + loop.width / 2;
        for (const char* line : { "a->each", "b->each" }) {
            const EdgeRoute* in = g.edges.find(line);
            ASSERT_TRUE(in) << line;
            EXPECT_NEAR(in->points.back().x, middle, 0.5) << direction << " " << line;
            EXPECT_NEAR(in->points.back().y, loop.y, 0.5) << direction << " " << line;
        }
        const EdgeRoute* out = g.edges.find("each->done");
        ASSERT_TRUE(out);
        EXPECT_NEAR(out->points.front().x, middle, 0.5) << direction;
        EXPECT_NEAR(out->points.front().y, loop.y + loop.height, 0.5) << direction;
        // A line from a step inside keeps its own end.
        const EdgeRoute* from_inside = g.edges.find("each.second->b");
        ASSERT_TRUE(from_inside);
        const Box second = box(g, "each.second");
        EXPECT_TRUE(from_inside->points.front().x >= second.x - 0.5
            && from_inside->points.front().x <= second.x + second.width + 0.5)
            << direction;
    }
}

TEST(FlowchartLoops, LinesToALoopGoRoundItsStepsAndOtherShapes)
{
    // The loop-back from a decision below, two lines into a loop from one rank, and a line from one
    // loop past another.
    const char* charts[] = { R"(
  a = start "Start"
  each = fc:loop "For each line" {
    first = process "First"
    second = process "Second"
    first -> second
  }
  check = decision "More?"
  done = end "End"
  a -> each
  each -> check
  check -> each "yes"
  check -> done "no"
)",
        R"(
  b = process "B"
  c = process "C"
  each = fc:loop "For each line" {
    first = process "First"
  }
  done = end "End"
  b -> each
  c -> each
  each -> done
)",
        R"(
  l1 = fc:loop "Outer one" {
    x = process "X"
  }
  l2 = fc:loop "Next one" {
    y = process "Y"
  }
  z = end "End"
  l1 -> l2
  l2 -> z
  l1 -> z
)" };
    // A pin moves the chart's last shape, which reroutes its lines afterwards.
    const char* pinned[] = { "check", "c", "z" };
    static_assert(std::size(pinned) == std::size(charts));
    for (std::size_t c = 0; c < std::size(charts); ++c) {
        for (const char* engine : { "layered", "tree", "fixed" }) {
            for (const bool pin : { false, true }) {
                for (const char* direction : { "down", "up", "right" }) {
                    const std::string where
                        = std::string(engine) + " " + direction + (pin ? " pinned" : "");
                    const Model model = model_of(std::string("import \"flowchart\" as fc\nmodel {")
                        + charts[c] + "}\nview main {\n  include *\n  layout " + engine
                        + " direction " + direction + "\n"
                        + (pin ? std::string("  pin ") + pinned[c] + " at 600, 40\n" : "") + "}\n");
                    Geometry g = test::layout_with_libraries(model, "main");
                    std::set<std::string> parents;
                    for (const auto& e : model.elements) {
                        if (e.parent) {
                            parents.insert(*e.parent);
                        }
                    }
                    for (const auto& r : model.relationships) {
                        // Only a fixed layout draws lines between steps straight, through what
                        // stands between them; its lines to and from a loop go round.
                        const bool loop_line
                            = (parents.contains(r.source.element)
                                  && !is_within(r.target.element, r.source.element))
                            || (parents.contains(r.target.element)
                                && !is_within(r.source.element, r.target.element));
                        if (!loop_line && std::string_view(engine) == "fixed") {
                            continue;
                        }
                        const EdgeRoute* route = g.edges.find(r.id);
                        ASSERT_TRUE(route) << r.id;
                        const auto& pts = route->points;
                        ASSERT_GE(pts.size(), 2U);
                        for (const auto& e : model.elements) {
                            // The line's ends, what is inside them and what holds them.
                            if (is_within(e.id, r.source.element)
                                || is_within(e.id, r.target.element)
                                || is_within(r.source.element, e.id)
                                || is_within(r.target.element, e.id)) {
                                continue;
                            }
                            // Every leaf, and a loop the line does not end at, which is drawn round
                            // its body.
                            const Box b = box(g, e.id);
                            for (std::size_t i = 1; i < pts.size(); ++i) {
                                EXPECT_FALSE(crosses(pts[i - 1], pts[i], b))
                                    << where << " " << r.id << " crosses " << e.id;
                            }
                        }
                        // Nor through its own ends, but where it leaves and reaches them.
                        for (const auto& end : { r.source.element, r.target.element }) {
                            for (std::size_t i = 2; i + 1 < pts.size(); ++i) {
                                EXPECT_FALSE(crosses(pts[i - 1], pts[i], box(g, end)))
                                    << where << " " << r.id << " crosses " << end;
                            }
                        }
                        // A loop's lines leave from the middle of its end limit and come into its
                        // begin limit.
                        if (parents.contains(r.target.element)
                            && !is_within(r.source.element, r.target.element)) {
                            const Box loop = box(g, r.target.element);
                            EXPECT_NEAR(pts.back().y, loop.y, 0.5) << where << " " << r.id;
                            EXPECT_LE(std::abs(pts.back().x - (loop.x + loop.width / 2)),
                                kLoopLimitWidth / 2)
                                << where << " " << r.id;
                        }
                        if (parents.contains(r.source.element)
                            && !is_within(r.target.element, r.source.element)) {
                            const Box loop = box(g, r.source.element);
                            EXPECT_NEAR(pts.front().y, loop.y + loop.height, 0.5)
                                << where << " " << r.id;
                            EXPECT_LE(std::abs(pts.front().x - (loop.x + loop.width / 2)),
                                kLoopLimitWidth / 2)
                                << where << " " << r.id;
                        }
                    }
                }
            }
        }
    }
}

TEST(FlowchartLoops, AViewThatNamesAStepInsideDrawsTheDefinition)
{
    auto r = dsl::parse(R"(import "flowchart" as fc
model {
  post = fc:predefined "Post" {
    write = process "Write"
  }
}
view main {
  include * post.write
}
)");
    EXPECT_TRUE(r.diagnostics.empty()) << (r.diagnostics.empty() ? "" : r.diagnostics[0].message);
}

TEST(FlowchartLoops, TheSuggestedViewKeepsTheMainDiagramAndAFreeName)
{
    auto none = dsl::parse(R"(import "flowchart" as fc
model {
  post = fc:predefined "Post" {
    write = process "Write"
  }
}
)");
    ASSERT_EQ(none.diagnostics.size(), 1U);
    EXPECT_TRUE(test::contains(none.diagnostics[0].message,
        "add `view post of post` to draw it, and `view main { include * }`"))
        << none.diagnostics[0].message;
    auto taken = dsl::parse(R"(import "flowchart" as fc
model {
  post = fc:predefined "Post" {
    write = process "Write"
  }
}
view post {
  include *
}
)");
    ASSERT_EQ(taken.diagnostics.size(), 1U);
    EXPECT_TRUE(test::contains(taken.diagnostics[0].message, "add `view post_2 of post`"))
        << taken.diagnostics[0].message;
}

TEST(FlowchartLoops, ADefinitionNoViewDrawsIsAWarning)
{
    auto r = dsl::parse(R"(import "flowchart" as fc
model {
  post = fc:predefined "Post" {
    write = process "Write"
  }
  shown = fc:predefined "Shown" {
    step = process "Step"
  }
  empty = fc:predefined "Empty"
}
view shown of shown {
  include *
}
)");
    std::vector<std::string> warnings;
    for (const auto& d : r.diagnostics) {
        warnings.push_back(d.message);
    }
    ASSERT_EQ(warnings.size(), 1U);
    EXPECT_EQ(warnings[0],
        "\"post\" is drawn closed, and no view draws what is inside it; add `view post of post` to "
        "draw it");
}

TEST(FlowchartLoops, ALineBetweenALoopAndItsBodyIsAWarning)
{
    auto r = dsl::parse(R"(import "flowchart" as fc
model {
  each = fc:loop "Each" {
    first = process "First"
    last = process "Last"
    first -> last
  }
  after = process "After"
  each -> each.first
  each.last -> each
  each -> after
}
)");
    std::vector<std::string> warnings;
    for (const auto& d : r.diagnostics) {
        warnings.push_back(d.message);
    }
    ASSERT_EQ(warnings.size(), 2U);
    EXPECT_TRUE(test::contains(warnings[0],
        "\"each\" is a loop: the flow from its begin limit into its body is drawn already"))
        << warnings[0];
    EXPECT_TRUE(test::contains(warnings[1],
        "\"each\" is a loop: the flow from its body to its end limit is drawn already"))
        << warnings[1];
}

TEST(FlowchartLoops, DrawioReadsALoopLimitBack)
{
    const std::string xml
        = R"(<mxfile><diagram id="p" name="p"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>
<mxCell id="l" value="Each" style="shape=loopLimit;whiteSpace=wrap;html=1;" vertex="1" parent="1"><mxGeometry x="0" y="0" width="120" height="40" as="geometry"/></mxCell>
</root></mxGraphModel></diagram></mxfile>)";
    const io::ImportResult imported = io::import_drawio(xml);
    bool found = false;
    const Model drawn = test::as_drawn(imported.model);
    for (const auto& e : drawn.elements) {
        found = found || (e.shape && *e.shape == "looplimit");
    }
    EXPECT_TRUE(found);
}

TEST(FlowchartLoops, DrawioDrawsAnElementWhoseChildrenThePageLeavesOutAsItself)
{
    // Not only a flowchart's: a C4 system on a context page is a box, not an empty container.
    const Model model = model_of(R"(model {
  shop = system "Shop" {
    web = container "Web"
  }
  user = person "User"
  user -> shop.web
}
view context {
  include shop user
}
)");
    const std::string xml = drawio(model, "context");
    const auto at = xml.find("id=\"shop\"");
    ASSERT_NE(at, std::string::npos) << xml;
    const std::string cell = xml.substr(at, xml.find("</mxCell>", at) - at);
    EXPECT_FALSE(test::contains(cell, "container=1")) << cell;
}

TEST(FlowchartLoops, OnlyALibraryWithAClosedKindMakesTheResolverAskForOne)
{
    // Without a closed kind every view of everything takes all elements, with no walk up.
    const std::vector<LibraryUse> bpmn { { "bpmn", "^1", "bpmn" } };
    EXPECT_FALSE(library::builtin_kind_bases(bpmn).closed);
    const std::vector<LibraryUse> flowchart { { "flowchart", "^1", "fc" } };
    EXPECT_TRUE(library::builtin_kind_bases(flowchart).closed);
}

TEST(FlowchartLoops, SuggestedViewsTakeNoNameTwiceNorMain)
{
    auto r = dsl::parse(R"(import "flowchart" as fc
model {
  main = fc:predefined "Main" {
    write = process "Write"
  }
  a = group "A" {
    x = fc:predefined "X" { step = process "Step" }
  }
  b = group "B" {
    x = fc:predefined "X" { step = process "Step" }
  }
}
)");
    std::vector<std::string> warnings;
    for (const auto& d : r.diagnostics) {
        warnings.push_back(d.message);
    }
    ASSERT_EQ(warnings.size(), 3U);
    EXPECT_TRUE(test::contains(warnings[0], "add `view main_2 of main`")) << warnings[0];
    EXPECT_TRUE(test::contains(warnings[1], "add `view x of a.x`")) << warnings[1];
    EXPECT_TRUE(test::contains(warnings[2], "add `view x_2 of b.x`")) << warnings[2];
}

TEST(FlowchartLoops, AScenarioViewWithAStepInsideDrawsTheDefinition)
{
    auto r = dsl::parse(R"(import "flowchart" as fc
model {
  user = person "User"
  post = fc:predefined "Post" {
    write = process "Write"
  }
  posting = scenario "Posting" {
    user -> post.write "writes"
  }
}
view main {
  include *
}
)");
    EXPECT_TRUE(r.diagnostics.empty()) << (r.diagnostics.empty() ? "" : r.diagnostics[0].message);
}

TEST(FlowchartLoops, ALineFromAPortGoesIntoALoopAtItsBeginLimit)
{
    for (const char* engine : { "layered", "fixed" }) {
        const Model model = model_of(std::string(R"(import "flowchart" as fc
model {
  a = process "A" {
    out = port
  }
  each = fc:loop "For each line" {
    price = process "Price the line"
  }
  a.out -> each
}
style a.out { side east }
view main {
  layout )") + engine
            + R"(
  include *
  pin a at 400, 0
  pin each.price at 100, 300
}
)");
        Geometry g = test::layout_with_libraries(model, "main");
        ASSERT_EQ(model.relationships.size(), 1U);
        const EdgeRoute* route = g.edges.find((*model.relationships.begin()).id);
        ASSERT_TRUE(route) << engine;
        const auto& pts = route->points;
        ASSERT_GE(pts.size(), 2U);
        const Box loop = box(g, "each");
        EXPECT_NEAR(pts.back().y, loop.y, 0.5) << engine;
        EXPECT_LE(std::abs(pts.back().x - (loop.x + loop.width / 2)), kLoopLimitWidth / 2)
            << engine;
        // Its last leg comes down into the limit, and none goes through the loop.
        EXPECT_NEAR(pts[pts.size() - 2].x, pts.back().x, 0.5) << engine;
        EXPECT_LT(pts[pts.size() - 2].y, pts.back().y) << engine;
        for (std::size_t i = 1; i < pts.size(); ++i) {
            EXPECT_FALSE(crosses(pts[i - 1], pts[i], loop)) << engine << " segment " << i;
        }
    }
}

TEST(FlowchartLoops, ALineFromAPortOfAStepInsideToItsLoopKeepsItsEnds)
{
    // The lowering warns about this line, but it can be written.
    const Model model = dsl::parse(R"(import "flowchart" as fc
model {
  each = fc:loop "For each line" {
    price = process "Price the line" {
      out = port
    }
  }
  each.price.out -> each
}
view main {
  include *
}
)")
                            .model;
    const LibraryArt art = test::builtin_art(model);
    const ResolvedView view = test::ok(resolve_view(model, "main", kind_bases(art.kinds)));
    const LayoutGraph graph
        = to_layout_graph(view, create_measure(default_theme(), art.shapes, art.kinds));
    ASSERT_EQ(graph.edges.size(), 1U);
    // As a line from the step itself: it keeps its ends, at the port and the loop, and no limit.
    EXPECT_EQ(graph.edges[0].source, "each.price");
    EXPECT_EQ(graph.edges[0].source_port, std::optional<std::string>("each.price.out"));
    EXPECT_EQ(graph.edges[0].target_port, std::nullopt);
    Geometry g = test::layout_with_libraries(model, "main");
    EXPECT_TRUE(g.edges.find(graph.edges[0].id));
}

TEST(FlowchartLoops, ALoopAsAGroupLeavesRoomForItsLimits)
{
    for (const char* engine : { "layered", "fixed" }) {
        const Model model = model_of(std::string(R"(import "flowchart" as fc
model {
  begin = start "Start"
  each = fc:loop "For each line"
  price = process "Price the line" in each
  post = process "Post" in each
  done = end "End"
  begin -> each
  price -> post
  each -> done
}
view main {
  layout )") + engine
            + R"(
  include *
}
)");
        Geometry g = test::layout_with_libraries(model, "main");
        const Box loop = box(g, "each");
        for (const char* member : { "price", "post" }) {
            const Box m = box(g, member);
            EXPECT_GE(m.y, loop.y + kLoopLimitHeight) << engine << " " << member;
            EXPECT_LE(m.y + m.height, loop.y + loop.height - kLoopLimitHeight)
                << engine << " " << member;
        }
    }
}

TEST(FlowchartLoops, AConnectorAtALoopIsOnItsLimit)
{
    for (const char* engine : { "layered", "fixed" }) {
        const Model model = model_of(std::string(R"(import "flowchart" as fc
model {
  begin = start "Start"
  each = fc:loop "For each line" {
    price = process "Price the line"
    post = process "Post"
    price -> post
  }
  done = end "End"
  into = begin -> each
  out = each -> done
}
view main {
  layout )") + engine
            + R"( direction right
  include *
  connector "A" begin -> each
  connector "B" each -> done
}
)");
        Geometry g = test::layout_with_libraries(model, "main");
        const Box loop = box(g, "each");
        const EdgeRoute* in = g.edges.find(connector_id("into", ConnectorEnd::Target));
        const EdgeRoute* out = g.edges.find(connector_id("out", ConnectorEnd::Source));
        ASSERT_TRUE(in && out) << engine;
        EXPECT_NEAR(in->points.back().y, loop.y, 0.5) << engine;
        EXPECT_NEAR(out->points.front().y, loop.y + loop.height, 0.5) << engine;
        const std::string xml = io::export_drawio(
            model, { io::DrawioPage { "main", g.nodes, g.edges } }, test::builtin_art(model));
        EXPECT_TRUE(test::contains(xml, "target=\"each#begin\"")) << engine;
        EXPECT_TRUE(test::contains(xml, "source=\"each#end\"")) << engine;
    }
}

} // namespace flowchart_loops_test
