// The draw.io importer's reading of files and labels: plain, compressed, SVG and PNG files and
// their decompression limits, HTML labels and their font styles, the looks it keeps as style
// blocks, placeholders and swimlanes.

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <tuple>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/codec.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/io/drawio_stencil.hpp"
#include "diadraw/io/import.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/display_list.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"
#include "host/diagram.hpp"
#include "io_test_helpers.hpp"

namespace drawio_import_test {

using namespace dd;
using namespace dd::io;
using test::io_helpers::cell;
using test::io_helpers::deflate_bomb;
using test::io_helpers::deflate_raw;
using test::io_helpers::drawio_page;
using test::io_helpers::vertex;

namespace {

    /// The import budget of the tests that need not use the real one: 1 MiB, so they run on KB.
    constexpr std::size_t kSmallBudget = std::size_t { 1 } << 20;

} // namespace

TEST(Drawio, ImportsAPlainFileWithGeometry)
{
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="Start" style="ellipse;fillColor=#dae8fc;" vertex="1" parent="1">
      <mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="&lt;b&gt;Check&lt;/b&gt;" style="rhombus;html=1;" vertex="1" parent="1">
      <mxGeometry x="200" y="10" width="80" height="80" as="geometry"/></mxCell>
    <mxCell id="e" value="go" style="endArrow=open;dashed=1;" edge="1" parent="1" source="a" target="b">
      <mxGeometry relative="1" as="geometry"><Array as="points"><mxPoint x="150" y="40"/></Array></mxGeometry></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    ImportResult r = import_drawio(xml);
    const Model drawn = test::as_drawn(r.model);
    EXPECT_TRUE(r.report.dropped.empty());
    ASSERT_EQ(r.model.elements.size(), 2u);
    const Element& b = *drawn.elements.find("Check");
    EXPECT_EQ(b.kind, "decision");
    EXPECT_EQ(b.shape, std::optional<std::string>("rhombus"));
    ASSERT_EQ(r.model.relationships.size(), 1u);
    const Relationship& e = *drawn.relationships.begin();
    EXPECT_EQ(e.label, std::optional<std::string>("go"));
    ASSERT_TRUE(e.style && e.style->find("dashed"));
    EXPECT_EQ(*e.style->find("dashed"), "1");
    const View& v = *r.model.views.find("Main");
    EXPECT_EQ(v.layout.algorithm, "fixed");
    ASSERT_EQ(v.hints.size(), 3u);
    EXPECT_EQ(std::get<PinAtHint>(v.hints[0]).x, 0);
    EXPECT_EQ(std::get<RouteHint>(v.hints[2]).points, (std::vector<Point> { { 140, 30 } }));
}

TEST(Drawio, WritesAColourNameAsTheDocumentDoes)
{
    // draw.io takes names in any case; the document writes them in lower case, and its own
    // looks then check clean.
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="A" style="rounded=0;fillColor=White;strokeColor=DarkGreen;fontColor=#Navy;" vertex="1" parent="1">
      <mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    ImportResult r = import_drawio(xml);
    const Model drawn = test::as_drawn(r.model);
    const Element& a = *drawn.elements.begin();
    ASSERT_TRUE(a.style);
    EXPECT_EQ(*a.style->find("fill"), "white");
    EXPECT_EQ(*a.style->find("stroke"), "darkgreen");
    EXPECT_EQ(*a.style->find("fontColor"), "navy");
    const auto printed = dsl::print(r.model);
    const auto again = dsl::parse(printed);
    EXPECT_TRUE(again.diagnostics.empty()) << printed;
}

TEST(Drawio, LeavesOutAnAlignItDoesNotTakeAndKeepsAnAnchorInBounds)
{
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="A" style="rounded=0;align=justify;verticalAlign=center;" vertex="1" parent="1">
      <mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="i" value="I" style="ellipse;align=left;" vertex="1" parent="a">
      <mxGeometry x="1200" y="0" width="8" height="8" relative="1" as="geometry"><mxPoint x="1e8" y="2" as="offset"/></mxGeometry></mxCell>
    <mxCell id="j" value="J" style="ellipse;" vertex="1" parent="a">
      <mxGeometry x="abc" y="1" width="8" height="8" relative="1" as="geometry"/></mxCell>
    <mxCell id="e" value="go" style="endArrow=open;align=justify;" edge="1" parent="1" source="a" target="a">
      <mxGeometry x="0.5" y="5e-8" relative="1" as="geometry"><mxPoint x="-4e-9" y="3" as="offset"/></mxGeometry></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    const std::string printed = dsl::print(import_drawio(xml).model);
    const auto again = dsl::parse(printed);
    EXPECT_TRUE(again.diagnostics.empty()) << again.diagnostics.front().message << printed;
    EXPECT_FALSE(test::contains(printed, "  align justify")) << printed;
    // A number that would need an exponent is 0.
    EXPECT_TRUE(test::contains(printed, "  labelAt 0.5\n  labelOffset 0, 3\n")) << printed;
    // draw.io centres a container's label, and so one with a word it does not know.
    EXPECT_FALSE(test::contains(printed, "verticalAlign center\n")) << printed;
    EXPECT_TRUE(test::contains(printed, "  verticalAlign middle\n")) << printed;
    EXPECT_TRUE(test::contains(printed, "anchor 0, 1")) << printed;
    EXPECT_TRUE(test::contains(printed, "anchor 1000, 0")) << printed;
    EXPECT_TRUE(test::contains(printed, "anchorOffset 1000000, 2")) << printed;
}

TEST(Drawio, MovesAPageDrawnFarFromItsCornerToTheOrigin)
{
    // Drawn at (815, 440) on a big sheet with a 20 grid: moved by whole grid steps, so the shapes
    // stay on the grid, with the line's waypoint, its loose end and a label cell kept beside them.
    // A child stays where it is in its container, and a label along the line stays at its spot.
    const char* xml
        = R"(<mxfile><diagram name="Main"><mxGraphModel gridSize="20" pageWidth="2336"><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="A" style="rounded=0;" vertex="1" parent="1">
      <mxGeometry x="815" y="460" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="g" value="Group" style="swimlane;" vertex="1" parent="1">
      <mxGeometry x="1000" y="440" width="200" height="200" as="geometry"/></mxCell>
    <mxCell id="b" value="B" style="rounded=0;" vertex="1" parent="g">
      <mxGeometry x="20" y="40" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="e" value="go" style="endArrow=open;" edge="1" parent="1" source="a" target="b">
      <mxGeometry x="0.25" relative="1" as="geometry"><Array as="points"><mxPoint x="950" y="480"/></Array></mxGeometry></mxCell>
    <mxCell id="f" style="endArrow=open;" edge="1" parent="1" source="a">
      <mxGeometry relative="1" as="geometry"><mxPoint x="900" y="700" as="targetPoint"/></mxGeometry></mxCell>
    <mxCell id="l" value="loose" style="edgeLabel;" vertex="1" parent="f">
      <mxGeometry x="880" y="650" width="40" height="20" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    const std::string text = dsl::print(import_drawio(xml).model);
    EXPECT_TRUE(test::contains(text, "pin A at 15, 20 size 80, 40\n")) << text;
    EXPECT_TRUE(test::contains(text, "pin Group at 200, 0 size 200, 200\n")) << text;
    EXPECT_TRUE(test::contains(text, "route A_B via 150, 40\n")) << text;
    EXPECT_TRUE(test::contains(text, "pin anchor at 100, 260 size 0, 0\n")) << text;
    EXPECT_TRUE(test::contains(text, "style A_B {\n  labelAt 0.25\n}")) << text;
    // A drawing less than a grid step from the corner does not move.
    auto page = [](const std::string& cells, const std::string& model = "") {
        return R"(<mxfile><diagram name="Main"><mxGraphModel)" + model
            + R"(><root><mxCell id="0"/><mxCell id="1" parent="0"/>)" + cells
            + "</root></mxGraphModel></diagram></mxfile>";
    };
    auto shape = [](const std::string& id, const std::string& style, double x, double y,
                     const std::string& parent = "1") {
        return R"(<mxCell id=")" + id + R"(" value=")" + id + R"(" style=")" + style
            + R"(" vertex="1" parent=")" + parent + R"("><mxGeometry x=")" + js_number_string(x)
            + R"(" y=")" + js_number_string(y)
            + R"(" width="80" height="40" as="geometry"/></mxCell>)";
    };
    auto printed = [](const std::string& file) { return dsl::print(import_drawio(file).model); };
    const std::string near_corner = printed(page(shape("A", "", 15, 5), R"( gridSize="20")"));
    EXPECT_TRUE(test::contains(near_corner, "pin A at 15, 5 size 80, 40\n")) << near_corner;
    // Without a grid, by draw.io's 10; from negative coordinates, to the right.
    const std::string negative = printed(page(shape("A", "", -45, -23)));
    EXPECT_TRUE(test::contains(negative, "pin A at 5, 7 size 80, 40\n")) << negative;
    // A label left of the shape and one above it stay on the drawing, which starts where their text
    // does, not at the box of the shape's size it is aligned in.
    const std::string outside = printed(page(shape("A", "labelPosition=left;align=right;", 810, 500)
        + shape("B", "verticalLabelPosition=top;verticalAlign=bottom;", 1000, 440)));
    EXPECT_TRUE(test::contains(outside, "pin A at 20, 80 size 80, 40\n")) << outside;
    EXPECT_TRUE(test::contains(outside, "pin B at 210, 20 size 80, 40\n")) << outside;
    // A negative spacing brings a corner's label back into the shape; a name under a small shape,
    // wider than it, holds the drawing on both sides.
    const std::string inside = printed(page(shape("A",
        "labelPosition=left;verticalLabelPosition=top;align=right;verticalAlign=bottom;"
        "spacingRight=-60;spacingBottom=-30;",
        800, 400)));
    EXPECT_TRUE(test::contains(inside, "pin A at 0, 0 size 80, 40\n")) << inside;
    // A long name above a small shape wraps, and the drawing starts at its first line.
    std::string words;
    for (int i = 0; i < 34; ++i) {
        words += i ? " words" : "Many";
    }
    const std::string tall = printed(page(R"(<mxCell id="o" value=")" + words
        + R"(" style="verticalLabelPosition=top;verticalAlign=bottom;" vertex="1" parent="1"><mxGeometry x="500" y="500" width="40" height="40" as="geometry"/></mxCell>)"));
    const auto pin = tall.find(" at 40, ");
    ASSERT_NE(pin, std::string::npos) << tall;
    EXPECT_GT(std::stoi(tall.substr(pin + 8)), 130) << tall;
    // A spacing past the renderer's limit moves the text no further than it does.
    const std::string far = printed(page(shape("A",
        "labelPosition=left;verticalLabelPosition=top;align=left;spacingLeft=-1e300;", 800, 400)));
    EXPECT_TRUE(test::contains(far, "pin A at 10080, 30 size 80, 40\n")) << far;
    const std::string under = printed(page(
        R"(<mxCell id="o" value="OrderSubmission" style="ellipse;verticalLabelPosition=bottom;verticalAlign=top;" vertex="1" parent="1"><mxGeometry x="500" y="300" width="10" height="10" as="geometry"/></mxCell>)"));
    EXPECT_TRUE(test::contains(under, "pin OrderSubmission at 50, 0 size 10, 10\n")) << under;
    // A hidden shape, a shape on a hidden layer and a line end naming no cell on the page move
    // with the drawing, but do not hold it where it is.
    const std::string hidden = printed(page(R"(<mxCell id="2" parent="0" visible="0"/>)"
        + shape("H", "", 0, 0, "2")
        + R"(<mxCell id="v" value="V" style="" vertex="1" parent="1" visible="0"><mxGeometry x="0" y="0" width="80" height="40" as="geometry"/></mxCell>)"
        + shape("A", "", 800, 400)
        + R"(<mxCell id="e" edge="1" parent="1" source="ghost" target="A"><mxGeometry relative="1" as="geometry"><mxPoint x="820" y="380" as="sourcePoint"/></mxGeometry></mxCell>)"));
    EXPECT_TRUE(test::contains(hidden, "pin A at 0, 20 size 80, 40\n")) << hidden;
    EXPECT_TRUE(test::contains(hidden, "pin anchor at 20, 0 size 0, 0\n")) << hidden;
    // A grid past draw.io's largest is its default.
    const std::string huge_grid = printed(page(shape("A", "", 805, 3), R"( gridSize="100000")"));
    EXPECT_TRUE(test::contains(huge_grid, "pin A at 5, 3 size 80, 40\n")) << huge_grid;
}

