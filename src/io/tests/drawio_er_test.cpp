// draw.io's Entity Relation palette, read as the er library: crow's feet, Chen, EER and Barker
// pages, their rows and facts, and their round trip through the draw.io export.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <functional>
#include <tuple>

#include "../src/drawio_er.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/io/import.hpp"
#include "diadraw/model/views.hpp"
#include "helpers.hpp"
#include "host/diagram.hpp"
#include "io_test_helpers.hpp"

namespace drawio_er_test {

using namespace dd;
using namespace dd::io;
using test::io_helpers::cell;
using test::io_helpers::drawio_page;
using test::io_helpers::edge_label;
using test::io_helpers::line;

// ── draw.io's Entity Relation palette, read as the er library ─────────────────────────────────

namespace {

    bool holds(const Facts& facts, std::string_view name, std::string_view value = "true")
    {
        const Fact* f = find_fact(facts, name);
        return f && !f->values.empty() && f->values.front() == value;
    }

    // A crow's foot page (two tables, a stacked Entity, a List) and a Chen page, in the palette's
    // styles (draw.io's Sidebar-ER.js), and a page of plain shapes that is no entity relation
    // diagram.
    const char* const kErPages = R"er(<mxfile>
<diagram name="Crow"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>
  <mxCell id="cust" value="Customer" vertex="1" parent="1" style="shape=table;startSize=30;container=1;childLayout=tableLayout;fontStyle=1;align=center;html=1;">
    <mxGeometry x="40" y="60" width="200" height="90" as="geometry"/></mxCell>
  <mxCell id="cr1" value="" vertex="1" parent="cust" style="shape=tableRow;horizontal=0;startSize=0;fillColor=none;bottom=1;">
    <mxGeometry y="30" width="200" height="30" as="geometry"/></mxCell>
  <mxCell id="cr1k" value="PK" vertex="1" parent="cr1" style="shape=partialRectangle;connectable=0;fillColor=none;fontStyle=1;">
    <mxGeometry width="40" height="30" as="geometry"/></mxCell>
  <mxCell id="cr1n" value="id" vertex="1" parent="cr1" style="shape=partialRectangle;connectable=0;fillColor=none;align=left;fontStyle=5;">
    <mxGeometry x="40" width="160" height="30" as="geometry"/></mxCell>
  <mxCell id="cr2" value="" vertex="1" parent="cust" style="shape=tableRow;horizontal=0;startSize=0;fillColor=none;">
    <mxGeometry y="60" width="200" height="30" as="geometry"/></mxCell>
  <mxCell id="cr2k" value="AK1" vertex="1" parent="cr2" style="shape=partialRectangle;connectable=0;fillColor=none;">
    <mxGeometry width="40" height="30" as="geometry"/></mxCell>
  <mxCell id="cr2n" value="email" vertex="1" parent="cr2" style="shape=partialRectangle;connectable=0;fillColor=none;">
    <mxGeometry x="40" width="160" height="30" as="geometry"/></mxCell>
  <mxCell id="ord" value="Order" vertex="1" parent="1" style="shape=table;startSize=30;container=1;childLayout=tableLayout;html=1;">
    <mxGeometry x="380" y="60" width="200" height="60" as="geometry"/></mxCell>
  <mxCell id="or1" value="" vertex="1" parent="ord" style="shape=tableRow;horizontal=0;startSize=0;">
    <mxGeometry y="30" width="200" height="30" as="geometry"/></mxCell>
  <mxCell id="or1k" value="PK,FK1" vertex="1" parent="or1" style="shape=partialRectangle;connectable=0;">
    <mxGeometry width="60" height="30" as="geometry"/></mxCell>
  <mxCell id="or1n" value="customer_id" vertex="1" parent="or1" style="shape=partialRectangle;connectable=0;">
    <mxGeometry x="60" width="100" height="30" as="geometry"/></mxCell>
  <mxCell id="or1t" value="uuid" vertex="1" parent="or1" style="shape=partialRectangle;connectable=0;">
    <mxGeometry x="160" width="40" height="30" as="geometry"/></mxCell>
  <mxCell id="cat" value="Category" vertex="1" parent="1" style="swimlane;childLayout=stackLayout;horizontal=1;startSize=50;rounded=1;fontSize=14;">
    <mxGeometry x="40" y="300" width="160" height="120" as="geometry"/></mxCell>
  <mxCell id="catx" value="+id&lt;br&gt;+name" vertex="1" parent="cat" style="align=left;strokeColor=none;fillColor=none;html=1;">
    <mxGeometry y="50" width="160" height="70" as="geometry"/></mxCell>
  <mxCell id="sup" value="Supplier" vertex="1" parent="1" style="swimlane;childLayout=stackLayout;horizontal=1;startSize=26;">
    <mxGeometry x="380" y="300" width="160" height="56" as="geometry"/></mxCell>
  <mxCell id="sup1" value="country" vertex="1" parent="sup" style="text;strokeColor=none;fillColor=none;">
    <mxGeometry y="26" width="160" height="30" as="geometry"/></mxCell>
  <mxCell id="places" value="places" edge="1" parent="1" source="cust" target="ord" style="edgeStyle=entityRelationEdgeStyle;endArrow=ERzeroToMany;startArrow=ERmandOne;">
    <mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="fk" value="" edge="1" parent="1" source="or1n" target="cr1" style="edgeStyle=entityRelationEdgeStyle;endArrow=ERone;startArrow=ERmany;dashed=1;">
    <mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="sc" value="" edge="1" parent="1" source="sup" target="cat" style="endArrow=ERzeroToOne;">
    <mxGeometry relative="1" as="geometry"/></mxCell>
</root></mxGraphModel></diagram>
<diagram name="Chen"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>
  <mxCell id="stu" value="STUDENT" vertex="1" parent="1" style="whiteSpace=wrap;html=1;align=center;">
    <mxGeometry x="120" y="200" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="dep" value="DEPENDENT" vertex="1" parent="1" style="shape=ext;margin=3;double=1;whiteSpace=wrap;html=1;">
    <mxGeometry x="120" y="520" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="has" value="HAS" vertex="1" parent="1" style="shape=rhombus;double=1;perimeter=rhombusPerimeter;html=1;">
    <mxGeometry x="120" y="360" width="120" height="60" as="geometry"/></mxCell>
  <mxCell id="reg" value="Registration" vertex="1" parent="1" style="shape=associativeEntity;whiteSpace=wrap;html=1;">
    <mxGeometry x="400" y="360" width="140" height="60" as="geometry"/></mxCell>
  <mxCell id="ssn" value="Ssn" vertex="1" parent="1" style="ellipse;whiteSpace=wrap;html=1;fontStyle=4;">
    <mxGeometry x="0" y="100" width="100" height="40" as="geometry"/></mxCell>
  <mxCell id="phones" value="Phones" vertex="1" parent="1" style="ellipse;shape=doubleEllipse;margin=3;html=1;">
    <mxGeometry x="0" y="290" width="100" height="40" as="geometry"/></mxCell>
  <mxCell id="age" value="Age" vertex="1" parent="1" style="ellipse;html=1;dashed=1;">
    <mxGeometry x="260" y="100" width="100" height="40" as="geometry"/></mxCell>
  <mxCell id="nm" value="Name" vertex="1" parent="1" style="ellipse;html=1;">
    <mxGeometry x="120" y="60" width="100" height="40" as="geometry"/></mxCell>
  <mxCell id="first" value="First" vertex="1" parent="1" style="ellipse;html=1;">
    <mxGeometry x="30" y="0" width="90" height="36" as="geometry"/></mxCell>
  <mxCell id="pk" value="Name" vertex="1" parent="1" style="ellipse;html=1;fontStyle=20;">
    <mxGeometry x="300" y="530" width="100" height="40" as="geometry"/></mxCell>
  <mxCell id="t1" edge="1" parent="1" source="ssn" target="stu" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="t2" edge="1" parent="1" source="phones" target="stu" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="t3" edge="1" parent="1" source="age" target="stu" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="t4" edge="1" parent="1" source="nm" target="stu" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="t5" edge="1" parent="1" source="first" target="nm" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="t6" edge="1" parent="1" source="pk" target="dep" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="p1" edge="1" parent="1" source="stu" target="has" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="p1l" value="1" vertex="1" connectable="0" parent="p1" style="resizable=0;html=1;"><mxGeometry x="1" relative="1" as="geometry"/></mxCell>
  <mxCell id="p2" edge="1" parent="1" source="has" target="dep" style="shape=link;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="p3" edge="1" parent="1" source="reg" target="stu" style="endArrow=none;html=1;dashed=1;dashPattern=1 2;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="p3l" value="(0,N)" vertex="1" connectable="0" parent="p3" style="resizable=0;html=1;"><mxGeometry x="-1" relative="1" as="geometry"/></mxCell>
  <mxCell id="note" value="A note" vertex="1" parent="1" style="shape=note;size=20;whiteSpace=wrap;html=1;">
    <mxGeometry x="600" y="60" width="120" height="60" as="geometry"/></mxCell>
</root></mxGraphModel></diagram>
<diagram name="Flow"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>
  <mxCell id="a" value="Start" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry width="80" height="40" as="geometry"/></mxCell>
  <mxCell id="b" value="Done" vertex="1" parent="1" style="ellipse;html=1;fontStyle=1;"><mxGeometry y="100" width="80" height="40" as="geometry"/></mxCell>
  <mxCell id="d" value="Ok?" vertex="1" parent="1" style="rhombus;html=1;"><mxGeometry y="200" width="80" height="40" as="geometry"/></mxCell>
  <mxCell id="ab" edge="1" parent="1" source="a" target="b" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
</root></mxGraphModel></diagram>
</mxfile>)er";

    /// `m`'s view `view` (every view, without one) exported as draw.io by the hosts' export
    /// (export_diagram), with the built-in libraries: in their own drawing when the view's notation
    /// draws other elements and lines than the model's (an imported Chen page's `notation
    /// er:chen`).
    std::string export_page(const Model& m, std::optional<std::string> view = std::nullopt)
    {
        host::ExportOptions options;
        options.view = std::move(view);
        auto out
            = host::export_diagram(m, host::ExportFormat::Drawio, options, test::builtin_art(m));
        const auto* exported = std::get_if<host::Exported>(&out);
        EXPECT_TRUE(exported) << std::get<host::ExportError>(out).message;
        return exported ? exported->bytes : std::string();
    }

    TEST(Drawio, ExportsALineImportedWithoutItsPropertiesStraight)
    {
        const std::string page = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="A" vertex="1" parent="1"><mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="B" vertex="1" parent="1"><mxGeometry x="200" y="200" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="e" style="STYLE" edge="1" parent="1" source="a" target="b"><mxGeometry relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
        // The second line has no look at all, so no block is written for it.
        for (const std::string style : { "endArrow=open;", "" }) {
            std::string xml = page;
            xml.replace(xml.find("STYLE"), 5, style);
            DrawioOptions options;
            options.keep_properties = false;
            const ImportResult dropped = import_drawio(xml, options);
            const std::string exported = export_page(dropped.model);
            // draw.io's default line is straight, as DiaDraw draws it: not an elbow.
            EXPECT_FALSE(test::contains(exported, "orthogonalEdgeStyle")) << exported;
            EXPECT_TRUE(test::contains(exported, "edgeStyle=none")) << exported;
            const ImportResult back = import_drawio(exported);
            const LibraryArt art = test::builtin_art(dropped.model);
            auto before = host::render_view(dropped.model, "Main", art);
            auto after = host::render_view(back.model, "Main", art);
            ASSERT_TRUE(before && after);
            // The line itself: the first path in the SVG is the arrowhead's marker.
            ASSERT_EQ(back.model.relationships.size(), 1u);
            const std::string line_before = dd::test::item_svg(
                before->svg, "dd-edge", escape_xml(dropped.model.relationships.begin()->id));
            ASSERT_FALSE(line_before.empty()) << before->svg;
            EXPECT_EQ(line_before,
                dd::test::item_svg(
                    after->svg, "dd-edge", escape_xml(back.model.relationships.begin()->id)));
        }
    }

    /// The import's notes, one a line, for a failure's message.
    std::string notes_of(const ImportResult& r)
    {
        std::string out;
        for (const auto& n : r.report.notes) {
            out += n + "\n";
        }
        return out;
    }

    bool noted(const ImportResult& r, std::string_view text)
    {
        return std::any_of(r.report.notes.begin(), r.report.notes.end(),
            [&](const std::string& n) { return n.find(text) != std::string::npos; });
    }

    const Relationship* relationship_between(
        const Model& m, std::string_view from, std::string_view to)
    {
        for (const auto& r : m.relationships) {
            if (r.source.element == from && r.target.element == to) {
                return &r;
            }
        }
        return nullptr;
    }

    std::string kind_of(const Model& m, const std::string& id)
    {
        const Element* e = m.elements.find(id);
        return e ? e->kind : std::string("<missing>");
    }

    // The ER pages' own vertex overloads the one with a geometry (io_helpers): the
    // using-declaration sits beside it so that calls from this namespace see both.
    using test::io_helpers::vertex;
    std::string vertex(const std::string& id, const std::string& value, const std::string& style,
        const std::string& parent = "1", double x = 0, double width = 100)
    {
        return R"(<mxCell id=")" + id + R"(" value=")" + value + R"(" vertex="1" parent=")" + parent
            + R"(" style=")" + style + R"("><mxGeometry x=")" + js_number_string(x) + R"(" width=")"
            + js_number_string(width) + R"(" height="30" as="geometry"/></mxCell>)";
    }

    std::string er_edge(const std::string& id, const std::string& source, const std::string& target,
        const std::string& style, const std::string& value = "")
    {
        return R"(<mxCell id=")" + id + R"(" value=")" + value + R"(" edge="1" parent="1" source=")"
            + source + R"(" target=")" + target + R"(" style=")" + style
            + R"("><mxGeometry relative="1" as="geometry"/></mxCell>)";
    }

    /// A palette table with rows of (key column, name).
    std::string table(const std::string& id, const std::string& name,
        const std::vector<std::pair<std::string, std::string>>& rows,
        const std::string& style
        = "shape=table;startSize=30;container=1;childLayout=tableLayout;html=1;")
    {
        std::string out = vertex(id, name, style, "1", 0, 200);
        for (std::size_t i = 0; i < rows.size(); ++i) {
            const std::string row = id + "r" + std::to_string(i);
            out += vertex(row, "", "shape=tableRow;horizontal=0;startSize=0;", id);
            out += vertex(
                row + "k", rows[i].first, "shape=partialRectangle;connectable=0;", row, 0, 40);
            out += vertex(
                row + "n", rows[i].second, "shape=partialRectangle;connectable=0;", row, 40, 160);
        }
        return out;
    }

    using drawio_er::Values;

    /// A page's vertices and lines for drawio_er, from (id, parent, style, label) and
    /// (id, source, target, style); the styles are parsed as the importer parses them.
    struct ErPage {
        std::vector<std::vector<std::string>> names;
        std::vector<Values> styles;
        std::vector<std::string> ids, labels;
        std::vector<drawio_er::Vertex> vertices;
        std::vector<drawio_er::Line> lines;

        // The vertices and lines point into the page's own vectors.
        ErPage(const ErPage&) = delete;
        ErPage& operator=(const ErPage&) = delete;
        ErPage(const std::vector<std::array<std::string, 4>>& vs,
            const std::vector<std::array<std::string, 4>>& ls)
        {
            names.resize(vs.size() + ls.size());
            styles.resize(vs.size() + ls.size());
            ids.reserve(vs.size() * 2 + ls.size() * 3);
            labels.reserve(vs.size());
            auto parse = [&](std::size_t at, const std::string& style) {
                for (std::size_t start = 0; start < style.size();) {
                    auto end = std::min(style.find(';', start), style.size());
                    auto part = style.substr(start, end - start);
                    if (auto eq = part.find('='); eq == std::string::npos) {
                        names[at].push_back(part);
                    } else {
                        styles[at].emplace_back(part.substr(0, eq), part.substr(eq + 1));
                    }
                    start = end + 1;
                }
            };
            for (std::size_t i = 0; i < vs.size(); ++i) {
                parse(i, vs[i][2]);
                ids.push_back(vs[i][0]);
                const std::string& id = ids.back();
                std::optional<std::string_view> parent;
                if (!vs[i][1].empty()) {
                    ids.push_back(vs[i][1]);
                    parent = ids.back();
                }
                labels.push_back(vs[i][3]);
                vertices.push_back({ id, parent, &names[i], &styles[i], labels.back(), 0, 100 });
            }
            for (std::size_t i = 0; i < ls.size(); ++i) {
                parse(vs.size() + i, ls[i][3]);
                ids.push_back(ls[i][0]);
                const std::string& id = ids.back();
                ids.push_back(ls[i][1]);
                const std::string& source = ids.back();
                ids.push_back(ls[i][2]);
                lines.push_back(
                    { id, source, ids.back(), &styles[vs.size() + i], nullptr, nullptr, { } });
            }
        }
    };

} // namespace

