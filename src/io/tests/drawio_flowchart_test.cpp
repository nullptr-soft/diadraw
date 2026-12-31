// draw.io's Flowchart palette read as the flowchart library's kinds (and the
// four built-in flowchart words), and its lines as the library's line kinds.

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/io/import.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"
#include "import_report_helpers.hpp"

namespace drawio_flowchart_test {

using namespace dd;
using namespace dd::io;
using dd::test::import_report::dropped;

namespace {

    /// A one-page draw.io file holding `cells` (mxCell elements) under the default
    /// layer.
    std::string page(const std::string& cells)
    {
        return R"(<mxfile><diagram name="Main"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>)"
            + cells + "</root></mxGraphModel></diagram></mxfile>";
    }

    std::string vertex(const std::string& id, const std::string& label, const std::string& style)
    {
        return "<mxCell id=\"" + id + "\" value=\"" + label + "\" style=\"" + style
            + "\" vertex=\"1\" parent=\"1\"><mxGeometry x=\"0\" y=\"0\" "
              "width=\"100\" height=\"60\" as=\"geometry\"/></mxCell>";
    }

    std::string edge(const std::string& id, const std::string& from, const std::string& to,
        const std::string& style)
    {
        return "<mxCell id=\"" + id + "\" style=\"" + style + "\" edge=\"1\" parent=\"1\" source=\""
            + from + "\" target=\"" + to
            + "\"><mxGeometry relative=\"1\" as=\"geometry\"/></mxCell>";
    }

    template <typename Items> const auto& with_drawio_id(const Items& items, std::string_view id)
    {
        for (const auto& item : items) {
            if (const std::string* v = item.properties.find(kDrawioIdProperty); v && *v == id) {
                return item;
            }
        }
        test::stop("no model item for cell " + std::string(id));
    }

    const Element& by_drawio_id(const Model& m, std::string_view id)
    {
        return with_drawio_id(m.elements, id);
    }
    const Relationship& line_by_drawio_id(const Model& m, std::string_view id)
    {
        return with_drawio_id(m.relationships, id);
    }

