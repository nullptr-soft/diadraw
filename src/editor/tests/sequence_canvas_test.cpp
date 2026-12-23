// Editing a scenario from a sequence view's canvas: the lines and gaps the layout records, which
// lines can move where, and each gesture written back into the text.

#include <gtest/gtest.h>

#include "diadraw/editor/editor.hpp"
#include "diadraw/editor/steps.hpp"
#include "diadraw/layout/types.hpp"

namespace editor_sequence_canvas_test {

using namespace dd;
using namespace dd::editor;

namespace {

    constexpr const char* kSource = R"(model {
  user = person "User"
  web = container "Web"
  api = container "API"
  db = container "DB"
  login = scenario "Log in" {
    user -> web "Log in"
    activate web
    alt "ok" {
      web -> api "check"
    } else "bad" {
      web --> user "error"
    }
    deactivate web
    web --> user "done"
  }
}

view login of login {
}
)";

    using K = StepLine::Kind;

    /// The scenario's text after a gesture, or the error.
    std::string after(
        const std::string& source, const StepGesture& g, std::optional<std::size_t>* row = nullptr)
    {
        Session s(source);
        auto change = s.edit_steps_on_canvas("login", g);
        if (!change) {
            return "error: " + change.error().message;
        }
        if (!*change) {
            return "unchanged";
        }
        if (row) {
            *row = (**change).row;
        }
        const std::string& text = s.source();
        const auto from = text.find("  login = scenario");
        const auto to = text.find("\n  }\n", from);
        return text.substr(from, to + 5 - from);
    }

    StepGesture move(std::size_t line, std::size_t gap)
    {
        return { StepGesture::Kind::Move, line, gap };
    }

} // namespace

TEST(SequenceCanvas, LayoutRecordsLinesGapsAndHits)
{
    Session s(kSource);
    auto r = s.render("login");
    ASSERT_TRUE(r) << r.error().message;
    ASSERT_TRUE(r->geometry.sequence);
    const auto& seq = *r->geometry.sequence;
    // user -> web, activate, alt, web -> api, else, web --> user, }, deactivate, web --> user
    std::vector<K> kinds;
    for (const auto& l : seq.lines) {
        kinds.push_back(l.kind);
    }
    EXPECT_EQ(kinds,
        (std::vector<K> {
            K::Step, K::Step, K::Open, K::Step, K::Section, K::Step, K::Close, K::Step, K::Step }));
    EXPECT_EQ(seq.lines[2].end, 6u);
    EXPECT_EQ(seq.lines[6].row, seq.lines[2].row);
    EXPECT_EQ(seq.lines[3].depth, 1);
    EXPECT_EQ(seq.lines[4].depth, 0);
    EXPECT_EQ(seq.lines[7].row, 6u); // the brace is no row
    ASSERT_EQ(seq.gaps.size(), seq.lines.size() + 1);
    for (std::size_t i = 1; i < seq.gaps.size(); ++i) {
        EXPECT_LE(seq.gaps[i - 1], seq.gaps[i]);
    }
    // Each message is hit by its own line, the activation's ends by activate and deactivate.
    std::size_t messages = 0;
    bool top = false, bottom = false;
    for (const auto& h : seq.hits) {
        if (h.message) {
            ++messages;
            EXPECT_EQ(seq.lines[h.line].kind, K::Step);
        }
        top = top || h.line == 1;
        bottom = bottom || h.line == 7;
    }
    EXPECT_EQ(messages, 4u);
    EXPECT_TRUE(top);
    EXPECT_TRUE(bottom);
}

TEST(SequenceCanvas, ExcludedStepsKeepTheirLines)
{
    std::string source = kSource;
    source.replace(
        source.find("view login of login {\n}"), 22, "view login of login {\n  exclude api\n}");
    Session s(source);
    auto r = s.render("login");
    ASSERT_TRUE(r);
    EXPECT_EQ(r->geometry.sequence->lines.size(), 9u);
}

