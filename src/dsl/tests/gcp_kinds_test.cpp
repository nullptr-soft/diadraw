// The gcp library: Google Cloud's products as kinds built on the built-in kinds and drawn with
// Google's icons, gcp:product with its category, the boundary kinds, the google theme, and the
// licence exception that lets the library ship.

#include <gtest/gtest.h>

#include <string>
#include <utility>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace gcp_kinds_test {

using namespace dd;

namespace {

    library::LibrarySet gcp_set() { return test::builtin_set("gcp", "gcp"); }

    /// The parse's diagnostics, then the references the gcp library does not know.
    std::vector<std::string> messages_in(const std::string& source)
    {
        auto r = dsl::parse(source);
        std::vector<std::string> out;
        for (const auto& d : r.diagnostics) {
            out.push_back(d.message);
        }
        for (auto& line : test::unknown_reference_lines(r.model, gcp_set())) {
            out.push_back(std::move(line));
        }
        return out;
    }

    constexpr const char* kShop = R"(use "gcp@^1"

model {
  shop = gcp:project "shop-prod" {
    eu = gcp:region "europe-west1" {
      web = gcp:cloudrun "Storefront"
      db = gcp:cloudsql "Orders" classifier "PostgreSQL 15"
      orders = gcp:pubsub "orders"
      lb = gcp:cloudloadbalancing "LB"
    }
    other = gcp:product "Batch" category compute
  }
  shop.eu.web -> shop.eu.db
  shop.eu.web -> shop.eu.orders tag "secondary"
}

view shop {
  include **
  theme gcp:google
}
)";

} // namespace

TEST(GcpKinds, TheLibraryIsBuiltInAndAllowedToShip)
{
    const Json* bundle = library::builtin_bundle("gcp");
    ASSERT_NE(bundle, nullptr);
    EXPECT_EQ(library::check_license(*bundle).status, library::LicenseStatus::Allowed);
    // The exception is the built-in library's alone: its name, Google's page and no extra terms.
    // A manifest with this name and licence, and `extra` before Google's page as its source.
    auto check = [](const std::string& name, const std::string& extra) {
        const std::string manifest = R"({"name":")" + name
            + R"(","license":"LicenseRef-Google-Cloud-Icons",)" + extra
            + R"("source":{"kind":"other","url":"https://cloud.google.com/icons"}})";
        return library::check_license(*Json::parse(manifest)).status;
    };
    EXPECT_EQ(check("gcp", ""), library::LicenseStatus::Allowed);
    EXPECT_EQ(check("gcp", R"("licenseNotes":" ",)"), library::LicenseStatus::Allowed);
    EXPECT_EQ(check("icons", ""), library::LicenseStatus::Unknown);
    EXPECT_EQ(check("gcp", R"("licenseNotes":"x",)"), library::LicenseStatus::Unknown);
    EXPECT_EQ(
        library::check_license(
            *Json::parse(
                R"({"name":"gcp","license":"LicenseRef-Google-Cloud-Icons","source":{"kind":"other"}})"))
            .status,
        library::LicenseStatus::Unknown);
    EXPECT_EQ(
        library::check_license(*Json::parse(R"({"license":"LicenseRef-Other-Icons"})")).status,
        library::LicenseStatus::Unknown);
}

TEST(GcpKinds, ProductsBoundariesAndTheOtherProductAreKinds)
{
    const auto set = gcp_set();
    for (const char* kind : { "gcp:cloudrun", "gcp:cloudsql", "gcp:bigquery", "gcp:pubsub",
             "gcp:gke", "gcp:iam", "gcp:vpc", "gcp:spanner", "gcp:computeengine", "gcp:product",
             "gcp:cloud", "gcp:project", "gcp:region", "gcp:zone", "gcp:subnet",
             "gcp:instancegroup", "gcp:pod" }) {
        EXPECT_TRUE(set.has_kind(kind)) << kind;
    }
    EXPECT_EQ(library::builtin_kind_ids("gcp").size(), 205U + 1U + 7U);
    const auto facts = set.kind_facts("gcp:product");
    ASSERT_EQ(facts.size(), 1U);
    EXPECT_EQ(facts[0].name, "category");
    const auto shop = messages_in(kShop);
    EXPECT_TRUE(shop.empty()) << testing::PrintToString(shop);
}