    constexpr const char* kStencil = "html=1;shape=mxgraph.flowchart.";

} // namespace

TEST(DrawioFlowchart, ReadsEveryPaletteStencilAsItsKind)
{
    const std::pair<const char*, const char*> cases[] = {
        { "process", "process" },
        { "decision", "decision" },
        { "data", "fc:data" },
        { "document2", "fc:document" },
        { "multi-document", "fc:documents" },
        { "predefined_process", "fc:predefined" },
        { "preparation", "fc:preparation" },
        { "manual_input", "fc:manualinput" },
        { "manual_operation", "fc:manual" },
        { "delay", "fc:delay" },
        { "display", "fc:display" },
        { "card", "fc:card" },
        { "paper_tape", "fc:papertape" },
        { "sequential_data", "fc:tape" },
        { "direct_data", "fc:drum" },
        { "database", "fc:disk" },
        { "stored_data", "fc:stored" },
        { "internal_storage", "fc:internal" },
        { "merge_or_storage", "fc:merge" },
        { "extract_or_measurement", "fc:extract" },
        { "collate", "fc:collate" },
        { "sort", "fc:sort" },
        { "parallel_mode", "fc:parallel" },
        { "annotation_2", "fc:comment" },
    };
    std::string cells;
    int n = 0;
    for (const auto& [stencil, _] : cases) {
        cells += vertex("v" + std::to_string(n++), "", kStencil + std::string(stencil));
    }
    ImportResult r = import_drawio(page(cells));
    n = 0;
    for (const auto& [stencil, kind] : cases) {
        const Element& e = by_drawio_id(r.model, "v" + std::to_string(n++));
        EXPECT_EQ(e.kind, kind) << stencil;
        // A library kind draws its own symbol; a built-in keeps draw.io's shape as
        // its look.
        if (std::string_view(kind).starts_with("fc:")) {
            EXPECT_FALSE(e.shape) << stencil;
        }
    }
    ASSERT_TRUE(r.model.libraries);
    ASSERT_EQ(r.model.libraries->size(), 1u);
    EXPECT_EQ((*r.model.libraries)[0].name, "flowchart");
    EXPECT_EQ((*r.model.libraries)[0].alias, "fc");
}

TEST(DrawioFlowchart, ReadsATerminalAsStartOrEndByItsLines)
{
    const std::string t = std::string(kStencil) + "terminator";
    const std::string note = std::string(kStencil) + "annotation_1";
    // Lines decide over labels: "Stop" with lines only leaving it is a start, and "Begin" with
    // lines only arriving an end. A comment's line is no flow: by its label, "Begin" would start.
    ImportResult r = import_drawio(
        page(vertex("s", "Stop", t) + vertex("p", "Work", "rounded=1;") + vertex("e", "Begin", t)
            + vertex("n", "Note", note) + vertex("x", "Halt", t) + vertex("y", "Open", t)
            + vertex("q", "Loop", "rounded=1;") + edge("a", "s", "p", "") + edge("b", "p", "e", "")
            + edge("c", "e", "n", "dashed=1;endArrow=none;") + edge("d", "x", "q", "")
            + edge("f", "q", "x", "") + edge("g", "y", "q", "") + edge("h", "q", "y", "")));
    EXPECT_EQ(by_drawio_id(r.model, "s").kind, "start");
    EXPECT_EQ(by_drawio_id(r.model, "e").kind, "end");
    // Lines both ways: the label says.
    EXPECT_EQ(by_drawio_id(r.model, "x").kind, "end");
    EXPECT_EQ(by_drawio_id(r.model, "y").kind, "start");
}

TEST(DrawioFlowchart, ReadsGenericShapesOnlyOnAFlowchartPage)
{
    const std::string shapes
        = vertex("d", "Input", "shape=parallelogram;perimeter=parallelogramPerimeter;")
        + vertex("h", "Init", "shape=hexagon;") + vertex("m", "Sign", "shape=trapezoid;flipV=1;");
    // A diamond beside a parallelogram is a flowchart.
    ImportResult flow = import_drawio(page(shapes + vertex("q", "Ok?", "rhombus;")));
    EXPECT_EQ(by_drawio_id(flow.model, "d").kind, "fc:data");
    EXPECT_EQ(by_drawio_id(flow.model, "h").kind, "fc:preparation");
    EXPECT_EQ(by_drawio_id(flow.model, "m").kind, "fc:manual");
    // Without one, the same shapes keep the kinds they had.
    ImportResult other = import_drawio(page(shapes));
    EXPECT_EQ(by_drawio_id(other.model, "d").kind, "process");
    EXPECT_EQ(by_drawio_id(other.model, "h").kind, "process");
    EXPECT_TRUE(!other.model.libraries || other.model.libraries->empty());
}

TEST(DrawioFlowchart, LeavesConnectorsLoopsAndLogicJunctionsAlone)
{
    ImportResult r
        = import_drawio(page(vertex("c", "1", std::string(kStencil) + "on-page_reference")
            + vertex("l", "Each", std::string(kStencil) + "loop_limit")
            + vertex("o", "", std::string(kStencil) + "or_2")
            + vertex("d", "In", "shape=parallelogram;")));
    EXPECT_EQ(by_drawio_id(r.model, "c").kind, "process");
    EXPECT_EQ(by_drawio_id(r.model, "l").kind, "process");
    EXPECT_EQ(by_drawio_id(r.model, "o").kind, "process");
    // Only a flowchart draws them, so beside them a parallelogram is data.
    EXPECT_EQ(by_drawio_id(r.model, "d").kind, "fc:data");
}

TEST(DrawioFlowchart, ShapesOnlyAFlowchartDrawsMarkItsPage)
{
    // Each on a page of its own beside a parallelogram, which then reads as data.
    for (const std::string& marker :
        { std::string(kStencil) + "loop_limit", std::string(kStencil) + "on-page_reference",
            std::string(kStencil) + "off-page_reference", std::string("shape=loopLimit;"),
            std::string("shape=offPageConnector;") }) {
        ImportResult r = import_drawio(
            page(vertex("m", "", marker) + vertex("d", "In", "shape=parallelogram;")));
        EXPECT_EQ(by_drawio_id(r.model, "d").kind, "fc:data") << marker;
    }
}

TEST(DrawioFlowchart, ReadsLineKindsFromArrowheadsAndEnds)
{
    const std::string s = kStencil;
    ImportResult r = import_drawio(page(vertex("a", "Read", s + "data")
        + vertex("b", "Update", s + "process") + vertex("n", "Note", s + "annotation_1")
        + vertex("t", "Tape", s + "sequential_data") + edge("plain", "a", "b", "endArrow=block;")
        + edge("note", "b", "n", "dashed=1;endArrow=none;")
        + edge("carry", "a", "t", "endArrow=doubleBlock;")
        + edge("later", "t", "a", "dashed=1;endArrow=block;")
        + edge("dash", "a", "b", "dashed=1;endArrow=none;")));
    EXPECT_FALSE(line_by_drawio_id(r.model, "plain").kind);
    // An annotation runs from its comment, though drawn from the step.
    const Relationship& note = line_by_drawio_id(r.model, "note");
    EXPECT_EQ(note.kind, std::optional<std::string>("fc:annotates"));
    EXPECT_EQ(note.source.element, by_drawio_id(r.model, "n").id);
    EXPECT_EQ(note.target.element, by_drawio_id(r.model, "b").id);
    EXPECT_EQ(line_by_drawio_id(r.model, "carry").kind, std::optional<std::string>("fc:transport"));
    EXPECT_EQ(line_by_drawio_id(r.model, "later").kind, std::optional<std::string>("fc:deferred"));
    EXPECT_FALSE(line_by_drawio_id(r.model, "dash").kind); // dashed, but no flow: no arrowhead
}

TEST(DrawioFlowchart, KeepsTheDrawioStyleForTheRoundTrip)
{
    const std::string style = std::string(kStencil) + "sort;fillColor=#ffcc00;";
    ImportResult r = import_drawio(page(vertex("s", "Sort", style)));
    const Element& e = by_drawio_id(r.model, "s");
    EXPECT_EQ(e.kind, "fc:sort");
    ASSERT_TRUE(e.properties.find("drawio.style"));
    EXPECT_EQ(*e.properties.find("drawio.style"), style);
}

TEST(DrawioFlowchart, ALibraryKindTakesNoneOfTheShapesKeys)
{
    // draw.io's trapezoid writes its slant as `size`; the manual operation draws its own.
    ImportResult r = import_drawio(
        page(vertex("m", "Sign", "shape=trapezoid;flipV=1;size=0.2;fillColor=#eeeeee;")
            + vertex("q", "Ok?", "rhombus;") + vertex("d", "In", "shape=parallelogram;")));
    const Model drawn = test::as_drawn(r.model);
    const Element& e = by_drawio_id(drawn, "m");
    EXPECT_EQ(e.kind, "fc:manual");
    EXPECT_FALSE(e.shape);
    ASSERT_TRUE(e.style);
    EXPECT_FALSE(e.style->find("size"));
    EXPECT_FALSE(e.style->find("flipV"));
    EXPECT_EQ(*e.style->find("fill"), "#eeeeee");
}

TEST(DrawioFlowchart, ReadsEachCellOnceWhenTwoShareAnId)
{
    // Two cells with one id: the second is dropped, and the first keeps its own kind.
    const std::string s = kStencil;
    // A line to it is a flow into the sort, not an annotation of the dropped comment.
    ImportResult r
        = import_drawio(page(vertex("p", "Step", "rounded=1;") + vertex("v", "Sort", s + "sort")
            + vertex("v", "Note", s + "annotation_1") + edge("l", "p", "v", "")));
    EXPECT_EQ(by_drawio_id(r.model, "v").kind, "fc:sort");
    const Relationship& line = line_by_drawio_id(r.model, "l");
    EXPECT_FALSE(line.kind);
    EXPECT_EQ(line.source.element, by_drawio_id(r.model, "p").id);
    // Nor when the kept cell is no flowchart symbol: the dropped comment says nothing of it.
    ImportResult oval
        = import_drawio(page(vertex("p", "Step", s + "process") + vertex("v", "Oval", "ellipse;")
            + vertex("v", "Note", s + "annotation_1") + edge("l", "p", "v", "")));
    EXPECT_FALSE(line_by_drawio_id(oval.model, "l").kind);
    // Nor does it make the page a flowchart.
    ImportResult plain = import_drawio(page(vertex("v", "Oval", "ellipse;")
        + vertex("v", "Note", s + "annotation_1") + vertex("d", "In", "shape=parallelogram;")));
    EXPECT_EQ(by_drawio_id(plain.model, "d").kind, "process");
    EXPECT_TRUE(!plain.model.libraries || plain.model.libraries->empty());
}

TEST(DrawioFlowchart, NamesTheLibraryAroundAnElementCalledFc)
{
    const std::string s = kStencil;
    ImportResult r
        = import_drawio(page(vertex("fc", "fc", "rounded=1;") + vertex("d", "Read", s + "data")));
    ASSERT_TRUE(r.model.libraries);
    ASSERT_EQ(r.model.libraries->size(), 1u);
    const std::string alias = (*r.model.libraries)[0].alias;
    EXPECT_NE(alias, "fc");
    EXPECT_EQ(by_drawio_id(r.model, "d").kind, alias + ":data");
    EXPECT_TRUE(r.model.elements.contains("fc"));
}

TEST(DrawioFlowchart, NamesTheLibraryAroundANestedElementCalledFc)
{
    const std::string s = kStencil;
    const std::string child
        = "<mxCell id=\"c\" value=\"fc\" style=\"rounded=1;\" vertex=\"1\" parent=\"g\">"
          "<mxGeometry x=\"10\" y=\"30\" width=\"60\" height=\"30\" as=\"geometry\"/></mxCell>";
    // The data symbol sits beside it in the pool, so the library is named after `pool.fc` is.
    const std::string data = "<mxCell id=\"d\" value=\"Read\" style=\"" + s
        + "data\" vertex=\"1\" parent=\"g\">"
          "<mxGeometry x=\"90\" y=\"30\" width=\"60\" height=\"30\" as=\"geometry\"/></mxCell>";
    ImportResult r = import_drawio(page(vertex("g", "pool", "swimlane;") + child + data));
    ASSERT_TRUE(r.model.libraries);
    const std::string alias = (*r.model.libraries)[0].alias;
    EXPECT_EQ(alias, "fc2");
    EXPECT_EQ(by_drawio_id(r.model, "c").id, "pool.fc");
    for (const auto& e : r.model.elements) {
        EXPECT_NE(last_name(e.id), alias) << e.id;
    }
    // A later element called fc steps around the alias too.
    ImportResult later
        = import_drawio(page(vertex("d", "Read", s + "data") + vertex("fc", "fc", "rounded=1;")));
    for (const auto& e : later.model.elements) {
        EXPECT_NE(last_name(e.id), "fc") << e.id;
    }
}

TEST(DrawioFlowchart, TurnsAnAnnotationDrawnToItsCommentEndForEnd)
{
    const std::string s = kStencil;
    ImportResult r = import_drawio(
        page(vertex("b", "Update", s + "process") + vertex("n", "Note", s + "annotation_1")
            + edge("y", "b", "n",
                "dashed=1;exitX=1;exitY=0.5;entryX=0;entryY=0.5;sourcePortConstraint=east;")));
    const Model drawn = test::as_drawn(r.model);
    const Relationship& line = line_by_drawio_id(drawn, "y");
    EXPECT_EQ(line.source.element, by_drawio_id(r.model, "n").id);
    // draw.io's classic head stays at the comment, now the line's start.
    ASSERT_TRUE(line.style);
    ASSERT_TRUE(line.style->find("startArrow") && line.style->find("endArrow"));
    EXPECT_EQ(*line.style->find("startArrow"), "classic");
    EXPECT_EQ(*line.style->find("endArrow"), "none");
    // The style kept for the export describes the turned line's ends.
    ASSERT_TRUE(line.properties.find("drawio.style"));
    EXPECT_EQ(*line.properties.find("drawio.style"),
        "dashed=1;entryX=1;entryY=0.5;exitX=0;exitY=0.5;targetPortConstraint=east;startArrow="
        "classic;endArrow=none;");
}

TEST(DrawioFlowchart, TurnsAnAnnotationsLabelAndRouteWithIt)
{
    const std::string s = kStencil;
    // A labelled line in draw.io's sequence style, its label 0.5 back from the middle and 10 to its
    // left.
    const std::string line
        = "<mxCell id=\"y\" value=\"why\" style=\"edgeStyle=sequenceEdgeStyle;dashed=1;\" "
          "edge=\"1\" parent=\"1\" "
          "source=\"b\" target=\"n\"><mxGeometry x=\"-0.5\" y=\"10\" relative=\"1\" "
          "as=\"geometry\"/></mxCell>";
    ImportResult r = import_drawio(page(vertex("b", "Update", s + "process")
        + vertex("n", "Note", s + "annotation_1;spacingLeft=5;boundedLbl=1") + line
        + vertex("m", "More", s + "annotation_2")
        + edge("z", "n", "m", "dashed=1;endArrow=none;")));
    const Model drawn = test::as_drawn(r.model);
    const Relationship& turned = line_by_drawio_id(drawn, "y");
    EXPECT_EQ(turned.source.element, by_drawio_id(r.model, "n").id);
    ASSERT_TRUE(turned.style && turned.style->find("labelAt"));
    EXPECT_EQ(*turned.style->find("labelAt"), "0.5,-10"); // along and away, both from the other end
    // Not routed as a message measured on the drawn ends.
    for (const auto& v : drawn.views) {
        for (const auto& h : v.hints) {
            if (const auto* route = std::get_if<RouteHint>(&h)) {
                EXPECT_NE(route->relationship, turned.id);
            }
        }
    }
    // A comment keeps its label's room, and a line between two comments has no kind.
    const Element& note = by_drawio_id(drawn, "n");
    ASSERT_TRUE(note.style && note.style->find("spacingLeft"));
    EXPECT_EQ(*note.style->find("spacingLeft"), "5");
    EXPECT_FALSE(note.style->find("boundedLbl")); // only draw.io's own shapes read it
    EXPECT_FALSE(line_by_drawio_id(r.model, "z").kind);
}

TEST(DrawioFlowchart, WritesTextThatReadsBack)
{
    const std::string s = kStencil;
    // An element called fc numbers the alias; the annotation is drawn to its comment.
    ImportResult r = import_drawio(page(vertex("fc", "fc", "rounded=1;")
        + vertex("a", "Read", s + "data") + vertex("b", "Update", s + "process")
        + vertex("n", "", s + "annotation_1") + edge("x", "a", "b", "endArrow=doubleBlock;")
        + edge("y", "b", "n", "dashed=1;endArrow=none;")));
    const std::string text = dsl::print(r.model);
    auto back = dsl::parse(text);
    for (const auto& d : back.diagnostics) {
        EXPECT_NE(d.severity, dsl::Severity::Error) << d.message << "\n" << text;
    }
    EXPECT_EQ(dsl::print(back.model), text);
}

TEST(DrawioFlowchart, AFlowchartLineHasNoUmlEnds)
{
    const std::string s = kStencil;
    // A label near an end that reads as a multiplicity, and a diamond end: UML would take both as
    // an association's end facts, but a flowchart line keeps its label and look.
    const std::string near_end
        = "<mxCell id=\"l\" value=\"1\" style=\"endArrow=none;\" edge=\"1\" parent=\"1\" "
          "source=\"n\" "
          "target=\"p\"><mxGeometry x=\"0.9\" relative=\"1\" as=\"geometry\"/></mxCell>";
    ImportResult r = import_drawio(page(vertex("p", "Step", s + "process")
        + vertex("n", "Why", s + "annotation_1") + vertex("d", "Disk", s + "database") + near_end
        + edge("m", "d", "p", "endArrow=doubleBlock;startArrow=diamond;")));
    const Model drawn = test::as_drawn(r.model);
    const Relationship& note = line_by_drawio_id(drawn, "l");
    EXPECT_EQ(note.kind, std::optional<std::string>("fc:annotates"));
    EXPECT_EQ(note.label, std::optional<std::string>("1"));
    const Relationship& carry = line_by_drawio_id(drawn, "m");
    EXPECT_EQ(carry.kind, std::optional<std::string>("fc:transport"));
    ASSERT_TRUE(carry.style && carry.style->find("startArrow"));
    EXPECT_EQ(*carry.style->find("startArrow"), "diamond");
}

TEST(DrawioFlowchart, LeavesAUmlPageToTheUmlRules)
{
    const std::string s = kStencil;
    ImportResult r
        = import_drawio(page(vertex("a", "Clerk", "shape=umlActor;verticalLabelPosition=bottom;")
            + vertex("q", "Ok?", s + "decision") + vertex("p", "File", s + "process")
            + vertex("d", "In", "shape=parallelogram;") + edge("x", "a", "p", "")));
    EXPECT_EQ(by_drawio_id(r.model, "a").kind, "uml:actor");
    EXPECT_EQ(by_drawio_id(r.model, "q").kind, "decision");
    EXPECT_EQ(by_drawio_id(r.model, "d").kind,
        "process"); // not data: the page is not read as a flowchart
    if (r.model.libraries) {
        EXPECT_TRUE(std::ranges::none_of(
            *r.model.libraries, [](const auto& u) { return u.name == "flowchart"; }));
    }
}

TEST(DrawioFlowchart, KeepsDrawiosLookWhereTheKindsDiffers)
{
    const std::string s = kStencil;
    ImportResult r = import_drawio(page(vertex("p", "Step", s + "process")
        + vertex("n", "Why", s + "annotation_1") + vertex("d", "Disk", s + "database")
        + edge("a", "n", "p", "") + edge("t", "d", "p", "dashed=1;")));
    // A solid comment line drawn with draw.io's classic arrowhead stays so.
    const Model drawn = test::as_drawn(r.model);
    const Relationship& note = line_by_drawio_id(drawn, "a");
    EXPECT_EQ(note.kind, std::optional<std::string>("fc:annotates"));
    ASSERT_TRUE(note.style && note.style->find("dashed") && note.style->find("endArrow"));
    EXPECT_EQ(*note.style->find("dashed"), "0");
    EXPECT_EQ(*note.style->find("endArrow"), "classic");
    // A dashed flow keeps draw.io's dashes, not the deferred kind's dots.
    const Relationship& later = line_by_drawio_id(drawn, "t");
    EXPECT_EQ(later.kind, std::optional<std::string>("fc:deferred"));
    ASSERT_TRUE(later.style && later.style->find("dashPattern"));
    EXPECT_EQ(*later.style->find("dashPattern"), "3 3");
    // A comment's label stays where draw.io put it.
    const Element& why = by_drawio_id(drawn, "n");
    ASSERT_TRUE(why.style && why.style->find("align"));
    EXPECT_EQ(*why.style->find("align"), "center");
}

TEST(DrawioFlowchart, KeepsTheCellsOwnLookWhereItSetsTheKey)
{
    const std::string s = kStencil;
    ImportResult r = import_drawio(page(vertex("p", "Step", s + "process")
        + vertex("n", "Why", s + "annotation_1") + vertex("d", "Disk", s + "database")
        + edge("a", "n", "p", "endArrow=;") + edge("t", "d", "p", "dashed=1;dashPattern=8 8;")));
    // An empty arrowhead is none, as draw.io drew it; a solid line writes no pattern.
    const Model drawn = test::as_drawn(r.model);
    const Relationship& note = line_by_drawio_id(drawn, "a");
    ASSERT_TRUE(note.style && note.style->find("endArrow"));
    EXPECT_EQ(*note.style->find("endArrow"), "none");
    EXPECT_FALSE(note.style->find("dashPattern"));
    // A dashed flow keeps its own pattern.
    const Relationship& later = line_by_drawio_id(drawn, "t");
    ASSERT_TRUE(later.style && later.style->find("dashPattern"));
    EXPECT_EQ(*later.style->find("dashPattern"), "8 8");
}

TEST(DrawioFlowchart, APlainFlowBetweenStepsHasNoUmlEnds)
{
    const std::string s = kStencil;
    // A plain flow with a "1" near its end and a label child at its start: UML would read both as
    // an association's multiplicities; between two flowchart steps both join the label.
    const std::string flow
        = "<mxCell id=\"f\" value=\"1\" style=\"endArrow=none;\" edge=\"1\" parent=\"1\" "
          "source=\"d\" "
          "target=\"p\"><mxGeometry x=\"0.9\" relative=\"1\" as=\"geometry\"/></mxCell>"
          "<mxCell id=\"fl\" value=\"0..*\" style=\"edgeLabel;\" vertex=\"1\" connectable=\"0\" "
          "parent=\"f\">"
          "<mxGeometry x=\"-0.9\" relative=\"1\" as=\"geometry\"/></mxCell>";
    ImportResult r = import_drawio(
        page(vertex("p", "Step", s + "process") + vertex("d", "Disk", s + "database") + flow));
    const Relationship& line = line_by_drawio_id(r.model, "f");
    EXPECT_FALSE(line.kind);
    EXPECT_TRUE(line.source_end.empty());
    EXPECT_TRUE(line.target_end.empty());
    EXPECT_EQ(line.label, std::optional<std::string>("1 0..*"));
    ASSERT_TRUE(r.model.libraries);
    EXPECT_TRUE(
        std::ranges::none_of(*r.model.libraries, [](const auto& u) { return u.name == "uml"; }));
}

TEST(DrawioFlowchart, TheNoteCountsTheLibrarysKinds)
{
    const std::string s = kStencil;
    ImportResult r = import_drawio(
        page(vertex("p", "Step", s + "process") + vertex("d", "Disk", s + "database")
            + vertex("n", "Why", s + "annotation_1") + edge("a", "n", "p", "")));
    bool found = false;
    for (const auto& note : r.report.notes) {
        if (note.find("flowchart") != std::string::npos) {
            found = true;
            EXPECT_EQ(note,
                "2 shapes and 1 lines on flowchart pages were read as kinds of the flowchart "
                "library");
        }
    }
    EXPECT_TRUE(found);
}

TEST(DrawioFlowchart, ReadsAnEmptyValueAsDrawiosDefault)
{
    const std::string s = kStencil;
    ImportResult r = import_drawio(page(vertex("p", "Step", s + "process")
        + vertex("n", "Why", s + "annotation_1") + vertex("d", "Disk", s + "database")
        + edge("a", "n", "p", "dashed=;") + edge("h", "d", "p", "dashed=1;endArrow=;")));
    // An empty `dashed` is solid, and a solid line writes no pattern.
    const Model drawn = test::as_drawn(r.model);
    const Relationship& note = line_by_drawio_id(drawn, "a");
    ASSERT_TRUE(note.style && note.style->find("dashed"));
    EXPECT_EQ(*note.style->find("dashed"), "0");
    EXPECT_FALSE(note.style->find("dashPattern"));
    // A dashed flow with an empty arrowhead is headless: no deferred flow.
    EXPECT_FALSE(line_by_drawio_id(drawn, "h").kind);
}

TEST(DrawioFlowchart, ALineFromAStepHasNoUmlEnds)
{
    const std::string s = kStencil;
    // The database makes the page a flowchart; the plain rectangle is no step.
    const std::string flow
        = "<mxCell id=\"f\" value=\"1\" style=\"endArrow=none;\" edge=\"1\" parent=\"1\" "
          "source=\"p\" "
          "target=\"r\"><mxGeometry x=\"0.9\" relative=\"1\" as=\"geometry\"/></mxCell>";
    ImportResult r = import_drawio(page(vertex("p", "Step", s + "process")
        + vertex("d", "Disk", s + "database") + vertex("r", "Plain", "rounded=0;") + flow));
    const Relationship& line = line_by_drawio_id(r.model, "f");
    EXPECT_FALSE(line.kind);
    EXPECT_TRUE(line.source_end.empty());
    EXPECT_TRUE(line.target_end.empty());
    EXPECT_EQ(line.label, std::optional<std::string>("1"));
}

TEST(DrawioFlowchart, ALooseLineFromAStepHasNoUmlEnds)
{
    const std::string s = kStencil;
    const std::string loose = "<mxCell id=\"f\" value=\"1\" style=\"endArrow=none;\" edge=\"1\" "
                              "parent=\"1\" source=\"d\">"
                              "<mxGeometry x=\"0.9\" relative=\"1\" as=\"geometry\"><mxPoint "
                              "x=\"300\" y=\"300\" as=\"targetPoint\"/>"
                              "</mxGeometry></mxCell>";
    ImportResult r = import_drawio(page(vertex("d", "Disk", s + "database") + loose));
    const Relationship& line = line_by_drawio_id(r.model, "f");
    EXPECT_FALSE(line.kind);
    EXPECT_TRUE(line.target_end.empty());
    EXPECT_EQ(line.label, std::optional<std::string>("1"));
    ASSERT_TRUE(r.model.libraries);
    EXPECT_TRUE(
        std::ranges::none_of(*r.model.libraries, [](const auto& u) { return u.name == "uml"; }));
}

TEST(DrawioFlowchart, AnEmptyArrowheadIsNoSecondDirection)
{
    const std::string s = kStencil;
    ImportResult r = import_drawio(
        page(vertex("p", "Step", s + "process") + vertex("d", "Disk", s + "database")
            + edge("f", "d", "p", "startArrow=classic;endArrow=;")));
    EXPECT_FALSE(line_by_drawio_id(r.model, "f").bidirectional);
}

namespace {