TEST(DrawioEr, ReadsCrowsFeetAndChensLabelsAsMultiplicities)
{
    using namespace dd::io::drawio_er;
    EXPECT_EQ(arrow_multiplicity("ERmandOne"), std::optional<std::string>("1"));
    EXPECT_EQ(arrow_multiplicity("ERone"), std::optional<std::string>("1"));
    EXPECT_EQ(arrow_multiplicity("ERzeroToOne"), std::optional<std::string>("0..1"));
    EXPECT_EQ(arrow_multiplicity("ERoneToMany"), std::optional<std::string>("1..*"));
    EXPECT_EQ(arrow_multiplicity("ERzeroToMany"), std::optional<std::string>("0..*"));
    EXPECT_EQ(arrow_multiplicity("ERmany"), std::optional<std::string>("*"));
    EXPECT_EQ(arrow_multiplicity("classic"), std::nullopt);
    // UML's multiplicities, as the importer has always read them; Chen's letters and pairs on top.
    for (const char* both : { "1", "*", "0..1", "1..n", "0..*", " 2 .. 5 " }) {
        EXPECT_TRUE(is_multiplicity(both)) << both;
        EXPECT_TRUE(is_multiplicity(both, true)) << both;
    }
    for (const char* chen : { "N", "M", "(1,1)", "( 4 , N )", "1..N" }) {
        EXPECT_FALSE(is_multiplicity(chen)) << chen;
        EXPECT_TRUE(is_multiplicity(chen, true)) << chen;
    }
    for (const char* no : { "", "boss", "P", "Z", "NM", "(1,1", "1..", "(1)", "2-5", "n1" }) {
        EXPECT_FALSE(is_multiplicity(no, true)) << no;
    }
    // Chen's (min,max) as a range; anything else as written.
    EXPECT_EQ(range_of("(1,1)"), "1");
    EXPECT_EQ(range_of("(0,1)"), "0..1");
    EXPECT_EQ(range_of("(4,N)"), "4..*");
    EXPECT_EQ(range_of("(0,N)"), "0..*");
    EXPECT_EQ(range_of("(1,M)"), "1..*");
    EXPECT_EQ(range_of("(2,5)"), "2..5");
    // Ranges evenly: a many bound is `*`.
    EXPECT_EQ(range_of("1..N"), "1..*");
    EXPECT_EQ(range_of("0..n"), "0..*");
    EXPECT_EQ(range_of(" 2 .. 5 "), "2..5");
    EXPECT_EQ(range_of("1..1"), "1");
    // A single bound as written: Chen's ratio stays a ratio.
    EXPECT_EQ(range_of("N"), "N");
    EXPECT_EQ(range_of("1"), "1");
}

TEST(DrawioEr, ReadsTheKeyColumnAndChensEllipses)
{
    using namespace dd::io::drawio_er;
    Facts f = key_facts("PK,FK1");
    EXPECT_TRUE(holds(f, "key"));
    EXPECT_TRUE(holds(f, "foreign"));
    EXPECT_FALSE(find_fact(f, "alternate"));
    f = key_facts("AK1");
    EXPECT_TRUE(holds(f, "alternate", "AK1"));
    EXPECT_EQ(find_fact(f, "alternate")->value_kind, FactValueKind::Text);
    EXPECT_TRUE(holds(key_facts("AK1,AK2"), "alternate", "AK1, AK2")); // every alternate key
    EXPECT_TRUE(key_facts("fk").size() == 1 && holds(key_facts("fk"), "foreign"));
    EXPECT_TRUE(key_facts("").empty());
    EXPECT_TRUE(key_facts("PF").empty());

    auto ellipse = [](const std::string& style) {
        ErPage page({ { "e", "", "ellipse;" + style, "E" } }, { });
        return ellipse_facts(page.names[0], page.styles[0]);
    };
    EXPECT_TRUE(holds(ellipse("fontStyle=4"), "key"));
    f = ellipse("fontStyle=20");
    EXPECT_TRUE(holds(f, "partial"));
    EXPECT_FALSE(find_fact(f, "key"));
    EXPECT_TRUE(holds(ellipse("dashed=1"), "derived"));
    EXPECT_TRUE(holds(ellipse("shape=doubleEllipse"), "multivalued"));
    EXPECT_TRUE(ellipse("fontStyle=1").empty());

    EXPECT_EQ(attribute_lines("+id\n + name \n\n+"), (std::vector<std::string> { "id", "name" }));
}

TEST(DrawioEr, TellsAnEntityRelationPageByMoreThanATable)
{
    using drawio_er::is_er_page;
    // Kanban boards and T-charts are tables with headers too; their rows' first cells mark no key.
    const ErPage kanban(
        { { "t", "", "shape=table;startSize=30;container=1;", "To do" },
            { "r", "t", "shape=tableRow;", "" }, { "a", "r", "shape=partialRectangle;", "Write" },
            { "b", "r", "shape=partialRectangle;", "Review" } },
        { });
    EXPECT_FALSE(is_er_page(kanban.vertices, kanban.lines));
    const ErPage t_chart(
        { { "t", "", "shape=table;startSize=1;", "" }, { "r", "t", "shape=tableRow;", "" } }, { });
    EXPECT_FALSE(is_er_page(t_chart.vertices, t_chart.lines));
    const ErPage keyed(
        { { "t", "", "shape=table;startSize=30;", "Customer" }, { "r", "t", "shape=tableRow;", "" },
            { "a", "r", "shape=partialRectangle;", "PK" },
            { "b", "r", "shape=partialRectangle;", "id" } },
        { });
    EXPECT_TRUE(is_er_page(keyed.vertices, keyed.lines));
    // A crow's foot alone is enough.
    const ErPage feet(
        { { "a", "", "whiteSpace=wrap;", "A" }, { "b", "", "whiteSpace=wrap;", "B" } },
        { { "l", "a", "b", "endArrow=ERmany;" } });
    EXPECT_TRUE(is_er_page(feet.vertices, feet.lines));
    const auto r = drawio_er::read_page(feet.vertices, feet.lines);
    EXPECT_EQ(r.shapes.at("a").kind, "entity");
    EXPECT_EQ(r.lines.at(0).target_end.multiplicity, std::optional<std::string>("*"));
    // Plain shapes are not.
    const ErPage flow({ { "a", "", "whiteSpace=wrap;", "A" },
                          { "b", "", "ellipse;fontStyle=1;", "B" }, { "d", "", "rhombus;", "?" } },
        { { "l", "a", "b", "endArrow=none;" } });
    EXPECT_FALSE(is_er_page(flow.vertices, flow.lines));
}

TEST(DrawioEr, TiesOnlyEllipsesThatHaveOneOwner)
{
    const ErPage page({ { "e", "", "whiteSpace=wrap;", "E" }, { "loop", "", "ellipse;", "Loop" },
                          { "p", "", "ellipse;", "P" }, { "q", "", "ellipse;", "Q" },
                          { "two", "", "ellipse;", "Two" }, { "f", "", "whiteSpace=wrap;", "F" } },
        { { "l0", "loop", "loop", "endArrow=none;" }, { "l1", "loop", "e", "endArrow=none;" },
            { "l2", "p", "q", "endArrow=none;" }, // tied only to each other
            { "l3", "two", "e", "endArrow=none;" },
            { "l4", "two", "f", "endArrow=none;" }, // two owners
            { "l5", "e", "f", "endArrow=ERmany;" } });
    const auto r = drawio_er::read_page(page.vertices, page.lines);
    for (const char* loose : { "loop", "p", "q", "two" }) {
        EXPECT_FALSE(r.shapes.count(loose)) << loose;
    }
    EXPECT_TRUE(r.ties.empty());
}

TEST(DrawioEr, ReadsALongChainOfPartsWithoutRecursion)
{
    // An entity, then 20000 ellipses each the part of the one before.
    constexpr int kChain = 20000;
    std::vector<std::array<std::string, 4>> vs { { "e", "", "whiteSpace=wrap;", "E" } };
    std::vector<std::array<std::string, 4>> ls;
    for (int i = 0; i < kChain; ++i) {
        vs.push_back({ "a" + std::to_string(i), "", "ellipse;", "A" + std::to_string(i) });
        ls.push_back({ "l" + std::to_string(i), "a" + std::to_string(i),
            i == 0 ? "e" : "a" + std::to_string(i - 1), "endArrow=none;" });
    }
    // And an entity holding 20000 ellipses nested in each other (an exported composite).
    vs.push_back({ "h", "", "whiteSpace=wrap;", "H" });
    for (int i = 0; i < kChain; ++i) {
        vs.push_back({ "n" + std::to_string(i), i == 0 ? "h" : "n" + std::to_string(i - 1),
            "ellipse;", "N" });
    }
    const ErPage page(vs, ls);
    const auto start = std::chrono::steady_clock::now();
    const auto r = drawio_er::read_page(page.vertices, page.lines);
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(10));
    const std::string last = "a" + std::to_string(kChain - 1);
    ASSERT_TRUE(r.shapes.count(last));
    EXPECT_EQ(
        r.shapes.at(last).owner, std::optional<std::string>("a" + std::to_string(kChain - 2)));
    EXPECT_EQ(r.ranks.at(last), kChain);
    EXPECT_EQ(r.ties.size(), static_cast<std::size_t>(kChain));
    const std::string deepest = "n" + std::to_string(kChain - 1);
    ASSERT_TRUE(r.shapes.count(deepest));
    EXPECT_EQ(r.shapes.at(deepest).kind, "attribute");
    EXPECT_EQ(r.ranks.at(deepest), kChain);
}

TEST(DrawioEr, ReadsRowsWithFewCellsAndDuplicateIds)
{
    const ErPage page(
        { { "t", "", "shape=table;startSize=30;", "T" },
            { "none", "t", "shape=tableRow;", "plain" }, // no cells: its own label
            { "one", "t", "shape=tableRow;", "" },
            { "c", "one", "shape=partialRectangle;", "only" },
            { "empty", "t", "shape=tableRow;", "" }, // nothing to name it: no attribute
            { "x", "", "whiteSpace=wrap;", "First" },
            { "x", "", "whiteSpace=wrap;", "Second" } }, // a later cell with the same id wins
        { { "l", "x", "empty", "endArrow=ERone;" } });
    const auto r = drawio_er::read_page(page.vertices, page.lines);
    EXPECT_EQ(r.shapes.at("none").kind, "attribute");
    EXPECT_FALSE(r.shapes.at("none").name);
    EXPECT_FALSE(r.shapes.at("none").key);
    EXPECT_EQ(r.shapes.at("one").name, std::optional<std::string>("only"));
    EXPECT_FALSE(r.shapes.count("empty"));
    EXPECT_EQ(r.end_of("empty"), "t"); // a line to it ends on its table
    EXPECT_EQ(r.end_of("c"), "one");
    EXPECT_EQ(r.shapes.at("x").kind, "entity");
    EXPECT_EQ(r.lines.at(0).target_end.multiplicity, std::optional<std::string>("1"));
}

TEST(DrawioEr, ReadsAChenEndByWhatItCounts)
{
    // An end's multiplicity is how many of its element take part for one of the other end.
    auto read = [](const std::string& style, std::vector<std::string> at_entity,
                    std::vector<std::string> at_relation) {
        const ErPage page(
            { { "e", "", "whiteSpace=wrap;", "E" }, { "r", "", "shape=rhombus;double=1;", "R" } },
            { { "l", "e", "r", style } });
        std::vector<drawio_er::Line> lines = page.lines;
        lines[0].source_labels = &at_entity;
        lines[0].target_labels = &at_relation;
        auto reading = drawio_er::read_page(page.vertices, lines);
        return std::pair { reading.lines.at(0).source_end.multiplicity,
            reading.lines.at(0).target_end.multiplicity };
    };
    using M = std::optional<std::string>;
    // Chen's ratio is the entity's, wherever it is written.
    EXPECT_EQ(read("endArrow=none;", { "N" }, { }), (std::pair { M("N"), M() }));
    EXPECT_EQ(read("endArrow=none;", { }, { "1" }), (std::pair { M("1"), M() }));
    // A (min,max) pair counts the relationship, wherever it is written.
    EXPECT_EQ(read("endArrow=none;", { "(1,1)" }, { }), (std::pair { M(), M("1") }));
    EXPECT_EQ(read("endArrow=none;", { }, { "(4,N)" }), (std::pair { M(), M("4..*") }));
    // A double line is total participation: the relationship's end, lower bound 1.
    EXPECT_EQ(read("shape=link;", { }, { }), (std::pair { M(), M("1..*") }));
    EXPECT_EQ(read("shape=link;", { "M" }, { }), (std::pair { M("M"), M("1..*") }));
    EXPECT_EQ(
        read("shape=link;", { "(0,N)" }, { }), (std::pair { M(), M("0..*") })); // a pair says it
    // A range is the end it is written at.
    EXPECT_EQ(read("endArrow=none;", { "0..1" }, { "1..N" }), (std::pair { M("0..1"), M("1..*") }));
}

TEST(DrawioEr, TellsAChenAttributeFromAFlowchartsEnd)
{
    using drawio_er::is_er_page;
    // A flowchart's end is a double ellipse too, joined by arrows.
    const ErPage flow(
        { { "s", "", "ellipse;", "Start" }, { "w", "", "whiteSpace=wrap;", "Do work" },
            { "d", "", "rhombus;", "Done?" }, { "e", "", "ellipse;shape=doubleEllipse;", "End" } },
        { { "a", "s", "w", "" }, { "b", "w", "d", "" }, { "c", "d", "e", "" } });
    EXPECT_FALSE(is_er_page(flow.vertices, flow.lines));
    // Chen's multivalued attribute: tied by a plain line to its owner, a box.
    const ErPage chen({ { "o", "", "whiteSpace=wrap;", "STUDENT" },
                          { "p", "", "ellipse;shape=doubleEllipse;", "Phones" } },
        { { "t", "p", "o", "endArrow=none;" } });
    EXPECT_TRUE(is_er_page(chen.vertices, chen.lines));
    // An underlined ellipse with two owners is no attribute.
    const ErPage two({ { "o", "", "whiteSpace=wrap;", "A" }, { "q", "", "whiteSpace=wrap;", "B" },
                         { "k", "", "ellipse;fontStyle=4;", "Key" } },
        { { "t", "k", "o", "endArrow=none;" }, { "u", "k", "q", "endArrow=none;" } });
    EXPECT_FALSE(is_er_page(two.vertices, two.lines));
}

TEST(DrawioEr, RanksEveryVertexAfterWhatHoldsIt)
{
    // A shape inside a tied ellipse that is no attribute is added after the ellipse, which is added
    // after its owner.
    const ErPage page({ { "x", "k", "rounded=0;", "" }, { "k", "", "ellipse;fontStyle=4;", "Key" },
                          { "e", "", "whiteSpace=wrap;", "E" } },
        { { "t", "k", "e", "endArrow=none;" } });
    const auto r = drawio_er::read_page(page.vertices, page.lines);
    ASSERT_EQ(r.shapes.at("k").owner, std::optional<std::string>("e"));
    EXPECT_FALSE(r.shapes.count("x"));
    EXPECT_LT(r.ranks.at("e"), r.ranks.at("k"));
    EXPECT_LT(r.ranks.at("k"), r.ranks.at("x"));
}

