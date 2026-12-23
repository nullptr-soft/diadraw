// Google Cloud's products come in as the gcp library's kinds: the macros of PlantUML's gcp1,
// gcp2026 and gcp-icons sets, and the elements Structurizr's Google Cloud themes tag. A retired
// product and a category icon are gcp:product with its category, and the retired plantuml-gcp
// library is an error that names gcp.

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/base/string_pool.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/plantuml.hpp"
#include "diadraw/io/structurizr.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "helpers.hpp"
#include "icon_kinds_helpers.hpp"

namespace gcp_import_test {

using namespace dd;
using namespace dd::io;
using dd::test::category;
using dd::test::element;
using dd::test::round_trip;
using dd::test::uses;

namespace {

// The importers' table, to check it against the library.
#include "../src/gcp_names.inc"

} // namespace

TEST(GcpImport, EveryNameIsAKindOrCategoryOfTheLibrary)
{
    const Json* kinds = library::builtin_bundle("gcp")->get("kinds");
    ASSERT_NE(kinds, nullptr);
    const Json* values = kinds->get("product")->get("facts")->get("category")->get("values");
    ASSERT_NE(values, nullptr);
    auto check = [&](const GcpName& row) {
        const std::string_view name = row.name.view();
        const std::string_view product = row.product.view();
        const std::string_view category = row.category.view();
        if (!product.empty()) {
            EXPECT_NE(kinds->get(product), nullptr) << name << ": no gcp:" << product;
            EXPECT_TRUE(category.empty()) << name;
            EXPECT_FALSE(row.label.empty()) << name;
            return;
        }
        EXPECT_TRUE(std::ranges::any_of(
            values->as_array(), [&](const Json& v) { return v.as_string() == category; }))
            << name << ": no category " << category;
    };
    for (const auto& n : kGcpPlantUmlNames) {
        check(n);
    }
    for (const auto& n : kGcpStructurizrNames) {
        check(n);
    }
    EXPECT_GT(std::size(kGcpPlantUmlNames), 400u);
    EXPECT_EQ(std::size(kGcpStructurizrNames), 107u);
}

TEST(GcpImport, PlantUmlGcp1MacrosAreTheProducts)
{
    ImportResult r = import_plantuml(R"(@startuml
!include <gcp/GCPCommon>
!include <gcp/Compute/Cloud_Functions>
!include <gcp/Databases/Cloud_SQL>
!include <gcp/Developer_Tools/Cloud_Test_Lab>
Cloud_Functions(fn, "Start Server", "Cloud Functions")
Cloud_SQL(db, "Orders", "PostgreSQL")
Cloud_Test_Lab(lab, "Device tests", "Cloud Test Lab")
fn --> db
@enduml)");
    const Model& m = r.model;
    EXPECT_TRUE(uses(m, "gcp"));
    EXPECT_FALSE(uses(m, "plantuml-gcp"));

    const Element& fn = element(m, "fn");
    EXPECT_EQ(fn.kind, "gcp:cloudfunctions");
    EXPECT_EQ(fn.name, "Start Server");
    EXPECT_TRUE(fn.classifiers.empty()); // it only said the product
    EXPECT_FALSE(fn.shape);
    EXPECT_FALSE(fn.properties.find("icon"));
    EXPECT_FALSE(fn.properties.find("iconLibrary"));

    const Element& db = element(m, "db");
    EXPECT_EQ(db.kind, "gcp:cloudsql");
    EXPECT_EQ(db.classifiers, std::vector<std::string> { "PostgreSQL" });

    // Retired: gcp:product with its category, named by its classifier.
    const Element& lab = element(m, "lab");
    EXPECT_EQ(lab.kind, "gcp:product");
    EXPECT_EQ(category(lab), std::vector<std::string> { "developertools" });
    EXPECT_EQ(lab.classifiers, std::vector<std::string> { "Cloud Test Lab" });

    EXPECT_FALSE(test::contains(dsl::print(m), "shape"));
    EXPECT_EQ(round_trip(m), std::vector<std::string> { });
}

TEST(GcpImport, PlantUmlGcp2026MacrosAndTheirAliasesAreTheProducts)
{
    ImportResult r = import_plantuml(R"(@startuml
!include <gcp2026/GCPCommon>
!include <gcp2026/CloudRun>
!include <gcp2026/BigQuery>
!include <gcp2026/Networking>
Cloud_Run(api, "API Service", "us-central1")
BigQuery(bq, "Analytics", "Google BigQuery")
Networking(net, "Edge")
api --> bq
@enduml)");
    const Model& m = r.model;
    const Element& api = element(m, "api");
    EXPECT_EQ(api.kind, "gcp:cloudrun");
    EXPECT_EQ(api.classifiers, std::vector<std::string> { "us-central1" });
    const Element& bq = element(m, "bq");
    EXPECT_EQ(bq.kind, "gcp:bigquery");
    EXPECT_TRUE(bq.classifiers.empty()); // "Google BigQuery" is the product
    // A category icon names no product: gcp:product with that category.
    const Element& net = element(m, "net");
    EXPECT_EQ(net.kind, "gcp:product");
    EXPECT_EQ(category(net), std::vector<std::string> { "networking" });
    EXPECT_TRUE(net.classifiers.empty());
    EXPECT_EQ(round_trip(m), std::vector<std::string> { });
}

TEST(GcpImport, PlantUmlParticipantMacrosAreTheProducts)
{
    ImportResult r = import_plantuml(R"(@startuml
!include <gcp/GCPCommon>
!include <gcp/Databases/Cloud_SQL>
Cloud_SQLParticipant(db, "Orders", "SQL")
@enduml)");
    EXPECT_EQ(element(r.model, "db").kind, "gcp:cloudsql");
}

TEST(GcpImport, PlantUmlMacrosWrittenWithAsAreTheProducts)
{
    ImportResult r = import_plantuml(R"(@startuml
!include <gcp/GCPCommon>
!include <gcp/Databases/Cloud_SQL>
$Cloud_SQL(Storage, "Orders", "Cloud SQL") as orders
@enduml)");
    const Element& orders = element(r.model, "orders");
    EXPECT_EQ(orders.kind, "gcp:cloudsql");
    EXPECT_FALSE(orders.properties.find("icon"));
}

TEST(GcpImport, WithAnotherIconSetGcpsNamesAreTheProductsAndTheRestKeepTheirShapes)
{
    // Both sets define Batch; a gcp name is read as the product. AWS's own macros are aws kinds.
    ImportResult r = import_plantuml(R"(@startuml
!include <awslib/AWSCommon>
!include <awslib/Compute/Lambda>
!include <awslib/Compute/Batch>
!include <gcp/GCPCommon>
!include <gcp/Compute/Cloud_Functions>
Lambda(fn, "Handler")
Batch(jobs, "Jobs")
Cloud_Functions(cf, "Start")
@enduml)");
    EXPECT_EQ(element(r.model, "fn").kind, "aws:lambda");
    EXPECT_EQ(element(r.model, "jobs").kind, "gcp:batch");
    EXPECT_EQ(element(r.model, "cf").kind, "gcp:cloudfunctions");
    EXPECT_FALSE(element(r.model, "fn").properties.find("iconLibrary"));
    EXPECT_TRUE(uses(r.model, "aws"));
}

TEST(GcpImport, PlantUmlGcpIconsByUrlAreTheProducts)
{
    ImportResult r = import_plantuml(R"(@startuml
!define GCPPuml https://raw.githubusercontent.com/Crashedmind/PlantUML-icons-GCP/master/dist
!include GCPPuml/GCPCommon.puml
!include GCPPuml/Compute/Compute_Engine.puml
Compute_Engine(vm, "Worker", "Compute Engine")
@enduml)");
    EXPECT_EQ(element(r.model, "vm").kind, "gcp:computeengine");
    EXPECT_TRUE(element(r.model, "vm").classifiers.empty());
}

TEST(GcpImport, PlantUmlGcpMacrosInAC4DiagramAreTheProducts)
{
    ImportResult r = import_plantuml(R"(@startuml
!include <C4/C4_Container>
!include <gcp/GCPCommon>
!include <gcp/Databases/Cloud_SQL>
Container(api, "API", "Java")
Cloud_SQL(db, "Orders", "PostgreSQL")
Rel(api, db, "Reads")
@enduml)");
    const Element& db = element(r.model, "db");
    EXPECT_EQ(db.kind, "gcp:cloudsql");
    EXPECT_FALSE(db.shape);
    EXPECT_EQ(round_trip(r.model), std::vector<std::string> { });
}

TEST(GcpImport, WithoutAGcpIncludeASharedNameIsNotTheProduct)
{
    // Without a Google Cloud include, a macro that happens to share a product's name is not one.
    ImportResult r = import_plantuml(R"(@startuml
!include <awslib/AWSCommon>
!include <awslib/Compute/Batch>
Batch(jobs, "Jobs")
@enduml)");
    EXPECT_EQ(element(r.model, "jobs").kind, "aws:batch");
    EXPECT_FALSE(uses(r.model, "gcp"));
}

namespace {

