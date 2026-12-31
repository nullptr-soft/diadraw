// A line that ends on a line, and an element `on` a line (a UML association class): how they
// lower, print, patch, draw, travel through JSON and draw.io, and what removing or renaming the
// line they name does.

#include <gtest/gtest.h>

#include <algorithm>

#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/io/builder.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/layout/json.hpp"
#include "diadraw/lsp/features.hpp"
#include "diadraw/model/history.hpp"
#include "diadraw/model/json.hpp"
#include "helpers.hpp"

namespace lines_on_lines_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    const char* const kSource = R"dd(import "uml"

model {
  student = uml:class "Student"
  course = uml:class "Course"
  enrol = student -[uml:associates]-> course "enrols in"
  enrolment = uml:class "Enrolment" on enrol
  rule = process "Closes at week 3"
  rule -> enrol
}

view main {
  include *
}
)dd";

    using test::errors;
    using test::warnings;

    std::string first_error(const std::string& source)
    {
        auto e = errors(parse(source));
        return e.empty() ? std::string() : e[0];
    }

    const Relationship* line_from(const Model& m, std::string_view element)
    {
        for (const auto& r : m.relationships) {
            if (r.source.element == element) {
                return &r;
            }
        }
        return nullptr;
    }

} // namespace

TEST(LinesOnLines, LowerIntoTheModel)
{
    ParseResult r = parse(kSource);
    ASSERT_TRUE(errors(r).empty()) << errors(r)[0];
    EXPECT_TRUE(warnings(r).empty()) << warnings(r)[0];
    const Element& enrolment = *r.model.elements.find("enrolment");
    EXPECT_FALSE(enrolment.on);
    EXPECT_EQ(enrolment.on_relationship, std::optional<std::string>("enrol"));
    const Relationship* note = line_from(r.model, "rule");
    ASSERT_TRUE(note);
    EXPECT_EQ(note->target.relationship, std::optional<std::string>("enrol"));
    EXPECT_TRUE(note->target.element.empty());
}

TEST(LinesOnLines, NameALineDeclaredLater)
{
    ParseResult r
        = parse("model {\n  a = class\n  b = class\n  n = process\n  n -> l\n  c = class on "
                "l\n  l = a -> b\n}\n");
    ASSERT_TRUE(errors(r).empty()) << errors(r)[0];
    EXPECT_EQ(r.model.elements.find("c")->on_relationship, std::optional<std::string>("l"));
    ASSERT_TRUE(line_from(r.model, "n"));
    EXPECT_EQ(line_from(r.model, "n")->target.relationship, std::optional<std::string>("l"));
    // The lines keep the order they are written in.
    EXPECT_EQ(r.model.relationships.begin()->source.element, "n");
    std::string printed = print(r.model);
    EXPECT_EQ(print(parse(printed).model), printed);
}

TEST(LinesOnLines, AnElementsNameWinsOverALines)
{
    ParseResult r
        = parse("model {\n  a = class\n  b = class\n  l = a -> b\n  n = process\n  n -> a\n}\n");
    ASSERT_TRUE(errors(r).empty()) << errors(r)[0];
    EXPECT_EQ(line_from(r.model, "n")->target.element, "a");
}

TEST(LinesOnLines, ALineCannotEndOnItselfOrOnALineThatEndsOnIt)
{
    EXPECT_TRUE(test::contains(
        first_error("model {\n  a = class\n  l = a -> l\n}\n"), "cannot end on itself"))
        << first_error("model {\n  a = class\n  l = a -> l\n}\n");
    const std::string ring = "model {\n  a = class\n  l = a -> m\n  m = a -> l\n}\n";
    EXPECT_TRUE(test::contains(first_error(ring), "cannot end on itself")) << first_error(ring);
}

TEST(LinesOnLines, AnUnknownNameIsStillAnError)
{
    EXPECT_FALSE(
        first_error("model {\n  a = class\n  c = class on nothing\n  a -> nowhere\n}\n").empty());
}

TEST(LinesOnLines, PrintAndReadBack)
{
    Model model = parse(kSource).model;
    const std::string printed = print(model);
    EXPECT_TRUE(test::contains(printed, "enrolment = uml:class \"Enrolment\" on enrol")) << printed;
    EXPECT_TRUE(test::contains(printed, "rule -> enrol")) << printed;
    ParseResult again = parse(printed);
    ASSERT_TRUE(errors(again).empty()) << printed;
    EXPECT_EQ(print(again.model), printed);
}