TEST(Drawio, ImportsEntityRelationPagesAsTheErLibrary)
{
    ImportResult r = import_drawio(kErPages);
    EXPECT_TRUE(r.report.dropped.empty()) << r.report.dropped[0].message;
    const Model& m = r.model;
    auto kind = [&](const std::string& id) { return kind_of(m, id); };
    // Tables: the rows are attributes, named by their name cell, with the key column's facts.
    EXPECT_EQ(kind("Customer"), "er:entity");
    EXPECT_EQ(kind("Customer.id"), "er:attribute");
    EXPECT_FALSE(m.elements.find("Customer.id")->shape);
    EXPECT_TRUE(holds(m.elements.find("Customer.id")->facts, "key"));
    EXPECT_TRUE(holds(m.elements.find("Customer.email")->facts, "alternate", "AK1"));
    const Element& fk = *m.elements.find("Order.customer_id");
    EXPECT_TRUE(holds(fk.facts, "key"));
    EXPECT_TRUE(holds(fk.facts, "foreign"));
    EXPECT_EQ(fk.classifiers, (std::vector<std::string> { "uuid" }));
    EXPECT_EQ(fk.properties.find("drawio.id") ? *fk.properties.find("drawio.id") : "", "or1");
    // The row keeps draw.io's style, and the key column's text where it numbers its marks.
    ASSERT_TRUE(fk.properties.find("drawio.style"));
    EXPECT_EQ(*fk.properties.find("drawio.key"), "PK,FK1");
    EXPECT_EQ(*fk.properties.find("drawio.keyWidth"), "60");
    // A key row's bold underline (fontStyle 5) is draw.io's ER palette's key row: the kind's to
    // draw.
    const Element& id = *m.elements.find("Customer.id");
    EXPECT_FALSE(id.style && id.style->find("fontStyle"));
    // No cell of a row is an element of its own.
    for (const auto& e : m.elements) {
        if (const std::string* drawio_id = e.properties.find("drawio.id")) {
            EXPECT_TRUE(*drawio_id != "cr1k" && *drawio_id != "cr1n" && *drawio_id != "catx")
                << *drawio_id;
        }
    }
    // The stacked Entity's lines and the List's items.
    EXPECT_EQ(kind("Category"), "er:entity");
    EXPECT_EQ(kind("Category.id"), "er:attribute");
    EXPECT_EQ(kind("Category.name"), "er:attribute");
    EXPECT_EQ(kind("Supplier"), "er:entity");
    EXPECT_EQ(kind("Supplier.country"), "er:attribute");

    // Crow's feet: each end's multiplicity, and a line on a row ends on its attribute.
    const Model drawn = test::as_drawn(m);
    const Relationship* places = relationship_between(drawn, "Customer", "Order");
    ASSERT_TRUE(places);
    EXPECT_EQ(places->kind, std::optional<std::string>("er:relates"));
    EXPECT_EQ(places->source_end.multiplicity, std::optional<std::string>("1"));
    EXPECT_EQ(places->target_end.multiplicity, std::optional<std::string>("0..*"));
    EXPECT_FALSE(places->bidirectional);
    EXPECT_TRUE(places->facts.empty()); // solid says nothing of identifying
    ASSERT_TRUE(places->style);
    EXPECT_EQ(places->style->find("dashed") ? *places->style->find("dashed") : "", "0");
    // The crow's feet are the kind's to draw from the multiplicities; draw.io's stay for the
    // export.
    EXPECT_FALSE(places->style->find("startArrow"));
    EXPECT_FALSE(places->style->find("endArrow"));
    EXPECT_TRUE(test::contains(*places->properties.find("drawio.style"), "endArrow=ERzeroToMany"));
    const Relationship* key = relationship_between(m, "Order.customer_id", "Customer.id");
    ASSERT_TRUE(key);
    EXPECT_EQ(key->source_end.multiplicity, std::optional<std::string>("*"));
    EXPECT_EQ(key->target_end.multiplicity, std::optional<std::string>("1"));
    const Relationship* groups = relationship_between(m, "Supplier", "Category");
    ASSERT_TRUE(groups);
    EXPECT_EQ(groups->target_end.multiplicity, std::optional<std::string>("0..1"));

    // Chen: boxes are entities, the diamond a relationship, ellipses attributes of their owners.
    EXPECT_EQ(kind("STUDENT"), "er:entity");
    EXPECT_EQ(kind("DEPENDENT"), "er:entity");
    EXPECT_EQ(kind("HAS"), "er:relationship");
    EXPECT_TRUE(holds(m.elements.find("HAS")->facts, "identifying"));
    EXPECT_EQ(kind("Registration"), "er:associative");
    const Element& ssn = *m.elements.find("STUDENT.Ssn");
    EXPECT_TRUE(holds(ssn.facts, "key"));
    EXPECT_FALSE(ssn.style && ssn.style->find("fontStyle")); // the kind underlines a key
    EXPECT_TRUE(holds(m.elements.find("STUDENT.Phones")->facts, "multivalued"));
    EXPECT_TRUE(holds(m.elements.find("STUDENT.Age")->facts, "derived"));
    EXPECT_EQ(kind("STUDENT.Name.First"), "er:attribute"); // a composite's part
    EXPECT_TRUE(holds(m.elements.find("DEPENDENT.Name")->facts, "partial"));
    // The page's note is its view's note, not an element.
    EXPECT_FALSE(m.elements.find("A_note"));
    EXPECT_TRUE(std::any_of(m.views.begin(), m.views.end(), [](const View& v) {
        return std::any_of(v.decorations.begin(), v.decorations.end(), [](const Decoration& d) {
            return d.kind == DecorationKind::Note && d.text == "A note";
        });
    }));
    // The ties are the nesting: no line of their own.
    EXPECT_FALSE(relationship_between(m, "STUDENT.Ssn", "STUDENT"));
    // Participation runs from the entity. An end's multiplicity is how many of its element take
    // part for one of the other end: Chen's ratio is the entity's, a (min,max) pair and a double
    // line's total participation the relationship's.
    const Relationship* takes = relationship_between(m, "STUDENT", "HAS");
    ASSERT_TRUE(takes);
    EXPECT_EQ(takes->kind, std::optional<std::string>("er:participates"));
    EXPECT_EQ(takes->source_end.multiplicity, std::optional<std::string>("1"));
    EXPECT_FALSE(takes->target_end.multiplicity); // a single line says nothing of it
    const Relationship* total = relationship_between(m, "DEPENDENT", "HAS");
    ASSERT_TRUE(total); // drawn from the diamond, read from the entity
    EXPECT_FALSE(total->source_end.multiplicity);
    EXPECT_EQ(total->target_end.multiplicity, std::optional<std::string>("1..*")); // a double line
    EXPECT_TRUE(test::contains(*total->properties.find("drawio.style"), "shape=link"));
    EXPECT_TRUE(!total->style || !total->style->find("double")); // the notation draws it
    const Relationship* part = relationship_between(m, "STUDENT", "Registration");
    ASSERT_TRUE(part);
    EXPECT_FALSE(part->source_end.multiplicity);
    EXPECT_EQ(part->target_end.multiplicity, std::optional<std::string>("0..*")); // Chen's (0,N)

    // A page with nothing only entity relation diagrams draw keeps its kinds.
    EXPECT_EQ(kind("Start"), "process");
    EXPECT_EQ(kind("Done"), "process");
    EXPECT_EQ(kind("Ok"), "decision");
    EXPECT_TRUE(noted(r, "read as kinds of the er library"));
    EXPECT_FALSE(noted(r, "DiaDraw can write facts")); // it can: they print
}

namespace {
    /// The view of `m` named `id`, or null.
    const View* view_of(const Model& m, std::string_view id) { return m.views.find(id); }

    /// The pin of `element` in `view`, if it has one.
    const PinAtHint* pin_of(const View& view, std::string_view element)
    {
        for (const auto& h : view.hints) {
            if (const auto* at = std::get_if<PinAtHint>(&h); at && at->element == element) {
                return at;
            }
        }
        return nullptr;
    }

    /// The relationship of kind `kind` from `from` to `to`, if any.
    const Relationship* line_of_kind(
        const Model& m, std::string_view from, std::string_view to, std::string_view kind)
    {
        for (const auto& r : m.relationships) {
            if (r.source.element == from && r.target.element == to && r.kind && *r.kind == kind) {
                return &r;
            }
        }
        return nullptr;
    }

    /// EER's specialization circles (draw.io's plain ellipse marked d, o or U) between plain boxes:
    /// a disjoint one with a discriminator, an overlapping one with subset marks, a complete one
    /// (its supertype's line double) and a union.
    const char* const kEerPage
        = R"er(<mxfile><diagram name="EER"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>
  <mxCell id="emp" value="EMPLOYEE" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="130" y="40" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="c1" value="d" vertex="1" parent="1" style="ellipse;html=1;aspect=fixed;fontStyle=1;"><mxGeometry x="175" y="170" width="30" height="30" as="geometry"/></mxCell>
  <mxCell id="sec" value="SECRETARY" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="40" y="300" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="eng" value="ENGINEER" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="220" y="300" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="l1" value="JobType" edge="1" parent="1" source="emp" target="c1" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="l2" value="'Secr'" edge="1" parent="1" source="c1" target="sec" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="l3" value="'Engr'" edge="1" parent="1" source="eng" target="c1" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="part" value="PART" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="570" y="40" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="c2" value="o" vertex="1" parent="1" style="ellipse;html=1;aspect=fixed;"><mxGeometry x="615" y="170" width="30" height="30" as="geometry"/></mxCell>
  <mxCell id="man" value="MANUFACTURED" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="480" y="300" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="l4" edge="1" parent="1" source="part" target="c2" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="l5" value="&#8834;" edge="1" parent="1" source="c2" target="man" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="acc" value="ACCOUNT" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="1010" y="40" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="c3" value="d" vertex="1" parent="1" style="ellipse;html=1;aspect=fixed;"><mxGeometry x="1055" y="170" width="30" height="30" as="geometry"/></mxCell>
  <mxCell id="sav" value="SAVINGS" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="920" y="300" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="l6" edge="1" parent="1" source="acc" target="c3" style="shape=link;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="l7" edge="1" parent="1" source="c3" target="sav" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="per" value="PERSON" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="40" y="460" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="bank" value="BANK" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="220" y="460" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="c4" value="&#8746;" vertex="1" parent="1" style="ellipse;html=1;aspect=fixed;"><mxGeometry x="175" y="590" width="30" height="30" as="geometry"/></mxCell>
  <mxCell id="own" value="OWNER" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="130" y="720" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="l8" edge="1" parent="1" source="per" target="c4" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="l9" edge="1" parent="1" source="bank" target="c4" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="l10" edge="1" parent="1" source="c4" target="own" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
</root></mxGraphModel></diagram></mxfile>)er";

    /// Barker's supertype with its subtypes inside it, as draw.io's ER palette draws it, and a line
    /// to it with a crow's foot.
    const char* const kBarkerPage
        = R"er(<mxfile><diagram name="Barker"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>
  <mxCell id="h" value="" vertex="1" parent="1" style="rounded=1;absoluteArcSize=1;html=1;arcSize=10;"><mxGeometry x="60" y="60" width="340" height="220" as="geometry"/></mxCell>
  <mxCell id="a" value="PARTY" vertex="1" parent="h" style="html=1;shape=mxgraph.er.anchor;whiteSpace=wrap;"><mxGeometry width="120" height="220" as="geometry"/></mxCell>
  <mxCell id="p" value="PERSON" vertex="1" parent="h" style="rounded=1;absoluteArcSize=1;html=1;arcSize=10;whiteSpace=wrap;points=[];strokeColor=inherit;fillColor=inherit;"><mxGeometry x="120" y="10" width="100" height="200" as="geometry"/></mxCell>
  <mxCell id="o" value="ORGANISATION" vertex="1" parent="h" style="rounded=1;absoluteArcSize=1;html=1;arcSize=10;whiteSpace=wrap;points=[];strokeColor=inherit;fillColor=inherit;"><mxGeometry x="230" y="10" width="100" height="200" as="geometry"/></mxCell>
  <mxCell id="acc" value="ACCOUNT" vertex="1" parent="1" style="rounded=1;arcSize=10;whiteSpace=wrap;html=1;"><mxGeometry x="600" y="140" width="140" height="60" as="geometry"/></mxCell>
  <mxCell id="held" value="held by" edge="1" parent="1" source="acc" target="h" style="edgeStyle=entityRelationEdgeStyle;endArrow=ERmandOne;startArrow=ERzeroToMany;"><mxGeometry relative="1" as="geometry"/></mxCell>
</root></mxGraphModel></diagram></mxfile>)er";
} // namespace

TEST(Drawio, AChenPageIsDrawnInChensNotationWithItsAttributesWhereTheyWere)
{
    const ImportResult r = import_drawio(kErPages);
    const View* chen = view_of(r.model, "Chen");
    const View* crow = view_of(r.model, "Crow");
    ASSERT_TRUE(chen && crow);
    // A page of Chen's diamonds and tied ellipses, and nothing of another notation, says it; a page
    // of tables does not.
    EXPECT_EQ(chen->notation, std::optional<std::string>("er:chen"));
    EXPECT_FALSE(crow->notation);
    // An attribute drawn outside its owner keeps its place, where Chen's notation draws it; a row
    // is placed by its table.
    const PinAtHint* ssn = pin_of(*chen, "STUDENT.Ssn");
    ASSERT_TRUE(ssn);
    EXPECT_EQ(
        std::tuple(ssn->x, ssn->y, ssn->width, ssn->height), std::tuple(0.0, 100.0, 100.0, 40.0));
    EXPECT_TRUE(pin_of(*chen, "STUDENT.Name.First"));
    EXPECT_FALSE(pin_of(*crow, "Customer.id"));
    EXPECT_TRUE(test::contains(dsl::print(r.model), "notation er:chen"));
}

TEST(Drawio, APageOfTwoNotationsGetsNone)
{
    // A diamond beside a table, or beside a line straight between two entities (which Chen's
    // notation would draw a diamond on), says no one notation.
    for (const std::string& more : { table("t", "Order", { { "PK", "id" } }),
             vertex("c", "COURSE", "whiteSpace=wrap;", "1", 600)
                 + er_edge("ec", "e", "c", "endArrow=none;html=1;") }) {
        const std::string xml = drawio_page(vertex("e", "STUDENT", "whiteSpace=wrap;", "1", 0)
            + vertex("r", "ENROLS", "shape=rhombus;double=1;", "1", 300)
            + vertex("k", "Ssn", "ellipse;fontStyle=4;", "1", 0)
            + er_edge("er", "e", "r", "endArrow=none;html=1;")
            + er_edge("ek", "k", "e", "endArrow=none;html=1;") + more);
        const Model m = import_drawio(xml).model;
        ASSERT_EQ(kind_of(m, "ENROLS"), "er:relationship");
        ASSERT_EQ(kind_of(m, "STUDENT.Ssn"), "er:attribute");
        const View* main = view_of(m, "Main");
        ASSERT_TRUE(main) << more;
        EXPECT_FALSE(main->notation) << more;
        // Its attributes are rows of their entity, which places them: no pin.
        EXPECT_FALSE(pin_of(*main, "STUDENT.Ssn")) << more;
    }
}