    constexpr const char* kWorkspace = R"(workspace {
  model {
    shop = softwareSystem "Shop" {
      api = container "API" "Serves the shop" "Cloud Run" "Google Cloud Platform - Cloud Run"
      db = container "Orders" "" "Cloud SQL" "Google Cloud - Cloud SQL,Database"
      lab = container "Device tests" "" "" "Google Cloud Platform - Cloud Test Lab"
      web = container "Web" "" "React"
    }
    api -> db "Reads"
    live = deploymentEnvironment "Live" {
      gke = deploymentNode "Cluster" "" "" "Google Cloud Platform - Kubernetes Engine" {
        apiPods = deploymentNode "API pods" "" "" "Google Cloud Platform - Compute Engine" 3 {
          liveApi = containerInstance api "" "Google Cloud Platform - Cloud Run"
        }
      }
    }
  }
  views {
    container shop "Containers" {
      include *
    }
  }
})";

} // namespace

TEST(GcpImport, StructurizrThemeTagsAreTheProducts)
{
    ImportResult r = import_structurizr(kWorkspace, { });
    const Model& m = r.model;
    EXPECT_TRUE(uses(m, "gcp"));

    const Element& api = element(m, "shop.api");
    EXPECT_EQ(api.kind, "gcp:cloudrun");
    EXPECT_TRUE(api.classifiers.empty()); // its technology only said the product
    EXPECT_TRUE(api.tags.empty()); // the kind says what the tag did
    EXPECT_EQ(api.description, std::optional<std::string>("Serves the shop"));

    const Element& db = element(m, "shop.db");
    EXPECT_EQ(db.kind, "gcp:cloudsql");
    EXPECT_EQ(db.tags, std::vector<std::string> { "Database" });

    const Element& lab = element(m, "shop.lab");
    EXPECT_EQ(lab.kind, "gcp:product");
    EXPECT_EQ(category(lab), std::vector<std::string> { "developertools" });
    EXPECT_EQ(lab.classifiers, std::vector<std::string> { "Cloud Test Lab" });

    EXPECT_EQ(element(m, "shop.web").kind, "container");

    // A deployment node is its product, holding what it held; one that says how many instances it
    // has stays a c4 node, and an instance stays an instance of what it was.
    const Element& gke = element(m, "live.gke");
    EXPECT_EQ(gke.kind, "gcp:gke");
    const Element& pods = element(m, "live.gke.apiPods");
    EXPECT_EQ(pods.kind, "c4:node");
    EXPECT_EQ(pods.tags, std::vector<std::string> { "Google Cloud Platform - Compute Engine" });
    const Element& instance = element(m, "live.gke.apiPods.liveApi");
    EXPECT_EQ(instance.kind, "c4:instance");
    EXPECT_EQ(instance.parent, std::optional<ElementId>("live.gke.apiPods"));

    EXPECT_EQ(round_trip(m), std::vector<std::string> { });
}

