// Ports of packages/dsl/src/parse.test.ts and use.test.ts.

#include "diadraw/dsl/parse.hpp"

#include <algorithm>

#include "diadraw/dsl/json.hpp"
#include "diadraw/dsl/print.hpp"
#include "helpers.hpp"

namespace parse_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    const char* const kShop = R"(model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
    db  = database "Orders DB" classifier "Postgres"
  }
  customer -> shop.web "places order"
  shop.web -> shop.db "writes"
}

view checkout of shop {
  include *
  layout layered direction right
  pin db below web    // relative to the scope
}
)";

    using Ids = std::vector<std::string>;

    std::string slice(std::string_view s, Span span)
    {
        return std::string(s.substr(span.from, span.to - span.from));
    }

    using test::summary;

    std::vector<std::string> messages(const ParseResult& r)
    {
        std::vector<std::string> out;
        for (const auto& d : r.diagnostics) {
            out.push_back(d.message);
        }
        return out;
    }

    /// print → parse → print is stable and the model survives.
    void check_round_trip(const Model& model)
    {
        std::string printed = print(model);
        auto again = parse(printed);
        EXPECT_TRUE(again.diagnostics.empty());
        EXPECT_TRUE(again.model == model);
        EXPECT_TRUE(print(again.model) == printed);
    }

} // namespace

TEST(Parse, LowersThePlanExampleIntoTheModel)
{
    auto r = parse(kShop);
    EXPECT_TRUE(r.diagnostics.empty());
    EXPECT_TRUE((r.model.elements.keys() == Ids { "customer", "shop", "shop.web", "shop.db" }));
    const Element* db = r.model.elements.find("shop.db");
    ASSERT_TRUE(db);
    EXPECT_TRUE(db->kind == "database");
    EXPECT_TRUE(db->name == "Orders DB");
    EXPECT_TRUE(db->parent == std::optional<std::string>("shop"));
    EXPECT_EQ(db->classifiers, (std::vector<std::string> { "Postgres" }));
    EXPECT_FALSE(db->shape); // the kind draws the cylinder
    EXPECT_TRUE(
        (r.model.relationships.keys() == Ids { "customer->shop.web", "shop.web->shop.db" }));
    EXPECT_TRUE(r.model.relationships.find("customer->shop.web")->label
        == std::optional<std::string>("places order"));
    const View* v = r.model.views.find("checkout");
    ASSERT_TRUE(v);
    EXPECT_TRUE(v->scope == std::optional<std::string>("shop"));
    EXPECT_TRUE((v->include == Ids { "*" }));
    EXPECT_TRUE(v->layout.direction == Direction::Right);
    EXPECT_TRUE((v->hints
        == std::vector<LayoutHint> { PinHint { "shop.db", Placement::Below, "shop.web" } }));
    const auto& web = r.source_map.elements.at("shop.web");
    EXPECT_TRUE(slice(kShop, web.name) == "web");
    EXPECT_TRUE(slice(kShop, *web.label) == "\"Web app\"");
    EXPECT_TRUE(slice(kShop, r.source_map.views.at("checkout").hints[0]) == "pin db below web");
    check_round_trip(r.model);
}

TEST(Parse, DefaultsTheNameToTheIdentifierAndResolvesRelativeReferences)
{
    auto r = parse(R"(model {
    sys = system {
      a = container
      b = container
      a -> b
    }
  })");
    EXPECT_TRUE(r.diagnostics.empty());
    EXPECT_TRUE(r.model.elements.find("sys.a")->name == "a");
    EXPECT_TRUE(r.model.relationships.contains("sys.a->sys.b"));
}

TEST(Parse, HandlesPortsGroupsArrowsTagsAndEscapes)
{
    auto r = parse(R"(model {
    api = container "API \"v2\"" tag "external" { http = port }
    group "Clients" {
      web = container
      group "Mobile" { ios = container }
    }
    web -> api.http "calls" classifier "HTTPS"
    ios ->> api
    web <-> ios
    web -> api
    web -> api
  })");
    EXPECT_TRUE(summary(r).empty());
    const Element* api = r.model.elements.find("api");
    EXPECT_TRUE(api->name == "API \"v2\"");
    EXPECT_TRUE((api->tags == Ids { "external" }));
    const Element* http = r.model.elements.find("api.http");
    ASSERT_TRUE(http);
    EXPECT_TRUE(http->kind == "port" && http->parent == std::optional<std::string>("api"));
    EXPECT_TRUE(r.model.elements.find("web")->group == std::optional<std::string>("Clients"));
    EXPECT_TRUE(
        r.model.groups.find("Clients/Mobile")->parent == std::optional<std::string>("Clients"));
    const Relationship* calls = r.model.relationships.find("web->api.http");
    ASSERT_TRUE(calls);
    EXPECT_TRUE(calls->target.element == "api.http");
    EXPECT_EQ(calls->classifiers, (std::vector<std::string> { "HTTPS" }));
    EXPECT_TRUE(
        r.model.relationships.find("ios->api")->kind == std::optional<std::string>("async"));
    EXPECT_TRUE(r.model.relationships.find("web->ios")->bidirectional);
    EXPECT_TRUE(r.model.relationships.contains("web->api#2"));
}

TEST(Parse, APortIsAChildOfKindPort)
{
    auto r = parse(R"(kind socket = port {}
model {
  api = component {
    http = port "HTTP" classifier "REST"
  }
  db = database { s = socket }
  api.http -> db.s
}
style api.http { side north })");
    EXPECT_TRUE(summary(r).empty()) << testing::PrintToString(messages(r));
    const Element* http = r.model.elements.find("api.http");
    ASSERT_TRUE(http);
    EXPECT_EQ(http->kind, "port");
    EXPECT_EQ(http->name, "HTTP");
    EXPECT_EQ(http->classifiers, (std::vector<std::string> { "REST" }));
    EXPECT_TRUE(r.model.relationships.contains("api.http->db.s"));
    // The printer writes it back as a child.
    EXPECT_TRUE(dd::test::contains(
        print(r.model), "  api = component {\n    http = port \"HTTP\" classifier \"REST\"\n  }"));
}

TEST(Parse, TheOldPortClauseShowsTheChildToWrite)
{
    EXPECT_EQ(messages(parse("model {\n  api = container { port http north }\n}")),
        (std::vector<std::string> {
            "A port is a child of kind port: write `http = port`, and its side in a style "
            "block: `style api.http { side north }`" }));
    EXPECT_EQ(messages(parse("model {\n  api = container { port http }\n}")),
        (std::vector<std::string> { "A port is a child of kind port: write `http = port`" }));
    EXPECT_EQ(messages(parse("model {\n  port http west\n}")),
        (std::vector<std::string> {
            "A port sits on an element's edge: declare it in that element's body, as "
            "`api = component { http = port }`" }));
}

