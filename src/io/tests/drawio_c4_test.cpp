// draw.io's C4 palette read as C4 kinds (drawio_c4), and written back as the palette's cells.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "../src/drawio_c4.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/model/views.hpp"
#include "helpers.hpp"

namespace drawio_c4_test {

using namespace dd;
using namespace dd::io;
namespace c4 = dd::io::drawio_c4;

namespace {

    using Values = c4::Values;

    std::string page(const std::string& cells)
    {
        return R"(<mxfile><diagram name="Main"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>)"
            + cells + "</root></mxGraphModel></diagram></mxfile>";
    }

    /// A cell of draw.io's C4 palette: an `<object>` with its C4 data, the label its template.
    std::string c4_cell(const std::string& id, const std::string& type, const std::string& name,
        const std::string& style, double x, double y, double w, double h,
        const std::string& more = "")
    {
        return "<object id=\"" + id + "\" placeholders=\"1\" c4Type=\"" + type + "\" c4Name=\""
            + name + "\" label=\"&lt;b&gt;%c4Name%&lt;/b&gt;&lt;div&gt;[%c4Type%]&lt;/div&gt;\" "
            + more + "><mxCell style=\"" + style + "\" vertex=\"1\" parent=\"1\"><mxGeometry x=\""
            + std::to_string(x) + "\" y=\"" + std::to_string(y) + "\" width=\"" + std::to_string(w)
            + "\" height=\"" + std::to_string(h) + "\" as=\"geometry\"/></mxCell></object>";
    }

    /// A C4 cell whose label is `label` (raw XML attribute text), not the palette's template.
    std::string c4_labelled(const std::string& id, const std::string& type,
        const std::string& label, const std::string& style, double x, double y, double w, double h,
        const std::string& more = "")
    {
        return "<object id=\"" + id + "\" placeholders=\"1\" c4Type=\"" + type + "\" label=\""
            + label + "\" " + more + "><mxCell style=\"" + style
            + "\" vertex=\"1\" parent=\"1\"><mxGeometry x=\"" + std::to_string(x) + "\" y=\""
            + std::to_string(y) + "\" width=\"" + std::to_string(w) + "\" height=\""
            + std::to_string(h) + "\" as=\"geometry\"/></mxCell></object>";
    }

    std::string c4_line(const std::string& id, const std::string& source, const std::string& target,
        const std::string& more)
    {
        return "<object id=\"" + id
            + "\" placeholders=\"1\" c4Type=\"Relationship\" label=\"%c4Description%\" " + more
            + "><mxCell style=\"endArrow=blockThin;html=1;metaEdit=1;\" edge=\"1\" parent=\"1\" "
              "source=\""
            + source + "\" target=\"" + target
            + "\"><mxGeometry relative=\"1\" as=\"geometry\"/></mxCell></object>";
    }

    const char* const kPerson
        = "html=1;fillColor=#083F75;fontColor=#ffffff;shape=mxgraph.c4.person2;metaEdit=1;";
    const char* const kExternalPerson
        = "html=1;fillColor=#6C6477;fontColor=#ffffff;shape=mxgraph.c4.person2;metaEdit=1;";
    const char* const kSystem = "rounded=1;html=1;fillColor=#1061B0;fontColor=#ffffff;metaEdit=1;";
    const char* const kContainer
        = "rounded=1;html=1;fillColor=#23A2D9;fontColor=#ffffff;metaEdit=1;";
    const char* const kData = "shape=cylinder3;size=15;html=1;fillColor=#23A2D9;metaEdit=1;";
    const char* const kBus
        = "shape=cylinder3;size=15;direction=south;html=1;fillColor=#23A2D9;metaEdit=1;";
    const char* const kBrowser
        = "shape=mxgraph.c4.webBrowserContainer2;html=1;fillColor=#23A2D9;metaEdit=1;";
    const char* const kHexagon = "shape=hexagon;size=50;html=1;fillColor=#23A2D9;metaEdit=1;";
    const char* const kBoundary
        = "rounded=1;dashed=1;fillColor=none;html=1;metaEdit=1;connectable=0;";

    /// The keys a deployment node's label may show.
    constexpr std::array<std::string_view, 5> kNodeKeys { "c4Description", "c4Instances", "c4Name",
        "c4Technology", "c4Type" };

    const Element* cell(const Model& m, const std::string& id)
    {
        for (const auto& e : m.elements) {
            if (const std::string* p = e.properties.find("drawio.id"); p && *p == id) {
                return &e;
            }
        }
        return nullptr;
    }

    const Relationship* line(const Model& m, const std::string& id)
    {
        for (const auto& r : m.relationships) {
            if (const std::string* p = r.properties.find("drawio.id"); p && *p == id) {
                return &r;
            }
        }
        return nullptr;
    }

    /// The model exported to draw.io, its one view laid out.
    std::string round_trip(const Model& m)
    {
        auto view = dd::test::ok(resolve_view(m, "Main"));
        auto geometry = dd::test::ok(layout(view, create_measure()));
        return export_drawio(m, { DrawioPage { "Main", geometry.nodes, geometry.edges } });
    }

