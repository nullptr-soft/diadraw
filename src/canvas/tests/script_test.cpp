// The shared gesture-script interpreter (diadraw/canvas/script.hpp), against a shell that records
// what it is asked to do: every app's log comes from here, so its parsing, its gestures and its
// log format are checked once. The shell draws two elements and their line at fixed points, and
// selects what a press lands on, as a canvas does.

#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "diadraw/canvas/script.hpp"

namespace script_test {

using namespace dd;
using namespace dd::canvas;

namespace {

    const std::string kSource = R"(model {
  user = person "Customer"
  shop = system "Shop"
  user -> shop "browses"
}

view main {
  include *
}
)";

    /// Where the shell draws each element's middle, and the line's label, in view coordinates.
    const std::map<std::string, Point> kCenters { { "user", { 100, 100 } },
        { "shop", { 300, 100 } } };
    constexpr Point kLabel { 200, 100 };

    /// A shell that writes down every call the interpreter makes. A press on an element's middle
    /// selects it (with Command/Ctrl, adds it or takes it out); a press anywhere else selects
    /// nothing, unless it is on the selected element's resize corners.
    class RecordingShell final : public ScriptShell {
    public:
        std::vector<std::string> calls;
        bool inspector = false;
        std::string status_line;

        std::optional<Point> center_of(const std::string& element) override
        {
            auto it = kCenters.find(element);
            return it == kCenters.end() ? std::nullopt : std::optional<Point>(it->second);
        }
        std::optional<Point> label_point(const std::string& relationship) override
        {
            return relationship == "user->shop" ? std::optional<Point>(kLabel) : std::nullopt;
        }
        std::optional<Point> decoration_point(std::size_t) override { return std::nullopt; }
        std::optional<Point> handle_point() override { return std::nullopt; }
        std::optional<Point> end_point(editor::End) override { return std::nullopt; }
        std::vector<Point> resize_points() override
        {
            if (selection_.elements.size() != 1) {
                return { };
            }
            const Point c = kCenters.at(selection_.elements.front());
            return { { c.x - 40, c.y - 20 }, { c.x + 40, c.y - 20 }, { c.x + 40, c.y + 20 },
                { c.x - 40, c.y + 20 } };
        }
        Point to_view(double x, double y) override { return { x, y }; }
        double units_per_pixel() override { return 1; }
        editor::Selection selection() override { return selection_; }
        std::optional<Point> step_point(std::size_t) override { return std::nullopt; }
        std::optional<Point> lifeline_point(const std::string&, std::size_t) override
        {
            return std::nullopt;
        }
        void clear_selection() override
        {
            selection_ = { };
            calls.push_back("clear-selection");
        }

        std::vector<std::string> views() override { return { "main" }; }
        std::string current_view() override { return "main"; }
        void choose_view(const std::string& id) override { calls.push_back("view " + id); }

        void press(Point at, int clicks, Modifiers m) override
        {
            calls.push_back("press " + std::to_string(clicks) + (m.toggle ? " toggle" : "")
                + (m.snap ? " snap" : "") + (m.shift ? " shift" : ""));
            if (clicks != 1) {
                return;
            }
            const auto corners = resize_points();
            if (std::find(corners.begin(), corners.end(), at) != corners.end()) {
                return;
            }
            for (const auto& [id, center] : kCenters) {
                if (center == at) {
                    auto& elements = selection_.elements;
                    auto found = std::find(elements.begin(), elements.end(), id);
                    if (!m.toggle) {
                        elements = { id };
                    } else if (found == elements.end()) {
                        elements.push_back(id);
                    } else {
                        elements.erase(found);
                    }
                    return;
                }
            }
            selection_ = { };
        }
        void drag_to(Point, Modifiers m) override
        {
            calls.push_back(m.toggle ? "drag toggle" : "drag");
        }
        void release(Point, Modifiers m) override
        {
            calls.push_back(m.toggle ? "release toggle" : "release");
        }
        bool commit_editing(const std::string& text) override
        {
            calls.push_back("commit " + text);
            return true;
        }
        void select_all() override { calls.push_back("select-all"); }
        void delete_selection() override { calls.push_back("delete"); }
        void set_grid(double step) override
        {
            calls.push_back("grid " + std::to_string(static_cast<int>(step)));
        }
        /// As the person left View › Snap to Guides (on), until the script sets it.
        bool guides = true;
        void set_guides(bool on) override { guides = on; }

        void undo() override { calls.push_back("undo"); }
        void redo() override { calls.push_back("redo"); }
        bool add_element(const std::string& kind) override
        {
            calls.push_back("add " + kind);
            return kind != "nosuchkind";
        }
        bool add_port(const std::string&) override { return false; }
        bool remove_from_view(const std::string& element) override
        {
            calls.push_back("leave out " + element);
            return element != "nowhere";
        }
        bool add_interface(const std::string& element, bool provided) override
        {
            calls.push_back(std::string(provided ? "provided " : "required ") + element);
            return element != "nowhere";
        }
        bool switch_interface_line(const std::string& relationship) override
        {
            calls.push_back("switch " + relationship);
            return false;
        }
        std::string suggested_connector_label(const std::string&) override { return "P1"; }
        void set_connector(
            const std::string& relationship, const std::optional<std::string>& label) override
        {
            calls.push_back("connectors " + relationship + " " + label.value_or("(line)"));
            if (label) {
                connected_ = true;
            }
        }
        void open_inside(const std::string&) override { }
        void new_view(const std::string&) override { }
        void new_scenario(const std::string&) override { }
        void rename_view(const std::string&) override { }
        void remove_view() override { }
        void clear_canvas() override { }
        std::optional<std::string> element_at_caret() override { return std::nullopt; }
        std::optional<std::string> selected_element_to_rename() override { return "shop"; }
        void rename_element(const std::string& element, const std::string& name) override
        {
            calls.push_back("rename " + element + " " + name);
        }
        void format_text() override { }
        bool set_indent(int size) override
        {
            calls.push_back("indent " + std::to_string(size));
            return size == 2 || size == 4;
        }
        bool set_wrap(const std::string& choice) override { return choice == "always"; }
        void set_group(bool group) override { calls.push_back(group ? "group on" : "group off"); }

        bool type_line(const std::string& line) override
        {
            calls.push_back("type " + line);
            return true;
        }
        void place_caret(int line, int column) override
        {
            calls.push_back("caret " + std::to_string(line) + " " + std::to_string(column));
        }
        bool type_keys(const std::string& text) override
        {
            calls.push_back("keys [" + text + "]");
            return true;
        }
        bool press_text_key(const std::string& key) override
        {
            calls.push_back("key " + key);
            return key == "down";
        }
        CompletionList completions() override
        {
            if (!completing) {
                return { };
            }
            CompletionList list { { }, 1 };
            for (int i = 0; i < 10; ++i) {
                list.labels.push_back("k" + std::to_string(i));
            }
            return list;
        }
        bool completing = false;
        std::vector<FoldMarker> folds() override { return { { 1, false }, { 7, true } }; }
        bool toggle_fold(int line) override { return line == 1; }

        bool inspecting() override { return inspector; }
        bool set_inspector_field(const std::string& field, const std::string& value) override
        {
            calls.push_back("inspector " + field + "=" + value);
            return true;
        }
        bool type_inspector_field(const std::string& field, const std::string& value) override
        {
            calls.push_back("type-field " + field + "=" + value);
            return true;
        }
        std::vector<editor::FieldProblem> invalid_fields() override
        {
            return { { "id", "not a name" } };
        }
        bool click_swatch(const std::string& tag) override
        {
            calls.push_back("look " + tag);
            return true;
        }
        bool set_style_field(const std::string& field, const std::string& value) override
        {
            calls.push_back("style " + field + "=" + value);
            return true;
        }

        std::vector<editor::StepRow> step_rows() override
        {
            editor::StepRow a;
            a.text = "alt \"ok\"";
            editor::StepRow b;
            b.text = "user -> web";
            b.depth = 1;
            return { a, b };
        }
        std::optional<std::size_t> selected_step() override { return selected_; }
        std::string step_error() override { return "a step error"; }
        bool add_step(const std::string&) override { return false; }
        void select_step(std::size_t row) override { selected_ = row; }
        bool type_step(std::size_t row, const std::string& text) override
        {
            calls.push_back("step " + std::to_string(row) + " " + text);
            return true;
        }
        bool press_step_button(const std::string&) override { return false; }

        void toggle_text_pane() override { text_shown_ = !text_shown_; }
        void toggle_properties_panel() override { }
        bool text_pane_shown() override { return text_shown_; }
        bool properties_panel_shown() override { return true; }
        bool panel_checks_agree() override { return true; }

        std::string text() override { return kSource + (connected_ ? "// connected\n" : ""); }
        std::string status() override { return status_line; }

    private:
        editor::Selection selection_;
        bool text_shown_ = true;
        bool connected_ = false;
        std::optional<std::size_t> selected_;
    };

} // namespace

