// The er library's notations (`notation er:chen`, `er:idef1x`, `er:barker` in a view), and what a
// notation's drawing can change about the elements and lines a view draws (draw_in_notation):
// Chen's attribute ovals and relationship diamonds, IDEF1X's key area, dots and diamonds, Barker's
// nested subtypes.

#include <gtest/gtest.h>

#include <algorithm>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <string>

#include "diadraw/editor/editor.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace er_notations_test {

using namespace dd;

namespace {

    const char* const kSource = R"dd(import "er"

kind ours = er:relates {
  fontColor "#008800"
}

model {
  employee = er:entity "Employee" {
    ssn    = er:attribute "SSN" key true
    name   = er:attribute "Name" {
      first = er:attribute "First"
    }
    phones = er:attribute "Phones" multivalued true
    age    = er:attribute "Age" derived true
  }
  dept = er:entity "Department" {
    dname  = er:attribute "Name"
    number = er:attribute "Number" key true
  }
  dependent = er:entity "Dependent"
  project = er:entity "Project"
  works = er:relationship "Works on"
  employs = dept -[er:relates]-> employee "employs" classifier "legal"
    source multiplicity "1"
    target multiplicity "0..*"
  manages = employee -[er:relates]-> dept "manages" tag "hot"
    source multiplicity "0..1"
    target multiplicity "1..*"
  has = employee -[er:relates]-> dependent "has" identifying true
    source multiplicity "1"
    target multiplicity "0..1"
  takes = employee -[er:participates]-> works
    source multiplicity "N"
    target multiplicity "1..*"
  on = project -[er:participates]-> works
    source multiplicity "M"
    target multiplicity "1..4"

  human = er:entity "Person"
  kinds = er:category "kind"
  student = er:entity "Student"
  staff = er:entity "Staff"
  student -[er:subtype]-> human in kinds
  staff -[er:subtype]-> human in kinds

  vehicle = er:entity "Vehicle" {
    vin = er:attribute "VIN" key true
  }
  car = er:entity "Car"
  car -[er:subtype]-> vehicle

  audit = er:entity "Audit"
  audit -> employs "checks"
  memo = process "about employs" on employs

  vehicles = er:category "kind"
  truck = er:entity "Truck"
  truck -[er:subtype]-> vehicle in vehicles

  worker = er:entity "Worker"
  terms = er:category "terms"
  temp = er:entity "Temp"
  temp -[er:subtype]-> worker "agency" in terms
  others = er:category "other"
  why = process "about other" on others

  animal = er:entity "Animal"
  pets = er:category "pets"
  dog = er:entity "Dog"
  dog -[er:subtype]-> animal in pets
  pnote = process "about pets" on pets
  cat = er:entity "Cat"
  cat -[er:subtype]-> animal
    source "feline"
  herd = er:category "herd"
  cow = er:entity "Cow"
  calf = er:entity "Calf"
  cow -[er:subtype]-> animal "bovine" in herd
  calf -[er:subtype]-> animal in herd

  beast = er:entity "Beast"
  wild = er:category "wild"
  zoo = group "Zoo" {
    lion = er:entity "Lion"
  }
  stray = er:entity "Stray"
  stray -[er:subtype]-> beast in wild
  zoo.lion -[er:subtype]-> beast in wild

  sponsors = project -[ours]-> dependent "sponsors"
}

style relationship tag "hot" {
  fontColor "#0000aa"
}

style relationship er:relates {
  fontSize "17"
}

style employs {
  stroke "#00aa00"
  fontColor "#aa0000"
}

style relationship {
  fontColor "#123456"
}

view own {
  include *
}

view chen {
  include *
  notation er:chen
}

view idef1x {
  include *
  notation er:idef1x
}

view barker {
  include *
  notation er:barker
}
)dd";

    const Model& model()
    {
        static const Model m = test::parse_clean(kSource).model;
        return m;
    }

    ResolvedView drawn(std::string_view view_id)
    {
        LibraryArt library_art = test::builtin_art(model());
        ResolvedView view = test::ok(resolve_view(model(), view_id, kind_bases(library_art.kinds)));
        draw_in_notation(view, notation_art(library_art, view.view.notation));
        return view;
    }

    const Element* element(const ResolvedView& view, std::string_view id)
    {
        for (const auto& e : view.elements) {
            if (e.id == id) {
                return &e;
            }
        }
        return nullptr;
    }

    const Relationship* line(const ResolvedView& view, std::string_view id)
    {
        for (const auto& r : view.relationships) {
            if (r.id == id) {
                return &r;
            }
        }
        return nullptr;
    }

    std::size_t count(const std::string& text, const std::string& what)
    {
        std::size_t n = 0;
        for (auto at = text.find(what); at != std::string::npos; at = text.find(what, at + 1)) {
            ++n;
        }
        return n;
    }

} // namespace

