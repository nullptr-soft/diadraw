// Port of packages/dsl/src/patch.test.ts (the example-based part; the property test is in
// patch_property_test.cpp).

#include "diadraw/dsl/patch.hpp"

#include "diadraw/dsl/print.hpp"
#include "helpers.hpp"

namespace patch_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    const std::string kSource = R"(// Shop, C4 container level
model {
  customer = person "Customer"   // the buyer
  shop = system "Shop" {
    web = container "Web app" classifier "React"
    db  = database "Orders DB" classifier "Postgres"
  }
  /* traffic */
  customer -> shop.web "places order"
  shop.web -> shop.db "writes"
}

view checkout of shop {
  include *
  layout layered direction right
  pin db below web    // written by a canvas drag
}

view everything { include customer shop }
)";

    SourceUpdate update(const Operation& op, const std::string& source = kSource)
    {
        auto r = update_source(source, op);
        if (!r.ok()) {
            dd::test::stop(r.error().message);
        }
        for (const auto& d : r->result.diagnostics) {
            EXPECT_TRUE(d.severity != Severity::Error) << d.message;
        }
        EXPECT_TRUE(print(r->result.model) == print(r->model));
        return std::move(*r);
    }

    bool has(const std::string& s, const std::string& part)
    {
        return s.find(part) != std::string::npos;
    }

} // namespace

TEST(ApplyEdits, WritesEachInItsPlaceInAnyOrder)
{
    const std::string text = "0123456789";
    EXPECT_EQ(apply_edits(text, { }), text);
    EXPECT_EQ(apply_edits(text, { { 8, 10, "" }, { 0, 1, "abc" }, { 4, 4, "-" } }), "abc123-4567");
    // Of two at one place, the one listed last is written first.
    EXPECT_EQ(apply_edits(text, { { 2, 2, "A" }, { 2, 2, "B" } }), "01BA23456789");
    EXPECT_EQ(apply_edits(text, { { 2, 4, "R" }, { 2, 2, "I" } }), "01IR456789");
    EXPECT_EQ(apply_edits(text, { { 2, 2, "I" }, { 2, 4, "R" } }), "01RI456789");
}

TEST(UpdateSource, RenamesByReplacingOnlyTheLabel)
{
    auto r = update(op::RenameElement { "shop.web", "Storefront" });
    EXPECT_TRUE(r.minimal);
    auto at = static_cast<std::uint32_t>(kSource.find("\"Web app\""));
    EXPECT_TRUE((r.edits == std::vector<TextEdit> { { at, at + 9, "\"Storefront\"" } }));
}

TEST(UpdateSource, AddsALabelWhenRenamingAnElementWithoutOne)
{
    auto r = update(op::RenameElement { "a", "Alpha" }, "model {\n  a = process  // keep\n}\n");
    EXPECT_TRUE((r.source == "model {\n  a = process \"Alpha\"  // keep\n}\n"));
}

TEST(UpdateSource, AddsTopLevelAndNestedElementsAtTheRightIndentation)
{
    auto r = update(op::AddElement { make_element("mail", "system", "Mail") });
    EXPECT_TRUE(r.minimal);
    EXPECT_TRUE(has(r.source, "  shop.web -> shop.db \"writes\"\n  mail = system \"Mail\"\n}"));
    r = update(op::AddElement { make_element("shop.cache", "container", "Cache", "shop") });
    EXPECT_TRUE(has(r.source,
        "    db  = database \"Orders DB\" classifier \"Postgres\"\n    cache = container "
        "\"Cache\"\n  }"));
}

TEST(UpdateSource, OpensABodyWhenAddingTheFirstChild)
{
    auto r = update(op::AddElement { make_element("customer.app", "port", "App", "customer") });
    EXPECT_TRUE(r.minimal);
    EXPECT_TRUE((has(
        r.source, "customer = person \"Customer\" {\n    app = port \"App\"\n  }   // the buyer")));
}

TEST(UpdateSource, RemovesAnElementWithItsRelationshipsAndHintsKeepingComments)
{
    auto r = update(op::RemoveElement { "shop.db" });
    EXPECT_TRUE(r.minimal);
    EXPECT_FALSE(has(r.source, "Orders DB"));
    EXPECT_FALSE(has(r.source, "writes"));
    EXPECT_FALSE(has(r.source, "pin db"));
    EXPECT_TRUE(has(r.source, "// the buyer"));
    EXPECT_TRUE(has(r.source, "/* traffic */"));
    EXPECT_TRUE(has(r.source, "// Shop, C4 container level"));
}

