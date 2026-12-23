// The Structurizr importers: the DSL, with its views, styles and includes, and workspace JSON.

#include <gtest/gtest.h>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/import.hpp"
#include "diadraw/io/structurizr.hpp"
#include "helpers.hpp"
#include "io_test_helpers.hpp"

namespace structurizr_test {

using namespace dd;
using namespace dd::io;
using test::io_helpers::own_rule;

TEST(Structurizr, ImportsDslWithViewsStylesAndIncludes)
{
    StructurizrOptions options;
    options.resolve
        = [](const std::string& path,
              const std::optional<std::string>&) -> std::optional<std::vector<IncludedFile>> {
        if (path != "people.dsl") {
            return std::nullopt;
        }
        return std::vector<IncludedFile> { { "people.dsl",
            "user = person \"User\" \"Someone\" \"External\"" } };
    };
    const char* dsl = R"(workspace "Shop" {
  !const TECH "Java"
  model {
    !include people.dsl
    shop = softwareSystem "Shop" {
      api = container "API" "Serves" "${TECH}"
      db = container "DB" "" "" "Database"
    }
    user -> api "Uses" /* inline */ "HTTPS"
    api -> db "Reads"
  }
  views {
    container shop "Containers" {
      include *
      autoLayout lr 300 150
    }
    dynamic shop "Flow" {
      user -> api "Request"
      { api -> db "Query" }
    }
    styles {
      element "Database" {
        shape cylinder
        background #ff0000
      }
    }
  }
})";
    ImportResult r = import_structurizr(dsl, options);
    EXPECT_TRUE(r.report.dropped.empty()) << r.report.dropped[0].message;
    ASSERT_EQ(r.model.elements.size(), 4u);
    const Element& api = *r.model.elements.find("shop.api");
    EXPECT_EQ(api.classifiers, (std::vector<std::string> { "Java" }));
    const Element& db = *r.model.elements.find("shop.db");
    EXPECT_EQ(db.kind, "database"); // a cylinder is a database
    EXPECT_FALSE(db.shape);
    EXPECT_FALSE(db.style);
    const Style* db_look = own_rule(r.model, "shop.db"); // the look is a style block
    ASSERT_TRUE(db_look);
    EXPECT_EQ(*db_look->find("fill"), "#ff0000");
    EXPECT_EQ(r.model.relationships.size(), 2u);
    const View& containers = *r.model.views.find("Containers");
    EXPECT_EQ(containers.layout.direction, Direction::Right);
    EXPECT_EQ(containers.layout.spacing, std::optional<double>(50));
    const View& flow = *r.model.views.find("Flow");
    EXPECT_EQ(flow.layout.algorithm, "layered"); // drawn as C4 draws it, on the boxes
    ASSERT_TRUE(flow.scenario);
    const auto& flow_steps = r.model.scenarios.find(*flow.scenario)->steps;
    ASSERT_EQ(flow_steps.size(), 2u);
    EXPECT_TRUE(std::holds_alternative<SequenceFrame>(flow_steps[1]));
}

TEST(Structurizr, APipeIsAQueueAndADeploymentNodeIsANode)
{
    const char* dsl = R"(workspace {
  model {
    shop = softwareSystem "Shop" {
      bus = container "Events" "" "Kafka" "Queue"
      db = container "Orders" "" "" "Database"
    }
    prod = deploymentEnvironment "Prod" {
      dn = deploymentNode "DB server" "" "" "Database" {
        containerInstance db
      }
    }
  }
  views {
    styles {
      element "Queue" {
        shape pipe
      }
      element "Database" {
        shape cylinder
      }
    }
  }
})";
    ImportResult r = import_structurizr(dsl, { });
    const Element* bus = r.model.elements.find("shop.bus");
    ASSERT_TRUE(bus);
    EXPECT_EQ(bus->kind, "queue");
    EXPECT_FALSE(bus->shape);
    const Element* dn = r.model.elements.find("prod.dn");
    ASSERT_TRUE(dn);
    EXPECT_EQ(dn->kind, "c4:node"); // it hosts the database: not one itself
    EXPECT_FALSE(dn->shape);
    ASSERT_TRUE(own_rule(r.model, "prod.dn"));
    EXPECT_EQ(*own_rule(r.model, "prod.dn")->find("shape"), "cylinder");
    // The instance is drawn as the database it is an instance of, with no look of its own.
    const Element* instance = r.model.elements.find("prod.dn.db");
    ASSERT_TRUE(instance);
    EXPECT_EQ(instance->kind, "c4:instance");
    EXPECT_FALSE(own_rule(r.model, "prod.dn.db"));
}

TEST(Structurizr, AStyledLineIsNamedSoThatItsBlockCanNameIt)
{
    const char* dsl = R"(workspace {
  model {
    a = softwareSystem "A"
    b = softwareSystem "B"
    a -> b "Calls" "" "Async"
    a -> b "Reads"
  }
  views {
    styles {
      relationship "Async" {
        dashed true
      }
    }
  }
})";
    ImportResult r = import_structurizr(dsl, { });
    const Relationship* async = r.model.relationships.find("a_b");
    ASSERT_TRUE(async) << dsl::print(r.model);
    EXPECT_FALSE(async->style);
    ASSERT_TRUE(own_rule(r.model, "a_b"));
    EXPECT_EQ(*own_rule(r.model, "a_b")->find("dashed"), "1");
    // The plain line keeps its derived id and has no block.
    EXPECT_EQ(r.model.styles.size(), 1u);
    // The text it writes reads back without errors to the same model.
    auto back = dsl::parse(dsl::print(r.model));
    for (const auto& d : back.diagnostics) {
        EXPECT_NE(d.severity, dsl::Severity::Error) << d.message;
    }
    EXPECT_EQ(dsl::print(back.model), dsl::print(r.model));
}

TEST(Structurizr, ImportsWorkspaceJsonWithPositions)
{
    const char* json
        = R"({"name":"W","model":{"people":[{"id":"1","name":"User","tags":"Element,Person",
    "relationships":[{"id":"3","sourceId":"1","destinationId":"2","description":"Uses"}]}],
    "softwareSystems":[{"id":"2","name":"System","tags":"Element,Software System"}]},
    "views":{"systemLandscapeViews":[{"key":"Landscape","elements":[{"id":"1","x":10,"y":20},{"id":"2","x":500,"y":20}],
    "relationships":[{"id":"3","vertices":[{"x":300,"y":100}]}]}]}})";
    ImportResult r = import_structurizr(json);
    ASSERT_EQ(r.model.elements.size(), 2u);
    const View& v = *r.model.views.find("Landscape");
    EXPECT_EQ(v.layout.algorithm, "fixed");
    ASSERT_EQ(v.hints.size(), 3u);
    EXPECT_EQ(std::get<PinAtHint>(v.hints[0]).width, std::optional<double>(400));
    EXPECT_EQ(std::get<RouteHint>(v.hints[2]).points, (std::vector<Point> { { 300, 100 } }));
}

} // namespace structurizr_test
