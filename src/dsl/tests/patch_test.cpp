// Port of packages/dsl/src/patch.test.ts (the example-based part; the property test is in
// patch_property_test.cpp).

#include "diadraw/dsl/patch.hpp"

#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/json.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/model/json.hpp"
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

// The model does not have the lines with an error, so written anew the text would lose them.
TEST(UpdateSource, AnEditThatAddsAnErrorBesideAnotherIsRefused)
{
    const std::string source = "// Shop\nmodel {\n  a = process // one\n  b = process\n"
                               "  zed -> b // no zed yet\n}\nview v {\n  note m \"M\" // why\n"
                               "  m -> cache // no cache yet\n  b -> memo // nor a memo\n}\n";
    const auto r = parse(source);
    for (const auto& [op, why] : {
             std::pair { Operation { op::RemoveElement { "b" } },
                 "while line 10 has an error: \"memo\" names no note" },
             std::pair { Operation { op::Batch {
                             { op::RemoveDecoration { "v", 0 }, op::RemoveElement { "a" } } } },
                 "while line 9 has an error: \"cache\" names no note" },
         }) {
        const auto update = update_source(source, op, &r);
        ASSERT_FALSE(update.ok()) << why;
        EXPECT_NE(update.error().message.find(why), std::string::npos) << update.error().message;
    }
    // One that no such line names goes, and nothing else does.
    const auto update = test::ok(update_source(source, op::RemoveElement { "a" }, &r));
    EXPECT_TRUE(update.minimal);
    std::string expected = source;
    expected.erase(expected.find("  a = process // one\n"), 21);
    EXPECT_EQ(update.source, expected);
}

TEST(UpdateSource, AnEditWithoutAPatchIsRefusedBesideAnError)
{
    const std::string source
        = "// Shop\nmodel {\n  a = process // one\n  zed -> a // no zed yet\n}\n";
    const auto r = parse(source);
    const auto update = update_source(source, op::AddGroup { { "G", "G", { } } }, &r);
    ASSERT_FALSE(update.ok());
    EXPECT_TRUE(has(update.error().message,
        "The text could not keep this edit while line 4 has an error: Unknown element \"zed\""))
        << update.error().message;
}

// The name of what is removed can be in the message of an error that is not in the way.
TEST(UpdateSource, ARefusalNamesTheErrorToMend)
{
    const std::string source = "model {\n  a = container\n  b = process\n  zed -> b\n}\nview v {\n"
                               "  note m \"M\" below a\n  m -> cache\n}\n";
    const auto r = parse(source);
    const auto update = update_source(source, op::RemoveElement { "a" }, &r);
    ASSERT_FALSE(update.ok());
    EXPECT_TRUE(has(update.error().message, "while line 8 has an error: \"cache\" names no note"))
        << update.error().message;
}

// What the text says once the name is there comes with it, and nothing is written but the edit.
TEST(UpdateSource, AnEditThatMendsALineKeepsIt)
{
    const std::string head = "// Shop\nmodel {\n  a = process // one\n  b = process\n";
    const std::string view = "}\nview v {\n  include * // all\n  note m \"M\"\n";
    for (const auto& [in_model, in_view] : {
             std::pair { "  zed -> b // waits\n", "" },
             std::pair { "  zed -> b\n  b -> zed \"back\" // waits\n", "  m -> zed // too\n" },
             std::pair { "", "  pin zed below a // waits\n" },
             std::pair { "", "  exclude zed // waits\n" },
             std::pair { "  c = process in zed // waits\n", "" },
             std::pair { "  c = process on zed // waits\n", "" },
             std::pair { "  s = scenario {\n    a -> b\n    zed -> b // waits\n  }\n", "" },
             std::pair { "", "}\nview w of zed { // waits\n" },
         }) {
        const std::string source = head + in_model + view + in_view + "}\n";
        const auto r = parse(source);
        ASSERT_GT(std::ranges::count(r.diagnostics, Severity::Error, &Diagnostic::severity), 0)
            << source;
        const auto update = test::ok(
            update_source(source, op::AddElement { make_element("zed", "process") }, &r));
        EXPECT_TRUE(update.minimal) << source;
        std::string expected = source;
        expected.insert(expected.find(view), "  zed = process\n");
        EXPECT_EQ(update.source, expected);
        EXPECT_EQ(print(update.model), print(parse(update.source).model));
        EXPECT_TRUE(update.model
            != test::apply_ok(r.model, op::AddElement { make_element("zed", "process") }))
            << source;
    }
}