TEST(SequenceCanvas, WhereALineCanMove)
{
    // alt { a  opt { b }  c } d   — lines: 0 alt, 1 a, 2 opt, 3 b, 4 }, 5 c, 6 }, 7 d
    std::vector<StepLine> lines { { K::Open, 0, 0, 6 }, { K::Step, 1, 1, 1 }, { K::Open, 1, 2, 4 },
        { K::Step, 2, 3, 3 }, { K::Close, 1, 2, 4 }, { K::Step, 1, 4, 5 }, { K::Close, 0, 0, 6 },
        { K::Step, 0, 5, 7 } };
    // A step goes anywhere but where it is.
    EXPECT_FALSE(can_move_step_line(lines, 1, 1));
    EXPECT_FALSE(can_move_step_line(lines, 1, 2));
    EXPECT_TRUE(can_move_step_line(lines, 1, 4));
    EXPECT_TRUE(can_move_step_line(lines, 7, 0));
    // A frame never into itself.
    EXPECT_FALSE(can_move_step_line(lines, 2, 3));
    EXPECT_FALSE(can_move_step_line(lines, 2, 5));
    EXPECT_TRUE(can_move_step_line(lines, 2, 1));
    EXPECT_TRUE(can_move_step_line(lines, 2, 8));
    // alt's brace: up past c and the whole opt, not into opt; down past d.
    EXPECT_TRUE(can_move_step_line(lines, 6, 5));
    EXPECT_TRUE(can_move_step_line(lines, 6, 2));
    EXPECT_FALSE(can_move_step_line(lines, 6, 4));
    EXPECT_FALSE(can_move_step_line(lines, 6, 3));
    EXPECT_TRUE(can_move_step_line(lines, 6, 1));
    EXPECT_FALSE(can_move_step_line(lines, 6, 0)); // past its own head
    EXPECT_TRUE(can_move_step_line(lines, 6, 8));
    // opt's brace: up to its first step, down past c, not out of alt.
    EXPECT_TRUE(can_move_step_line(lines, 4, 3));
    EXPECT_TRUE(can_move_step_line(lines, 4, 6));
    EXPECT_FALSE(can_move_step_line(lines, 4, 7));
    EXPECT_FALSE(can_move_step_line(lines, 4, 8));
}

TEST(SequenceCanvas, MovesAStep)
{
    // `web --> user "done"` (line 8) to the top.
    EXPECT_EQ(after(kSource, move(8, 0)), R"(  login = scenario "Log in" {
    web --> user "done"
    user -> web "Log in"
    activate web
    alt "ok" {
      web -> api "check"
    } else "bad" {
      web --> user "error"
    }
    deactivate web
  }
)");
    // Into the frame's second section, below its step.
    std::optional<std::size_t> row;
    EXPECT_EQ(after(kSource, move(0, 6), &row), R"(  login = scenario "Log in" {
    activate web
    alt "ok" {
      web -> api "check"
    } else "bad" {
      web --> user "error"
      user -> web "Log in"
    }
    deactivate web
    web --> user "done"
  }
)");
    EXPECT_EQ(row, 5u);
    EXPECT_EQ(after(kSource, move(0, 1)), "unchanged");
}

TEST(SequenceCanvas, MovesAFrameWithItsSteps)
{
    EXPECT_EQ(after(kSource, move(2, 9)), R"(  login = scenario "Log in" {
    user -> web "Log in"
    activate web
    deactivate web
    web --> user "done"
    alt "ok" {
      web -> api "check"
    } else "bad" {
      web --> user "error"
    }
  }
)");
    EXPECT_EQ(after(kSource, move(2, 4)), "error: A frame cannot go inside itself");
}

TEST(SequenceCanvas, MovesAFramesEdges)
{
    // The bottom edge down past `deactivate web`: it joins the last section.
    std::optional<std::size_t> row;
    EXPECT_EQ(after(kSource, move(6, 8), &row), R"(  login = scenario "Log in" {
    user -> web "Log in"
    activate web
    alt "ok" {
      web -> api "check"
    } else "bad" {
      web --> user "error"
      deactivate web
    }
    web --> user "done"
  }
)");
    EXPECT_EQ(row, 2u); // the frame's row
    // The section's line up: `web -> api` moves to the second section.
    EXPECT_EQ(after(kSource, move(4, 3)), R"(  login = scenario "Log in" {
    user -> web "Log in"
    activate web
    alt "ok" {
    } else "bad" {
      web -> api "check"
      web --> user "error"
    }
    deactivate web
    web --> user "done"
  }
)");
    EXPECT_EQ(
        after(kSource, move(4, 8)), "error: A section's line moves only among its frame's steps");
}

TEST(SequenceCanvas, AddsAMessage)
{
    EXPECT_EQ(after(kSource, { StepGesture::Kind::Add, 0, 1, 0, false, "web", "db" }),
        R"(  login = scenario "Log in" {
    user -> web "Log in"
    web -> db "message"
    activate web
    alt "ok" {
      web -> api "check"
    } else "bad" {
      web --> user "error"
    }
    deactivate web
    web --> user "done"
  }
)");
}