TEST(Script, SplitsWordsOnWhiteSpace)
{
    EXPECT_EQ(script_words("  type    note   =\tx\r"),
        (std::vector<std::string> { "type", "note", "=", "x" }));
    EXPECT_TRUE(script_words("   ").empty());
}

TEST(Script, LogsEachStepThenTheTextAndTheStatus)
{
    RecordingShell shell;
    shell.status_line = "a message";
    const std::string log
        = run_script(shell, "# a comment\n\nselect shop\nselect nowhere\nnonsense\n");
    EXPECT_EQ(log,
        "ok   select shop\nFAIL select nowhere\nFAIL nonsense\n--- text\n" + kSource
            + "--- status\na message\n");
}

TEST(Script, ClicksAndDragsAsTheToolkitsReportThem)
{
    RecordingShell shell;
    (void)run_script(
        shell, "select shop\nadd-select user\ndrag shop 30 0 option\nrename shop Store\n");
    EXPECT_EQ(shell.calls,
        (std::vector<std::string> { "press 1", "release", "press 1 toggle", "release toggle",
            "press 1 snap", "drag", "drag", "drag", "drag", "drag", "release", "press 2",
            "commit Store" }));
}

TEST(Script, WritesWhatObservingStepsSeeBeforeTheirLine)
{
    RecordingShell shell;
    const std::string log = run_script(shell, "views\ninvalid\nfolds\ntext-pane\npanels\n");
    EXPECT_EQ(log.substr(0, log.find("--- text")),
        "views: main*\nok   views\n"
        "invalid: id\n  id: not a name\nok   invalid\n"
        "folds: 2 8*\nok   folds\n"
        "ok   text-pane\n"
        "panels: properties\nok   panels\n");
}

