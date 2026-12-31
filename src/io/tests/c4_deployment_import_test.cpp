// Structurizr's and C4-PlantUML's deployment models come in as the c4 library's kinds: an
// environment holding its nodes, nodes with their instance counts, infrastructure, and instances
// `of` what they are instances of. The lines between instances are drawn by the view, not copied.

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/plantuml.hpp"
#include "diadraw/io/structurizr.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/model/views.hpp"
#include "helpers.hpp"

namespace c4_deployment_import_test {

using namespace dd;
using namespace dd::io;

namespace {

    constexpr const char* kDsl = R"(workspace {
  model {
    bank = softwareSystem "Internet Banking" {
      web = container "Web Application" "Delivers the SPA" "Java" "Web"
      api = container "API Application" "JSON API" "Java"
    }
    web -> api "Makes API calls to" "JSON/HTTPS"
    live = deploymentEnvironment "Live" {
      deploymentNode "Big Bank plc" "" "Data center" {
        webNode = deploymentNode "bigbank-web" "" "Ubuntu" "" 4 {
          liveWeb = containerInstance web "" "Blue"
        }
        apiNode = deploymentNode "bigbank-api" "" "Ubuntu" {
          liveApi = containerInstance api
          instances 1
        }
        lb = infrastructureNode "Load balancer" "Spreads load" "F5"
      }
      lb -> liveWeb "Forwards to" "HTTPS"
    }
  }
  views {
    deployment bank "Live" "LiveDeployment" {
      include *
    }
  }
})";

    const Fact* fact(const Element& e, const std::string& name) { return find_fact(e.facts, name); }

    const Element& element(const Model& model, std::string_view id)
    {
        const Element* e = model.elements.find(id);
        EXPECT_TRUE(e) << id;
        static const Element kNone;
        return e ? *e : kNone;
    }

} // namespace

TEST(C4DeploymentImport, StructurizrDeploymentIsTheC4Kinds)
{
    ImportResult r = import_structurizr(kDsl, { });
    const Model& m = r.model;
    ASSERT_TRUE(m.libraries);
    EXPECT_TRUE(
        std::ranges::any_of(*m.libraries, [](const LibraryUse& u) { return u.name == "c4"; }));

    const Element& live = element(m, "live");
    EXPECT_EQ(live.kind, "c4:environment");
    EXPECT_EQ(live.name, "Live");
    EXPECT_FALSE(live.parent);

    const Element& plc = element(m, "live.deploymentNode1");
    EXPECT_EQ(plc.kind, "c4:node");
    EXPECT_EQ(plc.classifiers, std::vector<std::string> { "Data center" });
    EXPECT_FALSE(plc.properties.find("environment"));

    const Element& web_node = element(m, "live.deploymentNode1.webNode");
    ASSERT_TRUE(fact(web_node, "instances"));
    EXPECT_EQ(fact(web_node, "instances")->values, std::vector<std::string> { "4" });
    EXPECT_FALSE(web_node.properties.find("instances"));
    // One is how many there are when none is said.
    EXPECT_FALSE(fact(element(m, "live.deploymentNode1.apiNode"), "instances"));

    const Element& lb = element(m, "live.deploymentNode1.lb");
    EXPECT_EQ(lb.kind, "c4:infrastructure");
    EXPECT_EQ(lb.classifiers, std::vector<std::string> { "F5" });

    // An instance says only what it adds to what it is an instance of.
    const Element& web = element(m, "live.deploymentNode1.webNode.liveWeb");
    EXPECT_EQ(web.kind, "c4:instance");
    ASSERT_TRUE(fact(web, "of"));
    EXPECT_EQ(fact(web, "of")->values, std::vector<std::string> { "bank.web" });
    EXPECT_EQ(web.name, "liveWeb"); // unnamed: drawn with the web application's
    EXPECT_TRUE(web.classifiers.empty());
    EXPECT_FALSE(web.description);
    EXPECT_EQ(web.tags, std::vector<std::string> { "Blue" });
    EXPECT_FALSE(web.properties.find("instanceOf"));
}

TEST(C4DeploymentImport, StructurizrInstanceLinesAreDrawnNotWritten)
{
    ImportResult r = import_structurizr(kDsl, { });
    const Model& m = r.model;
    // The written lines only: the container line, and the load balancer's line to an instance.
    std::vector<std::string> lines;
    for (const auto& rel : m.relationships) {
        lines.push_back(rel.source.element + "->" + rel.target.element);
    }
    EXPECT_EQ(lines,
        (std::vector<std::string> { "bank.web->bank.api",
            "live.deploymentNode1.lb->live.deploymentNode1.webNode.liveWeb" }));
    // The deployment view draws the line between the instances.
    auto view
        = test::ok(resolve_view(m, "LiveDeployment", library::builtin_kind_bases(m.libraries)));
    auto drawn = std::ranges::find_if(view.relationships, [](const Relationship& rel) {
        return rel.source.element == "live.deploymentNode1.webNode.liveWeb"
            && rel.target.element == "live.deploymentNode1.apiNode.liveApi";
    });
    ASSERT_NE(drawn, view.relationships.end());
    EXPECT_EQ(drawn->label, "Makes API calls to");
    EXPECT_TRUE(drawn->implied);
}

