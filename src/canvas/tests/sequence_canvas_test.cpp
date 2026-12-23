// The sequence view's canvas gestures, through a session: each edit is made and the view drawn
// again, as an app does.

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "diadraw/canvas/canvas.hpp"

namespace canvas_sequence_canvas_test {

using dd::Point;
using dd::canvas::Canvas;

constexpr const char* kSource = R"(model {
  user = person "User"
  web = container "Web"
  api = container "API"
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

struct SequenceCanvasTest : ::testing::Test {
    dd::editor::Session session { kSource };
    Canvas canvas;
    std::vector<std::string> log;
    std::optional<std::size_t> picked;

    void SetUp() override
    {
        show();
        auto& c = canvas.callbacks;
        c.step_selected = [&](std::optional<std::size_t> row) { picked = row; };
        c.stepped = [&](const dd::editor::StepGesture& g) {
            auto change = session.edit_steps_on_canvas("login", g);
            if (!change) {
                log.push_back("error: " + change.error().message);
            } else if (!*change) {
                log.push_back("unchanged");
            } else {
                log.push_back("changed");
                canvas.set_selected_step((**change).row);
                show();
            }
        };
        c.dropped = [&](const std::string& id, const dd::Box& box, bool freeform) {
            auto r = session.drop("login", id, box, freeform);
            log.push_back(r && *r ? "dropped" : "not dropped");
            show();
        };
    }
    void show()
    {
        auto r = session.render("login");
        ASSERT_TRUE(r) << r.error().message;
        canvas.show(*r);
    }
    void drag(Point a, Point b)
    {
        canvas.press(a.x, a.y, 1, { });
        for (int i = 1; i <= 5; ++i) {
            canvas.drag(a.x + (b.x - a.x) * i / 5, a.y + (b.y - a.y) * i / 5, { });
        }
        canvas.release(b.x, b.y, { });
    }
    std::string steps()
    {
        const std::string& s = session.source();
        const auto from = s.find("  login = scenario");
        return s.substr(from, s.find("\n  }\n", from) + 5 - from);
    }
};

TEST_F(SequenceCanvasTest, ClickSelectsAStepAndDeleteRemovesIt)
{
    auto p = canvas.step_point(0);
    ASSERT_TRUE(p);
    canvas.press(p->x, p->y, 1, { });
    canvas.release(p->x, p->y, { });
    EXPECT_EQ(picked, 0u);
    EXPECT_EQ(canvas.selected_step(), 0u);
    // A selected message has handles on its ends.
    EXPECT_TRUE(canvas.end_point(dd::editor::End::Source));
    EXPECT_FALSE(canvas.overlay().items.empty());
    EXPECT_TRUE(canvas.delete_selection());
    EXPECT_EQ(log, std::vector<std::string> { "changed" });
    EXPECT_EQ(steps().find("user -> web"), std::string::npos);
    // Escape clears it.
    canvas.escape();
    EXPECT_FALSE(canvas.selected_step());
}

TEST_F(SequenceCanvasTest, DraggingAStepMovesIt)
{
    // `web --> user "done"` (line 8) up above `activate web` (gap 1).
    auto a = canvas.step_point(8);
    auto b = canvas.lifeline_point("web", 1);
    ASSERT_TRUE(a && b);
    drag(*a, { a->x, b->y });
    EXPECT_EQ(log, std::vector<std::string> { "changed" });
    EXPECT_NE(steps().find("user -> web \"Log in\"\n    web --> user \"done\"\n    activate web"),
        std::string::npos)
        << steps();
    EXPECT_EQ(canvas.selected_step(), 1u);
}

TEST_F(SequenceCanvasTest, DraggingAFramesBottomEdgeTakesInTheStepBelow)
{
    auto a = canvas.step_point(6); // alt's closing brace
    auto b = canvas.lifeline_point("web", 8);
    ASSERT_TRUE(a && b);
    drag(*a, { a->x, b->y });
    EXPECT_EQ(log, std::vector<std::string> { "changed" });
    EXPECT_NE(steps().find("      web --> user \"error\"\n      deactivate web\n    }"),
        std::string::npos)
        << steps();
}

TEST_F(SequenceCanvasTest, DraggingBetweenLifelinesAddsAMessage)
{
    auto a = canvas.lifeline_point("user", 9);
    auto b = canvas.lifeline_point("api", 9);
    ASSERT_TRUE(a && b);
    drag(*a, *b);
    EXPECT_EQ(log, std::vector<std::string> { "changed" });
    EXPECT_NE(
        steps().find("    web --> user \"done\"\n    user -> api \"message\"\n"), std::string::npos)
        << steps();
}

TEST_F(SequenceCanvasTest, DraggingAMessagesEndReconnectsIt)
{
    auto p = canvas.step_point(3); // web -> api "check"
    ASSERT_TRUE(p);
    canvas.press(p->x, p->y, 1, { });
    canvas.release(p->x, p->y, { });
    auto end = canvas.end_point(dd::editor::End::Target);
    auto user = canvas.lifeline_point("user", 3);
    ASSERT_TRUE(end && user);
    drag(*end, { user->x, end->y });
    EXPECT_EQ(log, std::vector<std::string> { "changed" });
    EXPECT_NE(steps().find("      web -> user \"check\"\n"), std::string::npos) << steps();
}

TEST_F(SequenceCanvasTest, DraggingAHeadSidewaysWritesOrder)
{
    auto user = canvas.center_of("user");
    auto api = canvas.lifeline_point("api", 0);
    ASSERT_TRUE(user && api);
    drag(*user, { api->x + 30, user->y + 40 });
    EXPECT_EQ(log, std::vector<std::string> { "dropped" });
    EXPECT_NE(session.source().find("  order web api user\n"), std::string::npos)
        << session.source();
}

TEST_F(SequenceCanvasTest, NoConnectHandleInASequenceView)
{
    auto user = canvas.center_of("user");
    ASSERT_TRUE(user);
    canvas.press(user->x, user->y, 1, { });
    canvas.release(user->x, user->y, { });
    EXPECT_EQ(canvas.selection().elements, std::vector<std::string> { "user" });
    EXPECT_FALSE(canvas.handle_point());
}

TEST_F(SequenceCanvasTest, DraggingOneOfSeveralHeadsWritesOrder)
{
    canvas.set_selection({ { "user", "web" }, { } });
    auto user = canvas.center_of("user");
    auto api = canvas.lifeline_point("api", 0);
    ASSERT_TRUE(user && api);
    drag(*user, { api->x + 30, user->y });
    EXPECT_EQ(log, std::vector<std::string> { "dropped" });
    EXPECT_NE(session.source().find("  order web api user\n"), std::string::npos)
        << session.source();
    EXPECT_EQ(session.source().find("pin "), std::string::npos) << session.source();
}

TEST_F(SequenceCanvasTest, ChoosingAStepReportsTheClearedSelection)
{
    std::optional<dd::editor::Selection> reported;
    canvas.callbacks.selected = [&](const dd::editor::Selection& s) { reported = s; };
    canvas.set_selection({ { "user" }, { } });
    reported.reset();
    canvas.set_selected_step(1);
    EXPECT_EQ(canvas.selected_step(), std::optional<std::size_t>(1));
    ASSERT_TRUE(reported);
    EXPECT_TRUE(reported->elements.empty());
}

TEST(SequenceCanvasBoxes, AScenarioOnBoxesKeepsItsSelection)
{
    dd::editor::Session session { std::string(kSource)
        + "\nview boxes of login {\n  layout layered\n}\n" };
    Canvas canvas;
    auto r = session.render("boxes");
    ASSERT_TRUE(r) << r.error().message;
    canvas.show(*r);
    canvas.set_selection({ { "user" }, { } });
    canvas.set_selected_step(0);
    EXPECT_FALSE(canvas.selected_step());
    EXPECT_EQ(canvas.selection().elements, std::vector<std::string> { "user" });
}

} // namespace canvas_sequence_canvas_test