TEST(LinesOnLines, TravelThroughJson)
{
    Model model = parse(kSource).model;
    Json j = to_json(*model.elements.find("enrolment"));
    ASSERT_TRUE(j.get("onRelationship"));
    EXPECT_EQ(test::ok(element_from_json(j)), *model.elements.find("enrolment"));
    const Relationship& note = *line_from(model, "rule");
    EXPECT_EQ(test::ok(relationship_from_json(to_json(note))), note);
}

TEST(LinesOnLines, OperationsRefuseABadEnd)
{
    Model model = parse(kSource).model;
    Relationship bad = *line_from(model, "rule");
    bad.id = "bad";
    bad.target.relationship = "missing";
    EXPECT_TRUE(test::contains(test::apply_error(model, op::AddRelationship { bad }), "not found"));
    Relationship self = *model.relationships.find("enrol");
    self.target = Endpoint { "", "enrol" };
    const std::string why = test::apply_error(
        model, op::ReconnectRelationship { self.id, self.source, self.target, { } });
    EXPECT_TRUE(test::contains(why, "cannot end on itself")) << why;
    Element both = *model.elements.find("enrolment");
    both.on = "student";
    EXPECT_FALSE(test::apply_error(model, op::UpdateElement { both }).empty());
}

TEST(LinesOnLines, RemovingALineRemovesTheLinesOnItAndUndoRestoresThem)
{
    Model model = parse(kSource).model;
    History log(model);
    ASSERT_TRUE(log.apply(op::RemoveRelationship { "enrol" }).ok());
    EXPECT_FALSE(log.model().relationships.contains("enrol"));
    EXPECT_FALSE(line_from(log.model(), "rule"));
    EXPECT_FALSE(log.model().elements.find("enrolment")->on_relationship);
    log.undo();
    EXPECT_EQ(log.model(), model);
}

TEST(LinesOnLines, RemovingAnEndsElementRemovesTheLinesOnItsLines)
{
    Model model = parse(kSource).model;
    History log(model);
    ASSERT_TRUE(log.apply(op::RemoveElement { "student" }).ok());
    EXPECT_TRUE(log.model().relationships.empty());
    EXPECT_FALSE(log.model().elements.find("enrolment")->on_relationship);
    log.undo();
    EXPECT_EQ(log.model(), model);
}

TEST(LinesOnLines, RemovingTheNoteKeepsTheLineItPointedAt)
{
    Model model = parse(kSource).model;
    Model after = test::apply_ok(model, op::RemoveElement { "rule" });
    EXPECT_TRUE(after.relationships.contains("enrol"));
    EXPECT_EQ(after.relationships.size(), 1u);
}

TEST(LinesOnLines, RenamingALineRewritesWhatNamesIt)
{
    Model model = parse(kSource).model;
    Model after = test::apply_ok(model, op::RenameRelationships { { { "enrol", "takes" } } });
    EXPECT_EQ(
        after.elements.find("enrolment")->on_relationship, std::optional<std::string>("takes"));
    EXPECT_EQ(line_from(after, "rule")->target.relationship, std::optional<std::string>("takes"));
}

TEST(LinesOnLines, PatchingTheTextFollows)
{
    ParseResult parsed = parse(kSource);
    auto removed = test::ok(update_source(kSource, op::RemoveRelationship { "enrol" }, &parsed));
    EXPECT_FALSE(test::contains(removed.source, "enrol =")) << removed.source;
    EXPECT_FALSE(test::contains(removed.source, "rule -> enrol")) << removed.source;
    EXPECT_FALSE(test::contains(removed.source, "on enrol")) << removed.source;
    EXPECT_TRUE(errors(parse(removed.source)).empty()) << removed.source;
    auto renamed = test::ok(
        update_source(kSource, op::RenameRelationships { { { "enrol", "takes" } } }, &parsed));
    EXPECT_TRUE(test::contains(renamed.source, "takes = student")) << renamed.source;
    EXPECT_TRUE(test::contains(renamed.source, "on takes")) << renamed.source;
    EXPECT_TRUE(test::contains(renamed.source, "rule -> takes")) << renamed.source;
    EXPECT_TRUE(errors(parse(renamed.source)).empty()) << renamed.source;
}