TEST(UpdateSource, RemovesAViewScopedToARemovedElementAndDropsSelectors)
{
    auto r = update(op::RemoveElement { "shop" });
    EXPECT_TRUE(r.minimal);
    EXPECT_FALSE(has(r.source, "view checkout"));
    EXPECT_TRUE((has(r.source, "view everything { include customer }")));
}

TEST(UpdateSource, AddsAndRemovesRelationships)
{
    auto rel = make_relationship(
        relationship_id({ "customer" }, { "shop.db" }), { "customer" }, { "shop.db" }, "reads");
    auto r = update(op::AddRelationship { rel });
    EXPECT_TRUE(r.minimal);
    EXPECT_TRUE(has(r.source, "  customer -> shop.db \"reads\"\n}"));
    r = update(op::RemoveRelationship { "shop.web->shop.db" });
    EXPECT_FALSE(has(r.source, "writes"));
    EXPECT_TRUE(r.edits.size() == 1);
}

TEST(UpdateSource, SetsChangesAndClearsRelationshipLabels)
{
    auto r = update(op::SetRelationshipLabel { "customer->shop.web", "buys" });
    EXPECT_TRUE(has(r.source, "customer -> shop.web \"buys\""));
    r = update(op::SetRelationshipLabel { "customer->shop.web", std::nullopt });
    EXPECT_TRUE(has(r.source, "  customer -> shop.web\n"));
}

TEST(UpdateSource, WritesHintsAndLayoutIntoTheView)
{
    auto r = update(
        op::AddHint { "checkout", AlignHint { { "shop.web", "shop.db" }, Axis::Vertical }, { } });
    EXPECT_TRUE(r.minimal);
    EXPECT_TRUE(has(r.source,
        "  pin db below web    // written by a canvas drag\n  align shop.web shop.db "
        "vertically\n}"));
    r = update(op::RemoveHint { "checkout", 0 });
    EXPECT_FALSE(has(r.source, "pin db"));
    // The defaults are not written: a layout that is all defaults takes its line away.
    r = update(op::SetLayout { "checkout", { "layered", Direction::Down, { } } });
    EXPECT_FALSE(has(r.source, "layout")) << r.source;
    r = update(op::SetLayout { "checkout", { "tree", Direction::Down, 40.0 } });
    EXPECT_TRUE(has(r.source, "  layout tree spacing 40\n")) << r.source;
    r = update(op::SetLayout { "everything", { "layered", Direction::Up, { } } });
    // A one-line body takes a second statement on a line of its own; the default layered
    // direction is not written.
    EXPECT_TRUE(
        (has(r.source, "view everything {\n  include customer shop\n  layout direction up\n}")))
        << r.source;
    r = update(op::SetLayout { "everything", { "layered", Direction::Down, { } } });
    EXPECT_TRUE((has(r.source, "view everything { include customer shop }"))) << r.source;
    // A body over several lines whose `}` ends the last statement's line keeps its text, and the
    // `}` moves to a line of its own.
    r = update(op::SetLayout { "v", { "layered", Direction::Up, { } } },
        "model {\n  a = process\n  b = process\n}\nview v {\n  include a\n  exclude b }\n");
    EXPECT_EQ(r.source,
        "model {\n  a = process\n  b = process\n}\nview v {\n  include a\n  exclude b\n  layout "
        "direction up\n}\n");
}

TEST(UpdateSource, AddsAndRemovesViews)
{
    View extra = make_view("extra");
    extra.include = { "customer" };
    auto r = update(op::AddView { extra });
    EXPECT_TRUE(r.source.size() >= 34);
    EXPECT_TRUE((r.source.substr(r.source.size() - 34) == "view extra {\n  include customer\n}\n"));
    r = update(op::RemoveView { "everything" });
    EXPECT_FALSE(has(r.source, "view everything"));
}