TEST(Parse, APortSitsOnAnElementAndHoldsNothing)
{
    EXPECT_EQ(messages(parse("model { http = port }")),
        (std::vector<std::string> { "A port sits on an element's edge: declare it in that "
                                    "element's body, as `api = component { http = port }`" }));
    EXPECT_EQ(messages(parse("model { a = component { p = port { q = process } } }")),
        (std::vector<std::string> {
            "A port holds nothing: declare what is in its braces beside it" }));
    EXPECT_EQ(messages(parse("model { a = component { p = port } }\nstyle a.p { side top }")),
        (std::vector<std::string> { "A port's side is north, south, east or west, not \"top\"" }));
}

TEST(Parse, AnEdgeStyleALineCannotHaveIsAWarning)
{
    const std::string model = "model {\n  a = process\n  b = process\n  ab = a -> b\n}\n";
    EXPECT_EQ(messages(parse(model + "style ab { edgeStyle crooked }")),
        (std::vector<std::string> {
            "A line's edgeStyle is none (straight), perpendicular (straight, with square "
            "ends) or orthogonalEdgeStyle (right angles), not \"crooked\"" }));
    // DiaDraw's own and draw.io's, which imported lines keep, are not.
    for (const char* value : { "none", "perpendicular", "orthogonalEdgeStyle", "elbowEdgeStyle",
             "entityRelationEdgeStyle", "isometricEdgeStyle", "segmentEdgeStyle",
             "sideToSideEdgeStyle", "topToBottomEdgeStyle", "manhattanEdgeStyle",
             "sequenceEdgeStyle", "loopEdgeStyle" }) {
        EXPECT_TRUE(messages(parse(model + "style ab { edgeStyle " + value + " }")).empty())
            << value;
    }
}

TEST(Parse, LabelAtTakesTheWordsOfWhatItPlaces)
{
    const std::string model = "kind socket = port {}\nmodel {\n  a = component { p = port\n "
                              "s = socket }\n  b = component\n  ab = a -> b\n}\n";
    // A line takes start, middle and end; a port, a kind of port and every port inside and
    // outside; `*` and a tag may pick ports.
    EXPECT_TRUE(messages(parse(model
                             + "style ab { labelAt end }\nstyle relationship { labelAt start }\n"
                               "style a.p { labelAt inside }\nstyle socket { labelAt outside }\n"
                               "style port { labelAt inside }\nstyle * { labelAt inside }"))
            .empty());
    EXPECT_EQ(messages(parse(model + "style ab { labelAt inside }")),
        (std::vector<std::string> {
            "labelAt inside places a port's name: a line's label goes at start, middle or end" }));
    EXPECT_EQ(messages(parse(model + "style relationship { labelAt outside }")),
        (std::vector<std::string> {
            "labelAt outside places a port's name: a line's label goes at start, middle or end" }));
    EXPECT_EQ(messages(parse(model + "style a.p { labelAt end }")),
        (std::vector<std::string> {
            "\"a.p\" is a port, not a line: a port's name goes inside or outside" }));
    EXPECT_EQ(messages(parse(model + "style b { labelAt inside }")),
        (std::vector<std::string> { "\"b\" is not a port, so labelAt inside does nothing here" }));
    EXPECT_EQ(messages(parse(model + "style component { labelAt start }")),
        (std::vector<std::string> {
            "\"component\" is not a line, so labelAt start does nothing here" }));
    EXPECT_EQ(messages(parse(model + "style * { labelAt middle }")),
        (std::vector<std::string> {
            "This block styles elements, not lines, so labelAt middle does nothing here: write "
            "it in `style relationship { … }` or a line's own block" }));
    // draw.io's numbers are one line's: only a block that names a line takes them.
    EXPECT_TRUE(messages(parse(model + "style ab { labelAt -0.5 }")).empty());
    EXPECT_TRUE(messages(parse(model + "style ab { labelAt -0.5, 10 }")).empty());
    EXPECT_EQ(messages(parse(model + "style b { labelAt -0.5 }")),
        (std::vector<std::string> { "\"b\" is not a line, so labelAt -0.5 does nothing here" }));
    for (const std::string block : { "style relationship { labelAt -0.5 }",
             "style relationship tag \"x\" { labelAt -0.5 }" }) {
        const auto said = messages(parse(model + block));
        EXPECT_TRUE(std::ranges::count(said,
            std::string(
                "labelAt is start, middle or end on a line, and inside or outside on a "
                "port, not \"-0.5\"; draw.io's numbers go in the block that names the line")))
            << block;
    }
    EXPECT_EQ(messages(parse(model + "style ab { labelAt \"-0.5,x\" }")),
        (std::vector<std::string> { "labelAt is start, middle or end on a line, and inside or "
                                    "outside on a port, not \"-0.5,x\"" }));
}

TEST(Parse, LabelAtInAKindOrAThemeIsReadOnlyWhereItPlacesSomething)
{
    // A kind of port carries where its ports' names go.
    EXPECT_TRUE(messages(parse("kind socket = port { labelAt inside }\nmodel { a = component { s = "
                               "socket } }\n"))
            .empty());
    EXPECT_EQ(messages(parse("kind socket = port { labelAt end }\nmodel {}\n")),
        (std::vector<std::string> {
            "\"socket\" is a kind of port, not a line: a port's name goes inside or outside" }));
    EXPECT_EQ(messages(parse("kind step = process { labelAt inside }\nmodel {}\n")),
        (std::vector<std::string> {
            "\"step\" is not a kind of port, so labelAt inside does nothing "
            "here" }));
    EXPECT_EQ(messages(parse("kind calls = relationship { labelAt end }\nmodel {}\n")),
        (std::vector<std::string> { "A line kind's look does not place its label: write `style "
                                    "relationship calls { labelAt end }`" }));
    const auto themed = messages(parse("theme mine { style port { labelAt inside } }\nmodel {}\n"));
    ASSERT_EQ(themed.size(), 1U);
    EXPECT_EQ(themed[0],
        "A theme colours what the document draws and does not place labels: write labelAt in the "
        "document's style block");
}

TEST(Parse, ASideOnWhatIsNotAPortIsAWarning)
{
    const std::string model
        = "kind socket = port {}\nmodel { a = component { p = port\n s = socket } }\n";
    EXPECT_TRUE(messages(
        parse(model
            + "style a.p { side north }\nstyle socket { side east }\nstyle port { side west }"))
            .empty());
    EXPECT_EQ(messages(parse(model + "style a { side north }")),
        (std::vector<std::string> { "\"a\" is not a port, so `side` does nothing here: give it to "
                                    "the port, as `style a.p { side north }`" }));
    EXPECT_EQ(messages(parse(model + "style component { side north }")),
        (std::vector<std::string> {
            "\"component\" is not a port, so `side` does nothing here: give it to the port, "
            "as `style api.http { side north }`" }));
}