    /// A vertex at (x, y), inside `parent`.
    std::string placed(const std::string& id, const std::string& label, const std::string& style,
        int x, int y, const std::string& parent = "1", int width = 100, int height = 60)
    {
        return "<mxCell id=\"" + id + "\" value=\"" + label + "\" style=\"" + style
            + "\" vertex=\"1\" parent=\"" + parent + "\"><mxGeometry x=\"" + std::to_string(x)
            + "\" y=\"" + std::to_string(y) + "\" width=\"" + std::to_string(width) + "\" height=\""
            + std::to_string(height) + "\" as=\"geometry\"/></mxCell>";
    }

    /// Whether a line runs from the element with drawio id `from` to the one with `to`.
    bool has_line(const Model& m, std::string_view from, std::string_view to)
    {
        const ElementId& a = by_drawio_id(m, from).id;
        const ElementId& b = by_drawio_id(m, to).id;
        return std::ranges::any_of(m.relationships,
            [&](const Relationship& r) { return r.source.element == a && r.target.element == b; });
    }

    bool has_drawio_id(const Model& m, std::string_view id)
    {
        return std::ranges::any_of(m.elements, [&](const Element& e) {
            const std::string* v = e.properties.find(kDrawioIdProperty);
            return v && *v == id;
        });
    }

