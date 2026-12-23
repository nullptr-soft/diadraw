// draw.io's Google Cloud shapes, cards, zones and paths read as the gcp kinds (drawio_gcp), and
// written back as draw.io's gcp3 icons and Google's zones.

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "../src/drawio_gcp.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/model/views.hpp"
#include "drawio_test_helpers.hpp"
#include "helpers.hpp"

namespace drawio_gcp_test {

using namespace dd;
using namespace dd::io;
namespace gcp = dd::io::drawio_gcp;

using namespace dd::test::drawio_pages;

namespace {

    /// draw.io's product card, as its GCP palette and templates draw one: a white box holding an
    /// icon (`icon_style`) at an offset, the icon's label the card's text.
    std::string card(const std::string& id, const std::string& label, double x, double y,
        const std::string& icon_style = "editableCssRules=.*;html=1;fontColor=#999999;shape=image;"
                                        "labelPosition=right;align=left;spacingLeft=20;part=1;"
                                        "image=data:image/svg+xml,PHN2Zz48L3N2Zz4=;",
        const std::string& card_style = "strokeColor=#dddddd;shadow=1;strokeWidth=1;rounded=1;"
                                        "absoluteArcSize=1;arcSize=2;")
    {
        return vertex(id, "", card_style, x, y, 150, 60) + "<mxCell id=\"" + id + "-icon\" value=\""
            + label + "\" style=\"" + icon_style + "\" vertex=\"1\" parent=\"" + id
            + "\"><mxGeometry width=\"42\" height=\"42\" relative=\"1\" as=\"geometry\"><mxPoint "
              "x=\"5\" y=\"7\" "
              "as=\"offset\"/></mxGeometry></mxCell>";
    }

    /// draw.io's Google Cloud zone of `fill`.
    std::string zone(const std::string& id, const std::string& label, const std::string& fill,
        double x, double y, double w, double h, const std::string& parent = "1")
    {
        return vertex(id, label,
            "rounded=1;absoluteArcSize=1;arcSize=2;html=1;strokeColor=none;gradientColor=none;"
            "shadow=0;dashed=0;"
            "fontSize=12;fontColor=#9E9E9E;align=left;verticalAlign=top;spacing=10;spacingTop=-4;"
            "fillColor="
                + fill + ";",
            x, y, w, h, parent);
    }

    std::string line(const std::string& id, const std::string& source, const std::string& target,
        const std::string& style)
    {
        return "<mxCell id=\"" + id
            + "\" style=\"edgeStyle=orthogonalEdgeStyle;html=1;endArrow=blockThin;strokeWidth=2;"
            + style + "\" edge=\"1\" parent=\"1\" source=\"" + source + "\" target=\"" + target
            + "\"><mxGeometry relative=\"1\" as=\"geometry\"/></mxCell>";
    }

    const char* const kGcp3
        = "sketch=0;html=1;verticalAlign=top;labelPosition=center;verticalLabelPosition=bottom;"
          "align=center;fontSize=11;aspect=fixed;pointerEvents=1;shape=mxgraph.gcp3.";

    /// An icon of draw.io's Google Cloud palette, away from the rest: it makes a page Google
    /// Cloud's.
    std::string gcp_icon()
    {
        return vertex("gi", "", std::string(kGcp3) + "cloudrun;", 2000, 2000, 50, 50);
    }

