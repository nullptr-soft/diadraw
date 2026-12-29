// The Structurizr importers: the DSL, with its views, styles and includes, and workspace JSON.

#include <gtest/gtest.h>

#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <vector>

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

namespace {

    using Files = std::map<std::string, std::string>;

    /// Imports `files["w.dsl"]`, whose includes read the other files.
    ImportResult import_files(const Files& files)
    {
        StructurizrOptions options;
        options.file_name = "w.dsl";
        options.resolve
            = [&files](const std::string& path,
                  const std::optional<std::string>&) -> std::optional<std::vector<IncludedFile>> {
            const auto it = files.find(path);
            if (it == files.end()) {
                return std::nullopt;
            }
            return std::vector<IncludedFile> { { it->first, it->second } };
        };
        return import_structurizr(files.at("w.dsl"), options);
    }

    std::vector<std::string> messages(const ImportResult& r)
    {
        std::vector<std::string> out;
        for (const auto& d : r.report.dropped) {
            out.push_back(d.message);
        }
        return out;
    }

    using Messages = std::vector<std::string>;

} // namespace

TEST(Structurizr, AFileThatIncludesItselfIsReadOnce)
{
    const ImportResult self = import_files({ { "w.dsl",
        "workspace {\n model {\n  a = person \"A\"\n  !include w.dsl\n  b = person \"B\"\n "
        "}\n}" } });
    EXPECT_EQ(messages(self), (Messages { "Include left out, it includes itself: w.dsl" }));
    EXPECT_EQ(self.model.elements.size(), 2U);

    const ImportResult pair
        = import_files({ { "w.dsl", "workspace {\n model {\n  !include a.dsl\n }\n}" },
            { "a.dsl", "a = person \"A\"\n!include b.dsl" },
            { "b.dsl", "b = person \"B\"\n!include a.dsl" } });
    EXPECT_EQ(messages(pair), (Messages { "Include left out, it includes itself: a.dsl" }));
    EXPECT_EQ(pair.model.elements.size(), 2U);

    const ImportResult extends = import_files({ { "w.dsl", "workspace extends w.dsl {\n}" } });
    EXPECT_EQ(messages(extends), (Messages { "Include left out, it includes itself: w.dsl" }));
}

TEST(Structurizr, AFileMayBeIncludedAgainOnceItIsRead)
{
    const ImportResult r = import_files(
        { { "w.dsl",
              "workspace {\n model {\n  a = softwareSystem \"A\" {\n   !include p.dsl\n  }\n"
              "  b = softwareSystem \"B\" {\n   !include p.dsl\n  }\n }\n}" },
            { "p.dsl", "container \"Part\"" } });
    EXPECT_EQ(messages(r), Messages { });
    EXPECT_EQ(r.model.elements.size(), 4U);
}

TEST(Structurizr, IncludesHaveADepthACountAndASize)
{
    Files chain { { "w.dsl", "workspace {\n model {\n  !include 1\n }\n}" } };
    for (std::size_t i = 1; i <= kMaxIncludeDepth; ++i) {
        chain[std::to_string(i)]
            = "p" + std::to_string(i) + " = person \"P\"\n!include " + std::to_string(i + 1);
    }
    EXPECT_EQ(messages(import_files(chain)),
        (Messages { "Include left out, nested more than 50 deep: 50" }));

    // Each file includes the next one twice: the last would be read 2^40 times.
    Files twice { { "w.dsl", "workspace {\n model {\n  !include 1\n }\n}" } };
    for (int i = 1; i <= 40; ++i) {
        const std::string next = "!include " + std::to_string(i + 1) + "\n";
        twice[std::to_string(i)] = next + next;
    }
    twice["41"] = "// the last\n";
    const Messages spent { "Includes left out: an import reads at most 10000 files and 16 MB" };
    EXPECT_EQ(messages(import_files(twice)), spent);

    const ImportResult large = import_files({ { "w.dsl",
                                                  "workspace {\n model {\n  !include big\n"
                                                  "  !include small\n  a = person \"A\"\n }\n}" },
        { "big", std::string(kMaxIncludedBytes + 1, ' ') }, { "small", "b = person \"B\"" } });
    EXPECT_EQ(messages(large), spent);
    EXPECT_EQ(large.model.elements.size(), 1U);
}

// What a crafted file repeats without end stops at a limit.
const Messages kRepeated { "!elements blocks repeat too much; the rest is left out" };