// A line that comes to life takes an id or an index of those after it: a later step that goes by
// one would change the wrong line.
TEST(UpdateSource, AStepAfterALineIsMendedDoesNotTakeItForAnother)
{
    const std::string source
        = "// Shop\nmodel {\n  a = process\n  b = process\n  zed -> b // waits\n"
          "  a -> b // one\n}\nview v {\n  include *\n  pin zed below b // waits\n"
          "  pin a above b // two\n}\n";
    const auto r = parse(source);
    const op::AddElement add { make_element("zed", "process") };
    // What goes by a name is right.
    const auto pinned = test::ok(update_source(source,
        op::Batch { { add, op::AddHint { "v", PinHint { "b", Placement::RightOf, "a" }, { } } } },
        &r));
    EXPECT_TRUE(pinned.minimal);
    EXPECT_TRUE(has(pinned.source, "  pin a above b // two\n  pin b right of a\n"))
        << pinned.source;
    EXPECT_TRUE(has(pinned.source, "zed -> b // waits\n")) << pinned.source;
    for (const Operation& next : { Operation { op::RemoveHint { "v", 0 } },
             Operation { op::SetRelationshipLabel { "a->b", "x" } } }) {
        EXPECT_FALSE(update_source(source, op::Batch { { add, next } }, &r).ok());
        // The other way round, each is written before the lines come to life.
        const auto update = test::ok(update_source(source, op::Batch { { next, add } }, &r));
        EXPECT_TRUE(update.minimal);
        EXPECT_TRUE(has(update.source, "// waits\n  a -> b")) << update.source;
        EXPECT_TRUE(has(update.source, "  pin zed below b // waits\n")) << update.source;
    }
}

TEST(UpdateSource, RemovingAllThatAViewIncludesChangesOnlyItsLine)
{
    const std::string model = "// Shop\nmodel {\n  a = process // one\n  b = process\n}\n";
    const std::string scenario = "// Shop\nmodel {\n  a = process // one\n  b = process\n  s = "
                                 "scenario {\n    a -> a\n  }\n}\n";
    for (const auto& [head, before, after] : {
             std::tuple { model, "view v {\n  include b // just b\n}\n",
                 "view v {\n  include * // just b\n}\n" },
             std::tuple { model,
                 "view v { // v\n  include b\n  include b // twice\n  exclude b\n}\n",
                 "view v { // v\n  include *\n}\n" },
             std::tuple { model, "view v {\n  include a // a\n  include b // b\n}\n",
                 "view v {\n  include a // a\n}\n" },
             // A name with an error stays, as it is not `b`.
             std::tuple { model, "view v {\n  include a\n  exclude b zed // z\n}\n",
                 "view v {\n  include a\n  exclude zed // z\n}\n" },
             // A scenario's view without one shows the elements of its steps.
             std::tuple { scenario, "view v of s {\n  include b // b\n  autonumber // n\n}\n",
                 "view v of s {\n  autonumber // n\n}\n" },
         }) {
        const std::string source = head + before;
        const auto update = test::ok(update_source(source, op::RemoveElement { "b" }));
        EXPECT_TRUE(update.minimal) << source;
        std::string expected = head + after;
        expected.erase(expected.find("  b = process\n"), 14);
        EXPECT_EQ(update.source, expected);
    }
}

TEST(UpdateSource, RemovingWhatOthersNameChangesOnlyThem)
{
    const std::string source = R"(// Shop
model {
  a = process // one
  b = process // two
  g = process in b a // member
  a -> g "x" in b // line
  s = scenario "S" { // steps
    a -> b "one"
    a -> g "two"
  }
  t = scenario { // others
    a -> g // stays
  }
}
view v {
  include * // all
}
)";
    const auto update = test::ok(update_source(source, op::RemoveElement { "b" }));
    EXPECT_TRUE(update.minimal);
    EXPECT_EQ(update.source, R"(// Shop
model {
  a = process // one
  g = process in a // member
  a -> g "x" // line
  s = scenario "S" { // steps
    a -> g "two"
  }
  t = scenario { // others
    a -> g // stays
  }
}
view v {
  include * // all
}
)");
}

TEST(UpdateSource, StepsThatGoLeaveTheOthersAsWritten)
{
    const std::string source = R"(model {
  a = process
  b = process
  c = process
  s = scenario "S" { // steps
    // First.
    a   ->   c "one" // stays
    alt "ok" { // frame
      a -> b "two" // goes
      coregion over b { // goes
        c -> b // goes
        a -> b
      }
      /* Last. */ c -> a "three"
    }
    a -> zed // waits
    note "N" over b
  }
}
)";
    const auto r = parse(source);
    const auto update = test::ok(update_source(source, op::RemoveElement { "b" }, &r));
    EXPECT_TRUE(update.minimal);
    EXPECT_EQ(update.source, R"(model {
  a = process
  c = process
  s = scenario "S" { // steps
    // First.
    a   ->   c "one" // stays
    alt "ok" { // frame
      /* Last. */ c -> a "three"
    }
    a -> zed // waits
  }
}
)");
}

// The steps with an error are not in the model, so the scenario is not printed without them.
TEST(UpdateSource, AScenarioWithAnErrorIsNotPrintedAnew)
{
    const std::string source
        = "model {\n  a = process\n  b = process x\n  s = scenario {\n    a -> b\n"
          "    a -> zed // waits\n    a -> a\n  }\n}\n";
    const auto r = parse(source);
    Scenario turned = *r.model.scenarios.find("s");
    std::ranges::reverse(turned.steps);
    const auto update = update_source(source, op::ReplaceScenario { turned }, &r);
    ASSERT_FALSE(update.ok());
    // The scenario's own error is in the way, not the first of the text.
    EXPECT_TRUE(has(update.error().message, "while line 6 has an error: Unknown element \"zed\""))
        << update.error().message;
}