    std::vector<ConnectorHint> connectors_of(const View& v)
    {
        std::vector<ConnectorHint> out;
        for (const auto& h : v.hints) {
            if (const auto* c = std::get_if<ConnectorHint>(&h)) {
                out.push_back(*c);
            }
        }
        return out;
    }

} // namespace

TEST(DrawioFlowchart, PairsLoopLimitsIntoALoopThatOwnsItsBody)
{
    const std::string s = kStencil;
    // Before, the loop (Each line: Read, Count), after; a flow back from Count to Before is not in
    // it.
    ImportResult r = import_drawio(page(placed("s", "Before", s + "process", 200, 0)
        + placed("b", "Each line", s + "loop_limit", 200, 100)
        + placed("x", "Read", s + "process", 200, 200)
        + placed("y", "Count", s + "process", 200, 300)
        + placed("e", "Each line", s + "loop_limit;flipV=1", 200, 400)
        + placed("t", "After", s + "process", 200, 500) + edge("f1", "s", "b", "")
        + edge("f2", "b", "x", "") + edge("f3", "x", "y", "") + edge("f4", "y", "e", "")
        + edge("f5", "e", "t", "") + edge("f6", "y", "s", "")));
    const Element& loop = by_drawio_id(r.model, "b");
    EXPECT_EQ(loop.kind, "fc:loop");
    EXPECT_EQ(loop.name, "Each line");
    EXPECT_FALSE(loop.properties.find("drawio.style")); // the export writes both limits again
    EXPECT_FALSE(has_drawio_id(r.model, "e")); // the end limit is the loop's
    EXPECT_EQ(by_drawio_id(r.model, "x").parent, std::optional<ElementId>(loop.id));
    EXPECT_EQ(by_drawio_id(r.model, "y").parent, std::optional<ElementId>(loop.id));
    EXPECT_FALSE(by_drawio_id(r.model, "s").parent);
    EXPECT_TRUE(has_line(r.model, "s", "b"));
    EXPECT_TRUE(has_line(r.model, "b", "t"));
    EXPECT_TRUE(has_line(r.model, "x", "y"));
    EXPECT_TRUE(has_line(r.model, "y", "s"));
    EXPECT_FALSE(has_line(r.model, "b", "x")); // the loop draws its own flows to its body
    EXPECT_FALSE(has_line(r.model, "y", "b"));
    // The loop's box takes in both limits and the steps between.
    const View& v = *r.model.views.find("Main");
    bool pinned = false;
    for (const auto& h : v.hints) {
        if (const auto* p = std::get_if<PinAtHint>(&h); p && p->element == loop.id) {
            pinned = true;
            EXPECT_EQ(p->y, 100);
            EXPECT_EQ(p->height, std::optional<double>(360));
        }
    }
    EXPECT_TRUE(pinned);
}

namespace {

    /// The views of the model `source` declares, exported to draw.io as a host exports them (with
    /// the built-in libraries the model uses), one page per view.
    std::string exported_model(const Model& model, std::initializer_list<std::string_view> views)
    {
        std::vector<DrawioPage> pages;
        for (std::string_view v : views) {
            Geometry g = test::layout_with_libraries(model, v);
            pages.push_back(DrawioPage { std::string(v), std::move(g.nodes), std::move(g.edges) });
        }
        return export_drawio(model, pages, test::builtin_art(model));
    }

    /// The same for a model `source` declares with no diagnostic at all.
    std::string exported(
        const std::string& source, std::initializer_list<std::string_view> views = { "Main" })
    {
        return exported_model(test::parsed_model(source), views);
    }

    /// The same for a model `source` declares with warnings (no errors).
    std::string exported_with_warnings(const std::string& source)
    {
        const dsl::ParseResult r = dsl::parse(source);
        for (const auto& d : r.diagnostics) {
            if (d.severity == dsl::Severity::Error) {
                ADD_FAILURE() << d.line << ": " << d.message;
            }
        }
        return exported_model(r.model, { "Main" });
    }

    const Element& by_kind(const Model& m, std::string_view kind)
    {
        for (const Element& e : m.elements) {
            if (e.kind == kind) {
                return e;
            }
        }
        test::stop("no element of kind " + std::string(kind));
    }

} // namespace

TEST(DrawioFlowchart, ReadsTheExportsLoopBack)
{
    // The export draws the loop as a group holding both limits and the body, and the lines into
    // and out of the loop to its limits.
    const std::string drawio = exported("import \"flowchart\" as fc\n"
                                        "model {\n  Start = start\n  Each = fc:loop \"Each line\" "
                                        "{\n    Read = process\n  }\n  End = end\n"
                                        "  Start -> Each\n  Each -> End\n  Each.Read -> End "
                                        "\"stop\"\n}\nview Main { include ** }\n");
    ImportResult r = import_drawio(drawio);
    const Element& loop = by_kind(r.model, "fc:loop");
    EXPECT_EQ(loop.name, "Each line") << drawio;
    EXPECT_EQ(by_drawio_id(r.model, "Each.Read").parent, std::optional<ElementId>(loop.id));
    EXPECT_EQ(std::ranges::count_if(
                  r.model.elements, [](const Element& e) { return e.name == "Each line"; }),
        1);
    auto joins = [&](const ElementId& from, const ElementId& to) {
        return std::ranges::any_of(r.model.relationships, [&](const Relationship& line) {
            return line.source.element == from && line.target.element == to;
        });
    };
    EXPECT_TRUE(joins(by_drawio_id(r.model, "Start").id, loop.id));
    EXPECT_TRUE(joins(loop.id, by_drawio_id(r.model, "End").id));
    EXPECT_TRUE(
        joins(by_drawio_id(r.model, "Each.Read").id, by_drawio_id(r.model, "End").id)); // a break
    EXPECT_TRUE(r.report.dropped.empty()) << r.report.dropped.front().message;
}

TEST(DrawioFlowchart, JoinsConnectorsIntoTheLineTheyStandFor)
{
    const std::string s = kStencil;
    const std::string ref = "shape=mxgraph.flowchart.on-page_reference;";
    ImportResult r = import_drawio(page(placed("a", "Read", s + "process", 0, 0)
        + placed("b", "Write", s + "process", 300, 0) + placed("c1", "A", ref, 0, 100, "1", 30, 30)
        + placed("c2", "A", ref, 300, -100, "1", 30, 30)
        + placed("u", "Unpaired", ref, 500, 100, "1", 30, 30) + edge("f1", "a", "c1", "")
        + edge("f2", "c2", "b", "") + edge("f3", "b", "u", "")));
    EXPECT_TRUE(has_line(r.model, "a", "b"));
    EXPECT_FALSE(has_drawio_id(r.model, "c1"));
    EXPECT_FALSE(has_drawio_id(r.model, "c2"));
    EXPECT_TRUE(has_drawio_id(r.model, "u")); // a connector without its other half stays
    const auto hints = connectors_of(*r.model.views.find("Main"));
    ASSERT_EQ(hints.size(), 1u);
    EXPECT_EQ(hints[0].label, "A");
}

// draw.io draws no arrowheads on a double line, so a joined one takes no kind from them.
TEST(DrawioFlowchart, JoinsADoubleLineWithoutAKindFromItsArrowheads)
{
    const std::string s = kStencil;
    const std::string ref = "shape=mxgraph.flowchart.on-page_reference;";
    const std::string link = "shape=link;endArrow=doubleBlock;";
    ImportResult r = import_drawio(page(placed("a", "Read", s + "process", 0, 0)
        + placed("b", "Write", s + "process", 300, 0) + placed("c1", "A", ref, 0, 100, "1", 30, 30)
        + placed("c2", "A", ref, 300, -100, "1", 30, 30) + edge("f1", "a", "c1", link)
        + edge("f2", "c2", "b", link)));
    ASSERT_TRUE(has_line(r.model, "a", "b"));
    const ElementId& a = by_drawio_id(r.model, "a").id;
    for (const auto& line : r.model.relationships) {
        if (line.source.element == a) {
            EXPECT_FALSE(line.kind) << *line.kind;
        }
    }
}

TEST(DrawioFlowchart, JoinsOffPageConnectorsAcrossPages)
{
    const std::string s = kStencil;
    auto one_page = [](const std::string& name, const std::string& cells) {
        return "<diagram name=\"" + name
            + "\"><mxGraphModel><root><mxCell id=\"0\"/><mxCell id=\"1\" parent=\"0\"/>" + cells
            + "</root></mxGraphModel></diagram>";
    };
    const std::string off = "shape=offPageConnector;";
    ImportResult r = import_drawio("<mxfile>"
        + one_page("One",
            placed("a", "Read", s + "process", 0, 0) + placed("c", "B", off, 0, 100, "1", 30, 30)
                + edge("f1", "a", "c", ""))
        + one_page("Two",
            placed("d", "B", off, 0, 0, "1", 30, 30) + placed("b", "Write", s + "process", 0, 100)
                + edge("f2", "d", "b", ""))
        + "</mxfile>");
    EXPECT_TRUE(has_line(r.model, "a", "b"));
    EXPECT_FALSE(has_drawio_id(r.model, "c"));
    EXPECT_FALSE(has_drawio_id(r.model, "d"));
    for (const char* view : { "One", "Two" }) {
        const auto hints = connectors_of(*r.model.views.find(view));
        ASSERT_EQ(hints.size(), 1u) << view;
        EXPECT_EQ(hints[0].label, "B");
    }
}

TEST(DrawioFlowchart, ReadsLanesAsGroupsTheirStepsAreIn)
{
    const std::string s = kStencil;
    ImportResult r
        = import_drawio(page(placed("pool", "Orders", "swimlane;horizontal=0;", 0, 0, "1", 600, 300)
            + placed("l1", "Customer", "swimlane;horizontal=0;", 30, 0, "pool", 570, 150)
            + placed("l2", "Sales", "swimlane;horizontal=0;", 30, 150, "pool", 570, 150)
            + placed("a", "Place order", s + "process", 60, 40, "l1")
            + placed("b", "Check stock", s + "data", 60, 40, "l2") + edge("f1", "a", "b", "")));
    const Element& pool = by_drawio_id(r.model, "pool");
    const Element& customer = by_drawio_id(r.model, "l1");
    EXPECT_EQ(customer.kind, "group");
    const Element& order = by_drawio_id(r.model, "a");
    EXPECT_EQ(order.parent, std::optional<ElementId>(pool.id));
    EXPECT_EQ(order.member_of, std::vector<ElementId> { customer.id });
    const Element& check = by_drawio_id(r.model, "b");
    EXPECT_EQ(check.member_of, std::vector<ElementId> { by_drawio_id(r.model, "l2").id });
    EXPECT_TRUE(has_line(r.model, "a", "b"));
}

namespace {

