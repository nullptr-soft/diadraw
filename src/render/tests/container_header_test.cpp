// A container's name in a fixed view whose children were placed by hand or by an import: it stays
// in the header unless a child covers it, then moves along the header row, or below the children
// (header_clear_of). A swimlane's name sits in its header band, whether it holds anything or not.

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <utility>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace container_header_test {

using namespace dd;

namespace {

    /// A fixed view of a 400 by 300 container `box` named `name`, with `kids` pinned inside it;
    /// `look`, the keys of its tag's block in a document drawn with the drawio theme
    /// (kStyled), draws it as a styled container, and without one it is a boundary.
    Model fixed(const std::string& look, const std::string& kids, const std::string& pins,
        const std::string& name = "Wide name")
    {
        const std::string theme = look.empty() ? "" : "theme drawio\n";
        const std::string block = look.empty() ? "" : "style tag \"look\" { " + look + " }\n";
        return test::parse_clean(theme + block + "model {\n  box = process \"" + name + "\""
            + (look.empty() ? "" : " tag \"look\"") + " {\n" + kids
            + "  }\n}\n\nview v {\n  include *\n  layout fixed\n  pin box at 0, 0 size 400, 300\n"
            + pins + "}\n")
            .model;
    }

    const std::string kStyled = "rounded true";

    /// The middle of a text box, down.
    double middle(const Box& b) { return b.y + b.height / 2; }

} // namespace

TEST(ContainerHeader, StaysWhereNoChildCoversTheName)
{
    // A badge in the corner, clear of the name (centred when styled, at the left of a boundary).
    for (const std::string& look : { kStyled, std::string() }) {
        const Model m
            = fixed(look, "    badge = process \"B\"\n", "  pin box.badge at 330, 5 size 60, 40\n");
        const auto name = test::text_box(test::render(m, "v"), "box", 9);
        ASSERT_TRUE(name) << look;
        EXPECT_LT(middle(*name), 26) << look;
    }
}

TEST(ContainerHeader, MovesAlongTheHeaderToAGapThatHoldsTheName)
{
    const Model m = fixed(kStyled, "    a = process \"A\"\n    b = process \"B\"\n",
        "  pin box.a at 10, 5 size 50, 200\n  pin box.b at 170, 5 size 220, 200\n");
    const auto name = test::text_box(test::render(m, "v"), "box", 9);
    ASSERT_TRUE(name);
    EXPECT_LT(middle(*name), 26);
    EXPECT_GE(name->x, 60);
    EXPECT_LE(name->x + name->width, 170);
}

TEST(ContainerHeader, MovesBelowChildrenThatLeaveNoGap)
{
    // Too narrow a gap in the header row: then at the top of the room below them.
    const Model m
        = fixed(kStyled, "    a = process \"A\"\n", "  pin box.a at 10, 5 size 380, 200\n");
    const auto name = test::text_box(test::render(m, "v"), "box", 9);
    ASSERT_TRUE(name);
    EXPECT_GT(middle(*name), 205);
    EXPECT_LT(middle(*name), 240);
}

TEST(ContainerHeader, ABoundarysNameMovesOffAChildOverIt)
{
    // A boundary's name at its top left, under a child pinned there: it moves along the header.
    const Model m = fixed("", "    a = process \"A\"\n", "  pin box.a at 5, 5 size 200, 100\n");
    const auto name = test::text_box(test::render(m, "v"), "box", 9);
    ASSERT_TRUE(name);
    EXPECT_LT(middle(*name), 26);
    EXPECT_FALSE(name->overlaps(Box { 5, 5, 200, 100 })) << name->x;
}

TEST(ContainerHeader, AnUnnamedContainerHasNothingToMove)
{
    for (const std::string& look : { kStyled, std::string() }) {
        const Model m
            = fixed(look, "    a = process \"A\"\n", "  pin box.a at 10, 5 size 380, 200\n", "");
        const auto name = test::text_box(test::render(m, "v"), "box", 1);
        // A styled container draws no label for an empty name; a boundary draws its empty name
        // where it always does, in the header.
        if (look == kStyled) {
            EXPECT_FALSE(name);
        } else {
            ASSERT_TRUE(name);
            EXPECT_LT(middle(*name), 26);
        }
    }
}

TEST(ContainerHeader, StaysWhereChildrenOnlyReachItsPadding)
{
    // Children that cover only the room about the name, not the text (BPMN B.2.0, its expanded
    // sub-process's name over a task that grazes the bottom of its header): one under the header
    // row's last points, another in the slack right of the name.
    struct Case {
        std::string look;
        double left, right, below; // where the name's text is drawn, and a y under it in the header
    };
    // Its width as measured, in the face and size it is drawn in: a styled container's in draw.io's
    // 12px Helvetica, a boundary's in semibold Inter.
    const double styled = text_width("Wide name", 12, Face::Helvetica),
                 boundary = text_width("Wide name", 11, Face::InterSemiBold);
    for (const Case& c : { Case { kStyled, 200 - styled / 2, 200 + styled / 2, 22 },
             Case { std::string(), 10, 10 + boundary, 21 } }) {
        const std::string kids = "    a = process \"A\"\n    b = process \"B\"\n";
        const std::string pins = "  pin box.a at 5, " + std::to_string(c.below) + " size "
            + std::to_string(c.right - 5) + ", 100\n  pin box.b at " + std::to_string(c.right + 2)
            + ", 5 size 60, 100\n";
        const auto name = test::text_box(test::render(fixed(c.look, kids, pins), "v"), "box", 9);
        ASSERT_TRUE(name) << c.look;
        EXPECT_LT(middle(*name), 26) << c.look;
        // Where it was: centred, or at the left.
        if (c.look == kStyled) {
            EXPECT_NEAR(name->x + name->width / 2, 200, 1);
        } else {
            EXPECT_NEAR(name->x, c.left, 1);
        }
    }
}

TEST(ContainerHeader, BarkersSupertypeShowsItsNameBesideItsSubtypes)
{
    // A view drawn by hand in Barker's notation, its subtypes pinned inside their supertype over
    // where its name would go (the top left of a boundary): the name moves along the header.
    const Model m = test::parse_clean(R"(import "er"

model {
  party = er:entity "PARTY"
  per = er:entity "PERSON"
  org = er:entity "ORGANISATION"
  per -[er:subtype]-> party
  org -[er:subtype]-> party
}

view v {
  include *
  layout fixed
  notation er:barker
  pin party at 60, 60 size 340, 220
  pin per at 70, 70 size 100, 200
  pin org at 180, 70 size 100, 200
}
)")
                        .model;
    const std::string svg = test::render_with_libraries(m, "v");
    const Geometry g = test::layout_with_libraries(m, "v");
    const auto name = test::text_box(svg, "party", 5);
    ASSERT_TRUE(name) << svg;
    const Box* party = g.nodes.find("party");
    ASSERT_TRUE(party);
    EXPECT_TRUE(name->within(*party)) << name->x << "," << name->y;
    for (const char* sub : { "per", "org" }) {
        const Box* b = g.nodes.find(sub);
        ASSERT_TRUE(b) << sub;
        EXPECT_FALSE(name->overlaps(*b)) << sub << " " << name->x << "," << name->y;
    }
}

TEST(Cost, ContainerHeadersClearOfTheirChildrenRenderInLinearTime)
{
    // `n` styled containers in a row, each with a child over its centred name.
    auto source = [](int n) {
        std::string model = "theme drawio\nstyle process tag \"box\" { rounded true }\nmodel {\n",
                    pins;
        for (int i = 0; i < n; ++i) {
            const std::string k = std::to_string(i), x = std::to_string(i * 420);
            model += "  box" + k + " = process \"Name " + k
                + "\" tag \"box\" {\n    kid = process \"K\"\n  }\n";
            pins += "  pin box" + k + " at " + x + ", 0 size 400, 300\n  pin box" + k + ".kid at "
                + std::to_string(i * 420 + 10) + ", 5 size 380, 200\n";
        }
        return test::parse_clean(
            model + "}\n\nview v {\n  include *\n  layout fixed\n" + pins + "}\n")
            .model;
    };
    const Model small = source(50), large = source(200);
    const auto moved = test::text_box(test::render(small, "v"), "box0", 6);
    ASSERT_TRUE(moved);
    EXPECT_GT(middle(*moved), 205); // below its child
    const double a = test::fastest_seconds([&] { EXPECT_FALSE(test::render(small, "v").empty()); });
    const double b = test::fastest_seconds([&] { EXPECT_FALSE(test::render(large, "v").empty()); });
    EXPECT_LT(b, 9 * a + 0.005) << a << " s for 50, " << b << " s for 200";
}

TEST(ContainerHeader, ADrawioSwimlaneFillsOnlyItsHeaderAndNamesItThere)
{
    // A kanban column: a 1px header in the column's colour, the name above it (verticalAlign
    // bottom), and an unfilled body.
    const Model m = fixed(
        "shape swimlane size 1 fill \"#A0522D\" bodyFill none stroke none verticalAlign bottom "
        "spacingBottom 5",
        "", "", "DOING");
    const std::string svg = test::render(m, "v");
    const std::string node = test::item_svg(svg, "dd-node", "box");
    EXPECT_TRUE(test::contains(node, "width=\"400\" height=\"1\" fill=\"#A0522D\"")) << node;
    EXPECT_TRUE(test::contains(node, "width=\"400\" height=\"299\" fill=\"none\"")) << node;
    const auto name = test::text_box(svg, "box", 5);
    ASSERT_TRUE(name);
    EXPECT_LT(name->y + name->height, 0); // above the column
    // A body fill fills the rest.
    const Model filled
        = fixed("shape swimlane size 30 fill \"#ff0000\" bodyFill \"#00ff00\"", "", "", "Lane");
    const std::string lane = test::item_svg(test::render(filled, "v"), "dd-node", "box");
    EXPECT_TRUE(test::contains(lane, "height=\"30\" fill=\"#ff0000\"")) << lane;
    EXPECT_TRUE(test::contains(lane, "height=\"270\" fill=\"#00ff00\"")) << lane;
}

TEST(ContainerHeader, DrawsALabelInItsFontFamily)
{
    const Model m = fixed("fontFamily \"Permanent Marker\" verticalAlign top", "", "");
    EXPECT_TRUE(test::contains(test::item_svg(test::render(m, "v"), "dd-node", "box"),
        "font-family=\"Permanent Marker, Helvetica, Arial, sans-serif\""));
    // Any name is escaped for the attribute, as a theme's family is.
    const Model odd = fixed("fontFamily \"a<b\" verticalAlign top", "", "");
    EXPECT_TRUE(test::contains(test::render(odd, "v"), "font-family=\"a&lt;b, Helvetica"));
    // A native item falls back on its theme's family.
    const Model native = test::parse_clean("model {\n  a = process \"A\"\n}\nstyle a { fontFamily "
                                           "\"Courier New\" }\nview v {\n  include *\n}\n")
                             .model;
    EXPECT_TRUE(test::contains(test::render(native, "v"), "font-family=\"Courier New, Inter"))
        << test::render(native, "v");
}

TEST(ContainerHeader, ASwimlaneWithoutABodyFillFillsItsBodyAsItsHeader)
{
    // `size` sets the depth alone: the body still takes the fill, as on a swimlane without one.
    const Model m = fixed("shape swimlane size 40 fill \"#ff0000\"", "", "", "Lane");
    const std::string node = test::item_svg(test::render(m, "v"), "dd-node", "box");
    EXPECT_TRUE(test::contains(node, "height=\"260\" fill=\"#ff0000\"")) << node;
    // A header down the left side, `size` wide, with the body to its right.
    const Model side = fixed(
        "shape swimlane size 30 horizontal false fill \"#ff0000\" bodyFill none", "", "", "Lane");
    const std::string lane = test::item_svg(test::render(side, "v"), "dd-node", "box");
    EXPECT_TRUE(test::contains(lane, "x=\"30\" y=\"0\" width=\"370\" height=\"300\" fill=\"none\""))
        << lane;
    EXPECT_TRUE(test::contains(lane, "width=\"30\" height=\"300\" fill=\"#ff0000\"")) << lane;
    EXPECT_TRUE(test::contains(lane, "rotate(-90")) << lane;
}

TEST(ContainerHeader, AnEmptySwimlaneNamesItselfInItsHeaderAsOneThatHoldsSome)
{
    // A swimlane is named in its header band, empty or not, and whatever size the view gives it.
    const Model m = test::parse_clean(R"(kind partition = group { shape swimlane }
kind region = group { dashed true }

model {
  first = partition "First"
  second = partition "Second"
  third = partition "Third" {
    a = region "A"
    b = region "B"
    a -> b
  }
}

view default {
  include *
  size second 100, 100
}
)")
                        .model;
    const ResolvedView view = test::ok(resolve_view(m, "default"));
    const Geometry g = test::ok(layout(view, create_measure()));
    const std::string svg = render_svg(view, g, { });
    for (const char* id : { "first", "second", "third" }) {
        const Box* box = g.nodes.find(id);
        ASSERT_TRUE(box) << id;
        const auto name = test::text_box(svg, id, 6);
        ASSERT_TRUE(name) << id;
        // Inside the 26-deep header, not lower down in the body or on the line under the header.
        EXPECT_GE(name->y, box->y) << id;
        EXPECT_LE(name->y + name->height, box->y + 26) << id;
        EXPECT_NEAR(middle(*name), box->y + 13, 1) << id;
    }
}

TEST(ContainerHeader, ALabelOffACornerIsAlignedInABoxOfTheShapesSizeThere)
{
    // draw.io's component frame: the label is off the top left corner, and negative spacings bring
    // it back over the shape. Its text ends 100 right of the corner and 40 below it.
    const Model m = test::parse_clean(R"(model {
  shop = system "Shop" tag "left"
  off = system "Off" tag "right"
}
style tag "left" {
  labelPosition left
  verticalLabelPosition top
  align right
  verticalAlign bottom
  spacingRight -100
  spacingBottom -40
}
style tag "right" {
  labelPosition right
  verticalLabelPosition bottom
  align left
  verticalAlign top
}
view v {
  include *
  layout fixed
  pin shop at 0, 0 size 300, 200
  pin off at 500, 0 size 80, 40
}
)")
                        .model;
    const ResolvedView view = test::ok(resolve_view(m, "v"));
    const Geometry g = test::ok(layout(view, create_measure()));
    const std::string svg = render_svg(view, g, { });
    const Box* shop = g.nodes.find("shop");
    const Box* off = g.nodes.find("off");
    ASSERT_TRUE(shop && off);
    const auto name = test::text_box(svg, "shop", 4);
    ASSERT_TRUE(name) << svg;
    EXPECT_NEAR(name->x + name->width, shop->x + 100, 8) << svg;
    EXPECT_NEAR(name->y + name->height, shop->y + 40, 8) << svg;
    const auto beside = test::text_box(svg, "off", 3);
    ASSERT_TRUE(beside) << svg;
    EXPECT_NEAR(beside->x, off->x + off->width, 8) << svg;
    EXPECT_NEAR(beside->y, off->y + off->height, 8) << svg;
    // On the canvas, so not in the white of text on the fill.
    EXPECT_EQ(test::item_svg(svg, "dd-node", "off").find("fill=\"#ffffff\""), std::string::npos)
        << svg;
}