TEST(ErNotations, TheLibraryDeclaresThem)
{
    const auto set
        = library::resolve_uses({ { "er", "^1", "er" } }, { library::builtin_source() }).set;
    std::vector<std::string> refs;
    for (const auto& n : set.notations()) {
        refs.push_back(n.ref);
    }
    EXPECT_EQ(refs, (std::vector<std::string> { "er:chen", "er:idef1x", "er:barker" }));
    // The manifest is clean.
    std::ifstream file(
        std::string(DIADRAW_CORPUS_DIR) + "/../assets/builtin/er/diadraw-library.json");
    std::stringstream text;
    text << file.rdbuf();
    auto manifest = Json::parse(text.str());
    ASSERT_TRUE(manifest);
    const auto issues = library::validate_manifest(*manifest);
    EXPECT_TRUE(issues.empty()) << ::testing::PrintToString(test::issue_lines(issues));
}

TEST(ErNotations, WithoutANotationNothingChanges)
{
    LibraryArt library_art = test::builtin_art(model());
    ResolvedView view = test::ok(resolve_view(model(), "own", kind_bases(library_art.kinds)));
    const ResolvedView before = view;
    draw_in_notation(view, notation_art(library_art, view.view.notation));
    EXPECT_EQ(view.elements, before.elements);
    EXPECT_EQ(view.relationships, before.relationships);
}

TEST(ErNotations, ChenDrawsAttributesOutsideTheirEntity)
{
    const ResolvedView view = drawn("chen");
    // An attribute goes beside its entity, joined to it; a part of a composite one beside that.
    ASSERT_TRUE(element(view, "employee.ssn"));
    EXPECT_FALSE(element(view, "employee.ssn")->parent);
    EXPECT_FALSE(element(view, "employee.name.first")->parent);
    const Relationship* join = line(view, "~employee.ssn");
    ASSERT_TRUE(join);
    EXPECT_EQ(join->source.element, "employee");
    EXPECT_EQ(line(view, "~employee.name.first")->source.element, "employee.name");
    const Geometry g = test::layout_with_libraries(model(), "chen");
    EXPECT_FALSE(g.nodes.find("employee.ssn")->within(*g.nodes.find("employee")));
    const std::string svg = test::render_with_libraries(model(), "chen");
    // An oval: a key underlined, a multivalued one doubled, a derived one dashed.
    const std::string ssn = test::item_svg(svg, "dd-node", "employee.ssn");
    EXPECT_TRUE(test::contains(ssn, "<ellipse")) << ssn;
    EXPECT_TRUE(test::contains(ssn, "underline")) << ssn;
    EXPECT_EQ(count(test::item_svg(svg, "dd-node", "employee.phones"), "<ellipse"), 2u);
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "employee.age"), "stroke-dasharray"));
    // The joining line has no arrowhead.
    EXPECT_FALSE(test::contains(test::item_svg(svg, "dd-edge", "~employee.ssn"), "marker-end"));
}

