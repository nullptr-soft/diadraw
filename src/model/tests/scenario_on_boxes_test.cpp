// A view of a scenario with a box layout: the participants as boxes, each message a numbered line
// (views_dynamic.cpp), as C4's dynamic diagrams draw an interaction.

#include <gtest/gtest.h>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/model/views.hpp"
#include "helpers.hpp"

namespace scenario_on_boxes_test {

using namespace dd;

namespace {

    using Ids = std::vector<std::string>;

    constexpr std::string_view kModel = R"(model {
  user = person "User"
  bank = system "Bank" {
    spa = container "SPA"
    api = container "API" {
      signin = component "Sign In"
      security = component "Security"
    }
    db = database "Database"
  }
  other = system "Other"
  user -> bank.spa "Uses"
  bank.spa -> bank.api "Calls"
  login = scenario "Log in" {
    user -> bank.spa "Enters credentials"
    bank.spa -> bank.api.signin "Submits credentials"
    alt "valid" {
      bank.api.signin -> bank.api.security "Checks"
      bank.api.security ->> bank.db "Reads"
    } else "invalid" {
      bank.api.signin --> bank.spa "Error"
    }
    note "logged" over bank.api.signin
    bank.api.signin --> bank.spa "Token"
  }
}
)";

    Model model_with(std::string_view view)
    {
        return test::parsed_model(std::string(kModel) + std::string(view));
    }

    Ids labels(const ResolvedView& r)
    {
        Ids out;
        for (const auto& line : r.relationships) {
            out.push_back(line.label.value_or(""));
        }
        return out;
    }

    Ids ids(const ResolvedView& r)
    {
        Ids out;
        for (const auto& line : r.relationships) {
            out.push_back(line.id);
        }
        return out;
    }

} // namespace

TEST(ScenarioOnBoxes, EachMessageIsANumberedLineAndFramesNumberUnderTheirStep)
{
    Model m = model_with("view d of login {\n  layout layered\n}\n");
    ResolvedView r = test::ok(resolve_view(m, "d"));
    EXPECT_FALSE(r.sequence.has_value());
    EXPECT_EQ(labels(r),
        (Ids { "1. Enters credentials", "2. Submits credentials", "3.1 Checks", "3.2 Reads",
            "3.3 Error", "4. Token" }));
    EXPECT_EQ(
        ids(r), (Ids { "login#1", "login#2", "login#3.1", "login#3.2", "login#3.3", "login#4" }));
    for (const auto& line : r.relationships) {
        EXPECT_TRUE(line.implied) << line.id;
    }
    // The model's own lines are not drawn: only the steps.
    EXPECT_EQ(r.relationships.size(), 6u);
}

TEST(ScenarioOnBoxes, TheParticipantsAreTheBoxes)
{
    Model m = model_with("view d of login {\n  layout layered\n}\n");
    ResolvedView r = test::ok(resolve_view(m, "d"));
    EXPECT_EQ(test::element_ids(r),
        (Ids { "user", "bank.spa", "bank.api.signin", "bank.api.security", "bank.db" }));
}

TEST(ScenarioOnBoxes, AnAsyncMessageIsAnAsyncLineAndTheThemeDrawsEveryLine)
{
    Model m = model_with("view d of login {\n  layout layered\n}\n");
    ResolvedView r = test::ok(resolve_view(m, "d"));
    ASSERT_EQ(r.relationships.size(), 6u);
    EXPECT_EQ(r.relationships[3].kind, std::optional<std::string>("async")); // ->>
    for (const auto& line : r.relationships) {
        EXPECT_FALSE(line.style.has_value()) << line.id;
    }
    EXPECT_FALSE(r.relationships[4].kind.has_value()); // a reply is a plain line
}

TEST(ScenarioOnBoxes, AnExcludedParticipantsMessagesGoToItsDrawnParentOrAreLeftOut)
{
    // The signing in and security components are excluded, and their parent is not drawn: their
    // messages are left out and the others keep their numbers.
    auto parsed = dsl::parse(std::string(kModel)
        + "view d of login {\n  exclude bank.api.signin bank.api.security\n  layout layered\n}\n");
    // The view names each message it draws no line for, and the end it does not draw.
    EXPECT_EQ(test::warnings(parsed),
        (Ids { "Message 2 \"Submits credentials\" (from bank.spa to bank.api.signin) has no line: "
               "the view draws neither "
               "\"bank.api.signin\" nor anything round it",
            "Message 3.1 \"Checks\" (from bank.api.signin to bank.api.security) has no line: the "
            "view draws neither "
            "\"bank.api.signin\" nor anything round it",
            "Message 3.2 \"Reads\" (from bank.api.security to bank.db) has no line: the view draws "
            "neither "
            "\"bank.api.security\" nor anything round it",
            "Message 3.3 \"Error\" (from bank.api.signin to bank.spa) has no line: the view draws "
            "neither "
            "\"bank.api.signin\" nor anything round it",
            "Message 4 \"Token\" (from bank.api.signin to bank.spa) has no line: the view draws "
            "neither "
            "\"bank.api.signin\" nor anything round it" }));
    const Model& m = parsed.model;
    ResolvedView r = test::ok(resolve_view(m, "d"));
    EXPECT_EQ(labels(r), (Ids { "1. Enters credentials" }));
    // With the API drawn instead, they are drawn at it, as any line is at its end's drawn
    // ancestor; a message inside it says nothing at this level.
    auto zoomed = dsl::parse(std::string(kModel)
        + "view d of login {\n  include user bank.spa bank.api bank.db\n  layout layered\n}\n");
    // Drawing them at the API is what the view asks for, the message inside it too: no warning.
    EXPECT_TRUE(test::warnings(zoomed).empty()) << testing::PrintToString(test::warnings(zoomed));
    const Model& drawn = zoomed.model;
    ResolvedView at_api = test::ok(resolve_view(drawn, "d"));
    EXPECT_EQ(labels(at_api),
        (Ids { "1. Enters credentials", "2. Submits credentials", "3.2 Reads", "3.3 Error",
            "4. Token" }));
    EXPECT_EQ(at_api.relationships[1].target.element, "bank.api");
}

