// The DSL consistency fixes that break no file: warnings for mistakes that used to pass silently,
// syntax errors that say what was expected, scenario views that infer their layout and
// participants, `route` by name, `true`/`false` in inline styles, kind and tag selectors in
// `include`, and kinds that each draw their own shape.

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

using namespace dd;
using namespace dd::dsl;

namespace {

using Ids = std::vector<std::string>;

using test::summary;

Ids messages(const ParseResult& r) {
  Ids out;
  for (const auto& d : r.diagnostics) out.push_back(d.message);
  return out;
}

Ids visible(const Model& model, std::string_view view) {
  Ids out;
  for (const auto& e : test::ok(resolve_view(model, view)).elements) out.push_back(e.id);
  return out;
}

}  // namespace

// ── 1. Mistakes that passed silently ─────────────────────────────────────────────────────────

TEST(SilentCases, AStyleKeyCloseToAKnownOneIsReportedAndOtherUnknownKeysPassThrough) {
  auto r = parse(R"(style container { colour "#ff0000" fontcolor "#ffffff" shadow 1 }
model { a = container "A" style "fontcolour=#fff;fillColour=#000;whiteSpace=wrap;html=1;strokeColor=#333" prop "drawio.id" "2" }
)");
  EXPECT_EQ(summary(r), (Ids{
                            "1:19 warning Unknown style key \"colour\": the key is fontColor (text) or fill",
                            "1:36 warning Unknown style key \"fontcolor\"; did you mean fontColor?",
                            "2:34 warning Unknown style key \"fontcolour\": the key is fontColor",
                        }))
      << testing::PrintToString(summary(r));
  // Kept all the same, as draw.io's keys are; fillColour is close to no key DiaDraw reads.
  EXPECT_TRUE(r.model.styles[0].style.find("shadow"));
  EXPECT_TRUE(r.model.elements.find("a")->style->find("html"));
}

TEST(SilentCases, AWordWhereAStyleKeyTakesANumberIsReported) {
  auto r = parse(R"(style relationship { dashed yes }
model { a = container "A" style "fontStyle=bold;opacity=half;rounded=1" prop "drawio.id" "2" }
)");
  EXPECT_EQ(messages(r), (Ids{
                             "\"dashed\" is on or off: write true or false, not \"yes\"",
                             "fontStyle takes a number, not \"bold\": 1 bold, 2 italic, 4 underline, 8 strike-through, "
                             "added up (or bold true, italic true)",
                             "\"opacity\" takes a number, not \"half\"",
                         }));
}

TEST(SilentCases, AStyleBlockForAKindNothingHasIsReported) {
  auto r = parse(R"(style contaner { fill "#f00" }
style widget { fill "#0f0" }
style gadget { fill "#00f" }
model {
  a = container "A"
  g = gadget "G"
}
)");
  EXPECT_EQ(messages(r), (Ids{
                             "No element has the kind \"contaner\", so this style block applies to nothing; did you mean "
                             "container?",
                             "No element has the kind \"widget\", so this style block applies to nothing; did you mean "
                             "gadget?",
                             "Unknown element kind \"gadget\"",
                         }));
}

TEST(SilentCases, AClauseOrALayoutWrittenTwiceIsReported) {
  auto r = parse(R"(model {
  a = container "A" classifier "Go" classifier "Rust" description "x" description "y" shape cylinder shape queue prop "drawio.id" "2"
  b = container
  a -> b classifier "HTTP" classifier "gRPC" style "dashed=1" style "dashed=0" prop "drawio.id" "3"
}
view v {
  layout tree
  layout grid
}
)");
  EXPECT_EQ(messages(r), (Ids{
                             "`description` is already set here; the last one wins",
                             "`shape` is already set here; the last one wins",
                             "`style` is already set here; the last one wins",
                             "The view's layout is already set; the last `layout` wins",
                         }));
  // Classifiers repeat, as tags do.
  EXPECT_EQ(r.model.elements.find("a")->classifiers, (std::vector<std::string>{"Go", "Rust"}));
  EXPECT_EQ(r.model.relationships.find("a->b")->classifiers, (std::vector<std::string>{"HTTP", "gRPC"}));
  EXPECT_EQ(r.model.views.find("v")->layout.algorithm, "grid");
}

TEST(SilentCases, AScopedViewOfAnElementWithoutChildrenIsReported) {
  auto r = parse("model {\n  s = system \"S\"\n  t = system \"T\" { c = container }\n}\nview v of s { include * }\nview w of t { include * }\n");
  EXPECT_EQ(summary(r), (Ids{"5:11 warning \"s\" has nothing inside it, so view \"v\" of it shows nothing"}));
}

// ── 2. Syntax errors ─────────────────────────────────────────────────────────────────────────

TEST(SyntaxErrors, OneMessagePerMistakeSayingWhatWasExpected) {
  // Before, each of these gave two to five messages, all "Unexpected …" or "incomplete statement".
  EXPECT_EQ(messages(parse("model {\n  person a \"A\"\n}")), (Ids{"A declaration starts with its name: a = person \"…\""}));
  EXPECT_EQ(messages(parse("model {\n  a = container \"A\" technology \"Go\"\n}")),
            (Ids{"Unknown clause \"technology\"; did you mean classifier?"}));
  EXPECT_EQ(messages(parse("model {\n  a = container \"A\" tech \"Go\"\n}")),
            (Ids{"Unknown clause \"tech\"; did you mean classifier?"}));
  EXPECT_EQ(messages(parse("model {\n  order-service = system \"Orders\"\n}")),
            (Ids{"A name cannot hold -: write order_service instead"}));
  EXPECT_EQ(messages(parse("model {\n  a = person\n  b = person\n  a <- b\n}")),
            (Ids{"Expected an arrow (->, ->>, <-> or -[kind]->) after \"a\", found \"<\"; write "
                 "a <- b as b -> a"}));
  EXPECT_EQ(messages(parse("model { x = \n}")), (Ids{"Expected an element kind after =, such as container, found \"}\""}));
}