TEST(C4DeploymentImport, StructurizrImportPrintsAndParsesBack)
{
    ImportResult r = import_structurizr(kDsl, { });
    const std::string text = dsl::print(r.model);
    EXPECT_TRUE(test::contains(text, "live = c4:environment \"Live\" {")) << text;
    EXPECT_TRUE(test::contains(text, "liveWeb = c4:instance of bank.web tag \"Blue\"")) << text;
    EXPECT_TRUE(test::contains(text, "instances \"4\"")) << text;
    auto parsed = dsl::parse(text);
    EXPECT_TRUE(parsed.diagnostics.empty()) << parsed.diagnostics[0].message << "\n" << text;
    EXPECT_EQ(parsed.model.elements.size(), r.model.elements.size());
}

TEST(C4DeploymentImport, StructurizrJsonDropsTheCopiedInstanceLines)
{
    const char* json = R"({
  "name": "Bank",
  "model": {
    "softwareSystems": [{
      "id": "1", "name": "Internet Banking",
      "containers": [
        {"id": "2", "name": "Web", "technology": "Java",
         "relationships": [{"id": "10", "sourceId": "2", "destinationId": "3", "description": "Calls"}]},
        {"id": "3", "name": "API"}
      ]
    }],
    "deploymentNodes": [{
      "id": "20", "name": "Server", "environment": "Live", "technology": "Ubuntu", "instances": 3,
      "containerInstances": [
        {"id": "21", "containerId": "2", "instanceId": 1, "environment": "Live",
         "relationships": [{"id": "30", "sourceId": "21", "destinationId": "22", "description": "Calls",
                            "linkedRelationshipId": "10"}]},
        {"id": "22", "containerId": "3", "instanceId": 1, "environment": "Live"}
      ]
    }]
  },
  "views": {
    "deploymentViews": [{"key": "Live", "softwareSystemId": "1", "environment": "Live",
                         "elements": [{"id": "20"}, {"id": "21"}, {"id": "22"}]}]
  }
})";
    ImportResult r = import_structurizr(json, { });
    const Model& m = r.model;
    ASSERT_EQ(m.relationships.size(), 1U);
    EXPECT_EQ(m.relationships.begin()->source.element, "Internet_Banking.Web");
    const Element& server = element(m, "Live.Server");
    EXPECT_EQ(server.kind, "c4:node");
    ASSERT_TRUE(fact(server, "instances"));
    EXPECT_EQ(fact(server, "instances")->values, std::vector<std::string> { "3" });
    const Element& web = element(m, "Live.Server.Web");
    EXPECT_EQ(web.kind, "c4:instance");
    ASSERT_TRUE(fact(web, "of"));
    EXPECT_EQ(fact(web, "of")->values, std::vector<std::string> { "Internet_Banking.Web" });
    auto view = test::ok(resolve_view(m, "Live", library::builtin_kind_bases(m.libraries)));
    EXPECT_TRUE(std::ranges::any_of(view.relationships, [](const Relationship& rel) {
        return rel.source.element == "Live.Server.Web" && rel.target.element == "Live.Server.API";
    }));
}

TEST(C4DeploymentImport, PlantUmlDeploymentNodeIsANodeWithItsTypeAsTechnology)
{
    ImportResult r = import_plantuml(R"(@startuml
!include <C4/C4_Deployment>
Deployment_Node(dc, "Big Bank plc", "Data center") {
  Node(web, "bigbank-web", "Ubuntu 16.04") {
    Container(app, "Web Application", "Java")
  }
}
@enduml)");
    const Element& dc = element(r.model, "dc");
    EXPECT_EQ(dc.kind, "c4:node");
    EXPECT_EQ(dc.classifiers, std::vector<std::string> { "Data center" });
    EXPECT_FALSE(dc.shape);
    EXPECT_FALSE(dc.properties.find("type"));
    const Element& web = element(r.model, "dc.web");
    EXPECT_EQ(web.kind, "c4:node");
    EXPECT_EQ(web.classifiers, std::vector<std::string> { "Ubuntu 16.04" });
    EXPECT_EQ(element(r.model, "dc.web.app").kind, "container");
}