TEST(Script, TypesKeysAndShowsTheCompletionList)
{
    RecordingShell shell;
    std::string log
        = run_script(shell, "keys \\s\\suser ->\\s\ntext-key down\ntext-key f13\ncompletions\n");
    EXPECT_EQ(
        shell.calls, (std::vector<std::string> { "keys [  user -> ]", "key down", "key f13" }));
    EXPECT_EQ(log.substr(0, log.find("--- text")),
        "ok   keys \\s\\suser ->\\s\nok   text-key down\nFAIL text-key f13\ncompletions: none\nok  "
        " completions\n");
    shell.completing = true;
    log = run_script(shell, "completions\n");
    EXPECT_EQ(log.substr(0, log.find("--- text")),
        "completions: k0 k1* k2 k3 k4 k5 k6 k7 +2\nok   completions\n");
}

TEST(Script, TypesABackslashAsKeys)
{
    RecordingShell shell;
    (void)run_script(shell, "keys a\\\\sb\nkeys c\\\n");
    EXPECT_EQ(shell.calls, (std::vector<std::string> { "keys [a\\sb]", "keys [c\\]" }));
}

TEST(Script, TypesIntoThePanelThatShows)
{
    RecordingShell shell;
    (void)run_script(shell, "set theme dark\n");
    shell.inspector = true;
    (void)run_script(shell, "set props owner=Ann\\ntier=1\nenter id 2bad\n");
    EXPECT_EQ(shell.calls,
        (std::vector<std::string> {
            "style theme=dark", "inspector props=owner=Ann\ntier=1", "type-field id=2bad" }));
}