TEST(SyntaxErrors, QuotedTextIsQuotedOnceAndWhole) {
  EXPECT_EQ(messages(parse("model {\n  a = container \"A\" \"Handles orders\" \"Go\"\n}")),
            (Ids{"Unexpected text \"Handles orders\"; an element has one label; add more text with description \"…\" "
                 "or classifier \"…\""}));
}

TEST(SyntaxErrors, LongTextIsCutAtACharacterNotInsideOne) {
  std::string label;
  for (int i = 0; i < 31; ++i) label += "é";
  auto r = parse("model {\n  a = \"a" + label + "\"\n}");
  ASSERT_FALSE(r.diagnostics.empty());
  const std::string& message = r.diagnostics.front().message;
  EXPECT_NE(message.find("found text \"a" + label.substr(0, 29 * 2) + "…\""), std::string::npos) << message;
  // Every byte belongs to a whole UTF-8 sequence: no lead byte without its continuation.
  for (std::size_t i = 0; i < message.size(); ++i) {
    auto c = static_cast<unsigned char>(message[i]);
    if (c >= 0xC0 && c < 0xE0) {
      ASSERT_LT(i + 1, message.size());
      EXPECT_EQ(static_cast<unsigned char>(message[i + 1]) & 0xC0, 0x80) << message;
    }
  }
}

TEST(SyntaxErrors, HintsForHabitsFromOtherLanguages) {
  EXPECT_EQ(messages(parse("a -> b")), (Ids{"Unexpected \"a\"; elements and relationships go inside model { … }"}));
  EXPECT_EQ(messages(parse("model {\n  a = person\n  b = person\n  a -> b: \"calls\"\n}")),
            (Ids{"Unexpected \":\"; a label needs no colon: a -> b \"label\""}));
  EXPECT_EQ(messages(parse("model {\n  # a comment\n  a = person\n}")),
            (Ids{"Unexpected \"#\"; comments start with // or /*"}));
  EXPECT_EQ(messages(parse("style container { fill #438dd5 }")),
            (Ids{"Expected a value after the key, as fill \"#ffffff\", found \"#\"; quote a colour, as fill \"#438dd5\""}));
  EXPECT_EQ(messages(parse("style container { fill: \"#438dd5\" }")),
            (Ids{"Expected a value after the key, as fill \"#ffffff\", found \":\"; write key value without a colon, as "
                 "fill \"#ffffff\""}));
  EXPECT_EQ(messages(parse("model { a = person\n b = person }\nview v { include a, b }")),
            (Ids{"Unexpected \",\"; names in a list are separated by spaces: include a b"}));
  EXPECT_EQ(messages(parse("model { a = person }\nview v {\n  layout layered right\n}")),
            (Ids{"Unexpected \"right\"; a direction follows the word direction: layout layered direction right"}));
  EXPECT_EQ(messages(parse("model { a = person }\nview v \"Checkout\" { include * }")),
            (Ids{"A view has no title; write it in the view as text \"Checkout\" (expected {)"}));
  EXPECT_EQ(messages(parse("model { a = person\n b = person\n c = person\n a -> b -> c }")),
            (Ids{"Unexpected \"->\"; one relationship per statement: write each arrow on its own line"}));
}

TEST(SyntaxErrors, AnUndeclaredNameSuggestsADeclarationOrTheNameItMisspells) {
  EXPECT_EQ(messages(parse("model { a -> b }")),
            (Ids{"Unknown element \"a\"; declare it in the model first, as a = container \"a\""}));
  EXPECT_EQ(messages(parse("model { web = container\n api = container\n web -> apii }")),
            (Ids{"Unknown element \"apii\"; did you mean api?"}));
}

TEST(SyntaxErrors, AMissingBraceIsNamedAndTheNextBlockStillParses) {
  auto r = parse(R"(model {
  a = person "A"
  b = system "B" {
    c = container "C"
}
view v {
  include *
}
)");
  EXPECT_EQ(summary(r), (Ids{"6:1 error The model block is not closed: add } before \"view\""}));
  EXPECT_TRUE(r.model.views.contains("v"));
  EXPECT_EQ(messages(parse("model {\n  a = person")), (Ids{"The model block is not closed: add } at the end"}));
  // A view's own `theme` is not a top-level statement.
  EXPECT_TRUE(parse("model { a = person }\nview v {\n  include *\n  theme dark\n}").diagnostics.empty());
}

// ── 3. Sequence views ────────────────────────────────────────────────────────────────────────

TEST(Scenarios, AViewOfOneWithoutALayoutDrawsItAsASequence) {
  auto r = parse("model {\n  u = person\n  w = system\n  s = scenario { u -> w \"hi\" }\n}\nview v of s {\n}");
  EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(messages(r));
  EXPECT_EQ(r.model.views.find("v")->layout.algorithm, "sequence");
  // The printer writes it, so the text says what is drawn.
  EXPECT_NE(print(r.model).find("layout sequence"), std::string::npos);
  auto layered = parse("model {\n  u = person\n  w = system\n  s = scenario { u -> w \"hi\" }\n}\n"
                       "view v of s {\n  layout layered\n}");
  // A box layout draws it on the boxes (scenario_on_boxes_test.cpp).
  EXPECT_TRUE(messages(layered).empty()) << testing::PrintToString(messages(layered));
}

TEST(Scenarios, ParticipantsTheStepsUseAreShownUnlessExcluded) {
  auto r = parse(R"(model {
  u = person
  w = system
  x = system
  y = system
  s = scenario {
    u -> w "hi"
    note "x" over x
  }
}
view v of s {
  include y
}
view e of s {
  exclude w
}
)");
  EXPECT_EQ(messages(r), (Ids{"\"w\" is excluded from view \"e\", so its steps are not drawn"}));
  // `include` adds participants and puts them first; the others follow from the steps.
  EXPECT_EQ(visible(r.model, "v"), (Ids{"u", "w", "x", "y"}));
  EXPECT_EQ(visible(r.model, "e"), (Ids{"u", "x"}));
  EXPECT_EQ(sequence_participants(r.model.scenarios.find("s")->steps), (Ids{"u", "w", "x"}));
}