TEST(UpdateSource, RenamesAViewInPlace)
{
    auto r = update(op::RenameView { "checkout", "orders" });
    EXPECT_TRUE(r.minimal);
    ASSERT_TRUE(r.edits.size() == 1);
    EXPECT_TRUE(has(r.source, "view orders of shop {\n  include *\n"));
    EXPECT_TRUE(has(r.source, "pin db below web    // written by a canvas drag"));
    EXPECT_TRUE(
        (r.result.model.views.keys() == std::vector<std::string> { "orders", "everything" }));
}

TEST(UpdateSource, AppliesBatchesAndCreatesAModelBlockWhenThereIsNone)
{
    auto r = update(op::Batch { { op::AddElement { make_element("a", "process") },
                        op::AddElement { make_element("b", "process") },
                        op::AddRelationship { make_relationship("a->b", { "a" }, { "b" }) } } },
        "// empty\n");
    EXPECT_TRUE(r.minimal);
    EXPECT_TRUE((r.source == "model {\n  a = process\n  b = process\n  a -> b\n}\n\n// empty\n"));
}

TEST(UpdateSource, FallsBackToReprintingWhenAPatchCannotExpressTheChange)
{
    auto r = update(op::AddGroup { { "G", "G", { } } }, "model {\n  a = process\n}\n");
    EXPECT_FALSE(r.minimal);
}

// The text has no exponents (`1e+21`), so a very big or very small number is written out in digits.
TEST(UpdateSource, WritesNumbersWithoutAnExponent)
{
    const std::string source = "model {\n  a = system\n  b = system\n  l = a -> b\n}\n\n"
                               "view v {\n  include *  // all\n}\n";
    for (const double d : { 1e21, -1e300, 1e-7, 5.551115123125783e-17 }) {
        const RouteHint route { "l", { { d, 1 } }, Point { d, 0 }, std::nullopt };
        const auto r = test::ok(update_source(source,
            op::Batch { { op::AddHint { "v", PinAtHint { "a", d, 0, { }, { } }, { } },
                op::AddHint { "v", route, { } } } }));
        EXPECT_TRUE(r.minimal) << d;
        const auto& hints = r.result.model.views.find("v")->hints;
        ASSERT_EQ(hints.size(), 2u) << r.source;
        EXPECT_EQ(std::get<PinAtHint>(hints[0]).x, d) << r.source;
        EXPECT_EQ(std::get<RouteHint>(hints[1]), route) << r.source;
    }
}

// A model read from JSON may hold what no text says: an element without an id or in a group that is
// not there, and groups in a circle or in one that is not there.
TEST(Print, EndsForAModelNoTextSays)
{
    Model model
        = parse("model {\n  a = system\n  log_in = scenario \"Log in\" {\n    a -> a \"b\"\n"
                "  }\n}\n")
              .model;
    const auto add = [&](const std::string& id, std::optional<std::string> group) {
        Element e = *model.elements.find("a");
        e.id = e.name = id;
        e.group = std::move(group);
        model.elements.set(id, e);
    };
    add("", std::nullopt);
    add("b", "one");
    add("c", "two");
    add("d", "sub");
    add("e", "ghost");
    model.groups.set("one", Group { "one", "One", "two" });
    model.groups.set("two", Group { "two", "Two", "one" });
    model.groups.set("sub", Group { "sub", "Sub", "lost" });
    model.groups.set("lost", Group { "lost", "Lost", "nowhere" });
    const std::string text = print(model);
    EXPECT_NE(text.find("  e = system\n  group \"Lost\" {\n    group \"Sub\" {\n      d = system\n"
                        "    }\n  }\n  group \"One\" {\n    b = system\n    group \"Two\" {\n"
                        "      c = system\n    }\n  }\n"),
        std::string::npos)
        << text;
    const auto scenario = text.find("scenario \"Log in\"");
    ASSERT_NE(scenario, std::string::npos) << text;
    EXPECT_EQ(text.find("scenario", scenario + 1), std::string::npos) << text;
}

TEST(UpdateSource, RejectsInvalidOperations)
{
    EXPECT_FALSE((update_source(kSource, op::RemoveElement { "nope" }).ok()));
}