TEST(Script, ClicksASwatchOnlyWhenThePropertiesPanelShows)
{
    RecordingShell shell;
    const std::string hidden = run_script(shell, "look blue\n");
    EXPECT_EQ(hidden.substr(0, hidden.find('\n')), "FAIL look blue");
    shell.inspector = true;
    (void)run_script(shell, "look blue\nlook blue ellipse\n");
    EXPECT_EQ(shell.calls, (std::vector<std::string> { "look blue", "look blue ellipse" }));
}

TEST(Script, FailsOnWordsThatAreNotNumbersRatherThanThrowing)
{
    RecordingShell shell;
    const std::string log = run_script(shell,
        "drag shop x 0\ngrid wide\nindent 2.5\nfold nine\ncaret 0 1\nband 0 0 1\nindent 1e20\nfold "
        "nan\n"
        "caret inf 1\nfold -2147483648\nindent 99999999999\ndrag shop 1e999 0\ngrid nan\nwrap "
        "sometimes\n"
        "group-statements on\n");
    EXPECT_EQ(log.substr(0, log.find("--- text")),
        "FAIL drag shop x 0\nFAIL grid wide\nFAIL indent 2.5\nFAIL fold nine\nFAIL caret 0 1\nFAIL "
        "band 0 0 1\n"
        "FAIL indent 1e20\nFAIL fold nan\nFAIL caret inf 1\nFAIL fold -2147483648\nFAIL indent "
        "99999999999\n"
        "FAIL drag shop 1e999 0\nFAIL grid nan\nFAIL wrap sometimes\nFAIL group-statements on\n");
    EXPECT_TRUE(shell.calls.empty());
}

TEST(Script, FitsWithTwoClicksAndThenADoubleClick)
{
    RecordingShell shell;
    const std::string log = run_script(shell, "fit shop\n");
    EXPECT_EQ(log.substr(0, log.find("--- text")), "ok   fit shop\n");
    // Select it, then the corner as the toolkits report a double-click.
    EXPECT_EQ(shell.calls,
        (std::vector<std::string> {
            "press 1", "release", "press 1", "release", "press 1", "release", "press 2" }));
}

TEST(Script, DrawingAsConnectorsIsOkOnlyWhenTheTextChanges)
{
    RecordingShell shell;
    const std::string log = run_script(
        shell, "draw-line user->shop\nconnectors user->shop\nconnectors user->shop Q\n");
    EXPECT_EQ(log.substr(0, log.find("--- text")),
        "FAIL draw-line user->shop\nok   connectors user->shop\nFAIL connectors user->shop Q\n");
    EXPECT_EQ(shell.calls,
        (std::vector<std::string> { "connectors user->shop (line)", "connectors user->shop P1",
            "connectors user->shop Q" }));
}

TEST(Script, InterfaceCommandsSayWhichOne)
{
    RecordingShell shell;
    const std::string log = run_script(shell,
        "provided-interface shop\nrequired-interface nowhere\nswitch-interface user->shop\n");
    EXPECT_EQ(log.substr(0, log.find("--- text")),
        "ok   provided-interface shop\nFAIL required-interface nowhere\nFAIL switch-interface "
        "user->shop\n");
    EXPECT_EQ(shell.calls,
        (std::vector<std::string> { "provided shop", "required nowhere", "switch user->shop" }));
}

TEST(Script, RemoveFromViewNamesTheElement)
{
    RecordingShell shell;
    const std::string log
        = run_script(shell, "remove-from-view shop\nremove-from-view nowhere\nremove-from-view\n");
    EXPECT_EQ(log.substr(0, log.find("--- text")),
        "ok   remove-from-view shop\nFAIL remove-from-view nowhere\nFAIL remove-from-view\n");
    EXPECT_EQ(shell.calls, (std::vector<std::string> { "leave out shop", "leave out nowhere" }));
}