    void set_kind(Model& m, const std::string& id, const std::string& kind)
    {
        Element changed = *cell(m, id);
        changed.kind = kind;
        m.elements.set(changed.id, changed);
    }

} // namespace

TEST(DrawioC4, ReadsEachPaletteEntryAsItsKind)
{
    auto kind = [](const std::string& type, const std::string& style) -> std::string {
        std::vector<std::string> names;
        Values values;
        drawio::parse_style(style, names, values);
        auto e = c4::vertex_element(names, values, Values { { "c4Type", type } }, "");
        return e ? std::string(e->kind.library ? "c4:" : "") + std::string(e->kind.kind) : "";
    };
    EXPECT_EQ(kind("Person", kPerson), "person");
    EXPECT_EQ(kind("Software System", kSystem), "system");
    EXPECT_EQ(kind("Container", kContainer), "container");
    EXPECT_EQ(kind("Container", kData), "database");
    EXPECT_EQ(kind("Container", kBus), "queue");
    EXPECT_EQ(kind("Container", kBrowser), "c4:browserapp");
    EXPECT_EQ(
        kind("Container", "shape=mxgraph.c4.mobileDeviceContainer;metaEdit=1;"), "c4:mobileapp");
    EXPECT_EQ(kind("Container", kHexagon), "container"); // a microservice's hexagon is a look
    EXPECT_EQ(kind("Component", kContainer), "component");
    EXPECT_EQ(kind("Software System", kData), "database");
    EXPECT_EQ(kind("SystemScopeBoundary", kBoundary), "system");
    EXPECT_EQ(kind("ContainerScopeBoundary", kBoundary), "container");
    EXPECT_EQ(kind("Deployment Node", kBoundary), "c4:node");
    EXPECT_EQ(kind("Infrastructure Node", kSystem), "c4:infrastructure");
    EXPECT_EQ(kind("Container Instance", kData), "database");
    // A diagram title (a text cell, which the palette calls a boundary) and anything else are none.
    EXPECT_EQ(kind("ContainerScopeBoundary", "text;html=1;metaEdit=1;"), "");
    EXPECT_EQ(kind("Widget", kSystem), "");
}

TEST(DrawioC4, ExternalByFillOrType)
{
    std::vector<std::string> names;
    Values style;
    drawio::parse_style(kExternalPerson, names, style);
    EXPECT_TRUE(c4::vertex_element(names, style, Values { { "c4Type", "Person" } }, "")->external);
    Values system;
    drawio::parse_style(kSystem, names, system);
    EXPECT_FALSE(c4::vertex_element(names, system, Values { { "c4Type", "Software System" } }, "")
            ->external);
    EXPECT_TRUE(
        c4::vertex_element(names, system, Values { { "c4Type", "External Software System" } }, "")
            ->external);
}

TEST(DrawioC4, BoundaryApplicationAndNodeCount)
{
    std::vector<std::string> names;
    Values style;
    drawio::parse_style(kBoundary, names, style);
    auto enterprise = c4::vertex_element(names, style,
        Values { { "c4Type", "SystemScopeBoundary" }, { "c4Application", "Enterprise" } }, "");
    EXPECT_EQ(enterprise->kind.kind, "group");
    EXPECT_TRUE(enterprise->boundary); // its systems are `in` it
    auto node = c4::vertex_element(
        names, style, Values { { "c4Type", "Deployment Node" }, { "c4Instances", "x3" } }, "");
    EXPECT_EQ(node->instances, std::optional<std::string>("3"));
}

TEST(DrawioC4, SmallestBoundaryHoldsABox)
{
    const std::vector<c4::PageBox> boxes {
        { { 0, 0, 1000, 1000 }, true }, // 0: outer boundary
        { { 10, 10, 500, 500 }, true }, // 1: inner boundary
        { { 20, 20, 100, 100 }, false }, // 2: inside both
        { { 600, 600, 100, 100 }, false }, // 3: inside the outer only
        { { 900, 900, 200, 200 }, false }, // 4: across the outer's edge
        { { 0, 0, 1000, 1000 }, true }, // 5: a twin of the outer
    };
    EXPECT_EQ(c4::enclosing(boxes), (std::vector<int> { -1, 0, 1, 0, -1, -1 }));
}

TEST(DrawioC4, ImportsNamesTechnologyDescriptionAndBoundaries)
{
    const std::string xml = page(c4_cell("b", "SystemScopeBoundary", "Bank", kBoundary, 0, 200, 600,
                                     300, "c4Application=\"Software System\"")
        + c4_cell(
            "u", "Person", "Customer", kPerson, 200, 0, 120, 100, "c4Description=\"Banks with us\"")
        + c4_cell("x", "Person", "Partner", kExternalPerson, 400, 0, 120, 100)
        + c4_cell("w", "Container", "Web", kBrowser, 20, 250, 160, 100, "c4Technology=\"Angular\"")
        + c4_cell("d", "Container", "DB", kData, 300, 250, 160, 100, "c4Technology=\"Oracle\"")
        + c4_cell("a", "Container", "API", kHexagon, 20, 380, 160, 100, "c4Technology=\"Java\"")
        + c4_line("r1", "u", "w", "c4Description=\"Uses\" c4Technology=\"HTTPS\"")
        + c4_line("r2", "a", "d", "c4Description=\"Reads\""));
    ImportResult r = import_drawio(xml);
    const Model drawn = test::as_drawn(r.model);
    const Element* bank = cell(drawn, "b");
    ASSERT_NE(bank, nullptr);
    EXPECT_EQ(bank->kind, "system");
    EXPECT_EQ(bank->name, "Bank");
    const Element* user = cell(drawn, "u");
    EXPECT_EQ(user->kind, "person");
    EXPECT_EQ(user->name, "Customer");
    EXPECT_EQ(user->description, std::optional<std::string>("Banks with us"));
    EXPECT_EQ(user->shape,
        std::optional<std::string>("c4:person")); // draw.io's filled person, with its text inside
    EXPECT_FALSE(user->properties.find("c4Name")); // the model says it now
    EXPECT_FALSE(user->properties.find("drawio.label"));
    EXPECT_EQ(std::count(user->tags.begin(), user->tags.end(), "external"), 0);
    const Element* partner = cell(drawn, "x");
    EXPECT_EQ(std::count(partner->tags.begin(), partner->tags.end(), "external"), 1);
    const Element* web = cell(drawn, "w");
    EXPECT_EQ(web->kind, "c4:browserapp");
    EXPECT_EQ(web->classifiers, (std::vector<std::string> { "Angular" }));
    EXPECT_EQ(web->parent, std::optional<ElementId>(bank->id)); // inside the boundary's outline
    EXPECT_FALSE(web->shape);
    const Element* db = cell(drawn, "d");
    EXPECT_EQ(db->kind, "database");
    EXPECT_EQ(db->parent, std::optional<ElementId>(bank->id));
    EXPECT_FALSE(db->shape); // the kind draws its cylinder
    const Element* api = cell(drawn, "a");
    EXPECT_EQ(api->kind, "container");
    EXPECT_EQ(api->shape, std::optional<std::string>("hexagon")); // a look, kept
    ASSERT_TRUE(r.model.libraries.has_value());
    EXPECT_EQ(r.model.libraries->size(), 1u); // `import "c4"`, for the browser and the person
    const Relationship* uses = line(drawn, "r1");
    ASSERT_NE(uses, nullptr);
    EXPECT_EQ(uses->label, std::optional<std::string>("Uses"));
    EXPECT_EQ(uses->classifiers, (std::vector<std::string> { "HTTPS" }));
    EXPECT_FALSE(uses->properties.find("c4Description"));
    const Relationship* reads = line(drawn, "r2");
    EXPECT_EQ(reads->label, std::optional<std::string>("Reads"));
    EXPECT_TRUE(reads->classifiers.empty());
}

TEST(DrawioC4, AnInstanceIsOfTheContainerOfItsName)
{
    const std::string xml
        = R"(<mxfile><diagram name="Containers"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>)"
        + c4_cell("b", "SystemScopeBoundary", "Bank", kBoundary, 0, 0, 600, 300)
        + c4_cell("a", "Container", "API", kContainer, 20, 20, 160, 100)
        + R"(</root></mxGraphModel></diagram><diagram name="Live"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>)"
        + c4_cell("n", "Deployment Node", "web01", kBoundary, 0, 0, 400, 300,
            "c4Technology=\"Ubuntu\" c4Instances=\"4\"")
        + c4_cell("i", "Container Instance", "API", kContainer, 20, 50, 160, 100)
        + c4_cell("j", "Container Instance", "Nothing", kContainer, 200, 50, 160, 100)
        + "</root></mxGraphModel></diagram></mxfile>";
    ImportResult r = import_drawio(xml);
    const Element* api = nullptr;
    for (const auto& e : r.model.elements) {
        if (e.name == "API" && e.kind == "container") {
            api = &e;
        }
    }
    ASSERT_NE(api, nullptr);
    const Element* node = nullptr;
    for (const auto& e : r.model.elements) {
        if (e.kind == "c4:node") {
            node = &e;
        }
    }
    ASSERT_NE(node, nullptr);
    ASSERT_TRUE(find_fact(node->facts, "instances"));
    EXPECT_EQ(find_fact(node->facts, "instances")->values, (std::vector<std::string> { "4" }));
    const Element* instance = nullptr;
    for (const auto& e : r.model.elements) {
        if (e.kind == "c4:instance") {
            instance = &e;
        }
    }
    ASSERT_NE(instance, nullptr);
    EXPECT_EQ(instance->parent, std::optional<ElementId>(node->id));
    ASSERT_TRUE(find_fact(instance->facts, "of"));
    EXPECT_EQ(find_fact(instance->facts, "of")->values, (std::vector<std::string> { api->id }));
    EXPECT_EQ(find_fact(instance->facts, "of")->value_kind, FactValueKind::Element);
    // One that names no container stays a box of its kind, and the report says so.
    bool kept = false;
    for (const auto& e : r.model.elements) {
        if (e.name == "Nothing") {
            kept = e.kind == "container";
        }
    }
    EXPECT_TRUE(kept);
    EXPECT_TRUE(std::ranges::any_of(
        r.report.notes, [](const std::string& n) { return dd::test::contains(n, "C4 instance"); }));
}

TEST(DrawioC4, ExportWritesThePaletteCellsBack)
{
    const std::string xml = page(c4_cell("b", "SystemScopeBoundary", "Bank", kBoundary, 0, 200, 600,
                                     300, "c4Application=\"Software System\"")
        + c4_cell(
            "u", "Person", "Customer", kPerson, 200, 0, 120, 100, "c4Description=\"Banks with us\"")
        + c4_cell("d", "Container", "DB", kData, 300, 250, 160, 100, "c4Technology=\"Oracle\"")
        + c4_line("r1", "u", "d", "c4Description=\"Uses\" c4Technology=\"HTTPS\""));
    ImportResult r = import_drawio(xml);
    const std::string drawio = round_trip(r.model);
    EXPECT_TRUE(dd::test::contains(drawio, "c4Type=\"Person\"")) << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "c4Name=\"Customer\"")) << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "c4Description=\"Banks with us\"")) << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "c4Type=\"SystemScopeBoundary\"")) << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "c4Technology=\"Oracle\"")) << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "c4Type=\"Relationship\"")) << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "%c4Name%")) << drawio;
    // And reads back as the same model.
    ImportResult again = import_drawio(drawio);
    const Element* user = cell(again.model, "u");
    ASSERT_NE(user, nullptr);
    EXPECT_EQ(user->kind, "person");
    EXPECT_EQ(user->description, std::optional<std::string>("Banks with us"));
    const Element* db = cell(again.model, "d");
    EXPECT_EQ(db->kind, "database");
    EXPECT_EQ(db->classifiers, (std::vector<std::string> { "Oracle" }));
    EXPECT_EQ(db->parent, std::optional<ElementId>(cell(again.model, "b")->id));
    const Relationship* uses = line(again.model, "r1");
    ASSERT_NE(uses, nullptr);
    EXPECT_EQ(uses->label, std::optional<std::string>("Uses"));
    EXPECT_EQ(uses->classifiers, (std::vector<std::string> { "HTTPS" }));
}