TEST(Drawio, ReadsEersSpecializationCirclesAsCategorySets)
{
    const ImportResult r = import_drawio(kEerPage);
    EXPECT_TRUE(r.report.dropped.empty()) << r.report.dropped[0].message;
    const Model& m = r.model;
    EXPECT_EQ(kind_of(m, "EMPLOYEE"), "er:entity");
    // The circle is the set, named for its supertype: its mark its facts, the discriminator on the
    // supertype's line its name.
    const Element* job = m.elements.find("EMPLOYEESet");
    ASSERT_TRUE(job);
    EXPECT_EQ(job->kind, "er:category");
    EXPECT_EQ(job->name, "JobType");
    EXPECT_TRUE(job->facts.empty()); // disjoint and partial: the kind's defaults
    // Each subtype's line runs to the supertype, in the set, with its value as its label; the
    // supertype's line is the set's stem, which the set draws.
    const Relationship* secr = line_of_kind(m, "SECRETARY", "EMPLOYEE", "er:subtype");
    ASSERT_TRUE(secr);
    EXPECT_EQ(secr->member_of, (std::vector<ElementId> { "EMPLOYEESet" }));
    EXPECT_EQ(secr->label, std::optional<std::string>("'Secr'"));
    EXPECT_TRUE(line_of_kind(m, "ENGINEER", "EMPLOYEE", "er:subtype")); // drawn the other way round
    EXPECT_FALSE(relationship_between(m, "EMPLOYEE", "EMPLOYEESet"));
    for (const auto& l : m.relationships) {
        EXPECT_NE(l.source.element, "EMPLOYEESet") << l.id;
    }
    // The stems keep no draw.io cell, and the import says so.
    EXPECT_TRUE(noted(r, "4 line(s) that are a category set's stem")) << notes_of(r);
    // Overlapping; a subset mark says only that the line is a subtype's, and the import says so.
    const Element* part = m.elements.find("PARTSet");
    ASSERT_TRUE(part);
    EXPECT_TRUE(holds(part->facts, "overlap", "overlapping"));
    EXPECT_EQ(part->name, "PARTSet"); // a name not written, which the kind hides
    const Relationship* made = line_of_kind(m, "MANUFACTURED", "PART", "er:subtype");
    ASSERT_TRUE(made);
    EXPECT_FALSE(made->label);
    EXPECT_TRUE(noted(r, "1 subset mark(s) on a specialization's lines"));
    // A double line to the supertype: complete.
    const Element* accounts = m.elements.find("ACCOUNTSet");
    ASSERT_TRUE(accounts);
    EXPECT_TRUE(holds(accounts->facts, "complete"));
    ASSERT_TRUE(line_of_kind(m, "SAVINGS", "ACCOUNT", "er:subtype"));
    // A union: the one subtype's lines to each supertype, which share their source.
    ASSERT_TRUE(line_of_kind(m, "OWNER", "PERSON", "er:subtype"));
    const Relationship* bank = line_of_kind(m, "OWNER", "BANK", "er:subtype");
    ASSERT_TRUE(bank);
    EXPECT_EQ(bank->member_of, (std::vector<ElementId> { "OWNERSet" }));
    // EER is Chen's notation's, and the circles keep their places.
    const View* view = view_of(m, "EER");
    ASSERT_TRUE(view);
    EXPECT_EQ(view->notation, std::optional<std::string>("er:chen"));
    EXPECT_TRUE(pin_of(*view, "EMPLOYEESet"));
    // A subtype line goes to the circle as the set draws it, not by draw.io's route.
    for (const auto& h : view->hints) {
        if (const auto* route = std::get_if<RouteHint>(&h)) {
            EXPECT_NE(route->relationship, secr->id);
        }
    }
    // It reads back from the text.
    test::parse_clean(dsl::print(m));
}

namespace {

    /// An EER page of one disjoint circle under EMPLOYEE, with SECRETARY and ENGINEER below it, its
    /// lines' labels as given (`more` adds cells).
    std::string eer_labels_page(const std::string& stem_label, const std::string& secr,
        const std::string& engr, const std::string& more = { })
    {
        return R"(<mxfile><diagram name="EER"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>
  <mxCell id="emp" value="EMPLOYEE" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="130" y="40" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="c1" value="d" vertex="1" parent="1" style="ellipse;html=1;"><mxGeometry x="175" y="170" width="30" height="30" as="geometry"/></mxCell>
  <mxCell id="sec" value="SECRETARY" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="40" y="300" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="eng" value="ENGINEER" vertex="1" parent="1" style="whiteSpace=wrap;html=1;"><mxGeometry x="220" y="300" width="120" height="50" as="geometry"/></mxCell>
  <mxCell id="l1" value=")"
            + stem_label
            + R"(" edge="1" parent="1" source="emp" target="c1" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  <mxCell id="l2" value=")"
            + secr
            + R"(" edge="1" parent="1" source="c1" target="sec" style="endArrow=none;html=1;"><mxGeometry x="0.9" relative="1" as="geometry"/></mxCell>
  <mxCell id="l3" value=")"
            + engr
            + R"(" edge="1" parent="1" source="eng" target="c1" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>
  )" + more + R"(
</root></mxGraphModel></diagram></mxfile>)";
    }

} // namespace

TEST(Drawio, KeepsTheLabelsOnASpecializationsLines)
{
    // A subtype line's own label at an end, a label of its own at an end, and a label on the stem
    // besides the discriminator.
    const ImportResult r = import_drawio(eer_labels_page("JobType", "'Secr'", "",
        edge_label("e1", "l3", "'Engr'", -0.9) + edge_label("e2", "l1", "by title", 0)));
    EXPECT_TRUE(r.report.dropped.empty()) << r.report.dropped[0].message;
    const Model& m = r.model;
    const Relationship* secr = line_of_kind(m, "SECRETARY", "EMPLOYEE", "er:subtype");
    const Relationship* engr = line_of_kind(m, "ENGINEER", "EMPLOYEE", "er:subtype");
    ASSERT_TRUE(secr && engr);
    EXPECT_EQ(secr->label, std::optional<std::string>("'Secr'"));
    EXPECT_EQ(engr->label, std::optional<std::string>("'Engr'"));
    // A spot along draw.io's line says nothing of the line the set draws.
    for (const Relationship* l : { secr, engr }) {
        EXPECT_FALSE(l->style && l->style->find("labelAt")) << l->id;
    }
    const Element* set = m.elements.find("EMPLOYEESet");
    ASSERT_TRUE(set);
    EXPECT_EQ(set->name, "JobType");
    EXPECT_EQ(set->description, std::optional<std::string>("by title"));
    EXPECT_TRUE(noted(r, "became their set's description")) << notes_of(r);
    // A subset mark at an end or along the line is no label; a cup on a line is one (only a
    // circle's cup is a union).
    const ImportResult marks = import_drawio(eer_labels_page("", "&#8834;", "&#8746;",
        edge_label("e1", "l3", "&#8835;", 0.9) + edge_label("e2", "l3", "&#8834;", 0)));
    const Relationship* marked = line_of_kind(marks.model, "SECRETARY", "EMPLOYEE", "er:subtype");
    const Relationship* cup = line_of_kind(marks.model, "ENGINEER", "EMPLOYEE", "er:subtype");
    ASSERT_TRUE(marked && cup);
    EXPECT_FALSE(marked->label);
    EXPECT_EQ(cup->label, std::optional<std::string>("∪"));
    EXPECT_TRUE(noted(marks, "3 subset mark(s) on a specialization's lines")) << notes_of(marks);
}

TEST(Drawio, AStemsLabelAlongItIsTheDiscriminatorWhenItHasNoneOfItsOwn)
{
    const ImportResult r
        = import_drawio(eer_labels_page("", "", "", edge_label("e1", "l1", "JobType", 0)));
    const Element* set = r.model.elements.find("EMPLOYEESet");
    ASSERT_TRUE(set);
    EXPECT_EQ(set->name, "JobType");
    EXPECT_FALSE(set->description);
    EXPECT_FALSE(noted(r, "became their set's description")) << notes_of(r);
    // The first label along it, and a subset mark is none: the import counts it.
    const ImportResult more = import_drawio(eer_labels_page("", "", "",
        edge_label("e1", "l1", "&#8834;", -0.2) + edge_label("e2", "l1", "JobType", 0)
            + edge_label("e3", "l1", "by title", 0.2)));
    const Element* titled = more.model.elements.find("EMPLOYEESet");
    ASSERT_TRUE(titled);
    EXPECT_EQ(titled->name, "JobType");
    EXPECT_EQ(titled->description, std::optional<std::string>("by title"));
    EXPECT_TRUE(noted(more, "1 subset mark(s)")) << notes_of(more);
    // A subset mark as the stem's own label is counted too, and leaves the label along it the name.
    const ImportResult marked
        = import_drawio(eer_labels_page("&#8834;", "", "", edge_label("e1", "l1", "JobType", 0)));
    const Element* named = marked.model.elements.find("EMPLOYEESet");
    ASSERT_TRUE(named);
    EXPECT_EQ(named->name, "JobType");
    EXPECT_TRUE(noted(marked, "1 subset mark(s)")) << notes_of(marked);
}

TEST(Drawio, TellsASpecializationCircleByItsLinesAndPlace)
{
    // A lettered circle between boxes is a flowchart's connector, or a state, unless its lines are
    // plain and it has one box above it and others below (a union: the other way round).
    auto page = [](const std::string& mark, const std::string& line_style, double sub_y) {
        return drawio_page(vertex("sup", "A", "whiteSpace=wrap;html=1;", 0, 0, 120, 50)
            + vertex("c", mark, "ellipse;html=1;", 45, 100, 30, 30)
            + vertex("s1", "B", "whiteSpace=wrap;html=1;", 0, sub_y, 120, 50)
            + vertex("s2", "C", "whiteSpace=wrap;html=1;", 200, sub_y, 120, 50)
            + er_edge("l1", "sup", "c", line_style) + er_edge("l2", "c", "s1", line_style)
            + er_edge("l3", "c", "s2", line_style));
    };
    EXPECT_EQ(kind_of(import_drawio(page("d", "endArrow=none;", 200)).model, "A"), "er:entity");
    EXPECT_EQ(kind_of(import_drawio(page("o", "endArrow=none;", 200)).model, "A"), "er:entity");
    EXPECT_NE(
        kind_of(import_drawio(page("d", "html=1;", 200)).model, "A"), "er:entity"); // arrowheads
    EXPECT_NE(kind_of(import_drawio(page("X", "endArrow=none;", 200)).model, "A"),
        "er:entity"); // no mark
    EXPECT_NE(kind_of(import_drawio(page("U", "endArrow=none;", 200)).model, "A"),
        "er:entity"); // a union: one below
    EXPECT_NE(kind_of(import_drawio(page("d", "endArrow=none;", 90)).model, "A"),
        "er:entity"); // beside it
    const Model sideways = import_drawio(page("d", "endArrow=none;", 90)).model;
    EXPECT_FALSE(sideways.libraries && !sideways.libraries->empty());
}

TEST(Drawio, ALetteredCircleBesideAnotherLibrarysShapesIsNoSpecialization)
{
    // A circle marked d between plain boxes, with something of another library's on the page: an
    // org chart's photo, a picture box under the circle, a swimlane. None is EER's.
    auto page = [](const std::string& sub_style, const std::string& more) {
        return drawio_page(vertex("sup", "A", "whiteSpace=wrap;html=1;", 0, 0, 120, 50)
            + vertex("c", "d", "ellipse;html=1;", 45, 100, 30, 30)
            + vertex("s1", "B", sub_style, 0, 200, 120, 50)
            + vertex("s2", "C", "whiteSpace=wrap;html=1;", 200, 200, 120, 50)
            + er_edge("l1", "sup", "c", "endArrow=none;")
            + er_edge("l2", "c", "s1", "endArrow=none;")
            + er_edge("l3", "c", "s2", "endArrow=none;") + more);
    };
    const std::string plain = "whiteSpace=wrap;html=1;";
    EXPECT_EQ(kind_of(import_drawio(page(plain, "")).model, "ASet"),
        "er:category"); // the page alone is EER
    // A general shape (a note) is no other library's.
    EXPECT_EQ(
        kind_of(import_drawio(
                    page(plain, vertex("n", "Note", "shape=note;whiteSpace=wrap;", 400, 0, 80, 60)))
                    .model,
            "ASet"),
        "er:category");
    for (const auto& [sub, more] : std::vector<std::pair<std::string, std::string>> {
             { plain,
                 vertex("photo", "Ann", "shape=image;image=data:image/png,x;", 400, 0, 60, 60) },
             { "label;image=data:image/png,x;whiteSpace=wrap;html=1;", "" },
             { plain, vertex("lane", "Team", "swimlane;startSize=20;", 400, 0, 200, 200) },
             // A flowchart: a process and a decision.
             { plain,
                 vertex("start", "Start", "shape=process;whiteSpace=wrap;html=1;", 400, 0, 120, 50)
                     + vertex("dec", "Ok?", "rhombus;whiteSpace=wrap;html=1;", 400, 100, 120, 60)
                     + er_edge("a1", "start", "dec", "endArrow=classic;html=1;") } }) {
        const Model m = import_drawio(page(sub, more)).model;
        for (const auto& e : m.elements) {
            EXPECT_FALSE(e.kind.starts_with("er:")) << e.id << " " << sub << more;
        }
    }
}

TEST(Drawio, ReadsBarkersNestedSubtypesAsSubtypeLines)
{
    const ImportResult r = import_drawio(kBarkerPage);
    EXPECT_TRUE(r.report.dropped.empty()) << r.report.dropped[0].message;
    const Model& m = r.model;
    // The box is the supertype, named by its anchor, which is no element of its own.
    const Element* party = m.elements.find("PARTY");
    ASSERT_TRUE(party);
    EXPECT_EQ(party->kind, "er:entity");
    const std::string* party_cell = party->properties.find("drawio.id");
    ASSERT_TRUE(party_cell);
    EXPECT_EQ(*party_cell, "h");
    for (const auto& e : m.elements) {
        const std::string* cell = e.properties.find("drawio.id");
        EXPECT_FALSE(cell && *cell == "a") << e.id;
    }
    EXPECT_TRUE(noted(r, "1 Barker supertype name(s)")) << notes_of(r);
    const View* barker = view_of(m, "Barker");
    ASSERT_TRUE(barker);
    // Nothing of where the anchor sat is written into the model; the renderer finds the name room.
    for (const char* k : { "spacingLeft", "spacingRight", "verticalAlign" }) {
        EXPECT_FALSE(party->style && party->style->find(k)) << k;
    }
    // Each subtype is an entity beside its supertype, with a subtype line to it; Barker's notation
    // draws it inside again.
    for (const char* sub : { "PERSON", "ORGANISATION" }) {
        const Element* e = m.elements.find(sub);
        ASSERT_TRUE(e) << sub;
        EXPECT_EQ(e->kind, "er:entity") << sub;
        EXPECT_FALSE(e->parent) << sub;
        EXPECT_TRUE(line_of_kind(m, sub, "PARTY", "er:subtype")) << sub;
        // draw.io's `inherit` is the container's colour, here its default: no colour of its own.
        EXPECT_FALSE(e->style && (e->style->find("fill") || e->style->find("stroke"))) << sub;
        EXPECT_TRUE(pin_of(*barker, sub)) << sub;
    }
    const Relationship* held = relationship_between(m, "ACCOUNT", "PARTY");
    ASSERT_TRUE(held);
    EXPECT_EQ(held->kind, std::optional<std::string>("er:relates"));
    EXPECT_EQ(barker->notation, std::optional<std::string>("er:barker"));
    EXPECT_FALSE(test::contains(dsl::print(m), "inherit\"")) << dsl::print(m);
    // Barker's notation draws them inside it, without their lines.
    const LibraryArt library_art = test::builtin_art(m);
    auto drawn = test::ok(resolve_view(m, "Barker", kind_bases(library_art.kinds)));
    draw_in_notation(drawn, notation_art(library_art, drawn.view.notation));
    for (const auto& e : drawn.elements) {
        if (e.id == "PERSON" || e.id == "ORGANISATION") {
            EXPECT_EQ(e.parent, std::optional<std::string>("PARTY")) << e.id;
        }
    }
    for (const auto& l : drawn.relationships) {
        EXPECT_NE(l.kind, std::optional<std::string>("er:subtype")) << l.id;
    }
}

TEST(Drawio, ReadsBarkersSupertypesNestedInOthers)
{
    // ORGANISATION is PARTY's subtype and COMPANY's and AGENCY's supertype.
    const std::string box = "rounded=1;arcSize=10;whiteSpace=wrap;html=1;";
    const std::string anchor = "html=1;shape=mxgraph.er.anchor;whiteSpace=wrap;";
    const ImportResult r = import_drawio(drawio_page(vertex("h", "", box, 0, 0, 600, 300)
        + vertex("a", "PARTY", anchor, 0, 0, 100, 300, "h")
        + vertex("p", "PERSON", box, 110, 20, 120, 260, "h")
        + vertex("o", "", box, 250, 20, 330, 260, "h")
        + vertex("oa", "ORGANISATION", anchor, 0, 0, 110, 260, "o")
        + vertex("c", "COMPANY", box, 110, 20, 90, 220, "o")
        + vertex("g", "AGENCY", box, 220, 20, 90, 220, "o")));
    EXPECT_TRUE(r.report.dropped.empty()) << r.report.dropped[0].message;
    const Model& m = r.model;
    for (const char* id : { "PARTY", "PERSON", "ORGANISATION", "COMPANY", "AGENCY" }) {
        const Element* e = m.elements.find(id);
        ASSERT_TRUE(e) << id;
        EXPECT_EQ(e->kind, "er:entity") << id;
        EXPECT_FALSE(e->parent) << id;
    }
    EXPECT_TRUE(line_of_kind(m, "PERSON", "PARTY", "er:subtype"));
    EXPECT_TRUE(line_of_kind(m, "ORGANISATION", "PARTY", "er:subtype"));
    EXPECT_TRUE(line_of_kind(m, "COMPANY", "ORGANISATION", "er:subtype"));
    EXPECT_TRUE(line_of_kind(m, "AGENCY", "ORGANISATION", "er:subtype"));
    const View* main = view_of(m, "Main");
    ASSERT_TRUE(main);
    EXPECT_EQ(main->notation, std::optional<std::string>("er:barker"));
    EXPECT_TRUE(noted(r, "2 Barker supertype name(s)")) << notes_of(r);
}