    /// A loop "Each" from (200, 100) to (200, 400), its limits `b` and `e`, and `cells` beside it.
    std::string with_loop(const std::string& cells)
    {
        const std::string s = kStencil;
        return placed("b", "Each", s + "loop_limit", 200, 100)
            + placed("e", "Each", s + "loop_limit;flipV=1", 200, 400) + cells;
    }

} // namespace

TEST(DrawioFlowchart, AGroupDrawnRoundAChartIsNotTheLoop)
{
    const std::string s = kStencil;
    // A user grouped the whole chart; the lines to the limits say it is not the export's loop.
    ImportResult r = import_drawio(page(placed("g", "", "group;", 0, 0, "1", 600, 600)
        + placed("s", "Start", s + "terminator", 200, 0, "g")
        + placed("b", "Each", s + "loop_limit", 200, 100, "g")
        + placed("x", "Read", s + "process", 200, 200, "g")
        + placed("e", "Each", s + "loop_limit;flipV=1", 200, 400, "g")
        + placed("t", "End", s + "terminator", 200, 500, "g") + edge("f1", "s", "b", "")
        + edge("f2", "b", "x", "") + edge("f3", "x", "e", "") + edge("f4", "e", "t", "")));
    const Element& loop = by_drawio_id(r.model, "b");
    EXPECT_EQ(loop.kind, "fc:loop");
    EXPECT_EQ(by_drawio_id(r.model, "x").parent, std::optional<ElementId>(loop.id));
    EXPECT_NE(by_drawio_id(r.model, "s").parent, std::optional<ElementId>(loop.id));
    EXPECT_TRUE(has_line(r.model, "s", "b"));
    EXPECT_TRUE(has_line(r.model, "b", "t"));
}

TEST(DrawioFlowchart, LoopsInEachOthersBodiesDoNotHang)
{
    const std::string s = kStencil;
    // Each limit pair's body holds the other's begin limit; a third loop's line reaches one.
    ImportResult r = import_drawio(page(placed("b1", "One", s + "loop_limit", 0, 0)
        + placed("e1", "One", s + "loop_limit;flipV=1", 0, 400)
        + placed("b2", "Two", s + "loop_limit", 0, 100)
        + placed("e2", "Two", s + "loop_limit;flipV=1", 0, 300)
        + placed("b3", "Three", s + "loop_limit", 300, 0)
        + placed("x", "Read", s + "process", 300, 100)
        + placed("e3", "Three", s + "loop_limit;flipV=1", 300, 200) + edge("f1", "b1", "b2", "")
        + edge("f2", "b2", "e1", "") + edge("f3", "b2", "b1", "") + edge("f4", "b1", "e2", "")
        + edge("f5", "b3", "x", "") + edge("f6", "x", "e3", "") + edge("f7", "e3", "b1", "")));
    EXPECT_EQ(by_drawio_id(r.model, "b3").kind, "fc:loop");
}

TEST(DrawioFlowchart, NestsALoopInsideALoop)
{
    const std::string s = kStencil;
    ImportResult r = import_drawio(page(placed("b", "Each file", s + "loop_limit", 200, 0)
        + placed("c", "Each line", s + "loop_limit", 200, 100)
        + placed("x", "Read", s + "process", 200, 200)
        + placed("d", "Each line", s + "loop_limit;flipV=1", 200, 300)
        + placed("e", "Each file", s + "loop_limit;flipV=1", 200, 400) + edge("f1", "b", "c", "")
        + edge("f2", "c", "x", "") + edge("f3", "x", "d", "") + edge("f4", "d", "e", "")));
    const Element& outer = by_drawio_id(r.model, "b");
    const Element& inner = by_drawio_id(r.model, "c");
    EXPECT_EQ(inner.kind, "fc:loop");
    EXPECT_EQ(inner.parent, std::optional<ElementId>(outer.id));
    EXPECT_EQ(by_drawio_id(r.model, "x").parent, std::optional<ElementId>(inner.id));
}

TEST(DrawioFlowchart, ReportsALineTheLoopCannotKeep)
{
    const std::string s = kStencil;
    // A labelled entry flow, and a break from a decision deep in the body to the end limit.
    ImportResult r = import_drawio(page(with_loop(placed("x", "Read", s + "process", 200, 200)
        + placed("q", "Done?", s + "decision", 200, 300)
        + "<mxCell id=\"f1\" value=\"i &lt; n\" style=\"\" edge=\"1\" parent=\"1\" source=\"b\" "
          "target=\"x\">"
          "<mxGeometry relative=\"1\" as=\"geometry\"/></mxCell>"
        + edge("f2", "x", "q", "") + edge("f3", "q", "x", "") + edge("f4", "q", "e", ""))));
    EXPECT_EQ(by_drawio_id(r.model, "b").kind, "fc:loop");
    EXPECT_TRUE(dropped(r, "Line f1 ")) << "a labelled line is reported";
    EXPECT_TRUE(dropped(r, "Line f4 "))
        << "a break from a step that goes on in the loop is reported";
    EXPECT_FALSE(has_line(r.model, "b", "x"));
}

TEST(DrawioFlowchart, KeepsALoopInALane)
{
    const std::string s = kStencil;
    ImportResult r
        = import_drawio(page(placed("pool", "Orders", "swimlane;horizontal=0;", 0, 0, "1", 600, 600)
            + placed("l", "Clerk", "swimlane;horizontal=0;", 30, 0, "pool", 570, 600)
            + placed("b", "Each", s + "loop_limit", 100, 50, "l")
            + placed("x", "Read", s + "process", 100, 150, "l")
            + placed("e", "Each", s + "loop_limit;flipV=1", 100, 250, "l")
            + edge("f1", "b", "x", "") + edge("f2", "x", "e", "")));
    const Element& loop = by_drawio_id(r.model, "b");
    const Element& lane = by_drawio_id(r.model, "l");
    EXPECT_EQ(loop.kind, "fc:loop");
    EXPECT_EQ(loop.parent, std::optional<ElementId>(by_drawio_id(r.model, "pool").id));
    EXPECT_EQ(loop.member_of, std::vector<ElementId> { lane.id });
    EXPECT_EQ(by_drawio_id(r.model, "x").parent, std::optional<ElementId>(loop.id));
}

TEST(DrawioFlowchart, LeavesConnectorsWithSeveralWaysOut)
{
    const std::string s = kStencil;
    const std::string ref = "shape=mxgraph.flowchart.on-page_reference;";
    // Two "X" circles lines leave by: the line in cannot be one line on.
    ImportResult r = import_drawio(page(placed("a", "Read", s + "process", 0, 0)
        + placed("c1", "X", ref, 0, 100, "1", 30, 30) + placed("c2", "X", ref, 300, 0, "1", 30, 30)
        + placed("c3", "X", ref, 300, 200, "1", 30, 30)
        + placed("b1", "One", s + "process", 300, 100)
        + placed("b2", "Two", s + "process", 300, 300) + edge("f1", "a", "c1", "")
        + edge("f2", "c2", "b1", "") + edge("f3", "c3", "b2", "")));
    EXPECT_TRUE(has_drawio_id(r.model, "c1"));
    EXPECT_TRUE(has_drawio_id(r.model, "c2"));
    EXPECT_TRUE(connectors_of(*r.model.views.find("Main")).empty());
}

TEST(DrawioFlowchart, AJoinedLineKeepsItsKindAndReportsWhatItDrops)
{
    const std::string s = kStencil;
    const std::string ref = "shape=mxgraph.flowchart.on-page_reference;";
    ImportResult r = import_drawio(
        page(placed("a", "Read", s + "process", 0, 0) + placed("b", "Write", s + "process", 300, 0)
            + placed("n", "Why", s + "annotation_1", 0, 300)
            + placed("c1", "A", ref, 0, 100, "1", 30, 30)
            + placed("c2", "A", ref, 300, -100, "1", 30, 30) + edge("f1", "a", "c1", "dashed=1;")
            + "<mxCell id=\"f2\" value=\"arrive\" style=\"\" edge=\"1\" parent=\"1\" source=\"c2\" "
              "target=\"b\">"
              "<mxGeometry relative=\"1\" as=\"geometry\"/></mxCell>"
            + edge("f3", "n", "c1", "dashed=1;endArrow=none;")));
    const Model& m = r.model;
    const auto line = std::ranges::find_if(m.relationships, [&](const Relationship& l) {
        return l.source.element == by_drawio_id(m, "a").id
            && l.target.element == by_drawio_id(m, "b").id;
    });
    ASSERT_NE(line, m.relationships.end());
    EXPECT_EQ(line->kind, std::optional<std::string>("fc:deferred")); // dashed between two steps
    EXPECT_EQ(line->label, std::optional<std::string>("arrive"));
    EXPECT_TRUE(dropped(r, "line f2 ")); // drawn otherwise than the first half
    EXPECT_TRUE(dropped(r, "Line f3 ")); // a comment's line to a connector
    EXPECT_FALSE(has_line(m, "n", "b"));
}

TEST(DrawioFlowchart, CountsOnePageOnce)
{
    const std::string s = kStencil;
    const std::string ref = "shape=mxgraph.flowchart.on-page_reference;";
    ImportResult r = import_drawio(page(with_loop(placed("x", "Read", s + "process", 200, 200)
        + placed("c1", "A", ref, 0, 100, "1", 30, 30)
        + placed("c2", "A", ref, 300, -100, "1", 30, 30)
        + placed("t", "Then", s + "process", 300, 0) + edge("f1", "b", "x", "")
        + edge("f2", "x", "e", "") + edge("f3", "e", "c1", "") + edge("f4", "c2", "t", ""))));
    ASSERT_TRUE(r.report.stats);
    for (const auto& [name, n] : *r.report.stats) {
        if (name == "pages") {
            EXPECT_EQ(n, 1);
        }
    }
    EXPECT_TRUE(has_line(r.model, "b", "t"));
}

TEST(DrawioFlowchart, ALanesStepsComeBackFromTheExport)
{
    const std::string s = kStencil;
    ImportResult r
        = import_drawio(page(placed("pool", "Orders", "swimlane;horizontal=0;", 0, 0, "1", 600, 300)
            + placed("l1", "Customer", "swimlane;horizontal=0;", 30, 0, "pool", 570, 150)
            + placed("l2", "Sales", "swimlane;horizontal=0;", 30, 150, "pool", 570, 150)
            + placed("a", "Place order", s + "process", 60, 40, "l1")
            + placed("b", "Check stock", s + "data", 60, 40, "l2") + edge("f1", "a", "b", "")));
    auto view = test::ok(resolve_view(r.model, "Main"));
    auto geometry = test::ok(layout(view, create_measure()));
    const std::string drawio
        = export_drawio(r.model, { DrawioPage { "Main", geometry.nodes, geometry.edges } });
    ImportResult again = import_drawio(drawio);
    const Element& order = by_drawio_id(again.model, "a");
    EXPECT_EQ(order.member_of, std::vector<ElementId> { by_drawio_id(again.model, "l1").id })
        << drawio;
    EXPECT_EQ(by_drawio_id(again.model, "b").member_of,
        std::vector<ElementId> { by_drawio_id(again.model, "l2").id });
}

namespace {

