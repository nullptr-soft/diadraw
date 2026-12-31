// Imported notes and free text are the view's notes and texts: which cells become one, and that
// what is written reads back.

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/io/plantuml.hpp"
#include "diadraw/model/views.hpp"
#include "drawio_test_helpers.hpp"
#include "helpers.hpp"
#include "import_report_helpers.hpp"

namespace dd::io::imported_notes_test {

using test::contains;
using test::import_report::dropped;
using test::import_report::printed;

namespace {

    std::string page(std::string_view cells)
    {
        return R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>)"
            + std::string(cells) + "</root></mxGraphModel></diagram></mxfile>";
    }

    std::string vertex(std::string_view id, std::string_view value, std::string_view style,
        std::string_view extra = "", int y = 0)
    {
        return "<mxCell id=\"" + std::string(id) + "\" value=\"" + std::string(value)
            + "\" vertex=\"1\" parent=\"1\" style=\"" + std::string(style) + "\" "
            + std::string(extra) + "><mxGeometry x=\"10\" y=\"" + std::to_string(y)
            + "\" width=\"120\" height=\"40\" as=\"geometry\"/></mxCell>";
    }

} // namespace

// A note and a free text with words, on the page and joined to nothing, are the view's, where
// draw.io drew them. fontStyle's bold and italic bits are `bold` and `italic`, the rest stays a
// fontStyle; a text leaves out draw.io's no fill and no line, which a text draws anyway.
TEST(ImportedNotes, DrawioNotesAndTextsAreTheViewsWithTheirLook)
{
    ImportResult r = import_drawio(page(vertex("a", "Box", "rounded=0;", "", 200)
        + vertex("n", "Remember", "shape=note;fillColor=#fff2cc;fontStyle=7;")
        + vertex("t", "Title", "text;html=1;strokeColor=none;fillColor=none;rounded=0;", "", 100)));
    EXPECT_FALSE(r.model.elements.find("Remember"));
    EXPECT_FALSE(r.model.elements.find("Title"));
    const auto& notes = r.model.views.begin()->decorations;
    ASSERT_EQ(notes.size(), 2u);
    const Decoration& note = notes[0];
    EXPECT_EQ(note.kind, DecorationKind::Note);
    EXPECT_EQ(note.at, (std::optional<Point>(Point { 0, 0 })));
    ASSERT_TRUE(note.style);
    EXPECT_EQ(*note.style->find("fill"), "#fff2cc");
    EXPECT_EQ(*note.style->find("bold"), "1");
    EXPECT_EQ(*note.style->find("italic"), "1");
    EXPECT_EQ(*note.style->find("fontStyle"), "4");
    EXPECT_EQ(notes[1].kind, DecorationKind::Text);
    EXPECT_FALSE(notes[1].style);
    const std::string text = printed(r);
    EXPECT_TRUE(contains(text, "note \"Remember\" at 0, 0 size 120, 40 {")) << text;
    EXPECT_TRUE(contains(text, "text \"Title\" at 0, 100 size 120, 40\n")) << text;
}

// draw.io keeps shapes with no width or height; the text takes no such size, so theirs is their
// own.
TEST(ImportedNotes, ADrawioNoteOfNoSizeIsAsLargeAsItsText)
{
    std::string shape = vertex("n", "Remember", "shape=note;");
    shape.replace(shape.find("width=\"120\""), 11, "width=\"0\"");
    ImportResult r = import_drawio(page(vertex("a", "Box", "rounded=0;", "", 200) + shape));
    const auto& notes = r.model.views.begin()->decorations;
    ASSERT_EQ(notes.size(), 1u);
    EXPECT_FALSE(notes[0].width || notes[0].height);
    const std::string text = printed(r);
    EXPECT_TRUE(contains(text, "note \"Remember\" at 0, 0\n")) << text;
    EXPECT_TRUE(dsl::parse(text).diagnostics.empty()) << text;
}

