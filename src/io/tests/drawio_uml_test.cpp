// draw.io's UML class boxes and lines read as the uml library's kinds, and written back as class
// boxes.

#include <gtest/gtest.h>

#include <algorithm>
#include <set>

#include "../src/drawio_uml.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/io/import.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/model/views.hpp"
#include "helpers.hpp"
#include "io_test_helpers.hpp"

namespace drawio_uml_test {

using namespace dd;
using namespace dd::io;
using test::io_helpers::cell;
using test::io_helpers::drawio_page;
using test::io_helpers::edge;
using test::io_helpers::line;
using test::io_helpers::lines_in;
using test::io_helpers::vertex;

namespace {

    /// draw.io's class box, with its header's fontStyle (1 bold, 2 italic, 4 underlined).
    std::string class_box(int font_style = 1)
    {
        return "swimlane;fontStyle=" + std::to_string(font_style)
            + ";align=center;verticalAlign=top;childLayout=stackLayout;horizontal=1;startSize=26;"
              "horizontalStack=0;resizeParent=1;resizeParentMax=0;resizeLast=0;collapsible=1;"
              "marginBottom=0;";
    }
    const std::string kClassBox = class_box();
    const char* const kClassRow = "text;strokeColor=none;fillColor=none;align=left;verticalAlign="
                                  "top;spacingLeft=4;spacingRight=4;";
    const char* const kClassDivider
        = "line;strokeWidth=1;fillColor=none;align=left;verticalAlign=middle;";