TEST(LinesOnLines, AnEndMovedOntoALineIsWrittenByItsNameWhereverTheLineIsDeclared)
{
    const std::string source = R"(model {
  a = container
  // before the line it goes to
  late = a -> b
  b = container {
    c = process
    c -> a "asks"  // in a block
  }
  enrol = a -> b
}
)";
    ParseResult parsed = parse(source);
    ASSERT_TRUE(errors(parsed).empty());
    auto to_enrol = [&](const std::string& id, std::map<std::string, std::string> renames) {
        const Relationship& r = *parsed.model.relationships.find(id);
        return op::ReconnectRelationship { id, r.source, Endpoint { { }, "enrol" },
            std::move(renames) };
    };
    auto late = test::ok(update_source(source, to_enrol("late", { }), &parsed));
    EXPECT_TRUE(late.minimal);
    EXPECT_TRUE(test::contains(late.source, "\n  late = a -> enrol\n")) << late.source;
    auto inner = test::ok(
        update_source(source, to_enrol("b.c->a", { { "b.c->a", "b.c->enrol" } }), &parsed));
    EXPECT_TRUE(inner.minimal);
    EXPECT_TRUE(test::contains(inner.source, "\n    c -> enrol \"asks\"  // in a block\n"))
        << inner.source;
    // Where an element takes the line's name, the line is written again where it can say it.
    std::string hidden = source;
    hidden.replace(hidden.find("    c = process\n"), 16, "    c = process\n    enrol = process\n");
    parsed = parse(hidden);
    ASSERT_TRUE(errors(parsed).empty());
    auto printed = test::ok(
        update_source(hidden, to_enrol("b.c->a", { { "b.c->a", "b.c->enrol" } }), &parsed));
    EXPECT_FALSE(printed.minimal);
    const Model after = parse(printed.source).model;
    const Relationship* moved = after.relationships.find("b.c->enrol");
    ASSERT_NE(moved, nullptr) << printed.source;
    EXPECT_EQ(moved->target.relationship, std::optional<std::string>("enrol"));
}

TEST(LinesOnLines, AViewShowsThemWithTheLineTheyName)
{
    Model model
        = parse(kSource + std::string("view only {\n  include student course rule\n}\n")).model;
    auto all = test::ok(resolve_view(model, "main"));
    EXPECT_EQ(all.relationships.size(), 2u);
    // Without the class, the line between them is shown and the note's line with it.
    auto some = test::ok(resolve_view(model, "only"));
    EXPECT_EQ(some.relationships.size(), 2u);
}

TEST(LinesOnLines, DrawToTheMiddleOfTheLine)
{
    Model model = parse(kSource).model;
    Geometry g = test::layout_with_libraries(model, "main");
    const EdgeRoute* enrol = g.edges.find("enrol");
    const EdgeRoute* note = g.edges.find(line_from(model, "rule")->id);
    ASSERT_TRUE(enrol && note);
    ASSERT_FALSE(note->points.empty());
    const std::vector<Point>* link = g.attachments.find("enrolment");
    ASSERT_TRUE(link);
    ASSERT_GE(link->size(), 2u);
    // Both end where the note's line ends: on the association's route.
    EXPECT_NEAR(link->back().x, note->points.back().x, 0.5);
    EXPECT_NEAR(link->back().y, note->points.back().y, 0.5);
    const std::string svg = test::render_with_libraries(model, "main");
    EXPECT_TRUE(test::contains(svg, "class=\"dd-attachment\" data-id=\"enrolment\"")) << svg;
}