// An edit rewrites the lines that name what it is about, and what is wrong on one stays on it.
TEST(UpdateSource, ALineWithAnErrorKeepsItWhenWhatItNamesGoes)
{
    auto text = [](const std::string& in_model, const std::string& in_view) {
        return "model {\n  a = process\n  b = process\n  sys = system {\n    c = container\n  }\n"
            + in_model + "}\nview v {\n" + in_view + "}\n";
    };
    for (const auto& [gone, in_model, in_view] : {
             std::tuple { "b", "  g = process in b zed // member\n", "" },
             std::tuple { "b", "  a -> a in b zed // line\n", "" },
             std::tuple { "sys", "", "  include a sys.*\n" },
             std::tuple { "sys", "", "  include *\n  exclude a sys.*\n" },
             std::tuple { "sys", "", "  include sys.*\n" },
             std::tuple { "sys", "", "  include sys.** // all\n" },
             std::tuple { "sys", "", "  include *\n  align a b sys.* row\n" },
         }) {
        const std::string source = text(in_model, in_view);
        const auto r = parse(source);
        ASSERT_EQ(std::ranges::count(r.diagnostics, Severity::Error, &Diagnostic::severity), 1)
            << source;
        const auto update = update_source(source, op::RemoveElement { gone }, &r);
        if (update.ok()) {
            // Written, with the error where it was.
            EXPECT_TRUE(update->minimal) << source;
            EXPECT_EQ(std::ranges::count(
                          update->result.diagnostics, Severity::Error, &Diagnostic::severity),
                1)
                << update->source;
            EXPECT_FALSE(update->result.model.elements.contains(gone));
        } else {
            EXPECT_TRUE(has(update.error().message, " has an error: ")) << update.error().message;
        }
    }
    // Only the name goes from a list of names.
    const std::string source = text("", "  include b zed // waits\n");
    const auto update = test::ok(update_source(source, op::RemoveElement { "b" }));
    EXPECT_TRUE(has(update.source, "  include zed // waits\n")) << update.source;
}

// A line that says again what the edit takes away does not bring it back.
TEST(UpdateSource, WhatIsWrittenTwiceDoesNotComeBack)
{
    const std::string source = "model {\n  a = process // first\n  b = process\n"
                               "  a = process \"again\" // dup\n  r = a -> b // one\n"
                               "  r = b -> a // two\n}\nview v {\n  include *\n}\n";
    const auto r = parse(source);
    for (const Operation& op :
        { Operation { op::RemoveElement { "a" } }, Operation { op::RemoveRelationship { "r" } },
            Operation { op::ChangeElementId { "a", "q", { }, { }, { } } } }) {
        const auto update = update_source(source, op, &r);
        ASSERT_FALSE(update.ok()) << update->source;
        EXPECT_TRUE(has(update.error().message, "already exists")) << update.error().message;
    }
    const std::string notes
        = "model {\n  a = process\n}\nview v {\n  note m \"One\"\n  note m \"Two\"\n}\n";
    const auto n = parse(notes);
    ASSERT_EQ(n.model.views.find("v")->decorations.size(), 1U);
    const auto update = update_source(notes, op::RemoveDecoration { "v", 0 }, &n);
    ASSERT_FALSE(update.ok()) << update->source;
    EXPECT_TRUE(has(update.error().message, "Duplicate decoration")) << update.error().message;
}

// One error less elsewhere does not make up for a new one.
TEST(UpdateSource, AnErrorThatGoesDoesNotHideOneThatComes)
{
    const std::string source = "model {\n  a = container {\n    zed -> b\n  }\n  b = process\n}\n"
                               "view v {\n  note m \"M\" below a\n  m -> b\n  m -> a\n}\n";
    const auto r = parse(source);
    const auto removed = test::ok(update_source(source, op::RemoveElement { "a" }, &r));
    EXPECT_TRUE(removed.minimal);
    EXPECT_EQ(removed.source, "model {\n  b = process\n}\nview v {\n}\n");

    const std::string waits = "model {\n  a = container {\n    zed -> b\n  }\n  b = process\n}\n"
                              "view v {\n  note m \"M\" below a\n  m -> cache\n}\n";
    const auto w = parse(waits);
    const auto update = update_source(waits, op::RemoveElement { "a" }, &w);
    if (update.ok()) {
        EXPECT_TRUE(has(update->source, "  m -> cache\n")) << update->source;
        EXPECT_EQ(
            std::ranges::count(update->result.diagnostics, Severity::Error, &Diagnostic::severity),
            1);
    }
}