TEST(SequenceCanvas, ReconnectsAMessage)
{
    // Row 3 is `web -> api "check"`: its receiver to db, then its sender.
    StepGesture g { StepGesture::Kind::Reconnect, 0, 0, 3, false, "", "db" };
    std::string out = after(kSource, g);
    EXPECT_NE(out.find("      web -> db \"check\"\n"), std::string::npos) << out;
    g.source_end = true;
    g.to = "user";
    out = after(kSource, g);
    EXPECT_NE(out.find("      user -> api \"check\"\n"), std::string::npos) << out;
    g.row = 1; // activate web
    EXPECT_EQ(after(kSource, g), "error: Step 2 is not a message");
    g.row = 0;
    g.to = "user"; // its sender is already user
    EXPECT_EQ(after(kSource, g), "unchanged");
}

TEST(SequenceCanvas, RemovesAStep)
{
    std::string out = after(kSource, { StepGesture::Kind::Remove, 0, 0, 1 });
    EXPECT_EQ(out.find("activate web\n    alt"), std::string::npos) << out;
}

TEST(SequenceCanvas, DraggingALifelineWritesOrder)
{
    Session s(kSource);
    auto r = s.render("login");
    ASSERT_TRUE(r);
    const auto& seq = *r->geometry.sequence;
    // user, web, api, db is not drawn (no step names it); drop user right of api.
    const Box head = *r->geometry.nodes.find("user");
    const double api = seq.lifelines.find("api")->x;
    Box dropped { api + 20 - head.width / 2, head.y, head.width, head.height };
    auto hint = s.drop_hint("login", "user", dropped, true);
    ASSERT_TRUE(hint && *hint);
    EXPECT_EQ(
        std::get<OrderHint>(**hint).elements, (std::vector<ElementId> { "web", "api", "user" }));
    auto update = s.drop("login", "user", dropped, true);
    ASSERT_TRUE(update && *update) << (update ? "" : update.error().message);
    EXPECT_NE(s.source().find("view login of login {\n  order web api user\n}"), std::string::npos)
        << s.source();
    // A second drag rewrites that line.
    auto again = s.render("login");
    ASSERT_TRUE(again);
    const Box web = *again->geometry.nodes.find("web");
    dropped = { again->geometry.sequence->lifelines.find("user")->x + 20 - web.width / 2, web.y,
        web.width, web.height };
    ASSERT_TRUE(s.drop("login", "web", dropped, true));
    EXPECT_NE(s.source().find("view login of login {\n  order api user web\n}"), std::string::npos)
        << s.source();
    // Dropped where it is: nothing.
    auto last = s.render("login");
    const Box api_head = *last->geometry.nodes.find("api");
    auto none = s.drop_hint("login", "api", api_head, true);
    ASSERT_TRUE(none);
    EXPECT_FALSE(*none);
}

// The scenario of a view, written as the printer writes it, so its inner lines are the printed
// lines the canvas counts: a coregion, an empty frame, nested frames and a participant the view
// leaves out.
constexpr const char* kNested = R"(model {
  user = person "User"
  web = container "Web"
  api = container "API"
  db = container "DB"
  login = scenario "Log in" {
    user -> web "Log in"
    coregion over web {
      web -> api "a"
      web -> db "b"
    }
    opt "empty" {
    }
    alt "ok" {
      loop "again" {
        web -> api "retry"
      }
      web -> db "save"
    } else "bad" {
      web --> user "error"
    }
    web --> user "done"
  }
}

view login of login {
  exclude db
}
)";

// The inner lines of scenario `login` in `text`, trimmed.
std::vector<std::string> inner_lines(const std::string& text)
{
    std::vector<std::string> out;
    auto at = text.find("  login = scenario");
    if (at != std::string::npos) {
        at = text.find('\n', at);
    }
    while (at != std::string::npos) {
        const auto end = text.find('\n', at + 1);
        if (end == std::string::npos) {
            break;
        }
        const std::string line = text.substr(at + 1, end - at - 1);
        at = end;
        if (line == "  }") {
            break;
        }
        const auto first = line.find_first_not_of(' ');
        if (first != std::string::npos) {
            out.push_back(line.substr(first));
        }
    }
    return out;
}