TEST(UpdateSource, PatchesAddingAndRemovingAUseInPlace)
{
    const std::string src
        = "// Libraries first.\nimport \"c4\"\nimport \"aws-icons@^2.1\" as aws\n\nmodel {\n}\n";
    auto added = update(op::UseLibrary { { "plantuml-gcp", "^1", "gcp" }, { } }, src);
    EXPECT_TRUE(added.minimal);
    EXPECT_TRUE(
        has(added.source, "import \"aws-icons@^2.1\" as aws\nimport \"plantuml-gcp@^1\" as gcp\n"));
    auto removed = update(op::UnuseLibrary { "aws" }, added.source);
    EXPECT_TRUE(removed.minimal);
    EXPECT_TRUE(removed.model.libraries->size() == 2);
    auto first = update(op::UseLibrary { { "c4", "*", "c4" }, { } }, "model {\n}\n");
    EXPECT_TRUE((first.source == "import \"c4\"\n\nmodel {\n}\n"));
}

TEST(Patch, DiffEditNeverSplitsAUTF8Character)
{
    // "é" is C3 A9 and "è" is C3 A8: they share their first byte.
    auto edits = diff_edit("a\xC3\xA9z", "a\xC3\xA8z");
    ASSERT_TRUE(edits.size() == 1);
    EXPECT_TRUE(edits[0].from == 1);
    EXPECT_TRUE(edits[0].to == 3);
    EXPECT_TRUE(edits[0].insert == "\xC3\xA8");
}

// ── Runs of hint steps, as a group move makes them ──

namespace {

    const char* const kHints = R"(model {
  a = process "A"
  b = process "B"
  c = process "C"
}

view v {
  include *
  pin b below a
  pin c below b
}

view w { include * }
)";

    Operation remove_both(std::string view = "v")
    {
        return op::Batch { { op::RemoveHint { view, 1 }, op::RemoveHint { view, 0 } } };
    }

} // namespace

TEST(UpdateSource, RemovingNeighbouringHintsTakesTheirLines)
{
    auto r = update(remove_both(), kHints);
    EXPECT_TRUE(r.minimal);
    EXPECT_TRUE(has(r.source, "view v {\n  include *\n}\n")) << r.source;
}

namespace {

    /// kHints with view v's body replaced.
    std::string with_body(const std::string& body)
    {
        std::string source = kHints;
        const std::string from = "  include *\n  pin b below a\n  pin c below b\n";
        source.replace(source.find(from), from.size(), body);
        return source;
    }

} // namespace

TEST(UpdateSource, RemovingHintsKeepsTheLinesBetweenThem)
{
    auto r = update(remove_both(),
        with_body("  include *\n  pin b below a\n  pin c below b // gone\n  pin a below c\n"));
    EXPECT_TRUE(r.minimal);
    EXPECT_TRUE(has(r.source, "view v {\n  include *\n  pin a below c\n}\n")) << r.source;
}

TEST(UpdateSource, HintsAppendedTogetherKeepTheirOrder)
{
    auto add = [](std::string view, std::string element, double x) {
        return op::AddHint { std::move(view),
            PinAtHint { std::move(element), x, 0, std::nullopt, std::nullopt }, std::nullopt };
    };
    auto r = update(
        op::Batch { { add("v", "a", 1), add("v", "b", 2), add("w", "a", 3), add("w", "c", 4) } },
        kHints);
    EXPECT_TRUE(r.minimal);
    EXPECT_TRUE(
        has(r.source, "  pin b below a\n  pin c below b\n  pin a at 1, 0\n  pin b at 2, 0\n}\n"))
        << r.source;
    EXPECT_TRUE(has(r.source, "view w {\n  include *\n  pin a at 3, 0\n  pin c at 4, 0\n}\n"))
        << r.source;
}

namespace {

    const std::string kScenario = R"(model {
  a = person
  shop = system {
    b = container
    buy = scenario "Buy" {
      a -> b "order"
    }
  }
  hi = scenario {
    a -> shop.b "hi"
  }
}

view h of hi {
  layout sequence
}

view all { include * }
)";

} // namespace

