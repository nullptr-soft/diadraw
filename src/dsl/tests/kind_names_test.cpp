// A kind's name is not an id, so a selector word means one thing: a kind's name picks that kind
// and every kind built on it, in `include`, `exclude` and `style`, and any other name picks the
// one element, line or scenario that has it (docs/decisions/a-kinds-name-is-not-an-id.md).

#include <gtest/gtest.h>

#include <algorithm>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/io/bpmn.hpp"
#include "diadraw/io/builder.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace kind_names_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    using test::errors;
    using test::messages;
    using test::warnings;

    std::vector<std::string> shown(
        const Model& model, std::string_view view, const KindBaseResolver& library = { })
    {
        auto resolved = resolve_view(model, view, library);
        EXPECT_TRUE(resolved.ok()) << (resolved.ok() ? "" : resolved.error().message);
        std::vector<std::string> out;
        if (resolved.ok()) {
            for (const auto& e : resolved->elements) {
                out.push_back(e.id);
            }
        }
        return out;
    }

    using Ids = std::vector<std::string>;

} // namespace

TEST(KindNames, AnElementNamedAfterABuiltInKindIsAnErrorAtEveryLevel)
{
    auto r = parse("model {\n  queue = container \"Q\"\n  shop = system {\n    database = "
                   "container \"D\"\n  }\n}\n");
    EXPECT_EQ(errors(r),
        (Ids { "\"queue\" is a built-in kind, so it cannot name an element: give the element "
               "another name",
            "\"database\" is a built-in kind, so it cannot name an element: give the element "
            "another "
            "name" }));
    ASSERT_EQ(r.diagnostics.size(), 2u);
    EXPECT_EQ(r.diagnostics[1].span.from, r.source_map.elements.at("shop.database").name.from);
}

TEST(KindNames, EveryKindOfKindIsCovered)
{
    // A declared kind, declared after the element; a library's alias; the word for every line; the
    // built-in relationship kind; a kind an element is written with, even an unknown one.
    auto r = parse(R"(import "uml" as uml
model {
  store = container
  uml = system
  relationship = system
  async = system
  widget = system
  w = widget
}
kind store = container { }
)");
    EXPECT_EQ(errors(r),
        (Ids { "\"store\" is a kind this file declares, so it cannot name an element: give the "
               "element "
               "another name",
            "\"uml\" is the alias of a library this file uses, so it cannot name an element: give "
            "the "
            "element another name",
            "\"relationship\" is the word for every relationship, so it cannot name an element: "
            "give "
            "the element another name",
            "\"async\" is the built-in relationship kind, written ->>, so it cannot name an "
            "element: "
            "give the element another name",
            "\"widget\" is a kind in this file, so it cannot name an element: give the element "
            "another "
            "name" }))
        << testing::PrintToString(errors(r));
}

TEST(KindNames, ALineOrAScenarioNamedAfterAKindIsAnError)
{
    auto r = parse("model {\n  a = process\n  b = process\n  async = a -> b\n  start = scenario "
                   "\"S\" { a -> b }\n}\n");
    EXPECT_EQ(errors(r),
        (Ids { "\"async\" is the built-in relationship kind, written ->>, so it cannot name a "
               "line: name "
               "the line otherwise",
            "\"start\" is a built-in kind, so it cannot name a scenario: give the scenario another "
            "name" }))
        << testing::PrintToString(errors(r));
}

TEST(KindNames, AStyleBlockForAKindAndOneForAnElementBothStandWithoutAWarning)
{
    auto r = parse("style container { fill \"#f00\" }\nstyle web { fill \"#0f0\" }\nmodel {\n  web "
                   "= container\n}\n");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(warnings(r));
}