TEST(Drawio, ABoxInsideItselfIsNoBarkerSupertype)
{
    // Two anchored boxes, each the other's parent: neither is read as a supertype, and the import
    // ends.
    const std::string box = "rounded=1;whiteSpace=wrap;html=1;";
    const std::string anchor = "html=1;shape=mxgraph.er.anchor;";
    const ImportResult r = import_drawio(drawio_page(vertex("x", "", box, 0, 0, 300, 200, "y")
        + vertex("xa", "X", anchor, 0, 0, 80, 200, "x") + vertex("y", "", box, 0, 0, 300, 200, "x")
        + vertex("ya", "Y", anchor, 0, 0, 80, 200, "y")
        + vertex("s", "S", box, 100, 20, 80, 100, "x")));
    for (const auto& e : r.model.elements) {
        EXPECT_NE(e.kind, "er:entity") << e.id;
    }
}

TEST(Drawio, BarkersSupertypeNameIsDrawnClearOfItsSubtypes)
{
    // In the page as drawn, and laid out.
    const std::string source = dsl::print(import_drawio(kBarkerPage).model)
        + "\nview Layered {\n  include *\n  notation er:barker\n}\n";
    const Model m = test::parse_clean(source).model;
    for (const char* view : { "Barker", "Layered" }) {
        const std::string svg = test::render_with_libraries(m, view);
        const Geometry g = test::layout_with_libraries(m, view);
        const auto name = test::text_box(svg, "PARTY", 5);
        ASSERT_TRUE(name) << view << svg;
        const Box* party = g.nodes.find("PARTY");
        ASSERT_TRUE(party) << view;
        EXPECT_TRUE(name->within(*party)) << view << " " << name->x << "," << name->y;
        for (const char* sub : { "PERSON", "ORGANISATION" }) {
            const Box* b = g.nodes.find(sub);
            ASSERT_TRUE(b) << view << sub;
            EXPECT_FALSE(name->overlaps(*b))
                << view << " " << sub << " " << name->x << "," << name->y;
        }
    }
}

TEST(Drawio, AnInheritedColourIsItsContainers)
{
    const Model m = import_drawio(
        drawio_page(vertex("box", "Box", "fillColor=#dae8fc;strokeColor=#6c8ebf;", 0, 0, 200, 100)
            + vertex("in", "In", "fillColor=inherit;strokeColor=inherit;fontColor=inherit;", 10, 10,
                50, 30, "box")))
                        .model;
    const Model drawn = test::as_drawn(m);
    const Element* in = drawn.elements.find("Box.In");
    ASSERT_TRUE(in && in->style);
    EXPECT_EQ(in->style->find("fill") ? *in->style->find("fill") : "", "#dae8fc");
    EXPECT_EQ(in->style->find("stroke") ? *in->style->find("stroke") : "", "#6c8ebf");
    EXPECT_FALSE(in->style->find("fontColor")); // the container has none of its own
}

TEST(Drawio, AnInheritedColourComesThroughContainersThatInheritIt)
{
    const Model m
        = import_drawio(drawio_page(vertex("box", "Box", "fillColor=#dae8fc;", 0, 0, 300, 200)
                            + vertex("mid", "Mid", "fillColor=inherit;", 10, 10, 200, 150, "box")
                            + vertex("in", "In", "fillColor=inherit;", 10, 10, 50, 30, "mid")))
              .model;
    const Model drawn = test::as_drawn(m);
    for (const char* id : { "Box.Mid", "Box.Mid.In" }) {
        const Element* e = drawn.elements.find(id);
        ASSERT_TRUE(e && e->style) << id;
        EXPECT_EQ(e->style->find("fill") ? *e->style->find("fill") : "", "#dae8fc") << id;
    }
}

TEST(Drawio, AnImportedEntityRelationPagePrintsItsFacts)
{
    const Model m = import_drawio(kErPages).model;
    const std::string text = dsl::print(m);
    // The facts print; the key column's text stays only where it says more than they do (a
    // numbered foreign key), and a fontStyle only where it is more than the key row's look.
    EXPECT_TRUE(test::contains(text, "key true")) << text;
    EXPECT_TRUE(test::contains(text, "foreign true")) << text;
    EXPECT_TRUE(test::contains(text, R"(alternate "AK1")")) << text;
    EXPECT_TRUE(test::contains(text, R"(prop "drawio.key" "PK,FK1")")) << text;
    EXPECT_FALSE(test::contains(text, R"(prop "drawio.key" "AK1")")) << text;
    EXPECT_FALSE(test::contains(text, R"(prop "drawio.key" "PK")")) << text;
    EXPECT_FALSE(test::contains(text, "fontStyle=5")) << text;
    EXPECT_FALSE(test::contains(text, R"(style "fontStyle=20")"))
        << text; // a partial key's dotted underline: its fact's
    // An er line or element whose look is all its kind's prints no empty style.
    for (std::size_t start = 0; start < text.size();) {
        const std::size_t end = std::min(text.find('\n', start), text.size());
        const std::string line = text.substr(start, end - start);
        if (test::contains(line, "-[er:") || test::contains(line, "= er:")) {
            EXPECT_FALSE(test::contains(line, "style \"\"")) << line;
        }
        start = end + 1;
    }
    // And they come back from the text, which the draw.io export writes back as the key column.
    const Model back = test::parse_clean(text).model;
    const Geometry g = test::layout_with_libraries(back, "Crow");
    const std::string exported
        = export_drawio(back, { DrawioPage { "Crow", g.nodes, g.edges } }, test::builtin_art(back));
    EXPECT_TRUE(test::contains(exported, R"(value="PK,FK1")")) << exported;
    EXPECT_TRUE(test::contains(exported, R"(value="AK1")")) << exported; // from the fact
    const Model again = import_drawio(exported).model;
    ASSERT_TRUE(again.elements.find("Customer.id"));
    EXPECT_TRUE(holds(again.elements.find("Customer.id")->facts, "key"));
    EXPECT_EQ(
        dsl::print(again).find("fontStyle=4\""), std::string::npos); // no underline of its own
}

namespace {
    /// The draw.io cell `id` of `xml`, from its `<mxCell` to the end of its line.
    std::string cell_text(const std::string& xml, std::string_view id)
    {
        const std::size_t at = xml.find("id=\"" + std::string(id) + "\"");
        if (at == std::string::npos) {
            return { };
        }
        const std::size_t start = xml.rfind('<', at);
        return xml.substr(start, xml.find('\n', at) - start);
    }

    /// `m` with element `id`'s facts replaced by `facts`.
    void set_facts(Model& m, const std::string& id, Facts facts)
    {
        Element edited = *m.elements.find(id);
        edited.facts = std::move(facts);
        m.elements.set(std::string(id), std::move(edited));
    }

    /// `m` exported as draw.io, view `view` laid out with the built-in libraries (export_page).
    std::string export_view(const Model& m, const std::string& view)
    {
        return export_page(m, view);
    }
} // namespace

TEST(Drawio, AnErRowsEditedFactsWinOverItsKeptKeyText)
{
    Model m = import_drawio(kErPages).model;
    ASSERT_EQ(*m.elements.find("Order.customer_id")->properties.find("drawio.key"), "PK,FK1");
    // Unedited, draw.io's numbered text goes back.
    EXPECT_TRUE(test::contains(cell_text(export_view(m, "Crow"), "or1-key"), R"(value="PK,FK1")"));
    // Without the foreign key, the facts' marks go back, and the key does not come back.
    set_facts(m, "Order.customer_id", { Fact { "key", { "true" }, FactValueKind::Word } });
    std::string exported = export_view(m, "Crow");
    EXPECT_TRUE(test::contains(cell_text(exported, "or1-key"), R"(value="PK")")) << exported;
    Model again = import_drawio(exported).model;
    EXPECT_TRUE(holds(again.elements.find("Order.customer_id")->facts, "key"));
    EXPECT_FALSE(holds(again.elements.find("Order.customer_id")->facts, "foreign"));
    // Without the key: a foreign key alone, its name not underlined, still numbered as draw.io had
    // it.
    set_facts(m, "Order.customer_id", { Fact { "foreign", { "true" }, FactValueKind::Word } });
    exported = export_view(m, "Crow");
    EXPECT_TRUE(test::contains(cell_text(exported, "or1-key"), R"(value="FK1")")) << exported;
    EXPECT_FALSE(test::contains(cell_text(exported, "or1-name"), "fontStyle")) << exported;
    again = import_drawio(exported).model;
    EXPECT_FALSE(holds(again.elements.find("Order.customer_id")->facts, "key"));
    EXPECT_TRUE(holds(again.elements.find("Order.customer_id")->facts, "foreign"));
    // A key added to a row: its mark, and the key row's bold underline on its name.
    set_facts(m, "Customer.email",
        { Fact { "alternate", { "AK1" }, FactValueKind::Text },
            Fact { "key", { "true" }, FactValueKind::Word } });
    exported = export_view(m, "Crow");
    EXPECT_TRUE(test::contains(cell_text(exported, "cr2-key"), R"(value="PK,AK1")")) << exported;
    EXPECT_TRUE(test::contains(cell_text(exported, "cr2-name"), "fontStyle=5;")) << exported;
    again = import_drawio(exported).model;
    EXPECT_TRUE(holds(again.elements.find("Customer.email")->facts, "key"));
    EXPECT_TRUE(holds(again.elements.find("Customer.email")->facts, "alternate", "AK1"));
}

TEST(Drawio, AnErRowsKeptKeyTextGoesBackWhileItSaysItsFacts)
{
    // Key column texts in other spellings than the marks the kind draws, and a key row underlined
    // but not bold.
    std::string pages = kErPages;
    auto replace = [&](std::string_view from, std::string_view to) {
        const std::size_t at = pages.find(from);
        ASSERT_NE(at, std::string::npos) << from;
        pages.replace(at, from.size(), to);
    };
    replace(R"(value="PK,FK1")", R"(value="FK1,FK2")");
    replace(R"(id="cr2k" value="AK1")", R"(id="cr2k" value="FK1,AK1")");
    replace("align=left;fontStyle=5;", "align=left;fontStyle=4;");
    // A row of one cell, its name underlined: no key column, a plain underline its own.
    replace(R"(<mxCell id="ord")",
        R"(<mxCell id="or2" value="" vertex="1" parent="ord" style="shape=tableRow;horizontal=0;startSize=0;">)"
        R"(<mxGeometry y="60" width="200" height="30" as="geometry"/></mxCell>)"
        R"(<mxCell id="or2n" value="note" vertex="1" parent="or2" style="shape=partialRectangle;connectable=0;fontStyle=4;">)"
        R"(<mxGeometry width="200" height="30" as="geometry"/></mxCell>)"
        R"(<mxCell id="or3" value="" vertex="1" parent="ord" style="shape=tableRow;horizontal=0;startSize=0;">)"
        R"(<mxGeometry y="90" width="200" height="30" as="geometry"/></mxCell>)"
        R"(<mxCell id="or3n" value="code" vertex="1" parent="or3" style="shape=partialRectangle;connectable=0;fontStyle=5;">)"
        R"(<mxGeometry width="200" height="30" as="geometry"/></mxCell><mxCell id="ord")");
    Model m = import_drawio(pages).model;
    EXPECT_EQ(*m.elements.find("Order.customer_id")->properties.find("drawio.key"), "FK1,FK2");
    EXPECT_EQ(*m.elements.find("Customer.email")->properties.find("drawio.key"), "FK1,AK1");
    const Model drawn = test::as_drawn(m);
    const Element& id = *drawn.elements.find("Customer.id");
    ASSERT_TRUE(id.style && id.style->find("fontStyle"));
    EXPECT_EQ(*id.style->find("fontStyle"), "4"); // not the palette's key row: its own
    std::string exported = export_view(m, "Crow");
    EXPECT_TRUE(test::contains(cell_text(exported, "or1-key"), R"(value="FK1,FK2")")) << exported;
    EXPECT_TRUE(test::contains(cell_text(exported, "cr2-key"), R"(value="FK1,AK1")")) << exported;
    EXPECT_TRUE(test::contains(cell_text(exported, "cr1-name"), "fontStyle=4;")) << exported;
    const Element* note = cell(drawn, "or2");
    ASSERT_TRUE(note && note->style && note->style->find("fontStyle"));
    EXPECT_EQ(*note->style->find("fontStyle"), "4");
    EXPECT_TRUE(test::contains(cell_text(exported, "or2-name"), "fontStyle=4;")) << exported;
    // A one-cell row in the palette's key row look: a key, its look all the kind's, written back.
    const Element* code = cell(drawn, "or3");
    ASSERT_TRUE(code);
    EXPECT_TRUE(holds(code->facts, "key"));
    EXPECT_FALSE(code->style) << dsl::print(m);
    EXPECT_TRUE(test::contains(cell_text(exported, "or3-name"), "fontStyle=5;")) << exported;
    // A key added to the row: its mark, beside the numbered foreign keys.
    Element row = *m.elements.find("Order.customer_id");
    row.facts.push_back(Fact { "key", { "true" }, FactValueKind::Word });
    m.elements.set(std::string("Order.customer_id"), std::move(row));
    exported = export_view(m, "Crow");
    EXPECT_TRUE(test::contains(cell_text(exported, "or1-key"), R"(value="PK,FK1,FK2")"))
        << exported;
}

TEST(Drawio, AnErRowsDottedUnderlineIsAPartialKey)
{
    // A row whose key column says `PK` and whose name has a dotted underline too, bold as draw.io's
    // key row: a partial key, its look all the kind's. And a text cell in a table, read as an
    // attribute by nested(), with a dotted underline.
    std::string pages = kErPages;
    auto replace = [&](std::string_view from, std::string_view to) {
        const std::size_t at = pages.find(from);
        ASSERT_NE(at, std::string::npos) << from;
        pages.replace(at, from.size(), to);
    };
    replace("align=left;fontStyle=5;", "align=left;fontStyle=21;");
    replace(R"(<mxCell id="ord")",
        R"(<mxCell id="cx" value="nickname" vertex="1" parent="cust" style="text;fontStyle=20;">)"
        R"(<mxGeometry y="90" width="200" height="30" as="geometry"/></mxCell><mxCell id="ord")");
    // A row whose key column says only `FK`, its name underlined dotted and bold: a partial key
    // that is a foreign key.
    replace(R"(id="cr2k" value="AK1")", R"(id="cr2k" value="FK")");
    replace(
        R"(value="email" vertex="1" parent="cr2" style="shape=partialRectangle;connectable=0;fillColor=none;")",
        R"(value="email" vertex="1" parent="cr2" style="shape=partialRectangle;connectable=0;fillColor=none;fontStyle=21;")");
    Model m = import_drawio(pages).model;
    const Element& email = *m.elements.find("Customer.email");
    EXPECT_TRUE(holds(email.facts, "partial"));
    EXPECT_TRUE(holds(email.facts, "foreign"));
    EXPECT_FALSE(holds(email.facts, "key"));
    EXPECT_FALSE(email.style && email.style->find("fontStyle"));
    const Element& id = *m.elements.find("Customer.id");
    EXPECT_TRUE(holds(id.facts, "partial"));
    EXPECT_FALSE(holds(id.facts, "key"));
    EXPECT_FALSE(id.style && id.style->find("fontStyle"));
    const Element* nick = cell(m, "cx");
    ASSERT_TRUE(nick);
    EXPECT_TRUE(holds(nick->facts, "partial"));
    EXPECT_FALSE(holds(nick->facts, "key"));
    // A key made partial comes back partial, with no style of its own.
    m = import_drawio(kErPages).model;
    set_facts(m, "Customer.id", { Fact { "partial", { "true" }, FactValueKind::Word } });
    const std::string exported = export_view(m, "Crow");
    EXPECT_TRUE(test::contains(cell_text(exported, "cr1-name"), "fontStyle=21;")) << exported;
    const Model again = import_drawio(exported).model;
    const Element& back = *again.elements.find("Customer.id");
    EXPECT_TRUE(holds(back.facts, "partial"));
    EXPECT_FALSE(holds(back.facts, "key"));
    EXPECT_FALSE(back.style) << dsl::print(again);
}