TEST(ContainerHeader, ANegativeSpacingLeavesALabelInItsShape)
{
    // Only a label off a corner moves by one: inside, the text would leave the fill it is read on.
    auto drawn = [](const char* spacing) {
        const Model m = test::parse_clean(
            std::string("model {\n  a = system \"A\"\n}\nstyle a {\n  align left\n  spacingLeft ")
            + spacing + "\n}\nview v {\n  include *\n}\n")
                            .model;
        const ResolvedView view = test::ok(resolve_view(m, "v"));
        return render_svg(view, test::ok(layout(view, create_measure())), { });
    };
    EXPECT_EQ(drawn("-120"), drawn("0"));
}

TEST(ContainerHeader, ASideTakesANameFromUnderItsKindsShapeNotToTheCorner)
{
    // The uml library puts an accept time event's name below it, as a declared kind may:
    // `labelPosition` alone still means beside it, level with its middle. With both keys said the
    // name is off the corner, though one says what the kind does.
    for (const char* kind : { "uml:accepttime", "clock" }) {
        for (const bool both : { false, true }) {
            const Model m = test::parse_clean(std::string(R"(import "uml"
kind clock = system { verticalLabelPosition bottom }
model {
  t = )") + kind + R"( "Every hour" tag "right"
}
style tag "right" {
  labelPosition right
  verticalAlign )"
                + (both ? "top\n  verticalLabelPosition bottom" : "middle") + R"(
}
view v {
  include *
}
)")
                                .model;
            const Geometry g = test::layout_with_libraries(m, "v");
            const auto name = test::text_box(test::render_with_libraries(m, "v"), "t", 10);
            const Box* box = g.nodes.find("t");
            ASSERT_TRUE(name && box);
            if (both) {
                EXPECT_GE(name->y, box->y + box->height) << kind;
            } else {
                EXPECT_GE(name->x, box->x + box->width) << kind;
                EXPECT_NEAR(middle(*name), box->y + box->height / 2, 2) << kind;
            }
        }
    }
}