TEST(Parse, ReportsUnknownReferencesDuplicatesAndKindsWithLineAndColumn)
{
    auto r = parse("model {\n  a = process\n  a = process\n  a -> nope\n  b = widget\n}\nview v { "
                   "include zzz }");
    EXPECT_TRUE((summary(r)
        == Ids {
            "3:3 error Element \"a\" already exists",
            "4:8 error Unknown element \"nope\"; declare it in the model first, as nope = "
            "container \"nope\"",
            "5:7 warning Unknown element kind \"widget\"",
            "7:18 error Unknown element \"zzz\"",
        }));
    EXPECT_TRUE((r.model.elements.keys() == Ids { "a", "b" }));
}

TEST(Parse, WarnsAboutAnUnknownLayoutAndKeepsTheName)
{
    auto r = parse("model {\n  a = process\n}\nview v {\n  layout circular direction "
                   "right\n}\nview w { layout tree }");
    EXPECT_TRUE((summary(r)
        == Ids {
            "5:10 warning Unknown layout \"circular\"; using layered "
            "(known: layered, tree, grid, radial, force, fixed, sequence)",
        }));
    EXPECT_EQ(r.model.views.find("v")->layout.algorithm, "circular");
    EXPECT_EQ(r.model.views.find("w")->layout.algorithm, "tree");
}

TEST(Parse, RecoversFromSyntaxErrorsAndKeepsWhatItCouldRead)
{
    auto r = parse("model {\n  a = process\n  b = \n  c = process\n}");
    bool error_on_line_4 = false;
    for (const auto& d : r.diagnostics) {
        if (d.severity == Severity::Error && d.line == 4) {
            error_on_line_4 = true;
        }
    }
    EXPECT_TRUE(error_on_line_4);
    EXPECT_TRUE(r.model.elements.contains("a"));
    // `b =` ends with its line: the next line is a statement of its own, not b's kind.
    EXPECT_FALSE(r.model.elements.contains("b"));
    EXPECT_TRUE(r.model.elements.contains("c"));
}

TEST(Parse, NeverFailsOnArbitraryInput)
{
    for (const char* input : { "", "}}}", "view", "model { -> }", "view x of { pin }",
             "\"unterminated", "model { a = process \"x\" 42 }",
             "view v { include a order order order order "
             "order order order order order order order order order order order order }",
             "model { a = b { c = d { e = f", "\xC3\xA9\xF0\x9F\x98\x80 model" }) {
        auto r = parse(input);
        (void)r;
    }
}

TEST(Parse, ColumnsCountUTF16Units)
{
    // "😀" is 4 bytes but 2 UTF-16 units, so `zz` sits at column 20, not 22.
    auto r = parse("model {\n  a = process \"\xF0\x9F\x98\x80\" zz\n}");
    ASSERT_TRUE(r.diagnostics.size() == 1);
    EXPECT_EQ(r.diagnostics[0].column, 20);
    // A statement cut short is reported where the next token starts, as Lezer does.
    EXPECT_TRUE((summary(parse("model {\n  x -> \n}"))
        == Ids { "3:1 error Expected the element at its other end, found \"}\"" }));
    // A word after a declaration's head is a clause cut short, at the word.
    EXPECT_TRUE((summary(parse("model {\n  x = process zz\n}"))
        == Ids { "2:15 error \"zz\" is no clause of this declaration: a label is a text in quotes "
                 "(\"zz\"), and a "
                 "clause has a value on its line" }));
}

TEST(Parse, ContextualKeywordsAreNamesWhereAnIdentifierIsExpected)
{
    const char* source = R"(model {
  layout = container "Layout"
  order = process
  view = system {
    left = container
    right = container
    left -> right
  }
  layout -> order "uses"
  group "g" { model = process }
}
view pin of view {
  include *
  layout layered direction right
  pin view.left left of view.right
  order view.left view.right
}
)";
    auto r = parse(source);
    EXPECT_TRUE(summary(r).empty());
    EXPECT_TRUE((r.model.elements.keys()
        == Ids { "layout", "order", "view", "view.left", "view.right", "model" }));
    const View* v = r.model.views.find("pin");
    ASSERT_TRUE(v);
    EXPECT_TRUE(v->scope == std::optional<std::string>("view"));
    EXPECT_TRUE(v->layout.direction == Direction::Right);
    EXPECT_TRUE((v->hints
        == std::vector<LayoutHint> { PinHint { "view.left", Placement::LeftOf, "view.right" },
            OrderHint { { "view.left", "view.right" } } }));
    check_round_trip(r.model);
}

TEST(Parse, FreeformSyntaxStylesPropertiesSizedPinsAndRoutes)
{
    const char* source = R"(theme drawio
model {
  a = process "A" prop "drawio.id" "x1" prop "owner" "Ann"
  b = process "B"
  a -> b "go" prop "drawio.id" "x2" prop "tooltip" "hi"
}

view page1 {
  include *
  layout fixed direction down
  pin a at 10, 20 size 120, 60
  pin b at 200, 20.5 size 80, 40
  route a -> b via 150, 50 150, 40 from 1, 0.5 to 0, 0.5
}
style a { fill "#dae8fc" stroke "#6c8ebf" rounded true }
style relationship { endArrow open dashed true }
)";
    auto r = parse(source);
    EXPECT_TRUE(summary(r).empty());
    const Element* a = r.model.elements.find("a");
    EXPECT_TRUE((r.model.styles.at(0).style
        == Style { { "fill", "#dae8fc" }, { "stroke", "#6c8ebf" }, { "rounded", "1" } }));
    EXPECT_TRUE((a->properties == Properties { { "drawio.id", "x1" }, { "owner", "Ann" } }));
    const Relationship* ab = r.model.relationships.find("a->b");
    EXPECT_TRUE(
        (r.model.styles.at(1).style == Style { { "endArrow", "open" }, { "dashed", "1" } }));
    EXPECT_TRUE((ab->properties == Properties { { "drawio.id", "x2" }, { "tooltip", "hi" } }));
    const View* v = r.model.views.find("page1");
    EXPECT_TRUE(v->layout.algorithm == "fixed");
    EXPECT_TRUE((v->hints
        == std::vector<LayoutHint> {
            PinAtHint { "a", 10, 20, 120.0, 60.0 },
            PinAtHint { "b", 200, 20.5, 80.0, 40.0 },
            RouteHint { "a->b", { { 150, 50 }, { 150, 40 } }, Point { 1, 0.5 }, Point { 0, 0.5 } },
        }));
    check_round_trip(r.model);
    EXPECT_TRUE((messages(parse("model { a = process }\nview v { route \"a->z\" }"))
        == Ids {
            "A route names its line by its name or its ends: write route a -> b, or route name" }));
}