TEST(KindNames, AKindPicksTheKindsBuiltOnItInIncludeAndExclude)
{
    auto r = parse(R"(kind store = container { }
kind cache = store { }
model {
  web = container
  db = store
  hot = cache
  user = person
}
view boxes { include container }
view stores { include store }
view no_stores {
  include *
  exclude store
}
)");
    ASSERT_TRUE(errors(r).empty()) << testing::PrintToString(errors(r));
    EXPECT_EQ(shown(r.model, "boxes"), (Ids { "web", "db", "hot" }));
    EXPECT_EQ(shown(r.model, "stores"), (Ids { "db", "hot" }));
    EXPECT_EQ(shown(r.model, "no_stores"), (Ids { "web", "user" }));
}

TEST(KindNames, ALibraryKindIsBuiltOnTheKindItNames)
{
    auto r = parse(R"(import "bpmn" as bpmn
model {
  a = bpmn:task "A"
  b = bpmn:usertask "B"
  c = bpmn:start "C"
}
view tasks { include bpmn:task }
)");
    const KindBaseResolver bases = library::builtin_kind_bases(r.model.libraries);
    EXPECT_EQ(kind_lineage(r.model.kinds, "bpmn:usertask", bases),
        (Ids { "bpmn:usertask", "bpmn:task" }));
    EXPECT_EQ(
        kind_lineage(r.model.kinds, "bpmn:start", bases), (Ids { "bpmn:start", "bpmn:event" }));
    EXPECT_EQ(shown(r.model, "tasks", bases), (Ids { "a", "b" }));
    // Without the libraries only the kind as written is known.
    EXPECT_EQ(shown(r.model, "tasks"), (Ids { "a" }));
}

TEST(KindNames, AStyleBlockForAKindReachesTheKindsBuiltOnItAndTheNearerKindWins)
{
    auto r = parse(R"(kind store = container { }
style store { fill "#00f" }
style container { fill "#f00" stroke "#111" }
model {
  web = container
  db = store
}
)");
    ASSERT_TRUE(r.diagnostics.empty()) << testing::PrintToString(warnings(r));
    const RuleIndex rules(r.model.styles, r.model.kinds);
    Style web = rule_style(rules, *r.model.elements.find("web"), { });
    Style db = rule_style(rules, *r.model.elements.find("db"), { });
    EXPECT_EQ(*web.find("fill"), "#f00");
    // The store's own block wins over the later block for the kind it is built on.
    EXPECT_EQ(*db.find("fill"), "#00f");
    EXPECT_EQ(*db.find("stroke"), "#111");
    // The same without the index.
    const auto lineage = kind_lineage(r.model.kinds, "store");
    EXPECT_EQ(
        *rule_style(r.model.styles, *r.model.elements.find("db"), lineage).find("fill"), "#00f");
}

TEST(KindNames, AStyleBlockForARelationshipKindReachesTheKindsBuiltOnIt)
{
    auto r = parse(R"(kind ping = async { stroke "#7c3aed" }
style relationship async { strokeWidth 3 }
model {
  a = process
  b = process
  a -[ping]-> b
  a ->> b
}
)");
    ASSERT_TRUE(errors(r).empty()) << testing::PrintToString(errors(r));
    EXPECT_EQ(kind_lineage(r.model.kinds, "ping"), (Ids { "ping", "async" }));
    const RuleIndex rules(r.model.styles, r.model.kinds);
    for (const auto& line : r.model.relationships) {
        Style s = rule_style(rules, line, Style { });
        ASSERT_TRUE(s.find("strokeWidth")) << line.id;
        EXPECT_EQ(*s.find("strokeWidth"), "3");
    }
}

TEST(KindNames, AKindLineageEndsAtACycle)
{
    auto r = parse("kind a = b { }\nkind b = a { }\n");
    EXPECT_EQ(kind_lineage(r.model.kinds, "a"), (Ids { "a", "b" }));
    EXPECT_EQ(kind_lineage(r.model.kinds, "relationship"), Ids { });
}