TEST(ScenarioOnBoxes, ASequenceLayoutStillDrawsLifelines)
{
    Model m = model_with("view d of login {\n}\n");
    ResolvedView r = test::ok(resolve_view(m, "d"));
    ASSERT_TRUE(r.sequence.has_value());
    EXPECT_EQ(r.view.layout.algorithm, "sequence");
}

TEST(ScenarioOnBoxes, AnyBoxLayoutDrawsOnTheBoxesWithoutAWarning)
{
    for (std::string_view layout : { "layered", "fixed", "grid", "force" }) {
        auto r = dsl::parse(
            std::string(kModel) + "view d of login {\n  layout " + std::string(layout) + "\n}\n");
        EXPECT_TRUE(r.diagnostics.empty())
            << layout << ": " << testing::PrintToString(test::summary(r));
        ResolvedView v = test::ok(resolve_view(r.model, "d"));
        EXPECT_EQ(v.relationships.size(), 6u) << layout;
    }
}

TEST(ScenarioOnBoxes, AutonumberOnTheBoxesIsWarnedAbout)
{
    auto r = dsl::parse(
        std::string(kModel) + "view d of login {\n  layout layered\n  autonumber\n}\n");
    EXPECT_EQ(test::warnings(r),
        (Ids { "`autonumber` numbers a sequence's messages; a box layout always numbers them" }));
}

TEST(ScenarioOnBoxes, ItRendersTheNumberedLines)
{
    Model m = model_with("view d of login {\n  layout layered\n}\n");
    const std::string svg = test::render(m, "d");
    EXPECT_NE(svg.find("1. Enters credentials"), std::string::npos);
    EXPECT_NE(svg.find("3.1 Checks"), std::string::npos);
}

TEST(ScenarioOnBoxes, LostFoundAndSelfMessagesKeepTheirNumbersButDrawNoLine)
{
    auto parsed = dsl::parse(R"(model {
  a = system
  b = system
  s = scenario {
    found -> a "tick"
    a -> a "think"
    a -> b "ask"
  }
}
view d of s {
  layout layered
}
)");
    // No view could draw them on the boxes, so they are not warned about (as notes are not).
    EXPECT_TRUE(test::warnings(parsed).empty()) << testing::PrintToString(test::warnings(parsed));
    ResolvedView r = test::ok(resolve_view(parsed.model, "d"));
    EXPECT_EQ(labels(r), (Ids { "3. ask" }));
}

TEST(ScenarioOnBoxes, AMessageBetweenABoxAndOneInsideItHasNoLine)
{
    // As a written line between an element and its own ancestor, it says nothing at this level.
    auto parsed = dsl::parse(R"(model {
  b = system {
    c = container
    x = container
  }
  s = scenario {
    b.c -> b.x "two"
  }
}
view d of s {
  include b
  exclude b.x
  layout layered
}
)");
    EXPECT_TRUE(test::ok(resolve_view(parsed.model, "d")).relationships.empty());
    EXPECT_TRUE(test::warnings(parsed).empty()) << testing::PrintToString(test::warnings(parsed));
}

TEST(ScenarioOnBoxes, AnExcludedContainerTakesTheParticipantsInsideIt)
{
    auto parsed = test::parse_clean(R"(model {
  a = system
  b = system {
    c = container {
      x = component
    }
  }
  s = scenario {
    a -> b.c.x "one"
  }
}
view boxes of s {
  include *
  exclude b.c
  layout layered
}
)");
    // The message goes to the nearest element around the participant that the view draws.
    auto v = test::ok(resolve_view(parsed.model, "boxes"));
    EXPECT_EQ(test::element_ids(v), (std::vector<std::string> { "a", "b" }));
    ASSERT_EQ(v.relationships.size(), 1U);
    EXPECT_EQ(v.relationships[0].target.element, "b");
}

TEST(ScenarioOnBoxes, ThePrinterKeepsLayoutLayered)
{
    // A scenario's view without `layout` is a sequence, so the layered algorithm is written, though
    // its default direction is not.
    auto r = test::parse_clean(std::string(kModel) + "view d of login {\n  layout layered\n}\n");
    const std::string text = dsl::print(r.model);
    EXPECT_NE(text.find("view d of login {\n  layout layered\n}"), std::string::npos) << text;
    auto again = test::parse_clean(text);
    EXPECT_EQ(again.model.views.find("d")->layout.algorithm, "layered");
}

TEST(ScenarioOnBoxes, AConnectorOrARouteDrawsNothingAndIsWarnedAbout)
{
    auto r = dsl::parse(std::string(kModel)
        + "view d of login {\n  layout layered\n  connector \"A\" user -> bank.spa\n"
          "  route user -> bank.spa via 10, 10\n}\n");
    EXPECT_EQ(test::warnings(r),
        (Ids { "A scenario drawn on the boxes draws its messages, not lines, so this connector "
               "draws nothing",
            "A scenario drawn on the boxes draws its messages, not lines, so this route draws "
            "nothing" }));
    // The canvas does not add one either.
    Model m = model_with("view d of login {\n  layout layered\n}\n");
    EXPECT_FALSE(editor::ViewEdit(m, "d").connector("user->bank.spa", "A").ok());
}

} // namespace scenario_on_boxes_test