// A decoration would lose each of these, so they stay elements with the note's shape: a cell a
// line ends at, one holding another, one without words, one with draw.io data, one with styled
// words within a line.
TEST(ImportedNotes, DrawioNotesADecorationWouldLosePartOfStayElements)
{
    ImportResult r = import_drawio(page(vertex("a", "Box", "rounded=0;", "", 300)
        + vertex("lined", "Lined", "shape=note;", "", 0)
        + "<mxCell id=\"e\" edge=\"1\" parent=\"1\" source=\"lined\" target=\"a\" "
          "style=\"endArrow=none;dashed=1;\"><mxGeometry relative=\"1\" as=\"geometry\"/></mxCell>"
        + vertex("empty", "", "shape=note;", "", 60)
        + vertex("runs", "a &lt;b&gt;bold&lt;/b&gt; word", "text;html=1;", "", 120)
        + "<object id=\"data\" label=\"Data\" owner=\"me\"><mxCell vertex=\"1\" parent=\"1\" "
          "style=\"shape=note;\"><mxGeometry x=\"10\" y=\"180\" width=\"120\" height=\"40\" "
          "as=\"geometry\"/></mxCell></object>"
        + vertex("holder", "Holder", "shape=note;container=1;", "", 400)
        + "<mxCell id=\"in\" value=\"Inside\" vertex=\"1\" parent=\"holder\" style=\"rounded=0;\">"
          "<mxGeometry x=\"5\" y=\"5\" width=\"40\" height=\"20\" as=\"geometry\"/></mxCell>"));
    EXPECT_TRUE(r.model.views.begin()->decorations.empty()) << printed(r);
    for (const char* id : { "Lined", "note1", "a_bold_word", "Data", "Holder" }) {
        const Element* e = r.model.elements.find(id);
        ASSERT_TRUE(e) << id << "\n" << printed(r);
        EXPECT_EQ(e->kind, "process") << id;
    }
    EXPECT_EQ(r.model.relationships.size(), 1u);
}

// A hidden note stays hidden: it is no decoration, and the view leaves it out.
TEST(ImportedNotes, ADrawioHiddenNoteIsNotDrawn)
{
    ImportResult r = import_drawio(page(vertex("a", "Box", "rounded=0;", "", 200)
        + vertex("n", "Secret", "shape=note;", "visible=\"0\"")));
    const View& view = *r.model.views.begin();
    EXPECT_TRUE(view.decorations.empty());
    const std::string text = printed(r);
    EXPECT_FALSE(contains(text, "note \"Secret\"")) << text;
}

// A page of only notes and texts shows them and none of the other pages' elements.
TEST(ImportedNotes, ADrawioPageOfOnlyNotesShowsNoElements)
{
    const std::string xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>)"
        + vertex("a", "Alpha", "rounded=0;") + R"(</root></mxGraphModel></diagram>
  <diagram name="Notes"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>)"
        + vertex("n", "Only a note", "shape=note;") + "</root></mxGraphModel></diagram></mxfile>";
    ImportResult r = import_drawio(xml);
    const View* notes = r.model.views.find("Notes");
    ASSERT_TRUE(notes) << printed(r);
    EXPECT_EQ(notes->decorations.size(), 1u);
    EXPECT_EQ(notes->exclude, (std::vector<Selector> { "*" }));
    const std::string text = printed(r);
    EXPECT_TRUE(contains(text, "exclude *")) << text;
    auto view = test::ok(resolve_view(r.model, "Notes"));
    EXPECT_TRUE(test::element_ids(view).empty());
}

// A callout is the view's note, a bracket its text. A text's centred words and no fill or line,
// draw.io's defaults, are a text's own, so they are not written; another alignment is.
TEST(ImportedNotes, DrawioCalloutsBracketsAndTextAlignment)
{
    ImportResult r = import_drawio(page(vertex("a", "Box", "rounded=0;", "", 300)
        + vertex("c", "Callout", "shape=callout;", "", 0)
        + vertex("k", "Bracket", "shape=curlyBracket;", "", 60)
        + vertex("t1", "Centred", "text;align=center;verticalAlign=middle;fillColor=none;", "", 120)
        + vertex("t2", "Left", "text;align=left;verticalAlign=top;", "", 180)));
    const auto& notes = r.model.views.begin()->decorations;
    ASSERT_EQ(notes.size(), 4u) << printed(r);
    EXPECT_EQ(notes[0].kind, DecorationKind::Note);
    EXPECT_EQ(notes[1].kind, DecorationKind::Text);
    EXPECT_EQ(notes[1].text, std::optional<std::string>("Bracket"));
    EXPECT_EQ(notes[2].kind, DecorationKind::Text);
    EXPECT_FALSE(notes[2].style);
    EXPECT_EQ(notes[3].kind, DecorationKind::Text);
    ASSERT_TRUE(notes[3].style);
    EXPECT_EQ(*notes[3].style->find("align"), "left");
    EXPECT_EQ(*notes[3].style->find("verticalAlign"), "top");
}