TEST(LinesOnLines, DrawioEdgesOnEdgesComeInAndGoBack)
{
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="Student" style="rounded=0;" vertex="1" parent="1">
      <mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="Course" style="rounded=0;" vertex="1" parent="1">
      <mxGeometry x="300" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="c" value="Enrolment" style="rounded=0;" vertex="1" parent="1">
      <mxGeometry x="150" y="150" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="n" value="Closes at week 3" style="shape=note;" vertex="1" parent="1">
      <mxGeometry x="150" y="-100" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="link" value="" style="endArrow=none;dashed=1;html=1;" edge="1" parent="1" source="c" target="e">
      <mxGeometry relative="1" as="geometry"/></mxCell>
    <mxCell id="nl" value="" style="endArrow=none;dashed=1;html=1;" edge="1" parent="1" source="n" target="e">
      <mxGeometry relative="1" as="geometry"/></mxCell>
    <mxCell id="d" value="Audit" style="rounded=0;" vertex="1" parent="1">
      <mxGeometry x="300" y="150" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="dl" value="" style="endArrow=open;dashed=1;html=1;" edge="1" parent="1" source="d" target="e">
      <mxGeometry relative="1" as="geometry"/></mxCell>
    <mxCell id="e" value="enrols in" style="endArrow=none;" edge="1" parent="1" source="a" target="b">
      <mxGeometry relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    io::ImportResult r = io::import_drawio(xml);
    for (const auto& d : r.report.dropped) {
        ADD_FAILURE() << d.message;
    }
    ASSERT_EQ(r.model.relationships.size(), 2u);
    const Relationship* e = nullptr;
    for (const auto& rel : r.model.relationships) {
        if (!rel.source.relationship && !rel.target.relationship) {
            e = &rel;
        }
    }
    ASSERT_TRUE(e);
    EXPECT_TRUE(is_identifier(e->id)) << e->id;
    const Element* c = nullptr;
    for (const auto& el : r.model.elements) {
        if (el.name == "Enrolment") {
            c = &el;
        }
    }
    ASSERT_TRUE(c);
    EXPECT_EQ(c->on_relationship, std::optional<std::string>(e->id));
    // The note's anchor puts it on the association too; the arrowed edge is a line on it.
    for (const auto& el : r.model.elements) {
        if (el.name == "Closes at week 3") {
            EXPECT_EQ(el.on_relationship, std::optional<std::string>(e->id));
        }
    }
    const Relationship* dependency = nullptr;
    for (const auto& rel : r.model.relationships) {
        if (rel.target.relationship) {
            dependency = &rel;
        }
    }
    ASSERT_TRUE(dependency);
    EXPECT_EQ(dependency->target.relationship, std::optional<std::string>(e->id));
    // The text reads back as the same model.
    const std::string printed = print(r.model);
    ParseResult reread = parse(printed);
    EXPECT_TRUE(errors(reread).empty()) << printed;
    // Both go back to draw.io as edges on the edge, and come in again.
    Geometry geometry = test::layout_with_libraries(r.model, "Main");
    const std::string drawio = io::export_drawio(r.model,
        { io::DrawioPage { "Main", geometry.nodes, geometry.edges } }, test::builtin_art(r.model));
    EXPECT_TRUE(test::contains(drawio, "id=\"link\"")) << drawio;
    EXPECT_TRUE(test::contains(drawio, "target=\"e\"")) << drawio;
    io::ImportResult again = io::import_drawio(drawio);
    for (const auto& d : again.report.dropped) {
        ADD_FAILURE() << d.message;
    }
    EXPECT_EQ(print(again.model), printed) << drawio;
}

TEST(LinesOnLines, DrawioEdgesThatEndOnEachOtherAreDropped)
{
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="A" vertex="1" parent="1"><mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="e" edge="1" parent="1" source="a" target="f"><mxGeometry relative="1" as="geometry"/></mxCell>
    <mxCell id="f" edge="1" parent="1" source="a" target="e"><mxGeometry relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    io::ImportResult r = io::import_drawio(xml);
    EXPECT_TRUE(r.model.relationships.empty());
    EXPECT_EQ(r.report.dropped.size(), 2u);
}

TEST(LinesOnLines, RemovingTheLineKeepsTheRestOfTheText)
{
    const std::string source = std::string(kSource).insert(
        std::string(kSource).find("model {") + 8, "  // The enrolment part of the school model.\n");
    ParseResult parsed = parse(source);
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    auto removed = test::ok(update_source(source, op::RemoveRelationship { "enrol" }, &parsed));
    EXPECT_TRUE(removed.minimal) << removed.source;
    EXPECT_TRUE(test::contains(removed.source, "// The enrolment part of the school model."))
        << removed.source;
    EXPECT_TRUE(test::contains(removed.source, "  enrolment = uml:class \"Enrolment\"\n"))
        << removed.source;
    // Removing an end's element takes the line and the line on it, and leaves the class.
    auto gone = test::ok(update_source(source, op::RemoveElement { "student" }, &parsed));
    EXPECT_TRUE(gone.minimal) << gone.source;
    EXPECT_FALSE(test::contains(gone.source, "rule -> enrol")) << gone.source;
    EXPECT_TRUE(test::contains(gone.source, "// The enrolment part")) << gone.source;
}

