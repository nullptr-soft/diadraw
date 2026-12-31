// The steps panel's edits: rows of a scenario, and each edit written back into the text.

#include "diadraw/editor/steps.hpp"

#include <gtest/gtest.h>

#include "diadraw/editor/editor.hpp"

namespace steps_test {

using namespace dd;
using namespace dd::editor;

namespace {

    constexpr const char* kSource = R"(model {
  user = person "User"
  web = container "Web"
  api = container "API"
  login = scenario "Log in" {
    sent = user -> web "Log in"
    alt "ok" {
      web -> api "check"
    } else "bad" {
      web --> user "error"
    }
    got = web --> user "done"
  }
}
)";

    std::vector<std::string> texts(const std::vector<StepRow>& rows)
    {
        std::vector<std::string> out;
        for (const auto& r : rows) {
            out.push_back(std::string(static_cast<std::size_t>(r.depth) * 2, ' ') + r.text);
        }
        return out;
    }

    /// Makes the edit in a session and returns the rows afterwards, or the error.
    struct Edited {
        std::vector<std::string> rows;
        std::optional<std::size_t> selected;
        std::string error;
        std::string source;
        bool minimal = true;
    };

    Edited edit(const std::string& source, StepEdit e, std::optional<std::size_t> row,
        std::string_view text = { })
    {
        Session s(source);
        auto change = s.edit_steps("login", e, row, text);
        Edited out;
        if (!change) {
            out.error = change.error().message;
            return out;
        }
        if (*change) {
            out.selected = (*change)->row;
            out.minimal = (*change)->update.minimal;
        }
        out.source = s.source();
        out.rows = texts(scenario_steps(s.parsed().model, "login"));
        return out;
    }

} // namespace

TEST(ScenarioSteps, ListsRowsWithDepthAndMoves)
{
    Session s(kSource);
    auto rows = scenario_steps(s.parsed().model, "login");
    EXPECT_EQ(texts(rows),
        (std::vector<std::string> { "sent = user -> web \"Log in\"", "alt \"ok\"",
            "  web -> api \"check\"", "else \"bad\"", "  web --> user \"error\"",
            "got = web --> user \"done\"" }));
    EXPECT_EQ(rows[1].kind, StepRow::Kind::Frame);
    EXPECT_EQ(rows[3].kind, StepRow::Kind::Section);
    EXPECT_FALSE(rows[0].can_move_up);
    EXPECT_TRUE(rows[0].can_move_down);
    EXPECT_FALSE(rows[3].can_move_up);
    EXPECT_FALSE(rows[5].can_move_down);
    EXPECT_TRUE(scenario_steps(s.parsed().model, "nope").empty());
}

TEST(ScenarioSteps, InsertsBelowTheRowAndAtTheEnd)
{
    auto e = edit(kSource, StepEdit::Insert, 0, "activate web");
    ASSERT_EQ(e.error, "");
    EXPECT_EQ(e.rows[1], "activate web");
    EXPECT_EQ(e.selected, 1U);
    EXPECT_NE(
        e.source.find("    sent = user -> web \"Log in\"\n    activate web\n"), std::string::npos)
        << e.source;

    e = edit(kSource, StepEdit::Insert, std::nullopt, "destroy api");
    ASSERT_EQ(e.error, "");
    EXPECT_EQ(e.rows.back(), "destroy api");
    EXPECT_EQ(e.selected, 6U);
}

TEST(ScenarioSteps, InsertsFramesSectionsAndCoregions)
{
    auto e = edit(kSource, StepEdit::Insert, 5, "loop \"each\"");
    ASSERT_EQ(e.error, "");
    EXPECT_EQ(e.rows.back(), "loop \"each\"");
    // A step added below a frame's row goes inside it.
    e = edit(e.source, StepEdit::Insert, 6, "web ->> api \"ping\"");
    ASSERT_EQ(e.error, "");
    EXPECT_EQ(e.rows.back(), "  web ->> api \"ping\"");

    e = edit(kSource, StepEdit::Insert, 2, "else \"maybe\"");
    ASSERT_EQ(e.error, "");
    EXPECT_EQ(e.rows[3], "else \"maybe\"");
    EXPECT_EQ(e.rows[4], "else \"bad\"");

    e = edit(kSource, StepEdit::Insert, 0, "coregion over web");
    ASSERT_EQ(e.error, "");
    EXPECT_EQ(e.rows[1], "coregion over web");
}