TEST(Drawio, ALabelCellGivesItsFontAndSideToItsLine)
{
    // draw.io writes a dragged label's look on the label's cell, over the line's own.
    const std::string text
        = dsl::print(import_drawio(R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="A" vertex="1" parent="1"><mxGeometry width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="B" vertex="1" parent="1"><mxGeometry x="300" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="e" style="endArrow=none;fontSize=16;align=left;" edge="1" parent="1" source="a" target="b"><mxGeometry relative="1" as="geometry"/></mxCell>
    <mxCell id="l" value="delegate" style="edgeLabel;align=center;verticalAlign=bottom;fontSize=8;fontStyle=2;fontColor=#FF0000;" vertex="1" connectable="0" parent="e"><mxGeometry x="0.2" relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)")
                .model);
    for (const char* look : { "fontSize 8\n", "verticalAlign bottom\n", "fontStyle 2\n" }) {
        EXPECT_TRUE(test::contains(text, look)) << look << text;
    }
    EXPECT_TRUE(test::contains(text, "fontColor \"#ff0000\"\n")
        || test::contains(text, "fontColor \"#FF0000\"\n"))
        << text;
    EXPECT_FALSE(test::contains(text, "align left")) << text;
    EXPECT_FALSE(test::contains(text, "align center")) << text;
    // A cell that says nothing of its look does not take the line's.
    const std::string silent
        = dsl::print(import_drawio(R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="A" vertex="1" parent="1"><mxGeometry width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="B" vertex="1" parent="1"><mxGeometry x="300" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="e" style="endArrow=none;fontSize=16;align=left;" edge="1" parent="1" source="a" target="b"><mxGeometry relative="1" as="geometry"/></mxCell>
    <mxCell id="l" value="delegate" style="edgeLabel;html=1;" vertex="1" connectable="0" parent="e"><mxGeometry x="0.2" relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)")
                .model);
    EXPECT_FALSE(test::contains(silent, "fontSize 16")) << silent;
    EXPECT_FALSE(test::contains(silent, "align left")) << silent;
}

TEST(Drawio, LeavesOutItsPropertiesWhenAsked)
{
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="Start" style="ellipse;fillColor=#dae8fc;" vertex="1" parent="1">
      <mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <object id="b" label="&lt;b&gt;Check&lt;/b&gt;" owner="ops"><mxCell style="rhombus;html=1;" vertex="1" parent="1">
      <mxGeometry x="200" y="10" width="80" height="80" as="geometry"/></mxCell></object>
    <mxCell id="e" value="go" style="endArrow=open;dashed=1;" edge="1" parent="1" source="a" target="b">
      <mxGeometry relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    const ImportResult kept = import_drawio(xml);
    DrawioOptions options;
    options.keep_properties = false;
    const ImportResult dropped = import_drawio(xml, options);
    const Element& check = *dropped.model.elements.find("Check");
    EXPECT_TRUE(kept.model.elements.find("Check")->properties.find("drawio.label"));
    EXPECT_EQ(check.properties, (Properties { { "owner", "ops" } })); // its own data stays
    EXPECT_TRUE(dropped.model.elements.find("Start")->properties.empty());
    EXPECT_TRUE(dropped.model.relationships.begin()->properties.empty());
    // Nothing else changes: the look is the drawio theme's still, and the views draw the same.
    Model stripped = kept.model;
    drop_drawio_properties(stripped);
    EXPECT_EQ(stripped, dropped.model);
    const std::string text = dsl::print(dropped.model);
    EXPECT_EQ(text.find("drawio.style"), std::string::npos) << text;
    auto back = dsl::parse(text);
    EXPECT_TRUE(back.diagnostics.empty()) << text;
    const LibraryArt art = test::builtin_art(kept.model);
    auto before = host::render_view(kept.model, "Main", art);
    auto after = host::render_view(back.model, "Main", art);
    ASSERT_TRUE(before && after);
    EXPECT_EQ(before->svg, after->svg);
    // The kept import's text without its ids draws the same too: no property decides the look.
    Model unmarked_model = kept.model;
    for (const Element& e : kept.model.elements) {
        Element bare = e;
        bare.properties.erase(std::string(kDrawioIdProperty));
        unmarked_model.elements.set(e.id, std::move(bare));
    }
    for (const Relationship& r : kept.model.relationships) {
        Relationship bare = r;
        bare.properties.erase(std::string(kDrawioIdProperty));
        unmarked_model.relationships.set(r.id, std::move(bare));
    }
    const std::string without_ids = dsl::print(unmarked_model);
    ASSERT_EQ(without_ids.find("drawio.id"), std::string::npos) << without_ids;
    auto unmarked = dsl::parse(without_ids);
    EXPECT_TRUE(unmarked.diagnostics.empty()) << without_ids;
    auto drawn = host::render_view(unmarked.model, "Main", art);
    ASSERT_TRUE(drawn);
    EXPECT_EQ(before->svg, drawn->svg);
}

TEST(Drawio, ImportsWriteTheirStyleBlocksLast)
{
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="Start" style="ellipse;fillColor=#dae8fc;" vertex="1" parent="1">
      <mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    const ImportResult imported = import_drawio(xml);
    const Model& m = imported.model;
    ASSERT_FALSE(m.styles.empty());
    const std::string last = host::print_imported(m);
    EXPECT_TRUE(last.starts_with("theme drawio\n\nmodel {")) << last;
    EXPECT_LT(last.find("view Main"), last.find("style tag")) << last;
    EXPECT_TRUE(last.ends_with("}\n")) << last;
    EXPECT_FALSE(last.ends_with("\n\n")) << last;
    // The same document in another order.
    auto first = dsl::parse(dsl::print(m));
    auto again = dsl::parse(last);
    EXPECT_TRUE(again.diagnostics.empty()) << last;
    EXPECT_EQ(first.model, again.model);
    // Nothing to put last: the text is the canonical one.
    Model plain = m;
    plain.styles.clear();
    EXPECT_EQ(host::print_imported(plain), dsl::print(plain));
}

namespace {

    const char* const kOnePage
        = R"(<mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>)"
          R"(<mxCell id="a" value="Start" vertex="1" parent="1"><mxGeometry x="10" y="20" width="80" height="40" as="geometry"/>)"
          R"(</mxCell></root></mxGraphModel>)";

    /// A `<diagram>` whose page is compressed as draw.io does it (base64 of raw deflate).
    std::string compressed_page(const std::string& name, std::string_view xml)
    {
        return "<diagram name=\"" + name + "\">" + base64_encode(deflate_raw(xml)) + "</diagram>";
    }