TEST(ContainerHeader, ASideInAThemeOrAKindCountsAsInAStyleBlock)
{
    struct Case {
        const char* before; // the model's kind and theme
        const char* kind;
        bool corner;
    };
    for (const Case& c : {
             Case { "theme x\ntheme x { style tag \"r\" { labelPosition right\n"
                    "verticalLabelPosition bottom } }",
                 "uml:accepttime", true },
             Case { "theme x\ntheme x { style tag \"r\" { labelPosition right } }",
                 "uml:accepttime", false },
             Case { "theme x\ntheme x { style uml:accepttime { labelPosition right } }",
                 "uml:accepttime", false },
             Case { "theme x\ntheme x { style uml:accepttime { labelPosition right\n"
                    "verticalLabelPosition bottom } }",
                 "uml:accepttime", true },
             Case { "kind clock = uml:accepttime { labelPosition right }", "clock", false },
             Case { "kind below = system { verticalLabelPosition bottom }\n"
                    "kind clock = below { labelPosition right }",
                 "clock", false },
             Case { "kind clock = system { labelPosition right\nverticalLabelPosition bottom }",
                 "clock", true },
         }) {
        const Model m
            = test::parse_clean(std::string("import \"uml\"\n") + c.before + "\nmodel {\n  t = "
                + c.kind + " \"Every hour\" tag \"r\"\n}\nview v {\n  include *\n}\n")
                  .model;
        const Geometry g = test::layout_with_libraries(m, "v");
        const auto name = test::text_box(test::render_with_libraries(m, "v"), "t", 10);
        const Box* box = g.nodes.find("t");
        ASSERT_TRUE(name && box) << c.before;
        const double below = box->y + box->height;
        EXPECT_EQ(middle(*name) > below, c.corner) << c.before;
    }
}