TEST(ScenarioSteps, AddsTheFirstStepToAnEmptyScenario)
{
    std::string source
        = "model {\n  a = person \"A\"\n  b = person \"B\"\n  login = scenario \"Log in\"\n}\n";
    auto e = edit(source, StepEdit::Insert, std::nullopt, "a -> b \"hi\"");
    ASSERT_EQ(e.error, "");
    EXPECT_EQ(e.rows, std::vector<std::string> { "a -> b \"hi\"" });
    EXPECT_EQ(e.selected, 0U);
}

TEST(ScenarioSteps, ReplacesARowsTextAndKeepsItsKind)
{
    auto e = edit(kSource, StepEdit::Replace, 1, "neg \"never\"");
    // neg has one section: the language says to move the else away.
    EXPECT_NE(e.error, "");
    e = edit(kSource, StepEdit::Replace, 1, "par \"both\"");
    ASSERT_EQ(e.error, "");
    EXPECT_EQ(e.rows[1], "par \"both\"");
    EXPECT_EQ(e.rows[2], "  web -> api \"check\"");

    e = edit(kSource, StepEdit::Replace, 2, "web -> new api \"start\"");
    ASSERT_EQ(e.error, "");
    EXPECT_EQ(e.rows[2], "  web -> new api \"start\"");

    EXPECT_EQ(edit(kSource, StepEdit::Replace, 1, "web -> api").error,
        "A frame's row starts with its operator, such as alt, opt, loop or par");
    EXPECT_EQ(edit(kSource, StepEdit::Replace, 3, "web -> api").error,
        "A section's row starts with else");
    EXPECT_EQ(edit(kSource, StepEdit::Replace, 0, "loop").error,
        "A step's row cannot open a frame, a section or a coregion: add one with Add");
    EXPECT_EQ(edit(kSource, StepEdit::Replace, 0, "a {").error,
        "A row has no braces: add a frame's steps as rows below it");
    EXPECT_EQ(edit(kSource, StepEdit::Replace, 0, "user -> web\nweb -> api").error,
        "A step is one line; add each step as a row of its own");
    // The language's own check: an unknown participant.
    EXPECT_NE(edit(kSource, StepEdit::Replace, 0, "user -> nobody \"x\"").error, "");
    // The same text changes nothing.
    e = edit(kSource, StepEdit::Replace, 0, "sent = user -> web \"Log in\"");
    ASSERT_EQ(e.error, "");
    EXPECT_FALSE(e.selected.has_value());
}

TEST(ScenarioSteps, RemovesRowsWithTheirSteps)
{
    auto e = edit(kSource, StepEdit::Remove, 3);
    ASSERT_EQ(e.error, "");
    EXPECT_EQ(e.rows,
        (std::vector<std::string> { "sent = user -> web \"Log in\"", "alt \"ok\"",
            "  web -> api \"check\"", "got = web --> user \"done\"" }));
    EXPECT_EQ(e.selected, 3U);

    e = edit(kSource, StepEdit::Remove, 1);
    ASSERT_EQ(e.error, "");
    EXPECT_EQ(e.rows.size(), 2U);

    // Removing a named message that a constraint names is the language's error.
    std::string named = kSource;
    named.insert(named.find("    got ="), "    sent before got\n");
    EXPECT_NE(edit(named, StepEdit::Remove, 0).error, "");
}