TEST(Drawio, AListItemsDashesAreItsDerivedFactBothWays)
{
    // A List item with dashes is derived, the dashes the kind's.
    std::string pages = kErPages;
    const std::string from = R"(parent="sup" style="text;strokeColor=none;fillColor=none;")";
    const std::size_t at = pages.find(from);
    ASSERT_NE(at, std::string::npos);
    pages.replace(
        at, from.size(), R"(parent="sup" style="text;strokeColor=none;fillColor=none;dashed=1;")");
    // And a dashed text cell nested in a table, which nested() reads.
    const std::size_t ord = pages.find(R"(<mxCell id="ord")");
    ASSERT_NE(ord, std::string::npos);
    pages.insert(ord,
        R"(<mxCell id="cy" value="age" vertex="1" parent="cust" style="text;dashed=1;">)"
        R"(<mxGeometry y="90" width="200" height="30" as="geometry"/></mxCell>)");
    const Model imported = import_drawio(pages).model;
    const Element* dashed = cell(imported, "sup1");
    ASSERT_TRUE(dashed);
    EXPECT_TRUE(holds(dashed->facts, "derived"));
    EXPECT_FALSE(dashed->style && dashed->style->find("dashed"));
    const Element* nested = cell(imported, "cy");
    ASSERT_TRUE(nested);
    EXPECT_EQ(nested->kind, "er:attribute");
    EXPECT_TRUE(holds(nested->facts, "derived"));
    EXPECT_FALSE(nested->style && nested->style->find("dashed"));
    // One made derived exports dashed and comes back derived, with no style of its own.
    Model m = import_drawio(kErPages).model;
    const std::string id = cell(m, "sup1")->id;
    set_facts(m, id, { Fact { "derived", { "true" }, FactValueKind::Word } });
    const std::string exported = export_view(m, "Crow");
    EXPECT_TRUE(test::contains(cell_text(exported, "sup1"), "dashed=1;")) << exported;
    const Model again = import_drawio(exported).model;
    const Element* back = cell(again, "sup1");
    ASSERT_TRUE(back);
    EXPECT_TRUE(holds(back->facts, "derived"));
    EXPECT_FALSE(back->style) << dsl::print(again);
}

TEST(Drawio, AChenAttributesFactLooksAreTheKinds)
{
    const Model m = import_drawio(kErPages).model;
    // A derived attribute's dashes and a partial key's dotted underline are their facts' looks.
    const Element* age = cell(m, "age");
    const Element* pk = cell(m, "pk");
    ASSERT_TRUE(age && pk);
    EXPECT_TRUE(holds(age->facts, "derived"));
    EXPECT_FALSE(age->style && age->style->find("dashed"));
    EXPECT_TRUE(holds(pk->facts, "partial"));
    EXPECT_FALSE(pk->style && pk->style->find("fontStyle"));
    // An own style over them wins on export: dashes on an attribute that is not derived.
    Model edited = m;
    Element nm = *cell(edited, "nm");
    nm.style.emplace();
    nm.style->set("dashed", "1");
    std::string id = nm.id;
    edited.elements.set(std::move(id), std::move(nm));
    const std::string exported = export_view(edited, "Chen");
    EXPECT_TRUE(test::contains(cell_text(exported, "nm"), "dashed=1;")) << exported;
    EXPECT_TRUE(test::contains(cell_text(exported, "age"), "dashed=1;")) << exported;
    EXPECT_TRUE(test::contains(cell_text(exported, "pk"), "fontStyle=20;")) << exported;
}

namespace {
    /// A crow's foot page of `n` tables of three rows (a key, a numbered foreign key, a plain one),
    /// each table's foreign key row joined to the one before.
    std::string er_tables(int n)
    {
        std::string cells;
        for (int i = 0; i < n; ++i) {
            const std::string t = "t" + std::to_string(i);
            cells += R"(<mxCell id=")" + t + R"(" value="T)" + std::to_string(i)
                + R"(" vertex="1" parent="1" style="shape=table;startSize=30;container=1;childLayout=tableLayout;html=1;">)"
                + R"(<mxGeometry x=")" + std::to_string(250 * i)
                + R"(" y="0" width="200" height="120" as="geometry"/></mxCell>)";
            const std::array<std::pair<const char*, const char*>, 3> rows { { { "PK", "id" },
                { "FK1", "parent_id" }, { "", "name" } } };
            for (std::size_t r = 0; r < rows.size(); ++r) {
                const std::string row = t + "r" + std::to_string(r);
                cells += R"(<mxCell id=")" + row + R"(" value="" vertex="1" parent=")" + t
                    + R"(" style="shape=tableRow;horizontal=0;startSize=0;fillColor=none;"><mxGeometry y=")"
                    + std::to_string(30 + 30 * r)
                    + R"(" width="200" height="30" as="geometry"/></mxCell>)" + R"(<mxCell id=")"
                    + row + R"(k" value=")" + rows[r].first + R"(" vertex="1" parent=")" + row
                    + R"(" style="shape=partialRectangle;connectable=0;fontStyle=1;"><mxGeometry width="40" height="30" as="geometry"/></mxCell>)"
                    + R"(<mxCell id=")" + row + R"(n" value=")" + rows[r].second
                    + R"(" vertex="1" parent=")" + row
                    + R"(" style="shape=partialRectangle;connectable=0;align=left;"><mxGeometry x="40" width="160" height="30" as="geometry"/></mxCell>)";
            }
            if (i > 0) {
                cells += R"(<mxCell id="e)" + std::to_string(i)
                    + R"(" edge="1" parent="1" source=")" + t + R"(r1" target="t)"
                    + std::to_string(i - 1)
                    + R"(r0" style="edgeStyle=entityRelationEdgeStyle;endArrow=ERmandOne;startArrow=ERmany;"><mxGeometry relative="1" as="geometry"/></mxCell>)";
            }
        }
        return R"(<mxfile><diagram name="Crow"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>)"
            + cells + "</root></mxGraphModel></diagram></mxfile>";
    }

} // namespace

// Four times the tables should take about four times as long to import and to export; sixteen
// would be quadratic. The bound leaves room for noise and sanitizers.
TEST(Cost, ErTablesImportAndExportInLinearTime)
{
    {
        const Model few = import_drawio(er_tables(3)).model;
        ASSERT_TRUE(few.elements.find("T1.parent_id"));
        EXPECT_TRUE(holds(few.elements.find("T1.parent_id")->facts, "foreign"));
    }
    struct Timed {
        double import = 0, export_ = 0;
    };
    auto timed = [](int n) {
        const std::string text = er_tables(n);
        const Model m = import_drawio(text).model;
        const Geometry g = test::layout_with_libraries(m, "Crow");
        const LibraryArt art = test::builtin_art(m);
        Timed t;
        t.import = test::fastest_seconds(
            [&] { EXPECT_FALSE(import_drawio(text).model.elements.empty()); });
        t.export_ = test::fastest_seconds([&] {
            EXPECT_FALSE(
                export_drawio(m, { DrawioPage { "Crow", g.nodes, g.edges } }, art).empty());
        });
        return t;
    };
    const Timed small = timed(50), large = timed(200);
    EXPECT_LT(large.import, 9 * small.import + 0.005)
        << small.import << " s for 50, " << large.import << " s for 200";
    EXPECT_LT(large.export_, 9 * small.export_ + 0.005)
        << small.export_ << " s for 50, " << large.export_ << " s for 200";
}

namespace {

    /// EER pages: one circle under one supertype with `n` subtypes (`wide`), or `n` circles each
    /// under a supertype of its own with two subtypes.
    std::string eer_page_of(int n, bool wide)
    {
        std::string cells;
        auto box = [&](const std::string& id, double x, double y) {
            cells += vertex(id, id, "whiteSpace=wrap;html=1;", x, y, 100, 40);
        };
        auto line = [&](const std::string& id, const std::string& from, const std::string& to) {
            cells += er_edge(id, from, to, "endArrow=none;html=1;");
        };
        for (int c = 0; c < (wide ? 1 : n); ++c) {
            const std::string k = std::to_string(c);
            const double x = c * 400.0;
            box("SUP" + k, x, 0);
            cells += vertex("c" + k, "d", "ellipse;html=1;", x + 35, 100, 30, 30);
            line("s" + k, "SUP" + k, "c" + k);
            for (int i = 0; i < (wide ? n : 2); ++i) {
                const std::string sub = "SUB" + k + "_" + std::to_string(i);
                box(sub, x + i * 120.0, 200);
                line("l" + sub, "c" + k, sub);
            }
        }
        return drawio_page(cells);
    }

    /// A Barker supertype with `n` subtypes side by side (`wide`), or `n` supertypes each inside
    /// the one before with one subtype of its own.
    std::string barker_page_of(int n, bool wide)
    {
        const std::string box = "rounded=1;whiteSpace=wrap;html=1;";
        const std::string anchor = "html=1;shape=mxgraph.er.anchor;";
        std::string cells;
        if (wide) {
            cells += vertex("h", "", box, 0, 0, 120.0 * n + 120, 200)
                + vertex("a", "TOP", anchor, 0, 0, 100, 200, "h");
            for (int i = 0; i < n; ++i) {
                cells += vertex("s" + std::to_string(i), "S" + std::to_string(i), box,
                    110 + i * 120.0, 10, 100, 180, "h");
            }
            return drawio_page(cells);
        }
        std::string parent = "1";
        for (int i = 0; i < n; ++i) {
            const std::string k = std::to_string(i);
            cells += vertex("h" + k, "", box, 10, 10, 300, 200, parent)
                + vertex("a" + k, "T" + k, anchor, 0, 0, 80, 200, "h" + k)
                + vertex("s" + k, "S" + k, box, 90, 10, 60, 100, "h" + k);
            parent = "h" + k;
        }
        // The innermost holds its subtype only.
        return drawio_page(cells);
    }

    /// `n` containers each inside the one before, the outermost filled, the others `fill`
    /// (`inherit` or a colour of their own).
    std::string nested_page_of(int n, const std::string& fill)
    {
        std::string cells = vertex("b0", "B0", "fillColor=#dae8fc;", 0, 0, 300, 200);
        for (int i = 1; i < n; ++i) {
            cells += vertex("b" + std::to_string(i), "B" + std::to_string(i),
                "fillColor=" + fill + ";", 1, 1, 280, 180, "b" + std::to_string(i - 1));
        }
        return drawio_page(cells);
    }

} // namespace

TEST(Cost, EerCirclesAndBarkerSubtypesImportInLinearTime)
{
    {
        const Model wide = import_drawio(eer_page_of(3, true)).model;
        ASSERT_EQ(kind_of(wide, "SUP0Set"), "er:category");
        ASSERT_TRUE(line_of_kind(wide, "SUB0_2", "SUP0", "er:subtype"));
        const Model many = import_drawio(eer_page_of(3, false)).model;
        ASSERT_EQ(kind_of(many, "SUP2Set"), "er:category");
        ASSERT_TRUE(
            line_of_kind(import_drawio(barker_page_of(3, true)).model, "S2", "TOP", "er:subtype"));
        ASSERT_TRUE(
            line_of_kind(import_drawio(barker_page_of(3, false)).model, "T2", "T1", "er:subtype"));
    }
    auto ratio = [](const std::function<std::string(int)>& page, const char* what) {
        const std::string small = page(50), large = page(200);
        const double a = test::fastest_seconds(
            [&] { EXPECT_FALSE(import_drawio(small).model.elements.empty()); });
        const double b = test::fastest_seconds(
            [&] { EXPECT_FALSE(import_drawio(large).model.elements.empty()); });
        EXPECT_LT(b, 9 * a + 0.005) << what << ": " << a << " s for 50, " << b << " s for 200";
    };
    ratio([](int n) { return eer_page_of(n, true); }, "one circle, many subtypes");
    ratio([](int n) { return eer_page_of(n, false); }, "many circles");
    ratio([](int n) { return barker_page_of(n, true); }, "one supertype, many subtypes");
}

TEST(Cost, DeepBarkerSupertypesAndInheritedColoursAddLittleToADeepPage)
{
    // A page nested `n` deep costs what its depth costs (its ids grow with it); Barker's supertypes
    // and `inherit` colours add a part of that, not another factor of `n`.
    constexpr int kDepth = 150;
    const Model inherited = test::as_drawn(import_drawio(nested_page_of(3, "inherit")).model);
    const Element* inner = inherited.elements.find("B0.B1.B2");
    ASSERT_TRUE(inner && inner->style && inner->style->find("fill"));
    EXPECT_EQ(*inner->style->find("fill"), "#dae8fc");
    // `inherit` adds what the depth costs anyway, not more: 75 deep against 300 deep.
    auto added = [](int depth) {
        const std::string plain = nested_page_of(depth, "#ffffff"),
                          inherit = nested_page_of(depth, "inherit");
        const double own = test::fastest_seconds(
            [&] { EXPECT_FALSE(import_drawio(plain).model.elements.empty()); });
        const double lent = test::fastest_seconds(
            [&] { EXPECT_FALSE(import_drawio(inherit).model.elements.empty()); });
        return std::pair { own, lent };
    };
    const auto [own_small, lent_small] = added(kDepth / 2);
    const auto [own, lent] = added(kDepth * 2);
    // Against the same page with colours of its own: no dearer, in proportion, four times as deep.
    EXPECT_LT(lent / own, 1.5 * lent_small / own_small + 0.25)
        << own_small << " s with their own colours and " << lent_small << " s inherited "
        << kDepth / 2 << " deep; " << own << " s and " << lent << " s " << kDepth * 2 << " deep";
    const std::string barker = barker_page_of(kDepth * 2, false);
    const double nested = test::fastest_seconds(
        [&] { EXPECT_FALSE(import_drawio(barker).model.elements.empty()); });
    EXPECT_LT(nested, 4 * own + 0.005)
        << own << " s for plain boxes, " << nested << " s for Barker's";
}

TEST(Drawio, AnErKeyRowsNameIsBoldAndUnderlinedOnExport)
{
    const Model m = import_drawio(kErPages).model;
    ASSERT_FALSE(m.elements.find("Customer.id")->style); // its fontStyle 5 was the kind's
    const std::string exported = export_view(m, "Crow");
    EXPECT_TRUE(test::contains(cell_text(exported, "cr1-name"), "fontStyle=5;")) << exported;
    EXPECT_FALSE(test::contains(cell_text(exported, "cr2-name"), "fontStyle")) << exported;
}

TEST(Drawio, AChenShapesKeptLookFollowsItsEditedFacts)
{
    Model m = import_drawio(kErPages).model;
    const std::string ssn = cell(m, "ssn")->id;
    const std::string phones = cell(m, "phones")->id;
    const std::string age = cell(m, "age")->id;
    const std::string has = cell(m, "has")->id;
    // Unedited, each keeps draw.io's style as it was.
    std::string exported = export_view(m, "Chen");
    EXPECT_TRUE(test::contains(cell_text(exported, "ssn"), "fontStyle=4;")) << exported;
    EXPECT_TRUE(test::contains(cell_text(exported, "phones"), "shape=doubleEllipse;")) << exported;
    EXPECT_TRUE(test::contains(cell_text(exported, "has"), "double=1;")) << exported;
    set_facts(m, ssn, { });
    set_facts(m, phones, { });
    set_facts(m, age, { Fact { "key", { "true" }, FactValueKind::Word } });
    set_facts(m, has, { });
    exported = export_view(m, "Chen");
    EXPECT_FALSE(test::contains(cell_text(exported, "ssn"), "fontStyle")) << exported;
    EXPECT_FALSE(test::contains(cell_text(exported, "phones"), "doubleEllipse")) << exported;
    EXPECT_TRUE(test::contains(cell_text(exported, "age"), "fontStyle=4;")) << exported;
    EXPECT_FALSE(test::contains(cell_text(exported, "age"), "dashed")) << exported;
    EXPECT_FALSE(test::contains(cell_text(exported, "has"), "double=1")) << exported;
    const Model again = import_drawio(exported).model;
    EXPECT_FALSE(holds(cell(again, "ssn")->facts, "key"));
    EXPECT_FALSE(holds(cell(again, "phones")->facts, "multivalued"));
    EXPECT_TRUE(holds(cell(again, "age")->facts, "key"));
    EXPECT_FALSE(holds(cell(again, "age")->facts, "derived"));
    EXPECT_FALSE(holds(cell(again, "has")->facts, "identifying"));
}

