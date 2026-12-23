// Dynamic diagrams from Structurizr and C4-PlantUML come in as a scenario drawn on the boxes:
// a view with `layout layered`, whose lines are the numbered steps.

#include <gtest/gtest.h>

#include <variant>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/plantuml.hpp"
#include "diadraw/io/structurizr.hpp"
#include "diadraw/model/views.hpp"
#include "helpers.hpp"

namespace dynamic_views_import_test {

using namespace dd;
using namespace dd::io;

namespace {

    using Ids = std::vector<std::string>;

    Ids labels(const ResolvedView& r)
    {
        Ids out;
        for (const auto& line : r.relationships) {
            out.push_back(line.label.value_or(""));
        }
        return out;
    }

    const View* scenario_view(const Model& m)
    {
        for (const auto& v : m.views) {
            if (v.scenario) {
                return &v;
            }
        }
        return nullptr;
    }

} // namespace

TEST(DynamicViewsImport, AStructurizrDynamicViewIsDrawnOnTheBoxes)
{
    const char* dsl = R"(workspace {
  model {
    user = person "User"
    shop = softwareSystem "Shop" {
      api = container "API"
      db = container "DB"
    }
    user -> api "Uses"
    api -> db "Reads"
  }
  views {
    dynamic shop "Flow" {
      user -> api "Request" "HTTPS"
      api -> db "Query"
    }
  }
})";
    ImportResult r = import_structurizr(dsl);
    const View* flow = scenario_view(r.model);
    ASSERT_TRUE(flow);
    EXPECT_EQ(flow->layout.algorithm, "layered");
    // Always numbered on the boxes: no `autonumber`, which would be warned about.
    EXPECT_FALSE(flow->autonumber.value_or(false));
    ResolvedView v = test::ok(resolve_view(r.model, flow->id));
    EXPECT_EQ(labels(v), (Ids { "1. Request [HTTPS]", "2. Query" }));
    // The printed text reads back as the same drawing, without a diagnostic.
    auto again = dsl::parse(dsl::print(r.model));
    EXPECT_TRUE(again.diagnostics.empty()) << testing::PrintToString(test::summary(again));
    EXPECT_EQ(again.model.views.find(flow->id)->layout.algorithm, "layered");
}

TEST(DynamicViewsImport, AC4PlantUmlDynamicDiagramsRelationshipsAreItsSteps)
{
    const char* puml = R"(@startuml
!include <C4/C4_Dynamic>
Container(spa, "SPA", "Angular")
Container_Boundary(b, "API") {
  Component(signin, "Sign In", "Spring MVC")
  Component(security, "Security", "Spring Bean")
}
ContainerDb(db, "Database", "SQL")
Rel_R(spa, signin, "Submits credentials to", "JSON/HTTPS")
Rel(signin, security, "Calls isAuthenticated() on")
Rel_R(security, db, "select * from users", "JDBC")
@enduml
)";
    ImportResult r = import_plantuml(puml);
    // The steps are the scenario's, not lines of the model.
    EXPECT_TRUE(r.model.relationships.empty());
    const View* view = scenario_view(r.model);
    ASSERT_TRUE(view);
    EXPECT_EQ(view->layout.algorithm, "layered");
    ResolvedView v = test::ok(resolve_view(r.model, view->id));
    EXPECT_EQ(labels(v),
        (Ids { "1. Submits credentials to [JSON/HTTPS]", "2. Calls isAuthenticated() on",
            "3. select * from users [JDBC]" }));
    auto again = dsl::parse(dsl::print(r.model));
    EXPECT_TRUE(again.diagnostics.empty()) << testing::PrintToString(test::summary(again));
    EXPECT_EQ(again.model.views.find(view->id)->layout.algorithm, "layered");
    EXPECT_TRUE(r.report.dropped.empty());
}

TEST(DynamicViewsImport, AC4PlantUmlStepIndexOtherThanItsPlaceIsReported)
{
    const char* puml = R"(@startuml
!include <C4/C4_Dynamic>
Container(spa, "SPA")
ContainerDb(db, "Database")
RelIndex("5", spa, db, "select", "JDBC")
Rel(db, spa, "rows", $index="2")
@enduml
)";
    ImportResult r = import_plantuml(puml);
    ASSERT_EQ(r.report.dropped.size(), 1u);
    EXPECT_NE(r.report.dropped[0].message.find("numbered 1 by its place, not 5"), std::string::npos)
        << r.report.dropped[0].message;
}

TEST(DynamicViewsImport, C4PlantUmlsIndexMacroIsTheNextNumberAndRenumberingIsReported)
{
    const char* puml = R"(@startuml
!include <C4/C4_Dynamic>
Container(spa, "SPA")
ContainerDb(db, "Database")
RelIndex(Index(), spa, db, "select", "JDBC")
Rel(db, spa, "rows", $index=Index())
setIndex(9)
Rel(spa, db, "again")
@enduml
)";
    ImportResult r = import_plantuml(puml);
    ASSERT_EQ(r.report.dropped.size(), 1u);
    EXPECT_NE(r.report.dropped[0].message.find("setIndex"), std::string::npos)
        << r.report.dropped[0].message;
    EXPECT_EQ(r.report.dropped[0].line, std::optional<int>(7));
}

TEST(DynamicViewsImport, AStructurizrDynamicViewsBendsAreReported)
{
    const char* json
        = R"({"name":"W","model":{"people":[{"id":"1","name":"User","tags":"Element,Person",
    "relationships":[{"id":"3","sourceId":"1","destinationId":"2","description":"Uses"}]}],
    "softwareSystems":[{"id":"2","name":"System","tags":"Element,Software System"}]},
    "views":{"dynamicViews":[{"key":"Flow","elements":[{"id":"1","x":10,"y":20},{"id":"2","x":500,"y":20}],
    "relationships":[{"id":"3","order":"1","description":"Asks","vertices":[{"x":300,"y":100}]}]}]}})";
    ImportResult r = import_structurizr(json);
    const View* flow = scenario_view(r.model);
    ASSERT_TRUE(flow);
    EXPECT_EQ(flow->layout.algorithm, "fixed");
    for (const auto& h : flow->hints) {
        EXPECT_FALSE(std::holds_alternative<RouteHint>(h));
    }
    bool reported = false;
    for (const auto& d : r.report.dropped) {
        reported = reported || d.message.find("bends were not kept") != std::string::npos;
    }
    EXPECT_TRUE(reported);
}

TEST(DynamicViewsImport, AnotherC4PlantUmlDiagramKeepsItsRelationships)
{
    const char* puml = R"(@startuml
!include <C4/C4_Container>
Container(spa, "SPA")
Container(api, "API")
Rel(spa, api, "Calls")
@enduml
)";
    ImportResult r = import_plantuml(puml);
    EXPECT_EQ(r.model.relationships.size(), 1u);
    EXPECT_FALSE(scenario_view(r.model));
}

} // namespace dynamic_views_import_test