// A scenario no view draws gets a view of its own, before the default view of everything.
TEST(Scenarios, OneNoViewDrawsGetsAView) {
  auto r = parse("model {\n  u = person\n  w = system\n  pay = scenario { u -> w \"hi\" }\n}\n");
  ASSERT_TRUE(r.diagnostics.empty());
  Model drawn = with_default_view(r.model);
  ASSERT_EQ(drawn.views.size(), 2u);
  const View& first = *drawn.views.begin();
  EXPECT_EQ(first.id, "pay");
  EXPECT_EQ(first.scenario, std::optional<std::string>("pay"));
  EXPECT_EQ(first.layout.algorithm, "sequence");
  EXPECT_TRUE(drawn.views.contains(std::string(kDefaultViewId)));
  // With a view of its own, nothing is added.
  auto drawn_once = parse("model {\n  u = person\n  w = system\n  pay = scenario { u -> w }\n}\nview p of pay {\n}\n");
  EXPECT_EQ(with_default_view(drawn_once.model).views.size(), 1u);
}

// Numbering is about messages, so only a scenario's view takes it.
TEST(Scenarios, AutonumberBelongsToAScenariosView) {
  auto r = parse("model {\n  u = person\n}\nview v {\n  autonumber\n}\n");
  EXPECT_EQ(messages(r), (Ids{"`autonumber` numbers the messages of a scenario's view only"}));
  EXPECT_FALSE(r.model.views.find("v")->autonumber);
}

// The name is the elements': a reference to it says what it is, and no element may take it.
TEST(Scenarios, AScenarioIsNotAnElement) {
  auto r = parse("model {\n  u = person\n  s = scenario\n  u -> s\n}\nview v {\n  include s\n}\n");
  EXPECT_EQ(messages(r), (Ids{"\"s\" is a scenario, not an element; a view draws it: view … of s",
                              "\"s\" is a scenario, not an element; a view draws it: view … of s"}));
  auto taken = parse("model {\n  s = person\n  s = scenario\n}\n");
  EXPECT_EQ(messages(taken), (Ids{"\"s\" is an element"}));
}

// A mistake in a scenario is a syntax error in it, not an element and relationships instead; a
// reference to a nested one names its whole id in the hint.
TEST(Scenarios, AMistakeStaysInTheScenario) {
  auto r = parse("model {\n  a = person\n  b = system\n  s = scenario {\n    a -> b \"hi\" tag \"x\"\n  }\n}\n");
  EXPECT_FALSE(r.model.elements.contains("s"));
  EXPECT_TRUE(r.model.relationships.empty());
  EXPECT_TRUE(std::any_of(r.diagnostics.begin(), r.diagnostics.end(),
                          [](const auto& d) { return d.severity == Severity::Error; }))
      << testing::PrintToString(messages(r));
  auto nested = parse("model {\n  shop = system {\n    buy = scenario\n  }\n}\nview v {\n  include buy\n}\n");
  EXPECT_EQ(messages(nested), (Ids{"\"buy\" is a scenario, not an element; a view draws it: view … of shop.buy"}));
}

// Steps of a scenario in an element resolve names from there, as its relationships do.
TEST(Scenarios, NestedOnesUseShortNames) {
  auto r = parse(R"(model {
  shop = system {
    web = container
    api = container
    buy = scenario "Buy" {
      web -> api "order"
      api --> web "ok"
    }
  }
}
view b of shop.buy {
}
)");
  EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(messages(r));
  const Scenario* s = r.model.scenarios.find("shop.buy");
  ASSERT_TRUE(s);
  EXPECT_EQ(sequence_participants(s->steps), (Ids{"shop.web", "shop.api"}));
  auto back = parse(print(r.model));
  EXPECT_TRUE(back.diagnostics.empty()) << print(r.model);
  EXPECT_TRUE(back.model == r.model) << print(r.model);
}

TEST(Scenarios, NestedOnesKeepWhatTheirStepsNameWhenPrinted) {
  // `api` in the scenario is shop.api; written whole, `shop.api` would read back as
  // shop.shop.api, which is nearer. The printer writes the name that finds shop.api again.
  auto r = parse(R"(model {
  shop = system "Shop" {
    api = container "Outer API"
    shop = container "Inner" {
      api = component "Inner API"
    }
    buy = scenario "Buy" {
      api -> api "self"
      note "n" over api
    }
  }
  api = system "Top API"
  shop.api -> api
}
view v of shop.buy {
}
)");
  ASSERT_TRUE(r.diagnostics.empty()) << testing::PrintToString(messages(r));
  const Scenario* s = r.model.scenarios.find("shop.buy");
  ASSERT_TRUE(s);
  EXPECT_EQ(sequence_participants(s->steps), (Ids{"shop.api"}));
  auto back = parse(print(r.model));
  EXPECT_TRUE(back.diagnostics.empty()) << print(r.model);
  EXPECT_TRUE(back.model == r.model) << print(r.model);

  EXPECT_EQ(step_name(r.model, "shop", "shop.api"), "api");
  EXPECT_EQ(step_name(r.model, "shop", "shop.shop.api"), "shop.api");
  // The top-level api is shadowed by shop.api everywhere inside shop: no name reaches it.
  EXPECT_EQ(step_name(r.model, "shop", "api"), "api");
  EXPECT_EQ(step_name(r.model, "", "shop.api"), "shop.api");
}