TEST(Parse, ExplicitRelationshipIdsKeepTheirIdentity)
{
    const char* source = R"(model {
  a = process
  b = process { http = port }
  c = process
  a -> b
  pay = a -> b "pays"
  a -> b
  call = a ->> b.http
  shop = system {
    web = container
    db = container
    writes = web -> db
  }
}

view v {
  route pay via 10, 20
  route b -> c via 30, 40
}
)";
    auto r = parse(source);
    EXPECT_EQ(summary(r), (Ids { "18:9 error No relationship goes from b to c" }));
    // Naming one edge does not shift the derived ids of its siblings.
    EXPECT_TRUE(
        (r.model.relationships.keys() == Ids { "a->b", "pay", "a->b#2", "call", "writes" }));
    const Relationship* pay = r.model.relationships.find("pay");
    EXPECT_TRUE(pay->source.element == "a" && pay->target.element == "b");
    EXPECT_TRUE(pay->label == std::optional<std::string>("pays"));
    const Relationship* call = r.model.relationships.find("call");
    EXPECT_TRUE(call->target.element == "b.http");
    EXPECT_TRUE(call->kind == std::optional<std::string>("async"));
    // An id declared inside an element is not prefixed with the element's path.
    const Relationship* writes = r.model.relationships.find("writes");
    EXPECT_TRUE(writes->source.element == "shop.web" && writes->target.element == "shop.db");
    const auto& src = r.source_map.relationships.at("pay");
    EXPECT_TRUE(slice(source, src.decl) == "pay = a -> b \"pays\"");
    EXPECT_TRUE(src.id && slice(source, *src.id) == "pay");
    EXPECT_FALSE(r.source_map.relationships.at("a->b").id);
    check_round_trip(r.model);
    EXPECT_TRUE(print(r.model).find("  pay = a -> b \"pays\"\n") != std::string::npos);

    // Moving an endpoint keeps the id, so the route by name still applies.
    std::string moved(source);
    moved.replace(moved.find("pay = a -> b"), 12, "pay = c -> b");
    moved.erase(moved.find("  a -> b\n"), 9);
    auto r2 = parse(moved);
    EXPECT_EQ(summary(r2),
        (Ids { "17:9 error No relationship goes from b to c; there is one from c to b" }));
    EXPECT_TRUE(r2.model.relationships.find("pay")->source.element == "c");
    EXPECT_TRUE(std::get<RouteHint>(r2.model.views.find("v")->hints[0]).relationship == "pay");
}

TEST(Parse, ExplicitRelationshipIdsAreUniqueAndMayBeKeywords)
{
    auto r = parse(
        "model {\n  a = process\n  b = process\n  x = a -> b\n  x = b -> a\n  a = b -> a\n}");
    // A line's name picks the line in a style block, so it may not be an element's id.
    EXPECT_TRUE((summary(r)
        == Ids { "5:3 error Relationship \"x\" already exists",
            "6:3 error \"a\" is an element's id, so it cannot name a line: name the line "
            "otherwise" }))
        << testing::PrintToString(summary(r));
    // The line written `a = …` takes the id its ends give it: no model holds a line and an element
    // of one id.
    EXPECT_TRUE((r.model.relationships.keys() == Ids { "x", "b->a" }));

    auto k = parse("model {\n  a = process\n  b = process\n  group = a -> b\n  port = a -> b\n  "
                   "layout = a -> b\n"
                   "  web = container\n  ext = c4:person\n}");
    EXPECT_TRUE((k.model.relationships.keys() == Ids { "group", "port", "layout" }));
    EXPECT_TRUE(k.model.elements.contains("web"));
    EXPECT_TRUE(k.model.elements.find("ext")->kind == "c4:person");
}

TEST(Parse, ScenariosMessagesActivationsFramesNotesAndMarkers)
{
    const char* source = R"(model {
  user = person "User"
  web = container "Web"
  api = container "API"

  login = scenario "Log in" {
    user -> web "Log in"
    activate web
    web ->> api "POST /login"
    alt "valid" {
      api --> web "200"
      note "token issued" over web api
    } else "invalid" {
      api --> web "401"
      note "show error" right of web
    }
    deactivate web
    divider "Later"
    delay "5 min"
    ref "Logout" over user web
    loop {
      web -> web "poll"
    }
  }
}

view login of login {
  include user web api
  layout sequence
  autonumber
}
)";
    auto r = parse(source);
    EXPECT_TRUE(summary(r).empty()) << testing::PrintToString(summary(r));
    const View* v = r.model.views.find("login");
    ASSERT_TRUE(v);
    EXPECT_TRUE(v->autonumber == std::optional<bool>(true));
    EXPECT_TRUE((v->include == Ids { "user", "web", "api" }));
    EXPECT_EQ(v->scenario, std::optional<std::string>("login"));
    const Scenario* s = r.model.scenarios.find("login");
    ASSERT_TRUE(s);
    EXPECT_EQ(s->name, "Log in");
    const auto& seq = s->steps;
    std::vector<std::size_t> kinds;
    for (const auto& i : seq) {
        kinds.push_back(i.index());
    }
    // message, activate, message, frame, deactivate, divider, delay, ref, frame
    EXPECT_TRUE((kinds == std::vector<std::size_t> { 0, 1, 0, 6, 1, 3, 4, 5, 6 }));
    EXPECT_TRUE((seq[2]
        == SequenceItem { SequenceMessage {
            .from = "web", .to = "api", .label = "POST /login", .style = MessageStyle::Async } }));
    const auto& alt = std::get<SequenceFrame>(seq[3]);
    EXPECT_TRUE(alt.frame == FrameKind::Alt);
    ASSERT_TRUE(alt.sections.size() == 2);
    EXPECT_TRUE(alt.sections[0].label == std::optional<std::string>("valid"));
    EXPECT_TRUE((alt.sections[0].items[1]
        == SequenceItem { SequenceNote { NotePosition::Over, { "web", "api" }, "token issued" } }));
    EXPECT_TRUE((alt.sections[1].items[1]
        == SequenceItem { SequenceNote { NotePosition::Right, { "web" }, "show error" } }));
    EXPECT_TRUE((seq[7] == SequenceItem { SequenceRef { { "user", "web" }, "Logout" } }));
    check_round_trip(r.model);
    EXPECT_TRUE((messages(parse("model {\n  a = person\n  s = scenario { a -> b \"x\" }\n}"))
        == Ids { "Unknown element \"b\"" }));
}

const char* const kSrc = R"(// Libraries first.
import "c4"
import "aws-icons@^2.1" as aws