TEST(DrawioC4, PaletteStyleIsTheMetaEditKey)
{
    EXPECT_TRUE(c4::is_palette_style("rounded=1;metaEdit=1;"));
    EXPECT_TRUE(c4::is_palette_style("metaEdit=1"));
    EXPECT_FALSE(c4::is_palette_style("metaEdit=10;"));
    EXPECT_FALSE(c4::is_palette_style("xmetaEdit=1;"));
}

TEST(DrawioC4, ATemplateIsOnlyPlaceholdersAndMarkup)
{
    const Values none;
    EXPECT_TRUE(c4::is_template(
        "<b>%c4Name%</b><div>[%c4Type%: %c4Technology%]</div><br><div>%c4Description%</div>", none,
        kNodeKeys));
    EXPECT_TRUE(c4::is_template(
        "<b>%c4Name%</b><div>[%c4Type%]</div><div>x%c4Instances%</div>", none, kNodeKeys));
    EXPECT_TRUE(c4::is_template("", none, kNodeKeys));
    EXPECT_FALSE(c4::is_template("web01 (Ubuntu)", none, kNodeKeys));
    EXPECT_FALSE(c4::is_template("<b>%c4Name%</b><div>Owner: team-x</div>", none, kNodeKeys));
    EXPECT_FALSE(c4::is_template("<b>%c4Name%</b> %owner%", none, kNodeKeys));
    // The data written out in the label says nothing more than the data.
    const Values node { { "c4Type", "Deployment Node" }, { "c4Technology", "Ubuntu" },
        { "c4Name", "web01" } };
    EXPECT_TRUE(c4::is_template(
        "<b>%c4Name%</b><div>[Deployment Node: %c4Technology%]</div>", node, kNodeKeys));
    EXPECT_TRUE(c4::is_template("web01", node, kNodeKeys));
    EXPECT_TRUE(c4::is_template("<b>web01</b><div>[Deployment Node: Ubuntu]</div><div>x3</div>",
        Values { { "c4Type", "Deployment Node" }, { "c4Name", "web01" },
            { "c4Technology", "Ubuntu" }, { "c4Instances", "3" } },
        kNodeKeys));
    EXPECT_FALSE(c4::is_template("web01 (Ubuntu) primary", node, kNodeKeys));
    // A placeholder of data the model does not read is text of the cell's own.
    EXPECT_FALSE(c4::is_template(
        "<b>%c4Name%</b><div>%c4Owner%</div>", Values { { "c4Owner", "team-x" } }, kNodeKeys));
    // A value is taken as a whole word, and space left by a cleared label is no text.
    EXPECT_FALSE(c4::is_template("ContainerRegistry",
        Values { { "c4Type", "Container" }, { "c4Name", "Registry" } }, kNodeKeys));
    EXPECT_TRUE(c4::is_template("<br>&nbsp;", none, kNodeKeys));
    EXPECT_FALSE(c4::is_template("[ : ]", none, kNodeKeys)); // brackets round nothing the data says
    EXPECT_FALSE(c4::is_template(
        std::string(4097, '[') + "%c4Name%", none, kNodeKeys)); // too long for a template
    // An `x` goes only with a count; alone, or before a name, it is the cell's own.
    EXPECT_FALSE(c4::is_template("xMail", Values { { "c4Name", "Mail" } }, kNodeKeys));
    EXPECT_FALSE(c4::is_template("Ledger x", Values { { "c4Name", "Ledger" } }, kNodeKeys));
    // A key the cell's kind does not read is text of its own (`%c4Instances%` on a container).
    constexpr std::array<std::string_view, 4> kContainerKeys { "c4Description", "c4Name",
        "c4Technology", "c4Type" };
    EXPECT_FALSE(c4::is_template(
        "%c4Name% x%c4Instances%", Values { { "c4Instances", "5" } }, kContainerKeys));
}