TEST(Scenarios, OldSpellingsGetHints) {
  // Text first in notes and refs.
  auto note = parse("model {\n  a = person\n  s = scenario {\n    note over a \"hi\"\n  }\n}\n");
  // Read whole, the old order gets one error with the step to write.
  EXPECT_EQ(messages(note), (Ids{"The note's text comes first: write note \"hi\" over a"}));
  auto two = parse("model {\n  a = person\n  b = system\n  s = scenario {\n    note over a b \"hi\"\n"
                   "    note right of b \"there\"\n  }\n}\n");
  EXPECT_EQ(messages(two), (Ids{"The note's text comes first: write note \"hi\" over a b",
                                "The note's text comes first: write note \"there\" right of b"}));
  auto ref = parse("model {\n  a = person\n  s = scenario {\n    ref over a \"r\"\n  }\n}\n");
  EXPECT_EQ(messages(ref), (Ids{"The ref's label comes first: write ref \"r\" over a"}));
  // Without its text, the old order is told the text is what is missing, on the note's line.
  auto bare = parse("model {\n  a = person\n  b = system\n  s = scenario {\n    note over a b\n  }\n}\n");
  ASSERT_FALSE(bare.diagnostics.empty());
  EXPECT_TRUE(test::contains(bare.diagnostics[0].message, "the note's text in quotes")) << testing::PrintToString(messages(bare));
  // Steps in a view, and autonumber in a scenario.
  auto in_view = parse("model {\n  a = person\n}\nview v {\n  sequence {\n    a -> a\n  }\n}\n");
  ASSERT_FALSE(in_view.diagnostics.empty());
  EXPECT_TRUE(test::contains(in_view.diagnostics[0].message, "steps live in a scenario"))
      << testing::PrintToString(messages(in_view));
  auto numbered = parse("model {\n  a = person\n  s = scenario {\n    autonumber\n    a -> a\n  }\n}\n");
  ASSERT_FALSE(numbered.diagnostics.empty());
  EXPECT_TRUE(test::contains(numbered.diagnostics[0].message, "autonumber goes in the scenario's view"))
      << testing::PrintToString(messages(numbered));
  // An element named autonumber still sends messages.
  EXPECT_TRUE(parse("model {\n  autonumber = person\n  s = scenario {\n    autonumber -> autonumber\n  }\n}\n")
                  .diagnostics.empty());
}

TEST(Scenarios, NoKindIsCalledScenario) {
  auto r = parse("kind scenario = system {\n}\nmodel {\n  s = scenario \"S\"\n}\n");
  ASSERT_FALSE(r.diagnostics.empty());
  EXPECT_TRUE(test::contains(r.diagnostics[0].message, "\"scenario\" declares a scenario"))
      << testing::PrintToString(messages(r));
}

// ── 4. route by name ─────────────────────────────────────────────────────────────────────────

const char* const kRoutes = R"(model {
  shop = system "Shop" {
    web = container
    api = container
    web -> api "reads"
    web -> api "writes"
    pay = api -> web "pays"
  }
}
view v of shop {
  layout fixed
  route web -> api via 10, 20
  route web -> api #2 via 30, 40
  route pay via 50, 60
  route shop.web -> shop.api #2 via 70, 80
}
)";

TEST(RouteByName, EndsResolveInTheViewsScopeAndANumberPicksAParallelLine) {
  auto r = parse(kRoutes);
  ASSERT_TRUE(r.diagnostics.empty()) << testing::PrintToString(messages(r));
  const auto& hints = r.model.views.find("v")->hints;
  ASSERT_EQ(hints.size(), 4u);
  EXPECT_EQ(std::get<RouteHint>(hints[0]).relationship, "shop.web->shop.api");
  EXPECT_EQ(std::get<RouteHint>(hints[1]).relationship, "shop.web->shop.api#2");
  EXPECT_EQ(std::get<RouteHint>(hints[2]).relationship, "pay");
  EXPECT_EQ(std::get<RouteHint>(hints[3]).relationship, "shop.web->shop.api#2");
}

TEST(RouteByName, ALineThatIsNotThereIsReported) {
  auto r = parse(R"(model { a = person
  b = person
  a -> b }
view v {
  route a -> b #2 via 1, 2
  route b -> a via 1, 2
  route nope via 1, 2
}
)");
  EXPECT_EQ(messages(r), (Ids{
                             "There is one line from a to b, so there is no #2",
                             "No relationship goes from b to a; there is one from a to b",
                             "No relationship is named \"nope\"; name one (nope = a -> b) or write route a -> b",
                         }));
}

TEST(RouteByName, ALineNumberCountsFromOneAndIsWhole) {
  for (const std::string& index : {std::string("#0"), std::string("#1.5"), std::string("#99999999999"), "#" + std::string(400, '9')}) {
    auto r = parse(std::string("model { a = person\n  b = person\n  a -> b }\nview v {\n  route a -> b ") + index +
                   " via 1, 2\n}\n");
    Ids m = messages(r);
    EXPECT_NE(std::find(m.begin(), m.end(), "A line's number counts from #1"), m.end())
        << index << ": " << testing::PrintToString(m);
  }
}

TEST(RouteByName, AnElementNamedRouteInAListStaysAName) {
  auto r = parse(R"(model { api = container
  route = container
  db = database
  api -> db }
view v {
  include api route db
  order api route db
}
)");
  EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(messages(r));
  EXPECT_EQ(r.model.views.find("v")->include, (Ids{"api", "route", "db"}));
}

TEST(RouteByName, ARouteByNameWorksInAOneLineViewBody) {
  auto r = parse("model { a = person\n  b = person\n  calls = a -> b }\n"
                 "view v { route calls via 1, 2 }\nview w { layout fixed route a -> b via 3, 4 }\n"
                 "view x { include * route calls via 5, 6 }\n");
  EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(messages(r));
  ASSERT_EQ(r.model.views.find("v")->hints.size(), 1u);
  ASSERT_EQ(r.model.views.find("w")->hints.size(), 1u);
  ASSERT_EQ(r.model.views.find("x")->hints.size(), 1u);
}

TEST(RouteByName, ACanvasDragKeepsTheNamesAsWritten) {
  ParseResult parsed = parse(kRoutes);
  RouteHint moved{"shop.web->shop.api#2", {{1, 2}}, std::nullopt, std::nullopt};
  auto r = test::ok(update_source(kRoutes, op::ReplaceHint{"v", 1, moved}, &parsed));
  EXPECT_TRUE(r.minimal);
  EXPECT_NE(r.source.find("  route web -> api #2 via 1, 2\n"), std::string::npos) << r.source;
}