TEST(ContainerHeader, AnEmptySwimlaneIsCentredAcrossItsHeaderAndDescribedInItsBody)
{
    const Model m = test::parse_clean(R"(kind partition = group { shape swimlane }
model {
  lane = partition "Lane" description "Nothing here yet"
}
view v {
  include *
}
)")
                        .model;
    const ResolvedView view = test::ok(resolve_view(m, "v"));
    const Geometry g = test::ok(layout(view, create_measure()));
    const std::string svg = render_svg(view, g, { });
    const Box* box = g.nodes.find("lane");
    ASSERT_TRUE(box);
    const auto name = test::text_box(svg, "lane", 4);
    ASSERT_TRUE(name);
    EXPECT_NEAR(name->x + name->width / 2, box->x + box->width / 2, 1);
    EXPECT_LE(name->y + name->height, box->y + 26);
    // The description is drawn, under the header.
    const std::string node = test::item_svg(svg, "dd-node", "lane");
    const auto at = node.find("Nothing here yet");
    ASSERT_NE(at, std::string::npos) << node;
    const auto y = node.rfind(" y=\"", at);
    ASSERT_NE(y, std::string::npos);
    EXPECT_GT(std::stod(node.substr(y + 4)), box->y + 26) << node;
}

TEST(ContainerHeader, AnEmptyPoolTurnsItsNameUpItsSideWithinItsBox)
{
    // A BPMN pool's header runs down its left side: an empty one (a black-box participant) is made
    // tall enough for its name turned up there.
    const Model m = test::parse_clean(R"(import "bpmn" as bpmn
model {
  customer = bpmn:pool "Customer Service Department"
}
view v {
  include *
}
)")
                        .model;
    const std::string svg = test::render_with_libraries(m, "v");
    const Geometry g = test::layout_with_libraries(m, "v");
    const Box* box = g.nodes.find("customer");
    ASSERT_TRUE(box);
    const std::string node = test::item_svg(svg, "dd-node", "customer");
    EXPECT_TRUE(test::contains(node, "rotate(-90")) << node;
    EXPECT_GE(box->height, text_width("Customer Service Department", 13));
    const auto name = test::text_box(svg, "customer", 1);
    ASSERT_TRUE(name);
    // Turned, the name runs down the middle of the left band.
    EXPECT_NEAR(middle(*name), box->y + box->height / 2, 1);
    EXPECT_LT(name->x + name->width / 2, box->x + 30);
}