TEST(DrawioC4, ALabelOfItsOwnStaysWithItsData)
{
    // Boxes typed by hand: a C4 type in the data, and a label of their own.
    const std::string xml
        = page(c4_labelled("n", "Deployment Node", "web01 (Ubuntu)", "rounded=0;whiteSpace=wrap;",
                   0, 0, 400, 300, "c4Technology=\"Ubuntu\" c4Instances=\"3\"")
            + c4_labelled("c", "Container", "Ledger", "rounded=0;whiteSpace=wrap;", 20, 50, 160,
                100, "c4Name=\"Accounts\"")
            + c4_labelled("t", "Container",
                "&lt;b&gt;%c4Name%&lt;/b&gt;&lt;div&gt;Owner: team-x&lt;/div&gt;", kContainer, 600,
                0, 160, 100, "c4Name=\"Billing\"")
            + "<object id=\"r\" placeholders=\"1\" c4Type=\"Relationship\" c4Description=\"Uses\" "
              "label=\"Posts entries\">"
              "<mxCell style=\"endArrow=blockThin;html=1;metaEdit=1;\" edge=\"1\" parent=\"1\" "
              "source=\"c\" target=\"t\">"
              "<mxGeometry relative=\"1\" as=\"geometry\"/></mxCell></object>");
    ImportResult r = import_drawio(xml);
    const Element* node = cell(r.model, "n");
    ASSERT_NE(node, nullptr);
    EXPECT_EQ(node->kind, "c4:node");
    EXPECT_EQ(node->name, "web01 (Ubuntu)");
    EXPECT_TRUE(node->properties.find("c4Instances")); // stays with the label, as data
    const Element* ledger = cell(r.model, "c");
    EXPECT_EQ(ledger->kind, "container");
    EXPECT_EQ(ledger->name, "Ledger");
    EXPECT_EQ(ledger->parent, std::optional<ElementId>(node->id));
    ASSERT_TRUE(ledger->properties.find("c4Name"));
    EXPECT_EQ(*ledger->properties.find("c4Name"), "Accounts");
    EXPECT_TRUE(std::ranges::any_of(r.report.notes,
        [](const std::string& n) { return dd::test::contains(n, "label of their own"); }));
    const Element* billing = cell(r.model, "t");
    EXPECT_TRUE(dd::test::contains(billing->name, "Owner: team-x")) << billing->name;
    const Relationship* posts = line(r.model, "r");
    ASSERT_NE(posts, nullptr);
    EXPECT_EQ(posts->label, std::optional<std::string>("Posts entries"));
    // And they go back to draw.io as they came: their label, and their C4 data.
    const std::string drawio = round_trip(r.model);
    EXPECT_TRUE(dd::test::contains(drawio, "c4Type=\"Deployment Node\"")) << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "c4Name=\"Accounts\"")) << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "Posts entries")) << drawio;
    EXPECT_FALSE(dd::test::contains(drawio, "%c4Name%</b></font><div>[%c4Type%: %c4Technology%]"))
        << drawio;
}

TEST(DrawioC4, AnEnterpriseGroupsWithoutOwningAndGoesBackAsItCame)
{
    const std::string xml = page(c4_cell("e", "SystemScopeBoundary", "Big Co", kBoundary, 0, 0, 600,
                                     300, "c4Application=\"Enterprise\"")
        + c4_cell("s", "Software System", "Mail", kSystem, 20, 50, 160, 100));
    ImportResult r = import_drawio(xml);
    const Element* group = cell(r.model, "e");
    ASSERT_NE(group, nullptr);
    EXPECT_EQ(group->kind, "group");
    EXPECT_EQ(group->name, "Big Co");
    EXPECT_FALSE(group->properties.find("c4Name")); // the name says it
    EXPECT_TRUE(group->properties.find("c4Application"));
    const Element* mail = cell(r.model, "s");
    EXPECT_FALSE(mail->parent); // its id does not depend on the enterprise drawn round it
    EXPECT_EQ(mail->member_of, (std::vector<ElementId> { group->id }));
    // Renamed in DiaDraw, it goes back as the palette's boundary, with the new name as its data.
    Element renamed = *group;
    renamed.name = "Big Corp";
    r.model.elements.set(renamed.id, renamed);
    const std::string drawio = round_trip(r.model);
    EXPECT_TRUE(dd::test::contains(drawio, "c4Application=\"Enterprise\"")) << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "c4Name=\"Big Corp\"")) << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "%c4Name%")) << drawio;
    EXPECT_FALSE(dd::test::contains(drawio, "Big Co\"")) << drawio;
    ImportResult again = import_drawio(drawio);
    EXPECT_EQ(again.model.elements.size(), r.model.elements.size());
    EXPECT_EQ(cell(again.model, "s")->member_of.size(), 1u);
}