TEST(RouteByName, RenamingAnElementRenamesTheEndsAndKeepsTheRoute) {
  ParseResult parsed = parse(kRoutes);
  auto op = test::ok(editor::change_element_id_operation(parsed, "shop.web", "store"));
  ASSERT_TRUE(op);
  auto r = test::ok(update_source(kRoutes, *op, &parsed));
  EXPECT_TRUE(r.minimal);
  EXPECT_NE(r.source.find("  route store -> api via 10, 20\n"), std::string::npos) << r.source;
  EXPECT_NE(r.source.find("  route store -> api #2 via 30, 40\n"), std::string::npos) << r.source;
  EXPECT_NE(r.source.find("  route shop.store -> shop.api #2 via 70, 80\n"), std::string::npos) << r.source;
  EXPECT_TRUE(r.result.diagnostics.empty()) << testing::PrintToString(messages(r.result));
}

TEST(RouteByName, ReconnectingALineRoutedByItsEndsNamesItsNewId) {
  ParseResult parsed = parse(kRoutes);
  auto op = test::ok(editor::reconnect_operation(parsed, "shop.web->shop.api", editor::End::Target,
                                                Endpoint{"shop.web"}));
  ASSERT_TRUE(op);
  auto r = test::ok(update_source(kRoutes, *op, &parsed));
  EXPECT_TRUE(r.result.diagnostics.empty()) << testing::PrintToString(messages(r.result)) << r.source;
  EXPECT_EQ(print(r.result.model), print(r.model));
}

// ── 5. true and false in inline styles ───────────────────────────────────────────────────────

TEST(InlineStyles, TrueAndFalseReadAsOneAndZeroAsInStyleBlocks) {
  auto r = parse(R"(model { a = container "A" style "dashed=true;rounded=false" prop "drawio.id" "2" })");
  EXPECT_TRUE(r.diagnostics.empty());
  const Style& s = *r.model.elements.find("a")->style;
  EXPECT_EQ(*s.find("dashed"), "1");
  EXPECT_EQ(*s.find("rounded"), "0");
}

TEST(InlineStyles, AnInspectorEditWithTrueChangesOnlyTheStyle) {
  // The host reads what the user typed with parse_style_text, as lowering does, so the edit
  // matches the reparsed model and the rest of the text (comments, spacing) stays.
  const std::string source = "// keep me\nmodel {\n  a = system   \"A\" prop \"drawio.id\" \"2\"  // and me\n}\n";
  Element e = *parse(source).model.elements.find("a");
  e.style = parse_style_text("dashed=true;fill=#fff");
  EXPECT_EQ(*e.style->find("dashed"), "1");
  auto r = update_source(source, op::UpdateElement{e});
  ASSERT_TRUE(r.ok()) << r.error().message;
  EXPECT_TRUE(r->minimal);
  EXPECT_NE(r->source.find("// keep me"), std::string::npos) << r->source;
  EXPECT_NE(r->source.find("// and me"), std::string::npos) << r->source;
}

// ── 6. One selector grammar ──────────────────────────────────────────────────────────────────

const char* const kSelectors = R"(model {
  a = container "A" tag "legacy"
  b = container "B"
  p = person "P" tag "legacy"
  s = system "S" {
    c = container "C" tag "legacy"
    d = component "D"
  }
}
view kinds {
  include container
  exclude tag "legacy"
}
view tagged {
  include person tag "legacy" container tag "legacy"
}
view scoped of s {
  include container
}
)";

TEST(Selectors, IncludeAndExcludeTakeKindsAndTagsAsStyleBlocksDo) {
  auto r = parse(kSelectors);
  ASSERT_TRUE(r.diagnostics.empty()) << testing::PrintToString(messages(r));
  EXPECT_EQ(visible(r.model, "kinds"), (Ids{"b"}));
  EXPECT_EQ(visible(r.model, "tagged"), (Ids{"a", "p", "s.c"}));
  // A kind picks from what `*` would: the scope's children.
  EXPECT_EQ(visible(r.model, "scoped"), (Ids{"s.c"}));
  EXPECT_EQ(r.model.views.find("kinds")->include, (Ids{"kind:container"}));
  EXPECT_EQ(r.model.views.find("tagged")->include, (Ids{"kind:person tag:legacy", "kind:container tag:legacy"}));
}

TEST(Selectors, AKindsNameIsNoElementsAndPrintingKeepsTheSelectors) {
  // A kind's name is not an id, so the word in `include` is the kind.
  auto r = parse("model {\n  person = system \"Named person\"\n  p = person \"P\"\n}\nview v { include person }\n");
  EXPECT_EQ(messages(r), (Ids{"\"person\" is a built-in kind, so it cannot name an element: give the element another "
                              "name"}));
  auto selectors = parse(kSelectors);
  EXPECT_EQ(print(parse(print(selectors.model)).model), print(selectors.model));
  EXPECT_NE(print(selectors.model).find("  include person tag \"legacy\" container tag \"legacy\"\n"), std::string::npos);
  EXPECT_EQ(print_selector(make_selector({std::nullopt, std::string("a b")})), "tag \"a b\"");
  EXPECT_EQ(parse_kind_selector("kind:c4:container tag:x y"), (KindSelector{"c4:container", "x y"}));
  EXPECT_FALSE(parse_kind_selector("shop.web"));
}

TEST(Selectors, AnUnknownNameIsStillAnUnknownElement) {
  EXPECT_EQ(messages(parse("model { a = person }\nview v { include zzz }")), (Ids{"Unknown element \"zzz\""}));
}