TEST(SequenceCanvas, TheLayoutCountsTheLinesTheEditCounts)
{
    Session s(kNested);
    auto r = s.render("login");
    ASSERT_TRUE(r) << r.error().message;
    const auto& lines = r->geometry.sequence->lines;
    const std::vector<std::string> printed = inner_lines(kNested);
    ASSERT_EQ(lines.size(), printed.size());
    for (std::size_t l = 0; l < lines.size(); ++l) {
        const bool brace = printed[l] == "}" || printed[l].starts_with("} else");
        EXPECT_EQ(lines[l].kind == K::Close || lines[l].kind == K::Section, brace) << "line " << l;
        // Every line moves where the canvas lets it, and a step or a block taken to the top is the
        // one the layout drew on that line.
        for (std::size_t g = 0; g <= lines.size(); ++g) {
            if (!can_move_step_line(lines, l, g)) {
                continue;
            }
            Session moved(kNested);
            auto change = moved.edit_steps_on_canvas("login", move(l, g));
            ASSERT_TRUE(change) << "line " << l << " to " << g << ": " << change.error().message;
            ASSERT_TRUE(*change) << "line " << l << " to " << g;
            if (g == 0) {
                EXPECT_EQ(inner_lines(moved.source()).front(), printed[l]) << "line " << l;
            }
        }
    }
    // The one-pass list of gaps agrees with the rule, line by line.
    for (std::size_t l = 0; l < lines.size(); ++l) {
        const std::vector<bool> movable = movable_step_gaps(lines, l);
        ASSERT_EQ(movable.size(), lines.size() + 1);
        for (std::size_t g = 0; g <= lines.size(); ++g) {
            EXPECT_EQ(movable[g], can_move_step_line(lines, l, g)) << "line " << l << " gap " << g;
        }
    }
}

TEST(SequenceCanvas, MovesACoregionAndItsBrace)
{
    // The coregion (line 1, to line 4) below `web --> user "done"`.
    const std::string out = after(kNested, move(1, 16));
    EXPECT_NE(
        out.find("    web --> user \"done\"\n    coregion over web {\n      web -> api \"a\"\n"),
        std::string::npos)
        << out;
    // Its brace up past its last step, which leaves it.
    const std::string up = after(kNested, move(4, 3));
    EXPECT_NE(up.find("      web -> api \"a\"\n    }\n    web -> db \"b\"\n"), std::string::npos)
        << up;
}

TEST(SequenceCanvas, MovesABraceUpAndKeepsComments)
{
    std::string source = kSource;
    source.replace(source.find("      web --> user \"error\"\n    }\n"), 33,
        "      web --> user \"error\"\n      // why\n      web -> api \"again\"\n    }\n");
    // Lines: 0 user->web, 1 activate, 2 alt, 3 web->api, 4 else, 5 error, 6 again, 7 }, ...
    std::optional<std::size_t> row;
    const std::string out = after(source, move(7, 6), &row);
    EXPECT_NE(
        out.find("      web --> user \"error\"\n    }\n    // why\n    web -> api \"again\"\n"),
        std::string::npos)
        << out;
    EXPECT_EQ(row, 2u);
}

TEST(SequenceCanvas, RefusesWhatIsNotThere)
{
    EXPECT_EQ(after(kSource, move(20, 0)), "error: There is no such line in the scenario");
    EXPECT_EQ(after(kSource, move(0, 20)), "error: There is no such place in the scenario");
    EXPECT_EQ(after(kSource, { StepGesture::Kind::Add, 0, 1, 0, false, "web", "nobody" }),
        "error: A message goes from one lifeline to another");
    EXPECT_EQ(after(kSource, { StepGesture::Kind::Add, 0, 30, 0, false, "web", "api" }),
        "error: There is no such place in the scenario");
    std::string broken = kSource;
    broken.replace(broken.find("activate web\n"), 13, "activate nobody\n");
    EXPECT_EQ(after(broken, move(0, 2)).rfind("error: ", 0), 0u);
}

TEST(SequenceCanvas, AddsAMessageInAScenarioDeclaredInsideAnElement)
{
    Session s(R"(model {
  shop = system "Shop" {
    web = container "Web"
    api = container "API"
    login = scenario "Log in" {
      web -> api "a"
    }
  }
}
)");
    auto change = s.edit_steps_on_canvas(
        "shop.login", { StepGesture::Kind::Add, 0, 1, 0, false, "shop.api", "shop.web" });
    ASSERT_TRUE(change) << change.error().message;
    ASSERT_TRUE(*change);
    EXPECT_NE(s.source().find("      web -> api \"a\"\n      api -> web \"message\"\n    }"),
        std::string::npos)
        << s.source();
}

TEST(SequenceCanvas, ReconnectsALostMessage)
{
    std::string source = kSource;
    source.replace(source.find("    web --> user \"done\"\n"), 24, "    web -> lost \"ping\"\n");
    StepGesture g { StepGesture::Kind::Reconnect, 0, 0, 7, false, "", "api" };
    const std::string out = after(source, g);
    EXPECT_NE(out.find("    web -> api \"ping\"\n"), std::string::npos) << out;
}

} // namespace editor_sequence_canvas_test