// A line with an error moves with the element it is in, and is the same line there.
TEST(UpdateSource, ALineWithAnErrorMovesWithItsBlock)
{
    const std::string source = "model {\n  a = container {\n    b = process\n"
                               "    b -> zed // waits\n  }\n  c = system {\n  }\n}\n";
    const auto r = parse(source);
    const auto update = test::ok(
        update_source(source, op::MoveElement { "a", ElementId("c"), { }, { }, { }, { } }, &r));
    EXPECT_TRUE(update.minimal);
    EXPECT_TRUE(has(update.source, "      b -> zed // waits\n")) << update.source;
}

// What an edit is about can lose its error: the edit replaces what is wrong.
TEST(UpdateSource, AnEditReplacesWhatIsWrongWithWhatItIsAbout)
{
    const std::string source = "model {\n  a = system\n  e = process on zed // z\n}\n";
    const auto r = parse(source);
    ASSERT_EQ(std::ranges::count(r.diagnostics, Severity::Error, &Diagnostic::severity), 1);
    Element e = *r.model.elements.find("e");
    e.on = "a";
    const auto update = test::ok(update_source(source, op::UpdateElement { e }, &r));
    EXPECT_TRUE(update.minimal);
    EXPECT_TRUE(has(update.source, "  e = process on a // z\n")) << update.source;
}