    gcp::Page read(const std::vector<Raw>& raws)
    {
        return read_raw(raws, [](auto v) { return gcp::read_page(v); });
    }

} // namespace

// A page with no Google Cloud shape never builds the products, so it parses no gcp library.
TEST(DrawioGcp, APageWithoutGoogleCloudParsesNoLibrary)
{
    // ctest runs each test in a process of its own; in one run of every test, an earlier one has
    // parsed the library already, and this one can tell nothing.
    if (library::builtin_library_parsed("gcp")) {
        GTEST_SKIP() << "gcp was parsed earlier in this process";
    }
    ImportResult plain = import_drawio(page(vertex("a", "Box", "rounded=0;", 0, 0, 100, 50)));
    EXPECT_NE(cell(plain.model, "a"), nullptr);
    EXPECT_FALSE(library::builtin_library_parsed("gcp"));
    // The products come from the table of the library's kinds: reading a Google Cloud page's
    // vertices parses nothing either.
    const gcp::Page p = read({ { "a", "1", std::string(kGcp3) + "cloudsql;", "Cloud SQL" } });
    ASSERT_TRUE(p.meanings.contains("a"));
    EXPECT_EQ(p.meanings.at("a").kind, "cloudsql");
    EXPECT_FALSE(library::builtin_library_parsed("gcp"));
}

TEST(DrawioGcp, ReadsTheIconsOfEachPalette)
{
    auto kind = [](const std::string& shape, const std::string& label) -> std::string {
        const gcp::Page p = read({ { "a", "1", "shape=" + shape + ";", label } });
        auto m = p.meanings.find("a");
        if (m == p.meanings.end()) {
            return "";
        }
        return m->second.kind + (m->second.category ? "/" + *m->second.category : "")
            + (m->second.name ? "=" + *m->second.name : "");
    };
    EXPECT_EQ(kind("mxgraph.gcp3.computeengine", "Compute\nEngine"),
        "computeengine="); // the product only: unnamed
    EXPECT_EQ(kind("mxgraph.gcp3.cloudspanner", "Ledger"), "spanner"); // a name of its own stays
    EXPECT_EQ(kind("mxgraph.gcp3.cloudsql", "Orders\nCloud SQL"), "cloudsql=Orders");
    EXPECT_EQ(kind("mxgraph.gcp3.databases", "Orders\nFirestore"), "firestore=Orders");
    EXPECT_EQ(kind("mxgraph.gcp3.dataanalytics", "Data\nAnalytics"), "product/dataanalytics=");
    EXPECT_EQ(kind("mxgraph.gcp3.developer_tools", "Developer\nTools"), "product/developertools=");
    EXPECT_EQ(kind("mxgraph.gcp3.databases", "Ledger"), "product/databases");
    EXPECT_EQ(kind("mxgraph.gcp2.cloud_sql", "Cloud SQL"), "cloudsql=");
    EXPECT_EQ(kind("mxgraph.gcp2.container_engine", "Kubernetes\nEngine"), "gke=");
    EXPECT_EQ(kind("mxgraph.gcp.compute.compute_engine", "web"), "computeengine");
    // Device pictograms and unknown names are no product.
    EXPECT_EQ(kind("mxgraph.gcp2.laptop", "Laptop"), "");
    EXPECT_EQ(kind("mxgraph.gcp3.nothing", ""), "");
    EXPECT_EQ(kind("mxgraph.aws4.lambda", "Cloud SQL"), "");
    // A category icon with a product it does not list: the last line is the product's name.
    const gcp::Page p = read({ { "a", "1", "shape=mxgraph.gcp3.databases;", "Ledger\nNewDB" } });
    ASSERT_TRUE(p.meanings.contains("a"));
    EXPECT_EQ(p.meanings.at("a").name, std::optional<std::string>("Ledger"));
    EXPECT_EQ(p.meanings.at("a").classifier, std::optional<std::string>("NewDB"));
}

TEST(DrawioGcp, ReadsAProductCardAsItsProduct)
{
    const std::string xml = page(card("c1", "Analytics Backend&lt;br&gt;BigQuery", 0, 0)
        + card("c2", "Cloud&#xa;SQL", 200, 0)
        + card("c3", "Analytics&#xa;(Data Warehouse)&#xa;BigQuery", 400, 0)
        + card("c4", "Code Repository&#xa;DevTools", 600, 0)
        + card("c5", "Name&#xa;Cloud Load&#xa;Balancing", 800, 0)
        + card("c6", "Ledger", 0, 100,
            "shape=mxgraph.gcp2.cloud_spanner;part=1;labelPosition=right;fillColor=#5184F3;")
        + card("c7", "", 200, 100, "shape=mxgraph.gcp2.laptop;part=1;"));
    ImportResult r = import_drawio(xml);
    const Element* c1 = cell(r.model, "c1");
    ASSERT_NE(c1, nullptr);
    EXPECT_EQ(c1->kind, "gcp:bigquery");
    EXPECT_EQ(c1->name, "Analytics Backend");
    EXPECT_FALSE(c1->shape);
    EXPECT_FALSE(c1->style); // the kind draws Google's icon
    EXPECT_FALSE(c1->properties.find("drawio.style")); // and goes back as one
    EXPECT_EQ(cell(r.model, "c1-icon"), nullptr); // the icon is the card's
    EXPECT_EQ(cell(r.model, "c2")->kind, "gcp:cloudsql");
    EXPECT_EQ(cell(r.model, "c2")->name, "");
    EXPECT_EQ(cell(r.model, "c3")->name, "Analytics");
    EXPECT_EQ(cell(r.model, "c3")->description, std::optional<std::string>("Data Warehouse"));
    EXPECT_EQ(cell(r.model, "c5")->kind, "gcp:cloudloadbalancing");
    EXPECT_EQ(cell(r.model, "c5")->name, "Name");
    EXPECT_FALSE(cell(r.model, "c5")->description);
    EXPECT_EQ(cell(r.model, "c6")->kind, "gcp:spanner");
    EXPECT_EQ(cell(r.model, "c6")->name, "Ledger");
    // A picture or pictogram that names no product leaves its card as drawn.
    EXPECT_FALSE(cell(r.model, "c4")->kind.starts_with("gcp:"));
    EXPECT_NE(cell(r.model, "c4-icon"), nullptr);
    EXPECT_FALSE(cell(r.model, "c7")->kind.starts_with("gcp:"));
    ASSERT_TRUE(r.model.libraries.has_value());
    EXPECT_EQ(r.model.libraries->size(), 1u); // `use "gcp@^1"`
}

TEST(DrawioGcp, ReadsZonesAsBoundariesHoldingTheBoxesInside)
{
    const std::string logo
        = "<mxCell id=\"logo\" value=\"\" "
          "style=\"shape=mxgraph.gcp2.google_cloud_platform;fillColor=#F6F6F6;"
          "strokeColor=none;\" vertex=\"1\" parent=\"g\"><mxGeometry width=\"23\" height=\"20\" "
          "relative=\"1\" "
          "as=\"geometry\"><mxPoint x=\"20\" y=\"10\" as=\"offset\"/></mxGeometry></mxCell>";
    const std::string xml = page(
        zone("g", "&lt;b&gt;Google &lt;/b&gt;Cloud Platform", "#F6F6F6", 0, 0, 1000, 600) + logo
        + zone("r", "us-east1", "#ECEFF1", 20, 40, 500, 500, "g")
        + zone("z", "Zone 1", "#E1F5FE", 40, 80, 400, 300, "g")
        + // a zone by its label, inside the region
        card("c", "Web&#xa;Compute Engine", 60, 120) + // a top-level card drawn inside the cloud
        zone("e", "Mobile Devices", "#F1F8E9", 600, 40, 300, 200, "g")
        + vertex("p", "Phone", "rounded=1;", 650, 100, 60, 40, "g") + // inside the devices' box
        zone("x", "Nothing inside", "#F3E5F5", 600, 300, 300, 100, "g")
        + zone("o", "On-premises", "#EFEBE9", 1100, 0, 300, 300)
        + zone("pr", "shop-prod", "#F6F6F6", 1100, 400, 300, 200)
        + zone("k", "Kubernetes cluster", "#FCE4EC", 1500, 0, 300, 300));
    ImportResult r = import_drawio(xml);
    const Element* cloud = cell(r.model, "g");
    ASSERT_NE(cloud, nullptr);
    EXPECT_EQ(cloud->kind, "gcp:cloud");
    EXPECT_EQ(cell(r.model, "logo"), nullptr); // the logo says the zone is the cloud
    const Element* region = cell(r.model, "r");
    EXPECT_EQ(region->kind, "gcp:region");
    EXPECT_EQ(region->name, "us-east1");
    EXPECT_EQ(region->parent, std::optional<ElementId>(cloud->id));
    const Element* z = cell(r.model, "z");
    EXPECT_EQ(z->kind, "gcp:zone");
    EXPECT_EQ(
        z->parent, std::optional<ElementId>(region->id)); // drawn inside it, a sibling in draw.io
    const Element* web = cell(r.model, "c");
    EXPECT_EQ(web->kind, "gcp:computeengine");
    // Drawn inside the cloud's outline beside it: the cloud's. A zone holds what is beside it in
    // draw.io, so the zone of the cloud's own children does not reach it.
    EXPECT_EQ(web->parent, std::optional<ElementId>(cloud->id));
    const Element* devices = cell(r.model, "e");
    EXPECT_EQ(devices->kind, "group");
    EXPECT_EQ(cell(r.model, "p")->parent, std::optional<ElementId>(devices->id));
    EXPECT_NE(cell(r.model, "x")->kind, "group"); // a coloured box holding nothing is a box
    const Element* premises = cell(r.model, "o");
    EXPECT_EQ(premises->kind, "group");
    EXPECT_EQ(std::count(premises->tags.begin(), premises->tags.end(), "on-premises"), 1);
    EXPECT_EQ(cell(r.model, "pr")->kind, "gcp:project");
    EXPECT_EQ(cell(r.model, "k")->kind, "gcp:gke");
}

TEST(DrawioGcp, ReadsThePathColoursAsTags)
{
    // An icon of draw.io's Google Cloud palette makes it a Google Cloud page.
    const std::string xml = page(gcp_icon() + card("a", "Cloud Run", 0, 0)
        + card("b", "Pub/Sub", 300, 0) + line("p1", "a", "b", "strokeColor=#4284F3;")
        + line("p2", "a", "b", "strokeColor=#4284F3;dashed=1;dashPattern=1 3;")
        + line("p3", "a", "b", "strokeColor=#9E9E9E;dashed=1;dashPattern=1 3;")
        + line("p4", "a", "b", "strokeColor=#34A853;")
        + line("p5", "a", "b", "strokeColor=#EA4335;"));
    ImportResult r = import_drawio(xml);
    // The theme's tags, beside any the importer reads from every line (`green line`).
    auto tags = [&](const std::string& id) {
        std::vector<std::string> out;
        for (const std::string& t : edge(r.model, id)->tags) {
            if (t == "secondary" || t == "optional" || t == "success" || t == "failure") {
                out.push_back(t);
            }
        }
        return out;
    };
    EXPECT_TRUE(tags("p1").empty());
    EXPECT_EQ(tags("p2"), (std::vector<std::string> { "optional" }));
    EXPECT_EQ(tags("p3"), (std::vector<std::string> { "secondary", "optional" }));
    EXPECT_EQ(tags("p4"), (std::vector<std::string> { "success" }));
    EXPECT_EQ(tags("p5"), (std::vector<std::string> { "failure" }));
    // A page with no Google Cloud shape says nothing by colour.
    ImportResult plain = import_drawio(page(vertex("a", "A", "rounded=1;", 0, 0, 80, 40)
        + vertex("b", "B", "rounded=1;", 200, 0, 80, 40)
        + line("p", "a", "b", "strokeColor=#9E9E9E;")));
    const auto& plain_tags = edge(plain.model, "p")->tags;
    EXPECT_EQ(std::count(plain_tags.begin(), plain_tags.end(), "secondary"), 0);
}

TEST(DrawioGcp, WritesProductsAsGcp3IconsThatReadBack)
{
    ImportResult r = import_drawio(page(card("c1", "Analytics Backend&#xa;BigQuery", 0, 0)
        + card("c2", "Orders&#xa;(Primary)&#xa;Firestore", 300, 0) + card("c3", "Cloud Run", 600, 0)
        + vertex(
            "n", "Ledger&lt;br&gt;NewDB", "shape=mxgraph.gcp3.databases;html=1;", 900, 0, 50, 50)
        + vertex("nd", "Ledger&lt;br&gt;(Books)&lt;br&gt;NewDB",
            "shape=mxgraph.gcp3.databases;html=1;", 1000, 0, 50, 50)
        + card("u", "Cloud SQL", 1100, 0)));
    // An unnamed product with a description goes as its product over the description.
    {
        const Element* u = cell(r.model, "u");
        ASSERT_NE(u, nullptr);
        Element changed = *u;
        changed.description = "replica";
        r.model.elements.set(changed.id, changed);
    }
    const std::string drawio = exported_drawio(r.model);
    EXPECT_NE(drawio.find("shape=mxgraph.gcp3.bigquery;fillColor=#4285f4;"), std::string::npos)
        << drawio;
    EXPECT_NE(drawio.find("shape=mxgraph.gcp3.databases;fillColor=#9aa0a6;"),
        std::string::npos); // Firestore's category
    EXPECT_NE(drawio.find("Analytics Backend&lt;br&gt;BigQuery"), std::string::npos);
    ImportResult back = import_drawio(drawio);
    for (const std::string id : { "c1", "c2", "c3", "n", "nd", "u" }) {
        const Element* before = cell(r.model, id);
        const Element* after = cell(back.model, id);
        ASSERT_NE(after, nullptr) << id;
        EXPECT_EQ(after->kind, before->kind) << id;
        EXPECT_EQ(after->name, before->name) << id;
        EXPECT_EQ(after->description, before->description) << id;
        EXPECT_EQ(after->classifiers, before->classifiers) << id;
        EXPECT_EQ(fact(*after, "category"), fact(*before, "category")) << id;
    }
    EXPECT_EQ(cell(back.model, "c2")->description, std::optional<std::string>("Primary"));
    EXPECT_EQ(cell(back.model, "n")->classifiers, (std::vector<std::string> { "NewDB" }));
    EXPECT_EQ(cell(back.model, "nd")->description, std::optional<std::string>("Books"));
    EXPECT_EQ(cell(back.model, "u")->name, "");
    EXPECT_EQ(cell(back.model, "u")->description, std::optional<std::string>("replica"));
    // A gcp:product's description that names a product is not written: it would read as the
    // product.
    EXPECT_EQ(gcp::vertex_cell("product", "Orders", std::vector<std::string> { "NewDB" },
                  std::string("Batch"),
                  { Fact { "category", { "databases" }, FactValueKind::Word } }, false)
                  ->label,
        "Orders<br>NewDB");
    // A name that is another way of writing the product stays (only the product's label reads as
    // unnamed).
    EXPECT_EQ(gcp::vertex_cell("gke", "GKE", { }, std::nullopt, { }, false)->label,
        "GKE<br>Google Kubernetes Engine");
}

TEST(DrawioGcp, WritesBoundariesAsGooglesZones)
{
    std::optional<gcp::Cell> region
        = gcp::vertex_cell("region", "us-east1", { }, std::nullopt, { }, true);
    ASSERT_TRUE(region);
    EXPECT_NE(region->style.find("fillColor=#ECEFF1;"), std::string::npos);
    EXPECT_NE(region->style.find("container=1;"), std::string::npos);
    EXPECT_EQ(region->label, "us-east1");
    std::optional<gcp::Cell> cloud = gcp::vertex_cell("cloud", "", { }, std::nullopt, { }, true);
    ASSERT_TRUE(cloud);
    EXPECT_EQ(cloud->label, "Google Cloud");
    EXPECT_NE(cloud->logo.find("mxgraph.gcp2.google_cloud_platform"), std::string::npos);
    // A GKE cluster holding pods is Google's Kubernetes cluster zone.
    std::optional<gcp::Cell> gke = gcp::vertex_cell("gke", "prod", { }, std::nullopt, { }, true);
    ASSERT_TRUE(gke);
    EXPECT_NE(gke->style.find("fillColor=#FCE4EC;"), std::string::npos);
    EXPECT_EQ(gke->label, "prod<br>Google Kubernetes Engine");
    EXPECT_FALSE(gcp::vertex_cell("nosuchkind", "x", { }, std::nullopt, { }, false));
    EXPECT_EQ(gcp::vertex_cell("cloudsql", "A & B", { }, std::nullopt, { }, false)->label,
        "A &amp; B<br>Cloud SQL");

    // Made in DiaDraw: written as zones, read back as the same kinds.
    ImportResult r
        = import_drawio(page(gcp_icon() + zone("g", "Google Cloud", "#F6F6F6", 0, 0, 900, 500)
            + zone("r", "europe-west1", "#ECEFF1", 20, 40, 400, 300, "g")
            + card("c", "Storefront&#xa;Cloud Run", 40, 80)));
    Model m = r.model;
    for (const auto& e : r.model.elements) {
        Element changed = e;
        changed.properties.erase("drawio.style");
        m.elements.set(changed.id, changed);
    }
    const std::string drawio = exported_drawio(m);
    EXPECT_NE(drawio.find("google_cloud_platform"), std::string::npos) << drawio;
    ImportResult back = import_drawio(drawio);
    EXPECT_EQ(cell(back.model, "g")->kind, "gcp:cloud");
    EXPECT_EQ(cell(back.model, "r")->kind, "gcp:region");
    EXPECT_EQ(cell(back.model, "r")->parent, std::optional<ElementId>(cell(back.model, "g")->id));
    EXPECT_EQ(cell(back.model, "c")->kind, "gcp:cloudrun");
    EXPECT_EQ(cell(back.model, "c")->parent, std::optional<ElementId>(cell(back.model, "r")->id));
}

TEST(DrawioGcp, ReadsDrawiosGoogleCloudTemplates)
{
    // draw.io's 25 Google Cloud reference architectures (corpus/drawio): every one reads, with its
    // Google Cloud zone and its product cards as products.
    int files = 0, products = 0, clouds = 0;
    for (const auto& dir : { "drawio/templates", "drawio/drawio-diagrams" }) {
        for (const auto& entry :
            std::filesystem::directory_iterator(std::filesystem::path(DIADRAW_CORPUS_DIR) / dir)) {
            const std::string name = entry.path().filename().string();
            if (name.find("gcp_") == std::string::npos) {
                continue;
            }
            std::ifstream in(entry.path(), std::ios::binary);
            std::stringstream text;
            text << in.rdbuf();
            ImportResult r = import_drawio(text.str());
            ++files;
            for (const auto& e : r.model.elements) {
                if (e.kind == "gcp:cloud") {
                    ++clouds;
                } else if (e.kind.starts_with("gcp:") && e.kind != "gcp:region"
                    && e.kind != "gcp:zone") {
                    ++products;
                }
            }
        }
    }
    EXPECT_EQ(files, 25);
    EXPECT_EQ(clouds, 25);
    EXPECT_GE(products, 100);
}

TEST(DrawioGcp, ReadsNothingOnAPageWithoutGoogleCloud)
{
    // Boxes with no outline, filled as Google's zones or labelled as them, and lines in its path
    // colours, on a page with no Google Cloud icon, card or logo: draw.io's own drawing.
    ImportResult r = import_drawio(page(zone("a", "Project plan", "#F6F6F6", 0, 0, 300, 200)
        + zone("b", "Podcast feed", "#dae8fc", 400, 0, 300, 200)
        + zone("c", "Region", "#E3F2FD", 0, 300, 300, 200)
        + vertex("d", "Inside", "rounded=1;", 20, 350, 80, 40) + card("t", "Trace", 0, 600)
        + // a picture captioned as a product
        line("p", "a", "b", "strokeColor=#34A853;")));
    for (const auto& e : r.model.elements) {
        EXPECT_FALSE(e.kind.starts_with("gcp:")) << e.id;
    }
    ASSERT_NE(cell(r.model, "d"), nullptr);
    EXPECT_FALSE(cell(r.model, "d")->parent);
    EXPECT_FALSE(r.model.libraries && !r.model.libraries->empty());
    const auto& tags = edge(r.model, "p")->tags;
    EXPECT_EQ(std::count(tags.begin(), tags.end(), "success"), 0);
    // A label's first word says a zone only as a whole word.
    const gcp::Page p = read({ { "i", "1", "shape=mxgraph.gcp3.cloudsql;", "SQL" },
        { "z", "1", "strokeColor=none;fillColor=#dae8fc;", "Podcast feed", 0, 0, 100, 100 },
        { "y", "1", "strokeColor=none;fillColor=#dae8fc;", "Zone 2", 200, 0, 100, 100 } });
    EXPECT_FALSE(p.meanings.contains("z"));
    ASSERT_TRUE(p.meanings.contains("y"));
    EXPECT_EQ(p.meanings.at("y").kind, "zone");
}

TEST(DrawioGcp, KeepsALineDrawnFromACardsIcon)
{
    ImportResult r = import_drawio(page(gcp_icon() + card("a", "Cloud Run", 0, 0)
        + card("b", "Pub/Sub", 300, 0) + line("p", "a-icon", "b-icon", "strokeColor=#4284F3;")));
    const Relationship* p = edge(r.model, "p");
    ASSERT_NE(p, nullptr);
    EXPECT_EQ(p->source.element, cell(r.model, "a")->id);
    EXPECT_EQ(p->target.element, cell(r.model, "b")->id);
}

TEST(DrawioGcp, ReadsBrokenZonesWithoutHarm)
{
    // Duplicate ids, a zone of no finite size, negative sizes and a parent cycle: read, not crash.
    const std::string xml = page(gcp_icon() + card("c", "Cloud SQL", 50, 50)
        + zone("z", "Region", "#ECEFF1", 0, 0, 400, 400)
        + zone("z", "Zone", "#FFF3E0", 10, 10, 300, 300)
        + "<mxCell id=\"inf\" value=\"Zone\" style=\"strokeColor=none;fillColor=#FFF3E0;\" "
          "vertex=\"1\" parent=\"1\">"
          "<mxGeometry x=\"0\" y=\"0\" width=\"Infinity\" height=\"Infinity\" "
          "as=\"geometry\"/></mxCell>"
        + zone("neg", "Pod", "#E8F5E9", 100, 100, -50, -50)
        + zone("l1", "Region", "#ECEFF1", 0, 0, 100, 100, "l2")
        + zone("l2", "Region", "#ECEFF1", 0, 0, 100, 100, "l1"));
    ImportResult r = import_drawio(xml);
    const Element* sql = cell(r.model, "c");
    ASSERT_NE(sql, nullptr);
    EXPECT_EQ(sql->kind, "gcp:cloudsql");
    ASSERT_TRUE(sql->parent); // in the first region (the second cell of its id is dropped)
    const Element* region = r.model.elements.find(*sql->parent);
    ASSERT_NE(region, nullptr);
    EXPECT_EQ(region->kind, "gcp:region");
}

TEST(DrawioGcp, AOneWordProductNameIsNotTheId)
{
    // A name that is its id stands for no name written, which draws the kind's label alone: a
    // product that draws its label takes its kind's id; a category icon (gcp:product), which draws
    // none, keeps the one its name gives.
    ImportResult r = import_drawio(
        page(gcp_icon() + vertex("s", "Payers", "shape=mxgraph.gcp2.cloud_spanner;", 0, 0, 50, 50)
            + vertex("c", "Ledger", "shape=mxgraph.gcp3.databases;", 200, 0, 50, 50)));
    const Element* spanner = cell(r.model, "s");
    ASSERT_NE(spanner, nullptr);
    EXPECT_EQ(spanner->kind, "gcp:spanner");
    EXPECT_EQ(spanner->name, "Payers");
    EXPECT_EQ(last_name(spanner->id), "spanner");
    EXPECT_EQ(cell(r.model, "c")->kind, "gcp:product");
    EXPECT_EQ(cell(r.model, "c")->name, "Ledger");
    EXPECT_EQ(last_name(cell(r.model, "c")->id), "Ledger");
}

} // namespace drawio_gcp_test