TEST(GcpImport, StructurizrKeepsAWorkspacesOwnGcpId)
{
    // The library's alias is taken once every element has its id, wherever `gcp` is declared.
    ImportResult r = import_structurizr(R"(workspace {
  model {
    run = softwareSystem "Run" "" "Google Cloud Platform - Cloud Run,Google Cloud Platform - Cloud SQL"
    gcp = softwareSystem "GCP"
    user = person "User" "" "Google Cloud Platform - Cloud Run"
  }
})",
        { });
    const Model& m = r.model;
    EXPECT_EQ(element(m, "gcp").kind, "system");
    const Element& run = element(m, "run");
    EXPECT_EQ(run.kind, "gcp2:cloudrun"); // the first tag wins; gcp is the workspace's own
    EXPECT_EQ(run.tags, std::vector<std::string> { "Google Cloud Platform - Cloud SQL" });
    EXPECT_EQ(element(m, "user").kind, "person");
    EXPECT_EQ(round_trip(m), std::vector<std::string> { });
}

TEST(GcpImport, StructurizrDuplicateKeysKeepTheFirstElementsKind)
{
    // Both have id 7; the second is not added, so it changes nothing, even with gcp taken.
    ImportResult r = import_structurizr(R"({"name": "W", "model": {"softwareSystems": [
  {"id": "1", "name": "gcp"},
  {"id": "7", "name": "Shop"},
  {"id": "7", "name": "Run", "tags": "Element,Software System,Google Cloud Platform - Cloud Run"}]}})",
        { });
    for (const auto& e : r.model.elements) {
        EXPECT_FALSE(e.kind.find("gcp") == 0 && e.name == "Shop") << e.kind;
    }
    for (const auto& e : r.model.elements) {
        EXPECT_TRUE(e.kind == "system") << e.name << ": " << e.kind;
    }
    EXPECT_FALSE(uses(r.model, "gcp"));
}