TEST(Script, LogsTheStepsWithTheSelectedRowAndTheError)
{
    RecordingShell shell;
    const std::string log
        = run_script(shell, "select-step 3\nselect-step 2\nedit-step 1 activate api\nsteps\n");
    EXPECT_EQ(log.substr(0, log.find("--- text")),
        "FAIL select-step 3\nok   select-step 2\nok   edit-step 1 activate api\n"
        "steps:\n   alt \"ok\"\n  *  user -> web\n  error: a step error\nok   steps\n");
}

TEST(Script, ReadsEveryNewLineInAFieldValue)
{
    RecordingShell shell;
    shell.inspector = true;
    (void)run_script(shell, "set compartments a\\nb\\nc\n");
    EXPECT_EQ(shell.calls, (std::vector<std::string> { "inspector compartments=a\nb\nc" }));
}

TEST(Script, RenamesTheSelectedElementButNothingAtTheCaret)
{
    RecordingShell shell;
    const std::string log = run_script(shell, "rename-selected store\nrename-at store\n");
    EXPECT_EQ(
        log.substr(0, log.find("--- text")), "ok   rename-selected store\nFAIL rename-at store\n");
    EXPECT_EQ(shell.calls, (std::vector<std::string> { "rename shop store" }));
}

TEST(Script, StylesClearsTheSelection)
{
    RecordingShell shell;
    (void)run_script(shell, "select shop\nstyles\n");
    EXPECT_TRUE(shell.selection().elements.empty());
    ASSERT_FALSE(shell.calls.empty());
    EXPECT_EQ(shell.calls.back(), "clear-selection");
}

TEST(Script, IsOkWhenTheShellTakesTheChoice)
{
    RecordingShell shell;
    const std::string log = run_script(shell,
        "add process\nadd nosuchkind\nindent 4\nindent 5\nwrap always\ngroup-statements true\n");
    EXPECT_EQ(log.substr(0, log.find("--- text")),
        "ok   add process\nFAIL add nosuchkind\nok   indent 4\nFAIL indent 5\nok   wrap always\n"
        "ok   group-statements true\n");
}

TEST(Script, PerformsEachStepBeforeTheNextAndLogsAtTheEnd)
{
    RecordingShell shell;
    ScriptRun run(shell);
    run.step("select shop");
    EXPECT_EQ(shell.calls, (std::vector<std::string> { "press 1", "release" }));
    run.step("# a comment");
    run.step("drag shop 30 0");
    EXPECT_EQ(shell.calls.size(), 2U + 7U); // the drag's press, five moves and release
    run.step("nonsense");
    EXPECT_EQ(run.finish(),
        "ok   select shop\nok   drag shop 30 0\nFAIL nonsense\n--- text\n" + shell.text()
            + "--- status\n\n");
}

TEST(Script, StartsWithoutGuidesAndDragsWithCommandHeld)
{
    RecordingShell shell;
    ScriptRun run(shell);
    EXPECT_TRUE(shell.guides); // untouched until the script runs
    run.step("# a comment first");
    EXPECT_FALSE(shell.guides);
    run.step("guides on");
    EXPECT_TRUE(shell.guides);
    run.step("drag shop 30 0 command");
    // Command/Ctrl comes in once the drag has started: at the press it would toggle the selection.
    ASSERT_EQ(shell.calls.size(), 7U);
    EXPECT_EQ(shell.calls.front(), "press 1");
    EXPECT_EQ(shell.calls[1], "drag toggle");
    EXPECT_EQ(shell.calls.back(), "release toggle");
    run.step("guides off");
    EXPECT_FALSE(shell.guides);
    run.step("guides maybe");
    const std::string log = run.finish();
    EXPECT_EQ(log.substr(0, log.find("--- text")),
        "ok   guides on\nok   drag shop 30 0 command\nok   guides off\nFAIL guides maybe\n");
}

} // namespace script_test