TEST(GcpKinds, ProductsAreTheBuiltInKindTheyAre)
{
    auto r = dsl::parse(R"(use "gcp@^1"
model {
  db = gcp:cloudsql "Orders"
  bq = gcp:bigquery "Analytics"
  topic = gcp:pubsub "orders"
  run = gcp:cloudrun "Web"
  lb = gcp:cloudloadbalancing "LB"
}
view data { include database }
view queues { include queue }
view runs { include container }
view rest { include component }
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    const auto bases = library::builtin_kind_bases(r.model.libraries);
    auto ids = [&](const char* view) {
        std::vector<std::string> out;
        for (const auto& e : test::ok(resolve_view(r.model, view, bases)).elements) {
            out.push_back(e.id);
        }
        return out;
    };
    EXPECT_EQ(ids("data"), (std::vector<std::string> { "db", "bq" }));
    EXPECT_EQ(ids("queues"), (std::vector<std::string> { "topic" }));
    EXPECT_EQ(ids("runs"), (std::vector<std::string> { "run" }));
    EXPECT_EQ(ids("rest"), (std::vector<std::string> { "lb" }));
}

TEST(GcpKinds, AProductDrawsItsIconAndAnotherProductItsCategorys)
{
    auto r = dsl::parse(kShop);
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    const std::string svg = test::render_with_libraries(r.model, "shop");
    // Cloud Run has an icon of its own, in Google's four colours.
    const std::string run = test::item_svg(svg, "dd-node", "shop.eu.web");
    EXPECT_TRUE(test::contains(run, "viewBox=\"0 0 512 512\"")) << run;
    EXPECT_TRUE(test::contains(run, "#ea4335")) << run;
    EXPECT_TRUE(test::contains(run, ">Storefront</text>")) << run;
    // Cloud Load Balancing draws the Networking icon, and gcp:product its category's: Compute's.
    const std::string lb = test::item_svg(svg, "dd-node", "shop.eu.lb");
    const std::string other = test::item_svg(svg, "dd-node", "shop.other");
    EXPECT_TRUE(test::contains(lb, "#9aa0a6")) << lb;
    EXPECT_TRUE(test::contains(other, "#9aa0a6")) << other;
    ASSERT_NE(lb.find("<svg"), std::string::npos);
    ASSERT_NE(other.find("<svg"), std::string::npos);
    EXPECT_NE(lb.substr(lb.find("<svg")), other.substr(other.find("<svg")));
}

TEST(GcpKinds, BoundariesAreFilledAsGooglesZones)
{
    auto r = dsl::parse(kShop);
    const std::string svg = test::render_with_libraries(r.model, "shop");
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "shop.eu"), "fill=\"#ECEFF1\""))
        << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "shop"), "fill=\"#F6F6F6\"")) << svg;
}

TEST(GcpKinds, TheGoogleThemeColoursLinesByTheirTags)
{
    const auto set = gcp_set();
    EXPECT_EQ(set.theme_refs(), (std::vector<std::string> { "gcp:google" }));
    auto t = resolve_theme("gcp:google", { }, set.theme_resolver());
    ASSERT_TRUE(t);
    EXPECT_EQ(t->edge, "#4284F3");
    auto r = dsl::parse(kShop);
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    const std::string svg = test::render_with_libraries(r.model, "shop", set.theme_resolver());
    EXPECT_TRUE(
        test::contains(test::item_svg(svg, "dd-edge", "shop.eu.web-&gt;shop.eu.db"), "#4284F3"))
        << svg;
    EXPECT_TRUE(
        test::contains(test::item_svg(svg, "dd-edge", "shop.eu.web-&gt;shop.eu.orders"), "#9E9E9E"))
        << svg;
}

TEST(GcpKinds, AnUnknownCategoryIsReported)
{
    const auto m
        = messages_in("use \"gcp@^1\"\nmodel {\n  x = gcp:product \"X\" category netwrking\n}\n");
    ASSERT_EQ(m.size(), 1U) << testing::PrintToString(m);
    EXPECT_TRUE(test::contains(m[0], "netwrking")) << m[0];
    EXPECT_TRUE(test::contains(m[0], "networking")) << m[0];
}

TEST(GcpKinds, AProductWithNoCategoryIsAPlainTileWithItsNameUnderneath)
{
    auto r = dsl::parse(
        "use \"gcp@^1\"\nmodel {\n  x = gcp:product \"New thing\"\n}\nview v {\n  include *\n}\n");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    EXPECT_TRUE(
        messages_in("use \"gcp@^1\"\nmodel {\n  x = gcp:product \"New thing\"\n}\n").empty());
    const std::string x = test::item_svg(test::render_with_libraries(r.model, "v"), "dd-node", "x");
    EXPECT_TRUE(test::contains(x, "viewBox=\"0 0 512 512\"")) << x;
    EXPECT_TRUE(test::contains(x, "stroke=\"#9aa0a6\"")) << x;
    EXPECT_TRUE(test::contains(x, ">New thing</text>")) << x;
}

TEST(GcpKinds, AProductWithChildrenIsABoundaryTitledWithTheProduct)
{
    auto r = dsl::parse(R"(use "gcp@^1"
model {
  k = gcp:gke "Prod" {
    a = gcp:cloudrun "A"
  }
  p = gcp:product "Mine" category networking {
    b = gcp:cloudrun "B"
  }
}
view v {
  include **
}
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    const std::string k = test::item_svg(test::render_with_libraries(r.model, "v"), "dd-node", "k");
    EXPECT_TRUE(test::contains(k, "Prod [Google Kubernetes Engine]")) << k;
    // Its icon in the frame's corner, which is square, as any kind with a drawing has.
    EXPECT_TRUE(test::contains(k, "width=\"24\" height=\"24\" viewBox=\"0 0 512 512\"")) << k;
    EXPECT_TRUE(test::contains(k, "rx=\"0\"")) << k;
    const std::string p = test::item_svg(test::render_with_libraries(r.model, "v"), "dd-node", "p");
    EXPECT_TRUE(test::contains(p, "Mine [Google Cloud product]")) << p;
}

} // namespace gcp_kinds_test