TEST(DrawioC4, AGroupedChildStaysInItsGroupUnderNestedBoundaries)
{
    // Two deployment nodes, one in the other, and in the inner a draw.io group holding a container
    // and a note: the group's children come after it, under both boundaries.
    const std::string xml = page(
        c4_cell("outer", "Deployment Node", "Outer", kBoundary, 0, 0, 800, 600)
        + c4_cell("inner", "Deployment Node", "Inner", kBoundary, 20, 40, 600, 500)
        + R"(<mxCell id="g" value="Grp" style="group;" vertex="1" connectable="0" parent="1"><mxGeometry x="40" y="80" width="400" height="300" as="geometry"/></mxCell>)"
        + R"(<object id="api" placeholders="1" c4Type="Container" c4Name="API" label="&lt;b&gt;%c4Name%&lt;/b&gt;"><mxCell style="rounded=1;html=1;metaEdit=1;" vertex="1" parent="g"><mxGeometry x="10" y="10" width="160" height="100" as="geometry"/></mxCell></object>)"
        + R"(<mxCell id="note" value="Note" style="rounded=0;" vertex="1" parent="g"><mxGeometry x="200" y="10" width="100" height="60" as="geometry"/></mxCell>)");
    ImportResult r = import_drawio(xml);
    const Element* inner = cell(r.model, "inner");
    const Element* group = cell(r.model, "g");
    ASSERT_NE(inner, nullptr);
    ASSERT_NE(group, nullptr);
    EXPECT_EQ(inner->parent, std::optional<ElementId>(cell(r.model, "outer")->id));
    EXPECT_EQ(group->parent, std::optional<ElementId>(inner->id));
    EXPECT_EQ(cell(r.model, "api")->parent, std::optional<ElementId>(group->id));
    EXPECT_EQ(cell(r.model, "note")->parent, std::optional<ElementId>(group->id));
}

TEST(DrawioC4, AFurtherCellWithTheSameIdIsReadAsNothing)
{
    const std::string xml
        = page(c4_cell("b", "SystemScopeBoundary", "Bank", kBoundary, 0, 0, 600, 300)
            + c4_cell("a", "Container", "API", kContainer, 20, 20, 160, 100)
            + c4_cell("n", "Deployment Node", "web01", kBoundary, 700, 0, 400, 300)
            + c4_cell("i", "Container Instance", "API", kContainer, 720, 50, 160, 100)
            + c4_cell("i", "Container Instance", "API", kContainer, 900, 50, 160, 100));
    ImportResult r = import_drawio(xml);
    const Element* instance = cell(r.model, "i");
    ASSERT_NE(instance, nullptr);
    EXPECT_EQ(instance->kind, "c4:instance");
    EXPECT_EQ(
        std::ranges::count_if(instance->facts, [](const Fact& f) { return f.name == "of"; }), 1);
    EXPECT_TRUE(std::ranges::any_of(
        r.report.notes, [](const std::string& n) { return dd::test::contains(n, "4 shapes"); }));
}

TEST(DrawioC4, ExportsANodeAndAnInstanceAsThePalettesData)
{
    const std::string xml
        = page(c4_cell("b", "SystemScopeBoundary", "Bank", kBoundary, 0, 0, 600, 300)
            + c4_cell("a", "Container", "API", kContainer, 20, 20, 160, 100,
                "c4Technology=\"Java, Spring\"")
            + c4_cell("n", "Deployment Node", "web01", "rounded=0;metaEdit=1;", 700, 0, 400, 300,
                "c4Technology=\"Ubuntu\" c4Instances=\"x4\"")
            + c4_cell("i", "Container Instance", "API", kContainer, 720, 50, 160, 100)
            + c4_line("r", "a", "b", "c4Technology=\"JDBC\""));
    ImportResult r = import_drawio(xml);
    // One classifier, as the PlantUML and Structurizr importers read a C4 technology.
    EXPECT_EQ(cell(r.model, "a")->classifiers, (std::vector<std::string> { "Java, Spring" }));
    const Relationship* plain = line(r.model, "r");
    ASSERT_NE(plain, nullptr);
    EXPECT_FALSE(plain->label); // the template shows no description, and neither does the line
    // The text the importer writes says what the diagram means.
    const std::string text = dsl::print(r.model);
    EXPECT_TRUE(dd::test::contains(text, "c4:node")) << text;
    EXPECT_TRUE(dd::test::contains(text, "instances \"4\"")) << text;
    EXPECT_TRUE(dd::test::contains(text, "c4:instance of ")) << text;
    EXPECT_TRUE(dd::test::contains(text, "classifier \"Java, Spring\"")) << text;
    const std::string drawio = round_trip(r.model);
    EXPECT_TRUE(dd::test::contains(drawio, "c4Type=\"Deployment Node\"")) << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "c4Instances=\"4\"")) << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "x%c4Instances%")) << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "c4Type=\"Container Instance\"")) << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "c4Technology=\"Java, Spring\"")) << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "html=1")) << drawio;
}

TEST(DrawioC4, ANoteInsideABoundaryIsInIt)
{
    // A box, or a note, which stays an element in the boundary rather than the view's note.
    for (const char* style : { "rounded=0;", "shape=note;" }) {
        const std::string xml = page(
            c4_cell("b", "SystemScopeBoundary", "Bank", kBoundary, 0, 0, 600, 300)
            + R"(<mxCell id="note" value="Note" style=")" + style
            + R"(" vertex="1" parent="1"><mxGeometry x="20" y="40" width="100" height="60" as="geometry"/></mxCell>)");
        ImportResult r = import_drawio(xml);
        ASSERT_NE(cell(r.model, "note"), nullptr) << style;
        EXPECT_EQ(cell(r.model, "note")->parent, std::optional<ElementId>(cell(r.model, "b")->id))
            << style;
        EXPECT_TRUE(r.model.views.begin()->decorations.empty()) << style;
    }
}

TEST(DrawioC4, FindsTheBoundariesOfManyBoxesAndFewBoundariesInTime)
{
    // Many plain boxes and one boundary: only boundaries are searched (boxes × boundaries).
    std::vector<c4::PageBox> boxes;
    constexpr int kBoxes = 200000;
    boxes.reserve(kBoxes + 1);
    for (int i = 0; i < kBoxes; ++i) {
        boxes.push_back({ { static_cast<double>(i), 0, 10, 10 }, false });
    }
    boxes.push_back({ { 0, 0, 100, 100 }, true });
    const auto start = std::chrono::steady_clock::now();
    const std::vector<int> inside = c4::enclosing(boxes);
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(10));
    EXPECT_EQ(inside[0], kBoxes);
    EXPECT_EQ(inside[kBoxes - 1], -1);
}

TEST(DrawioC4, AKindChangedInDiaDrawGoesBackAsTheCellsType)
{
    // A hand-labelled cell keeps its C4 data, but its type is its kind's.
    const std::string xml = page(c4_labelled("c", "Software System", "Ledger v2 (legacy)",
        "rounded=0;whiteSpace=wrap;", 0, 0, 160, 100));
    ImportResult r = import_drawio(xml);
    set_kind(r.model, "c", "container");
    const std::string drawio = round_trip(r.model);
    EXPECT_TRUE(dd::test::contains(drawio, "c4Type=\"Container\"")) << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "Ledger v2 (legacy)")) << drawio;
    EXPECT_EQ(cell(import_drawio(drawio).model, "c")->kind, "container");
}