TEST(ContainerHeader, AnEmptyPoolDescribesItselfRightOfItsHeaderWithinItsBox)
{
    std::string words;
    for (int i = 0; i < 75; ++i) {
        words += "lorem ip ";
    }
    const Model m
        = test::parse_clean("import \"bpmn\" as bpmn\nmodel {\n  p = bpmn:pool \"A\" description \""
            + words + "\"\n}\nview v {\n  include *\n}\n")
              .model;
    const std::string svg = test::render_with_libraries(m, "v");
    const Geometry g = test::layout_with_libraries(m, "v");
    const Box* box = g.nodes.find("p");
    ASSERT_TRUE(box);
    // The pool's group, to the next node's (item_svg stops at the turned name's group).
    const auto start = svg.find("<g class=\"dd-node\" data-id=\"p\"");
    ASSERT_NE(start, std::string::npos);
    const std::string node = svg.substr(start, svg.find("class=\"dd-", start + 10) - start);
    // Every line of the description: right of the 30-wide header, and inside the box.
    std::size_t lines = 0;
    for (auto at = node.find("lorem"); at != std::string::npos; at = node.find("lorem", at + 1)) {
        const auto open = node.rfind("<text", at);
        ASSERT_NE(open, std::string::npos);
        const std::string tag = node.substr(open, at - open);
        const auto x = tag.find(" x=\""), y = tag.find(" y=\"");
        ASSERT_NE(x, std::string::npos);
        ASSERT_NE(y, std::string::npos);
        EXPECT_GT(std::stod(tag.substr(x + 4)), box->x + 30) << tag;
        EXPECT_LT(std::stod(tag.substr(y + 4)), box->y + box->height) << tag;
        at = node.find("</text>", at);
        if (at == std::string::npos) {
            break;
        }
        ++lines;
    }
    EXPECT_GT(lines, 3u) << node;
}