    /// Every uml kind the import wrote is one the uml library has.
    void expect_uml_library_kinds(const Model& m)
    {
        const auto& kinds = library::builtin_kind_ids("uml");
        const auto& lines = library::builtin_relationship_kind_ids("uml");
        for (const auto& e : m.elements) {
            if (e.kind.starts_with("uml:")) {
                EXPECT_TRUE(kinds.count(e.kind.substr(4))) << e.kind;
            }
        }
        for (const auto& r : m.relationships) {
            if (r.kind && r.kind->starts_with("uml:")) {
                EXPECT_TRUE(lines.count(r.kind->substr(4))) << *r.kind;
            }
        }
    }

} // namespace

TEST(DrawioUml, ReadsAClassBoxAsAClassWithMembers)
{
    const std::string xml = drawio_page(vertex("c", "Order", kClassBox, 0, 0, 160, 120)
        + vertex("c1", "- id: UUID", kClassRow, 0, 26, 160, 26, "c")
        + vertex("c2", "- placed: Date", kClassRow, 0, 52, 160, 26, "c")
        + vertex("c3", "", kClassDivider, 0, 78, 160, 8, "c")
        + vertex("c4", "+ place(): void", kClassRow, 0, 86, 160, 26, "c")
        + vertex("i", "«interface»&#xa;Gateway", kClassBox, 300, 0, 160, 60)
        + vertex("i1", "+ charge(): bool", kClassRow, 0, 26, 160, 26, "i")
        + vertex("a", "Shape", class_box(3), 0, 200, 160, 60)
        + vertex("a1", "+ area(): double", kClassRow, 0, 26, 160, 26, "a")
        + vertex("o", "order1 : Order", class_box(4), 300, 200, 160, 60)
        + vertex("o1", "id = 7", kClassRow, 0, 26, 160, 26, "o"));
    ImportResult r = import_drawio(xml);
    ASSERT_EQ(r.model.elements.size(), 4u); // the rows are members, not elements
    const Element* order = cell(r.model, "c");
    ASSERT_NE(order, nullptr);
    EXPECT_EQ(order->kind, "uml:class");
    EXPECT_EQ(order->name, "Order");
    EXPECT_EQ(lines_in(*order, "attribute"),
        (std::vector<std::string> { "- id: UUID", "- placed: Date" }));
    EXPECT_EQ(lines_in(*order, "method"), (std::vector<std::string> { "+ place(): void" }));
    EXPECT_FALSE(order->shape); // the kind draws it

    const Element* gateway = cell(r.model, "i");
    ASSERT_NE(gateway, nullptr);
    EXPECT_EQ(gateway->kind, "uml:class"); // as PlantUML writes `class Gateway <<interface>>`
    EXPECT_EQ(gateway->name, "Gateway");
    EXPECT_EQ(gateway->classifiers, (std::vector<std::string> { "interface" }));
    EXPECT_FALSE(gateway->shape);
    EXPECT_EQ(lines_in(*gateway, "method"),
        (std::vector<std::string> { "+ charge(): bool" })); // no divider: '(' is a method

    EXPECT_EQ(cell(r.model, "a")->classifiers,
        (std::vector<std::string> { "abstract" })); // an italic header
    EXPECT_EQ(cell(r.model, "o")->kind, "uml:object");
    ASSERT_FALSE(r.report.notes.empty());
    EXPECT_NE(std::find(r.report.notes.begin(), r.report.notes.end(),
                  "4 shapes and 0 lines on UML pages were read as kinds of the uml library"),
        r.report.notes.end());
}

TEST(DrawioUml, LeavesListsPoolsAndKanbanColumnsAsTheyWere)
{
    // draw.io's List shape and a vertical pool have a class box's style; their items are no
    // members.
    const std::string xml = drawio_page(vertex("l", "To do", kClassBox, 0, 0, 160, 80)
        + vertex("l1", "Write tests", kClassRow, 0, 26, 160, 26, "l")
        + vertex("l2", "Ship it", kClassRow, 0, 52, 160, 26, "l")
        + vertex("m", "Hall", kClassBox, 200, 0, 160, 120)
        + vertex("m1", "Area: 3x3m", kClassRow, 0, 26, 160, 26, "m")
        + vertex("m2", "", kClassDivider, 0, 52, 160, 8, "m")
        + vertex("m3", "Topics (4)", kClassRow, 0, 60, 160, 26, "m")
        + vertex("t", "Team", kClassBox, 400, 0, 160, 80)
        + vertex("t1", "- Owner: Alice", kClassRow, 0, 26, 160, 26, "t")
        + vertex("t2", "- Due: Friday", kClassRow, 0, 52, 160, 26, "t")
        + vertex("n", "Total: 5", "rounded=0;fontStyle=4;", 600, 0, 80, 40)
        + vertex("c", "Remember", "shape=note;", 700, 0, 80, 40)
        + vertex("p", "Pool", "swimlane;horizontal=0;childLayout=stackLayout;", 0, 200, 400, 120)
        + vertex("s", "Step", "rounded=1;whiteSpace=wrap;", 40, 20, 120, 40, "p")
        + vertex("d", "", "rhombus;", 200, 20, 40, 40, "p")
        + vertex("k", "", "shape=component;", 500, 0, 80, 60)
        + edge("e", "", "endArrow=block;endFill=0;", "s", "d"));
    ImportResult r = import_drawio(xml);
    for (const auto& e : r.model.elements) {
        EXPECT_FALSE(e.kind.starts_with("uml:")) << e.id << " " << e.kind;
    }
    EXPECT_NE(cell(r.model, "l1"), nullptr); // the list's items stay elements
    EXPECT_TRUE(lines_in(*cell(r.model, "l"), "attribute").empty());
    EXPECT_NE(cell(r.model, "m1"), nullptr); // `name: value` and a divider alone make no class here
    EXPECT_NE(cell(r.model, "t1"), nullptr); // nor do bullets
    EXPECT_FALSE(line(r.model, "e")->kind);
    EXPECT_FALSE(r.model.libraries);
}

TEST(DrawioUml, NamesTheUmlKindOfDrawioShapes)
{
    const std::string xml
        = drawio_page(vertex("s", "", "ellipse;fillColor=strokeColor;", 0, 0, 30, 30)
            + vertex("st", "Idle", "shape=umlState;rounded=1;whiteSpace=wrap;", 100, 0, 120, 40)
            + vertex("h", "H", "ellipse;", 300, 0, 30, 30)
            + vertex("f", "", "ellipse;shape=endState;fillColor=strokeColor;", 400, 0, 30, 30)
            + vertex("d", "", "rhombus;", 500, 0, 30, 30)
            + vertex("p", "Pkg", "shape=folder;tabWidth=60;tabHeight=14;", 0, 200, 120, 80)
            + vertex("n", "Note", "shape=note2;size=12;", 200, 200, 120, 40)
            + vertex("z", "", "rounded=0;fillColor=#000000;", 400, 200, 0, 0)
            + vertex("x", "Big: x", "rounded=0;fontStyle=1e300;", 500, 200, 80, 40)
            + vertex("y", "Odd: y", "rounded=0;fontStyle=nan;", 600, 200, 80, 40)
            + vertex("u", "«unclosed", "shape=note2;", 700, 200, 80, 40)
            + edge("e1", "", "endArrow=open;endFill=0;", "s", "st")
            + edge("e2", "", "endArrow=open;endFill=0;", "st", "d")
            + edge("e3", "", "endArrow=open;endFill=0;", "d", "f"));
    ImportResult r = import_drawio(xml);
    EXPECT_EQ(cell(r.model, "s")->kind, "uml:initial");
    EXPECT_EQ(cell(r.model, "s")->id, "initial"); // named by its kind, not draw.io's `ellipse`
    EXPECT_EQ(cell(r.model, "st")->kind, "uml:state");
    EXPECT_EQ(cell(r.model, "h")->kind, "uml:shallowhistory");
    EXPECT_EQ(cell(r.model, "f")->kind, "uml:final");
    EXPECT_EQ(cell(r.model, "d")->kind, "uml:decision");
    const Model drawn = test::as_drawn(r.model);
    const Element* package = cell(drawn, "p");
    EXPECT_EQ(package->kind, "uml:package");
    EXPECT_EQ(package->shape, std::optional<std::string>("folder")); // draw.io's look stays
    EXPECT_EQ(cell(r.model, "n")->kind, "uml:comment");
    EXPECT_EQ(cell(drawn, "n")->shape, std::optional<std::string>("note"));
    EXPECT_FALSE(cell(r.model, "z")->kind.starts_with("uml:")); // no size: no bar
    EXPECT_FALSE(cell(r.model, "x")->kind.starts_with("uml:")); // fontStyle past int: no underline
    EXPECT_FALSE(cell(r.model, "y")->kind.starts_with("uml:"));
    const Element* unclosed = cell(r.model, "u");
    EXPECT_EQ(unclosed->name, "«unclosed");
    EXPECT_TRUE(unclosed->classifiers.empty());
    EXPECT_EQ(line(r.model, "e1")->kind, std::optional<std::string>("uml:transition"));
    expect_uml_library_kinds(r.model);
}

TEST(DrawioUml, LeavesAPageWithoutUmlAsItWas)
{
    const std::string xml = drawio_page(vertex("a", "", "ellipse;", 0, 0, 30, 30)
        + vertex("b", "Go?", "rhombus;", 100, 0, 60, 60)
        + vertex("c", "«JDBC»", "rounded=0;", 200, 0, 60, 60)
        + edge("e", "", "endArrow=block;endFill=0;", "a", "b"));
    ImportResult r = import_drawio(xml);
    for (const auto& e : r.model.elements) {
        EXPECT_FALSE(e.kind.starts_with("uml:")) << e.kind;
    }
    EXPECT_FALSE(line(r.model, "e")->kind);
    EXPECT_FALSE(r.model.libraries);
}

TEST(DrawioUml, CountsOnlyTheLinesOfUmlPagesInItsNote)
{
    const std::string plain = drawio_page(vertex("a", "A", "rounded=0;", 0, 0, 60, 40)
        + vertex("b", "B", "rounded=0;", 200, 0, 60, 40)
        + edge(
            "e", "«friend» owns", "endArrow=none;startArrow=diamondThin;startFill=1;", "a", "b"));
    ImportResult r = import_drawio(plain);
    for (const auto& n : r.report.notes) {
        EXPECT_EQ(n.find("on UML pages"), std::string::npos) << n;
    }
    const Relationship* kept = line(r.model, "e"); // off a UML page, a «keyword» stays label text
    ASSERT_NE(kept, nullptr);
    EXPECT_TRUE(kept->classifiers.empty());
    EXPECT_EQ(kept->label, std::optional<std::string>("«friend» owns"));
    const std::string uml = drawio_page(vertex("x", "Base", kClassBox, 0, 0, 120, 60)
        + vertex("x1", "+ id: int", kClassRow, 0, 26, 120, 26, "x")
        + vertex("z", "Api", kClassBox, 300, 0, 120, 60)
        + vertex("z1", "+ go()", kClassRow, 0, 26, 120, 26, "z")
        + edge(
            "own", "«friend» owns", "endArrow=none;startArrow=diamondThin;startFill=1;", "x", "z"));
    r = import_drawio(uml);
    const Relationship* own = line(r.model, "own");
    ASSERT_NE(own, nullptr);
    EXPECT_EQ(own->kind, std::optional<std::string>("uml:associates"));
    EXPECT_EQ(own->classifiers, (std::vector<std::string> { "friend" }));
    EXPECT_EQ(own->label, std::optional<std::string>("owns"));
}

TEST(DrawioUml, AttachesAClassToALineFromItsRow)
{
    const std::string xml = drawio_page(vertex("s", "Student", kClassBox, 0, 0, 120, 60)
        + vertex("s1", "+ id: int", kClassRow, 0, 26, 120, 26, "s")
        + vertex("c", "Course", kClassBox, 300, 0, 120, 60)
        + vertex("c1", "+ code: String", kClassRow, 0, 26, 120, 26, "c")
        + vertex("en", "Enrolment", kClassBox, 150, 150, 120, 60)
        + vertex("en1", "+ grade: int", kClassRow, 0, 26, 120, 26, "en")
        + vertex("au", "Audit", kClassBox, 300, 150, 120, 60)
        + vertex("au1", "+ log()", kClassRow, 0, 26, 120, 26, "au")
        + edge("link", "", "endArrow=none;dashed=1;html=1;", "en1", "e")
        + edge("dl", "", "endArrow=open;endFill=0;dashed=1;", "au", "e")
        + edge("e", "", "endArrow=none;startArrow=diamondThin;startFill=0;", "s", "c"));
    ImportResult r = import_drawio(xml);
    for (const auto& d : r.report.dropped) {
        ADD_FAILURE() << d.message;
    }
    const Relationship* e = line(r.model, "e");
    ASSERT_NE(e, nullptr);
    EXPECT_EQ(e->kind, std::optional<std::string>("uml:associates"));
    // Drawn from a row, the link still puts the class on the line: an association class.
    EXPECT_EQ(cell(r.model, "en")->on_relationship, std::optional<std::string>(e->id));
    // A line on the line has a kind from its own drawing; its line end names no element kind.
    const Relationship* dl = line(r.model, "dl");
    ASSERT_NE(dl, nullptr);
    EXPECT_EQ(dl->target.relationship, std::optional<std::string>(e->id));
    EXPECT_EQ(dl->kind, std::optional<std::string>("uml:depends"));
}

TEST(DrawioUml, NamesTheUmlKindOfALineFromItsEndsAndKeyword)
{
    const std::string xml = drawio_page(
        vertex("a", "Actor", "shape=umlActor;verticalLabelPosition=bottom;", 0, 0, 30, 60)
        + vertex("u", "Buy", "ellipse;whiteSpace=wrap;", 200, 0, 120, 60)
        + vertex("v", "Pay", "ellipse;whiteSpace=wrap;", 400, 0, 120, 60)
        + vertex("x", "Base", kClassBox, 0, 200, 120, 60)
        + vertex("x1", "+ id: int", kClassRow, 0, 26, 120, 26, "x")
        + vertex("y", "Sub", kClassBox, 200, 200, 120, 60)
        + vertex("y1", "+ id: int", kClassRow, 0, 26, 120, 26, "y")
        + vertex("z", "Api", kClassBox, 400, 200, 120, 60)
        + vertex("z1", "+ go()", kClassRow, 0, 26, 120, 26, "z")
        + edge("inc", "«include»", "endArrow=open;endFill=0;dashed=1;", "u", "v")
        + edge("ext", "&lt;&lt;extend&gt;&gt; when paid", "endArrow=open;endFill=0;dashed=1;", "v",
            "u")
        + edge("gen", "", "endArrow=block;endFill=0;", "y", "x")
        + edge("rea", "", "endArrow=block;endFill=0;dashed=1;", "y", "z")
        + edge("own", "", "endArrow=none;startArrow=diamondThin;startFill=1;", "x", "z")
        + edge("dep", "«create»", "endArrow=open;endFill=0;dashed=1;", "x", "y")
        + edge("acc", "«access»", "endArrow=open;endFill=0;dashed=1;", "y", "z")
        + "<mxCell id=\"row\" style=\"endArrow=block;endFill=0;exitX=1;exitY=0.5;\" edge=\"1\" "
          "parent=\"1\" source=\"z1\" "
          "target=\"x\"><mxGeometry relative=\"1\" as=\"geometry\"/></mxCell>");
    ImportResult r = import_drawio(xml);
    EXPECT_EQ(cell(r.model, "a")->kind, "uml:actor");
    EXPECT_EQ(cell(r.model, "u")->kind, "uml:usecase");
    const Relationship* inc = line(r.model, "inc");
    EXPECT_EQ(inc->kind, std::optional<std::string>("uml:includes"));
    EXPECT_TRUE(inc->classifiers.empty()); // the kind draws «include»
    EXPECT_FALSE(inc->label);
    EXPECT_FALSE(inc->style && inc->style->find("labelAt"));
    const Relationship* ext = line(r.model, "ext");
    EXPECT_EQ(ext->kind, std::optional<std::string>("uml:extends"));
    EXPECT_EQ(ext->label, std::optional<std::string>("when paid"));
    EXPECT_EQ(line(r.model, "gen")->kind, std::optional<std::string>("uml:inherits"));
    EXPECT_EQ(line(r.model, "rea")->kind, std::optional<std::string>("uml:realizes"));
    const Relationship* own = line(r.model, "own"); // an association: its diamond is its end's
    ASSERT_NE(own, nullptr);
    EXPECT_FALSE(own->bidirectional);
    EXPECT_FALSE(own->style && own->style->find("startArrow"));
    EXPECT_EQ(own->kind, std::optional<std::string>("uml:associates"));
    EXPECT_EQ(own->source_end.aggregation, Aggregation::Composite);
    const Relationship* dep = line(r.model, "dep");
    EXPECT_EQ(dep->kind, std::optional<std::string>("uml:depends"));
    EXPECT_EQ(dep->classifiers, (std::vector<std::string> { "create" }));
    const Relationship* acc
        = line(r.model, "acc"); // a private import: drawn «access», not «import»
    EXPECT_EQ(acc->kind, std::optional<std::string>("uml:depends"));
    EXPECT_EQ(acc->classifiers, (std::vector<std::string> { "access" }));
    expect_uml_library_kinds(r.model);
    // A line drawn from a row leaves its class; the row's exit point is not the box's.
    const Relationship* from_row = line(r.model, "row");
    ASSERT_NE(from_row, nullptr);
    EXPECT_EQ(from_row->source.element, cell(r.model, "z")->id);
    EXPECT_EQ(from_row->kind, std::optional<std::string>("uml:inherits"));
    for (const auto& h : r.model.views.begin()->hints) {
        if (const auto* route = std::get_if<RouteHint>(&h);
            route && route->relationship == from_row->id) {
            EXPECT_FALSE(route->exit) << "exit kept from the row";
        }
    }
}

TEST(DrawioUml, ExportsMembersAsClassBoxRowsAndReadsThemBack)
{
    auto doc = dsl::parse(R"(import "uml" as uml
kind instance = uml:object {}
kind service = uml:component {
  compartment attribute
}
model {
  svc = service "Svc" attribute "x: int"
  Order = uml:class "Order" attribute "- id: UUID" method "+ place(): void"
  inst = instance "inst : Order" slot "id = 8"
  Gateway = uml:class "Gateway" classifier "interface" method "+ charge(): bool"
  Status = uml:enumeration "Status" literal "PAID"
  Shape = uml:class "Shape" classifier "abstract" method "+ area(): double"
  order1 = uml:object "order1 : Order" slot "id = 7"
  Order_m1 = uml:class "Other" attribute "x: List<int>"
  Repo = uml:class "Repo" classifier "entity" classifier "Java" attribute "- id: UUID"
}
view v {
  include *
}
)");
    ASSERT_TRUE(doc.diagnostics.empty()) << doc.diagnostics.front().message;
    auto v = dd::test::ok(resolve_view(doc.model, "v"));
    auto g = dd::test::ok(layout(v, create_measure()));
    const std::string drawio = export_drawio(doc.model, { DrawioPage { "v", g.nodes, g.edges } });
    EXPECT_NE(drawio.find("childLayout=stackLayout"), std::string::npos) << drawio;
    EXPECT_NE(drawio.find("line;"), std::string::npos) << drawio; // the divider before the methods
    // Every cell id is written once, though a row's id is another element's.
    std::set<std::string> ids;
    for (std::size_t at = drawio.find(" id=\""); at != std::string::npos;
        at = drawio.find(" id=\"", at + 1)) {
        const std::size_t from = at + 5;
        EXPECT_TRUE(ids.insert(drawio.substr(from, drawio.find('"', from) - from)).second)
            << drawio;
    }
    ImportResult again = import_drawio(drawio);
    ASSERT_EQ(again.model.elements.size(), 9u) << drawio;
    auto named = [&](const std::string& name) -> const Element& {
        for (const auto& e : again.model.elements) {
            if (e.name == name) {
                return e;
            }
        }
        ADD_FAILURE() << "no " << name;
        return *again.model.elements.begin();
    };
    const Element& order = named("Order");
    EXPECT_EQ(order.kind, "uml:class");
    EXPECT_EQ(lines_in(order, "attribute"), (std::vector<std::string> { "- id: UUID" }));
    EXPECT_EQ(lines_in(order, "method"), (std::vector<std::string> { "+ place(): void" }));
    EXPECT_EQ(named("Gateway").kind, "uml:class");
    EXPECT_EQ(
        lines_in(named("Gateway"), "method"), (std::vector<std::string> { "+ charge(): bool" }));
    EXPECT_EQ(named("Gateway").classifiers, (std::vector<std::string> { "interface" }));
    EXPECT_EQ(
        named("Status").kind, "uml:enumeration"); // «enumeration» is the kind's, not a classifier
    EXPECT_TRUE(named("Status").classifiers.empty());
    EXPECT_EQ(lines_in(named("Status"), "literal"),
        (std::vector<std::string> { "PAID" })); // the compartments it has
    const Element& repo = named("Repo");
    EXPECT_EQ(repo.id, "Repo");
    EXPECT_EQ(repo.classifiers, (std::vector<std::string> { "entity", "Java" }));
    EXPECT_EQ(named("Shape").classifiers, (std::vector<std::string> { "abstract" }));
    EXPECT_EQ(named("order1 : Order").kind, "uml:object");
    EXPECT_EQ(lines_in(named("order1 : Order"), "slot"), (std::vector<std::string> { "id = 7" }));
    // A kind of the document's own is drawn as the uml kind it is built on, with its slots.
    EXPECT_EQ(lines_in(named("inst : Order"), "slot"), (std::vector<std::string> { "id = 8" }));
    // A kind of its own over a uml kind without rows exports its attributes as any kind does.
    EXPECT_NE(drawio.find("x: int"), std::string::npos) << drawio;
    EXPECT_EQ(lines_in(named("Other"), "attribute"), (std::vector<std::string> { "x: List<int>" }));
}

TEST(DrawioUml, ExportsAComponentsInterfaceListsAndReadsThemBack)
{
    auto doc = dsl::parse(R"(import "uml"
kind service = uml:component {}
model {
  shop = uml:component "Shop" classifier "Go"
    provided "IOrders"
    provided "required interfaces"
    required "IPayment"
    required "IStock" {
    http = port "http"
  }
  till = service "Till" required "IOrders"
  bank = uml:component "Bank" provided "IPayment"
  plain = uml:component "Plain"
  outer = uml:component "Outer" provided "IOuter" {
    inner = uml:component "Inner"
  }
  till -> shop.http
}
view v {
  include *
}
)");
    ASSERT_TRUE(doc.diagnostics.empty()) << doc.diagnostics.front().message;
    auto view = dd::test::ok(resolve_view(doc.model, "v"));
    auto g = dd::test::ok(layout(view, create_measure()));
    std::vector<std::string> notes;
    const std::string drawio
        = export_drawio(doc.model, { DrawioPage { "v", g.nodes, g.edges } }, { }, &notes);
    ImportResult again = import_drawio(drawio);
    auto named = [&](const std::string& name) -> const Element& {
        for (const auto& e : again.model.elements) {
            if (e.name == name) {
                return e;
            }
        }
        ADD_FAILURE() << "no " << name << "\n" << drawio;
        return *again.model.elements.begin();
    };
    const Element& shop = named("Shop");
    EXPECT_EQ(shop.kind, "uml:component") << drawio;
    EXPECT_EQ(shop.classifiers, (std::vector<std::string> { "Go" }));
    EXPECT_EQ(lines_in(shop, "provided"),
        (std::vector<std::string> { "IOrders", "required interfaces" }));
    EXPECT_EQ(lines_in(shop, "required"), (std::vector<std::string> { "IPayment", "IStock" }));
    EXPECT_EQ(named("Till").kind, "uml:component");
    EXPECT_TRUE(lines_in(named("Till"), "provided").empty());
    EXPECT_EQ(lines_in(named("Till"), "required"), (std::vector<std::string> { "IOrders" }));
    EXPECT_EQ(lines_in(named("Bank"), "provided"), (std::vector<std::string> { "IPayment" }));
    // A port beside its component's class box is still the component's.
    EXPECT_EQ(named("http").kind, "port") << drawio;
    EXPECT_EQ(named("http").parent, shop.id) << drawio;
    ASSERT_EQ(again.model.relationships.size(), 1U);
    EXPECT_EQ(again.model.relationships.begin()->target.element, named("http").id);
    // One that holds another stays the box around it, without its list, which the export says.
    EXPECT_EQ(named("Inner").parent, named("Outer").id) << drawio;
    EXPECT_EQ(drawio.find("IOuter"), std::string::npos) << drawio;
    ASSERT_EQ(notes.size(), 1U);
    EXPECT_NE(notes[0].find("view \"v\""), std::string::npos) << notes[0];
    EXPECT_NE(notes[0].find("\"Outer\""), std::string::npos) << notes[0];
    // The file read back is written the same way: the lists keep their headings.
    auto view2 = dd::test::ok(resolve_view(again.model, again.model.views.keys().front()));
    auto g2 = dd::test::ok(layout(view2, create_measure()));
    const ImportResult third = import_drawio(export_drawio(
        again.model, { DrawioPage { again.model.views.keys().front(), g2.nodes, g2.edges } }));
    const auto back = std::ranges::find(third.model.elements, "Shop", &Element::name);
    ASSERT_NE(back, third.model.elements.end());
    EXPECT_EQ(back->kind, "uml:component");
    EXPECT_EQ(back->compartments, shop.compartments);
}

TEST(DrawioUml, TheInterfaceListsAreTheManifests)
{
    const Json* component = library::builtin_bundle("uml")->get("kinds")->get("component");
    const auto& lists = component->get("compartments")->as_array();
    ASSERT_EQ(lists.size(), 2U);
    EXPECT_EQ(lists[0].get("name")->as_string(), drawio_uml::kInterfaceLists.attributes);
    EXPECT_EQ(lists[0].get("title")->as_string(), drawio_uml::kProvidedHeading);
    EXPECT_EQ(lists[1].get("name")->as_string(), drawio_uml::kInterfaceLists.operations);
    EXPECT_EQ(lists[1].get("title")->as_string(), drawio_uml::kRequiredHeading);
}

// Lists written on a component imported from draw.io's component shape, which has no room for them.
TEST(DrawioUml, ExportsTheListsOfAnImportedComponentShape)
{
    const ImportResult shape = import_drawio(drawio_page(
        vertex("b", "«component»&lt;br&gt;Billing", "shape=component;html=1;", 0, 0, 120, 60)));
    Model model = shape.model;
    Element billing = *model.elements.begin();
    ASSERT_EQ(billing.kind, "uml:component");
    ASSERT_TRUE(billing.properties.find("drawio.style"));
    billing.set_compartment_lines("provided", { "IBilling" });
    model.elements.set(billing.id, billing);
    const std::string view_id = model.views.keys().front();
    auto view = dd::test::ok(resolve_view(model, view_id));
    auto g = dd::test::ok(layout(view, create_measure()));
    const ImportResult again
        = import_drawio(export_drawio(model, { DrawioPage { view_id, g.nodes, g.edges } }));
    ASSERT_EQ(again.model.elements.size(), 1U);
    EXPECT_EQ(again.model.elements.begin()->name, "Billing");
    EXPECT_EQ(again.model.elements.begin()->kind, "uml:component");
    EXPECT_EQ(lines_in(*again.model.elements.begin(), "provided"),
        (std::vector<std::string> { "IBilling" }));
}

// A named square is a port on a component's edge, and a badge on any other shape's.
TEST(DrawioUml, ReadsANamedSquareAsAPortOfAComponentOnly)
{
    const ImportResult r = import_drawio(
        drawio_page(vertex("shop", "«component»&lt;br&gt;Shop", "html=1;", 0, 0, 120, 60)
            + vertex("api", "api", "rounded=0;", 113, 20, 14, 14)
            + vertex("till", "«component»&lt;br&gt;Till", kClassBox + "html=1;", 0, 200, 120, 60)
            + vertex("till1", "+ id: UUID", kClassRow, 0, 26, 120, 26, "till")
            + vertex("out", "out", "rounded=0;", 113, 220, 14, 14)
            + vertex("box", "Box", "rounded=0;", 300, 0, 120, 60)
            + vertex("badge", "1", "rounded=0;", 292, -8, 16, 16)));
    const Element* api = cell(r.model, "api");
    const Element* badge = cell(r.model, "badge");
    ASSERT_TRUE(api && badge);
    EXPECT_EQ(api->kind, "port");
    EXPECT_EQ(api->name, "api");
    EXPECT_EQ(api->parent, cell(r.model, "shop")->id);
    EXPECT_EQ(cell(r.model, "out")->kind, "port"); // on a class box headed «component»
    EXPECT_EQ(cell(r.model, "out")->parent, cell(r.model, "till")->id);
    EXPECT_NE(badge->kind, "port");
    EXPECT_FALSE(badge->parent);
}

// draw.io's own class box headed «component» holds attributes, so it stays a class.
TEST(DrawioUml, LeavesAComponentClassBoxOfMembersAClass)
{
    const auto box = drawio_uml::class_box(
        "«component»\nShop", { { "+ id: UUID" }, { "", true }, { "provided interfaces" } }, 0);
    ASSERT_TRUE(box);
    EXPECT_EQ(box->kind.kind, "class");
    EXPECT_EQ(box->attributes, (std::vector<std::string> { "+ id: UUID" }));
    EXPECT_EQ(box->methods, (std::vector<std::string> { "provided interfaces" }));
}

TEST(DrawioUml, ReadsBallsAndSocketsAsInterfacesProvidedAndRequired)
{
    // A ball in a socket turned to face down (south): its ball is on top. Lines drawn either way.
    const std::string xml = drawio_page(vertex("shop", "Shop", "shape=component;", 0, 200, 120, 60)
        + vertex("bank", "Bank", "shape=component;", 0, 0, 120, 60)
        + vertex("pay", "Pay", "shape=providedRequiredInterface;direction=south;", 50, 120, 20, 20)
        + vertex("log", "Log", "shape=requiredInterface;", 300, 220, 10, 20)
        + vertex("audit", "Audit", "shape=lollipop;", 300, 0, 30, 10)
        + edge("e1", "", "endArrow=none;", "pay", "bank")
        + edge("e2", "", "endArrow=none;", "shop", "pay")
        + edge("e3", "", "endArrow=none;", "shop", "log")
        + edge("e4", "", "endArrow=none;", "audit", "bank"));
    ImportResult r = import_drawio(xml);
    for (const char* id : { "pay", "log", "audit" }) {
        EXPECT_EQ(cell(r.model, id)->kind, "uml:interface") << id;
    }
    std::vector<std::string> lines;
    for (const auto& rel : r.model.relationships) {
        lines.push_back(
            cell(r.model, *r.model.elements.find(rel.source.element)->properties.find("drawio.id"))
                ->name
            + " " + rel.kind.value_or("") + " " + r.model.elements.find(rel.target.element)->name);
    }
    EXPECT_EQ(lines,
        (std::vector<std::string> { "Bank uml:provides Pay", "Shop uml:requires Pay",
            "Shop uml:requires Log", "Bank uml:provides Audit" }));
    // A socket alone is drawn in half the box round its ball: the interface is that whole box.
    const std::string text = dsl::print(r.model);
    EXPECT_NE(text.find("pin Log at 290, 220 size 20, 20"), std::string::npos) << text;
}

TEST(DrawioUml, ReadsALineWithMarksToABallByItsMarks)
{
    // Only a plain line takes its kind from the shape: a dashed «use» or a socket end says its own.
    const std::string xml = drawio_page(vertex("shop", "Shop", "shape=component;", 0, 0, 120, 60)
        + vertex("pay", "Pay", "shape=lollipop;", 300, 0, 30, 10)
        + vertex("log", "Log", "shape=requiredInterface;flipH=1;", 300, 100, 10, 20)
        + edge("e1", "&lt;&lt;use&gt;&gt;", "endArrow=open;dashed=1;", "shop", "pay")
        + edge("e2", "", "endArrow=halfCircle;", "shop", "pay"));
    ImportResult r = import_drawio(xml);
    std::vector<std::string> kinds;
    for (const auto& rel : r.model.relationships) {
        kinds.push_back(rel.kind.value_or("-"));
    }
    ASSERT_EQ(kinds.size(), 2u);
    EXPECT_NE(kinds[0], "uml:provides");
    EXPECT_EQ(kinds[1], "uml:requires");
    // A socket mirrored to face west is widened eastwards, round the ball it opens to.
    const std::string text = dsl::print(r.model);
    EXPECT_NE(text.find("pin Log at 300, 100 size 20, 20"), std::string::npos) << text;
}

TEST(DrawioUml, ExportsBallsAndSocketsAsDrawioDrawsThemAndReadsThemBack)
{
    auto doc = dsl::parse(R"(import "uml"
model {
  Shop = uml:component
  Bank = uml:component
  Pay = uml:interface
  Log = uml:interface
  Audit = uml:interface
  Bank -[uml:provides]-> Pay
  Shop -[uml:requires]-> Pay
  Shop -[uml:requires]-> Log
  Bank -[uml:provides]-> Audit
}
view v {
  include *
  layout fixed
  pin Bank at 0, 0 size 120, 60
  pin Shop at 0, 200 size 120, 60
  pin Pay at 48, 118 size 24, 24
  pin Log at 300, 218 size 24, 24
  pin Audit at 300, 18 size 24, 24
}
)");
    ASSERT_TRUE(doc.diagnostics.empty()) << doc.diagnostics.front().message;
    auto g = dd::test::layout_with_libraries(doc.model, "v");
    const std::string drawio = export_drawio(
        doc.model, { DrawioPage { "v", g.nodes, g.edges } }, dd::test::builtin_art(doc.model));
    auto cell_style = [&](const std::string& id) {
        const std::size_t at = drawio.find("<mxCell id=\"" + id + "\"");
        const std::size_t from = drawio.find("style=\"", at) + 7;
        return drawio.substr(from, drawio.find('"', from) - from);
    };
    // The ball is towards Bank, above it; the socket's back towards Shop, below.
    EXPECT_TRUE(cell_style("Pay").starts_with("shape=providedRequiredInterface;direction=south;"))
        << drawio;
    EXPECT_TRUE(cell_style("Log").starts_with("shape=requiredInterface;direction=west;")) << drawio;
    EXPECT_TRUE(cell_style("Audit").starts_with("shape=lollipop;size=24;")) << drawio;
    // Its lines are plain, as a view draws them.
    for (const char* line : { "Shop-&gt;Pay", "Shop-&gt;Log", "Bank-&gt;Pay" }) {
        const std::string style = cell_style(line);
        EXPECT_NE(style.find("endArrow=none;"), std::string::npos) << style;
        EXPECT_EQ(style.find("dashed=1"), std::string::npos) << style;
    }
    ImportResult again = import_drawio(drawio);
    std::vector<std::string> lines;
    for (const auto& rel : again.model.relationships) {
        lines.push_back(
            rel.source.element + " " + rel.kind.value_or("") + " " + rel.target.element);
    }
    EXPECT_EQ(lines,
        (std::vector<std::string> { "Bank uml:provides Pay", "Shop uml:requires Pay",
            "Shop uml:requires Log", "Bank uml:provides Audit" }));
    for (const char* id : { "Pay", "Log", "Audit" }) {
        EXPECT_EQ(again.model.elements.find(id)->kind, "uml:interface") << id;
    }
    const std::string text = dsl::print(again.model);
    EXPECT_NE(text.find("pin Log at 300, 218 size 24, 24"), std::string::npos) << text;
}

TEST(DrawioUml, ExportsALineToABallThatItsSideMisreadsWithItsMark)
{
    // Bank provides Pay from the socket's side, which reads as requiring it, so its line ends in a
    // hollow ball; Till's «card» line ends in a socket, since a line with a keyword is no plain
    // line. Each reads back as it was, its mark no look of its own.
    auto doc = dsl::parse(R"(import "uml"
model {
  Shop = uml:component
  Bank = uml:component
  Till = uml:component
  Pay = uml:interface
  Bank -[uml:provides]-> Pay
  Shop -[uml:requires]-> Pay
  Till -[uml:requires]-> Pay classifier "card"
}
view v {
  include *
  layout fixed
  pin Bank at 200, 100 size 120, 60
  pin Till at 140, 200 size 120, 60
  pin Shop at 0, 200 size 120, 60
  pin Pay at 48, 118 size 24, 24
}
)");
    ASSERT_TRUE(doc.diagnostics.empty()) << doc.diagnostics.front().message;
    auto g = dd::test::layout_with_libraries(doc.model, "v");
    const std::string drawio = export_drawio(
        doc.model, { DrawioPage { "v", g.nodes, g.edges } }, dd::test::builtin_art(doc.model));
    EXPECT_NE(drawio.find("endArrow=oval;endFill=0;"), std::string::npos) << drawio;
    EXPECT_NE(drawio.find("endArrow=halfCircle;"), std::string::npos) << drawio;
    ImportResult again = import_drawio(drawio);
    std::vector<std::string> lines;
    for (const auto& rel : again.model.relationships) {
        lines.push_back(
            rel.source.element + " " + rel.kind.value_or("") + " " + rel.target.element);
        const std::string* end = rel.style ? rel.style->find("endArrow") : nullptr;
        EXPECT_TRUE(!end || *end == "none") << rel.source.element << " " << *end;
        if (rel.source.element == "Till") {
            EXPECT_EQ(rel.classifiers, (std::vector<std::string> { "card" }));
        }
    }
    EXPECT_EQ(lines,
        (std::vector<std::string> {
            "Bank uml:provides Pay", "Shop uml:requires Pay", "Till uml:requires Pay" }))
        << drawio;
}

TEST(DrawioUml, WritesAClassBoxHeaderAsItsStyleReadsLabels)
{
    // An imported box with a plain-text label: its header goes back as text, not as HTML.
    const std::string xml
        = drawio_page(vertex("g", "«interface»&#xa;Gateway &amp; Co", kClassBox, 0, 0, 160, 60)
            + vertex("g1", "+ charge(): bool", kClassRow, 0, 26, 160, 26, "g"));
    ImportResult r = import_drawio(xml);
    auto v = dd::test::ok(resolve_view(r.model, "Main"));
    auto g = dd::test::ok(layout(v, create_measure()));
    const std::string drawio = export_drawio(r.model, { DrawioPage { "Main", g.nodes, g.edges } });
    EXPECT_EQ(drawio.find("&lt;br&gt;"), std::string::npos) << drawio;
    ImportResult again = import_drawio(drawio);
    ASSERT_EQ(again.model.elements.size(), 1u) << drawio;
    EXPECT_EQ(again.model.elements.begin()->name, "Gateway & Co");
}

TEST(DrawioUml, DropsTheFontStylesOfTheKeywordLine)
{
    const std::string xml = drawio_page(
        vertex("d", "«device»&lt;br&gt;&lt;b&gt;Srv&lt;/b&gt;&lt;br&gt;&lt;i&gt;Linux&lt;/i&gt;",
            "shape=cube;html=1;", 0, 0, 120, 80)
        + vertex("i", "&lt;i&gt;«interface»&lt;/i&gt; &lt;b&gt;Foo&lt;/b&gt;", "rounded=0;html=1;",
            200, 0, 120, 60));
    ImportResult r = import_drawio(xml);
    const Model drawn = test::as_drawn(r.model);
    const Element* device = cell(drawn, "d");
    ASSERT_TRUE(device && device->style);
    EXPECT_EQ(device->kind, "uml:device");
    EXPECT_EQ(device->name, "Srv\nLinux");
    ASSERT_NE(device->style->find("lineFontStyles"), nullptr);
    EXPECT_EQ(*device->style->find("lineFontStyles"), "1,2");
    const Element* foo = cell(drawn, "i");
    ASSERT_TRUE(foo);
    EXPECT_EQ(foo->name, "Foo");
    EXPECT_FALSE(foo->style && foo->style->find("fontRuns")); // they counted the keyword's letters
}

// A pin is a child of the action it is drawn on the edge of, whether draw.io has it in the action's
// cell or beside it; one on no edge is a plain shape. (`order` is a keyword: its id is `order_`.)
TEST(DrawioUml, PinsAreThePortsOfTheShapeTheyAreDrawnOn)
{
    const char* const kPin = "shape=mxgraph.uml25.inputPin;html=1;";
    const ImportResult r = import_drawio(drawio_page(vertex("pin1", "order", kPin, 92, 120, 16, 16)
        + vertex("act", "Ship", "shape=mxgraph.uml25.action;html=1;", 100, 100, 140, 60)
        + vertex("pin2", "parcel", std::string(kPin) + "flipH=1;", 240, 120, 16, 16)
        + vertex("pin3", "stray", kPin, 600, 400, 16, 16)
        + vertex("next", "Bill", "shape=mxgraph.uml25.action;html=1;", 400, 100, 140, 60)
        + edge("e", "", "endArrow=open;", "pin2", "next")));
    const Element* order = r.model.elements.find("Ship.order_");
    const Element* parcel = r.model.elements.find("Ship.parcel");
    const Element* stray = r.model.elements.find("stray");
    ASSERT_TRUE(order && parcel && stray) << dsl::print(r.model);
    EXPECT_EQ(order->kind, "uml:inputpin");
    EXPECT_EQ(parcel->kind, "uml:outputpin");
    EXPECT_EQ(stray->kind, "process");
    EXPECT_TRUE(std::ranges::any_of(r.report.notes, [](const std::string& note) {
        return note.find("sit on no shape's edge") != std::string::npos;
    }));
    // What it wrote reads back without an error.
    for (const auto& d : dsl::parse(dsl::print(r.model)).diagnostics) {
        EXPECT_NE(d.severity, dsl::Severity::Error) << d.message;
    }
}

// draw.io's other ways to put a port on a shape, and the ones that are no port.
TEST(DrawioUml, PortsInTheirShapesCellAndPointsOnAState)
{
    const char* const kPin = "shape=mxgraph.uml25.inputPin;html=1;verticalLabelPosition=bottom;"
                             "verticalAlign=top;align=left;spacingLeft=2;";
    const std::string relative = "<mxCell id=\"rel\" value=\"rel\" style=\"" + std::string(kPin)
        + "\" vertex=\"1\" parent=\"act\"><mxGeometry y=\"0.5\" width=\"16\" height=\"16\" "
          "relative=\"1\" as=\"geometry\"><mxPoint x=\"-8\" y=\"-8\" as=\"offset\"/>"
          "</mxGeometry></mxCell>";
    const ImportResult pins = import_drawio(
        drawio_page(vertex("act", "Ship", "shape=mxgraph.uml25.action;html=1;", 100, 100, 140, 60)
            + relative + vertex("inner", "inner", kPin, 132, 20, 16, 16, "act")
            + vertex("full", "full", kPin, 92, 100, 16, 16)
            + vertex("held", "held", "rounded=0;", 2, 2, 4, 4, "full")));
    ASSERT_TRUE(pins.model.elements.find("Ship.rel")) << dsl::print(pins.model);
    EXPECT_EQ(pins.model.elements.find("Ship.rel")->kind, "uml:inputpin");
    EXPECT_TRUE(dsl::print(pins.model).find("pin Ship.rel at ") != std::string::npos);
    ASSERT_TRUE(pins.model.elements.find("Ship.inner")) << dsl::print(pins.model);
    // One that holds a shape cannot be a port.
    ASSERT_TRUE(pins.model.elements.find("full")) << dsl::print(pins.model);
    EXPECT_EQ(pins.model.elements.find("full")->kind, "process");

    const ImportResult points = import_drawio(
        drawio_page(vertex("s", "Idle", "shape=umlState;rounded=1;", 100, 100, 140, 80)
            + vertex("on", "", "ellipse;html=1;", 92, 130, 16, 16)
            + vertex("off", "off", "shape=sumEllipse;html=1;", 232, 130, 16, 16)));
    std::set<std::string> kinds;
    for (const auto& e : points.model.elements) {
        if (e.parent == "Idle") {
            kinds.insert(e.kind);
        }
    }
    EXPECT_EQ(kinds, (std::set<std::string> { "uml:entrypoint", "uml:exitpoint" }))
        << dsl::print(points.model);
    for (const ImportResult* r : { &pins, &points }) {
        for (const auto& d : dsl::parse(dsl::print(r->model)).diagnostics) {
            ADD_FAILURE() << d.message;
        }
    }
}

TEST(DrawioUml, ReadsComponentTemplatePortsAndJointsAsPortsAndInterfaces)
{
    // draw.io's component templates draw a port as an empty square beside its component, and a ball
    // and socket by the ends of two lines at an unpainted circle.
    const char* const kJoint = "ellipse;fillColor=none;strokeColor=none;perimeter=centerPerimeter;"
                               "verticalLabelPosition=top;verticalAlign=bottom;";
    const std::string cells
        = vertex("o", "«component»&lt;br&gt;Order", "html=1;", 100, 100, 140, 60)
        + vertex("c", "«component»&lt;br&gt;Customer", "html=1;", 400, 100, 140, 60)
        + vertex("po", "", "html=1;rounded=0;", 232.5, 120, 15, 15)
        + vertex("pc", "", "html=1;rounded=0;", 385, 120, 15, 15)
        + vertex("ps", "", "html=1;rounded=0;", 85, 120, 15, 15)
        + vertex("person", "Person", kJoint, 320, 122.5, 10, 10)
        + vertex("ball", "Orders", "ellipse;fillColor=none;", 20, 123.5, 8, 8)
        + vertex("away", "", "html=1;rounded=0;", 300, 300, 15, 15)
        + vertex("wide", "", "html=1;rounded=0;", 240, 145, 20, 8)
        + vertex("icon", "", "shape=module;jettyWidth=8;jettyHeight=4;", 217, 107, 20, 20)
        + vertex("hidden", "", kJoint, 300, 400, 10, 10)
        + edge("req", "", "endArrow=halfCircle;endFill=0;", "po", "person")
        + edge("prov", "", "endArrow=oval;endFill=0;", "pc", "person")
        + edge("stick", "", "endArrow=none;", "ps", "ball")
        + edge("dash", "", "endArrow=none;dashed=1;", "away", "hidden");
    const ImportResult r = import_drawio(drawio_page(cells));
    const std::string text = dsl::print(r.model);
    for (const auto& [id, owner] :
        { std::pair { "po", "Order" }, std::pair { "pc", "Customer" }, { "ps", "Order" } }) {
        EXPECT_EQ(cell(r.model, id)->kind, "port") << text;
        EXPECT_EQ(cell(r.model, id)->parent, owner) << text;
        EXPECT_EQ(cell(r.model, id)->name, "") << text;
    }
    for (const char* id : { "person", "ball" }) {
        EXPECT_EQ(cell(r.model, id)->kind, "uml:interface") << text;
        EXPECT_FALSE(cell(r.model, id)->shape) << text; // its kind draws it
    }
    // On no edge, not square, or an invisible circle that no ball or socket ends at.
    for (const char* id : { "away", "wide", "hidden" }) {
        EXPECT_EQ(cell(r.model, id)->kind, "process") << id << text;
    }
    EXPECT_EQ(line(r.model, "req")->kind, "uml:requires") << text;
    EXPECT_EQ(line(r.model, "prov")->kind, "uml:provides") << text;
    EXPECT_EQ(line(r.model, "stick")->kind, "uml:provides") << text;
    for (const auto& d : dsl::parse(text).diagnostics) {
        ADD_FAILURE() << d.message;
    }
    // draw.io draws the ball and the socket by the lines' ends, so they go back with them.
    const std::string page = r.model.views.begin()->id;
    const Geometry g = test::layout_with_libraries(r.model, page);
    const std::string back = export_drawio(r.model, { DrawioPage { page, g.nodes, g.edges } });
    EXPECT_NE(back.find("endArrow=halfCircle"), std::string::npos) << back;
    EXPECT_NE(back.find("endArrow=oval"), std::string::npos) << back;
    // Drawn, the joint is one ball in a socket, whatever draw.io's circle was painted.
    const std::string svg = test::render_with_libraries(r.model, page);
    EXPECT_NE(svg.find("dd-socket"), std::string::npos) << svg;
    EXPECT_EQ(svg.find("marker-end"), std::string::npos) << svg;

    // Each line looks its interface up once, however long the style it kept (Cost).
    std::string many
        = "import \"uml\"\nmodel {\n  x = uml:interface \"X\" prop \"drawio.style\" \"ellipse;";
    for (int i = 0; i < 4000; ++i) {
        many += "k" + std::to_string(i) + "=1;";
    }
    many += "\"\n";
    for (int i = 0; i < 300; ++i) {
        many += "  a" + std::to_string(i) + " = system\n";
    }
    for (int i = 0; i < 300; ++i) {
        many += "  a" + std::to_string(i) + " -[uml:requires]-> x\n";
    }
    const Model fan = dsl::parse(many + "}\nview v {\n  include *\n}\n").model;
    const Geometry laid = test::layout_with_libraries(fan, "v");
    const std::string exported = export_drawio(fan, { DrawioPage { "v", laid.nodes, laid.edges } });
    std::size_t sockets = 0;
    for (auto at = exported.find("endArrow=halfCircle"); at != std::string::npos;
        at = exported.find("endArrow=halfCircle", at + 1)) {
        ++sockets;
    }
    EXPECT_EQ(sockets, 300u);

    // Without a component the same small shapes are plain ones.
    const ImportResult plain = import_drawio(
        drawio_page(vertex("o", "«interface»&lt;br&gt;Order", "html=1;", 100, 100, 140, 60)
            + vertex("po", "", "html=1;rounded=0;", 240, 120, 15, 15)
            + vertex("ball", "Orders", "ellipse;fillColor=none;", 320, 123.5, 8, 8)
            + edge("stick", "", "endArrow=none;", "po", "ball")));
    EXPECT_EQ(cell(plain.model, "po")->kind, "process") << dsl::print(plain.model);
    EXPECT_NE(cell(plain.model, "ball")->kind, "uml:interface") << dsl::print(plain.model);
}

} // namespace drawio_uml_test