TEST(Drawio, AChenShapesLookFollowsItsEditedFactsAfterATextRoundTrip)
{
    // Printed, the shared keys move into tag blocks; the export reads them back as the item's own
    // style, so the same edit exports the same cells as on the model the import made.
    Model imported = import_drawio(kErPages).model;
    auto parsed = dsl::parse(dsl::print(imported));
    Model& read = parsed.model;
    for (Model* m : { &imported, &read }) {
        set_facts(*m, cell(*m, "ssn")->id, { });
        set_facts(*m, cell(*m, "age")->id, { Fact { "key", { "true" }, FactValueKind::Word } });
    }
    const std::string want = export_view(imported, "Chen"), got = export_view(read, "Chen");
    for (const char* id : { "ssn", "age", "phones", "has" }) {
        EXPECT_EQ(cell_text(got, id), cell_text(want, id)) << id;
    }
}

TEST(Drawio, ATableRowOfAnotherKindKeepsItsLabelOnExport)
{
    Model m = import_drawio(kErPages).model;
    Element row = *m.elements.find("Customer.email");
    row.kind.clear();
    std::string id = row.id;
    m.elements.set(std::move(id), std::move(row));
    const std::string exported = export_view(m, "Crow");
    EXPECT_TRUE(test::contains(cell_text(exported, "cr2"), R"(value="email")")) << exported;
    EXPECT_TRUE(cell_text(exported, "cr2-name").empty()) << exported;
}

TEST(Drawio, AnImportedMultiplicityDrawsItsFootWhenEdited)
{
    Model m = import_drawio(kErPages).model;
    const Relationship* places = relationship_between(m, "Customer", "Order");
    ASSERT_TRUE(places);
    // Only this line ends in zero or many.
    std::string svg = test::render_with_libraries(m, "Crow");
    EXPECT_TRUE(test::contains(svg, "dd-m-ERzeroToMany")) << svg;
    EXPECT_FALSE(test::contains(svg, "dd-m-ERoneToMany")) << svg;
    Relationship edited = *places;
    edited.target_end.multiplicity = "1..*";
    std::string id = edited.id;
    m.relationships.set(std::move(id), std::move(edited));
    svg = test::render_with_libraries(m, "Crow");
    EXPECT_TRUE(test::contains(svg, "dd-m-ERoneToMany")) << svg;
    EXPECT_FALSE(test::contains(svg, "dd-m-ERzeroToMany")) << svg;
}

/// `m` with the multiplicities of the line from `from` to `to` set.
void set_ends(Model& m, std::string_view from, std::string_view to,
    std::optional<std::string> source, std::optional<std::string> target)
{
    const Relationship* found = relationship_between(m, from, to);
    ASSERT_TRUE(found) << from << " -> " << to;
    Relationship edited = *found;
    edited.source_end.multiplicity = std::move(source);
    edited.target_end.multiplicity = std::move(target);
    std::string id = edited.id;
    m.relationships.set(std::move(id), std::move(edited));
}

TEST(Drawio, AnEntityRelationPageRoundTrips)
{
    Model first = import_drawio(kErPages).model;
    // Chen's (1,1) on a relationship's end, and a relationship end edited since the import.
    set_ends(first, "STUDENT", "HAS", "1", "1");
    set_ends(first, "STUDENT", "Registration", std::nullopt, "2..5");
    const std::string exported = export_page(first);
    // A crow's foot already says its multiplicity, and a double line its total participation.
    EXPECT_FALSE(test::contains(exported, "places-target-multiplicity")) << exported;
    // A relationship's end goes back as Chen's pair, which the import reads at that end.
    EXPECT_TRUE(test::contains(exported, "p1-target-multiplicity\" value=\"(1,1)\"")) << exported;
    EXPECT_TRUE(test::contains(exported, "p3-target-multiplicity\" value=\"(2,5)\"")) << exported;
    EXPECT_FALSE(test::contains(exported, "value=\"1..*\"")) << exported;
    const ImportResult again = import_drawio(exported);
    EXPECT_TRUE(again.report.dropped.empty()) << again.report.dropped[0].message;
    const Model& m = again.model;
    int er_elements = 0;
    for (const auto& e : first.elements) {
        if (!e.kind.starts_with("er:")) {
            continue;
        }
        ++er_elements;
        const Element* back = m.elements.find(e.id);
        ASSERT_TRUE(back) << e.id;
        EXPECT_EQ(back->kind, e.kind) << e.id;
        EXPECT_EQ(back->facts, e.facts) << e.id;
        EXPECT_EQ(back->classifiers, e.classifiers) << e.id; // a row's type column
    }
    EXPECT_GT(er_elements, 0); // the page's kinds are the er library's
    EXPECT_EQ(
        m.elements.find("Order.customer_id")->classifiers, (std::vector<std::string> { "uuid" }));
    for (const auto& r : first.relationships) {
        if (!r.kind) {
            continue;
        }
        const Relationship* back = relationship_between(m, r.source.element, r.target.element);
        ASSERT_TRUE(back) << r.id;
        EXPECT_EQ(back->kind, r.kind) << r.id;
        EXPECT_EQ(back->source_end, r.source_end) << r.id;
        EXPECT_EQ(back->target_end, r.target_end) << r.id;
    }
}

TEST(Drawio, AnEditedMultiplicityComesBackFromTheDrawioExport)
{
    Model m = import_drawio(kErPages).model;
    // A crow's foot to another, and one no crow's foot draws.
    for (const auto& [from, to, source, target] :
        { std::tuple { "Customer", "Order", std::optional<std::string>("0..1"),
              std::optional<std::string>("1..*") },
            std::tuple { "Supplier", "Category", std::optional<std::string>("2..5"),
                std::optional<std::string>() } }) {
        Relationship edited = *relationship_between(m, from, to);
        edited.source_end.multiplicity = source;
        edited.target_end.multiplicity = target;
        std::string id = edited.id;
        m.relationships.set(std::move(id), std::move(edited));
    }
    const Geometry g = test::layout_with_libraries(m, "Crow");
    const std::string exported
        = export_drawio(m, { DrawioPage { "Crow", g.nodes, g.edges } }, test::builtin_art(m));
    // The edited ends' crow's feet are redrawn, and only a multiplicity no foot draws is a label.
    EXPECT_TRUE(test::contains(exported, "startArrow=ERzeroToOne;")) << exported;
    EXPECT_TRUE(test::contains(exported, "endArrow=ERoneToMany;")) << exported;
    EXPECT_TRUE(test::contains(exported, "startFill=0;endFill=0;")) << exported;
    EXPECT_FALSE(test::contains(exported, "places-source-multiplicity")) << exported;
    EXPECT_TRUE(test::contains(exported, "value=\"2..5\"")) << exported;
    EXPECT_TRUE(test::contains(exported, "endArrow=none;")) << exported;
    const Model back = import_drawio(exported).model;
    const Relationship* places = relationship_between(back, "Customer", "Order");
    ASSERT_TRUE(places);
    EXPECT_EQ(places->source_end.multiplicity, std::optional<std::string>("0..1"));
    EXPECT_EQ(places->target_end.multiplicity, std::optional<std::string>("1..*"));
    EXPECT_EQ(
        places->label, std::optional<std::string>("places")); // its verb, without a multiplicity
    const Relationship* groups = relationship_between(back, "Supplier", "Category");
    ASSERT_TRUE(groups);
    EXPECT_EQ(groups->source_end.multiplicity, std::optional<std::string>("2..5"));
    EXPECT_FALSE(groups->target_end.multiplicity);
}

TEST(Drawio, KeepsTheEndsOfEdgesThatShareAnId)
{
    const std::string xml = drawio_page(vertex("a", "A", "whiteSpace=wrap;")
        + vertex("b", "B", "whiteSpace=wrap;", "1", 300)
        + er_edge("l", "a", "b", "endArrow=ERmany;startArrow=ERmandOne;")
        + er_edge("l", "b", "a", "endArrow=ERzeroToOne;"));
    const Model m = import_drawio(xml).model;
    const Relationship* ab = relationship_between(m, "A", "B");
    const Relationship* ba = relationship_between(m, "B", "A");
    ASSERT_TRUE(ab && ba);
    EXPECT_EQ(ab->source_end.multiplicity, std::optional<std::string>("1"));
    EXPECT_EQ(ab->target_end.multiplicity, std::optional<std::string>("*"));
    EXPECT_EQ(ba->target_end.multiplicity, std::optional<std::string>("0..1"));
}

TEST(Drawio, AddsAShapeInATiedAttributeAfterIt)
{
    // The shape comes first in the file; it still lands in the ellipse, in its owner.
    const std::string xml = drawio_page(vertex("x", "", "rounded=0;", "k")
        + vertex("k", "Ssn", "ellipse;fontStyle=4;", "1", 300)
        + vertex("e", "STUDENT", "whiteSpace=wrap;", "1", 0)
        + er_edge("t", "k", "e", "endArrow=none;"));
    const Model m = import_drawio(xml).model;
    EXPECT_EQ(kind_of(m, "STUDENT.Ssn"), "er:attribute");
    const Element* inside = nullptr;
    for (const auto& e : m.elements) {
        if (const std::string* id = e.properties.find("drawio.id"); id && *id == "x") {
            inside = &e;
        }
    }
    ASSERT_TRUE(inside);
    EXPECT_EQ(inside->parent, std::optional<std::string>("STUDENT.Ssn"));
}

TEST(Drawio, KeepsAFlowchartWithADoubleEllipseAsItWas)
{
    const std::string xml = drawio_page(vertex("s", "Start", "ellipse;whiteSpace=wrap;")
        + vertex("w", "Do work", "rounded=0;whiteSpace=wrap;", "1", 150)
        + vertex("d", "Done?", "rhombus;whiteSpace=wrap;", "1", 300)
        + vertex("e", "End", "ellipse;shape=doubleEllipse;whiteSpace=wrap;", "1", 450)
        + er_edge("a", "s", "w", "html=1;") + er_edge("b", "w", "d", "html=1;")
        + er_edge("c", "d", "e", "html=1;"));
    const ImportResult r = import_drawio(xml);
    EXPECT_TRUE(!r.model.libraries || r.model.libraries->empty());
    for (const auto& e : r.model.elements) {
        EXPECT_FALSE(e.kind.starts_with("er:")) << e.id;
    }
    for (const auto& l : r.model.relationships) {
        EXPECT_FALSE(l.kind) << l.id;
    }
    EXPECT_EQ(kind_of(r.model, "Done"), "decision");
}

TEST(Drawio, ARelationshipsEndComesBackAtItsEnd)
{
    // Written as Chen's pair, by one grammar both ways: a many alone is (0,N), back as 0..*.
    for (const auto& [target, pair, back_as] : { std::tuple { "N", "(0,N)", "0..*" },
             std::tuple { "M", "(0,N)", "0..*" }, std::tuple { "n", "(0,N)", "0..*" },
             std::tuple { "*", "(0,N)", "0..*" }, std::tuple { " 1..*", "(1,N)", "1..*" },
             std::tuple { "0..1", "(0,1)", "0..1" }, std::tuple { "(4,N)", "(4,N)", "4..*" } }) {
        Model m = import_drawio(kErPages).model;
        set_ends(m, "STUDENT", "HAS", "1", target);
        const std::string exported = export_page(m, "Chen");
        EXPECT_TRUE(test::contains(
            exported, std::string("p1-target-multiplicity\" value=\"") + pair + "\""))
            << target;
        const ImportResult again = import_drawio(exported);
        const Relationship* line = relationship_between(again.model, "STUDENT", "HAS");
        ASSERT_TRUE(line) << target;
        EXPECT_EQ(line->source_end.multiplicity, std::optional<std::string>("1")) << target;
        EXPECT_EQ(line->target_end.multiplicity, std::optional<std::string>(back_as)) << target;
        EXPECT_FALSE(line->label) << target;
    }
    // Text that is no multiplicity cannot be a pair: it goes as written, and the import says where
    // it put it.
    Model m = import_drawio(kErPages).model;
    set_ends(m, "STUDENT", "HAS", "1", "many");
    const ImportResult again = import_drawio(export_page(m, "Chen"));
    const Relationship* line = relationship_between(again.model, "STUDENT", "HAS");
    ASSERT_TRUE(line);
    EXPECT_EQ(line->source_end.role, std::optional<std::string>("many"));
    EXPECT_TRUE(
        std::any_of(again.report.notes.begin(), again.report.notes.end(), [](const std::string& n) {
            return n.find("1 label(s) at the relationship end of participation lines are not "
                          "multiplicities")
                != std::string::npos;
        }));
}

TEST(DrawioEr, WritesAMultiplicityAsChensPair)
{
    using drawio_er::pair_of;
    EXPECT_EQ(pair_of("1"), std::optional<std::string>("(1,1)"));
    EXPECT_EQ(pair_of("1..*"), std::optional<std::string>("(1,N)"));
    EXPECT_EQ(pair_of(" 1 .. n "), std::optional<std::string>("(1,N)"));
    EXPECT_EQ(pair_of("2..5"), std::optional<std::string>("(2,5)"));
    EXPECT_EQ(pair_of("(4,M)"), std::optional<std::string>("(4,N)"));
    for (const char* many : { "*", "n", "N", "M" }) {
        EXPECT_EQ(pair_of(many), std::optional<std::string>("(0,N)")) << many;
    }
    for (const char* no : { "many", "", "N..1" }) {
        EXPECT_FALSE(pair_of(no)) << no;
    }
    // And back: range_of reads each pair as the range it came from.
    for (const char* m : { "1", "1..*", "0..1", "2..5", "0..*" }) {
        EXPECT_EQ(drawio_er::range_of(*pair_of(m)), m) << m;
    }
    EXPECT_EQ(drawio_er::least_of("1..*"), 1);
    EXPECT_EQ(drawio_er::least_of("(4,N)"), 4);
    EXPECT_EQ(drawio_er::least_of("*"), 0);
    EXPECT_EQ(drawio_er::least_of("N"), 0);
    EXPECT_EQ(drawio_er::least_of("many"), 0);
}

TEST(Drawio, AnEditedDoubleLineComesBackFromTheDrawioExport)
{
    // DEPENDENT's total participation in HAS is a double line; an edit that drops the lower bound
    // of 1 drops the double line, and one that keeps it keeps it.
    for (const auto& [target, link] : { std::pair { std::optional<std::string>(), false },
             std::pair { std::optional<std::string>("0..*"), false },
             std::pair { std::optional<std::string>("2..5"), true },
             std::pair { std::optional<std::string>("1..*"), true } }) {
        Model m = import_drawio(kErPages).model;
        set_ends(m, "DEPENDENT", "HAS", std::nullopt, target);
        const std::string exported = export_page(m, "Chen");
        const Model back = import_drawio(exported).model;
        const Relationship* line = relationship_between(back, "DEPENDENT", "HAS");
        ASSERT_TRUE(line) << target.value_or("none");
        EXPECT_EQ(line->target_end.multiplicity, target) << exported;
        EXPECT_FALSE(line->source_end.multiplicity) << exported;
        const std::string* style = line->properties.find("drawio.style");
        ASSERT_TRUE(style);
        EXPECT_EQ(test::contains(*style, "shape=link"), link) << exported;
    }
}

TEST(Drawio, KeepsAUmlDoubleLinesMultiplicityLabel)
{
    // Only Chen's participation line draws a lower bound with a double line.
    const std::string xml = drawio_page(vertex("a", "Order", "whiteSpace=wrap;")
        + vertex("b", "Item", "whiteSpace=wrap;", "1", 300)
        + R"(<mxCell id="l" value="" edge="1" parent="1" source="a" target="b" style="shape=link;endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>)"
          R"(<mxCell id="m" value="1..*" vertex="1" connectable="0" parent="l" style="edgeLabel;html=1;"><mxGeometry x="1" relative="1" as="geometry"/></mxCell>)");
    const Model first = import_drawio(xml).model;
    const Relationship* line = relationship_between(first, "Order", "Item");
    ASSERT_TRUE(line);
    ASSERT_EQ(line->kind, std::optional<std::string>("uml:associates"));
    ASSERT_EQ(line->target_end.multiplicity, std::optional<std::string>("1..*"));
    const Geometry g = test::layout_with_libraries(first, "Main");
    const std::string exported = export_drawio(
        first, { DrawioPage { "Main", g.nodes, g.edges } }, test::builtin_art(first));
    EXPECT_TRUE(test::contains(exported, "value=\"1..*\"")) << exported;
    const Model again = import_drawio(exported).model;
    const Relationship* back = relationship_between(again, "Order", "Item");
    ASSERT_TRUE(back);
    EXPECT_EQ(back->target_end.multiplicity, std::optional<std::string>("1..*"));
}