TEST(ScenarioSteps, MovesOneLineOfTheOutlineAtATime)
{
    // Down from above a frame: into its first section.
    auto e = edit(kSource, StepEdit::MoveDown, 0);
    ASSERT_EQ(e.error, "");
    EXPECT_EQ(e.rows[0], "alt \"ok\"");
    EXPECT_EQ(e.rows[1], "  sent = user -> web \"Log in\"");
    EXPECT_EQ(e.selected, 1U);
    // Up from a frame's first step: out of it.
    e = edit(e.source, StepEdit::MoveUp, 1);
    ASSERT_EQ(e.error, "");
    EXPECT_EQ(e.rows[0], "sent = user -> web \"Log in\"");
    EXPECT_EQ(e.selected, 0U);
    // Down from a section's last step: past the else, into the next section.
    e = edit(kSource, StepEdit::MoveDown, 2);
    ASSERT_EQ(e.error, "");
    EXPECT_EQ(e.rows[2], "else \"bad\"");
    EXPECT_EQ(e.rows[3], "  web -> api \"check\"");
    // A frame moves whole.
    e = edit(kSource, StepEdit::MoveUp, 1);
    ASSERT_EQ(e.error, "");
    EXPECT_EQ(e.rows[0], "alt \"ok\"");
    EXPECT_EQ(e.rows[4], "sent = user -> web \"Log in\"");
    // At the ends nothing moves; a section does not move.
    EXPECT_FALSE(edit(kSource, StepEdit::MoveUp, 0).selected.has_value());
    EXPECT_FALSE(edit(kSource, StepEdit::MoveDown, 5).selected.has_value());
    EXPECT_EQ(edit(kSource, StepEdit::MoveUp, 3).error, "A section moves with its frame");
}

TEST(ScenarioSteps, RefusesRowsThatDoNotExist)
{
    EXPECT_EQ(edit(kSource, StepEdit::Remove, 9).error, "There is no step 10");
    EXPECT_EQ(edit(kSource, StepEdit::Remove, std::nullopt).error, "Select a step first");
    Session s(kSource);
    EXPECT_FALSE(
        edit_scenario_steps(s.source(), s.parsed(), "nope", StepEdit::Insert, std::nullopt, "x")
            .ok());
}

TEST(ScenarioSteps, TemplatesNameTheScenariosParticipants)
{
    Session s(kSource);
    auto templates = step_templates(s.parsed().model, "login");
    ASSERT_FALSE(templates.empty());
    EXPECT_EQ(templates[0], (StepTemplate { "Message", "user -> web \"message\"" }));
    auto find = [&](std::string_view label) -> std::string {
        for (const auto& t : templates) {
            if (t.label == label) {
                return t.text;
            }
        }
        return "";
    };
    EXPECT_EQ(find("General ordering"), "sent before got");
    EXPECT_EQ(find("Named message"), "m1 = user -> web \"message\"");
    EXPECT_EQ(find("Create"), ""); // all three take part already
    // Every template reads back added at the end, and else in a frame.
    for (const auto& t : templates) {
        auto e = t.label == "else section" ? edit(kSource, StepEdit::Insert, 2, t.text)
                                           : edit(kSource, StepEdit::Insert, std::nullopt, t.text);
        EXPECT_EQ(e.error, "") << t.label << ": " << t.text;
        EXPECT_TRUE(e.minimal) << t.label;
    }
}

TEST(ScenarioSteps, CreateNamesAnElementThatTakesNoPart)
{
    std::string source = kSource;
    source.insert(source.find("  login ="), "  db = container \"DB\"\n");
    Session s(source);
    bool found = false;
    for (const auto& t : step_templates(s.parsed().model, "login")) {
        if (t.label != "Create") {
            continue;
        }
        found = true;
        EXPECT_EQ(t.text, "user -> new db \"create\"");
        EXPECT_EQ(edit(source, StepEdit::Insert, std::nullopt, t.text).error, "");
    }
    EXPECT_TRUE(found);
}

TEST(ScenarioSteps, TemplatesLeaveOutStepsThatNameWhatIsNotThere)
{
    std::string source = "model {\n  a = person \"A\"\n  b = person \"B\"\n  login = scenario "
                         "\"Log in\" {\n    a -> b \"hi\"\n  }\n}\n";
    Session s(source);
    auto templates = step_templates(s.parsed().model, "login");
    for (const auto& t : templates) {
        EXPECT_NE(t.label, "Time constraint");
        EXPECT_NE(t.label, "Duration constraint");
        EXPECT_NE(t.label, "General ordering");
        EXPECT_NE(t.label, "Create"); // both elements take part already
        EXPECT_NE(t.label, "else section"); // there is no frame
        auto e = t.label == "else section" ? Edited { }
                                           : edit(source, StepEdit::Insert, std::nullopt, t.text);
        EXPECT_EQ(e.error, "") << t.label << ": " << t.text;
    }
    EXPECT_EQ(edit(source, StepEdit::Insert, std::nullopt, "else \"x\"").error,
        "An else section goes inside a frame: select the frame's row or a step in it");
}

