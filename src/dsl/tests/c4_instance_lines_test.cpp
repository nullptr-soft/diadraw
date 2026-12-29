// A view draws a line between two c4 instances in one environment wherever the model has one
// between what they are instances of; a written line wins.

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/model/views.hpp"
#include "helpers.hpp"

namespace c4_instance_lines_test {

using namespace dd;

namespace {

    ResolvedView resolved(const std::string& source, const std::string& view = "v")
    {
        auto r = dsl::parse(source);
        EXPECT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
        return test::ok(
            resolve_view(r.model, view, library::builtin_kind_bases(r.model.libraries)));
    }

    /// The view's lines as `source->target label`, in order.
    std::vector<std::string> lines_of(const ResolvedView& view)
    {
        std::vector<std::string> out;
        for (const auto& r : view.relationships) {
            out.push_back(
                r.source.element + "->" + r.target.element + (r.label ? " " + *r.label : ""));
        }
        return out;
    }

    const Relationship* line(
        const ResolvedView& view, const std::string& source, const std::string& target)
    {
        auto it = std::ranges::find_if(view.relationships, [&](const Relationship& r) {
            return r.source.element == source && r.target.element == target;
        });
        return it == view.relationships.end() ? nullptr : &*it;
    }

    constexpr const char* kModel = R"(import "c4"

model {
  bank = system "Internet banking" {
    web = container "Web app" {
      pages = component "Pages"
    }
    api = container "API" {
      accounts = component "Accounts"
    }
    db = database "Database"
  }
  bank.web -> bank.api "Calls" classifier "JSON/HTTPS"
  bank.api -> bank.db "Reads from" classifier "JDBC"
  bank.web.pages -> bank.api.accounts "Lists accounts"
  live = c4:environment "Live" {
    web1 = c4:node "web01" {
      web = c4:instance of bank.web
    }
    web2 = c4:node "web02" {
      web = c4:instance of bank.web
    }
    app = c4:node "app01" {
      api = c4:instance of bank.api
    }
    data = c4:node "db01" {
      db = c4:instance of bank.db
    }
  }
  staging = c4:environment "Staging" {
    box = c4:node "staging01" {
      api = c4:instance of bank.api
      db = c4:instance of bank.db
    }
  }
)";

    /// The live deployment: its nodes and their instances.
    constexpr const char* kLiveView = R"(view v {
  include live.web1 live.web1.web live.web2 live.web2.web live.app live.app.api live.data live.data.db
}
)";

} // namespace

TEST(C4InstanceLines, ALineBetweenWhatInstancesAreOfIsDrawnBetweenThem)
{
    auto view = resolved(std::string(kModel) + "}\n" + kLiveView);
    // Each web instance calls the API; the API reads from the database. The line between the
    // components is inside the web app and the API: their instances are joined already.
    EXPECT_EQ(lines_of(view),
        (std::vector<std::string> { "live.web1.web->live.app.api Calls",
            "live.web2.web->live.app.api Calls", "live.app.api->live.data.db Reads from" }));
    const Relationship* calls = line(view, "live.web1.web", "live.app.api");
    ASSERT_TRUE(calls);
    EXPECT_TRUE(calls->implied); // drawn, not written: the canvas cannot edit it as a line
    EXPECT_EQ(calls->classifiers, std::vector<std::string> { "JSON/HTTPS" });
    EXPECT_EQ(calls->id, "live.web1.web->live.app.api");
}

TEST(C4InstanceLines, OnlyInstancesInOneEnvironmentAreJoined)
{
    // A view of both environments joins the staging API to the staging database, and never a
    // live instance to a staging one.
    auto view = resolved(std::string(kModel) + "}\nview v {\n  include c4:node c4:instance\n}\n");
    EXPECT_TRUE(line(view, "staging.box.api", "staging.box.db"));
    EXPECT_FALSE(line(view, "live.web1.web", "staging.box.api"));
    EXPECT_FALSE(line(view, "staging.box.api", "live.data.db"));
}