TEST(Selectors, AKindBeforeATagIsChecked) {
  EXPECT_EQ(messages(parse("model { a = container tag \"x\" }\nview v { include contaner tag \"x\" }")),
            (Ids{"No element has the kind \"contaner\", so this selects nothing; did you mean container?"}));
  EXPECT_EQ(messages(parse("model { a = container tag \"x\" }\nview v { include a tag \"x\" }")),
            (Ids{"\"a\" is an element; before `tag` a selector takes a kind, such as container"}));
}

TEST(Selectors, AnUnknownNestedNameSuggestsItsFullId) {
  EXPECT_EQ(messages(parse("model {\n  shop = system { web = container }\n  x = person\n  x -> web\n}")),
            (Ids{"Unknown element \"web\"; did you mean shop.web?"}));
}

TEST(Selectors, SuggestionsStopAfterAHundredDistinctUnknownNames) {
  // Each distinct unknown name costs a pass over every element, so a parse suggests for the
  // first hundred only; the rest are still reported.
  std::string source = "model {\n  target = person\n";
  for (int i = 0; i < 101; ++i) source += "  target -> m" + std::to_string(i) + "target\n";
  source += "  target -> targe\n}\n";
  Ids m = messages(parse(source));
  ASSERT_EQ(m.size(), 102u);
  EXPECT_NE(m[0].find("Unknown element \"m0target\""), std::string::npos) << m[0];
  EXPECT_EQ(m.back().find("did you mean"), std::string::npos) << m.back();
  EXPECT_EQ(messages(parse("model {\n  target = person\n  target -> targe\n}\n")).front(),
            "Unknown element \"targe\"; did you mean target?");
}

// ── 7. Kinds and shapes ──────────────────────────────────────────────────────────────────────

TEST(Kinds, EveryBuiltInKindDrawsAShape) {
  for (const auto& kind : builtin_kinds()) {
    auto shape = kind_shape(kind);
    ASSERT_TRUE(shape) << kind;
    EXPECT_TRUE(is_base_shape(*shape)) << kind;
    EXPECT_EQ(base_shape(std::nullopt, kind), *shape);
  }
  EXPECT_EQ(base_shape(std::nullopt, "decision"), "rhombus");
  EXPECT_EQ(base_shape(std::nullopt, "database"), "cylinder");
  EXPECT_EQ(base_shape(std::nullopt, "widget"), "rect");
  // `shape` still wins.
  EXPECT_EQ(base_shape(std::string("rect"), "decision"), "rect");
  // The thirteen general words; UML's and BPMN's kinds are their libraries'.
  EXPECT_EQ(builtin_kinds(),
            (std::vector<std::string>{"person", "system", "container", "component", "database", "queue", "process",
                                      "decision", "start", "end", "note", "group", "port"}));
}

TEST(Kinds, AShapeUsedAsAKindOrAMisspeltKindGetsAHint) {
  EXPECT_EQ(messages(parse("model { a = cylinder \"DB\" }")),
            (Ids{"Unknown element kind \"cylinder\": cylinder is a shape. Use a kind that draws it (database), or any "
                 "kind with shape cylinder"}));
  EXPECT_EQ(messages(parse("model { a = cloud \"Net\" }")),
            (Ids{"Unknown element kind \"cloud\": cloud is a shape. Give a kind and the shape, as container \"…\" shape "
                 "cloud"}));
  EXPECT_EQ(messages(parse("model { a = Person \"P\" }")), (Ids{"Unknown element kind \"Person\"; did you mean person?"}));
  // UML's and BPMN's kinds say which library has them, and with which alias.
  EXPECT_EQ(messages(parse("model { a = class \"A\" }")),
            (Ids{"Unknown element kind \"class\": it is the uml library's; add use \"uml@^1\" and write uml:class"}));
  EXPECT_EQ(messages(parse("use \"bpmn@^1\" as b\nmodel { a = task \"A\" }")),
            (Ids{"Unknown element kind \"task\"; write b:task"}));
}

TEST(Kinds, AShapeThatContradictsItsKindIsReported) {
  auto r = parse(R"(style check { shape person }
style go { shape circle }
style stop { shape ellipse }
style db { shape rhombus }
model {
  check = decision "In stock?"
  go = start
  stop = end
  db = container "DB"
}
)");
  EXPECT_EQ(messages(r), (Ids{"shape person contradicts kind decision, which draws as rhombus: the kind still says what "
                              "the element is (as in BPMN export)"}))
      << testing::PrintToString(messages(r));
}

TEST(Kinds, AShapeThatContradictsALibraryKindIsReported) {
  // A library kind's notation is its outline: a state's rounded box is its own family.
  auto r = parse(R"(use "uml@^1" as uml
use "bpmn@^1" as bpmn
style paid { shape person }
style who { shape rhombus }
style gate { shape rect }
style begin { shape ellipse }
style ok { shape rect }
model {
  paid = uml:state "Paid"
  who = uml:actor "Who"
  gate = bpmn:gateway "?"
  begin = uml:initial
  ok = uml:state "Ok"
}
)");
  EXPECT_EQ(messages(r), (Ids{"shape person contradicts kind uml:state, which draws as rounded: the kind still says what "
                              "the element is (as in BPMN export)",
                              "shape rhombus contradicts kind uml:actor, which draws as actor: the kind still says what "
                              "the element is (as in BPMN export)"}))
      << testing::PrintToString(messages(r));
}

// ── Cost on every keystroke ──────────────────────────────────────────────────────────────────

namespace {

/// The fastest of five parses of `source`, in seconds.
double parse_seconds(const std::string& source) {
  double best = 1e9;
  for (int run = 0; run < 5; ++run) {
    auto start = std::chrono::steady_clock::now();
    auto r = parse(source);
    std::chrono::duration<double> took = std::chrono::steady_clock::now() - start;
    best = std::min(best, took.count());
    EXPECT_FALSE(r.model.elements.empty());
  }
  return best;
}

}  // namespace