TEST(LinesOnLines, ALineThatSomethingNamesKeepsAName)
{
    Model model = parse(kSource).model;
    const std::string why
        = test::apply_error(model, op::RenameRelationships { { { "enrol", "student->course" } } });
    EXPECT_TRUE(test::contains(why, "keeps a name")) << why;
    // The inspector says so before the edit, and refuses it.
    Relationship enrol = *model.relationships.find("enrol");
    auto problems = editor::relationship_problems(model, enrol, std::nullopt);
    ASSERT_EQ(problems.size(), 1u);
    EXPECT_EQ(problems[0].field, "name");
    EXPECT_FALSE(editor::update_relationship_operation(model, enrol, std::nullopt));
    // A line without a name cannot be an end, nor what an element is on.
    ParseResult plain = parse("model {\n  a = class\n  b = class\n  a -> b\n  c = class\n}\n");
    Element c = *plain.model.elements.find("c");
    c.on_relationship = "a->b";
    EXPECT_TRUE(
        test::contains(test::apply_error(plain.model, op::UpdateElement { c }), "has no name"));
    Relationship line = make_relationship("c->a->b", { "c" }, { "", "a->b" });
    EXPECT_TRUE(test::contains(
        test::apply_error(plain.model, op::AddRelationship { line }), "has no name"));
}

TEST(LinesOnLines, DeletingALineWithTheLineOnItRemovesBoth)
{
    Model model = parse(kSource).model;
    editor::Selection selection;
    selection.relationships = { "enrol", line_from(model, "rule")->id };
    auto op = editor::delete_operation(model, selection);
    ASSERT_TRUE(op);
    Model after = test::apply_ok(model, *op);
    EXPECT_TRUE(after.relationships.empty());
}

TEST(LinesOnLines, RenameFindAndDescribeALineWhereItIsNamed)
{
    const std::string source = kSource;
    ParseResult parsed = parse(source);
    const editor::IdRename ids(parsed);
    const std::size_t on = source.find("on enrol") + 4;
    auto target = ids.target(on);
    ASSERT_TRUE(target);
    EXPECT_EQ(target->relationship, std::optional<std::string>("enrol"));
    EXPECT_TRUE(target->element.empty());
    auto end = ids.target(source.find("rule -> enrol") + 9);
    ASSERT_TRUE(end);
    EXPECT_EQ(end->relationship, std::optional<std::string>("enrol"));
    auto decl = ids.target(source.find("enrol = ") + 1);
    ASSERT_TRUE(decl);
    EXPECT_EQ(decl->relationship, std::optional<std::string>("enrol"));
    auto renamed = test::ok(editor::rename_line(source, parsed, "enrol", "takes"));
    ASSERT_TRUE(renamed);
    EXPECT_TRUE(test::contains(renamed->source, "on takes")) << renamed->source;
    EXPECT_TRUE(test::contains(renamed->source, "rule -> takes")) << renamed->source;
    EXPECT_FALSE(editor::rename_line(source, parsed, "enrol", "student")); // taken
    EXPECT_FALSE(editor::rename_line(source, parsed, "enrol", "a b"));
    auto definition = lsp::definition(source, on, parsed);
    ASSERT_TRUE(definition);
    EXPECT_EQ(source.substr(definition->from, definition->to - definition->from), "enrol");
    EXPECT_EQ(definition->from, source.find("enrol = "));
    auto hover = lsp::hover(source, on, parsed);
    ASSERT_TRUE(hover);
    EXPECT_TRUE(test::contains(hover->markdown, "`line`")) << hover->markdown;
}

TEST(LinesOnLines, CompletionsOfferNamedLines)
{
    const std::string source
        = "model {\n  a = class\n  b = class\n  enrol = a -> b\n  c = class on \n}\n";
    ParseResult parsed = parse(source);
    auto items = lsp::completions(source, source.find("on \n") + 3, parsed);
    EXPECT_TRUE(std::any_of(items.begin(), items.end(),
        [](const lsp::Completion& c) { return c.label == "enrol" && c.kind == "line"; }));
    EXPECT_FALSE(std::any_of(
        items.begin(), items.end(), [](const lsp::Completion& c) { return c.label == "a->b"; }));
}