TEST(ErNotations, ChenDrawsABinaryRelationshipAsADiamond)
{
    const ResolvedView view = drawn("chen");
    EXPECT_FALSE(line(view, "employs"));
    const Element* diamond = element(view, "~employs");
    ASSERT_TRUE(diamond);
    EXPECT_EQ(diamond->name, "employs");
    const Relationship* to_source = line(view, "~employs:source");
    const Relationship* to_target = line(view, "~employs:target");
    ASSERT_TRUE(to_source && to_target);
    EXPECT_EQ(to_source->source.element, "dept");
    EXPECT_EQ(to_source->target.element, "~employs");
    EXPECT_EQ(to_target->target.element, "employee");
    // Each half keeps its end, and writes 1 or N.
    EXPECT_EQ(to_source->source_end.multiplicity, "1");
    EXPECT_FALSE(to_source->target_end.multiplicity);
    const std::string svg = test::render_with_libraries(model(), "chen");
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "~employs"), "<polygon")) << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-edge", "~employs:target"), ">N<"));
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-edge", "~employs:source"), ">1<"));
    EXPECT_FALSE(
        test::contains(test::item_svg(svg, "dd-edge", "~employs:target"), "stroke-dasharray"));
    // An identifying relationship's diamond and its weak entity are doubled.
    EXPECT_EQ(count(test::item_svg(svg, "dd-node", "~has"), "<polygon"), 2u);
    EXPECT_EQ(count(test::item_svg(svg, "dd-node", "dependent"), "<rect"), 2u);
    EXPECT_EQ(count(test::item_svg(svg, "dd-node", "project"), "<rect"), 1u);
}

TEST(ErNotations, WhatEndsOnALineDrawnAsADiamondEndsOnTheDiamond)
{
    const ResolvedView view = drawn("chen");
    // A line to the line goes to its diamond, and a note on it is attached to the half towards its
    // source.
    bool checks = false;
    for (const auto& r : view.relationships) {
        if (r.source.element == "audit") {
            checks = true;
            EXPECT_EQ(r.target, Endpoint { "~employs" });
        }
    }
    EXPECT_TRUE(checks);
    EXPECT_EQ(
        element(view, "memo")->on_relationship, std::optional<std::string>("~employs:source"));
    const std::string svg = test::render_with_libraries(model(), "chen");
    EXPECT_TRUE(test::contains(svg, "checks"));
    // A style block naming the line draws both halves.
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-edge", "~employs:source"), "#00aa00"));
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-edge", "~employs:target"), "#00aa00"));
    // Its label's look and its classifiers go to the diamond, which carries the label.
    const std::string diamond = test::item_svg(svg, "dd-node", "~employs");
    EXPECT_TRUE(test::contains(diamond, "#aa0000")) << diamond;
    EXPECT_TRUE(test::contains(diamond, "legal")) << diamond;
    // And from a rule for lines of its kind.
    EXPECT_TRUE(test::contains(diamond, "font-size=\"17\"")) << diamond;
    // In the order rules always go: a block naming the line wins over a later one for all lines,
    // and a tag's block reaches a tagged line's diamond.
    EXPECT_FALSE(test::contains(diamond, "#123456")) << diamond;
    // A rule for a kind a line's kind is built on, and its kind's own look, reach it too.
    const std::string sponsors = test::item_svg(svg, "dd-node", "~sponsors");
    EXPECT_TRUE(test::contains(sponsors, "font-size=\"17\"")) << sponsors;
    EXPECT_TRUE(test::contains(sponsors, "#008800")) << sponsors;
    const std::string manages = test::item_svg(svg, "dd-node", "~manages");
    EXPECT_TRUE(test::contains(manages, "#0000aa")) << manages;
}

TEST(ErNotations, ChenDrawsParticipationAtTheRelationshipsEnd)
{
    const std::string svg = test::render_with_libraries(model(), "chen");
    // Total participation is a double line, with no text; another count a (min,max) pair.
    const std::string takes = test::item_svg(svg, "dd-edge", "takes");
    EXPECT_TRUE(test::contains(takes, "stroke-width=\"3.75\"")) << takes;
    EXPECT_FALSE(test::contains(takes, "1..*")) << takes;
    EXPECT_TRUE(test::contains(takes, ">N<")) << takes;
    const std::string on = test::item_svg(svg, "dd-edge", "on");
    EXPECT_TRUE(test::contains(on, ">(1,4)<")) << on;
    EXPECT_TRUE(test::contains(svg, ">M<"));
    EXPECT_FALSE(test::contains(on, "stroke-width=\"3.75\"")) << on;
}