// Four times the input should take about four times as long; sixteen would be quadratic. The
// bound leaves room for noise and sanitizers.
TEST(Cost, UnclosedViewsParseInLinearTime) {
  auto views = [](int n) {
    std::string s = "model { a = person\n  b = person\n  a -> b }\n";
    for (int i = 0; i < n; ++i) s += "view v" + std::to_string(i) + " {\n  include a b\n  layout fixed\n";
    return s;
  };
  double small = parse_seconds(views(50)), large = parse_seconds(views(200));
  EXPECT_LT(large, 9 * small + 0.002) << small << " s for 50, " << large << " s for 200";
}

// Against a control of the same size: unknown style keys cost about what known ones do, and
// references to a removed element about what references to a present one do, since each unknown
// word is looked up once. Checking each one again cost 16 times as much.
TEST(Cost, DrawIoStyleKeysAndRenamedReferencesAreCheckedOncePerWord) {
  auto styled = [](const std::string& style) {
    std::string s = "model {\n";
    for (int i = 0; i < 400; ++i)
      s += "  element" + std::to_string(i) + " = process \"E\" style \"" + style + "\" prop \"drawio.id\" \"d" +
           std::to_string(i) + "\"\n";
    return s + "}\n";
  };
  double known = parse_seconds(styled("fill=#fff;stroke=#000;whiteSpace=wrap;bold=1;fontSize=12"));
  double unknown = parse_seconds(styled("fillColor=#fff;strokeColor=#000;whiteSpace=wrap;html=1;fontFamily=Helvetica"));
  EXPECT_LT(unknown, 4 * known + 0.002) << known << " s with known keys, " << unknown << " s with draw.io's";

  auto referring = [](const std::string& target) {
    std::string s = "model {\n";
    for (int i = 0; i < 400; ++i) s += "  element" + std::to_string(i) + " = process\n";
    for (int i = 0; i < 400; ++i) s += "  element" + std::to_string(i) + " -> " + target + "\n";
    return s + "}\n";
  };
  double present = parse_seconds(referring("element0"));
  double removed = parse_seconds(referring("elementX"));
  EXPECT_LT(removed, 4 * present + 0.002) << present << " s to a present element, " << removed << " s to a removed one";
}

// Every item with a look has a style block of its own, so there are as many blocks as items:
// matching blocks to items must not visit every block for every item. Four times the items in
// fixed views (no layout engine) should take about four times as long to parse and draw.
TEST(Cost, OwnStyleBlocksParseAndDrawInLinearTime) {
  auto document = [](int n) {
    std::string styles, model = "model {\n";
    for (int i = 0; i < n; ++i) {
      std::string id = "e" + std::to_string(i);
      styles += "style " + id + " { shape cylinder fill \"#fff\" }\n";
      model += "  " + id + " = container\n";
      if (i > 0) {
        styles += "style l" + id + " { dashed true }\n";
        model += "  l" + id + " = e" + std::to_string(i - 1) + " -> " + id + "\n";
      }
    }
    return styles + model + "}\nview v {\n  include *\n  layout fixed\n}\n";
  };
  auto seconds = [](const std::string& source) {
    double best = 1e9;
    for (int run = 0; run < 3; ++run) {
      auto start = std::chrono::steady_clock::now();
      auto r = parse(source);
      std::string svg = dd::test::render(r.model, "v");
      std::chrono::duration<double> took = std::chrono::steady_clock::now() - start;
      best = std::min(best, took.count());
      EXPECT_FALSE(svg.empty());
    }
    return best;
  };
  double small = seconds(document(150));
  double large = seconds(document(600));
  EXPECT_LT(large, 8 * small + 0.01) << small << " s for 150 items, " << large << " s for 600";
  // Parsing alone, larger: each declaration is applied after every block is in, so a scan of the
  // blocks per declaration would show here first.
  double parse_small = parse_seconds(document(400));
  double parse_large = parse_seconds(document(1600));
  EXPECT_LT(parse_large, 7 * parse_small + 0.002) << parse_small << " s to parse 400 items, " << parse_large
                                                  << " s for 1600";
}

// An import writes a tag block for about every other item. Each item visits only the blocks of
// its own tags, in the view, the printer and the renderer: visiting every tag block for every
// item grew with items times looks.
TEST(Cost, ImportedLooksDrawAndPrintInLinearTime) {
  auto document = [](int n) {
    std::string styles, model = "model {\n";
    for (int i = 0; i < n; ++i) {
      const std::string look = "look " + std::to_string(i / 2);
      if (i % 2 == 0) styles += "style tag \"" + look + "\" { fill \"#dae8fc\" stroke \"#6c8ebf\" }\n";
      model += "  e" + std::to_string(i) + " = process \"E\" tag \"" + look + "\" style \"fontSize=11\" prop \"drawio.id\" \"" +
               std::to_string(i) + "\"\n";
    }
    return styles + model + "}\nview v {\n  include *\n  layout fixed\n}\n";
  };
  auto seconds = [](const std::string& source) {
    auto r = parse(source);
    double best = 1e9;
    for (int run = 0; run < 3; ++run) {
      auto start = std::chrono::steady_clock::now();
      std::string svg = dd::test::render(r.model, "v");
      std::string text = print(r.model);
      std::chrono::duration<double> took = std::chrono::steady_clock::now() - start;
      best = std::min(best, took.count());
      EXPECT_FALSE(svg.empty());
      EXPECT_FALSE(text.empty());
    }
    return best;
  };
  // At 200 and 800 items the linear drawing hid an items-times-looks term; at these sizes it
  // shows (a ratio of about 12 for that, about 4 for linear).
  double small = seconds(document(400));
  double large = seconds(document(1600));
  EXPECT_LT(large, 8 * small + 0.01) << small << " s for 400 items, " << large << " s for 1600";
}