TEST(ScenarioSteps, KeepsCommentsBlankLinesAndOtherLines)
{
    std::string source = R"(model {
  user = person "User"
  web = container "Web"
  api = container "API"
  login = scenario "Log in" {
    // keep me
    sent = user->web "Log in"   // trailing

    alt "ok" {
      web -> api "check"
    }
  }
}
)";
    auto e = edit(source, StepEdit::Replace, 2, "web -> api \"verify\"");
    ASSERT_EQ(e.error, "");
    EXPECT_TRUE(e.minimal);
    EXPECT_EQ(e.source, R"(model {
  user = person "User"
  web = container "Web"
  api = container "API"
  login = scenario "Log in" {
    // keep me
    sent = user->web "Log in"   // trailing

    alt "ok" {
      web -> api "verify"
    }
  }
}
)");
    e = edit(source, StepEdit::Replace, 0, "sent = user -> web \"Sign in\"");
    ASSERT_EQ(e.error, "");
    EXPECT_NE(e.source.find("    sent = user -> web \"Sign in\"   // trailing\n\n    alt"),
        std::string::npos)
        << e.source;
    e = edit(source, StepEdit::MoveDown, 0);
    ASSERT_EQ(e.error, "");
    EXPECT_TRUE(e.minimal);
    EXPECT_NE(e.source.find("scenario \"Log in\" {\n\n    alt \"ok\" {\n      // keep me\n      "
                            "sent = user->web \"Log in\"   // trailing\n      web -> api"),
        std::string::npos)
        << e.source;
    e = edit(source, StepEdit::Remove, 1);
    ASSERT_EQ(e.error, "");
    EXPECT_NE(
        e.source.find("    sent = user->web \"Log in\"   // trailing\n\n  }\n"), std::string::npos)
        << e.source;
    // A step added below a row goes right below it, above the blank line.
    e = edit(source, StepEdit::Insert, 0, "activate web");
    ASSERT_EQ(e.error, "");
    EXPECT_NE(e.source.find("// trailing\n    activate web\n\n    alt"), std::string::npos)
        << e.source;
}

TEST(ScenarioSteps, LeavesAOneLineFrameToAFreshPrintAndSaysSo)
{
    std::string source = R"(model {
  user = person "User"
  web = container "Web"
  login = scenario "Log in" {
    opt "x" { user -> web "a" }
    web --> user "b"
  }
}
)";
    auto e = edit(source, StepEdit::Replace, 2, "web --> user \"c\"");
    ASSERT_EQ(e.error, "");
    EXPECT_FALSE(e.minimal);
    EXPECT_EQ(e.rows.back(), "web --> user \"c\"");
}

TEST(ScenarioSteps, RefusesToEditAScenarioWithAnError)
{
    std::string source = kSource;
    source.insert(source.find("    got ="), "    user -> nobody \"x\"\n");
    auto e = edit(source, StepEdit::Remove, 0);
    EXPECT_EQ(e.error.rfind("Fix this scenario's text first: ", 0), 0U) << e.error;
    // The parser says of a line cut short what is missing where the text goes on: here.
    source = kSource;
    source.insert(source.find("  login = scenario"), "  user ->\n");
    e = edit(source, StepEdit::Remove, 0);
    EXPECT_EQ(e.error, "");
}

TEST(ScenarioSteps, ReadsAnElementNamedLikeAnOperatorAsAStep)
{
    std::string source = R"(model {
  loop = container "Loop"
  web = container "Web"
  login = scenario "Log in" {
    loop -> web "a"
  }
}
)";
    auto e = edit(source, StepEdit::Replace, 0, "loop -> web \"b\"");
    ASSERT_EQ(e.error, "");
    EXPECT_EQ(e.rows, std::vector<std::string> { "loop -> web \"b\"" });
    e = edit(source, StepEdit::Insert, 0, "loop ->> web \"c\"");
    ASSERT_EQ(e.error, "");
    EXPECT_EQ(e.rows.back(), "loop ->> web \"c\"");
    e = edit(source, StepEdit::Insert, 0, "m = loop -> web \"d\"");
    ASSERT_EQ(e.error, "");
    EXPECT_EQ(e.rows.back(), "m = loop -> web \"d\"");
}