TEST(ErNotations, Idef1xDrawsAKeyAreaAndDots)
{
    const ResolvedView view = drawn("idef1x");
    // The key rows come first.
    std::vector<std::string> rows;
    for (const auto& e : view.elements) {
        if (e.parent == std::optional<std::string>("dept")) {
            rows.push_back(e.id);
        }
    }
    EXPECT_EQ(rows, (std::vector<std::string> { "dept.number", "dept.dname" }));
    const std::string svg = test::render_with_libraries(model(), "idef1x");
    // A line above the first row out of the key area, and none above the others.
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "dept.dname"), "<path d=\"M"));
    EXPECT_FALSE(test::contains(test::item_svg(svg, "dd-node", "dept.number"), "<path d=\"M"));
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "employee.name"), "<path d=\"M"));
    EXPECT_FALSE(test::contains(test::item_svg(svg, "dd-node", "employee.phones"), "<path d=\"M"));
    // A dot at the child end, with P for one or more, and nothing at a parent end of 1.
    const std::string manages = test::item_svg(svg, "dd-edge", "manages");
    EXPECT_TRUE(test::contains(manages, "dd-m-oval-f")) << manages;
    EXPECT_TRUE(test::contains(manages, ">P<")) << manages;
    EXPECT_FALSE(test::contains(manages, "1..*")) << manages;
    // A hollow diamond at an optional parent.
    EXPECT_TRUE(test::contains(manages, "dd-m-diamond-o")) << manages;
    const std::string has = test::item_svg(svg, "dd-edge", "has");
    EXPECT_TRUE(test::contains(has, ">Z<")) << has;
    EXPECT_FALSE(test::contains(has, "marker-start")) << has;
    // A dependent entity's corners are rounded.
    EXPECT_FALSE(test::contains(test::item_svg(svg, "dd-node", "dependent"), "rx=\"0\""));
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "project"), "rx=\"0\""));
}

TEST(ErNotations, EveryTableHasRoomUnderItsLastRow)
{
    // A table's last row does not sit on its box's bottom edge, however many rows it has (one, as
    // Vehicle; two, as Department; several, as Employee) and in every notation that draws tables.
    // Chen draws attributes as ovals outside their entity, so it has no tables.
    for (const char* view : { "own", "idef1x", "barker" }) {
        const Geometry g = test::layout_with_libraries(model(), view);
        std::map<std::string, double, std::less<>>
            last_row_bottom; // a table → its lowest row's bottom
        for (const auto& [row, table] : g.row_tables) {
            const Box* box = g.nodes.find(row);
            ASSERT_NE(box, nullptr) << view << ' ' << row;
            const double bottom = box->y + box->height;
            if (auto [at, fresh] = last_row_bottom.try_emplace(table, bottom); !fresh) {
                at->second = std::max(at->second, bottom);
            }
        }
        EXPECT_TRUE(last_row_bottom.count("dept")) << view;
        for (const auto& [table, bottom] : last_row_bottom) {
            const Box* box = g.nodes.find(table);
            ASSERT_NE(box, nullptr) << view << ' ' << table;
            EXPECT_DOUBLE_EQ(box->y + box->height - bottom, kTableFooter) << view << ' ' << table;
        }
    }
}