TEST(LinesOnLines, AMisspeltLineNameGetsASuggestion)
{
    const std::string e = first_error(
        "model {\n  a = class\n  b = class\n  enrol = a -> b\n  c = class on enrl\n}\n");
    EXPECT_TRUE(test::contains(e, "Unknown element or line \"enrl\"; did you mean enrol?")) << e;
    const std::string end
        = first_error("model {\n  a = class\n  b = class\n  enrol = a -> b\n  a -> enrl\n}\n");
    EXPECT_TRUE(test::contains(end, "did you mean enrol?")) << end;
}

TEST(LinesOnLines, ALineWithAnErrorLeavesWhatNamesItOut)
{
    const std::string source
        = "model {\n  a = class\n  enrol = a -> nowhere\n  c = class on enrol\n  a -> enrol\n}\n";
    auto e = errors(parse(source));
    EXPECT_TRUE(std::any_of(e.begin(), e.end(), [](const std::string& m) {
        return test::contains(m, "is a line with an error");
    })) << (e.empty() ? std::string() : e[0]);
}

TEST(LinesOnLines, TheEndThatResolvedIsStillAReference)
{
    const std::string source = "model {\n  a = class\n  a -> nowhere\n}\n";
    ParseResult parsed = parse(source);
    auto target = editor::IdRename(parsed).target(source.find("a -> nowhere"));
    ASSERT_TRUE(target);
    EXPECT_EQ(target->element, "a");
}

TEST(LinesOnLines, AttachmentsTravelInGeometryJson)
{
    Model model = parse(kSource).model;
    Geometry g = test::layout_with_libraries(model, "main");
    Json j = to_json(g);
    ASSERT_TRUE(j.get("attachments"));
    EXPECT_TRUE(j.get("attachments")->get("enrolment"));
    Geometry none;
    EXPECT_FALSE(to_json(none).get("attachments"));
}

TEST(LinesOnLines, ARingFromJsonIsRefusedAndEndsTerminate)
{
    Model model = parse("model {\n  a = class\n  l = a -> m\n  m = a -> a\n}\n").model;
    EXPECT_TRUE(model.ends_on("l", "m"));
    EXPECT_FALSE(model.ends_on("m", "l"));
    Relationship m = *model.relationships.find("m");
    m.target = Endpoint { "", "l" };
    const std::string why
        = test::apply_error(model, op::ReconnectRelationship { m.id, m.source, m.target, { } });
    EXPECT_TRUE(test::contains(why, "cannot end on itself")) << why;
    // Both an element and a line at one end is refused.
    Relationship both = make_relationship("x", { "a" }, { "a", "l" });
    EXPECT_TRUE(test::contains(test::apply_error(model, op::AddRelationship { both }),
        "names a relationship and an element"));
}

TEST(LinesOnLines, DeletingSeveralThingsKeepsTheRestOfTheText)
{
    const std::string source = std::string(kSource).insert(
        std::string(kSource).find("model {") + 8, "  // The school.\n  x = process\n");
    ParseResult parsed = parse(source);
    for (const Operation& op : { Operation { op::Batch { { op::RemoveRelationship { "enrol" },
                                     op::RemoveElement { "x" } } } },
             Operation {
                 op::Batch { { op::RemoveElement { "student" }, op::RemoveElement { "x" } } } } }) {
        auto update = test::ok(update_source(source, op, &parsed));
        EXPECT_TRUE(update.minimal) << update.source;
        EXPECT_TRUE(test::contains(update.source, "// The school.")) << update.source;
    }
}

TEST(LinesOnLines, MessagesForALineNamedLikeAnElement)
{
    const std::string source = "model {\n  s = container {\n    a = container\n    b = container\n "
                               "   enrol = a -> b\n  }\n  c = container on s.enrol\n}\n";
    const std::string e = first_error(source);
    EXPECT_TRUE(test::contains(e, "a line is named by its name alone: enrol")) << e;
    // Where no line can be written, the hint would mislead.
    const std::string in_view = first_error(
        source.substr(0, source.find("  c = ")) + "}\nview v {\n  include s.enrol\n}\n");
    EXPECT_FALSE(test::contains(in_view, "named by its name alone")) << in_view;
    auto kind = editor::rename_line(kSource, parse(kSource), "enrol", "note");
    ASSERT_FALSE(kind);
    EXPECT_TRUE(test::contains(kind.error().message, "kind's name")) << kind.error().message;
}