// The error about a missing `}` stands at the end of the text, wherever that is.
TEST(UpdateSource, ATextThatIsNotClosedTakesEdits)
{
    const std::string source = "model {\n  a = process // one\n  b = process\n";
    const auto r = parse(source);
    const auto update = test::ok(update_source(source, op::RemoveElement { "b" }, &r));
    EXPECT_TRUE(update.minimal);
    EXPECT_EQ(update.source, "model {\n  a = process // one\n");
    const std::string between = "model {\n  a = process // one\nview v {\n  include *\n}\n";
    const auto open = parse(between);
    const auto renamed = test::ok(update_source(between, op::RenameView { "v", "w" }, &open));
    EXPECT_TRUE(has(renamed.source, "view w {\n")) << renamed.source;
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

    Operation remove_both(const std::string& view = "v")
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

TEST(UpdateSource, RetitlesAScenarioAndLeavesTheRestOfItAsWritten)
{
    const std::string source = "model {\n  a = person\n  b = system\n"
                               "  hi  =  scenario /* c */ \"Hi\"   { // first\n"
                               "    a  ->  b   \"hi\" // wide\n\n    // later\n  }\n"
                               "  bare = scenario{\n    a -> b \"x\"\n  } // bare\n"
                               "  none = scenario\n}\n";
    const auto titled = [&](const std::string& id, const std::string& name) {
        Scenario s = *parse(source).model.scenarios.find(id);
        s.name = name;
        auto r = update(op::ReplaceScenario { std::move(s) }, source);
        EXPECT_TRUE(r.minimal);
        EXPECT_EQ(r.model.scenarios.find(id)->name, name);
        return r.source;
    };
    const auto with = [&](std::string_view was, std::string_view now) {
        std::string out = source;
        return out.replace(out.find(was), was.size(), now);
    };
    // Outside the macro: MSVC does not compile a raw string with `\"` in a macro's argument.
    const std::string retitled = with("\"Hi\"", R"("Say \"hi\"\nagain")");
    EXPECT_EQ(titled("hi", "Say \"hi\"\nagain"), retitled);
    // Its own name is the title of one that writes none.
    EXPECT_EQ(titled("hi", "hi"), with(" \"Hi\"", ""));
    EXPECT_EQ(titled("bare", "Bare one"), with("scenario{", "scenario \"Bare one\"{"));
    EXPECT_EQ(titled("none", "None"), with("none = scenario", "none = scenario \"None\""));
}

TEST(UpdateSource, RemovesAScenarioWithTheSpaceItLeaves)
{
    const std::string source = "// Top.\n\nview login of login {\n}\n\nmodel {\n  a = person\n"
                               "  b = system\n\n  login = scenario {\n    a -> b \"x\"\n  }\n\n"
                               "  a -> b\n}\n\n// Kept.\nview v {\n}\n\nview again of login {\n}\n";
    EXPECT_EQ(update(op::RemoveScenario { "login" }, source).source,
        "// Top.\n\nmodel {\n  a = person\n  b = system\n\n  a -> b\n}\n\n"
        "// Kept.\nview v {\n}\n");
}

TEST(UpdateSource, RemovesTheLastStatementsWithTheirBlankLines)
{
    for (const std::string br : { "\n", "\r\n" }) {
        const auto text = [&](std::string s) {
            for (std::size_t at = 0; (at = s.find('\n', at)) != std::string::npos;) {
                s.replace(at, 1, br);
                at += br.size();
            }
            return s;
        };
        const std::string source = text("model {\n  a = person\n\n  hi = scenario {\n    a -> a "
                                        "\"x\"\n  }\n}\n\nview v {\n}\n\nview one of hi {\n}\n\n\n"
                                        "view two of hi {\n}\n");
        EXPECT_EQ(update(op::RemoveScenario { "hi" }, source).source,
            text("model {\n  a = person\n}\n\nview v {\n}\n"));
        EXPECT_EQ(update(op::RemoveView { "v" }, source).source,
            text("model {\n  a = person\n\n  hi = scenario {\n    a -> a \"x\"\n  }\n}\n\n"
                 "view one of hi {\n}\n\n\nview two of hi {\n}\n"));
    }
}

TEST(UpdateSource, RefusesToRemoveAScenarioThatHoldsMoreThanTheModelReads)
{
    // Its `}` is missing, so it takes in the statement after it.
    const std::string open = "model {\n  a = person\n  hi = scenario {\n    a -> a \"x\"\n\n"
                             "  c = person // keep me\n}\n\nview w {\n  include *\n}\n";
    EXPECT_FALSE(update_source(open, op::RemoveScenario { "hi" }));
    // An error somewhere else is no reason.
    const std::string elsewhere = "model {\n  a = person\n  b = = person\n  hi = scenario {\n"
                                  "    a -> a \"x\"\n  }\n}\n";
    const auto removed = update_source(elsewhere, op::RemoveScenario { "hi" });
    ASSERT_TRUE(removed);
    EXPECT_TRUE(removed->minimal);
    EXPECT_EQ(removed->source, "model {\n  a = person\n  b = = person\n}\n");
}

TEST(UpdateSource, RefusesToRemoveAScenarioWithAViewThatTakesInWhatFollows)
{
    const std::string model
        = "model {\n  a = person\n  b = = person\n  hi = scenario {\n    a -> a \"x\"\n  }\n}\n\n";
    // The message names a line of the view, not line 3, the first with an error.
    for (const auto& [view, line] : std::vector<std::pair<std::string, std::string>> {
             { "view v of hi {\n  note n {\n\nview w {\n  include a\n}\n", "line 10 " },
             { "view v of hi {\n  include a\n\nfoo bar baz\nqux = 1\n", "line 12 " } }) {
        const auto refused = update_source(model + view, op::RemoveScenario { "hi" });
        ASSERT_FALSE(refused);
        EXPECT_NE(refused.error().message.find(line), std::string::npos) << refused.error().message;
    }
}

TEST(UpdateSource, RemovesAViewWithAnErrorAlongWithItsScenario)
{
    const std::string source = "model {\n  a = person\n  b = = person\n  hi = scenario {\n"
                               "    a -> a \"x\"\n  }\n}\n\n";
    for (const std::string line : { "include nosuch", "include .a.", "a -[x b", "note n { }" }) {
        const auto removed = update_source(
            source + "view v of hi {\n  " + line + "\n}\n", op::RemoveScenario { "hi" });
        ASSERT_TRUE(removed) << line;
        EXPECT_EQ(removed->source, "model {\n  a = person\n  b = = person\n}\n") << line;
    }
}

TEST(UpdateSource, RemovesAStyleWithItsBlankLineWhateverTheLineBreaks)
{
    EXPECT_EQ(update(op::RemoveStyleRule { 0 },
                  "model {\r\n}\r\n\r\nstyle person { bold true }\r\n\r\nview v {\r\n}\r\n")
                  .source,
        "model {\r\n}\r\n\r\nview v {\r\n}\r\n");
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

TEST(UpdateSource, ADecorationsNamesThatStayAreKeptAsWritten)
{
    const std::string source = "model {\n  shop = system {\n    api = container\n    db = "
                               "container\n    web = container\n  }\n}\n\nview v of shop {\n"
                               "  include *\n  note memo \"N\" right of api\n"
                               "  box \"B\" around api db\n  memo -> api\n}\n";
    const auto line = [&](std::size_t index, const Decoration& d) {
        const auto r = update(op::ReplaceDecoration { "v", index, d }, source);
        EXPECT_TRUE(r.minimal);
        std::size_t from = r.source.find("  include *\n") + 12;
        for (std::size_t i = 0; i < index; ++i) {
            from = r.source.find('\n', from) + 1;
        }
        return r.source.substr(from, r.source.find('\n', from) - from);
    };
    // Another side of the same element, and another element.
    Decoration note { DecorationKind::Note, "memo", "N", Placement::Below, "shop.api" };
    EXPECT_EQ(line(0, note), "  note memo \"N\" below api");
    note.reference = "shop.db";
    EXPECT_EQ(line(0, note), "  note memo \"N\" below shop.db");
    // One more in a box, and one fewer.
    Decoration box { DecorationKind::Box, std::nullopt, "B" };
    box.around = { "shop.api", "shop.db", "shop.web" };
    EXPECT_EQ(line(1, box), "  box \"B\" around api db shop.web");
    box.around = { "shop.db" };
    EXPECT_EQ(line(1, box), "  box \"B\" around db");
    // The ends of an arrow that gets a name.
    Decoration arrow { DecorationKind::Arrow, "see" };
    arrow.from = DecorationEnd { "memo", true };
    arrow.to = DecorationEnd { "shop.api", false };
    EXPECT_EQ(line(2, arrow), "  see = memo -> api");
}

TEST(UpdateSource, ADecorationsLookIsPatchedEntryByEntry)
{
    const auto patched = [](std::string_view look, const Style& style) {
        const auto r = update(
            [&] {
                Decoration note { DecorationKind::Note, "memo", "N", Placement::Below, "a" };
                note.style = style;
                return op::ReplaceDecoration { "v", 0, note };
            }(),
            "model {\n  a = process\n}\n\nview v {\n  include *\n  note memo \"N\" below a "
                + std::string(look) + "\n}\n");
        EXPECT_TRUE(r.minimal);
        const std::size_t from = r.source.find("below a") + 7;
        return std::string(trim(r.source.substr(from, r.source.rfind("\n}") - from)));
    };
    Style style;
    style.set("fill", "#fee2e2");
    style.set("bold", "1");
    constexpr std::string_view kLook = "{ // warm\n    fill \"#fff\" // paper\n    bold true\n  }";
    EXPECT_EQ(
        patched(kLook, style), "{ // warm\n    fill \"#fee2e2\" // paper\n    bold true\n  }");
    // A key more, and one fewer.
    style.set("opacity", "50");
    EXPECT_EQ(patched(kLook, style),
        "{ // warm\n    fill \"#fee2e2\" // paper\n    bold true\n    opacity 50\n  }");
    style.erase("bold");
    EXPECT_EQ(patched("{ fill \"#fff\"  bold true }", style), "{ fill \"#fee2e2\"  opacity 50 }");
    // Of a key said twice the last one counts; a line the note does not take stays as written.
    EXPECT_EQ(patched("{ fill \"#fff\" fill \"#eee\" }", style),
        "{ fill \"#fff\" fill \"#fee2e2\" opacity 50 }");
    EXPECT_EQ(
        patched("{\n    fill \"#fff\"\n    opasity 20 // later\n    // bold true\n  }", style),
        "{\n    fill \"#fee2e2\"\n    opasity 20 // later\n    // bold true\n    opacity 50\n  }");
    // The look goes with its last entry, but not a comment of its own.
    EXPECT_EQ(patched("{ fill \"#fff\" } // c", { }), "// c");
    EXPECT_EQ(patched("{\n    fill \"#fff\" // paper\n  }", { }), "");
    EXPECT_EQ(
        patched("{\n    fill \"#fff\"\n    // bold true\n  }", { }), "{\n    // bold true\n  }");
    EXPECT_EQ(patched("{ }", style), "{ fill \"#fee2e2\" opacity 50 }");
}

TEST(UpdateSource, AFontStyleInADecorationsLookIsPatchedWithBoldAndItalic)
{
    const auto patched = [](std::string_view look, const Style& style) {
        Decoration note { DecorationKind::Note, std::nullopt, "N", Placement::Below, "a" };
        note.style = style;
        const auto r = update(op::ReplaceDecoration { "v", 0, note },
            "model {\n  a = process\n}\n\nview v {\n  note \"N\" below a " + std::string(look)
                + "\n}\n");
        EXPECT_TRUE(r.minimal);
        const std::size_t from = r.source.find("below a") + 7;
        return std::string(trim(r.source.substr(from, r.source.rfind("\n}") - from)));
    };
    Style style;
    style.set("fill", "#eee");
    style.set("bold", "1");
    // `fontStyle 1` says bold: it stays while the font does.
    constexpr std::string_view kLook
        = "{\n    fill \"#fff\"\n    fontStyle 1 // heading\n    // no frame\n  }";
    EXPECT_EQ(patched(kLook, style),
        "{\n    fill \"#eee\"\n    fontStyle 1 // heading\n    // no frame\n  }");
    style.set("italic", "1");
    EXPECT_EQ(patched(kLook, style),
        "{\n    fill \"#eee\"\n    bold true\n    italic true // heading\n    // no frame\n  }");
    style.erase("bold");
    EXPECT_EQ(
        patched("{ fontStyle 5 bold true fill \"#fff\" }", style), "{ italic true fill \"#eee\" }");
    style.erase("italic");
    EXPECT_EQ(patched(kLook, style), "{\n    fill \"#eee\"\n    // no frame\n  }");
}

TEST(UpdateSource, ALookThatGrowsTooLongForItsLineTakesALineForEachKey)
{
    const std::string head
        = "  note memo \"A fairly long remark about this thing here\" right of a ";
    const auto source = [&](std::string_view look) {
        return "model {\n  a = process\n}\n\nview v {\n" + head + std::string(look) + "\n}\n";
    };
    Decoration note { DecorationKind::Note, "memo", "A fairly long remark about this thing here",
        Placement::RightOf, "a" };
    note.style = Style { };
    note.style->set("fill", "#ffffff");
    note.style->set("stroke", "#000000");
    note.style->set("dashed", "1");
    const op::ReplaceDecoration dash { "v", 0, note };
    EXPECT_EQ(update(dash, source("{ fill \"#ffffff\" stroke \"#000000\" } // c")).source,
        source("{\n    fill \"#ffffff\"\n    stroke \"#000000\"\n    dashed true\n  } // c"));
    // One long already stays on its line while no key is added.
    note.style->set("fill", "#eeeeee");
    note.style->erase("dashed");
    EXPECT_EQ(update(op::ReplaceDecoration { "v", 0, note },
                  source("{ fill \"#ffffff\" stroke \"#000000\" }"))
                  .source,
        source("{ fill \"#eeeeee\" stroke \"#000000\" }"));
    // A comment in it would be lost.
    EXPECT_EQ(update(dash, source("{ fill \"#ffffff\" /* c */ stroke \"#000000\" }")).source,
        source("{ fill \"#ffffff\" /* c */ stroke \"#000000\" dashed true }"));
}

TEST(UpdateSource, OnlyThePartOfADecorationThatChangesIsRewritten)
{
    const std::string source = R"(model {
  a = process
  b = process
  c = process
}

view v {
  include *
  note memo "N" // the text
    // why it is here
    right of a   // t1
    { fill "#fff" }
  x  =  memo->a{ dashed false } // t2
  box  frame /* PCI */ "B"  around a /* one */  b
}
)";
    const auto decorations = parse(source).model.views.find("v")->decorations;
    const auto edited
        = [&](std::size_t index, const auto& change,
              std::initializer_list<std::pair<std::string_view, std::string_view>> expected) {
              Decoration d = decorations[index];
              change(d);
              const auto r = update(op::ReplaceDecoration { "v", index, d }, source);
              EXPECT_TRUE(r.minimal);
              std::string text = source;
              for (const auto& [from, to] : expected) {
                  text.replace(text.find(from), from.size(), to);
              }
              EXPECT_EQ(r.source, text);
              EXPECT_EQ(apply_edits(source, r.edits), r.source);
          };
    edited(0, [](Decoration& d) { d.style->set("fill", "#eee"); }, { { "#fff", "#eee" } });
    edited(0, [](Decoration& d) { d.style.reset(); }, { { "    { fill \"#fff\" }\n", "" } });
    edited(0, [](Decoration& d) { d.text = "M"; }, { { "\"N\"", "\"M\"" } });
    edited(
        0, [](Decoration& d) { d.placement = Placement::Above; }, { { "right of a", "above a" } });
    edited(0,
        [](Decoration& d) {
            d.placement.reset();
            d.reference.reset();
        },
        { { "right of a   ", "" } });
    edited(0, [](Decoration& d) { d.name = "m"; }, { { "memo \"", "m \"" }, { "memo->", "m->" } });
    edited(1, [](Decoration& d) { d.name.reset(); }, { { "x  =  ", "" } });
    edited(1, [](Decoration& d) { d.name = "y"; }, { { "x  =", "y  =" } });
    edited(1, [](Decoration& d) { d.to->id = "b"; }, { { "->a", "->b" } });
    edited(1, [](Decoration& d) { d.style->set("dashed", "1"); }, { { "false", "true" } });
    edited(1, [](Decoration& d) { d.style.reset(); }, { { "{ dashed false }", "" } });
    edited(2, [](Decoration& d) { d.name.reset(); }, { { "  frame", "" } });
    edited(2, [](Decoration& d) { d.text.reset(); }, { { " \"B\"", "" } });
    edited(2,
        [](Decoration& d) {
            d.text.reset();
            d.name.reset();
            d.style = Style { };
            d.style->set("fill", "red");
        },
        { { "  frame", "" }, { " \"B\"", "" }, { "  b\n", "  b { fill red }\n" } });
    edited(2, [](Decoration& d) { d.around = { "b" }; }, { { "around a", "around" } });
    edited(2, [](Decoration& d) { d.around = { "a" }; }, { { "  b\n", "\n" } });
    edited(2, [](Decoration& d) { d.around = { "a", "b", "c" }; }, { { "  b\n", "  b c\n" } });
    edited(2, [](Decoration& d) { d.around = { "a", "c" }; }, { { "  b\n", " c\n" } });
    edited(2, [](Decoration& d) { d.around = { "c" }; }, { { "a /* one */  b", "c" } });
    edited(2, [](Decoration& d) { d.around = { "b", "a" }; },
        { { "around a", "around" }, { "  b\n", "  b a\n" } });
}