TEST(C4InstanceLines, AWrittenLineWins)
{
    auto view = resolved(std::string(kModel)
        + "  live.web1.web -> live.app.api \"Calls over the VPN\"\n}\n" + kLiveView);
    ASSERT_TRUE(line(view, "live.web1.web", "live.app.api"));
    EXPECT_EQ(line(view, "live.web1.web", "live.app.api")->label, "Calls over the VPN");
    EXPECT_FALSE(line(view, "live.web1.web", "live.app.api")->implied);
    EXPECT_EQ(std::ranges::count_if(view.relationships,
                  [](const Relationship& r) {
                      return r.source.element == "live.web1.web"
                          && r.target.element == "live.app.api";
                  }),
        1);
    // The other web instance still gets its line.
    EXPECT_TRUE(line(view, "live.web2.web", "live.app.api"));
}

TEST(C4InstanceLines, ALineBetweenElementsInsideIsLiftedToTheInstances)
{
    // Only the components' line joins the web app to the API.
    auto view = resolved(R"(import "c4"

model {
  bank = system "Internet banking" {
    web = container "Web app" {
      pages = component "Pages"
    }
    api = container "API" {
      accounts = component "Accounts"
    }
  }
  bank.web.pages -> bank.api.accounts "Lists accounts"
  live = c4:environment "Live" {
    web = c4:instance of bank.web
    api = c4:instance of bank.api
  }
}

view v {
  include live.web live.api
}
)");
    EXPECT_EQ(lines_of(view), std::vector<std::string> { "live.web->live.api Lists accounts" });
}

TEST(C4InstanceLines, AViewOfTheNodesJoinsTheNodes)
{
    auto view = resolved(std::string(kModel) + "}\nview v of live {\n  include *\n}\n");
    EXPECT_EQ(lines_of(view),
        (std::vector<std::string> { "live.web1->live.app Calls", "live.web2->live.app Calls",
            "live.app->live.data Reads from" }));
}

TEST(C4InstanceLines, AnInstanceOutsideAnEnvironmentHasNone)
{
    auto view = resolved(R"(import "c4"

model {
  a = container "A"
  b = container "B"
  a -> b "Calls"
  host = c4:node "host" {
    a = c4:instance of a
    b = c4:instance of b
  }
}

view v {
  include host.a host.b
}
)");
    EXPECT_TRUE(view.relationships.empty());
}

TEST(C4InstanceLines, EveryLineBetweenWhatTheyAreOfIsDrawnBetweenTheInstances)
{
    // Two lines between the web app and the API: both are drawn between their instances, and one
    // between the nodes when only the nodes are drawn.
    const std::string model
        = std::string(kModel) + "  bank.web -> bank.api \"Sends events to\"\n}\n";
    auto view = resolved(model + kLiveView);
    std::vector<std::string> ids;
    for (const auto& r : view.relationships) {
        if (r.source.element == "live.web1.web" && r.target.element == "live.app.api") {
            ids.push_back(r.id);
        }
    }
    EXPECT_EQ(ids,
        (std::vector<std::string> {
            "live.web1.web->live.app.api", "live.web1.web->live.app.api#2" }));
    auto nodes = resolved(model + "view v of live {\n  include *\n}\n");
    EXPECT_EQ(std::ranges::count_if(nodes.relationships,
                  [](const Relationship& r) {
                      return r.source.element == "live.web1" && r.target.element == "live.app";
                  }),
        1);
}

TEST(C4InstanceLines, TheBlocksThatNameALineGiveItsCopiesTheirLook)
{
    auto view = resolved(R"(import "c4"

model {
  a = container "A"
  b = container "B"
  calls = a -> b "Calls" tag "hot"
  live = c4:environment "Live" {
    ia = c4:instance of a
    ib = c4:instance of b
  }
}

style calls {
  stroke "#ff0000"
}

style calls tag "hot" {
  strokeWidth "3"
}

view v {
  include live.ia live.ib
}
)");
    ASSERT_EQ(view.relationships.size(), 1U);
    const Relationship& copy = view.relationships.front();
    // No style of its own, which would be drawn as an import's: the view holds the blocks for its
    // name, which the cascade places where it places the blocks naming `calls`.
    EXPECT_FALSE(copy.style);
    const Style* red = nullptr;
    const Style* wide = nullptr;
    for (const auto& rule : view.styles) {
        if (rule.kind == copy.id) {
            (rule.tag ? wide : red) = &rule.style;
        }
    }
    ASSERT_TRUE(red);
    ASSERT_TRUE(wide);
    EXPECT_EQ(*red->find("stroke"), "#ff0000");
    EXPECT_EQ(*wide->find("strokeWidth"), "3");
    // It is styled as the line it is drawn from.
    Relationship calls = copy;
    calls.id = "calls";
    EXPECT_EQ(rule_style(view.styles, copy, Style { }), rule_style(view.styles, calls, Style { }));
    EXPECT_EQ(copy.tags,
        std::vector<std::string> { "hot" }); // `style relationship tag "hot"` picks it too
}