    /// A page of `size` bytes: a model padded with a comment, which deflate shrinks a thousandfold.
    std::string padded_page(std::size_t size)
    {
        std::string xml = kOnePage;
        xml.insert(xml.size() - std::string_view("</root></mxGraphModel>").size(), "<!--");
        std::string pad(size - xml.size() - 3, ' ');
        xml.insert(xml.size() - std::string_view("</root></mxGraphModel>").size(), pad + "-->");
        return xml;
    }

} // namespace

TEST(Drawio, ImportsACompressedPage)
{
    ImportResult r = import_drawio("<mxfile>" + compressed_page("Main", kOnePage) + "</mxfile>");
    EXPECT_TRUE(r.report.dropped.empty());
    EXPECT_EQ(r.model.elements.size(), 1u);
}

TEST(Drawio, RefusesACompressedPagePastTheLimit)
{
    const std::string file = "<mxfile><diagram name=\"Bomb\">" + base64_encode(deflate_bomb())
        + "</diagram>" + compressed_page("Fine", kOnePage) + "</mxfile>";
    EXPECT_LT(file.size(), 200'000u);
    ImportResult r = import_drawio(file);
    ASSERT_EQ(r.report.dropped.size(), 1u);
    EXPECT_EQ(r.report.dropped[0].message,
        "Page \"Bomb\" could not be decompressed: the file would decompress to more than 64 MiB in "
        "all");
    EXPECT_EQ(r.model.elements.size(), 1u); // the other page still imports
}

TEST(Drawio, CapsTheCompressedPagesTogether)
{
    // Each page fits on its own, but three of them pass the limit: the third is refused.
    const std::string page = compressed_page("P", padded_page(kSmallBudget / 2 - 1024));
    ImportResult r = import_drawio(
        "<mxfile>" + page + page + page + "</mxfile>", { .max_inflated = kSmallBudget });
    ASSERT_EQ(r.report.dropped.size(), 1u);
    EXPECT_EQ(r.report.dropped[0].message,
        "Page \"P\" could not be decompressed: the file would decompress to more than 1 MiB in "
        "all");
}

TEST(Drawio, CountsCompressedPagesBeforeUriDecoding)
{
    // draw.io URI-encodes a page before deflating it, which can triple its size; the budget counts
    // what was decompressed, so two pages of 600 KB of escapes exceed 1 MiB though each decodes
    // smaller.
    std::string xml = std::string(kOnePage);
    std::string encoded;
    for (char c : xml) {
        encoded += c == '<' ? "%3C" : c == '>' ? "%3E" : c == '"' ? "%22" : std::string(1, c);
    }
    encoded.insert(
        encoded.size() - std::string_view("%3C/root%3E%3C/mxGraphModel%3E").size(), "%3C!--");
    std::string pad;
    while (pad.size() < 600'000) {
        pad += "%20";
    }
    encoded.insert(
        encoded.size() - std::string_view("%3C/root%3E%3C/mxGraphModel%3E").size(), pad + "--%3E");
    const std::string page
        = "<diagram name=\"P\">" + base64_encode(deflate_raw(encoded)) + "</diagram>";
    ImportResult r
        = import_drawio("<mxfile>" + page + page + "</mxfile>", { .max_inflated = kSmallBudget });
    ASSERT_EQ(r.report.dropped.size(), 1u);
    EXPECT_NE(r.report.dropped[0].message.find("more than 1 MiB in all"), std::string::npos);
    EXPECT_EQ(r.model.elements.size(), 1u);
}

TEST(Drawio, ReadsALargeContentAttributeOfAnSvg)
{
    std::string page = padded_page(300'000);
    std::string escaped;
    for (char c : page) {
        escaped += c == '<' ? "&lt;" : c == '>' ? "&gt;" : c == '"' ? "&quot;" : std::string(1, c);
    }
    const std::string svg = "<?xml version=\"1.0\"?>\n<svg xmlns=\"http://www.w3.org/2000/svg\" "
                            "width=\"10\"\n content=\""
        + escaped + "\"><g/></svg>";
    DrawioFile file = read_drawio_file(svg);
    EXPECT_EQ(file.xml, std::optional<std::string>(page));
    EXPECT_EQ(file.inflated, 0u);
    DrawioFile compressed = read_drawio_file("<svg  data-x=\"<svg\" content=\""
        + base64_encode(deflate_raw("<mxfile>" + page + "</mxfile>")) + "\"/>");
    EXPECT_EQ(compressed.xml, std::optional<std::string>("<mxfile>" + page + "</mxfile>"));
    EXPECT_EQ(compressed.inflated, page.size() + std::string_view("<mxfile></mxfile>").size());
    EXPECT_EQ(read_drawio_file("<svgx content=\"&lt;a/&gt;\"/><svg width=\"1\"/>").problem,
        std::optional<std::string>("SVG has no embedded draw.io diagram"));
}

TEST(Drawio, FindsTheSvgContentAttributeInLinearTime)
{
    // Many tags, tags never closed and a quote never closed: each would take minutes if every
    // <svg searched the rest of the file again.
    std::string many;
    for (int i = 0; i < 400'000; ++i) {
        many += "<svg>";
    }
    std::string open_tags;
    for (int i = 0; i < 400'000; ++i) {
        open_tags += "<svg ";
    }
    std::string open_quotes;
    for (int i = 0; i < 200'000; ++i) {
        open_quotes += "<svg xcontent=\"";
    }
    for (const std::string* text : { &many, &open_tags, &open_quotes }) {
        auto start = std::chrono::steady_clock::now();
        EXPECT_EQ(read_drawio_file(*text).problem,
            std::optional<std::string>("SVG has no embedded draw.io diagram"));
        EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(2));
    }
}

TEST(Drawio, RefusesACompressedSvgOrPngDiagramPastTheLimit)
{
    const std::string bomb = deflate_raw(std::string(kSmallBudget + 1, '<'));
    DrawioFile svg
        = read_drawio_file("<svg content=\"" + base64_encode(bomb) + "\"></svg>", kSmallBudget);
    EXPECT_FALSE(svg.xml);
    EXPECT_EQ(svg.problem,
        std::optional<std::string>("The SVG's draw.io diagram could not be decompressed: "
                                   "The decompressed data is larger than 1 MiB"));
    // A PNG with a zTXt chunk `mxfile` (keyword, NUL, method 0, zlib data).
    std::string zlib = "\x78\x9c" + bomb;
    std::string chunk = std::string("mxfile\0\0", 8) + zlib;
    auto be32 = [](std::size_t v) {
        std::string out;
        for (int i = 3; i >= 0; --i) {
            out.push_back(static_cast<char>((v >> (8 * i)) & 0xFF));
        }
        return out;
    };
    std::string png
        = std::string("\x89PNG\r\n\x1a\n", 8) + be32(chunk.size()) + "zTXt" + chunk + "CRC!";
    DrawioFile from_png = read_drawio_file(png, kSmallBudget);
    EXPECT_FALSE(from_png.xml);
    EXPECT_EQ(from_png.problem,
        std::optional<std::string>("The PNG's draw.io diagram could not be decompressed: "
                                   "The decompressed data is larger than 1 MiB"));
    // import_drawio gives the file its budget too.
    ImportResult imported = import_drawio(png, { .max_inflated = kSmallBudget });
    ASSERT_EQ(imported.report.dropped.size(), 1u);
    EXPECT_EQ(imported.report.dropped[0].message, *from_png.problem);
    // A chunk that is not deflate data reports that no diagram is embedded.
    std::string junk = std::string("mxfile\0\0", 8) + "not zlib";
    DrawioFile malformed = read_drawio_file(
        std::string("\x89PNG\r\n\x1a\n", 8) + be32(junk.size()) + "zTXt" + junk + "CRC!");
    EXPECT_EQ(malformed.problem, std::optional<std::string>("PNG has no embedded draw.io diagram"));
    // A valid chunk counts what it decompressed against the import's budget.
    std::string fine = std::string("mxfile\0\0", 8)
        + std::string("\x78\x9c\xcb\x48\xcd\xc9\xc9\x07\x00\x06\x2c\x02\x15", 13);
    DrawioFile from_fine = read_drawio_file(
        std::string("\x89PNG\r\n\x1a\n", 8) + be32(fine.size()) + "zTXt" + fine + "CRC!");
    EXPECT_EQ(from_fine.xml, std::optional<std::string>("hello")); // zlib of "hello"
    EXPECT_EQ(from_fine.inflated, 5u);
}

// Where std::size_t has 32 bits, some of these lengths take a sum with the position around to where
// the reader was, or before it: src/wasm/src/index.test.ts imports the same files there.
TEST(Drawio, APngChunkLongerThanTheFileIsItsLast)
{
    const std::string signature("\x89PNG\r\n\x1a\n", 8);
    auto chunk = [](std::uint32_t length, std::string_view type, std::string_view data) {
        std::string out;
        for (int i = 3; i >= 0; --i) {
            out.push_back(static_cast<char>((length >> (8 * i)) & 0xFF));
        }
        return out.append(type).append(data);
    };
    const std::string_view text("mxfile\0<mxfile/>", 16);
    const std::string empty = chunk(0, "IHDR", "CRC!");
    const std::string diagram = chunk(16, "tEXt", text) + "CRC!";
    const std::optional<std::string> no_diagram = "PNG has no embedded draw.io diagram";
    for (std::uint32_t length : { 0xFFFF'FFF4U, 0xFFFF'FFE8U, 0xFFFF'FFFFU, 0x7FFF'FFFFU, 21U }) {
        const std::string longer = chunk(length, "IDAT", "") + std::string(20, '\0');
        EXPECT_EQ(read_drawio_file(signature + longer).problem, no_diagram) << length;
        EXPECT_EQ(read_drawio_file(signature + empty + longer).problem, no_diagram) << length;
        // A diagram before it is found.
        EXPECT_EQ(read_drawio_file(signature + diagram + longer).xml,
            std::optional<std::string>("<mxfile/>"))
            << length;
    }
    // A diagram whose chunk is cut short, or has no checksum, is read as far as it goes.
    EXPECT_EQ(read_drawio_file(signature + chunk(0xFFFF'FFF4U, "tEXt", text)).xml,
        std::optional<std::string>("<mxfile/>"));
    EXPECT_EQ(read_drawio_file(signature + empty + chunk(16, "tEXt", text)).xml,
        std::optional<std::string>("<mxfile/>"));
    // Files that end inside the signature or a chunk's head.
    const std::string whole = signature + diagram;
    for (std::size_t size = 4; size < 16; ++size) {
        EXPECT_EQ(read_drawio_file(whole.substr(0, size)).problem, no_diagram) << size;
    }
}

TEST(Drawio, CountsWhatTheFileDecompressedAgainstItsPages)
{
    // An SVG whose content decompresses to 600 KB, holding a page that decompresses to 500 KB: each
    // fits a 1 MiB budget alone, but not together.
    const std::string page = compressed_page("P", padded_page(500'000));
    std::string mxfile = "<mxfile>" + page + "<!--";
    constexpr std::string_view kEnd = "--></mxfile>";
    mxfile += std::string(600'000 - mxfile.size() - kEnd.size(), ' ') + std::string(kEnd);
    const std::string svg = "<svg content=\"" + base64_encode(deflate_raw(mxfile)) + "\"/>";
    const DrawioOptions small { .max_inflated = kSmallBudget };
    EXPECT_TRUE(import_drawio("<mxfile>" + page + "</mxfile>", small).report.dropped.empty());
    ImportResult r = import_drawio(svg, small);
    ASSERT_FALSE(r.report.dropped.empty());
    EXPECT_EQ(r.report.dropped[0].message,
        "Page \"P\" could not be decompressed: the file would decompress to more than 1 MiB in "
        "all");
}

TEST(Drawio, DecodesNamedEntitiesInLabels)
{
    EXPECT_EQ(io::decode_entities("&laquo;a&raquo; &rarr; &rArr; &copy; &mdash; &bogus;"),
        "«a» → ⇒ © — &bogus;");
    EXPECT_EQ(io::html_to_text("&laquo;Annotation&raquo;<br/><b>Component</b>"),
        "«Annotation»\nComponent");
}

TEST(Drawio, ReadsTheFontStyleOfEachLineOfAnHtmlLabel)
{
    EXPECT_EQ(
        io::html_line_font_styles("&laquo;A&raquo;<br/><b>B</b>", 0), (std::vector<int> { 0, 1 }));
    // A line is bold only when all of its text is; the cell's fontStyle runs under every line.
    EXPECT_EQ(io::html_line_font_styles("<b>A</b> b<br><i>c</i>", 4), (std::vector<int> { 4, 6 }));
    // Blank lines collapse as html_to_text collapses them.
    EXPECT_EQ(io::html_line_font_styles("<br><u>x</u><br><br><br>y<br>", 0),
        (std::vector<int> { 4, 0, 0 }));
    EXPECT_EQ(
        io::html_line_font_styles("<strong>a <em>b</em></strong>", 0), (std::vector<int> { 1 }));
    // A stray </b> closes nothing; a '<' without a '>' is text.
    EXPECT_EQ(io::html_line_font_styles("</b>a<br><b>b", 0), (std::vector<int> { 0, 1 }));
    EXPECT_EQ(io::html_line_font_styles("a<br><b>c</b> <d <e", 0), (std::vector<int> { 0, 0 }));
    // A <br> with attributes breaks the line (draw.io writes `<br style="font-size: 16px;">`).
    EXPECT_EQ(
        io::html_line_font_styles("a<br class=\"x\"><b>b</b>", 0), (std::vector<int> { 0, 1 }));
    // Inline CSS sets and clears bits: an inner `font-weight: normal` undoes the cell's bold.
    EXPECT_EQ(io::html_line_font_styles(
                  "Task 3<br style=\"font-size: 16px;\"><span style=\"font-weight: normal; "
                  "font-size: 16px;\"><i>New</i></span>",
                  1),
        (std::vector<int> { 1, 2 }));
    EXPECT_EQ(io::html_line_font_styles(
                  "<span style='font-style:italic;text-decoration: underline line-through'>a"
                  "</span><br><span style=\"font-weight: 700\">b</span>",
                  0),
        (std::vector<int> { 14, 1 }));
    // A closing tag closes the innermost element of its name, whatever is open inside it.
    EXPECT_EQ(io::html_line_font_styles("<b><span>a</b>b</span>", 0).size(), 1U);
}

TEST(Drawio, ReadsAMalformedFontStyleAsDrawioDoes)
{
    for (const char* font_style : { "abc", "1e300", "-1e300", "NaN" }) {
        std::string xml = std::string(R"(<mxfile><diagram name="Main"><mxGraphModel><root>
      <mxCell id="0"/><mxCell id="1" parent="0"/>
      <mxCell id="a" vertex="1" parent="1" value="x&lt;br&gt;&lt;b&gt;y&lt;/b&gt;" style="html=1;fontStyle=)")
            + font_style
            + R"(;"><mxGeometry x="0" y="0" width="80" height="40" as="geometry"/></mxCell>
    </root></mxGraphModel></diagram></mxfile>)";
        ImportResult r = import_drawio(xml);
        const Model drawn = test::as_drawn(r.model);
        const Element* a = r.model.elements.begin() == r.model.elements.end()
            ? nullptr
            : &*drawn.elements.begin();
        ASSERT_NE(a, nullptr) << font_style;
        ASSERT_TRUE(a->style && a->style->find("lineFontStyles")) << font_style;
        EXPECT_EQ(*a->style->find("lineFontStyles"), "0,1") << font_style;
    }
}

TEST(Drawio, ReadsStrikeThroughAsFontStyleEight)
{
    EXPECT_EQ(
        io::html_line_font_styles("<strike>a</strike><br><s>b</s><br><del>c</del> <b>d</b>", 0),
        (std::vector<int> { 8, 8, 0 }));
    EXPECT_EQ(io::html_line_font_styles("<b><strike>a</strike></b>", 2), (std::vector<int> { 11 }));
}

TEST(Drawio, ReadsTheFontStyleOfEachRunOfAnHtmlLabel)
{
    using io::FontRun;
    // fig6: one line with a struck-through, a bold, an italic and an underlined word.
    EXPECT_EQ(
        io::html_font_runs(
            "Text <strike>Text</strike> Text Text <b>Text</b> Text Text <i>Text</i> Text Text "
            "Text <u>Text</u> Text&nbsp;",
            0),
        (std::vector<FontRun> { { 5, 0 }, { 4, 8 }, { 11, 0 }, { 4, 1 }, { 11, 0 }, { 4, 2 },
            { 16, 0 }, { 4, 4 }, { 5, 0 } }));
    // A run of blanks takes the style of its first blank; a line break that of the run before it.
    EXPECT_EQ(io::html_font_runs("<u>a&nbsp; </u> b<br><b>c</b>", 0),
        (std::vector<FontRun> { { 2, 4 }, { 2, 0 }, { 1, 1 } }));
    // Code points, not bytes: "é" is one.
    EXPECT_EQ(io::html_font_runs("<b>é</b>x", 0), (std::vector<FontRun> { { 1, 1 }, { 1, 0 } }));
    EXPECT_EQ(io::html_font_runs("a<br class=\"x\"><b>b</b>", 0),
        (std::vector<FontRun> { { 2, 0 }, { 1, 1 } }));
}

TEST(Drawio, DrawsAGitflowPageAsDrawioDoes)
{
    // From a gitflow diagram: a branch's name in a filled, outlined `text` box, and a rounded,
    // dashed line at right angles through a waypoint below its source.
    const char* xml = R"(<mxfile><diagram name="Flow"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="t" value="Feature team 1" vertex="1" parent="1" style="text;html=1;strokeColor=#654E70;fillColor=#e1d5e7;align=center;verticalAlign=middle;whiteSpace=wrap;rounded=0;">
      <mxGeometry x="300" y="200" width="90" height="20" as="geometry"/></mxCell>
    <mxCell id="a" value="" vertex="1" parent="1" style="ellipse;whiteSpace=wrap;html=1;aspect=fixed;">
      <mxGeometry x="80" y="170" width="20" height="20" as="geometry"/></mxCell>
    <mxCell id="b" value="" vertex="1" parent="1" style="ellipse;whiteSpace=wrap;html=1;aspect=fixed;">
      <mxGeometry x="120" y="200" width="20" height="20" as="geometry"/></mxCell>
    <mxCell id="e" edge="1" parent="1" source="a" target="b" style="edgeStyle=orthogonalEdgeStyle;rounded=1;html=1;dashed=1;endArrow=none;">
      <mxGeometry relative="1" as="geometry"><Array as="points"><mxPoint x="90" y="190"/></Array></mxGeometry></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    ImportResult r = import_drawio(xml);
    const Model drawn = test::as_drawn(r.model);
    const Element* box = nullptr;
    for (const auto& e : drawn.elements) {
        if (e.name == "Feature team 1") {
            box = &e;
        }
    }
    ASSERT_NE(box, nullptr);
    // A `text` cell with a fill or a line is a box, not bare text; one with neither stays text.
    EXPECT_EQ(box->shape, std::optional<std::string>("rect"));
    EXPECT_EQ(
        shape_for({ "text" }, { { "fillColor", "none" }, { "strokeColor", "none" } }).base, "text");
    EXPECT_EQ(shape_for({ "text" }, { { "strokeColor", "#654E70" } }).base, "rect");
    ASSERT_EQ(r.model.relationships.size(), 1u);
    const Relationship& line = *drawn.relationships.begin();
    ASSERT_TRUE(line.style && line.style->find("rounded"));
    EXPECT_EQ(*line.style->find("rounded"), "1");

    auto view = dd::test::ok(resolve_view(r.model, "Flow"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    // draw.io's SegmentConnector: the waypoint is in both of the source's channels, so the target
    // decides, and the line runs on down past the waypoint and in at the target's left.
    const EdgeRoute* route = geometry.edges.find(line.id);
    ASSERT_NE(route, nullptr);
    ASSERT_EQ(route->points.size(), 3u);
    EXPECT_EQ(route->points[0], (Point { 10, 20 }));
    EXPECT_EQ(route->points[1], (Point { 10, 40 }));
    EXPECT_EQ(route->points[2], (Point { 40, 40 }));
    const std::string svg = render_svg(view, geometry);
    const std::string node = dd::test::item_svg(svg, "dd-node", box->id);
    EXPECT_NE(node.find("<rect"), std::string::npos) << node;
    EXPECT_NE(node.find("fill=\"#e1d5e7\""), std::string::npos) << node;
    // In draw.io's 12px, on one line, as draw.io fits it in the box.
    EXPECT_NE(node.find("font-size=\"12\""), std::string::npos) << node;
    EXPECT_NE(node.find("font-family=\"Helvetica"), std::string::npos) << node;
    EXPECT_NE(node.find(">Feature team 1<"), std::string::npos) << node;
    // A line 1px wide, its dashes 3px on and 3px off, with rounded corners.
    const std::string edge = dd::test::item_svg(svg, "dd-edge", escape_xml(line.id));
    EXPECT_NE(edge.find("stroke-width=\"1\""), std::string::npos) << edge;
    EXPECT_NE(edge.find("stroke-dasharray=\"3 3\""), std::string::npos) << edge;
    EXPECT_NE(edge.find(" Q"), std::string::npos) << edge;
}

TEST(Drawio, WritesEachLookOnceAsATagBlock)
{
    // Two shapes and a line of one look each, and a shape of another: one block per look, named
    // by its colour and shape, and no style string on a declaration.
    const char* xml = R"(<mxfile><diagram name="Flow"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="A" vertex="1" parent="1" style="ellipse;whiteSpace=wrap;html=1;fillColor=#dae8fc;strokeColor=#6c8ebf;">
      <mxGeometry x="0" y="0" width="40" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="B" vertex="1" parent="1" style="ellipse;whiteSpace=wrap;html=1;fillColor=#dae8fc;strokeColor=#6c8ebf;">
      <mxGeometry x="100" y="0" width="40" height="40" as="geometry"/></mxCell>
    <mxCell id="c" value="C" vertex="1" parent="1" style="ellipse;whiteSpace=wrap;html=1;fillColor=#d5e8d4;strokeColor=#82b366;">
      <mxGeometry x="200" y="0" width="40" height="40" as="geometry"/></mxCell>
    <mxCell id="e" edge="1" parent="1" source="a" target="b" style="dashed=1;endArrow=none;strokeColor=#82b366;">
      <mxGeometry relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    ImportResult r = import_drawio(xml);
    const std::string text = dsl::print(r.model);
    EXPECT_NE(text.find("style tag \"blue ellipse\" {"), std::string::npos) << text;
    EXPECT_NE(text.find("style tag \"green ellipse\" {"), std::string::npos) << text;
    EXPECT_NE(text.find("style relationship tag \"green dashed line\" {"), std::string::npos)
        << text;
    EXPECT_EQ(text.find("blue ellipse 2"), std::string::npos) << text; // A and B share theirs
    EXPECT_EQ(text.find(" style \""), std::string::npos) << text;
    EXPECT_NE(text.find("tag \"blue ellipse\" prop \"drawio.id\" \"a\""), std::string::npos)
        << text;

    // Read back, a view draws each item with the style it was imported with.
    auto parsed = dsl::parse(text);
    ASSERT_TRUE(std::none_of(parsed.diagnostics.begin(), parsed.diagnostics.end(),
        [](const dsl::Diagnostic& d) { return d.severity == dsl::Severity::Error; }));
    auto imported = dd::test::ok(resolve_view(r.model, "Flow"));
    auto read = dd::test::ok(resolve_view(parsed.model, "Flow"));
    ASSERT_EQ(read.elements.size(), imported.elements.size());
    for (std::size_t i = 0; i < read.elements.size(); ++i) {
        EXPECT_EQ(read.elements[i].style, imported.elements[i].style);
    }
    ASSERT_EQ(read.relationships.size(), 1u);
    EXPECT_EQ(read.relationships[0].style, imported.relationships[0].style);
    // The printed text reads back to itself.
    EXPECT_EQ(dsl::print(parsed.model), text);
}

TEST(Drawio, NamesEachLookByItsColourAndShape)
{
    // Colours by their hue, in #rgb or #rrggbb, either case; greys by lightness; a look on two
    // shapes is two looks; and two looks of one name are numbered.
    const char* xml = R"(<mxfile><diagram name="P"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="A" vertex="1" parent="1" style="ellipse;html=1;fillColor=#DAE8FC;"><mxGeometry width="40" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="B" vertex="1" parent="1" style="rhombus;html=1;fillColor=#DAE8FC;"><mxGeometry x="50" width="40" height="40" as="geometry"/></mxCell>
    <mxCell id="c" value="C" vertex="1" parent="1" style="ellipse;html=1;fillColor=#f80;"><mxGeometry x="100" width="40" height="40" as="geometry"/></mxCell>
    <mxCell id="d" value="D" vertex="1" parent="1" style="ellipse;html=1;fillColor=#f5f5f5;"><mxGeometry x="150" width="40" height="40" as="geometry"/></mxCell>
    <mxCell id="e" value="E" vertex="1" parent="1" style="ellipse;html=1;fillColor=#ffffff;"><mxGeometry x="200" width="40" height="40" as="geometry"/></mxCell>
    <mxCell id="f" value="F" vertex="1" parent="1" style="ellipse;html=1;fillColor=#gg0000;strokeColor=#000;"><mxGeometry x="250" width="40" height="40" as="geometry"/></mxCell>
    <mxCell id="g" value="G" vertex="1" parent="1" style="ellipse;html=1;fillColor=#dae8fc;fontSize=10;"><mxGeometry x="300" width="40" height="40" as="geometry"/></mxCell>
    <mxCell id="h" value="H" vertex="1" parent="1" style="ellipse;html=1;fillColor=none;"><mxGeometry x="350" width="40" height="40" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    const Model m = import_drawio(xml).model;
    auto tag_of = [&](const char* label) {
        for (const auto& e : m.elements) {
            if (e.name == label) {
                return e.tags.empty() ? std::string() : e.tags.front();
            }
        }
        return std::string("(none)");
    };
    EXPECT_EQ(tag_of("A"), "blue ellipse");
    EXPECT_EQ(tag_of("B"), "blue rhombus");
    EXPECT_EQ(tag_of("C"), "orange ellipse");
    EXPECT_EQ(tag_of("D"), "grey ellipse");
    EXPECT_EQ(tag_of("E"), "white ellipse");
    EXPECT_EQ(tag_of("F"), "black ellipse"); // a fill that is no colour: named by its stroke
    EXPECT_EQ(tag_of("G"), "blue ellipse 2");
    EXPECT_EQ(tag_of("H"), "plain ellipse");
}

TEST(Drawio, ImportsTextStylesWithinALine)
{
    // fig6.drawio: a label with styled words, and three blank labels in styled <div>s.
    const char* xml = R"(<mxfile><diagram name="Page-1"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="b1" parent="1" vertex="1" style="text;html=1;whiteSpace=wrap;strokeColor=none;fillColor=none;align=center;verticalAlign=middle;rounded=0;fontColor=#000000;" value="&lt;div style=&quot;background-color: rgb(18, 19, 20); font-family: Menlo, Monaco, &amp;quot;Courier New&amp;quot;, monospace; line-height: 18px; white-space: pre;&quot;&gt;&lt;div&gt;&lt;br&gt;&lt;/div&gt;&lt;/div&gt;"><mxGeometry height="30" width="60" x="240" y="160" as="geometry"/></mxCell>
    <mxCell id="b2" parent="1" vertex="1" style="text;html=1;whiteSpace=wrap;strokeColor=none;fillColor=none;align=center;verticalAlign=middle;rounded=0;" value="&lt;div style=&quot;color: rgb(187, 190, 191); white-space: pre;&quot;&gt;&lt;br&gt;&lt;/div&gt;"><mxGeometry height="60" width="550" x="-17" y="220" as="geometry"/></mxCell>
    <mxCell id="t" parent="1" vertex="1" style="text;html=1;whiteSpace=wrap;strokeColor=none;fillColor=none;align=center;verticalAlign=middle;rounded=0;" value="Text &lt;strike&gt;Text&lt;/strike&gt; Text Text &lt;b&gt;Text&lt;/b&gt; Text Text &lt;i&gt;Text&lt;/i&gt; Text Text Text &lt;u&gt;Text&lt;/u&gt; Text&amp;nbsp;"><mxGeometry height="75" width="120" x="140" y="223" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    ImportResult r = import_drawio(xml);
    const Model drawn = test::as_drawn(r.model);
    const Element* t = nullptr;
    for (const auto& e : drawn.elements) {
        if (e.name.rfind("Text", 0) == 0) {
            t = &e;
        }
    }
    ASSERT_NE(t, nullptr);
    EXPECT_EQ(t->name, "Text Text Text Text Text Text Text Text Text Text Text Text Text");
    ASSERT_TRUE(t->style && t->style->find("fontRuns"));
    EXPECT_EQ(*t->style->find("fontRuns"), "5:0,4:8,11:0,4:1,11:0,4:2,16:0,4:4,5:0");
    EXPECT_FALSE(t->style->find("lineFontStyles"));

    auto view = dd::test::ok(resolve_view(r.model, "Page_1"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const std::string svg = render_svg(view, geometry);
    const std::string node = dd::test::item_svg(svg, "dd-node", t->id);
    EXPECT_NE(node.find("<tspan text-decoration=\"line-through\">Text</tspan>"), std::string::npos)
        << node;
    EXPECT_NE(node.find("<tspan font-weight=\"600\">Text</tspan>"), std::string::npos) << node;
    EXPECT_NE(node.find("<tspan font-style=\"italic\">Text</tspan>"), std::string::npos) << node;
    EXPECT_NE(node.find("<tspan text-decoration=\"underline\">Text</tspan>"), std::string::npos)
        << node;
    // The blank labels stay blank: no box behind them, no text.
    for (const auto& e : drawn.elements) {
        if (&e == t) {
            continue;
        }
        EXPECT_EQ(e.name, "");
        const std::string blank = dd::test::item_svg(svg, "dd-node", e.id);
        EXPECT_EQ(blank.find("<text"), std::string::npos) << blank;
        EXPECT_EQ(blank.find("fill=\"#121314\""), std::string::npos) << blank;
    }

    // The native canvases and the PDF get each run in its own style.
    auto list = draw::display_list_from_svg(svg);
    ASSERT_TRUE(list);
    std::vector<draw::TextSpan> spans;
    for (const auto& item : list->items) {
        if (item.kind == draw::Item::Label && item.owner == t->id) {
            for (const auto& sp : item.text.spans) {
                spans.push_back(sp);
            }
        }
    }
    auto styled = [&](auto has) {
        return std::count_if(
            spans.begin(), spans.end(), [&](const draw::TextSpan& sp) { return has(sp); });
    };
    EXPECT_EQ(styled([](const draw::TextSpan& sp) { return sp.strike; }), 1);
    EXPECT_EQ(styled([](const draw::TextSpan& sp) { return sp.bold; }), 1);
    EXPECT_EQ(styled([](const draw::TextSpan& sp) { return sp.italic; }), 1);
    EXPECT_EQ(styled([](const draw::TextSpan& sp) { return sp.underline; }), 1);
}

TEST(Drawio, DrawsFontRunsOnlyWhenTheyFitTheName)
{
    auto r = dsl::parse(R"(theme drawio
model {
  a = process "ab cd\nef" prop "drawio.id" "d1"
  b = process "edited" prop "drawio.id" "d2"
  c = process "bad" prop "drawio.id" "d3"
  d = process "big" prop "drawio.id" "d4"
}
view v {
  include *
  layout fixed
  pin a at 0, 0 size 200, 60
  pin b at 0, 100 size 200, 60
  pin c at 0, 200 size 200, 60
  pin d at 0, 300 size 200, 60
}
style a { fontRuns "1:1,2:0,2:12,1:0,2:2" }
style b { fontRuns "1:1,2:0" }
style c { fontRuns "x:1,2:0" }
style d { fontRuns "1e300:1" }
)");
    // Runs that are not numbers are reported, and drawn as if they were not there.
    ASSERT_EQ(r.diagnostics.size(), 2u);
    EXPECT_TRUE(r.diagnostics[0].message.ends_with("not \"x:1,2:0\"")) << r.diagnostics[0].message;
    EXPECT_TRUE(r.diagnostics[1].message.ends_with("not \"1e300:1\"")) << r.diagnostics[1].message;
    auto view = dd::test::ok(resolve_view(r.model, "v"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const std::string svg = render_svg(view, geometry);
    auto node = [&](const std::string& id) { return dd::test::item_svg(svg, "dd-node", id); };
    EXPECT_NE(node("a").find("<tspan font-weight=\"600\">a</tspan><tspan>b </tspan><tspan "
                             "text-decoration=\"underline line-through\">cd</tspan></text>"),
        std::string::npos)
        << node("a");
    // The second line is all one style: no runs.
    EXPECT_NE(node("a").find("font-style=\"italic\" fill=\"#000000\">ef</text>"), std::string::npos)
        << node("a");
    for (const char* id : { "b", "c", "d" }) {
        EXPECT_EQ(node(id).find("<tspan"), std::string::npos) << node(id);
    }

    auto list = draw::display_list_from_svg(svg);
    ASSERT_TRUE(list);
    const draw::Text* first = nullptr;
    for (const auto& item : list->items) {
        if (item.kind == draw::Item::Label && item.owner == "a" && !first) {
            first = &item.text;
        }
    }
    ASSERT_NE(first, nullptr);
    EXPECT_EQ(first->content, "ab cd");
    ASSERT_EQ(first->spans.size(), 3U);
    EXPECT_TRUE(first->spans[0].bold);
    EXPECT_EQ(first->spans[1].content, "b ");
    EXPECT_TRUE(first->spans[2].underline && first->spans[2].strike);
}

TEST(Labels, TurnLineBreakTagsIntoNewlinesThenDropTheOtherTags)
{
    // <br>s and closing block tags become line breaks first, then any other tag goes.
    EXPECT_EQ(html_to_text("a<BR \t/>b<br/>c<br  >d</DIV>e</h7>f</h6>g"), "a\nb\nc\nd\nef\ng");
    EXPECT_EQ(html_to_text("<a <br>x"), "<a\nx"); // the <br> goes first, so "<a" stays open
    EXPECT_EQ(html_to_text("x<br/ >y<brx>z<br"), "xyz<br"); // not <br>s; the last is never closed
    EXPECT_EQ(html_to_text("1 < 2 <b\nold>and</b> 3"), "1 and 3"); // a tag runs to the next '>'
    EXPECT_EQ(html_to_text("a > b <i>c"), "a > b c");
    EXPECT_EQ(html_to_text("</ div>a</divx>b</p >c"), "abc");
}

TEST(Drawio, ImportsALabelWithALargeEmbeddedImage)
{
    // A data URI of a few hundred KB inside one tag, which a recursive matcher overflows the stack
    // on.
    const std::string image
        = "&lt;img src=&quot;data:image/png;base64," + std::string(300'000, 'A') + "&quot;&gt;";
    const std::string xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" vertex="1" parent="1" value=")"
        + image + R"(&lt;br&gt;&lt;b&gt;Logo&lt;/b&gt;" style="html=1;">
      <mxGeometry x="0" y="0" width="160" height="60" as="geometry"/></mxCell>
    <mxCell id="b" vertex="1" parent="1" value=")"
        + image + R"(&lt;div&gt;Plain&lt;/div&gt;" style="rounded=1;">
      <mxGeometry x="0" y="80" width="160" height="60" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    auto start = std::chrono::steady_clock::now();
    ImportResult r = import_drawio(xml);
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(5));
    ASSERT_EQ(r.model.elements.size(), 2u);
    const Element* a = nullptr;
    const Element* b = nullptr;
    for (const auto& e : r.model.elements) {
        const std::string* id = e.properties.find("drawio.id");
        ASSERT_NE(id, nullptr);
        (*id == "a" ? a : b) = &e;
    }
    ASSERT_TRUE(a && b);
    EXPECT_EQ(a->name, "Logo");
    EXPECT_EQ(b->name, "Plain");
    ASSERT_NE(a->properties.find("drawio.label"), nullptr); // html=1 with tags keeps the HTML
    EXPECT_EQ(b->properties.find("drawio.label"), nullptr);
}

TEST(Drawio, TellsHtmlLabelsAndTheHtmlToKeepByTheirTags)
{
    // Without html=1, a label is HTML when it holds one of a few tags as a whole word, in any case.
    // With html=1, its HTML is kept when it holds a '<' and a letter with a '>' after them.
    const std::vector<std::tuple<std::string, std::string, std::string, bool>> cases {
        // value, style, name, keeps drawio.label
        { "&lt;bold&gt;x", "", "<bold>x", false },
        { "&lt;brx&gt;x", "", "<brx>x", false },
        { "&lt;fonts&gt;x", "", "<fonts>x", false },
        { "&lt;b_&gt;x", "", "<b_>x", false },
        { "x&lt;SPAN class=a&gt;y", "", "xy", false },
        { "x&lt;B&gt;y", "", "xy", false },
        { "x&lt;b-c&gt;y", "", "xy", false },
        { "x&lt;b", "", "x<b", false },
        { "a &lt;1&gt; b", "html=1;", "a b", false },
        { "x &lt;a", "html=1;", "x <a", false },
        { "x &lt;", "html=1;", "x <", false },
        { "x &lt;A href=y&gt;z", "html=1;", "x z", true },
        { "&lt;a &lt;1&gt;", "html=1;", "", true },
    };
    for (const auto& [value, style, name, keeps] : cases) {
        SCOPED_TRACE(value);
        const std::string xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
      <mxCell id="0"/><mxCell id="1" parent="0"/>
      <mxCell id="a" vertex="1" parent="1" value=")"
            + value + R"(" style=")" + style + R"(">
        <mxGeometry x="0" y="0" width="160" height="20" as="geometry"/></mxCell>
    </root></mxGraphModel></diagram></mxfile>)";
        ImportResult r = import_drawio(xml);
        ASSERT_EQ(r.model.elements.size(), 1u);
        const Element& e = *r.model.elements.begin();
        EXPECT_EQ(e.name, name);
        EXPECT_EQ(e.properties.find("drawio.label") != nullptr, keeps);
    }
}

TEST(Drawio, KeepsAngleBracketsInLabelsThatAreNotHtml)
{
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" vertex="1" parent="1" value="+ pair: Pair&lt;S, T&gt;" style="text;align=left;">
      <mxGeometry x="0" y="0" width="160" height="20" as="geometry"/></mxCell>
    <mxCell id="b" vertex="1" parent="1" value="+ f: Function&lt;U, T&gt;" style="text;align=left;">
      <mxGeometry x="0" y="40" width="160" height="20" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    ImportResult r = import_drawio(xml);
    // Free text is the view's text.
    std::vector<std::string> names;
    for (const auto& d : r.model.views.begin()->decorations) {
        EXPECT_EQ(d.kind, DecorationKind::Text);
        names.push_back(d.text.value_or(""));
    }
    std::sort(names.begin(), names.end());
    EXPECT_EQ(names, (std::vector<std::string> { "+ f: Function<U, T>", "+ pair: Pair<S, T>" }));
}

TEST(Drawio, DrawsAStruckThroughLabel)
{
    auto r = dsl::parse(R"(theme drawio
model {
  a = process "gone" prop "drawio.id" "d1"
}
view v {
  include *
  layout fixed
  pin a at 0, 0 size 120, 60
}
style a { fontStyle 12 }
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
    auto view = dd::test::ok(resolve_view(r.model, "v"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    const std::string svg = render_svg(view, geometry);
    const std::string node = dd::test::item_svg(svg, "dd-node", "a");
    EXPECT_NE(node.find("text-decoration=\"underline line-through\""), std::string::npos) << node;
    auto list = draw::display_list_from_svg(svg);
    ASSERT_TRUE(list);
    bool struck = false;
    for (const auto& item : list->items) {
        if (item.kind == draw::Item::Label && item.owner == "a") {
            struck = item.text.strike && item.text.underline && item.text.spans.empty();
        }
    }
    EXPECT_TRUE(struck);
}

TEST(Drawio, TrimsTheRunsOfATextAsItsText)
{
    // Blanks at either end go, from the runs too; a run cut by the trim keeps its style.
    auto list = draw::display_list_from_svg(
        R"(<svg xmlns="http://www.w3.org/2000/svg" width="100" height="40"><text x="0" y="20" fill="#000">)"
        R"(<tspan> </tspan><tspan font-weight="600"> a</tspan><tspan>b</tspan>)"
        R"(<tspan text-decoration="line-through">c </tspan><tspan>  </tspan></text></svg>)");
    ASSERT_TRUE(list);
    const draw::Text* text = nullptr;
    for (const auto& item : list->items) {
        if (item.kind == draw::Item::Label) {
            text = &item.text;
        }
    }
    ASSERT_NE(text, nullptr);
    EXPECT_EQ(text->content, "abc");
    ASSERT_EQ(text->spans.size(), 3U);
    EXPECT_EQ(text->spans[0].content, "a");
    EXPECT_TRUE(text->spans[0].bold);
    EXPECT_EQ(text->spans[1].content, "b");
    EXPECT_EQ(text->spans[2].content, "c");
    EXPECT_TRUE(text->spans[2].strike);
    // Runs all in one style are the text's own style.
    auto plain = draw::display_list_from_svg(
        R"(<svg xmlns="http://www.w3.org/2000/svg" width="100" height="40"><text x="0" y="20" fill="#000">)"
        R"(<tspan font-style="italic">a </tspan><tspan font-style="italic">b</tspan></text></svg>)");
    ASSERT_TRUE(plain);
    const draw::Text* one = nullptr;
    for (const auto& item : plain->items) {
        if (item.kind == draw::Item::Label) {
            one = &item.text;
        }
    }
    ASSERT_NE(one, nullptr);
    EXPECT_TRUE(one->italic);
    EXPECT_TRUE(one->spans.empty());
    EXPECT_EQ(one->content, "a b");
}

TEST(Drawio, KeepsTheHeaderLabelOfTablesAndLifelinesThatHoldOthers)
{
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="t" value="Customer" vertex="1" parent="1" style="shape=table;startSize=30;container=1;html=1;">
      <mxGeometry x="0" y="40" width="180" height="120" as="geometry"/></mxCell>
    <mxCell id="r" value="" vertex="1" parent="t" style="shape=tableRow;html=1;">
      <mxGeometry y="30" width="180" height="30" as="geometry"/></mxCell>
    <mxCell id="l" value="obj:Lifeline" vertex="1" parent="1" style="shape=umlLifeline;perimeter=lifelinePerimeter;html=1;container=1;">
      <mxGeometry x="300" y="40" width="100" height="300" as="geometry"/></mxCell>
    <mxCell id="b" value="" vertex="1" parent="l" style="html=1;points=[];">
      <mxGeometry x="45" y="80" width="10" height="80" as="geometry"/></mxCell>
    <mxCell id="g" value="Group" vertex="1" parent="1" style="rounded=0;html=1;">
      <mxGeometry x="500" y="40" width="200" height="200" as="geometry"/></mxCell>
    <mxCell id="c" value="child" vertex="1" parent="g" style="html=1;">
      <mxGeometry x="20" y="20" width="60" height="40" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    ImportResult r = import_drawio(xml);
    const Model drawn = test::as_drawn(r.model);
    auto valign = [&](const std::string& id) {
        const Element* e = drawn.elements.find(id);
        const std::string* v = e && e->style ? e->style->find("verticalAlign") : nullptr;
        return v ? *v : std::string("<none>");
    };
    EXPECT_EQ(valign("Customer"), "<none>");
    EXPECT_EQ(valign("obj_Lifeline"), "<none>");
    EXPECT_EQ(valign("Group"), "middle");
}

TEST(DrawioImport, UsesAStencilSetUnderTheCoresAlias)
{
    dd::io::DrawioIndex index;
    index.sets.push_back({ "drawio-test-set", "2.1.0" });
    index.styles.emplace("mxgraph.test.box", std::pair<std::size_t, std::string>(0, "box"));
    dd::io::DrawioOptions options;
    options.stencils = &index;
    const std::string xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="Box" style="shape=mxgraph.test.box;" vertex="1" parent="1">
      <mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    dd::io::ImportResult r = dd::io::import_drawio(xml, options);
    // library::preferred_library_alias's name for the set, as the web palette and MCP give it.
    ASSERT_TRUE(r.model.libraries);
    ASSERT_EQ(r.model.libraries->size(), 1u);
    EXPECT_EQ(r.model.libraries->front(), (LibraryUse { "drawio-test-set", "^2", "test_set" }));
}

TEST(Labels, StartABlockOpenedAfterTextOnANewLine)
{
    // A browser draws `text<div>more</div>` on two lines; a block opened on an empty line adds
    // none.
    EXPECT_EQ(
        html_to_text("this is a multi line&nbsp;<div>text</div><div>oh, even a 3-line !!</div>"),
        "this is a multi line\ntext\noh, even a 3-line !!");
    EXPECT_EQ(html_to_text("<div>a</div><div>b</div>"), "a\nb");
    EXPECT_EQ(html_to_text("a <p class=\"x\">b</p>c"), "a\nb\nc");
    EXPECT_EQ(html_to_text("a<divx>c<span>d"), "acd"); // not blocks
    EXPECT_EQ(html_to_text("a<br style=\"font-size: 16px;\">b<br\tclass=x/>c"), "a\nb\nc");
    EXPECT_EQ(io::html_line_font_styles("a<div><b>b</b></div>", 0), (std::vector<int> { 0, 1 }));
}

TEST(Drawio, FillsPlaceholdersFromTheContainersWhenAskedTo)
{
    // draw.io fills a `placeholders="1"` cell's %name% from its own attributes, then its
    // containers'.
    const std::string xml = drawio_page(
        R"(<object label="DOING" status="In progress" id="col"><mxCell style="swimlane;startSize=1;" vertex="1" parent="1">)"
        R"(<mxGeometry x="0" y="34" width="180" height="300" as="geometry"/></mxCell></object>)"
        R"(<object label="Task 4&lt;br&gt;%status%" placeholders="1" id="card"><mxCell style="html=1;" vertex="1" parent="col">)"
        R"(<mxGeometry x="20" y="20" width="140" height="80" as="geometry"/></mxCell></object>)"
        R"(<object label="%status% %owner%" owner="Ann" id="own"><mxCell style="html=1;" vertex="1" parent="col">)"
        R"(<mxGeometry x="20" y="120" width="140" height="80" as="geometry"/></mxCell></object>)");
    ImportResult r = import_drawio(xml);
    ASSERT_TRUE(cell(r.model, "card"));
    EXPECT_EQ(cell(r.model, "card")->name, "Task 4\nIn progress");
    // Without placeholders="1" only the cell's own attributes fill it, as before.
    ASSERT_TRUE(cell(r.model, "own"));
    EXPECT_EQ(cell(r.model, "own")->name, "%status% Ann");
}

TEST(Drawio, ReadsASwimlaneColourAsTheColourOfItsSwimlane)
{
    const std::string xml = drawio_page(
        vertex("lane", "DONE",
            "swimlane;startSize=1;fillColor=#1BA1E2;strokeColor=none;verticalAlign=bottom;", 0, 0,
            180, 300)
        + vertex("card", "Task 7",
            "rounded=1;fillColor=swimlane;strokeColor=swimlane;fontColor=#FFFFFF;", 20, 20, 140, 80,
            "lane")
        + vertex("loose", "x", "fillColor=swimlane;fontColor=swimlane;", 300, 0, 80, 40));
    ImportResult r = import_drawio(xml);
    const Model drawn = test::as_drawn(r.model);
    const Element* card = cell(drawn, "card");
    ASSERT_TRUE(card && card->style);
    EXPECT_EQ(*card->style->find("fill"), "#1BA1E2");
    // The swimlane's own `none` is its stroke.
    EXPECT_EQ(*card->style->find("stroke"), "none");
    // Outside any swimlane: white for a fill, black for a text colour.
    const Element* loose = cell(drawn, "loose");
    ASSERT_TRUE(loose && loose->style);
    EXPECT_EQ(*loose->style->find("fill"), "#ffffff");
    EXPECT_EQ(*loose->style->find("fontColor"), "#000000");
    // The swimlane fills its header alone, startSize deep, with a bold label (draw.io's
    // stylesheet).
    const Element* lane = cell(drawn, "lane");
    ASSERT_TRUE(lane && lane->style);
    EXPECT_EQ(*lane->style->find("size"), "1");
    EXPECT_EQ(*lane->style->find("bodyFill"), "none"); // draw.io's unfilled body, said outright
    EXPECT_EQ(*lane->style->find("fontStyle"), "1");
}

TEST(Drawio, KeepsASwimlanesBodyFillAndAFontFamily)
{
    const std::string xml = drawio_page(
        vertex("a", "A",
            "swimlane;swimlaneFillColor=#eeeeee;fontStyle=2;fontFamily=Permanent Marker;", 0, 0,
            180, 300)
        + vertex("b", "B", "shape=swimlane;swimlaneFillColor=default;", 200, 0, 180, 300)
        + vertex("c", "C", "swimlane;startSize=abc;", 400, 0, 180, 300));
    ImportResult r = import_drawio(xml);
    const Model drawn = test::as_drawn(r.model);
    const Element* a = cell(drawn, "a");
    ASSERT_TRUE(a && a->style);
    EXPECT_EQ(*a->style->find("size"), "23"); // draw.io's stylesheet
    EXPECT_EQ(*a->style->find("bodyFill"), "#eeeeee");
    EXPECT_EQ(*a->style->find("fontStyle"), "2");
    EXPECT_EQ(*a->style->find("fontFamily"), "Permanent Marker");
    const Element* b = cell(drawn, "b");
    ASSERT_TRUE(b && b->style);
    EXPECT_EQ(*b->style->find("size"), "40"); // mxGraph's own default, without the named style
    EXPECT_EQ(*b->style->find("bodyFill"), "#ffffff");
    const Element* c = cell(drawn, "c");
    ASSERT_TRUE(c && c->style);
    EXPECT_EQ(*c->style->find("size"), "23");
}

TEST(Drawio, LetsInlineCssWinOverTheElementItSitsOn)
{
    // A browser draws `<b style="font-weight: normal">` plain: inline CSS wins over <b>.
    EXPECT_EQ(io::html_line_font_styles("<b style=\"font-weight: normal\">a</b><br><b>b</b>", 0),
        (std::vector<int> { 0, 1 }));
    // An element's own underline is undone by its CSS; an outer one's is not, CSS draws it through.
    EXPECT_EQ(io::html_line_font_styles("<u style=\"text-decoration: none\">a</u><br><u>b</u>", 0),
        (std::vector<int> { 0, 4 }));
    EXPECT_EQ(io::html_font_runs("<u>a<span style=\"text-decoration: none\">b</span></u>", 0),
        (std::vector<io::FontRun> { { 2, 4 } }));
    EXPECT_EQ(
        io::html_line_font_styles("<u>a<span style=\"text-decoration: none\">b</span></u><br>c", 0),
        (std::vector<int> { 4, 0 }));
    // A closed block lends its bits no further.
    EXPECT_EQ(io::html_line_font_styles(
                  "<div style=\"font-weight: bold\">a</div><div>b <i>c</i></div>", 0),
        (std::vector<int> { 1, 0 }));
    // Inline CSS alone is read, with no <b> or <i> in the label.
    const std::string xml = drawio_page(
        vertex("a", "A&lt;br&gt;&lt;span style=&quot;font-weight: bold&quot;&gt;x&lt;/span&gt;",
            "html=1;", 0, 0, 80, 40));
    ImportResult r = import_drawio(xml);
    const Model drawn = test::as_drawn(r.model);
    const Element* a = cell(drawn, "a");
    ASSERT_TRUE(a && a->style);
    ASSERT_TRUE(a->style->find("lineFontStyles"));
    EXPECT_EQ(*a->style->find("lineFontStyles"), "0,1");
    // Nesting past what the reading follows gives up on the styles, not on the label.
    std::string deep;
    for (int i = 0; i < 300; ++i) {
        deep += "<span>";
    }
    EXPECT_TRUE(io::html_line_font_styles("<b>x</b>" + deep + "y", 0).empty());
}

TEST(Drawio, TakesTheNearestSwimlanesColourAndSurvivesACycleOfParents)
{
    const std::string xml = drawio_page(
        vertex("outer", "Board", "swimlane;fillColor=#f5f5f5;", 0, 0, 400, 400)
        + vertex("col", "Col", "swimlane;fillColor=#006600;", 10, 30, 180, 300, "outer")
        + vertex("card", "Card", "fillColor=swimlane;", 20, 20, 140, 80, "col")
        + R"(<object label="%x%" placeholders="1" id="p"><mxCell style="html=1;" vertex="1" parent="q">)"
          R"(<mxGeometry x="0" y="0" width="40" height="20" as="geometry"/></mxCell></object>)"
          R"(<object label="Q" id="q"><mxCell style="html=1;" vertex="1" parent="p">)"
          R"(<mxGeometry x="0" y="0" width="40" height="20" as="geometry"/></mxCell></object>)");
    ImportResult r = import_drawio(xml);
    const Model drawn = test::as_drawn(r.model);
    const Element* card = cell(drawn, "card");
    ASSERT_TRUE(card && card->style);
    EXPECT_EQ(*card->style->find("fill"), "#006600");
    // The search up the cycle stops where it started: nothing fills %x%.
    ASSERT_TRUE(cell(drawn, "p"));
    EXPECT_EQ(cell(drawn, "p")->name, "%x%");
}

TEST(Drawio, ExportsASwimlanesHeaderBodyAndFontFamilyAndReadsThemBack)
{
    auto doc = dsl::parse(R"(model {
  lane = process "Lane"
}
view v {
  include lane
}
style lane { shape swimlane fill "#ff0000" size 50 bodyFill "#00ff00" fontFamily "Courier New" }
)");
    ASSERT_TRUE(doc.diagnostics.empty()) << doc.diagnostics.front().message;
    auto v2 = dd::test::ok(resolve_view(doc.model, "v"));
    auto g2 = dd::test::ok(layout(v2, create_measure()));
    const std::string drawio = export_drawio(doc.model, { DrawioPage { "v", g2.nodes, g2.edges } });
    EXPECT_NE(drawio.find("startSize=50;"), std::string::npos) << drawio;
    EXPECT_NE(drawio.find("swimlaneFillColor=#00ff00;"), std::string::npos) << drawio;
    EXPECT_NE(drawio.find("fontFamily=Courier New;"), std::string::npos) << drawio;
    EXPECT_EQ(drawio.find(";size=50"), std::string::npos) << drawio;
    ImportResult again = import_drawio(drawio);
    const Model read = test::as_drawn(again.model);
    const Element* lane = nullptr;
    for (const auto& e : read.elements) {
        if (e.name == "Lane") {
            lane = &e;
        }
    }
    ASSERT_TRUE(lane && lane->style) << drawio;
    EXPECT_EQ(*lane->style->find("size"), "50");
    EXPECT_EQ(*lane->style->find("bodyFill"), "#00ff00");
    EXPECT_EQ(*lane->style->find("fontFamily"), "Courier New");
    // Without a bodyFill the body takes the fill, in draw.io too; a line's font goes with it.
    auto plain = dsl::parse(R"(model {
  lane = process "Lane"
  other = process "Other"
  ab = lane -> other "x"
}
view v {
  include *
}
style lane { shape swimlane fill "#ff0000" size 50 }
style ab { fontFamily "Courier New" }
)");
    ASSERT_TRUE(plain.diagnostics.empty()) << plain.diagnostics.front().message;
    auto v3 = dd::test::ok(resolve_view(plain.model, "v"));
    auto g3 = dd::test::ok(layout(v3, create_measure()));
    const std::string out = export_drawio(plain.model, { DrawioPage { "v", g3.nodes, g3.edges } });
    EXPECT_NE(out.find("swimlaneFillColor=#ff0000;"), std::string::npos) << out;
    EXPECT_NE(out.find("edgeStyle"), std::string::npos) << out;
    const Model back = test::as_drawn(import_drawio(out).model);
    const Relationship* line = nullptr;
    for (const auto& r : back.relationships) {
        line = &r;
    }
    ASSERT_TRUE(line && line->style) << out;
    ASSERT_TRUE(line->style->find("fontFamily")) << out;
    EXPECT_EQ(*line->style->find("fontFamily"), "Courier New");
}

TEST(Cost, StyledHtmlLabelsAreReadInLinearTime)
{
    // draw.io writes each line of a label as a <div>; with a <b> in it the label's styles are read.
    auto html = [](int n) {
        std::string h = "<b>x</b>";
        for (int i = 0; i < n; ++i) {
            h += "<div>a <span>b</span></div>";
        }
        return h;
    };
    const std::string s = html(2000), l = html(16000);
    const double small
        = test::fastest_seconds([&] { EXPECT_FALSE(io::html_line_font_styles(s, 0).empty()); });
    const double large
        = test::fastest_seconds([&] { EXPECT_FALSE(io::html_line_font_styles(l, 0).empty()); });
    // Linear is 8x; an open-element stack that grows a line at a time was 30x and more.
    EXPECT_LT(large, 14 * small + 0.002)
        << small << " s for 2000 lines, " << large << " s for 16000";
}

} // namespace drawio_import_test