TEST(UpdateSource, ADecorationsSizeIsAPartOfItsLine)
{
    const std::string source = R"(model {
  a = process
}

view v {
  include *
  note "N"  right of  a /* beside */ // t1
  note "M" at 10, 20  /* wide */ size 200, 80 { bold true } // t2
}
)";
    const auto decorations = parse(source).model.views.find("v")->decorations;
    const auto edited
        = [&](std::size_t index, const auto& change, std::string_view from, std::string_view to) {
              Decoration d = decorations[index];
              change(d);
              const auto r = update(op::ReplaceDecoration { "v", index, d }, source);
              EXPECT_TRUE(r.minimal);
              std::string text = source;
              text.replace(text.find(from), from.size(), to);
              EXPECT_EQ(r.source, text);
          };
    const auto size = [](double width, double height) {
        return [=](Decoration& d) {
            d.width = width;
            d.height = height;
        };
    };
    edited(0, size(160, 60), "of  a", "of  a size 160, 60");
    edited(1, size(160, 60), "200, 80", "160, 60");
    edited(1, [](Decoration& d) { d.at = Point { 30, 40 }; }, "10, 20", "30, 40");
    edited(
        1,
        [](Decoration& d) {
            d.width.reset();
            d.height.reset();
        },
        " size 200, 80", "");
    edited(
        1,
        [](Decoration& d) {
            d.at.reset();
            d.placement = Placement::Below;
            d.reference = "a";
        },
        "at 10, 20", "below a");
}