TEST(GcpImport, StructurizrJsonThemeTagsAreTheProducts)
{
    ImportResult r = import_structurizr(R"({
  "name": "Shop",
  "model": {
    "softwareSystems": [{
      "id": "1", "name": "Shop", "tags": "Element,Software System",
      "containers": [
        {"id": "2", "name": "Events", "technology": "Cloud PubSub", "tags": "Element,Container,Google Cloud Platform - Cloud PubSub"}
      ]
    }]
  },
  "views": {"configuration": {"themes": ["https://static.structurizr.com/themes/google-cloud-platform-v1.5/theme.json"]}}
})",
        { });
    const Element* found = nullptr;
    for (const auto& e : r.model.elements) {
        if (e.name == "Events") {
            found = &e;
        }
    }
    ASSERT_NE(found, nullptr);
    const Element& events = *found;
    EXPECT_EQ(events.kind, "gcp:pubsub");
    EXPECT_TRUE(events.classifiers.empty()); // the theme's name for the product
    EXPECT_TRUE(events.tags.empty());
}

TEST(GcpImport, ThePlantumlGcpLibraryIsRetiredForGcp)
{
    auto r
        = library::resolve_uses({ { "plantuml-gcp", "^1", "gcp" } }, { library::builtin_source() });
    ASSERT_EQ(r.unresolved.size(), 1u);
    EXPECT_TRUE(test::contains(r.unresolved[0].message, "plantuml-gcp was retired"))
        << r.unresolved[0].message;
    EXPECT_TRUE(test::contains(r.unresolved[0].message, "use \"gcp@^1\""))
        << r.unresolved[0].message;
    EXPECT_EQ(library::builtin_bundle("plantuml-gcp"), nullptr);
}

// A built-in library is parsed only when something asks for it: a document that uses none, a
// c4 one and a PlantUML include of another set parse no aws, whose JSON is the largest. ctest runs
// each test in a process of its own; run with others in one process, an earlier test may have
// parsed aws, and this one then skips.
TEST(BuiltinLibraries, APathParsesNoLibraryItDoesNotUse)
{
    if (library::builtin_library_parsed("aws")) {
        GTEST_SKIP() << "aws was parsed earlier in this process";
    }
    auto plain = dsl::parse("model {\n  a = system \"A\"\n  b = container \"B\"\n  a -> b\n}\nview "
                            "v {\n  include **\n}\n");
    ASSERT_TRUE(plain.diagnostics.empty());
    EXPECT_FALSE(test::render_with_libraries(plain.model, "v").empty());
    auto c4 = dsl::parse(
        "use \"c4@^1\"\nmodel {\n  web = c4:browserapp \"Shop\"\n}\nview v {\n  include **\n}\n");
    ASSERT_TRUE(c4.diagnostics.empty());
    EXPECT_FALSE(test::render_with_libraries(c4.model, "v").empty());
    EXPECT_TRUE(library::builtin_library_parsed("c4"));
    ImportResult k8s = import_plantuml(R"(@startuml
!include <kubernetes/k8s-sprites-labeled-25pct>
!include shared.puml
component api
@enduml)");
    EXPECT_FALSE(k8s.model.elements.empty());
    EXPECT_FALSE(library::builtin_library_parsed("aws"));
}

} // namespace gcp_import_test