TEST(UpdateSource, RewritesAScenarioInPlaceAtItsIndentation)
{
    Scenario buy = *parse(kScenario).model.scenarios.find("shop.buy");
    buy.name = "Purchase";
    buy.steps.push_back(SequenceMessage {
        .from = "shop.b", .to = "a", .label = "ok", .style = MessageStyle::Reply });
    auto r = update(op::ReplaceScenario { buy }, kScenario);
    EXPECT_TRUE(r.minimal);
    // Its steps name elements as seen from inside `shop`, where they are read back.
    EXPECT_TRUE(has(r.source,
        "    buy = scenario \"Purchase\" {\n      a -> b \"order\"\n      b --> a \"ok\"\n    }\n"))
        << r.source;
    EXPECT_TRUE(r.model.scenarios.find("shop.buy")->steps == buy.steps);
    EXPECT_TRUE(has(r.source, "  hi = scenario {\n    a -> shop.b \"hi\"\n  }\n"));
}

TEST(UpdateSource, RemovesAScenarioWithTheViewsThatDrawIt)
{
    auto r = update(op::RemoveScenario { "hi" }, kScenario);
    EXPECT_TRUE(r.minimal);
    EXPECT_FALSE(has(r.source, "hi"));
    EXPECT_TRUE(has(r.source, "view all"));
    EXPECT_TRUE(r.model.scenarios.contains("shop.buy"));
}

TEST(UpdateSource, AddsATopLevelScenarioToTheModelBlock)
{
    Scenario s { "pay", "Pay",
        { SequenceMessage {
            .from = "a", .to = "shop.b", .label = "pay", .style = MessageStyle::Sync } } };
    auto r = update(op::AddScenario { s }, kScenario);
    EXPECT_TRUE(r.minimal);
    EXPECT_TRUE(has(r.source, "  pay = scenario \"Pay\" {\n    a -> shop.b \"pay\"\n  }\n}\n"))
        << r.source;
}

TEST(UpdateSource, RemovingAnElementTakesTheScenariosDeclaredInIt)
{
    auto r = update(op::RemoveElement { "shop" }, R"(model {
  a = person
  shop = system {
    b = container
    buy = scenario { b -> b "self" }
  }
}

view b of shop.buy {
}

view all { include * }
)");
    EXPECT_FALSE(has(r.source, "buy"));
    EXPECT_TRUE(r.model.scenarios.empty());
    EXPECT_TRUE(r.model.views.contains("all"));
}

constexpr const char* kNotes = R"(model {
  a = process "A"
}

view v {
  include *
  // the cache
  note memo "Cached" below a { // warm
    fill "#fee2e2"
  }
  text "Title"
}
)";

TEST(UpdateSource, RemovesMovesAndAddsADecorationInPlace)
{
    auto removed = update(op::RemoveDecoration { "v", 1 }, kNotes);
    EXPECT_TRUE(removed.minimal);
    EXPECT_EQ(removed.source, R"(model {
  a = process "A"
}

view v {
  include *
  // the cache
  note memo "Cached" below a { // warm
    fill "#fee2e2"
  }
}
)");
    // Moved, its anchor is rewritten and its look stays as written, comment and all.
    Decoration pinned { DecorationKind::Note, "memo", "Cached" };
    pinned.at = Point { 120, -40 };
    pinned.style = Style { };
    pinned.style->set("fill", "#fee2e2");
    auto moved = update(op::ReplaceDecoration { "v", 0, pinned }, kNotes);
    EXPECT_TRUE(moved.minimal);
    EXPECT_EQ(moved.source, R"(model {
  a = process "A"
}

view v {
  include *
  // the cache
  note memo "Cached" at 120, -40 { // warm
    fill "#fee2e2"
  }
  text "Title"
}
)");
    // A new look is written whole.
    Decoration plain { DecorationKind::Text, std::nullopt, "Title" };
    plain.at = Point { 0, 0 };
    auto text = update(op::ReplaceDecoration { "v", 1, plain }, kNotes);
    EXPECT_TRUE(text.minimal);
    EXPECT_NE(text.source.find("\n  text \"Title\" at 0, 0\n}"), std::string::npos) << text.source;
    // Added before another, on a line of its own; at the end, last in the view.
    auto first
        = update(op::AddDecoration { "v", Decoration { DecorationKind::Legend }, 1 }, kNotes);
    EXPECT_TRUE(first.minimal);
    EXPECT_NE(first.source.find("  }\n  legend\n  text \"Title\"\n}"), std::string::npos)
        << first.source;
    auto last
        = update(op::AddDecoration { "v", Decoration { DecorationKind::Legend }, { } }, kNotes);
    EXPECT_TRUE(last.minimal);
    EXPECT_NE(last.source.find("  text \"Title\"\n  legend\n}"), std::string::npos) << last.source;
}