TEST(ErNotations, BarkerNestsSubtypes)
{
    const ResolvedView view = drawn("barker");
    EXPECT_EQ(element(view, "student")->parent, std::optional<std::string>("human"));
    EXPECT_FALSE(element(view, "kinds")); // the category set is not drawn
    for (const auto& r : view.relationships) {
        if (r.source.element == "student" || r.source.element == "staff") {
            EXPECT_NE(r.kind, std::optional<std::string>("er:subtype")) << r.id;
        }
    }
    const Geometry g = test::layout_with_libraries(model(), "barker");
    EXPECT_TRUE(g.nodes.find("student")->within(*g.nodes.find("human")));
    const std::string svg = test::render_with_libraries(model(), "barker");
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "employee.ssn"), ">#<"));
    // A supertype with attributes keeps its table, and its subtypes' lines are drawn.
    EXPECT_FALSE(element(view, "car")->parent);
    // A category set whose subtypes stay lines is drawn, so their `in` shows.
    EXPECT_TRUE(element(view, "vehicles"));
    // A subtype line that shows something of its own (a label) is drawn, and so is its set; a set
    // a note is on is drawn too.
    EXPECT_FALSE(element(view, "temp")->parent);
    EXPECT_TRUE(element(view, "terms"));
    EXPECT_TRUE(element(view, "others"));
    // A set a note is on is drawn with its lines, not empty; a line with an end clause is drawn.
    EXPECT_TRUE(element(view, "pets"));
    EXPECT_FALSE(element(view, "dog")->parent);
    EXPECT_FALSE(element(view, "cat")->parent);
    // A set one of whose lines is kept keeps all of them.
    EXPECT_TRUE(element(view, "herd"));
    EXPECT_FALSE(element(view, "calf")->parent);
    // So does one that cannot go inside its target (its source is in another container).
    EXPECT_TRUE(element(view, "wild"));
    EXPECT_FALSE(element(view, "stray")->parent);
    EXPECT_TRUE(g.row_tables.count("vehicle.vin"));
}

TEST(ErNotations, BarkerNestsTheSameWhateverTheLinesOrder)
{
    auto parents = [](const char* lines) {
        const std::string source
            = std::string("import \"er\"\nmodel {\n  animal = er:entity \"Animal\"\n"
                          "  mammal = er:entity \"Mammal\"\n  cow = er:entity \"Cow\"\n"
                          "  bull = er:entity \"Bull\"\n  s = er:category \"s\"\n")
            + lines + "}\nview barker {\n  include *\n  notation er:barker\n}\n";
        const Model m = test::parse_clean(source).model;
        LibraryArt library_art = test::builtin_art(m);
        ResolvedView view = test::ok(resolve_view(m, "barker", kind_bases(library_art.kinds)));
        draw_in_notation(view, notation_art(library_art, view.view.notation));
        std::vector<std::string> out;
        for (const char* id : { "mammal", "cow", "bull", "s" }) {
            const Element* e = element(view, id);
            out.push_back(!e ? "-" : e->parent.value_or(""));
        }
        return out;
    };
    const auto down = parents("  mammal -[er:subtype]-> animal\n  cow -[er:subtype]-> mammal in s\n"
                              "  bull -[er:subtype]-> mammal in s\n");
    const auto up
        = parents("  cow -[er:subtype]-> mammal in s\n  bull -[er:subtype]-> mammal in s\n"
                  "  mammal -[er:subtype]-> animal\n");
    EXPECT_EQ(down, (std::vector<std::string> { "animal", "mammal", "mammal", "-" }));
    EXPECT_EQ(up, down);

    // A subtype of two supertypes, or in a cycle, has no one box: its lines stay drawn either way.
    const auto two = parents("  cow -[er:subtype]-> animal\n  cow -[er:subtype]-> mammal\n");
    const auto two_swapped
        = parents("  cow -[er:subtype]-> mammal\n  cow -[er:subtype]-> animal\n");
    EXPECT_EQ(two[1], "");
    EXPECT_EQ(two_swapped, two);
    const auto cycle = parents("  cow -[er:subtype]-> bull\n  bull -[er:subtype]-> cow\n");
    const auto cycle_swapped = parents("  bull -[er:subtype]-> cow\n  cow -[er:subtype]-> bull\n");
    EXPECT_EQ(cycle[1], "");
    EXPECT_EQ(cycle[2], "");
    EXPECT_EQ(cycle_swapped, cycle);
    // A cycle through a subtype of two supertypes still keeps every line in it.
    const auto branch = parents("  cow -[er:subtype]-> bull\n  bull -[er:subtype]-> cow\n"
                                "  bull -[er:subtype]-> animal\n");
    EXPECT_EQ(branch[1], "");
    EXPECT_EQ(branch[2], "");
    EXPECT_EQ(parents("  bull -[er:subtype]-> animal\n  bull -[er:subtype]-> cow\n"
                      "  cow -[er:subtype]-> bull\n"),
        branch);
}

