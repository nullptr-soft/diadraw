// A container's name in a fixed view whose children were placed by hand or by an import: it stays
// in the header unless a child covers it, then moves along the header row, or below the children
// (header_clear_of).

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

using namespace dd;

namespace {

/// A fixed view of a 400 by 300 container `box` named `name`, with `kids` pinned inside it;
/// `look`, an inline style as a draw.io import writes it (kStyled), draws it as a styled
/// container, and without one it is a boundary.
Model fixed(const std::string& look, const std::string& kids, const std::string& pins,
            const std::string& name = "Wide name") {
  return test::parse_clean("model {\n  box = process \"" + name + "\"" + look + " {\n" + kids +
                    "  }\n}\n\nview v {\n  include *\n  layout fixed\n  pin box at 0, 0 size 400, 300\n" + pins +
                    "}\n")
      .model;
}

/// An inline style, which only an element a draw.io import wrote (one with a drawio.id) keeps.
const std::string kStyled = " style \"rounded=1\" prop \"drawio.id\" \"box\"";

/// The middle of a text box, down.
double middle(const Box& b) { return b.y + b.height / 2; }

}  // namespace

TEST(ContainerHeader, StaysWhereNoChildCoversTheName) {
  // A badge in the corner, clear of the name (centred when styled, at the left of a boundary).
  for (const std::string& look : {kStyled, std::string()}) {
    const Model m = fixed(look, "    badge = process \"B\"\n", "  pin box.badge at 330, 5 size 60, 40\n");
    const auto name = test::text_box(test::render(m, "v"), "box", 9);
    ASSERT_TRUE(name) << look;
    EXPECT_LT(middle(*name), 26) << look;
  }
}

TEST(ContainerHeader, MovesAlongTheHeaderToAGapThatHoldsTheName) {
  const Model m = fixed(kStyled, "    a = process \"A\"\n    b = process \"B\"\n",
                        "  pin box.a at 10, 5 size 50, 200\n  pin box.b at 170, 5 size 220, 200\n");
  const auto name = test::text_box(test::render(m, "v"), "box", 9);
  ASSERT_TRUE(name);
  EXPECT_LT(middle(*name), 26);
  EXPECT_GE(name->x, 60);
  EXPECT_LE(name->x + name->width, 170);
}

TEST(ContainerHeader, MovesBelowChildrenThatLeaveNoGap) {
  // Too narrow a gap in the header row: then at the top of the room below them.
  const Model m = fixed(kStyled, "    a = process \"A\"\n", "  pin box.a at 10, 5 size 380, 200\n");
  const auto name = test::text_box(test::render(m, "v"), "box", 9);
  ASSERT_TRUE(name);
  EXPECT_GT(middle(*name), 205);
  EXPECT_LT(middle(*name), 240);
}

TEST(ContainerHeader, ABoundarysNameMovesOffAChildOverIt) {
  // A boundary's name at its top left, under a child pinned there: it moves along the header.
  const Model m = fixed("", "    a = process \"A\"\n", "  pin box.a at 5, 5 size 200, 100\n");
  const auto name = test::text_box(test::render(m, "v"), "box", 9);
  ASSERT_TRUE(name);
  EXPECT_LT(middle(*name), 26);
  EXPECT_FALSE(overlaps(*name, Box{5, 5, 200, 100})) << name->x;
}

TEST(ContainerHeader, AnUnnamedContainerHasNothingToMove) {
  for (const std::string& look : {kStyled, std::string()}) {
    const Model m = fixed(look, "    a = process \"A\"\n", "  pin box.a at 10, 5 size 380, 200\n", "");
    const auto name = test::text_box(test::render(m, "v"), "box", 1);
    // A styled container draws no label for an empty name; a boundary draws its empty name where
    // it always does, in the header.
    if (look == kStyled) {
      EXPECT_FALSE(name);
    } else {
      ASSERT_TRUE(name);
      EXPECT_LT(middle(*name), 26);
    }
  }
}