TEST(LinesOnLines, DeletingSeveralThingsInAnyOrderKeepsTheRestOfTheText)
{
    const std::string source = std::string(kSource).insert(
        std::string(kSource).find("model {") + 8, "  // The school.\n");
    ParseResult parsed = parse(source);
    // The first step takes nothing on a line with it; the second's steps follow from what is left.
    for (const Operation& op : { Operation { op::Batch { { op::RemoveElement { "enrolment" },
                                     op::RemoveElement { "student" } } } },
             Operation { op::Batch {
                 { op::RemoveElement { "rule" }, op::RemoveElement { "student" } } } } }) {
        auto update = test::ok(update_source(source, op, &parsed));
        EXPECT_TRUE(update.minimal) << update.source;
        EXPECT_TRUE(test::contains(update.source, "// The school.")) << update.source;
    }
}

TEST(LinesOnLines, RemovingALineWithManyThingsOnItKeepsTheRestOfTheText)
{
    std::string source = "model {\n  // Kept.\n  a = container\n  b = container\n  l = a -> b\n";
    for (int i = 0; i < 20; ++i) {
        source += "  n" + std::to_string(i) + " = process on l\n  a -> l\n";
    }
    source += "}\n";
    ParseResult parsed = parse(source);
    ASSERT_TRUE(parsed.diagnostics.empty());
    auto update = test::ok(update_source(source, op::RemoveRelationship { "l" }, &parsed));
    EXPECT_TRUE(update.minimal) << update.source;
    EXPECT_TRUE(test::contains(update.source, "// Kept.")) << update.source;
    EXPECT_TRUE(test::contains(update.source, "n19 = process\n")) << update.source;
}

TEST(LinesOnLines, AnElementNeverTakesALinesName)
{
    Model model = parse(kSource).model;
    // A line that something names, and one that nothing does: the text would name the element.
    for (const char* line : { "enrol", "took" }) {
        Model m = model;
        if (std::string_view(line) == "took") {
            Relationship took = make_relationship("took", { "student" }, { "course" });
            m = test::apply_ok(m, op::AddRelationship { took });
        }
        const std::string added
            = test::apply_error(m, op::AddElement { make_element(line, "process") });
        EXPECT_TRUE(test::contains(added, "is a line's name")) << added;
        const std::string changed
            = test::apply_error(m, op::ChangeElementId { "rule", line, { }, { }, { } });
        EXPECT_TRUE(test::contains(changed, "is a line's name")) << changed;
    }
    const std::string renamed
        = test::apply_error(model, op::RenameRelationships { { { "enrol", "student" } } });
    EXPECT_TRUE(test::contains(renamed, "an element's id")) << renamed;
    // Nor a line an element's id.
    Relationship clash = make_relationship("rule", { "student" }, { "course" });
    const std::string line_added = test::apply_error(model, op::AddRelationship { clash });
    EXPECT_TRUE(test::contains(line_added, "is an element's id")) << line_added;
    // Nor an element in a block where an element is on that line: there `on enrol` would name it.
    Model nested = parse("model {\n  a = container\n  b = container\n  enrol = a -> b\n  s = "
                         "container {\n    x = process on enrol\n    y = process\n  }\n}\n")
                       .model;
    Element inner = make_element("s.enrol", "process");
    inner.parent = "s";
    const std::string inner_added = test::apply_error(nested, op::AddElement { inner });
    EXPECT_TRUE(test::contains(inner_added, "would no longer name")) << inner_added;
    const std::string inner_changed
        = test::apply_error(nested, op::ChangeElementId { "s.y", "s.enrol", { }, { }, { } });
    EXPECT_TRUE(test::contains(inner_changed, "would no longer name")) << inner_changed;
    Model shadowed = parse("model {\n  a = container\n  b = container\n  enrol = a -> b\n  s = "
                           "container {\n    enrol = process\n    y = process\n  }\n}\n")
                         .model;
    Element y = *shadowed.elements.find("s.y");
    y.on_relationship = "enrol";
    const std::string on = test::apply_error(shadowed, op::UpdateElement { y });
    EXPECT_TRUE(test::contains(on, "takes that name where it is declared")) << on;
    // Nor a line renamed to a name an element has in the block of an element on it.
    Model renamed_into = parse("model {\n  a = container\n  b = container\n  l = a -> b\n  s = "
                               "container {\n    enrol = process\n    y = process on l\n  }\n}\n")
                             .model;
    const std::string rename
        = test::apply_error(renamed_into, op::RenameRelationships { { { "l", "enrol" } } });
    EXPECT_TRUE(test::contains(rename, "in its block")) << rename;
    // An importer numbers an element named as a line.
    io::ModelBuilder b;
    io::ElementInit init;
    init.kind = "container";
    b.add_element("a", init);
    b.add_element("b", init);
    io::RelationshipInit named;
    named.label = "enrol";
    named.named = true;
    auto enrol = b.add_relationship("a", "b", named);
    ASSERT_TRUE(enrol);
    EXPECT_EQ(b.add_element(*enrol, init), *enrol + "2");
    io::ElementInit child = init;
    child.parent = "a";
    child.local = *enrol;
    EXPECT_EQ(b.add_element("inner", child), "a." + *enrol + "2");
}