TEST(ErNotations, TheEditorDrawsThemAndExportsTheLibrarysOwn)
{
    editor::Session session(kSource, [](const Model& m) { return test::builtin_art(m); });
    auto chen = session.render("chen");
    ASSERT_TRUE(chen.ok());
    EXPECT_TRUE(chen->geometry.nodes.find("~employs"));
    // The draw.io export writes these three in the library's own drawing; crow's foot is it.
    for (const char* n : { "er:chen", "er:idef1x", "er:barker" }) {
        EXPECT_TRUE(notation_redraws(session.art(), n)) << n;
    }
    EXPECT_FALSE(notation_redraws(session.art(), std::nullopt));
    // A diamond is not the model's: dragging it changes nothing.
    const std::string before = session.source();
    auto dropped = session.drop("chen", "~employs", Box { 300, 300, 80, 40 }, false);
    ASSERT_TRUE(dropped.ok());
    EXPECT_FALSE(*dropped);
    EXPECT_EQ(session.source(), before);
    auto hint = session.drop_hint("chen", "~employs", Box { 0, 0, 80, 40 }, false);
    ASSERT_TRUE(hint.ok());
    EXPECT_FALSE(*hint);
    // Nor does any other gesture on it or its halves.
    for (const char* id : { "~employs", "~employs:source", "~employs:target" }) {
        SCOPED_TRACE(id);
        auto resized = session.resize("chen", id, Box { 0, 0, 200, 100 });
        ASSERT_TRUE(resized.ok());
        EXPECT_FALSE(*resized);
        auto turned = session.rotate("chen", id, 90);
        ASSERT_TRUE(turned.ok());
        EXPECT_FALSE(*turned);
        auto fitted = session.fit("chen", { id });
        ASSERT_TRUE(fitted.ok());
        EXPECT_FALSE(*fitted);
        auto routed = session.reroute("chen", id, { Point { 1, 2 } });
        ASSERT_TRUE(routed.ok());
        EXPECT_FALSE(*routed);
        auto moved = session.reconnect(id, editor::End::Target, Endpoint { "project" });
        ASSERT_TRUE(moved.ok());
        EXPECT_FALSE(*moved);
    }
    auto to_diamond = session.reconnect("employs", editor::End::Target, Endpoint { "~employs" });
    ASSERT_TRUE(to_diamond.ok());
    EXPECT_FALSE(*to_diamond);
    EXPECT_EQ(session.source(), before);
    // A line to the diamond, or to either half of the line it is drawn on, is a line to that line.
    for (const Endpoint& drawn : { Endpoint { "~employs" }, Endpoint { { }, "~employs:source" },
             Endpoint { { }, "~employs:target" } }) {
        session.set_source(before);
        auto connected = session.connect(Endpoint { "project" }, drawn);
        ASSERT_TRUE(connected.ok()) << connected.error().message;
        EXPECT_TRUE(test::contains(session.source(), "\n  project -> employs\n"))
            << session.source();
    }
    session.set_source(before);
    // The line to an attribute's oval is no line of the text, so none ends on it.
    std::size_t joins = 0;
    for (const Relationship& line : chen->view.relationships) {
        if (!drawn_only(line.id) || editor::written_line(session.model(), line.id)) {
            continue;
        }
        ++joins;
        auto refused = session.connect(Endpoint { "project" }, Endpoint { { }, line.id });
        ASSERT_FALSE(refused.ok()) << line.id;
        EXPECT_TRUE(test::contains(refused.error().message, "the text has nothing there"))
            << refused.error().message;
    }
    EXPECT_GT(joins, 0U);
    EXPECT_EQ(editor::written_line(session.model(), "~employs:target"), "employs");
    EXPECT_FALSE(editor::written_line(session.model(), "employs"));
    EXPECT_EQ(session.source(), before);
    auto plain = session.render("chen", false);
    ASSERT_TRUE(plain.ok());
    EXPECT_FALSE(plain->geometry.nodes.find("~employs"));
    EXPECT_TRUE(plain->geometry.edges.find("employs"));
}