TEST(ContainerHeader, AShortLaneTurnedByAStyleBlockNamesItselfAtTheTop)
{
    // Measure cannot see a style block's horizontal=0, so the box stays a leaf's: too short for the
    // name turned up its side, which goes in a header at the top instead.
    const Model m = test::parse_clean(R"(kind partition = group { shape swimlane }
model {
  lane = partition "A rather long lane name"
}
style lane { horizontal false }
view v {
  include *
}
)")
                        .model;
    const ResolvedView view = test::ok(resolve_view(m, "v"));
    const Geometry g = test::ok(layout(view, create_measure()));
    const std::string svg = render_svg(view, g, { });
    const Box* box = g.nodes.find("lane");
    ASSERT_TRUE(box);
    const std::string node = test::item_svg(svg, "dd-node", "lane");
    EXPECT_FALSE(test::contains(node, "rotate(-90")) << node;
    const auto name = test::text_box(svg, "lane", 4);
    ASSERT_TRUE(name);
    EXPECT_LE(name->y + name->height, box->y + 26) << node;
    // Given room, the same lane turns its name up its side.
    const Model tall = test::parse_clean(R"(kind partition = group { shape swimlane }
model {
  lane = partition "A rather long lane name"
}
style lane { horizontal false }
view v {
  include *
  size lane 120, 300
}
)")
                           .model;
    EXPECT_TRUE(
        test::contains(test::item_svg(test::render(tall, "v"), "dd-node", "lane"), "rotate(-90"));
}