TEST(DrawioC4, BoundariesOfNoFiniteSizeHoldNothing)
{
    // A broken file: two boundaries of infinite width. Neither holds the other, and the import
    // ends.
    const std::string inf
        = R"(<mxGeometry x="0" y="0" width="Infinity" height="0" as="geometry"/>)";
    auto node = [&](const std::string& id) {
        return "<object id=\"" + id + "\" placeholders=\"1\" c4Type=\"Deployment Node\" c4Name=\""
            + id + "\" label=\"%c4Name%\"><mxCell style=\"" + kBoundary
            + "\" vertex=\"1\" parent=\"1\">" + inf + "</mxCell></object>";
    };
    ImportResult r = import_drawio(page(node("a") + node("b")));
    ASSERT_NE(cell(r.model, "a"), nullptr);
    EXPECT_FALSE(cell(r.model, "a")->parent);
    EXPECT_FALSE(cell(r.model, "b")->parent);
    const std::vector<c4::PageBox> boxes {
        { { 0, 0, std::numeric_limits<double>::infinity(), 0 }, true },
        { { 0, 0, std::numeric_limits<double>::infinity(), 0 }, true }, { { 0, 0, 10, 10 }, false }
    };
    EXPECT_EQ(c4::enclosing(boxes), (std::vector<int> { -1, -1, -1 }));
}

TEST(DrawioC4, ALabelOfItsOwnGoesBackWithTheTypeItCameWith)
{
    // Unedited, an external system and an instance labelled by hand keep their exact c4Type.
    const std::string xml = page(c4_labelled("x", "External Software System", "Mail (SMTP)",
                                     "rounded=0;whiteSpace=wrap;", 0, 0, 160, 100)
        + c4_labelled("i", "Container Instance", "api-01 (blue)", "rounded=0;whiteSpace=wrap;", 300,
            0, 160, 100)
        + c4_labelled("n", "Software System", "Ledger v2 (legacy)", "rounded=0;whiteSpace=wrap;",
            600, 0, 160, 100));
    ImportResult r = import_drawio(xml);
    EXPECT_EQ(std::ranges::count(cell(r.model, "x")->tags, "external"), 1);
    // One is changed to a kind of no C4 type: it goes back as no C4 cell.
    set_kind(r.model, "n", "process");
    const std::string drawio = round_trip(r.model);
    EXPECT_TRUE(dd::test::contains(drawio, "c4Type=\"External Software System\"")) << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "c4Type=\"Container Instance\"")) << drawio;
    EXPECT_FALSE(dd::test::contains(drawio, "c4Type=\"Software System\"")) << drawio;
    ImportResult again = import_drawio(drawio);
    EXPECT_EQ(std::ranges::count(cell(again.model, "x")->tags, "external"), 1);
    EXPECT_NE(cell(again.model, "n")->kind, "system");
}

TEST(DrawioC4, AFurtherCellWithTheSameIdInAnEnterpriseIsInItOnce)
{
    const std::string xml = page(c4_cell("e", "SystemScopeBoundary", "Big Co", kBoundary, 0, 0, 600,
                                     300, "c4Application=\"Enterprise\"")
        + c4_cell("s", "Software System", "Mail", kSystem, 20, 50, 160, 100)
        + c4_cell("s", "Software System", "Mail", kSystem, 220, 50, 160, 100));
    ImportResult r = import_drawio(xml);
    EXPECT_EQ(cell(r.model, "s")->member_of.size(), 1u);
}

TEST(DrawioC4, ASystemInsideAnEnterpriseHoldsItsContainers)
{
    // An enterprise round a system boundary round a container: the system is `in` the enterprise,
    // the container the system's child.
    const std::string xml = page(c4_cell("e", "SystemScopeBoundary", "Big Co", kBoundary, 0, 0, 800,
                                     500, "c4Application=\"Enterprise\"")
        + c4_cell("b", "SystemScopeBoundary", "Bank", kBoundary, 20, 40, 600, 400,
            "c4Application=\"Software System\"")
        + c4_cell("a", "Container", "API", kContainer, 40, 80, 160, 100));
    ImportResult r = import_drawio(xml);
    const Element* bank = cell(r.model, "b");
    EXPECT_EQ(bank->member_of, (std::vector<ElementId> { cell(r.model, "e")->id }));
    EXPECT_FALSE(bank->parent);
    EXPECT_EQ(cell(r.model, "a")->parent, std::optional<ElementId>(bank->id));
    EXPECT_TRUE(cell(r.model, "a")->member_of.empty());
}

TEST(DrawioC4, ReadsALongLabelOfOverlappingMatchesInTime)
{
    // A long label against a long value that overlaps itself: long labels are the cell's own.
    const std::string label(1'000'000, 'a');
    const std::string value(500'000, 'a');
    const auto start = std::chrono::steady_clock::now();
    EXPECT_FALSE(c4::is_template(label, Values { { "c4Name", value } }, kNodeKeys));
    EXPECT_FALSE(c4::is_template(
        std::string(4000, 'a'), Values { { "c4Name", std::string(2000, 'a') } }, kNodeKeys));
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(5));
}

TEST(DrawioC4, DataThatWasNeverC4GoesBackAsItCame)
{
    // draw.io's diagram title says it is a boundary, and a box says a type this does not read.
    const std::string xml = page(c4_labelled("t", "ContainerScopeBoundary", "Bank - containers",
                                     "text;html=1;", 0, 0, 300, 40)
        + c4_labelled("f", "Foo", "Widget", "rounded=0;whiteSpace=wrap;", 0, 100, 160, 100));
    ImportResult r = import_drawio(xml);
    const std::string drawio = round_trip(r.model);
    EXPECT_TRUE(dd::test::contains(drawio, "c4Type=\"ContainerScopeBoundary\"")) << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "c4Type=\"Foo\"")) << drawio;
}

TEST(DrawioC4, AnEnterpriseLabelledByHandBecomesASystemAndBack)
{
    const std::string xml = page(c4_labelled("e", "SystemScopeBoundary", "Big Co (hand)", kBoundary,
                                     0, 0, 600, 300, "c4Application=\"Enterprise\"")
        + c4_labelled("b", "SystemScopeBoundary", "Bank (hand)", kBoundary, 700, 0, 600, 300,
            "c4Application=\"Software System\"")
        + c4_cell("a", "Container", "API", kContainer, 720, 50, 160, 100));
    ImportResult r = import_drawio(xml);
    ASSERT_EQ(cell(r.model, "e")->kind, "group");
    ASSERT_EQ(cell(r.model, "b")->kind, "system");
    set_kind(r.model, "e", "system");
    set_kind(r.model, "b", "group");
    ImportResult again = import_drawio(round_trip(r.model));
    EXPECT_EQ(cell(again.model, "e")->kind, "system");
    EXPECT_EQ(cell(again.model, "b")->kind, "group");
}