TEST(ErNotations, ManifestsAreChecked)
{
    const char* manifest
        = R"({"format":"diadraw-library","formatVersion":1,"name":"acme","version":"1.0.0",
    "license":"MIT",
    "kinds":{"t":{"base":"table","keyArea":"key"},"a":{"base":"row","facts":{"key":{"type":"bool"}}},
             "b":{"base":"rect","facts":{"x":{"type":"bool"}}}},
    "relationships":{"r":{"facts":{"id":{"type":"bool"}},"targetFacts":{"id":"weak","nope":""},"nest":true,
      "endArrows":{"1":"ERmandOne"}}},
    "notations":{"n":{
      "kinds":{"a":{"attached":"yes","hidden":true},"b":{"keyArea":"key","factStyles":{"weak":{"double":"1"}}},
               "t":{"keyArea":3}},
      "relationships":{"r":{"participation":1,"nest":true,"targetFacts":{},
        "endArrows":{"1":{"arrow":"oval","text":"P","fill":"no","size":2},"2":{"arrow":""},"3":{},"4":{"fill":false,"text":""}},
        "sourceArrows":{"1":7},
        "node":"nothing"}}},
     "m":{"kinds":{"t":{"keyArea":"kye"}},"relationships":{"r":{"node":{"base":"rhombus"}}}}}})";
    auto bundle = Json::parse(manifest);
    ASSERT_TRUE(bundle);
    EXPECT_EQ(test::issue_lines(library::validate_manifest(*bundle)),
        (std::vector<std::string> { "E kinds.t.keyArea: `keyArea` is a notation's drawing: set it "
                                    "under notations.<name>.kinds.t",
            "E relationships.r.endArrows.1: An end arrow is an object: { \"arrow\": \"ERmandOne\" "
            "}",
            "E relationships.r.nest: `nest` is a notation's drawing: set it under "
            "notations.<name>.relationships.r",
            "E relationships.r.targetFacts.nope: The target's fact is a name",
            "W relationships.r.targetFacts.nope: The kind declares no fact \"nope\"",
            "E notations.n.kinds.a.attached: attached must be true or false",
            "W notations.n.kinds.b.keyArea: Only a kind on the base shape table draws a key area",
            "E notations.n.kinds.t.keyArea: keyArea is the fact whose rows go above the key line",
            "E notations.n.relationships.r.targetFacts: `targetFacts` belongs to the relationship "
            "kind, not a notation",
            "E notations.n.relationships.r.endArrows.1.fill: fill must be true or false",
            "W notations.n.relationships.r.endArrows.1.size: Unknown end arrow key \"size\" (an "
            "end arrow has arrow, "
            "fill and text)",
            "E notations.n.relationships.r.endArrows.2.arrow: arrow is the name of an arrowhead",
            "W notations.n.relationships.r.endArrows.3: An end arrow without arrow or text changes "
            "nothing",
            "E notations.n.relationships.r.endArrows.4.fill: fill goes with an arrow",
            "E notations.n.relationships.r.sourceArrows.1: An end arrow is an object of arrow, "
            "fill and text",
            "E notations.n.relationships.r.participation: participation must be true or false",
            "E notations.n.relationships.r.node: node is a kind of this library, whose drawing in "
            "the notation the "
            "line takes (t, a, b); its look goes under the notation's kinds",
            "W notations.m.kinds.t.keyArea: No kind of this library declares the fact \"kye\"",
            "E notations.m.relationships.r.node: node is a kind of this library, whose drawing in "
            "the notation the "
            "line takes (t, a, b); its look goes under the notation's kinds" }));
}

} // namespace er_notations_test