TEST(KindNames, TheEditorRefusesAKindsNameForAnElementOrALine)
{
    std::string source = "model {\n  a = process\n  b = process\n  pay = a -> b\n}\n";
    auto parsed = parse(source);
    auto renamed = editor::IdRename(parsed).change_element_id("a", "database");
    ASSERT_FALSE(renamed.ok());
    EXPECT_NE(renamed.error().message.find("is a kind's name"), std::string::npos)
        << renamed.error().message;
    Relationship pay = *parsed.model.relationships.find("pay");
    auto named = editor::update_relationship_operation(parsed.model, pay, std::string("async"));
    ASSERT_FALSE(named.ok());
    EXPECT_NE(named.error().message.find("is a kind's name"), std::string::npos)
        << named.error().message;
}

TEST(KindNames, AnImporterGivesAnElementNamedAfterAKindAnotherId)
{
    io::ModelBuilder b;
    io::ElementInit queue;
    queue.kind = "queue";
    queue.name = "Orders";
    EXPECT_EQ(b.add_element("queue", queue), "queue1");
    io::ElementInit other;
    other.kind = "container";
    EXPECT_EQ(b.add_element("database", other), "database1");
    EXPECT_EQ(b.add_element("api", other), "api");
}

TEST(KindNames, TheBuiltInKindsAreTheRenderersKinds)
{
    std::vector<std::string> listed(std::begin(kBuiltinKinds), std::end(kBuiltinKinds));
    EXPECT_EQ(listed, builtin_kinds());
}

TEST(KindNames, AShapeBlockForAKindReachesTheKindsBuiltOnItInAView)
{
    auto r = parse("kind store = container { }\nstyle container { shape cylinder }\nmodel {\n  db "
                   "= store\n}\n");
    ASSERT_TRUE(r.diagnostics.empty()) << testing::PrintToString(test::summary(r));
    auto view = test::ok(resolve_view(with_default_view(r.model), "default"));
    ASSERT_EQ(view.elements.size(), 1u);
    EXPECT_EQ(view.elements[0].shape, "cylinder");
}

TEST(KindNames, TheDrawioExportStylesTheKindsBuiltOnAKind)
{
    auto r = parse(R"(kind store = container { }
style container { fill "#ff0000" stroke "#111111" }
style store { fill "#0000ff" }
model {
  db = store
  web = container
}
view v {
  include *
  layout fixed
  pin db at 0, 0 size 100, 60
  pin web at 200, 0 size 100, 60
}
)");
    ASSERT_TRUE(errors(r).empty()) << testing::PrintToString(test::summary(r));
    auto view = test::ok(resolve_view(r.model, "v"));
    auto geometry = test::ok(layout(view, create_measure()));
    const std::string drawio
        = io::export_drawio(r.model, { io::DrawioPage { "v", geometry.nodes, geometry.edges } });
    // The store takes the container's stroke and its own fill, which wins as the nearer kind's.
    auto cell = [&](const std::string& id) {
        auto at = drawio.find("value=\"" + id + "\"");
        return at == std::string::npos ? std::string()
                                       : drawio.substr(at, drawio.find('>', at) - at);
    };
    EXPECT_TRUE(test::contains(cell("db"), "fillColor=#0000ff")) << drawio;
    EXPECT_TRUE(test::contains(cell("db"), "strokeColor=#111111")) << drawio;
    EXPECT_TRUE(test::contains(cell("web"), "fillColor=#ff0000")) << drawio;
}

TEST(KindNames, TheBpmnExportReadsTheKindALibraryKindIsBuiltOn)
{
    auto r = parse(R"(import "bpmn" as bpmn
model {
  shop = bpmn:pool "Shop" {
    check = bpmn:servicetask "Check"
  }
}
view v {
  layout fixed
  pin shop at 0, 0 size 600, 200
  pin shop.check at 100, 50 size 110, 60
}
)");
    ASSERT_TRUE(errors(r).empty()) << testing::PrintToString(test::summary(r));
    const std::string out = io::export_bpmn(r.model, io::fixed_pages(r.model));
    EXPECT_TRUE(test::contains(out, "<bpmn:serviceTask id=\"shop_check\"")) << out;
}