TEST(C4DeploymentImport, AnUnnamedSystemInstanceIsNotNamedAsItsSystem)
{
    ImportResult r = import_structurizr(R"(workspace {
  model {
    s = softwareSystem "Mainframe"
    a = softwareSystem "API"
    a -> s "Uses"
    live = deploymentEnvironment "Live" {
      deploymentNode "Data centre" {
        softwareSystemInstance s
        softwareSystemInstance a
      }
    }
  }
})");
    // Printed and read back, each `of` still names the system, not the instance.
    auto parsed = dsl::parse(dsl::print(r.model));
    ASSERT_TRUE(parsed.diagnostics.empty()) << parsed.diagnostics[0].message;
    const Element& instance = element(parsed.model, "live.deploymentNode1.sInstance");
    ASSERT_TRUE(fact(instance, "of"));
    EXPECT_EQ(fact(instance, "of")->values, std::vector<std::string> { "s" });
    EXPECT_EQ(instance.name, "sInstance");
    ASSERT_TRUE(fact(element(parsed.model, "live.deploymentNode1.aInstance"), "of"));
    EXPECT_EQ(fact(element(parsed.model, "live.deploymentNode1.aInstance"), "of")->values,
        std::vector<std::string> { "a" });
}

TEST(C4DeploymentImport, AJsonInstanceOfNothingKeepsItsKindAndLostBendsAreReported)
{
    const char* json = R"({
  "model": {
    "softwareSystems": [{
      "id": "1", "name": "Bank",
      "containers": [
        {"id": "2", "name": "Web",
         "relationships": [{"id": "10", "sourceId": "2", "destinationId": "3", "description": "Calls"}]},
        {"id": "3", "name": "API"}
      ]
    }],
    "deploymentNodes": [{
      "id": "20", "name": "Server", "environment": "Live",
      "containerInstances": [
        {"id": "21", "containerId": "2", "environment": "Live",
         "relationships": [{"id": "30", "sourceId": "21", "destinationId": "22", "linkedRelationshipId": "10"}]},
        {"id": "22", "containerId": "3", "environment": "Live"},
        {"id": "23", "containerId": "99", "environment": "Live"}
      ]
    }]
  },
  "views": {
    "deploymentViews": [{"key": "Live", "environment": "Live",
                         "elements": [{"id": "20", "x": 10, "y": 10}, {"id": "21", "x": 20, "y": 20}],
                         "relationships": [{"id": "30", "vertices": [{"x": 5, "y": 5}]}]}]
  }
})";
    ImportResult r = import_structurizr(json, { });
    const Element* stray = nullptr;
    for (const auto& e : r.model.elements) {
        if (e.parent && *e.parent == "Live.Server" && !find_fact(e.facts, "of")) {
            stray = &e;
        }
    }
    ASSERT_TRUE(stray);
    EXPECT_EQ(stray->kind, "container");
    EXPECT_EQ(*stray->properties.find("instanceOf"), "99");
    EXPECT_TRUE(std::ranges::any_of(r.report.dropped, [](const ImportIssue& i) {
        return i.message.find("bends of 1 line(s) between instances") != std::string::npos;
    })) << "no report of the lost bends";
}

TEST(C4DeploymentImport, AnOfThatReadsAsAnotherElementAndDeploymentGroupsAreReported)
{
    // A node named as the system holds a node named as its container: `of Bank.Web` would read as
    // the node `Live.Bank.Web`.
    const char* json = R"({
  "model": {
    "softwareSystems": [{"id": "1", "name": "Bank", "containers": [{"id": "2", "name": "Web"}]}],
    "deploymentNodes": [{
      "id": "20", "name": "Bank", "environment": "Live",
      "children": [{"id": "21", "name": "Web", "environment": "Live",
                    "containerInstances": [{"id": "22", "containerId": "2", "environment": "Live"}]}]
    }]
  }
})";
    ImportResult r = import_structurizr(json, { });
    EXPECT_TRUE(std::ranges::any_of(r.report.notes, [](const std::string& n) {
        return n.find("1 deployment instance(s) have an `of` that reads as another element")
            != std::string::npos;
    }));
    ImportResult grouped = import_structurizr(R"(workspace {
  model {
    s = softwareSystem "S"
    live = deploymentEnvironment "Live" {
      deploymentNode "Box" {
        softwareSystemInstance s "blue"
      }
    }
  }
})");
    EXPECT_TRUE(std::ranges::any_of(grouped.report.notes, [](const std::string& n) {
        return n.find("Deployment groups are not read") != std::string::npos;
    }));
}

} // namespace c4_deployment_import_test