// A label whose lines are styled differently, or that holds a colour or a link, keeps it as an
// element; line breaks and plain blocks are a note's lines.
TEST(ImportedNotes, DrawioLabelsWithMarkupStayElements)
{
    ImportResult r = import_drawio(page(vertex("a", "Box", "rounded=0;", "", 300)
        + vertex("lines", "&lt;b&gt;Title&lt;/b&gt;&lt;br&gt;body", "shape=note;html=1;", "", 0)
        + vertex("red", "a &lt;font color=&quot;#ff0000&quot;&gt;red&lt;/font&gt; word",
            "shape=callout;html=1;", "", 60)
        + vertex("link", "see &lt;a href=&quot;https://x.org&quot;&gt;docs&lt;/a&gt;",
            "text;html=1;", "", 120)
        + vertex(
            "plain", "one&lt;br&gt;two&lt;div&gt;three&lt;/div&gt;", "shape=note;html=1;", "", 180)
        + vertex("styled", "&lt;b style=&quot;color:#f00&quot;&gt;red&lt;/b&gt;",
            "shape=note;html=1;", "", 240)
        + vertex("bold", "&lt;strong&gt;All bold&lt;/strong&gt;", "shape=note;html=1;", "", 300)));
    const auto& notes = r.model.views.begin()->decorations;
    ASSERT_EQ(notes.size(), 2u) << printed(r);
    EXPECT_EQ(notes[0].text, std::optional<std::string>("one\ntwo\nthree"));
    // Bold words that are the whole label are a bold note.
    EXPECT_EQ(notes[1].text, std::optional<std::string>("All bold"));
    ASSERT_TRUE(notes[1].style) << printed(r);
    EXPECT_EQ(*notes[1].style->find("bold"), "1");
    for (const char* id : { "lines", "red", "link", "styled" }) {
        EXPECT_NE(test::drawio_pages::cell(r.model, id), nullptr) << id << "\n" << printed(r);
    }
}

// A note on one of several layers stays an element, which keeps its layer for the way back.
TEST(ImportedNotes, ADrawioNoteOnALayerOfSeveralStaysAnElement)
{
    ImportResult r = import_drawio(page(R"(<mxCell id="L2" value="Extra" parent="0"/>)"
        + vertex("a", "Box", "rounded=0;", "", 200)
        + R"(<mxCell id="n" value="Layered" vertex="1" parent="L2" style="shape=note;"><mxGeometry x="10" y="0" width="120" height="40" as="geometry"/></mxCell>)"));
    const Element* note = test::drawio_pages::cell(r.model, "n");
    ASSERT_NE(note, nullptr) << printed(r);
    const std::string* layer = note->properties.find("drawio.layer");
    ASSERT_NE(layer, nullptr);
    EXPECT_EQ(*layer, "Extra");
    EXPECT_TRUE(r.model.views.begin()->decorations.empty());
}

// An activity's note sits beside the step before it, on the side it names; a floating one does
// not.
TEST(ImportedNotes, PlantUmlActivityNotesSitBesideTheirStep)
{
    ImportResult r = import_plantuml(R"(@startuml
start
:Pay;
note left : by card
:Ship;
floating note right : on its own
stop
@enduml)");
    const auto& notes = r.model.views.begin()->decorations;
    ASSERT_EQ(notes.size(), 2u) << printed(r);
    EXPECT_EQ(notes[0].text, std::optional<std::string>("by card"));
    EXPECT_EQ(notes[0].placement, Placement::LeftOf);
    ASSERT_TRUE(notes[0].reference);
    EXPECT_EQ(r.model.elements.find(*notes[0].reference)->name, "Pay");
    EXPECT_FALSE(notes[1].reference);
    printed(r);
}

// `top` and `over` are above. A link's label to a note is reported, as the note keeps none; a
// second link from a note to the same element is no second element. A `label` is a plain element.
TEST(ImportedNotes, PlantUmlNotesSidesLinksAndLabels)
{
    ImportResult r = import_plantuml(R"(@startuml
class A
note top of A : above
note "free" as N1
N1 .. A : explains
N1 .. A
label "Caption" as L1
@enduml)");
    const auto& notes = r.model.views.begin()->decorations;
    ASSERT_EQ(notes.size(), 2u);
    EXPECT_EQ(notes[0].placement, Placement::Above);
    EXPECT_EQ(notes[1].reference, std::optional<std::string>("A"));
    EXPECT_TRUE(dropped(r, "label of a link to a note"));
    EXPECT_FALSE(dropped(r, "more than one element"));
    const Element* label = r.model.elements.find("L1");
    ASSERT_TRUE(label);
    EXPECT_EQ(label->kind, "process");
    printed(r);
}

} // namespace dd::io::imported_notes_test