style u { shape c4:person }
style fn { shape aws:lambda }

model {
  u = person "User"
  fn = component "Handler"
}
)";

TEST(LibraryImports, RecordsLibrariesAndQualifiedShapes)
{
    auto r = parse(kSrc);
    EXPECT_TRUE(r.diagnostics.empty());
    EXPECT_TRUE((*r.model.libraries
        == std::vector<LibraryUse> { { "c4", "*", "c4" }, { "aws-icons", "^2.1", "aws" } }));
    EXPECT_EQ(*r.model.styles[1].style.find("shape"), "aws:lambda");
}

TEST(LibraryImports, DefaultsTheRangeAndTheAlias)
{
    auto r = parse("import \"@acme/cloud-shapes\"\nmodel {}\n");
    EXPECT_TRUE((*r.model.libraries
        == std::vector<LibraryUse> { { "@acme/cloud-shapes", "*", "cloud_shapes" } }));
}

TEST(LibraryImports, ReportsBadNamesAndDuplicateAliases)
{
    auto r = parse("import \"Not A Name\"\nimport \"a@1\" as x\nimport \"b@1\" as x\nmodel {}\n");
    EXPECT_TRUE((summary(r)
        == Ids { "1:8 error \"Not A Name\" is not a library name; a file's path ends in .draw, "
                 "such as \"people.draw\"",
            "3:17 error Library alias \"x\" is already used" }));
}

TEST(LibraryImports, PrintsUsesFirstWithAsOnlyWhenTheAliasIsNotTheDefault)
{
    std::string text = print(parse(kSrc).model);
    EXPECT_TRUE(text.rfind("import \"c4\"\nimport \"aws-icons@^2.1\" as aws\n\n", 0) == 0);
    EXPECT_TRUE(print(parse(text).model) == text);
}

TEST(Parse, ReadsSizesAndTurnsAndPrintsThemBack)
{
    auto r = parse(R"(model {
  shop = system "Shop" {
    web = container "Web"
  }
  size = process "A name that is also a keyword"
}

view v of shop {
  include *
  size web 200, 90
  rotate web -30.5
}

view w {
  include shop size
  rotate size 90
  size size 0, 10
}
)");
    const View* v = r.model.views.find("v");
    ASSERT_TRUE(v);
    ASSERT_EQ(v->hints.size(), 2u);
    EXPECT_EQ(v->hints[0], (LayoutHint { SizeHint { "shop.web", 200, 90 } }));
    EXPECT_EQ(v->hints[1], (LayoutHint { RotateHint { "shop.web", -30.5 } }));
    // `size` is still a name; a size of 0 is an error and is left out.
    const View* w = r.model.views.find("w");
    ASSERT_TRUE(w);
    EXPECT_EQ(w->include, (Ids { "shop", "size" }));
    ASSERT_EQ(w->hints.size(), 1u);
    EXPECT_EQ(w->hints[0], (LayoutHint { RotateHint { "size", 90 } }));
    EXPECT_TRUE((summary(r) == Ids { "17:13 error A size must be wider and taller than 0" }));
    EXPECT_EQ(Printer(r.model).hint(v->hints[0]), "size shop.web 200, 90");
    EXPECT_EQ(Printer(r.model).hint(v->hints[1]), "rotate shop.web -30.5");
    auto again = parse(print(r.model));
    EXPECT_EQ(again.model.views.find("v")->hints, v->hints);
}

TEST(BlockStrings, SpanLinesAndDropTheIndentationTheirLinesShare)
{
    auto r = parse("model {\n  db = container \"DB\" description \"\"\"\n    Orders and lines.\n\n "
                   "     Indented \"more\".\n"
                   "    Path C:\\\\x, line\\nbreak\n    \"\"\" classifier \"PG\"\n}");
    EXPECT_TRUE(r.diagnostics.empty()) << (r.diagnostics.empty() ? "" : r.diagnostics[0].message);
    const Element* db = r.model.elements.find("db");
    ASSERT_TRUE(db);
    EXPECT_EQ(
        db->description, "Orders and lines.\n\n  Indented \"more\".\nPath C:\\x, line\nbreak");
    EXPECT_EQ(db->classifiers, (std::vector<std::string> { "PG" }));
}