TEST(Structurizr, NestedElementsBlocksComeToAnEnd)
{
    // Every level runs what is in it once per element: 10^12 times in the innermost.
    std::string nested = "workspace {\n model {\n";
    for (int i = 0; i < 10; ++i) {
        nested += "p" + std::to_string(i) + " = person \"P\"\n";
    }
    for (int i = 0; i < 12; ++i) {
        nested += "!elements \"element.type==Person\" {\n";
    }
    nested += "tag \"T\"\n";
    for (int i = 0; i < 12; ++i) {
        nested += "}\n";
    }
    EXPECT_EQ(messages(import_files({ { "w.dsl", nested + "}\n}" } })), kRepeated);
}

namespace {

    std::string persons(int count)
    {
        std::string out = "workspace {\n model {\n";
        for (int i = 0; i < count; ++i) {
            out += "p" + std::to_string(i) + " = person \"P\"\n";
        }
        return out;
    }

    std::string selecting(const std::string& selector, const std::string& body)
    {
        return "!elements \"" + selector + "\" {\n" + body + "}\n";
    }

    std::string repeated(const std::string& text, int times)
    {
        std::string out;
        for (int i = 0; i < times; ++i) {
            out += text;
        }
        return out;
    }

    const std::string kPerson = "element.type==Person";
    const Messages kLooks { "Selectors look at too many elements; the rest is left out" };

} // namespace

TEST(Structurizr, RepeatedElementsBlocksCountTheTextTheyRepeat)
{
    const std::string line = "description \"" + std::string(50'000, 'x') + "\"\n";
    EXPECT_EQ(
        messages(import_files({ { "w.dsl", persons(400) + selecting(kPerson, line) + "}\n}" } })),
        kRepeated);
}

TEST(Structurizr, SelectorsCountWhatTheyLookAt)
{
    // Many tags to look through, in blocks one after another, and nothing after the limit.
    std::string tags = "workspace {\n model {\na = person \"A\" \"\" \"";
    for (int i = 0; i < 30'000; ++i) {
        tags += "t" + std::to_string(i) + ",";
    }
    tags += "\"\n";
    EXPECT_EQ(messages(import_files({ { "w.dsl",
                  tags + repeated(selecting("element.tag==t29999", ""), 20'000) + "}\n}" } })),
        kLooks);
}

TEST(Structurizr, ASelectorPastAFailedConditionImportsInLinearTime)
{
    // The first condition fails for every person, so how many follow must not matter.
    const auto seconds = [](int conditions) {
        const std::string many = "element.type==Container" + repeated(" && " + kPerson, conditions);
        const std::string source = persons(4'000) + repeated(selecting(many, ""), 2) + "}\n}";
        const auto start = std::chrono::steady_clock::now();
        (void)import_files({ { "w.dsl", source } });
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    };
    EXPECT_LT(seconds(8'000), 4 * seconds(1'000) + 0.5);
}

TEST(Structurizr, ALargeWorkspaceStaysWithinTheLimits)
{
    // Each of the 200 systems looks at all 4,200 elements for its own.
    std::string source = "workspace {\n model {\n";
    for (int i = 0; i < 200; ++i) {
        source += "s" + std::to_string(i) + " = softwareSystem \"S\" {\n"
            + repeated("container \"C\"\n", 20) + "}\n";
    }
    source += selecting("element.type==SoftwareSystem",
        selecting("element.parent==this && element.type==Container", "tag \"In\"\n"));
    EXPECT_EQ(messages(import_files({ { "w.dsl", source + "}\n}" } })), Messages { });
}

TEST(Structurizr, ConstantsThatDoubleComeToAnEnd)
{
    std::string doubling = "!const A0 \"xxxxxxxx\"\n";
    for (int i = 1; i <= 60; ++i) {
        const std::string last = "${A" + std::to_string(i - 1) + "}";
        doubling += "!const A" + std::to_string(i) + " \"" + last + last + "\"\n";
    }
    // The includes have a budget of their own.
    const ImportResult doubled
        = import_files({ { "w.dsl", doubling + "workspace {\n model {\n  !include small\n }\n}" },
            { "small", "a = person \"A\"" } });
    EXPECT_EQ(messages(doubled),
        (Messages { "Constants left as written: together they make too much text" }));
    EXPECT_EQ(doubled.model.elements.size(), 1U);
}

TEST(Structurizr, AColourNameIsWrittenInLowerCase)
{
    const char* dsl = R"(workspace {
  model {
    db = softwareSystem "DB" "" "Database"
  }
  views {
    styles {
      element "Database" {
        background Orange
        color White
      }
    }
  }
})";
    ImportResult r = import_structurizr(dsl, { });
    const Style* look = own_rule(r.model, "db");
    ASSERT_TRUE(look);
    EXPECT_EQ(*look->find("fill"), "orange");
    EXPECT_EQ(*look->find("fontColor"), "white");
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