TEST(DrawioC4, AKindChangedWithoutTheDrawioStyleGoesBackToo)
{
    const std::string xml = page(c4_labelled("x", "External Software System", "Mail (SMTP)",
        "rounded=0;whiteSpace=wrap;", 0, 0, 160, 100));
    ImportResult r = import_drawio(xml);
    Element changed = *cell(r.model, "x");
    changed.kind = "process";
    changed.properties.erase("drawio.style");
    r.model.elements.set(changed.id, changed);
    const std::string drawio = round_trip(r.model);
    EXPECT_FALSE(dd::test::contains(drawio, "c4Type=")) << drawio;
}

TEST(DrawioC4, AnExternalTagAddedInDiaDrawGoesBackInTheType)
{
    const std::string xml = page(c4_cell("s", "Software System", "Bank", kSystem, 0, 0, 160, 100));
    ImportResult r = import_drawio(xml);
    Element changed = *cell(r.model, "s");
    changed.tags.push_back("external");
    r.model.elements.set(changed.id, changed);
    const std::string drawio = round_trip(r.model);
    EXPECT_TRUE(dd::test::contains(drawio, "c4Type=\"External Software System\"")) << drawio;
    EXPECT_EQ(std::ranges::count(cell(import_drawio(drawio).model, "s")->tags, "external"), 1);
}

TEST(DrawioC4, AnEnvironmentGoesBackAsOne)
{
    const std::string xml
        = page(c4_cell("v", "Deployment Environment", "Live", kBoundary, 0, 0, 600, 300));
    ImportResult r = import_drawio(xml);
    ASSERT_EQ(cell(r.model, "v")->kind, "c4:environment");
    const std::string drawio = round_trip(r.model);
    EXPECT_TRUE(dd::test::contains(drawio, "c4Type=\"Deployment Environment\"")) << drawio;
    EXPECT_EQ(cell(import_drawio(drawio).model, "v")->kind, "c4:environment");
}

TEST(DrawioC4, WhatTheExportWritesReadsBackAsTheElement)
{
    // Every kind the export writes, external or not, drawn round its children or not, on a plain
    // box: the type and application it writes read back as that element.
    struct Case {
        std::string_view kind;
        bool library, boundary;
    };
    const Case cases[] = { { "person", false, false }, { "system", false, false },
        { "system", false, true }, { "container", false, false }, { "container", false, true },
        { "component", false, false }, { "database", false, false }, { "queue", false, false },
        { "group", false, true }, { "node", true, true }, { "infrastructure", true, false },
        { "environment", true, true }, { "instance", true, false } };
    std::vector<std::string> names;
    Values style;
    drawio::parse_style("rounded=0;whiteSpace=wrap;html=1;", names, style);
    for (const Case& c : cases) {
        for (const bool external : { false, true }) {
            auto written = c4::vertex_cell(
                c.kind, c.boundary, external, style, "N", { }, std::nullopt, std::nullopt);
            ASSERT_TRUE(written) << c.kind;
            auto read = c4::vertex_element(names, style, written->data, written->label);
            ASSERT_TRUE(read) << c.kind << " " << external;
            if (c.kind == "instance") {
                EXPECT_TRUE(read->instance) << c.kind;
            } else {
                EXPECT_EQ(read->kind.kind, c.kind) << external;
            }
            EXPECT_EQ(read->kind.library, c.library && c.kind != "instance") << c.kind;
            EXPECT_EQ(read->external, external) << c.kind;
            EXPECT_TRUE(read->templated) << c.kind << " " << external;
        }
    }
}

TEST(DrawioC4, TheLookStillSpeaksOnTheNextImport)
{
    // On their artwork the browser and phone apps read back as themselves, though their type is a
    // container's; off it they are containers. A cylinder is a database whatever the type says.
    std::vector<std::string> names;
    Values browser, plain, cylinder;
    drawio::parse_style(kBrowser, names, browser);
    auto app = c4::vertex_cell(
        "browserapp", false, false, browser, "Web", { }, std::nullopt, std::nullopt);
    EXPECT_EQ(c4::vertex_element(names, browser, app->data, app->label)->kind.kind, "browserapp");
    drawio::parse_style("rounded=0;", names, plain);
    EXPECT_EQ(c4::vertex_element(names, plain, app->data, app->label)->kind.kind, "container");
    drawio::parse_style(kData, names, cylinder);
    auto system = c4::vertex_cell(
        "system", false, false, cylinder, "Ledger", { }, std::nullopt, std::nullopt);
    EXPECT_EQ(
        c4::vertex_element(names, cylinder, system->data, system->label)->kind.kind, "database");
}

TEST(DrawioC4, ALaneIsNoEnterprise)
{
    // A flowchart's lane is read as a group; with draw.io's Edit Data on it, it is still a lane.
    const std::string xml = page(
        R"(<mxCell id="l" value="Lane" style="swimlane;horizontal=0;metaEdit=1;" vertex="1" parent="1"><mxGeometry x="0" y="0" width="400" height="200" as="geometry"/></mxCell>)");
    ImportResult r = import_drawio(xml);
    const std::string drawio = round_trip(r.model);
    EXPECT_FALSE(dd::test::contains(drawio, "c4Type")) << drawio;
}

TEST(DrawioC4, AGreyPersonGoesBackAsThePalettesPerson)
{
    const std::string xml
        = page(c4_cell("p", "Person", "Partner", kExternalPerson, 0, 0, 120, 100));
    ImportResult r = import_drawio(xml);
    const std::string drawio = round_trip(r.model);
    EXPECT_TRUE(dd::test::contains(drawio, "c4Type=\"Person\""))
        << drawio; // the fill says external
    EXPECT_EQ(std::ranges::count(cell(import_drawio(drawio).model, "p")->tags, "external"), 1);
}

TEST(DrawioC4, AnExternalContainerAndATypedDatabaseGoBackAsTheyCame)
{
    const std::string xml
        = page(c4_cell("a", "External Container", "Partner API", kContainer, 0, 0, 160, 100)
            + c4_cell("d", "Database", "Ledger", "rounded=1;html=1;metaEdit=1;", 300, 0, 160, 100));
    ImportResult r = import_drawio(xml);
    ImportResult again = import_drawio(round_trip(r.model));
    EXPECT_EQ(cell(again.model, "a")->kind, "container");
    EXPECT_EQ(std::ranges::count(cell(again.model, "a")->tags, "external"), 1);
    EXPECT_EQ(cell(again.model, "d")->kind, "database");
}