TEST(UpdateSource, RemovesSeveralDecorationsAgainstOneParse)
{
    auto removed = update(
        op::Batch { { op::RemoveDecoration { "v", 1 }, op::RemoveDecoration { "v", 0 } } }, kNotes);
    EXPECT_TRUE(removed.minimal);
    EXPECT_EQ(removed.source,
        "model {\n  a = process \"A\"\n}\n\nview v {\n  include *\n  // the cache\n}\n");
}

TEST(UpdateSource, ADecorationsAnchorThatStaysIsKeptAsWritten)
{
    const std::string source
        = "model {\n  shop = system {\n    db = container\n  }\n}\n\nview v of shop {\n  include "
          "*\n"
          "  note memo \"Old\" below db { fill \"#fee\" }\n  box \"B\" around db\n}\n";
    Decoration note { DecorationKind::Note, "memo", "New", Placement::Below, "shop.db" };
    note.style = Style { };
    note.style->set("fill", "#fee");
    auto text = update(op::ReplaceDecoration { "v", 0, note }, source);
    EXPECT_TRUE(text.minimal);
    EXPECT_NE(
        text.source.find("  note memo \"New\" below db { fill \"#fee\" }\n"), std::string::npos)
        << text.source;
    // A new look is written after it.
    note.style->set("fill", "#eef");
    auto look = update(op::ReplaceDecoration { "v", 0, note }, source);
    EXPECT_NE(
        look.source.find("  note memo \"New\" below db { fill \"#eef\" }\n"), std::string::npos)
        << look.source;
    Decoration box { DecorationKind::Box, "frame", "B" };
    box.around = { "shop.db" };
    auto named = update(op::ReplaceDecoration { "v", 1, box }, source);
    EXPECT_NE(named.source.find("  box frame \"B\" around db\n"), std::string::npos)
        << named.source;
}

TEST(UpdateSource, ADecorationAddedBeforeAnotherGoesAboveItsComments)
{
    auto added
        = update(op::AddDecoration { "v", Decoration { DecorationKind::Legend }, 0 }, kNotes);
    EXPECT_TRUE(added.minimal);
    EXPECT_NE(
        added.source.find("  include *\n  legend\n  // the cache\n  note memo"), std::string::npos)
        << added.source;
}

TEST(UpdateSource, RemovesAnEmptyGroupBlockWithItsComments)
{
    auto empty
        = update(op::RemoveGroup { "G" }, "// top\nmodel {\n  a = process\n  group \"G\" { }\n}\n");
    EXPECT_TRUE(empty.minimal);
    EXPECT_EQ(empty.source, "// top\nmodel {\n  a = process\n}\n");
    // Comments in the block describe it, so they go with it; the one at the top stays.
    auto commented = update(op::RemoveGroup { "G" },
        "// top\nmodel {\n  a = process\n  group \"G\" { // the backend\n    // later\n  }\n}\n");
    EXPECT_TRUE(commented.minimal);
    EXPECT_EQ(commented.source, "// top\nmodel {\n  a = process\n}\n");
    auto block = update(op::RemoveGroup { "G" },
        "// top\nmodel {\n  a = process\n  group \"G\" {\n    /* note */\n  }\n}\n");
    EXPECT_TRUE(block.minimal);
    EXPECT_EQ(block.source, "// top\nmodel {\n  a = process\n}\n");
    // A comment after its closing brace is on its lines, so it goes too.
    auto after = update(
        op::RemoveGroup { "G" }, "model {\n  a = process\n  group \"G\" { } // end G\n}\n");
    EXPECT_TRUE(after.minimal);
    EXPECT_EQ(after.source, "model {\n  a = process\n}\n");
    // In an element's body, by its id there.
    auto nested = update(op::RemoveGroup { "s/G" },
        "model {\n  s = system {\n    a = process\n    group \"G\" {\n    }\n  }\n}\n");
    EXPECT_TRUE(nested.minimal);
    EXPECT_EQ(nested.source, "model {\n  s = system {\n    a = process\n  }\n}\n");
}

} // namespace patch_test