    /// The best of five imports of `drawio`, in seconds.
    double import_seconds(const std::string& drawio)
    {
        double best = 1e9;
        for (int run = 0; run < 5; ++run) {
            auto start = std::chrono::steady_clock::now();
            ImportResult r = import_drawio(drawio);
            std::chrono::duration<double> took = std::chrono::steady_clock::now() - start;
            best = std::min(best, took.count());
            EXPECT_FALSE(r.model.elements.empty());
        }
        return best;
    }

} // namespace

// Four times the input should take about four times as long; sixteen would be quadratic. The
// bound leaves room for noise and sanitizers.
TEST(Cost, FlowchartConnectorsAndLoopsImportInLinearTime)
{
    const std::string s = kStencil;
    const std::string ref = "shape=mxgraph.flowchart.on-page_reference;";
    // Many lines into connector "A", which goes on once: each joins with that one line out. And
    // many lines into and out of connector "B", which stand for no one line and stay connectors.
    auto connectors = [&](int n) {
        std::string cells = placed("t", "Total", s + "process", 0, 0)
            + placed("out", "A", ref, 0, 100, "1", 30, 30) + edge("fo", "out", "t", "");
        for (int i = 0; i < n; ++i) {
            const std::string k = std::to_string(i);
            cells += placed("a" + k, "Add " + k, s + "process", 200 * i, 300)
                + placed("in" + k, "A", ref, 200 * i, 400, "1", 30, 30)
                + edge("fa" + k, "a" + k, "in" + k, "");
            // One in ten for "B": a tenth of the lines joined every way would still be many times
            // the lines drawn, and the connectors left as shapes share one name, which the builder
            // numbers.
            if (i % 10 == 0) {
                cells += placed("b" + k, "Get " + k, s + "process", 200 * i, 600)
                    + placed("bi" + k, "B", ref, 200 * i, 700, "1", 30, 30)
                    + placed("bo" + k, "B", ref, 200 * i, 800, "1", 30, 30)
                    + placed("c" + k, "Put " + k, s + "process", 200 * i, 900)
                    + edge("fb" + k, "b" + k, "bi" + k, "") + edge("fc" + k, "bo" + k, "c" + k, "");
            }
        }
        return page(cells);
    };
    // Loops side by side, each with a flow back to the first step on the page, which a search for
    // a loop's body must not follow round the whole page.
    auto loops = [&](int n) {
        std::string cells = placed("s", "Start", s + "terminator", 0, 0);
        std::string before = "s";
        for (int i = 0; i < n; ++i) {
            const std::string k = std::to_string(i);
            cells += placed("b" + k, "L" + k, s + "loop_limit", 200 * i, 100)
                + placed("x" + k, "Step", s + "process", 200 * i, 200)
                + placed("e" + k, "L" + k, s + "loop_limit;flipV=1", 200 * i, 300)
                + edge("fb" + k, before, "b" + k, "") + edge("fx" + k, "b" + k, "x" + k, "")
                + edge("fe" + k, "x" + k, "e" + k, "") + edge("fs" + k, "x" + k, "s", "");
            before = "e" + k;
        }
        return page(cells);
    };
    {
        const ImportResult few = import_drawio(connectors(20));
        EXPECT_TRUE(has_line(few.model, "a1", "t"));
        EXPECT_TRUE(has_drawio_id(few.model, "bi10"));
        EXPECT_EQ(by_drawio_id(import_drawio(loops(2)).model, "b1").kind, "fc:loop");
    }
    for (const auto& [name, make] :
        { std::pair { "connectors", std::function<std::string(int)>(connectors) },
            std::pair { "loops", std::function<std::string(int)>(loops) } }) {
        // Steps have names of their own: the builder's numbering of repeated names is not timed
        // here.
        const double small = import_seconds(make(100)), large = import_seconds(make(400));
        EXPECT_LT(large, 9 * small + 0.005)
            << name << ": " << small << " s for 100, " << large << " s for 400";
    }
}

// Loops nested in each other: each loop's body holds the loops inside it, so the work grows with
// the square of the depth (16 times for four times the loops); a check of each loop against the
// whole chain of loops round it for every step of its body grew with its cube (64 times).
TEST(Cost, NestedFlowchartLoopsImportInQuadraticTime)
{
    const std::string s = kStencil;
    auto nested = [&](int n) {
        std::string cells = placed("s", "Start", s + "terminator", 0, -100)
            + placed("x", "Step", s + "process", 0, 100 * n + 100)
            + placed("t", "End", s + "terminator", 0, 200 * n + 400);
        std::string before = "s", after = "t";
        for (int i = 0; i < n; ++i) {
            const std::string k = std::to_string(i);
            cells += placed("b" + k, "L" + k, s + "loop_limit", 0, 100 * i)
                + placed("e" + k, "L" + k, s + "loop_limit;flipV=1", 0, 100 * (2 * n - i) + 200)
                + edge("fb" + k, before, "b" + k, "") + edge("fe" + k, "e" + k, after, "");
            before = "b" + k;
            after = "e" + k;
        }
        return page(cells + edge("fx", before, "x", "") + edge("fy", "x", after, ""));
    };
    EXPECT_EQ(by_drawio_id(import_drawio(nested(3)).model, "x").parent,
        std::optional<ElementId>(by_drawio_id(import_drawio(nested(3)).model, "b2").id));
    const double small = import_seconds(nested(100)), large = import_seconds(nested(400));
    EXPECT_LT(large, 30 * small + 0.005) << small << " s for 100, " << large << " s for 400";
}

TEST(Cost, ConnectorsAddLittleToADeeplyNestedPage)
{
    // Each shape in the one before it, and a joined connector pair at the bottom: the page is read
    // once for its connectors and its shapes, so the pair costs about what two more shapes do.
    // (A deep page is not linear: placing each cell walks up its parents.)
    const std::string s = kStencil;
    const std::string ref = "shape=mxgraph.flowchart.on-page_reference;";
    auto chain = [&](int n, bool joined) {
        std::string cells
            = placed("q", "Ok?", s + "decision", 0, 0) + placed("d", "Disk", s + "data", 0, 100);
        std::string parent = "1";
        for (int i = 0; i < n; ++i) {
            const std::string k = "g" + std::to_string(i);
            cells += placed(
                k, "Group " + std::to_string(i), "swimlane;", 1, 1, parent, 2000 - i, 2000 - i);
            parent = k;
        }
        cells += placed("a", "Read", s + "process", 1, 1, parent)
            + placed("b", "Write", s + "process", 1, 200, parent);
        if (joined) {
            cells += placed("c1", "A", ref, 1, 100, parent, 30, 30)
                + placed("c2", "A", ref, 1, 150, parent, 30, 30) + edge("f1", "a", "c1", "")
                + edge("f2", "c2", "b", "");
        }
        return page(cells);
    };
    EXPECT_TRUE(has_line(import_drawio(chain(20, true)).model, "a", "b"));
    const double plain = import_seconds(chain(200, false)),
                 joined = import_seconds(chain(200, true));
    EXPECT_LT(joined, 1.15 * plain + 0.002)
        << plain << " s without connectors, " << joined << " s with";
}

TEST(Cost, LanesCostAPageOfStencilsLittle)
{
    // Whether a cell is a swimlane is asked only of cells whose style names one. A stencil of a
    // library draw.io's families do not know runs all of their patterns, so asking every cell would
    // cost several times a page of plain boxes (about 4.9 times; about 2.2 times without).
    auto cells_of = [&](int n, const std::string& style) {
        std::string cells;
        for (int i = 0; i < n; ++i) {
            cells += placed("s" + std::to_string(i), "Fn " + std::to_string(i), style,
                100 * (i % 50), 100 * (i / 50), "1", 60, 60);
        }
        return cells;
    };
    const double boxes = import_seconds(page(cells_of(1500, "rounded=0;")));
    const double icons = import_seconds(page(cells_of(1500, "shape=mxgraph.zzunknown.thing;")));
    EXPECT_LT(icons, 3.2 * boxes + 0.002)
        << boxes << " s for boxes, " << icons << " s for stencils";
    // And a pool of lanes on such a page costs about its own few cells.
    const std::string side = "swimlane;horizontal=0;startSize=20;";
    const std::string pool = placed("pool", "Pool", side, 0, -400, "1", 600, 300)
        + placed("l1", "One", side, 20, 0, "pool", 580, 150)
        + placed("l2", "Two", side, 20, 150, "pool", 580, 150)
        + placed("t", "Take", "rounded=0;", 60, 40, "l1", 80, 60);
    const ImportResult small
        = import_drawio(page(cells_of(3, "shape=mxgraph.aws4.lambda_function;") + pool));
    EXPECT_EQ(by_drawio_id(small.model, "t").member_of,
        std::vector<ElementId> { by_drawio_id(small.model, "l1").id });
    const std::string aws = cells_of(1500, "shape=mxgraph.aws4.lambda_function;");
    const double plain = import_seconds(page(aws)), with = import_seconds(page(aws + pool));
    EXPECT_LT(with, 1.3 * plain + 0.002) << plain << " s without lanes, " << with << " s with";
}

TEST(DrawioFlowchart, ALaneDrawnByAStyleBlockHoldsItsSteps)
{
    const std::string drawio
        = exported("import \"flowchart\" as fc\n"
                   "model {\n  Orders = system {\n    Customer = group\n    Sales = group\n"
                   "    A = fc:data \"Place order\" in Customer\n    B = decision \"In stock?\" in "
                   "Sales\n  }\n"
                   "  Orders.A -> Orders.B\n}\nstyle Orders { shape swimlane }\nstyle "
                   "Orders.Customer { shape swimlane }\n"
                   "style Orders.Sales { shape swimlane }\nview Main { include ** }\n");
    ImportResult r = import_drawio(drawio);
    EXPECT_EQ(by_drawio_id(r.model, "Orders.A").member_of,
        std::vector<ElementId> { by_drawio_id(r.model, "Orders.Customer").id })
        << drawio;
}

TEST(DrawioFlowchart, LanesInLanesAreNotNested)
{
    // draw.io's lanes are one level inside a pool: a lane in a lane, or a ring of them, is written
    // as the pool's child, each cell keeps a parent written before it, and a step comes back in
    // its own lane.
    for (const char* members : { "    X = group\n    Y = group in X\n    S = fc:data \"S\" in Y\n",
             "    X = group in Y\n    Y = group in X\n    S = fc:data \"S\" in Y\n" }) {
        const std::string drawio = exported(
            std::string("import \"flowchart\" as fc\nmodel {\n  P = system {\n") + members
            + "    T = decision \"T\" in X\n  }\n}\nstyle P { shape swimlane }\n"
              "style P.X { shape swimlane }\nstyle P.Y { shape swimlane }\n"
              "view Main { include ** }\n");
        EXPECT_EQ(drawio.find("parent=\"\""), std::string::npos) << drawio;
        std::vector<std::string> written;
        for (std::size_t at = drawio.find(" id=\""); at != std::string::npos;
            at = drawio.find(" id=\"", at + 1)) {
            const std::size_t from = at + 5;
            written.push_back(drawio.substr(from, drawio.find('"', from) - from));
            const std::size_t parent = drawio.find("parent=\"", from);
            const std::size_t next = drawio.find(" id=\"", from);
            if (parent == std::string::npos || (next != std::string::npos && parent > next)) {
                continue;
            }
            const std::string p
                = drawio.substr(parent + 8, drawio.find('"', parent + 8) - parent - 8);
            EXPECT_NE(std::ranges::find(written, p), written.end())
                << p << " is written after its child\n"
                << drawio;
        }
        ImportResult r = import_drawio(drawio);
        for (const char* lane : { "P.X", "P.Y" }) {
            EXPECT_EQ(by_drawio_id(r.model, lane).parent,
                std::optional<ElementId>(by_drawio_id(r.model, "P").id))
                << lane;
        }
        const Element& step = by_drawio_id(r.model, "P.S");
        ASSERT_EQ(step.member_of.size(), 1u) << drawio;
        EXPECT_EQ(step.member_of[0], by_drawio_id(r.model, "P.Y").id);
    }
}

TEST(DrawioFlowchart, AnExportedLoopWithALineToItsBodyReadsBack)
{
    // The loop draws its line to its first step; one drawn in the model as well is reported.
    // Each line draws what the loop does: a warning, not an error. The export draws the first
    // from the begin limit and the second to the end limit.
    const std::string drawio
        = exported_with_warnings("import \"flowchart\" as fc\n"
                                 "model {\n  Each = fc:loop \"Each line\" {\n    Read = process\n  "
                                 "}\n  Each -> Each.Read \"first\"\n"
                                 "  Each.Read -> Each \"again\"\n}\nview Main { include ** }\n");
    ImportResult r = import_drawio(drawio);
    const Element& loop = by_kind(r.model, "fc:loop");
    EXPECT_EQ(by_drawio_id(r.model, "Each.Read").parent, std::optional<ElementId>(loop.id))
        << drawio;
    EXPECT_EQ(std::ranges::count_if(r.report.dropped,
                  [](const ImportIssue& i) {
                      return i.message.find("which the loop cannot draw") != std::string::npos;
                  }),
        2);
}

TEST(DrawioFlowchart, ALoopsStepOverAnotherLaneKeepsIt)
{
    const std::string s = kStencil;
    ImportResult r = import_drawio(page(placed("pool", "Orders", "swimlane;", 0, 0, "1", 600, 600)
        + placed("l1", "Customer", "swimlane;", 0, 30, "pool", 300, 570)
        + placed("l2", "Sales", "swimlane;", 300, 30, "pool", 300, 570)
        + placed("b", "Each", s + "loop_limit", 100, 100, "pool")
        + placed("x", "Read", s + "process", 100, 200, "pool")
        + placed("y", "Send", s + "process", 400, 300, "pool")
        + placed("e", "Each", s + "loop_limit;flipV=1", 400, 400, "pool") + edge("f1", "b", "x", "")
        + edge("f2", "x", "y", "") + edge("f3", "y", "e", "")));
    const Element& loop = by_drawio_id(r.model, "b");
    ASSERT_EQ(loop.kind, "fc:loop");
    EXPECT_EQ(by_drawio_id(r.model, "y").parent, std::optional<ElementId>(loop.id));
    EXPECT_EQ(loop.member_of, std::vector<ElementId> { by_drawio_id(r.model, "l1").id });
    EXPECT_TRUE(by_drawio_id(r.model, "x").member_of.empty()); // in Customer through the loop
    EXPECT_EQ(by_drawio_id(r.model, "y").member_of,
        std::vector<ElementId> { by_drawio_id(r.model, "l2").id });
}

TEST(DrawioFlowchart, KeepsTheConnectorsOfAPageThatDrawsAClass)
{
    // A page with a class box is read as UML: its off-page connector stays, and so does the one it
    // pairs with on the next page, with its line.
    const std::string s = kStencil;
    auto one_page = [](const std::string& name, const std::string& cells) {
        return "<diagram name=\"" + name
            + "\"><mxGraphModel><root><mxCell id=\"0\"/><mxCell id=\"1\" parent=\"0\"/>" + cells
            + "</root></mxGraphModel></diagram>";
    };
    const std::string off = "shape=offPageConnector;";
    ImportResult r = import_drawio("<mxfile>"
        + one_page("A",
            placed("a", "Read", s + "process", 0, 0) + placed("q", "Ok?", s + "decision", 0, 100)
                + placed("c", "P", off, 0, 200, "1", 30, 30) + edge("f1", "q", "c", "")
                + placed("k", "Order", "swimlane;fontStyle=1;childLayout=stackLayout;horizontal=1;",
                    300, 0, "1", 160, 60)
                + placed("k1", "+ id: int", "text;", 0, 26, "k", 160, 26))
        + one_page("B",
            placed("d", "P", off, 0, 0, "1", 30, 30) + placed("b", "Write", s + "process", 0, 100)
                + placed("q2", "Ok?", s + "decision", 0, 200) + edge("f3", "d", "b", ""))
        + "</mxfile>");
    EXPECT_TRUE(has_drawio_id(r.model, "d"));
    EXPECT_TRUE(has_line(r.model, "d", "b"));
    EXPECT_FALSE(dropped(r, "Line f3 "));
}

TEST(DrawioFlowchart, AnExportedConnectorReadsBackWithNothingReported)
{
    // The export draws each half's arrowhead at its own end; that is not a look the import loses.
    const std::string drawio
        = exported("model {\n  Read = process\n  Write = process\n  Read -> Write\n}\n"
                   "view A {\n  include Read\n  connector \"P2\" Read -> Write\n}\n"
                   "view B {\n  include Write\n  connector \"P2\" Read -> Write\n}\n",
            { "A", "B" });
    ImportResult r = import_drawio(drawio);
    EXPECT_TRUE(has_line(r.model, "Read", "Write")) << drawio;
    for (const auto& issue : r.report.dropped) {
        ADD_FAILURE() << issue.message;
    }
}

TEST(DrawioFlowchart, ConnectorsOnAUmlPageStayShapes)
{
    const std::string s = kStencil;
    const std::string ref = "shape=mxgraph.flowchart.on-page_reference;";
    ImportResult r = import_drawio(page(placed("u", "User", "shape=umlActor;", 600, 0)
        + placed("a", "Read", s + "process", 0, 0) + placed("b", "Write", s + "process", 300, 0)
        + placed("c1", "A", ref, 0, 100, "1", 30, 30)
        + placed("c2", "A", ref, 300, -100, "1", 30, 30) + edge("f1", "a", "c1", "")
        + edge("f2", "c2", "b", "")));
    EXPECT_TRUE(has_drawio_id(r.model, "c1"));
    EXPECT_TRUE(has_drawio_id(r.model, "c2"));
    EXPECT_FALSE(has_line(r.model, "a", "b"));
}

TEST(DrawioFlowchart, StepsInATopLevelPartitionStayAtTheTop)
{
    // Only a swimlane in a swimlane pool is read back as a lane, so the export puts no step in the
    // cell of a partition drawn at the top.
    const std::string drawio
        = exported("import \"flowchart\" as fc\n"
                   "model {\n  finance = group\n  bill = fc:data \"Bill\" in finance\n  ok = "
                   "decision \"Ok?\" in finance\n"
                   "  bill -> ok\n}\nstyle finance { shape swimlane }\nview Main { include ** }\n");
    ImportResult r = import_drawio(drawio);
    EXPECT_EQ(by_drawio_id(r.model, "bill").parent, std::nullopt) << drawio;
}

TEST(DrawioFlowchart, AnEmptyLaneInALaneIsNotNested)
{
    const std::string drawio = exported(
        "import \"flowchart\" as fc\nmodel {\n  P = system {\n    X = group\n    Y = group in X\n"
        "    T = decision \"T\" in X\n    S = fc:data \"S\" in X\n  }\n}\nstyle P { shape swimlane "
        "}\n"
        "style P.X { shape swimlane }\nstyle P.Y { shape swimlane }\nview Main { include ** }\n");
    ImportResult r = import_drawio(drawio);
    EXPECT_EQ(by_drawio_id(r.model, "P.Y").parent,
        std::optional<ElementId>(by_drawio_id(r.model, "P").id))
        << drawio;
    EXPECT_EQ(by_drawio_id(r.model, "P.S").member_of,
        std::vector<ElementId> { by_drawio_id(r.model, "P.X").id });
}

TEST(DrawioFlowchart, JoinsConnectorsInAStackedPool)
{
    // draw.io's vertical pool stacks its lanes: it is not a class box, and the page is a flowchart.
    const std::string s = kStencil;
    const std::string ref = "shape=mxgraph.flowchart.on-page_reference;";
    ImportResult r = import_drawio(
        page(placed("pool", "Pool",
                 "swimlane;childLayout=stackLayout;resizeParent=1;resizeParentMax=0;startSize=20;",
                 0, 0, "1", 400, 600)
            + placed("l1", "One", "swimlane;startSize=20;", 0, 20, "pool", 400, 290)
            + placed("l2", "Two", "swimlane;startSize=20;", 0, 310, "pool", 400, 290)
            + placed("q", "Ok?", s + "decision", 50, 50, "l1")
            + placed("c1", "A", ref, 50, 200, "l1", 30, 30)
            + placed("c2", "A", ref, 50, 30, "l2", 30, 30)
            + placed("b", "Write", s + "data", 50, 150, "l2") + edge("f1", "q", "c1", "")
            + edge("f2", "c2", "b", "")));
    EXPECT_TRUE(has_line(r.model, "q", "b"));
    EXPECT_FALSE(has_drawio_id(r.model, "c1"));
}

TEST(DrawioFlowchart, AConnectorFromALineLabelIsNotJoined)
{
    // A line drawn from a line's label leaves no step: the connectors stay shapes, and their lines
    // are kept as drawn.
    const std::string s = kStencil;
    const std::string ref = "shape=mxgraph.flowchart.on-page_reference;";
    const std::string labelled = "<mxCell id=\"e0\" value=\"\" style=\"\" edge=\"1\" parent=\"1\" "
                                 "source=\"a\" target=\"q\">"
                                 "<mxGeometry relative=\"1\" as=\"geometry\"/></mxCell>"
                                 "<mxCell id=\"lbl\" value=\"go\" style=\"edgeLabel;\" "
                                 "vertex=\"1\" connectable=\"0\" parent=\"e0\">"
                                 "<mxGeometry x=\"-0.5\" relative=\"1\" as=\"geometry\"/></mxCell>";
    ImportResult r = import_drawio(page(placed("a", "Read", s + "data", 0, 0)
        + placed("q", "Ok?", s + "decision", 200, 0) + placed("b", "Write", s + "process", 400, 0)
        + labelled + placed("c1", "A", ref, 0, 200, "1", 30, 30)
        + placed("c2", "A", ref, 400, -100, "1", 30, 30) + edge("f1", "lbl", "c1", "")
        + edge("f2", "c2", "b", "")));
    EXPECT_TRUE(has_drawio_id(r.model, "c1"));
    EXPECT_TRUE(has_drawio_id(r.model, "c2"));
    EXPECT_TRUE(has_line(r.model, "c2", "b"));
    for (const auto& issue : r.report.dropped) {
        EXPECT_EQ(issue.message.find("half"), std::string::npos) << issue.message;
    }
}

TEST(DrawioFlowchart, LanesOfPlainStepsReadBack)
{
    // Off a flowchart page, a lane titled at the side (draw.io's lane look) is still a lane.
    const std::string drawio
        = exported("model {\n  Orders = system {\n    Sales = group\n    Take = process in Sales\n"
                   "    Ok = decision in Sales\n  }\n  Orders.Take -> Orders.Ok\n}\nstyle Orders "
                   "{\n  shape swimlane\n"
                   "  horizontal false\n}\nstyle Orders.Sales {\n  shape swimlane\n  horizontal "
                   "false\n}\nview Main { include ** }\n");
    ImportResult r = import_drawio(drawio);
    const ElementId sales = by_drawio_id(r.model, "Orders.Sales").id;
    EXPECT_EQ(by_drawio_id(r.model, "Orders.Take").member_of, std::vector<ElementId> { sales })
        << drawio;
    EXPECT_EQ(by_drawio_id(r.model, "Orders.Ok").member_of, std::vector<ElementId> { sales })
        << drawio;
}

TEST(DrawioFlowchart, ContainersInContainersStayNested)
{
    // A swimlane is also draw.io's titled container: off a flowchart page and without the lane
    // look, one in another is a container, and a model with no groups comes back as it was.
    const std::string drawio = exported("model {\n  Cloud = system {\n    Vpc = container {\n      "
                                        "Web = component\n      Db = component\n    }\n"
                                        "  }\n  Cloud.Vpc.Web -> Cloud.Vpc.Db\n}\nstyle Cloud { "
                                        "shape swimlane }\nstyle Cloud.Vpc { shape swimlane }\n"
                                        "view Main { include ** }\n");
    ImportResult r = import_drawio(drawio);
    EXPECT_EQ(by_drawio_id(r.model, "Cloud.Vpc.Web").parent,
        std::optional<ElementId>(by_drawio_id(r.model, "Cloud.Vpc").id))
        << drawio;
    EXPECT_NE(by_drawio_id(r.model, "Cloud.Vpc").kind, "group");
    EXPECT_TRUE(by_drawio_id(r.model, "Cloud.Vpc.Web").member_of.empty());
    // And a lane there, without the lane look, keeps its steps beside it: they come back the
    // pool's.
    const std::string lanes = exported(
        "model {\n  Orders = system {\n    Sales = group\n    Take = process in Sales\n  }\n}\n"
        "style Orders { shape swimlane }\nstyle Orders.Sales { shape swimlane }\nview Main { "
        "include ** }\n");
    EXPECT_NE(lanes.find("parent=\"Orders\""), std::string::npos) << lanes;
    EXPECT_EQ(lanes.find("parent=\"Orders.Sales\""), std::string::npos) << lanes;
}

TEST(DrawioFlowchart, NestedArchitectureBoxesAreNotLanes)
{
    // draw.io's own containers, titled at the top and not stacked, on a page with no flowchart.
    ImportResult r
        = import_drawio(page(placed("cloud", "Cloud", "swimlane;startSize=20;", 0, 0, "1", 600, 400)
            + placed("ops", "DevOps", "swimlane;startSize=20;", 20, 40, "cloud", 300, 150)
            + placed("ci", "CI", "rounded=0;whiteSpace=wrap;", 20, 40, "ops", 80, 60)
            + placed("run", "Runtime", "swimlane;startSize=20;", 20, 220, "cloud", 300, 150)
            + placed("ci2", "CI", "rounded=0;whiteSpace=wrap;", 20, 40, "run", 80, 60)));
    EXPECT_EQ(by_drawio_id(r.model, "ci").parent,
        std::optional<ElementId>(by_drawio_id(r.model, "ops").id));
    EXPECT_TRUE(by_drawio_id(r.model, "ci").member_of.empty());
    EXPECT_NE(by_drawio_id(r.model, "ops").kind, "group");
}

TEST(DrawioFlowchart, APoolInALaneIsAContainer)
{
    // A swimlane that holds swimlanes is a pool: in a lane, it stays a container of its own lanes.
    const std::string side = "swimlane;horizontal=0;startSize=20;";
    ImportResult r = import_drawio(page(placed("pool", "Pool", side, 0, 0, "1", 800, 600)
        + placed("lane", "Lane", side, 20, 0, "pool", 780, 600)
        + placed("inner", "Inner", side, 40, 20, "lane", 600, 400)
        + placed("sub", "Sub", side, 20, 0, "inner", 580, 200)
        + placed("s", "Step", "rounded=0;whiteSpace=wrap;", 40, 40, "sub", 80, 60)));
    EXPECT_NE(by_drawio_id(r.model, "inner").kind, "group");
    EXPECT_EQ(by_drawio_id(r.model, "s").member_of,
        std::vector<ElementId> { by_drawio_id(r.model, "sub").id });
}

TEST(DrawioFlowchart, TheExportNestsStepsOnlyWhereTheImportReadsALane)
{
    // A lane that holds a swimlane is read as a pool: its steps stay the outer pool's children.
    const std::string holds = exported(
        "import \"flowchart\" as fc\nmodel {\n  P = system {\n    X = group {\n      Z = system\n  "
        "  }\n"
        "    T = decision \"T\" in X\n    S = fc:data \"S\" in X\n  }\n}\nstyle P { shape swimlane "
        "}\n"
        "style P.X { shape swimlane }\nstyle P.X.Z { shape swimlane }\nview Main { include ** }\n");
    for (const char* step : { "P.T", "P.S" }) {
        const std::size_t at = holds.find(std::string("id=\"") + step + "\"");
        ASSERT_NE(at, std::string::npos) << holds;
        EXPECT_EQ(holds.compare(holds.find("parent=\"", at), 10, "parent=\"P\""), 0) << step << "\n"
                                                                                     << holds;
    }
    // The lane look from the pool alone: a pool titled at the side, and a plain lane.
    ImportResult side = import_drawio(exported(
        "model {\n  Orders = system {\n    Sales = group\n    Take = process in Sales\n  }\n}\n"
        "style Orders {\n  shape swimlane\n  horizontal false\n}\nstyle Orders.Sales { shape "
        "swimlane }\n"
        "view Main { include ** }\n"));
    EXPECT_EQ(by_drawio_id(side.model, "Orders.Take").member_of,
        std::vector<ElementId> { by_drawio_id(side.model, "Orders.Sales").id });
    // A stacked pool off a flowchart page holds lanes too.
    ImportResult stacked = import_drawio(exported(
        "model {\n  Orders = system prop \"drawio.style\" \"swimlane;childLayout=stackLayout;\" {\n"
        "    Sales = group\n    Take = process in Sales\n  }\n}\nstyle Orders { shape swimlane }\n"
        "style Orders.Sales { shape swimlane }\nview Main { include ** }\n"));
    EXPECT_EQ(by_drawio_id(stacked.model, "Orders.Take").member_of,
        std::vector<ElementId> { by_drawio_id(stacked.model, "Orders.Sales").id });
    // A lane holding a stacked swimlane (a list) is still a lane.
    const std::string listed = exported(
        "model {\n  Orders = system {\n    Sales = group {\n      Items = system prop "
        "\"drawio.style\" "
        "\"swimlane;childLayout=stackLayout;\"\n    }\n    Take = process in Sales\n  }\n}\n"
        "style Orders {\n  shape swimlane\n  horizontal false\n}\nstyle Orders.Sales { shape "
        "swimlane }\n"
        "style Orders.Sales.Items { shape swimlane }\nview Main { include ** }\n");
    EXPECT_NE(listed.find("id=\"Orders.Take\""), std::string::npos) << listed;
    EXPECT_EQ(listed.compare(listed.find("parent=\"", listed.find("id=\"Orders.Take\"")), 21,
                  "parent=\"Orders.Sales\""),
        0)
        << listed;
    // A stacked lane is a list, not a lane: its steps are not put in it.
    const std::string list
        = exported("model {\n  Orders = system {\n    Sales = group prop \"drawio.style\" "
                   "\"swimlane;childLayout=stackLayout;\"\n"
                   "    Take = process in Sales\n  }\n}\nstyle Orders {\n  shape swimlane\n  "
                   "horizontal false\n}\n"
                   "style Orders.Sales { shape swimlane }\nview Main { include ** }\n");
    EXPECT_EQ(list.find("parent=\"Orders.Sales\""), std::string::npos) << list;
}

TEST(DrawioFlowchart, AKindBuiltOnAUmlKindKeepsPartitionsHoldingSteps)
{
    // The import reads class boxes as UML, whose partitions hold their steps, so the export does
    // not nest a lane's steps on a page with a uml kind, even one a document kind builds on.
    const std::string drawio = exported(
        "import \"uml\" as uml\nkind entity = uml:class { }\nmodel {\n  Shop = system {\n    Sales "
        "= group\n"
        "    Order = entity in Sales\n  }\n}\nstyle Shop {\n  shape swimlane\n  horizontal "
        "false\n}\n"
        "style Shop.Sales {\n  shape swimlane\n  horizontal false\n}\nview Main { include ** }\n");
    EXPECT_EQ(drawio.find("parent=\"Shop.Sales\""), std::string::npos) << drawio;
}

} // namespace drawio_flowchart_test