TEST(DrawioC4, AGroupKeepsAnApplicationOfItsOwn)
{
    const std::string xml = page(c4_labelled("g", "SystemScopeBoundary", "Division (hand)",
        kBoundary, 0, 0, 600, 300, "c4Application=\"Division\""));
    ImportResult r = import_drawio(xml);
    ASSERT_EQ(cell(r.model, "g")->kind, "group");
    Element changed = *cell(r.model, "g");
    changed.tags.push_back("external");
    r.model.elements.set(changed.id, changed);
    const std::string drawio = round_trip(r.model);
    EXPECT_TRUE(dd::test::contains(drawio, "c4Application=\"Division\"")) << drawio;
    EXPECT_EQ(std::ranges::count(cell(import_drawio(drawio).model, "g")->tags, "external"), 1);
}

TEST(DrawioC4, ATemplatedSystemBoundaryMadeAGroupIsAnEnterprise)
{
    const std::string xml = page(c4_cell("b", "SystemScopeBoundary", "Bank", kBoundary, 0, 0, 600,
                                     300, "c4Application=\"Software System\"")
        + c4_cell("a", "Container", "API", kContainer, 20, 50, 160, 100));
    ImportResult r = import_drawio(xml);
    set_kind(r.model, "b", "group");
    const std::string drawio = round_trip(r.model);
    EXPECT_TRUE(dd::test::contains(drawio, "c4Application=\"Enterprise\"")) << drawio;
    EXPECT_EQ(cell(import_drawio(drawio).model, "b")->kind, "group");
}

TEST(DrawioC4, AnImportedPaletteCellDrawsItsTypeAndAHandLabelledCellOnlyItsLabel)
{
    // The palette's cells are read into C4 kinds with clean names, so the type line is drawn for
    // them; a hand-labelled cell keeps its c4Type and its label, which says what it says.
    const std::string xml = page(
        c4_cell("a", "Container", "API", kContainer, 0, 0, 160, 100, "c4Technology=\"Java\"")
        + c4_cell("d", "Container", "Ledger", kData, 300, 0, 160, 100, "c4Technology=\"Oracle\"")
        + c4_labelled("h", "Container", "Billing [Container: Go]", "rounded=0;whiteSpace=wrap;",
            600, 0, 160, 100, "c4Technology=\"Go\"")
        +
        // A library kind drawn without the palette's style draws its type too.
        c4_cell("n", "Deployment Node", "web01", "rounded=0;html=1;", 0, 200, 300, 200,
            "c4Technology=\"Ubuntu\""));
    ImportResult r = import_drawio(xml);
    const std::string svg = dd::test::render_with_libraries(r.model, "Main");
    const std::string api = dd::test::item_svg(svg, "dd-node", cell(r.model, "a")->id);
    EXPECT_TRUE(dd::test::contains(api, "[Container: Java]")) << api;
    const std::string ledger = dd::test::item_svg(svg, "dd-node", cell(r.model, "d")->id);
    EXPECT_TRUE(dd::test::contains(ledger, "[Database: Oracle]")) << ledger;
    const std::string node = dd::test::item_svg(svg, "dd-node", cell(r.model, "n")->id);
    EXPECT_TRUE(dd::test::contains(node, "[Deployment Node: Ubuntu]")) << node;
    const std::string billing = dd::test::item_svg(svg, "dd-node", cell(r.model, "h")->id);
    ASSERT_NE(billing.find("[Container"), std::string::npos) << billing;
    EXPECT_EQ(billing.find("[Container"), billing.rfind("[Container"))
        << billing; // once, from its label
}

TEST(DrawioC4, OtherImportedItemsDrawNoTypeLine)
{
    // Not from the palette: a plain cylinder (a database), a swimlane with Edit Data on it, and a
    // palette cell as an older import wrote it (its type in its name, its c4Type kept).
    const std::string xml = page(
        R"(<mxCell id="c" value="Store" style="shape=cylinder3;whiteSpace=wrap;html=1;" vertex="1" parent="1"><mxGeometry x="0" y="0" width="120" height="80" as="geometry"/></mxCell>)"
        R"(<mxCell id="l" value="Lane" style="swimlane;metaEdit=1;" vertex="1" parent="1"><mxGeometry x="200" y="0" width="300" height="200" as="geometry"/></mxCell>)");
    ImportResult r = import_drawio(xml);
    Element older = *cell(r.model, "c");
    older.kind = "database";
    older.name = "Ledger\n[Container: Oracle]";
    older.properties.set("drawio.style", "shape=cylinder3;html=1;metaEdit=1;");
    older.properties.set("c4Type", "Container");
    r.model.elements.set(older.id, older);
    const std::string svg = dd::test::render_with_libraries(r.model, "Main");
    for (const char* id : { "c", "l" }) {
        const std::string item = dd::test::item_svg(svg, "dd-node", cell(r.model, id)->id);
        EXPECT_FALSE(dd::test::contains(item, "[Database")) << item;
        EXPECT_FALSE(dd::test::contains(item, "[Software System")) << item;
        EXPECT_FALSE(dd::test::contains(item, "[Group")) << item;
    }
}

TEST(DrawioC4, AnInstanceWithoutANameIsLabelledByWhatItIsOf)
{
    // As a view draws it: the c4 library's instance hides only a name it does not have.
    const dsl::ParseResult r
        = dsl::parse("import \"c4\"\n\nmodel {\n  api = container \"API\"\n  n = c4:node \"N\" {\n"
                     "    web = c4:instance of api\n    own = c4:instance \"Own\" of api\n"
                     "    same = c4:instance \"same\" of api\n    twice = c4:instance of web\n  }\n"
                     "  orphan = c4:instance\n}\n\nview Main {\n  include *\n}\n");
    Geometry g = test::layout_with_libraries(r.model, "Main");
    const std::string drawio
        = export_drawio(r.model, { DrawioPage { "Main", std::move(g.nodes), std::move(g.edges) } },
            test::builtin_art(r.model));
    EXPECT_TRUE(dd::test::contains(drawio, "id=\"n.web\" value=\"API\"")) << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "id=\"n.own\" value=\"Own\"")) << drawio;
    // A name that is its id's last part is what one written without a name has.
    EXPECT_TRUE(dd::test::contains(drawio, "id=\"n.same\" value=\"API\"")) << drawio;
    // Of another instance, or of nothing yet: no name, as the view draws them.
    EXPECT_TRUE(dd::test::contains(drawio, "id=\"n.twice\" value=\"\"")) << drawio;
    EXPECT_TRUE(dd::test::contains(drawio, "id=\"orphan\" value=\"\"")) << drawio;
}

} // namespace drawio_c4_test