TEST(LinesOnLines, ALineWrittenWithAnElementsNameTakesItsEndsIdAndUndoStillWorks)
{
    // The text says the name is the element's; no model holds a line and an element of one id.
    const std::string source
        = "model {\n  a = container\n  b = container\n  x = container\n  x = a -> b\n}\n";
    ParseResult parsed = parse(source);
    EXPECT_TRUE(
        test::contains(first_error(source), "is an element's id, so it cannot name a line"));
    ASSERT_TRUE(parsed.model.relationships.contains("a->b"));
    for (const Operation& op : { Operation { op::RemoveElement { "x" } },
             Operation { op::RenameRelationships { { { "a->b", "y" } } } },
             Operation { op::ChangeElementId { "x", "z", { }, { }, { } } } }) {
        History log(parsed.model);
        ASSERT_TRUE(log.apply(op).ok());
        log.undo();
        EXPECT_EQ(log.model(), parsed.model);
    }
}

TEST(LinesOnLines, ABatchThatPutsALineOnALineAndRemovesItKeepsTheText)
{
    const std::string source = "model {\n  // Kept.\n  a = container\n  b = container\n  l = a -> "
                               "b\n  c = container\n}\n";
    ParseResult parsed = parse(source);
    Relationship m = make_relationship("m", { "c" }, { "", "l" });
    auto update = test::ok(update_source(source,
        op::Batch { { op::AddRelationship { m }, op::RemoveRelationship { "l" } } }, &parsed));
    EXPECT_TRUE(update.minimal) << update.source;
    EXPECT_TRUE(test::contains(update.source, "// Kept.")) << update.source;
}

// `on` an element and `on` a line, written together: the last one that attaches counts, and the
// element is attached to that one alone.
TEST(LinesOnLines, TheLastOnThatAttachesCountsWhetherItNamesAnElementOrALine)
{
    auto with = [](const std::string& on) {
        std::string source = kSource;
        source.replace(source.find("on enrol"), 8, on);
        return parse(source);
    };
    const ParseResult to_line = with("on student on enrol");
    const Element& a = *to_line.model.elements.find("enrolment");
    EXPECT_FALSE(a.on);
    EXPECT_EQ(a.on_relationship, std::optional<std::string>("enrol"));
    const ParseResult to_element = with("on enrol on student");
    const Element& b = *to_element.model.elements.find("enrolment");
    EXPECT_EQ(b.on, std::optional<std::string>("student"));
    EXPECT_FALSE(b.on_relationship);
    // A later one that attaches to nothing keeps the one above.
    const ParseResult kept = with("on enrol on nobody");
    EXPECT_EQ(kept.model.elements.find("enrolment")->on_relationship,
        std::optional<std::string>("enrol"));
    std::vector<std::string> messages;
    for (const auto& d : kept.diagnostics) {
        messages.push_back(d.message);
    }
    EXPECT_NE(std::ranges::find(messages, "`on` is already set above; remove one"), messages.end())
        << testing::PrintToString(messages);
}

} // namespace lines_on_lines_test