TEST(KindNames, TheBpmnExportReadsTheKindADeclaredKindIsBuiltOn)
{
    auto r = parse(R"(import "bpmn" as bpmn
kind review = bpmn:usertask { }
style bpmn:task { shape hexagon }
model {
  shop = bpmn:pool "Shop" {
    check = review "Check"
  }
}
view v {
  layout fixed
  pin shop at 0, 0 size 600, 200
  pin shop.check at 100, 50 size 110, 60
}
)");
    ASSERT_TRUE(errors(r).empty()) << testing::PrintToString(test::summary(r));
    const std::string out = io::export_bpmn(r.model, io::fixed_pages(r.model));
    // The kind says the BPMN type, whatever a style block draws it as: a review is a user task.
    EXPECT_TRUE(test::contains(out, "<bpmn:userTask id=\"shop_check\"")) << out;
}

TEST(KindNames, ARoutingBlockForARelationshipKindRoutesTheKindsBuiltOnIt)
{
    auto r = parse(R"(kind ping = async { }
style relationship async { edgeStyle orthogonalEdgeStyle }
model {
  a = process
  b = process
  a -[ping]-> b
}
)");
    ASSERT_TRUE(errors(r).empty()) << testing::PrintToString(test::summary(r));
    auto view = test::ok(resolve_view(with_default_view(r.model), "default"));
    LayoutGraph graph = to_layout_graph(view, create_measure());
    ASSERT_EQ(graph.edges.size(), 1u);
    EXPECT_EQ(graph.edges[0].routing, EdgeRouting::Orthogonal);
}

TEST(KindNames, TheEditorRefusesARenameOntoALinesName)
{
    auto parsed = parse("model {\n  a = process\n  b = process\n  pay = a -> b\n}\n");
    auto renamed = editor::IdRename(parsed).change_element_id("a", "pay");
    ASSERT_FALSE(renamed.ok());
    EXPECT_NE(renamed.error().message.find("already names a line"), std::string::npos)
        << renamed.error().message;
}

TEST(KindNames, TheEditorRefusesAnElementsOrALinesNameAsAKind)
{
    const std::string source = "model {\n  shop = system {\n    web = container\n    login = "
                               "scenario \"Log in\" { }\n  }\n  b = process\n  c = "
                               "process\n  pay = b -> c\n}\n";
    auto parsed = parse(source);
    EXPECT_EQ(editor::kind_name_problem(parsed.model, "web"),
        std::optional<std::string>("\"web\" is an element's name, and a kind's name is not an id"));
    EXPECT_TRUE(editor::kind_name_problem(parsed.model, "pay"));
    EXPECT_TRUE(editor::kind_name_problem(parsed.model, "login"));
    EXPECT_FALSE(editor::kind_name_problem(parsed.model, "container"));
    Element b = *parsed.model.elements.find("b");
    b.kind = "web";
    auto problems = editor::element_problems(source, parsed, b, "b");
    ASSERT_EQ(problems.size(), 1u);
    EXPECT_EQ(problems[0].field, "kind");
    editor::Session session(source);
    EXPECT_FALSE(session.update_element(b).ok());
    Relationship pay = *parsed.model.relationships.find("pay");
    pay.kind = "web";
    EXPECT_FALSE(editor::update_relationship_operation(parsed.model, pay, std::string("pay")).ok());
}

TEST(KindNames, AnImportedScenarioNamedAfterAKindTakesAnotherId)
{
    io::ModelBuilder b;
    io::ElementInit a;
    a.kind = "person";
    b.add_element("a", a);
    io::ViewInit view;
    view.sequence = std::vector<SequenceItem> { };
    b.add_view("process", view);
    auto result = b.result();
    EXPECT_TRUE(result.model.scenarios.contains("process1"));
    EXPECT_FALSE(result.model.scenarios.contains("process"));
}

} // namespace kind_names_test