// A size without its numbers ends with its word, not at the next statement.
TEST(UpdateSource, ASizeHalfTypedStaysOnItsLine)
{
    for (const std::string line : { "legend size", "note \"N\" size", "note \"N\" below a size 200",
             "text \"T\" at 1, 2 size 200,", "note \"N\" size 0, 80" }) {
        const std::string head = "model {\n  a = process\n}\n\nview v {\n  include *\n  ";
        const std::string tail = " // why\n\n  // next\n  note \"M\"\n}\n";
        const auto decorations = parse(head + line + tail).model.views.find("v")->decorations;
        ASSERT_EQ(decorations.size(), 2u) << line;
        Decoration sized = decorations[0];
        sized.width = 160;
        sized.height = 60;
        const auto r = update(op::ReplaceDecoration { "v", 0, sized }, head + line + tail);
        EXPECT_EQ(r.source, head + line.substr(0, line.find(" size")) + " size 160, 60" + tail);
        const std::string rest
            = head.substr(0, head.size() - 2) + tail.substr(tail.find("\n\n") + 1);
        EXPECT_EQ(update(op::RemoveDecoration { "v", 0 }, head + line + tail).source, rest) << line;
    }
    // With the element it is beside.
    const std::string source = "model {\n  a = process\n  b = process\n}\n\nview v {\n  include *\n"
                               "  note \"N\" below b size // why\n\n  // next\n  note \"M\"\n}\n";
    EXPECT_EQ(update(op::RemoveElement { "b" }, source).source,
        "model {\n  a = process\n}\n\nview v {\n  include *\n\n  // next\n  note \"M\"\n}\n");
}