TEST(ScenarioSteps, SaysWhatIsWrongWithTypedText)
{
    EXPECT_EQ(edit(kSource, StepEdit::Insert, 0, "  ").error,
        "Type a step, such as user -> web \"Log in\"");
    EXPECT_EQ(edit(kSource, StepEdit::Insert, 0, "user -> web \"x").error,
        "The text has a quote that is not closed");
    EXPECT_EQ(edit(kSource, StepEdit::Insert, 0, "user -> web // x").error,
        "A row has no comment: add comments in the text");
    EXPECT_EQ(edit(kSource, StepEdit::Insert, 0, "user -> web \"a\\\nb\"").error,
        "A step is one line; add each step as a row of its own");
}

TEST(ScenarioSteps, EditsAScenarioDeclaredInsideAnElement)
{
    std::string source = R"(model {
  shop = system "Shop" {
    web = container "Web"
    api = container "API"
    login = scenario "Log in" {
      web -> api "a"
    }
  }
}
)";
    Session s(source);
    auto templates = step_templates(s.parsed().model, "shop.login");
    ASSERT_FALSE(templates.empty());
    EXPECT_EQ(templates[0].text, "web -> api \"message\"");
    auto change = s.edit_steps("shop.login", StepEdit::Insert, 0, templates[0].text);
    ASSERT_TRUE(change.ok()) << change.error().message;
    ASSERT_TRUE(change->has_value());
    EXPECT_TRUE((*change)->update.minimal);
    EXPECT_NE(s.source().find("      web -> api \"a\"\n      web -> api \"message\"\n    }"),
        std::string::npos)
        << s.source();
}

TEST(ScenarioSteps, KeepsTheTextsLineEndings)
{
    std::string source = "model {\r\n  user = person \"User\"\r\n  web = container \"Web\"\r\n"
                         "  login = scenario \"Log in\" {\r\n    user -> web \"a\"\r\n  }\r\n}\r\n";
    auto e = edit(source, StepEdit::Insert, 0, "alt \"x\"");
    ASSERT_EQ(e.error, "");
    EXPECT_TRUE(e.minimal);
    EXPECT_NE(e.source.find("    user -> web \"a\"\r\n    alt \"x\" {\r\n    }\r\n  }\r\n"),
        std::string::npos)
        << e.source;
    std::string empty = "model {\r\n  a = person \"A\"\r\n  login = scenario \"Log in\"\r\n}\r\n";
    e = edit(empty, StepEdit::Insert, std::nullopt, "a -> a \"hi\"");
    ASSERT_EQ(e.error, "");
    EXPECT_EQ(e.source.find('\n', 0) == std::string::npos, false);
    for (std::size_t i = e.source.find('\n'); i != std::string::npos;
        i = e.source.find('\n', i + 1)) {
        EXPECT_EQ(e.source[i - 1], '\r') << e.source;
    }
}

TEST(ScenarioSteps, KeepsTabIndentation)
{
    std::string source = "model {\n\tuser = person \"User\"\n\tweb = container \"Web\"\n"
                         "\tlogin = scenario \"Log in\" {\n\t\tuser -> web \"a\"\n\t}\n}\n";
    auto e = edit(source, StepEdit::Insert, 0, "web --> user \"b\"");
    ASSERT_EQ(e.error, "");
    EXPECT_NE(
        e.source.find("\t\tuser -> web \"a\"\n\t\tweb --> user \"b\"\n\t}"), std::string::npos)
        << e.source;
}

TEST(ScenarioSteps, TemplatesOfAModelWithOneElementOrNone)
{
    std::string one = "model {\n  a = person \"A\"\n  login = scenario \"Log in\"\n}\n";
    Session s(one);
    auto templates = step_templates(s.parsed().model, "login");
    ASSERT_FALSE(templates.empty());
    EXPECT_EQ(templates[0].text, "a -> a \"message\"");
    for (const auto& t : templates) {
        EXPECT_EQ(edit(one, StepEdit::Insert, std::nullopt, t.text).error, "") << t.text;
    }
    std::string none = "model {\n  login = scenario \"Log in\"\n}\n";
    Session n(none);
    templates = step_templates(n.parsed().model, "login");
    ASSERT_FALSE(templates.empty());
    for (const auto& t : templates) {
        EXPECT_EQ(edit(none, StepEdit::Insert, std::nullopt, t.text).error, "") << t.text;
    }
}

} // namespace steps_test