TEST(BlockStrings, KeepTextOnTheirFirstAndLastLines)
{
    EXPECT_EQ(unquote(R"("""one line""")"), "one line");
    EXPECT_EQ(unquote(R"("""first
  second""")"),
        "first\n  second");
    EXPECT_EQ(unquote("\"\"\"\r\n  a\r\n  b\r\n  \"\"\""), "a\nb");
    EXPECT_EQ(unquote(R"("""""")"), "");
    // Not a raw string: MSVC's preprocessor reads a \ before " in a raw string in a macro argument
    // as an escape (C2017).
    EXPECT_EQ(unquote("\"\"\"a\\\"\"\"b\"\"\""), "a\"\"\"b");
}

TEST(BlockStrings, WorkWhereverAStringDoes)
{
    auto r = parse("model {\n  a = process \"\"\"\n    Two\n    lines\n    \"\"\"\n}");
    EXPECT_TRUE(r.diagnostics.empty());
    EXPECT_EQ(r.model.elements.find("a")->name, "Two\nlines");
}

TEST(BlockStrings, AnUnclosedOneIsAnErrorAtItsOpening)
{
    auto r = parse("model {\n  a = process description \"\"\"\n    never closed\n  b = process\n}");
    ASSERT_FALSE(r.diagnostics.empty());
    EXPECT_EQ(r.diagnostics[0].line, 2);
    EXPECT_EQ(r.diagnostics[0].column, 27);
    EXPECT_EQ(r.diagnostics[0].message, "Unclosed block string: end it with \"\"\"");
    EXPECT_TRUE(r.model.elements.contains("a"));
}

TEST(BlockStrings, PrintMultiLineDescriptionsAndRoundTrip)
{
    Model model = parse("model {\n  s = system {\n    db = container description "
                        "\"Orders.\\n\\nArchived \\\"\\\"\\\\.\"\n  }\n}")
                      .model;
    std::string printed = print(model);
    EXPECT_NE(printed.find("    db = container description \"\"\"\n      Orders.\n\n      Archived "
                           "\"\"\\\\.\n    \"\"\"\n"),
        std::string::npos)
        << printed;
    check_round_trip(model);
}

TEST(BlockStrings, PrintTextABlockCannotHoldWithEscapes)
{
    for (const char* text :
        { "  leading\n  blanks", "a\n   \nb", "has \"\"\" in it\nx", "cr\r\nlf", "\n", "line\n" }) {
        std::string printed = quote_lines(text, "  ");
        EXPECT_EQ(unquote(printed), text) << printed;
    }
    EXPECT_EQ(quote_lines("  leading\n  blanks", ""), quote("  leading\n  blanks"));
    EXPECT_EQ(quote_lines("one line", "  "), "\"one line\"");
    EXPECT_EQ(quote_lines("\nfirst blank\n", ""), "\"\"\"\n\n  first blank\n\n\"\"\"");
    EXPECT_EQ(unquote(quote_lines("\nfirst blank\n", "")), "\nfirst blank\n");
}

TEST(BlockStrings, AClosedOneWhereNoStringFitsIsUnexpectedNotUnclosed)
{
    auto r = parse("model {\n  a = \"\"\"x\"\"\"\n  b = process\n}");
    // One message for the mistake, not one for the missing kind and another for the string.
    EXPECT_EQ(messages(r),
        (std::vector<std::string> {
            "Expected an element kind after =, such as container, found text \"x\"" }));
    EXPECT_TRUE(r.model.elements.contains("b"));
}

TEST(BlockStrings, AnUnclosedOneAfterAnotherErrorIsStillReported)
{
    auto r = parse("model {\n  a = process classifier 5 \"\"\"\n    x\n  b = process\n}\n");
    auto is_unclosed = [](const Diagnostic& d) {
        return d.message == "Unclosed block string: end it with \"\"\"";
    };
    EXPECT_EQ(std::ranges::count_if(r.diagnostics, is_unclosed), 1)
        << testing::PrintToString(messages(r));
    auto unclosed = std::ranges::find_if(r.diagnostics, is_unclosed);
    ASSERT_NE(unclosed, r.diagnostics.end());
    EXPECT_EQ(unclosed->line, 2);
    EXPECT_EQ(unclosed->column, 28);
    // The error before it stops where the string opens instead of running to the end.
    for (const auto& d : r.diagnostics) {
        if (&d != &*unclosed) {
            EXPECT_LE(d.span.to, unclosed->span.from) << d.message;
        }
    }
}

TEST(BlockStrings, AnEscapedStrayByteDoesNotSwallowTheClosingQuotes)
{
    auto r = parse("model {\n  a = process description \"\"\"x\\\xE2\"\"\"\n  b = process\n}");
    EXPECT_TRUE(r.diagnostics.empty()) << (r.diagnostics.empty() ? "" : r.diagnostics[0].message);
    EXPECT_TRUE(r.model.elements.contains("b"));
}

TEST(Parse, AListOfNamesEndsWithItsLine)
{
    const char* source = R"(model {
  a = process
  b = process
  web = process
  layout = process
}

view v {
  include a b
  layout grid
}

view w {
  include layout web
}
)";
    auto r = parse(source);
    EXPECT_TRUE(summary(r).empty());
    const View* v = r.model.views.find("v");
    ASSERT_TRUE(v);
    // The next line is a statement of its own, not two more names in the list.
    EXPECT_TRUE(v->layout.algorithm == "grid");
    EXPECT_EQ(r.source_map.views.at("v").selectors.size(), 2U);
    // The first name after include is a name, even one that is a keyword elsewhere.
    const auto& w = r.source_map.views.at("w").selectors;
    ASSERT_EQ(w.size(), 2U);
    EXPECT_EQ(w[0].selector, "layout");
    EXPECT_EQ(w[1].selector, "web");
}

TEST(Parse, AListWrittenOnTheNextLineSaysItEndsWithItsLine)
{
    const std::string model = "model {\n  a = process\n  b = process\n  c = process\n}\n";
    EXPECT_TRUE((messages(parse(model + "view v {\n  include a\n  b c\n}\n"))
        == Ids { "Unexpected \"b\"; a list of names ends with its line: write them on the line of "
                 "include" }))
        << testing::PrintToString(messages(parse(model + "view v {\n  include a\n  b c\n}\n")));
    auto bare = parse(model + "view v {\n  include\n  pinn a below b\n}\n");
    ASSERT_FALSE(bare.diagnostics.empty());
    EXPECT_EQ(bare.diagnostics[0].message,
        "Expected *, an element, a kind or tag \"…\" on the line of include (a list of names ends "
        "with its line), "
        "found \"pinn\"");
    auto align = parse(model + "view v {\n  include *\n  align a\n  b\n}\n");
    ASSERT_FALSE(align.diagnostics.empty());
    EXPECT_EQ(align.diagnostics[0].message,
        "Expected two elements or more on the line of align (a list of names ends with its line), "
        "found \"b\"");
    // A list's first name is on its line too.
    for (std::string_view list : { "align", "order" }) {
        auto next = parse(model + "view v {\n  include *\n  " + std::string(list) + "\n  a b\n}\n");
        ASSERT_FALSE(next.diagnostics.empty()) << list;
        EXPECT_EQ(next.diagnostics[0].message,
            "Expected two elements or more on the line of " + std::string(list)
                + " (a list of names ends with its line), found \"a\"");
    }
    auto around = parse(model + "view v {\n  include *\n  box \"B\" around\n  a b\n}\n");
    ASSERT_FALSE(around.diagnostics.empty());
    EXPECT_EQ(around.diagnostics[0].message,
        "Expected the elements on the line of around (a list of names ends with its line), found "
        "\"a\"");
    auto around_more = parse(model + "view v {\n  include *\n  box \"B\" around a\n  b\n}\n");
    EXPECT_TRUE((messages(around_more)
        == Ids { "Unexpected \"b\"; a list of names ends with its line: write them on the line of "
                 "around" }))
        << testing::PrintToString(messages(around_more));
    // A tag on the next line is a statement of its own too, not a kind and tag with the last name.
    auto tag = parse(model + "view v {\n  include a\n  tag \"x\"\n}\n");
    EXPECT_TRUE((messages(tag)
        == Ids { "Unexpected \"tag\"; a list of names ends with its line: write them on the line "
                 "of include" }))
        << testing::PrintToString(messages(tag));
    auto star = parse(model + "view v {\n  exclude a\n  *\n}\n");
    EXPECT_TRUE((messages(star)
        == Ids { "Unexpected \"*\"; a list of names ends with its line: write them on the line of "
                 "exclude" }))
        << testing::PrintToString(messages(star));
    // A misspelled statement after a list is not more names.
    auto typo = parse(model + "view v {\n  include *\n  pinn a below b\n}\n");
    EXPECT_TRUE((messages(typo)
        == Ids { "Unexpected \"pinn\"; expected a view statement, such as include, layout, pin or "
                 "route" }))
        << testing::PrintToString(messages(typo));
}

TEST(Parse, ANoteNamedAfterAnElementWarnsHowToAttachIt)
{
    auto r
        = parse("model { customer = person }\nview v {\n  include *\n  note customer \"VIP\"\n}\n");
    EXPECT_TRUE((messages(r)
        == Ids { "\"customer\" names this note and is also an element's id: to attach the note to "
                 "the element, write note \"VIP\" below customer" }));
    ASSERT_EQ(r.diagnostics.size(), 1U);
    EXPECT_EQ(r.diagnostics[0].severity, Severity::Warning);
    // Anchored, the note is already attached: the name is the only thing to change.
    auto anchored = parse("model { customer = person }\nview v {\n  include *\n  note customer "
                          "\"VIP\" below customer\n}\n");
    EXPECT_TRUE((messages(anchored)
        == Ids { "\"customer\" names this note and is also an element's id: give the note another "
                 "name" }));
}

TEST(Parse, RoutesPrintByNameOrByEnds)
{
    const char* source = R"(model {
  a = process
  b = process
  c = process
  a -> b
  pay = a -> b
  a -> b
  b -> c
}

view v {
  include *
  layout fixed
  route pay via 1, 2
  route b -> c via 3, 4
}
)";
    auto r = parse(source);
    EXPECT_TRUE(summary(r).empty());
    const View* v = r.model.views.find("v");
    ASSERT_TRUE(v);
    EXPECT_TRUE((v->hints
        == std::vector<LayoutHint> { RouteHint { "pay", { { 1, 2 } }, std::nullopt, std::nullopt },
            RouteHint { "b->c", { { 3, 4 } }, std::nullopt, std::nullopt } }));
    std::string printed = print(r.model);
    EXPECT_NE(printed.find("  route pay via 1, 2\n"), std::string::npos);
    EXPECT_NE(printed.find("  route b -> c via 3, 4\n"), std::string::npos);
    check_round_trip(r.model);
    // A route on a line its ends do not single out (from JSON, say) names the line: print gives it
    // a name, made from its ends when it has no label, and the derived ids after it read back.
    Model unnamed = r.model;
    View routed = *v;
    routed.hints.emplace_back(RouteHint { "a->b#2", { { 5, 6 } }, std::nullopt, std::nullopt });
    unnamed.views.set("v", std::move(routed));
    printed = print(unnamed);
    EXPECT_NE(printed.find("  a -> b\n  pay = a -> b\n  a_b = a -> b\n"), std::string::npos)
        << printed;
    EXPECT_NE(printed.find("  route a_b via 5, 6\n"), std::string::npos) << printed;
    auto back = parse(printed);
    EXPECT_TRUE(summary(back).empty());
    EXPECT_TRUE((back.model.relationships.keys() == Ids { "a->b", "pay", "a_b", "b->c" }));
    // The quoted id is an error that shows the route to write.
    auto quoted
        = parse("model {\n  a = process\n  b = process\n  a -> b\n  pay = a -> b\n  a -> b\n}\n"
                "view v { route \"a->b#2\" via 1, 2 }\n");
    EXPECT_EQ(messages(quoted),
        (Ids { "A route names its line, not its id: name the line (name = a -> b) and write route "
               "name" }));
    auto single
        = parse("model {\n  a = process\n  b = process\n  a -> b\n}\nview v { route \"a->b\" }\n");
    EXPECT_EQ(messages(single), (Ids { "A route names its line, not its id: write route a -> b" }));
    auto named = parse(
        "model {\n  a = process\n  b = process\n  pay = a -> b\n}\nview v { route \"pay\" }\n");
    EXPECT_TRUE((messages(named) == Ids { "A route names its line, not its id: write route pay" }));
}

TEST(Parse, KeepsTheOperationsOfItsModelOnlyWhenAsked)
{
    const std::string source
        = "import \"bpmn\"\nmodel {\n  a = process\n  b = process\n  a -> b\n}\n";
    EXPECT_TRUE(parse(source).operations.empty());
    EXPECT_FALSE(to_json(parse(source), source).get("operations"));
    ParseOptions options;
    options.keep_operations = true;
    auto kept = parse(source, options);
    Model built;
    for (const auto& op : kept.operations) {
        ASSERT_TRUE(apply_in_place(built, op).ok());
    }
    EXPECT_EQ(built.elements.keys(), (Ids { "a", "b" }));
    EXPECT_EQ(built.relationships.keys(), (Ids { "a->b" }));
    // Options for the text's libraries take the place of the others, not of this one.
    int asked = 0;
    auto with_libraries = parse(
        source,
        [&](const std::vector<LibraryUse>&) {
            ++asked;
            return std::optional<ParseOptions>(ParseOptions { });
        },
        options);
    EXPECT_EQ(asked, 1);
    EXPECT_EQ(with_libraries.operations.size(), kept.operations.size());
}

TEST(Parse, WhatIsDeclaredAtAnOffset)
{
    using What = Declared::What;
    const std::string source = kShop;
    const SourceMap map = parse(source).source_map;
    auto at = [&](std::string_view text) {
        EXPECT_NE(source.find(text), std::string::npos) << text;
        return declared_at(map, source.find(text));
    };

    // An element, the innermost one, from its first character to just past its last.
    EXPECT_EQ(at("customer = person"), (Declared { What::Element, "customer" }));
    EXPECT_EQ(at("shop = system"), (Declared { What::Element, "shop" }));
    EXPECT_EQ(at("container \"Web"), (Declared { What::Element, "shop.web" }));
    const Span web = map.elements.at("shop.web").decl;
    EXPECT_EQ(declared_at(map, web.from), (Declared { What::Element, "shop.web" }));
    EXPECT_EQ(declared_at(map, web.to), (Declared { What::Element, "shop.web" }));
    EXPECT_EQ(declared_at(map, web.to + 1), (Declared { What::Element, "shop" }));
    // A line, and a view.
    EXPECT_EQ(at("places order"), (Declared { What::Relationship, "customer->shop.web" }));
    EXPECT_EQ(at("layout layered"), (Declared { What::View, "checkout" }));
    // Nothing between the model and the view, nor past the end.
    EXPECT_EQ(at("model {"), std::nullopt);
    EXPECT_EQ(declared_at(map, source.size() + 10), std::nullopt);

    // A line declared in an element is found before the element.
    const std::string nested
        = "model {\n  shop = system {\n    a = app\n    b = app\n    a -> b\n  }\n}\n";
    EXPECT_EQ(declared_at(parse(nested).source_map, nested.find("-> b")),
        (Declared { What::Relationship, "shop.a->shop.b" }));
}

TEST(Parse, TheSourceMapSaysWhereEachStepOfAScenarioIs)
{
    // The `é` is two bytes and one UTF-16 unit, so every offset after it is one less than its byte.
    const std::string text = "// é\nmodel {\n  a = person\n  b = system\n  s = scenario {\n"
                             "    a -> b \"one\"\n    alt \"ok\" {\n      b --> a \"two\"\n"
                             "      opt { a -> b }\n    } else \"no\" { }\n"
                             "    coregion over a { a -> b \"three\" }\n    note \"done\" over a\n"
                             "  }\n  t = scenario \"Empty\" { }\n  u = scenario { a -> b }\n}\n";
    auto r = test::parse_clean(text);
    const Json map = dsl::source_map_json(r.source_map, text);
    auto covered = [&](const Json& step) { return test::span_text(text, step.get("decl"), 1); };
    ASSERT_TRUE(map.get("scenarios"));
    ASSERT_TRUE(map.get("scenarios")->get("s"));
    const Json* found = map.get("scenarios")->get("s")->get("steps");
    ASSERT_TRUE(found);
    const auto& steps = found->as_array();
    // One for each step of the model, in its order.
    ASSERT_TRUE(r.model.scenarios.find("s"));
    ASSERT_EQ(steps.size(), r.model.scenarios.find("s")->steps.size());
    ASSERT_EQ(steps.size(), 4u);
    EXPECT_EQ(covered(steps[0]), "a -> b \"one\"");
    EXPECT_FALSE(steps[0].get("head"));
    EXPECT_FALSE(steps[0].get("sections"));
    EXPECT_EQ(covered(steps[1]),
        "alt \"ok\" {\n      b --> a \"two\"\n      opt { a -> b }\n    } else \"no\" { }");
    EXPECT_EQ(covered(steps[3]), "note \"done\" over a");
    // A frame's head is its operator and its own label, not the label of its `else`.
    auto head = [&](const Json& step) { return test::span_text(text, step.get("head"), 1); };
    EXPECT_EQ(head(steps[1]), "alt \"ok\"");

    // A frame has the steps of each section, one without steps too, and a frame in it has its own.
    ASSERT_TRUE(steps[1].get("sections"));
    const auto& sections = steps[1].get("sections")->as_array();
    ASSERT_EQ(sections.size(), 2u);
    EXPECT_TRUE(sections[1].as_array().empty());
    const auto& taken = sections[0].as_array();
    ASSERT_EQ(taken.size(), 2u);
    EXPECT_EQ(covered(taken[0]), "b --> a \"two\"");
    EXPECT_EQ(covered(taken[1]), "opt { a -> b }");
    EXPECT_EQ(head(taken[1]), "opt");
    ASSERT_TRUE(taken[1].get("sections"));
    ASSERT_EQ(taken[1].get("sections")->as_array().size(), 1u);
    ASSERT_EQ(taken[1].get("sections")->as_array()[0].as_array().size(), 1u);
    EXPECT_EQ(covered(taken[1].get("sections")->as_array()[0].as_array()[0]), "a -> b");

    // A coregion has one section.
    EXPECT_FALSE(steps[2].get("head"));
    ASSERT_TRUE(steps[2].get("sections"));
    ASSERT_EQ(steps[2].get("sections")->as_array().size(), 1u);
    ASSERT_EQ(steps[2].get("sections")->as_array()[0].as_array().size(), 1u);
    EXPECT_EQ(covered(steps[2].get("sections")->as_array()[0].as_array()[0]), "a -> b \"three\"");

    // A scenario without steps has no list of them.
    ASSERT_TRUE(map.get("scenarios")->get("t"));
    EXPECT_FALSE(map.get("scenarios")->get("t")->get("steps"));
    ASSERT_TRUE(map.get("scenarios")->get("u"));
    ASSERT_TRUE(map.get("scenarios")->get("u")->get("steps"));
    EXPECT_EQ(map.get("scenarios")->get("u")->get("steps")->as_array().size(), 1u);

    // A step that cannot be read is in neither, so the one after it still pairs with its own.
    const std::string broken = "model {\n  a = person\n  b = system\n  s = scenario {\n"
                               "    a -> nobody \"lost\"\n    b -> a \"kept\"\n  }\n}\n";
    auto partly = parse(broken);
    ASSERT_EQ(partly.diagnostics.size(), 1u);
    EXPECT_EQ(partly.diagnostics[0].line, 5);
    ASSERT_TRUE(partly.model.scenarios.find("s"));
    ASSERT_EQ(partly.model.scenarios.find("s")->steps.size(), 1u);
    const Json rest = dsl::source_map_json(partly.source_map, broken);
    ASSERT_TRUE(rest.get("scenarios") && rest.get("scenarios")->get("s")
        && rest.get("scenarios")->get("s")->get("steps"));
    const auto& kept = rest.get("scenarios")->get("s")->get("steps")->as_array();
    ASSERT_EQ(kept.size(), 1u);
    EXPECT_EQ(test::span_text(broken, kept[0].get("decl")), "b -> a \"kept\"");
}

TEST(Parse, TheSourceMapLeavesOutAStepThatNamesNoMessageInAFrameToo)
{
    // A constraint on a message there is none of is dropped once the whole scenario is read.
    const std::string text = "model {\n  a = person\n  b = system\n  s = scenario {\n"
                             "    opt // { \"x\"\n      \"late\" {\n      time \"1s\" at nope\n"
                             "      a -> b \"kept\"\n    }\n    opt \"none\"\n    { }\n  }\n}\n";
    auto r = parse(text);
    ASSERT_EQ(r.diagnostics.size(), 1u);
    EXPECT_EQ(r.diagnostics[0].line, 7);
    ASSERT_TRUE(r.model.scenarios.find("s"));
    const auto& items = r.model.scenarios.find("s")->steps;
    ASSERT_EQ(items.size(), 2u);
    const auto* frame = std::get_if<SequenceFrame>(&items[0]);
    ASSERT_TRUE(frame && frame->sections.size() == 1);
    EXPECT_EQ(frame->sections[0].items.size(), 1u);
    const Json map = dsl::source_map_json(r.source_map, text);
    ASSERT_TRUE(map.get("scenarios") && map.get("scenarios")->get("s")
        && map.get("scenarios")->get("s")->get("steps"));
    const auto& steps = map.get("scenarios")->get("s")->get("steps")->as_array();
    ASSERT_EQ(steps.size(), 2u);
    // The head ends at the label, whatever a comment before it says, and before a brace on a line
    // of its own.
    EXPECT_EQ(test::span_text(text, steps[0].get("head")), "opt // { \"x\"\n      \"late\"");
    EXPECT_EQ(test::span_text(text, steps[1].get("head")), "opt \"none\"");
    ASSERT_TRUE(steps[0].get("sections"));
    ASSERT_EQ(steps[0].get("sections")->as_array().size(), 1u);
    const auto& taken = steps[0].get("sections")->as_array()[0].as_array();
    ASSERT_EQ(taken.size(), 1u);
    EXPECT_EQ(test::span_text(text, taken[0].get("decl")), "a -> b \"kept\"");
}

} // namespace parse_test