// Whatever a decoration becomes, its line says that and nothing else.
TEST(UpdateSource, ADecorationBecomesAnyOther)
{
    for (const DecorationKind kind :
        { DecorationKind::Note, DecorationKind::Legend, DecorationKind::Box }) {
        const bool box = kind == DecorationKind::Box;
        std::vector<Decoration> shapes;
        for (int bits = 0; bits < 24; ++bits) {
            Decoration d { kind };
            if (kind == DecorationKind::Note) {
                d.text = "N";
            }
            if ((bits & 1) != 0) {
                d.name = "spacing"; // a word of the view's other statements
            }
            if ((bits & 2) != 0) {
                d.style = Style { };
                d.style->set("fill", "#fee");
            }
            const int place = bits / 8;
            if (box && place == 0) {
                d.around = { "a" };
            } else if (place == 1 && !box) {
                d.placement = Placement::LeftOf;
                d.reference = "a";
            } else if (place == 2 || box) {
                d.at = Point { 10, 20 };
            }
            if (((bits & 4) != 0 || box) && d.around.empty()) {
                d.width = 200;
                d.height = 80;
            }
            shapes.push_back(d);
        }
        for (const Decoration& before : shapes) {
            const std::string line = print_decoration(before);
            const std::string source
                = "model {\n  a = process\n}\n\nview v {\n  include *\n  // c\n  " + line
                + " // t\n  size a 200, 90\n}\n";
            for (const Decoration& after : shapes) {
                const auto r = update(op::ReplaceDecoration { "v", 0, after }, source);
                std::string expected = source;
                expected.replace(expected.find(line), line.size(), print_decoration(after));
                ASSERT_EQ(r.source, expected);
                ASSERT_TRUE(r.minimal);
            }
        }
    }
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

TEST(UpdateSource, IsJsonWithTheModelAndASessionsUpdateWithoutIt)
{
    const std::string before = "model {\n  a = process \"\u00c4\"\n  b = process\n}\n";
    const auto r = update(op::RenameElement { "b", "B" }, before);
    const Json whole = to_json(r, before);
    const Json session = session_update_json(r, before);
    ASSERT_TRUE(whole.get("model"));
    EXPECT_EQ(whole.get("model")->dump(), dd::to_json(r.model).dump());
    EXPECT_FALSE(session.get("model"));
    for (const char* key : { "source", "edits", "minimal", "diagnostics" }) {
        ASSERT_TRUE(session.get(key)) << key;
        EXPECT_EQ(session.get(key)->dump(), whole.get(key)->dump()) << key;
    }
    // Offsets count UTF-16 units: the letter before the edit is two bytes and one unit.
    ASSERT_EQ(r.edits.size(), 1u);
    EXPECT_EQ(session.get("edits")->as_array().front().get("from")->as_number(),
        static_cast<double>(r.edits.front().from - 1));
}

} // namespace patch_test