TEST(C4InstanceLines, AViewOfAScenarioDrawsNone)
{
    auto view = resolved(std::string(kModel)
        + "  call = scenario \"Call\" {\n    live.web1.web -> live.app.api \"Calls\"\n  }\n}\n"
          "view v of call {\n}\n");
    EXPECT_TRUE(view.relationships.empty());
}

TEST(C4InstanceLines, ANameTakenByAnotherLineIsNumbered)
{
    // A model read from JSON may name a line as a drawn one would be named.
    auto r = dsl::parse(std::string(kModel) + "}\n" + kLiveView);
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    Relationship taken = *r.model.relationships.find("bank.web->bank.api");
    taken.id = "live.web1.web->live.app.api";
    r.model.relationships.set(taken.id, taken);
    auto view
        = test::ok(resolve_view(r.model, "v", library::builtin_kind_bases(r.model.libraries)));
    EXPECT_TRUE(std::ranges::any_of(view.relationships, [](const Relationship& rel) {
        return rel.id == "live.web1.web->live.app.api#2" && rel.source.element == "live.web1.web";
    }));
}

TEST(C4InstanceLines, AnInstanceDrawnAsAnotherDoesNotHideTheLinesOfTheOneDrawn)
{
    // `outer` holds `inner`, and the view draws only `outer`: the line of `inner`'s element is
    // drawn at `outer`, and does not take the place of `outer`'s own lines, in either order.
    for (const char* lines : { "  a -> b \"First\"\n  inner_of -> b \"Second\"\n",
             "  inner_of -> b \"Second\"\n  a -> b \"First\"\n" }) {
        auto view = resolved(std::string(R"(import "c4"

model {
  a = container "A"
  inner_of = container "Inner"
  b = container "B"
  live = c4:environment "Live" {
    outer = c4:instance of a {
      inner = c4:instance of inner_of
    }
    ib = c4:instance of b
  }
)") + lines + "}\n\nview v {\n  include live.outer live.ib\n}\n");
        std::vector<std::string> labels;
        for (const auto& r : view.relationships) {
            if (r.source.element == "live.outer" && r.target.element == "live.ib") {
                labels.push_back(*r.label);
            }
        }
        EXPECT_EQ(labels, std::vector<std::string> { "First" }) << lines;
    }
}

TEST(C4InstanceLines, ACopyOfAnImportedLineLooksAsTheLineDoes)
{
    // A line from draw.io keeps its draw.io look, with the blocks that name it over that: its
    // copies are drawn the same.
    const std::string source = R"(import "c4"

theme drawio
model {
  a = container "A"
  b = container "B"
  calls = a -> b "Calls" tag "red line" prop "drawio.id" "7"
  live = c4:environment "Live" {
    ia = c4:instance of a
    ib = c4:instance of b
  }
}

style relationship tag "red line" {
  stroke "#ff0000"
}

view containers {
  include a b
}

view v {
  include live.ia live.ib
}
)";
    auto containers = resolved(source, "containers");
    auto deployment = resolved(source);
    ASSERT_EQ(containers.relationships.size(), 1U);
    ASSERT_EQ(deployment.relationships.size(), 1U);
    ASSERT_TRUE(containers.relationships.front().style);
    EXPECT_EQ(*containers.relationships.front().style->find("stroke"), "#ff0000");
    EXPECT_EQ(deployment.relationships.front().style, containers.relationships.front().style);
}

} // namespace c4_instance_lines_test