TEST(ContainerHeader, StaysWhereChildrenOnlyReachItsPadding) {
  // Children that cover only the room about the name, not the text (BPMN B.2.0, its expanded
  // sub-process's name over a task that grazes the bottom of its header): one under the header
  // row's last points, another in the slack right of the name.
  struct Case {
    std::string look;
    double left, right, below;  // where the name's text is drawn, and a y under it in the header
  };
  // Its width as measured, plus the slack for a boundary's semibold name.
  const double styled = text_width("Wide name", 13), boundary = text_width("Wide name", 11) * 1.1;
  for (const Case& c : {Case{kStyled, 200 - styled / 2, 200 + styled / 2, 22},
                        Case{std::string(), 10, 10 + boundary, 21}}) {
    const std::string kids = "    a = process \"A\"\n    b = process \"B\"\n";
    const std::string pins = "  pin box.a at 5, " + std::to_string(c.below) + " size " + std::to_string(c.right - 5) +
                             ", 100\n  pin box.b at " + std::to_string(c.right + 2) + ", 5 size 60, 100\n";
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

TEST(ContainerHeader, BarkersSupertypeShowsItsNameBesideItsSubtypes) {
  // A view drawn by hand in Barker's notation, its subtypes pinned inside their supertype over
  // where its name would go (the top left of a boundary): the name moves along the header.
  const Model m = test::parse_clean(R"(use "er@^1"

model {
  party = er.entity "PARTY"
  per = er.entity "PERSON"
  org = er.entity "ORGANISATION"
  per -[er.subtype]-> party
  org -[er.subtype]-> party
}

view v {
  include *
  layout fixed
  notation er.barker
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
  EXPECT_TRUE(within(*name, *party)) << name->x << "," << name->y;
  for (const char* sub : {"per", "org"}) {
    const Box* b = g.nodes.find(sub);
    ASSERT_TRUE(b) << sub;
    EXPECT_FALSE(overlaps(*name, *b)) << sub << " " << name->x << "," << name->y;
  }
}

TEST(Cost, ContainerHeadersClearOfTheirChildrenRenderInLinearTime) {
  // `n` styled containers in a row, each with a child over its centred name.
  auto source = [](int n) {
    std::string model = "model {\n", pins;
    for (int i = 0; i < n; ++i) {
      const std::string k = std::to_string(i), x = std::to_string(i * 420);
      model += "  box" + k + " = process \"Name " + k + "\" style \"rounded=1\" prop \"drawio.id\" \"box" + k +
               "\" {\n    kid = process \"K\"\n  }\n";
      pins += "  pin box" + k + " at " + x + ", 0 size 400, 300\n  pin box" + k + ".kid at " +
              std::to_string(i * 420 + 10) + ", 5 size 380, 200\n";
    }
    return test::parse_clean(model + "}\n\nview v {\n  include *\n  layout fixed\n" + pins + "}\n").model;
  };
  const Model small = source(50), large = source(200);
  const auto moved = test::text_box(test::render(small, "v"), "box0", 6);
  ASSERT_TRUE(moved);
  EXPECT_GT(middle(*moved), 205);  // below its child
  const double a = test::fastest_seconds([&] { EXPECT_FALSE(test::render(small, "v").empty()); });
  const double b = test::fastest_seconds([&] { EXPECT_FALSE(test::render(large, "v").empty()); });
  EXPECT_LT(b, 9 * a + 0.005) << a << " s for 50, " << b << " s for 200";
}

TEST(ContainerHeader, ADrawioSwimlaneFillsOnlyItsHeaderAndNamesItThere) {
  // A kanban column: a 1px header in the column's colour, the name above it (verticalAlign
  // bottom), and an unfilled body.
  const Model m = fixed(" shape swimlane style \"size=1;fill=#A0522D;bodyFill=none;stroke=none;verticalAlign=bottom;spacingBottom=5\" "
                        "prop \"drawio.id\" \"box\"",
                        "", "", "DOING");
  const std::string svg = test::render(m, "v");
  const std::string node = test::item_svg(svg, "dd-node", "box");
  EXPECT_TRUE(test::contains(node, "width=\"400\" height=\"1\" fill=\"#A0522D\"")) << node;
  EXPECT_TRUE(test::contains(node, "width=\"400\" height=\"299\" fill=\"none\"")) << node;
  const auto name = test::text_box(svg, "box", 5);
  ASSERT_TRUE(name);
  EXPECT_LT(name->y + name->height, 0);  // above the column
  // A body fill fills the rest.
  const Model filled = fixed(" shape swimlane style \"size=30;fill=#ff0000;bodyFill=#00ff00\" prop \"drawio.id\" \"box\"",
                             "", "", "Lane");
  const std::string lane = test::item_svg(test::render(filled, "v"), "dd-node", "box");
  EXPECT_TRUE(test::contains(lane, "height=\"30\" fill=\"#ff0000\"")) << lane;
  EXPECT_TRUE(test::contains(lane, "height=\"270\" fill=\"#00ff00\"")) << lane;
}

TEST(ContainerHeader, DrawsALabelInItsFontFamily) {
  const Model m = fixed(" style \"fontFamily=Permanent Marker;verticalAlign=top\" prop \"drawio.id\" \"box\"", "", "");
  EXPECT_TRUE(test::contains(test::item_svg(test::render(m, "v"), "dd-node", "box"),
                             "font-family=\"Permanent Marker, Helvetica, Arial, sans-serif\""));
  // Any name is escaped for the attribute, as a theme's family is.
  const Model odd = fixed(" style \"fontFamily=a<b;verticalAlign=top\" prop \"drawio.id\" \"box\"", "", "");
  EXPECT_TRUE(test::contains(test::render(odd, "v"), "font-family=\"a&lt;b, Helvetica"));
  // A native item falls back on its theme's family.
  const Model native = test::parse_clean(
      "model {\n  a = process \"A\"\n}\nstyle a { fontFamily \"Courier New\" }\nview v {\n  include *\n}\n").model;
  EXPECT_TRUE(test::contains(test::render(native, "v"), "font-family=\"Courier New, Inter")) << test::render(native, "v");
}

TEST(ContainerHeader, ASwimlaneWithoutABodyFillFillsItsBodyAsItsHeader) {
  // `size` sets the depth alone: the body still takes the fill, as on a swimlane without one.
  const Model m = fixed(" shape swimlane style \"size=40;fill=#ff0000\" prop \"drawio.id\" \"box\"", "", "", "Lane");
  const std::string node = test::item_svg(test::render(m, "v"), "dd-node", "box");
  EXPECT_TRUE(test::contains(node, "height=\"260\" fill=\"#ff0000\"")) << node;
  // A header down the left side, `size` wide, with the body to its right.
  const Model side =
      fixed(" shape swimlane style \"size=30;horizontal=0;fill=#ff0000;bodyFill=none\" prop \"drawio.id\" \"box\"", "", "",
            "Lane");
  const std::string lane = test::item_svg(test::render(side, "v"), "dd-node", "box");
  EXPECT_TRUE(test::contains(lane, "x=\"30\" y=\"0\" width=\"370\" height=\"300\" fill=\"none\"")) << lane;
  EXPECT_TRUE(test::contains(lane, "width=\"30\" height=\"300\" fill=\"#ff0000\"")) << lane;
  EXPECT_TRUE(test::contains(lane, "rotate(-90")) << lane;
}