// A route by its ends is found, printed and renumbered by one lookup in an index of the lines:
// counting the lines for every route grew with routes times lines. Eight times the routes should
// take about eight times as long; the patch is timed alone, where a quadratic step would show.
TEST(Cost, RoutesByTheirEndsPatchInLinearTime) {
  auto document = [](int n) {
    std::string model = "model {\n", view = "view v {\n  include *\n  layout fixed\n";
    for (int i = 0; i < n; ++i) model += "  e" + std::to_string(i) + " = container\n";
    for (int i = 1; i < n; ++i) {
      std::string a = "e" + std::to_string(i - 1), b = "e" + std::to_string(i);
      model += "  " + a + " -> " + b + "\n  " + a + " -> " + b + "\n";
      view += "  route " + a + " -> " + b + " #2 via 1, 1\n";
    }
    return model + "}\n" + view + "}\n";
  };
  auto seconds = [](const std::string& source) {
    auto r = parse(source);
    EXPECT_TRUE(r.diagnostics.empty());
    EXPECT_FALSE(print(r.model).empty());
    double best = 1e9;
    for (int run = 0; run < 3; ++run) {
      // Deleting a line renumbers the routes by their ends after it, every route looked at once.
      auto start = std::chrono::steady_clock::now();
      auto removed = update_source(source, op::RemoveRelationship{"e0->e1"}, &r);
      best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
      EXPECT_TRUE(removed.ok() && removed->minimal);
    }
    return best;
  };
  // Eight times the lines: a quadratic renumbering costs 14 to 18 times as much at these sizes.
  double small = seconds(document(400)), large = seconds(document(3200));
  EXPECT_LT(large, 11 * small + 0.005) << small << " s for 400, " << large << " s for 3200";
}

// Lines on lines: a document with many of them parses, resolves and draws in time that grows
// with their number, and a draw.io file with many edges on edges imports so: naming each line by
// a rename of the whole map grew with edges times lines.
TEST(Cost, LinesOnLinesInLinearTime) {
  auto document = [](int n) {
    std::string model = "model {\n";
    for (int i = 0; i < n; ++i) {
      const std::string k = std::to_string(i);
      model += "  a" + k + " = container\n  b" + k + " = container\n  l" + k + " = a" + k + " -> b" + k + "\n";
      model += "  c" + k + " = container on l" + k + "\n  n" + k + " = note\n  n" + k + " -> l" + k + "\n";
    }
    return model + "}\nview v {\n  include *\n}\n";
  };
  auto seconds = [](const std::string& source) {
    double best = 1e9;
    for (int run = 0; run < 3; ++run) {
      auto start = std::chrono::steady_clock::now();
      auto r = parse(source);
      EXPECT_TRUE(r.diagnostics.empty());
      auto view = test::ok(resolve_view(r.model, "v"));
      best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
      EXPECT_EQ(view.relationships.size(), r.model.relationships.size());
    }
    return best;
  };
  double small = seconds(document(100)), large = seconds(document(800));
  // Eight times the lines: linear is about 8 times, quadratic about 64; a loaded machine sits between.
  EXPECT_LT(large, 24 * small + 0.01) << small << " s for 100, " << large << " s for 800";

  auto drawio = [](int n) {
    std::string xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>)";
    for (int i = 0; i < n; ++i) {
      const std::string k = std::to_string(i);
      for (const char* v : {"a", "b", "n"})
        xml += "<mxCell id=\"" + std::string(v) + k + "\" value=\"" + v + k +
               "\" vertex=\"1\" parent=\"1\"><mxGeometry width=\"40\" height=\"20\" as=\"geometry\"/></mxCell>";
      xml += "<mxCell id=\"e" + k + "\" edge=\"1\" parent=\"1\" source=\"a" + k + "\" target=\"b" + k +
             "\"><mxGeometry relative=\"1\" as=\"geometry\"/></mxCell>";
      xml += "<mxCell id=\"f" + k + "\" edge=\"1\" parent=\"1\" source=\"n" + k + "\" target=\"e" + k +
             "\"><mxGeometry relative=\"1\" as=\"geometry\"/></mxCell>";
    }
    return xml + "</root></mxGraphModel></diagram></mxfile>";
  };
  auto import_seconds = [](const std::string& xml) {
    double best = 1e9;
    for (int run = 0; run < 3; ++run) {
      auto start = std::chrono::steady_clock::now();
      auto r = io::import_drawio(xml);
      best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
      EXPECT_TRUE(r.report.dropped.empty());
    }
    return best;
  };
  double import_small = import_seconds(drawio(100)), import_large = import_seconds(drawio(800));
  EXPECT_LT(import_large, 24 * import_small + 0.01) << import_small << " s for 100, " << import_large << " s for 800";
}

// Removing what lines on lines hang from patches the text in steps, each a parse of it: a removal
// with a few things on its lines, alone or in a batch, costs time that grows with the text. (k
// things on one line cost k + 1 parses: planning them against one parse is a follow-up.)
TEST(Cost, RemovingWhatLinesOnLinesHangFromPatchesInLinearTime) {
  auto document = [](int n) {
    std::string model = "// Kept.\nmodel {\n";
    for (int i = 0; i < n; ++i) {
      const std::string k = std::to_string(i);
      model += "  a" + k + " = container\n  b" + k + " = container\n  l" + k + " = a" + k + " -> b" + k + "\n";
      model += "  c" + k + " = container on l" + k + "\n  n" + k + " = note\n  n" + k + " -> l" + k + "\n";
    }
    return model + "}\n";
  };
  const Operation one = op::RemoveElement{"a0"};
  const Operation batch = op::Batch{{op::RemoveElement{"a1"}, op::RemoveElement{"a2"}, op::RemoveElement{"a3"}}};
  auto seconds = [&](const std::string& source) {
    const ParseResult parsed = parse(source);
    double best = 1e9;
    for (int run = 0; run < 3; ++run) {
      auto start = std::chrono::steady_clock::now();
      for (const Operation* op : {&one, &batch}) {
        auto update = test::ok(update_source(source, *op, &parsed));
        EXPECT_TRUE(update.minimal);
      }
      best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
    }
    return best;
  };
  double small = seconds(document(40)), large = seconds(document(160));
  // Four times the lines: linear is about 4 times, quadratic about 16.
  EXPECT_LT(large, 10 * small + 0.01) << small << " s for 40, " << large << " s for 160";
}