TEST(Drawio, KeepsATypeCellAQuarterOfItsRow)
{
    // Order.customer_id's cells: key, name and its type, uuid.
    auto widths = [](const std::string& name_width) {
        Model m = import_drawio(kErPages).model;
        Element row = *m.elements.find("Order.customer_id");
        row.properties.set("drawio.nameWidth", name_width);
        std::string key = row.id;
        m.elements.set(std::move(key), std::move(row));
        const Geometry g = test::layout_with_libraries(m, "Crow");
        const std::string exported
            = export_drawio(m, { DrawioPage { "Crow", g.nodes, g.edges } }, test::builtin_art(m));
        auto width_of = [&](const std::string& id) {
            const std::size_t at = exported.find("id=\"" + id + "\"");
            EXPECT_NE(at, std::string::npos) << id;
            const std::size_t w = exported.find("width=\"", at) + 7;
            return std::stod(exported.substr(w, exported.find('"', w) - w));
        };
        return std::pair { width_of("or1-name"), width_of("or1-type") };
    };
    auto [name, type] = widths("100000");
    EXPECT_NEAR(name / (name + type), 0.5, 0.01); // the whole row: half
    std::tie(name, type) = widths("0"); // no name cell is 0 wide: half
    EXPECT_NEAR(name, type, 0.01);
    const auto [kept_name, kept_type] = widths("1");
    EXPECT_NEAR(kept_name, 1, 0.01); // a width that leaves room is kept
    // Just under the whole row: three quarters.
    const double left = kept_name + kept_type;
    std::tie(name, type) = widths(js_number_string(left - 1));
    EXPECT_NEAR(name, left * 0.75, 0.01);
    EXPECT_NEAR(type, left * 0.25, 0.01);
}

TEST(Drawio, GivesATypeAddedToARowARoomOfItsOwn)
{
    // Customer.id came without a type column: its name took the row.
    Model m = import_drawio(kErPages).model;
    Element id = *m.elements.find("Customer.id");
    id.classifiers = { "uuid" };
    std::string key = id.id;
    m.elements.set(std::move(key), std::move(id));
    const Geometry g = test::layout_with_libraries(m, "Crow");
    const std::string exported
        = export_drawio(m, { DrawioPage { "Crow", g.nodes, g.edges } }, test::builtin_art(m));
    const std::size_t at = exported.find("id=\"cr1-type\"");
    ASSERT_NE(at, std::string::npos) << exported;
    const std::string cell = exported.substr(at, exported.find("</mxCell>", at) - at);
    EXPECT_FALSE(test::contains(cell, "width=\"0\"")) << cell;
    const Model again = import_drawio(exported).model;
    const Element* back = again.elements.find("Customer.id");
    ASSERT_TRUE(back);
    EXPECT_EQ(back->classifiers, (std::vector<std::string> { "uuid" }));
}

TEST(Drawio, ReversesAParticipationLineWithItsEnds)
{
    // Drawn from the diamond to the entity, with a crow's foot and fixed ends: read from the
    // entity.
    const std::string xml = drawio_page(vertex("e", "Order", "whiteSpace=wrap;", "1", 0)
        + vertex("r", "places", "shape=rhombus;double=1;", "1", 300)
        + R"(<mxCell id="l" edge="1" parent="1" source="r" target="e" style="endArrow=ERoneToMany;startArrow=none;exitX=0;exitY=0.5;entryX=1;entryY=0.5;"><mxGeometry relative="1" as="geometry"><Array as="points"><mxPoint x="200" y="10"/><mxPoint x="150" y="20"/></Array></mxGeometry></mxCell>)");
    const Model first = import_drawio(xml).model;
    const Relationship* line = relationship_between(first, "Order", "places");
    ASSERT_TRUE(line);
    EXPECT_EQ(line->kind, std::optional<std::string>("er:participates"));
    EXPECT_EQ(line->source_end.multiplicity, std::optional<std::string>("1..*"));
    EXPECT_EQ(*line->properties.find("drawio.style"),
        "startArrow=ERoneToMany;endArrow=none;entryX=0;entryY=0.5;exitX=1;exitY=0.5;");
    const View& view = *first.views.begin();
    ASSERT_EQ(view.hints.size(), 3u);
    const auto& route = std::get<RouteHint>(view.hints[2]);
    EXPECT_EQ(route.points, (std::vector<Point> { { 150, 20 }, { 200, 10 } }));
    EXPECT_EQ(route.exit, (std::optional<Point>(Point { 1, 0.5 })));
    EXPECT_EQ(route.entry, (std::optional<Point>(Point { 0, 0.5 })));
    // And it comes back the same way.
    const Geometry g = test::layout_with_libraries(first, "Main");
    const Model back = import_drawio(
        export_drawio(first, { DrawioPage { "Main", g.nodes, g.edges } }, test::builtin_art(first)))
                           .model;
    const Relationship* again = relationship_between(back, "Order", "places");
    ASSERT_TRUE(again);
    EXPECT_EQ(again->kind, line->kind);
    EXPECT_EQ(again->source_end, line->source_end);
    EXPECT_EQ(*again->properties.find("drawio.style"), *line->properties.find("drawio.style"));
}

TEST(Drawio, AnErLineKeepsItsArrowheadsThroughADrawioRoundTrip)
{
    // Drawn from the diamond: a double line (no arrowheads painted) and a plain line naming no
    // endArrow (draw.io paints a classic one); and drawn from the entity, a crow's foot at its
    // start and no endArrow. Each keeps the same look after export and import.
    struct Case {
        const char* style;
        bool from_diamond;
        std::optional<std::string> start, end;
    };
    for (const Case& c : { Case { "shape=link;html=1;", true, std::nullopt, std::nullopt },
             Case { "html=1;", true, "classic", std::nullopt },
             Case { "startArrow=ERmany;html=1;", false, std::nullopt, "classic" } }) {
        const std::string xml = drawio_page(vertex("e", "DEPENDENT", "whiteSpace=wrap;", "1", 0)
            + vertex("r", "HAS", "shape=rhombus;double=1;", "1", 300)
            + R"(<mxCell id="l" edge="1" parent="1" source=")" + (c.from_diamond ? "r" : "e")
            + R"(" target=")" + (c.from_diamond ? "e" : "r") + R"(" style=")" + c.style
            + R"("><mxGeometry relative="1" as="geometry"/></mxCell>)");
        const Model first = import_drawio(xml).model;
        const Model drawn = test::as_drawn(first);
        const Relationship* line = relationship_between(drawn, "DEPENDENT", "HAS");
        ASSERT_TRUE(line) << c.style;
        EXPECT_EQ(line->kind, std::optional<std::string>("er:participates")) << c.style;
        auto arrow = [](const Relationship& r, const char* key) -> std::optional<std::string> {
            const std::string* v = r.style ? r.style->find(key) : nullptr;
            return v ? std::optional<std::string>(*v) : std::nullopt;
        };
        EXPECT_EQ(arrow(*line, "startArrow"), c.start) << c.style << dsl::print(first);
        EXPECT_EQ(arrow(*line, "endArrow"), c.end) << c.style << dsl::print(first);
        const Model back = test::as_drawn(import_drawio(export_page(first, "Main")).model);
        const Relationship* again = relationship_between(back, "DEPENDENT", "HAS");
        ASSERT_TRUE(again) << c.style;
        EXPECT_EQ(again->style, line->style) << c.style << dsl::print(back);
        EXPECT_EQ(*again->properties.find("drawio.style"), *line->properties.find("drawio.style"))
            << c.style;
    }
}

TEST(Drawio, ReadsAnErLinesOwnLabelAtAnEndAsThatEnds)
{
    // Chen's `N` dragged to the entity's end of the line is that end's, as a label on it would be.
    auto page = [](const std::string& line) {
        return drawio_page(vertex("e", "STUDENT", "whiteSpace=wrap;", "1", 0)
            + vertex("r", "ENROLS", "shape=rhombus;double=1;", "1", 300) + line);
    };
    const Model own = import_drawio(
        page(
            R"(<mxCell id="l" value="N" edge="1" parent="1" source="e" target="r" style="endArrow=none;html=1;"><mxGeometry x="-1" relative="1" as="geometry"/></mxCell>)"))
                          .model;
    const Model child = import_drawio(
        page(
            R"(<mxCell id="l" value="" edge="1" parent="1" source="e" target="r" style="endArrow=none;html=1;"><mxGeometry relative="1" as="geometry"/></mxCell>)"
            R"(<mxCell id="m" value="N" vertex="1" connectable="0" parent="l" style="edgeLabel;html=1;"><mxGeometry x="-1" relative="1" as="geometry"/></mxCell>)"))
                            .model;
    const Relationship* a = relationship_between(own, "STUDENT", "ENROLS");
    const Relationship* b = relationship_between(child, "STUDENT", "ENROLS");
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    EXPECT_TRUE(a->source_end.multiplicity) << dsl::print(own);
    EXPECT_EQ(a->source_end, b->source_end) << dsl::print(own);
    EXPECT_EQ(a->target_end, b->target_end) << dsl::print(own);
    EXPECT_FALSE(a->label) << dsl::print(own);
}

namespace {

    /// Whether the model uses the library `name`.
    bool uses_library(const Model& m, std::string_view name)
    {
        return m.libraries && std::ranges::any_of(*m.libraries, [&](const LibraryUse& u) {
            return u.name == name;
        });
    }

} // namespace

TEST(Drawio, ReadsAPageWithMarksOfTwoKindsByOneOrder)
{
    // UML before entity relation: an «interface» box makes a UML page, whatever its crow's foot
    // says, and the import says so.
    const std::string uml
        = drawio_page(vertex("i", "«interface»\nShape", "whiteSpace=wrap;html=1;", "1", 0)
            + vertex("c", "Circle", "whiteSpace=wrap;", "1", 300)
            + er_edge("l", "c", "i", "endArrow=ERmandOne;startArrow=ERzeroToMany;"));
    const ImportResult u = import_drawio(uml);
    EXPECT_FALSE(uses_library(u.model, "er")) << dsl::print(u.model);
    EXPECT_TRUE(std::ranges::any_of(u.report.notes,
        [](const auto& n) { return n.find("were read as UML pages") != std::string::npos; }));
    // Entity relation before flowchart: a double diamond is a relationship, not a decision, beside
    // a parallelogram too.
    const std::string chen = drawio_page(vertex("e", "STUDENT", "whiteSpace=wrap;", "1", 0)
        + vertex("r", "ENROLS", "shape=rhombus;double=1;", "1", 300)
        + vertex("p", "Data", "shape=parallelogram;perimeter=parallelogramPerimeter;", "1", 600)
        + er_edge("l", "e", "r", "endArrow=none;"));
    const Model m = import_drawio(chen).model;
    EXPECT_EQ(kind_of(m, "ENROLS"), "er:relationship") << dsl::print(m);
    EXPECT_FALSE(uses_library(m, "flowchart")) << dsl::print(m);
    // But a double diamond alone does not make a flowchart ER: beside a terminator, it is a
    // decision.
    const std::string flow
        = drawio_page(vertex("t", "Start", "shape=mxgraph.flowchart.terminator;", "1", 0)
            + vertex("d", "OK?", "shape=rhombus;double=1;", "1", 300)
            + vertex("p", "Data", "shape=parallelogram;perimeter=parallelogramPerimeter;", "1", 600)
            + er_edge("a", "t", "d", "") + er_edge("b", "d", "p", ""));
    const Model f = import_drawio(flow).model;
    EXPECT_FALSE(uses_library(f, "er")) << dsl::print(f);
    const Element* decision = cell(f, "d");
    ASSERT_TRUE(decision) << dsl::print(f);
    EXPECT_EQ(decision->kind, "decision") << dsl::print(f);
    // Unless another mark only ER draws is there too.
    const Model both = import_drawio(
        drawio_page(vertex("t", "Start", "shape=mxgraph.flowchart.terminator;", "1", 0)
            + vertex("d", "ENROLS", "shape=rhombus;double=1;", "1", 300)
            + vertex("x", "Registration", "shape=associativeEntity;whiteSpace=wrap;", "1", 600)
            + er_edge("a", "x", "d", "endArrow=none;")))
                           .model;
    EXPECT_TRUE(uses_library(both, "er")) << dsl::print(both);
}

TEST(Drawio, NotesLinesFromAShapeToItself)
{
    const ImportResult r = import_drawio(drawio_page(
        vertex("a", "A", "rounded=0;", "1", 0) + er_edge("l", "a", "a", "endArrow=classic;")));
    EXPECT_TRUE(std::ranges::any_of(r.report.notes,
        [](const auto& n) { return n.find("from a shape to itself") != std::string::npos; }));
}

TEST(Drawio, NestsAnAttributeInAnOwnerInAContainer)
{
    const std::string xml = drawio_page(vertex("g", "Group", "rounded=1;", "1", 0, 400)
        + vertex("e", "STUDENT", "whiteSpace=wrap;", "g", 20)
        + vertex("k", "Ssn", "ellipse;fontStyle=4;", "1", 500)
        + er_edge("t", "k", "e", "endArrow=none;"));
    const ImportResult r = import_drawio(xml);
    EXPECT_EQ(kind_of(r.model, "Group.STUDENT"), "er:entity");
    EXPECT_EQ(kind_of(r.model, "Group.STUDENT.Ssn"), "er:attribute");
    EXPECT_TRUE(r.model.relationships.empty()); // the tie is the nesting
}

TEST(Drawio, KeepsKanbanAndTChartTablesAsTheyWere)
{
    // The general palette's tables: a kanban column with a header, a T-chart without one.
    const std::string xml
        = drawio_page(table("k", "To do", { { "Write", "the docs" } },
                          "shape=table;startSize=30;container=1;childLayout=tableLayout;")
            + table("t", "", { { "Pros", "Cons" } },
                "shape=table;startSize=1;container=1;childLayout=tableLayout;"));
    const ImportResult r = import_drawio(xml);
    EXPECT_TRUE(!r.model.libraries || r.model.libraries->empty());
    for (const auto& e : r.model.elements) {
        EXPECT_FALSE(e.kind.starts_with("er:")) << e.id;
    }
    EXPECT_EQ(kind_of(r.model, "To_do"), "process");
}

TEST(Drawio, ImportsLargeEntityRelationPagesInTime)
{
    // A few thousand tables, joined in a row by crow's feet, and a long Chen chain of parts.
    std::string cells;
    constexpr int kTables = 3000;
    for (int i = 0; i < kTables; ++i) {
        const std::string id = "t" + std::to_string(i);
        cells += table(
            id, "T" + std::to_string(i), { { "PK", "id" }, { "FK1", "other_id" }, { "", "name" } });
        if (i > 0) {
            cells += er_edge("l" + std::to_string(i), "t" + std::to_string(i - 1), id,
                "endArrow=ERzeroToMany;startArrow=ERmandOne;");
        }
    }
    constexpr int kChain = 1000;
    cells += vertex("e", "E", "whiteSpace=wrap;");
    for (int i = 0; i < kChain; ++i) {
        cells += vertex("a" + std::to_string(i), "A" + std::to_string(i), "ellipse;");
        cells += er_edge("c" + std::to_string(i), "a" + std::to_string(i),
            i == 0 ? "e" : "a" + std::to_string(i - 1), "endArrow=none;");
    }
    const auto start = std::chrono::steady_clock::now();
    const ImportResult r = import_drawio(drawio_page(cells));
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(30));
    EXPECT_EQ(kind_of(r.model, "T2999.other_id"), "er:attribute");
    EXPECT_EQ(r.model.relationships.size(), static_cast<std::size_t>(kTables - 1));
    std::string deepest = "E";
    for (int i = 0; i < kChain; ++i) {
        deepest += ".A" + std::to_string(i);
    }
    EXPECT_EQ(kind_of(r.model, deepest), "er:attribute");
}

} // namespace drawio_er_test