TEST(ContainerHeader, AnOctagonOrFolderKindKeepsItsOutlineRoundItsChildren)
{
    // A CMMN case plan model is a folder with its name in the tab, a stage an octagon whose corners
    // its `size` cuts.
    const Model cmmn = test::parse_clean(R"(import "cmmn"

model {
  plan = cmmn:caseplan "Claim" {
    stage = cmmn:stage "Investigate" {
      task = cmmn:task "Score"
    }
  }
}

view v {
  include *
  layout fixed
  pin plan at 0, 0 size 640, 400
  pin plan.stage at 40, 60 size 360, 240
  pin plan.stage.task at 60, 60 size 100, 80
}
)")
                           .model;
    const std::string svg = test::render_with_libraries(cmmn, "v");
    const std::string stage = test::item_svg(svg, "dd-node", "plan.stage");
    EXPECT_TRUE(test::contains(stage, "<polygon points=\"52,60 388,60 400,72")) << stage;
    EXPECT_FALSE(test::contains(stage, "stroke-dasharray")) << stage;
    const std::string plan = test::item_svg(svg, "dd-node", "plan");
    EXPECT_FALSE(test::contains(plan, "stroke-dasharray")) << plan;
    // The name is in the 160 by 26 tab at the top left.
    const auto name = test::text_box(svg, "plan", 5);
    ASSERT_TRUE(name);
    EXPECT_TRUE(name->within(Box { 0, 0, 160, 26 })) << name->x << "," << name->y;
    // A document's own octagon kind keeps its outline too; a style block's shape draws the
    // boundary, on a library kind's element or a built-in kind's (PlantUML's `folder` imports so).
    const Model own = test::parse_clean(R"(import "c4"

kind phase = process { shape octagon }

model {
  p = phase "Phase" {
    a = process "A"
  }
  env = c4:environment "Live" {
    b = process "B"
  }
  docs = system "Docs" {
    c = process "C"
  }
  q = phase "Q" {
    d = process "D"
  }
}

style env { shape octagon }
style docs { shape folder }
style q { shape octagon }

view v {
  include *
  layout fixed
  pin p at 0, 0 size 300, 200
  pin p.a at 50, 60 size 100, 60
  pin env at 400, 0 size 300, 200
  pin env.b at 50, 60 size 100, 60
  pin docs at 800, 0 size 300, 200
  pin docs.c at 50, 60 size 100, 60
  pin q at 0, 300 size 300, 200
  pin q.d at 50, 60 size 100, 60
}
)")
                          .model;
    const std::string drawn = test::render_with_libraries(own, "v");
    EXPECT_TRUE(test::contains(test::item_svg(drawn, "dd-node", "p"), "<polygon")) << drawn;
    EXPECT_TRUE(test::contains(test::item_svg(drawn, "dd-node", "env"), "stroke-dasharray"))
        << drawn;
    EXPECT_TRUE(test::contains(test::item_svg(drawn, "dd-node", "docs"), "stroke-dasharray"))
        << drawn;
    // A style block that restates the kind's own shape keeps the outline.
    EXPECT_TRUE(test::contains(test::item_svg(drawn, "dd-node", "q"), "<polygon")) << drawn;
}

} // namespace container_header_test
