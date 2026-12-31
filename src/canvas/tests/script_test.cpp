// The shared gesture-script interpreter (diadraw/canvas/script.hpp), against a shell that records
// what it is asked to do: every app's log comes from here, so its parsing, its gestures and its
// log format are checked once. The shell draws two elements and their line at fixed points, and
// selects what a press lands on, as a canvas does.

#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <string_view>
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
    constexpr Point kNote { 100, 300 }; ///< its one note
    constexpr Point kFrame { 200, 300 }; ///< the frame of its one group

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
        std::optional<Point> decoration_point(std::size_t index) override
        {
            return index == 0 ? std::optional<Point>(kNote) : std::nullopt;
        }
        std::optional<Point> group_point(const std::string& group) override
        {
            return group == "Backend" ? std::optional<Point>(kFrame) : std::nullopt;
        }
        std::optional<Point> handle_point() override { return std::nullopt; }
        std::optional<Point> end_point(editor::End end) override
        {
            return end == editor::End::Source ? std::optional<Point>({ kLabel.x - 50, kLabel.y })
                                              : std::nullopt;
        }
        std::vector<Point> resize_points() override
        {
            const bool note = !selection_.decorations.empty();
            if (!note && selection_.elements.size() != 1) {
                return { };
            }
            const Point c = note ? kNote : kCenters.at(selection_.elements.front());
            return { { c.x - 40, c.y - 20 }, { c.x + 40, c.y - 20 }, { c.x + 40, c.y + 20 },
                { c.x - 40, c.y + 20 } };
        }
        std::optional<Point> rotate_point() override
        {
            const auto corners = resize_points();
            return corners.empty() ? std::nullopt
                                   : std::optional(Point { corners[1].x + 20, corners[1].y - 20 });
        }
        std::optional<Point> let_go; ///< where the last press ended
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
            if (at == kNote) {
                selection_ = { };
                selection_.decorations = { 0 };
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
        void release(Point at, Modifiers m) override
        {
            let_go = at;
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
        bool group_selection() override
        {
            calls.push_back("group");
            return true;
        }
        bool ungroup_selection() override
        {
            calls.push_back("ungroup");
            return false;
        }
        bool layer(const std::string& command, const std::string& tag) override
        {
            calls.push_back("layer " + command + "/" + tag);
            return command != "middle";
        }
        bool reorder_selection(const std::string& way) override
        {
            calls.push_back("reorder " + way);
            return way != "sideways";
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
        bool move_view(const std::string& way) override
        {
            calls.push_back("move-view " + way);
            return way == "up";
        }
        bool set_scenario_title(const std::string& title) override
        {
            calls.push_back("scenario-title [" + title + "]");
            return !title.empty();
        }
        bool remove_scenario() override
        {
            calls.push_back("remove-scenario");
            return true;
        }
        bool remove_theme() override
        {
            calls.push_back("remove-theme");
            return false;
        }
        bool add_kind(const std::string& name, const std::string& base) override
        {
            calls.push_back("add-kind " + name + " [" + base + "]");
            return true;
        }
        bool remove_kind(const std::string& name) override
        {
            calls.push_back("remove-kind " + name);
            return false;
        }
        bool add_import(const std::string& name) override
        {
            calls.push_back("add-import " + name);
            return true;
        }
        bool remove_import(const std::string& name) override
        {
            calls.push_back("remove-import " + name);
            return false;
        }
        void clear_canvas() override { }
        void remove_import_properties() override { }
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

TEST(Script, DragsANoteOntoAnElementAndByItsCorners)
{
    RecordingShell shell;
    const auto let_go = [&](std::string_view line) {
        shell.let_go.reset();
        const std::string log = run_script(shell, std::string(line) + "\n");
        EXPECT_TRUE(log.starts_with("ok   ")) << log;
        return shell.let_go;
    };
    EXPECT_EQ(let_go("attach-decoration 0 shop left"), (Point { 288, 100 }));
    EXPECT_EQ(let_go("attach-decoration 0 shop below"), (Point { 300, 112 }));
    EXPECT_EQ(let_go("resize-decoration 0 20 -5"), (Point { 160, 315 }));
    EXPECT_EQ(let_go("fit-decoration 0"), (Point { 60, 280 }));
    const std::string log = run_script(shell,
        "attach-decoration 0 shop over\nattach-decoration 0 nowhere left\n"
        "attach-decoration 1 shop left\nresize-decoration 1 20 20\n"
        "resize-decoration 0 wide 20\nfit-decoration 1\n");
    EXPECT_EQ(log.find("ok   "), std::string::npos) << log;
}

TEST(Script, DragsAnEndOfALineItSelectsFirst)
{
    RecordingShell shell;
    const std::string log = run_script(shell,
        "drag-end user->shop source 20 -10\ndrag-end user->shop target 20 -10\ndrag-end user->shop "
        "middle 20 0\ndrag-end shop->user source 20 0\ndrag-end user->shop source 20\n");
    EXPECT_EQ(log.substr(0, log.find("--- text")),
        "ok   drag-end user->shop source 20 -10\nFAIL drag-end user->shop target 20 -10\nFAIL "
        "drag-end user->shop middle 20 0\nFAIL drag-end shop->user source 20 0\nFAIL drag-end "
        "user->shop source 20\n");
    // The second only selects the line: that end has no handle here.
    EXPECT_EQ(shell.calls,
        (std::vector<std::string> { "press 1", "release", "press 1", "drag", "drag", "drag", "drag",
            "drag", "release", "press 1", "release" }));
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

TEST(Script, GroupsAreMadeNamedAndDissolved)
{
    RecordingShell shell;
    const std::string log = run_script(shell,
        "select-group Backend\nselect-group nowhere\ngroup-selection\ntype-title Data stores\n"
        "rename-group Backend Two words\nrename-group nowhere X\nungroup\n");
    EXPECT_EQ(log.substr(0, log.find("--- text")),
        "ok   select-group Backend\nFAIL select-group nowhere\nok   group-selection\n"
        "ok   type-title Data stores\nok   rename-group Backend Two words\n"
        "FAIL rename-group nowhere X\nFAIL ungroup\n");
    EXPECT_EQ(shell.calls,
        (std::vector<std::string> { "press 1", "release", "group", "commit Data stores", "press 2",
            "commit Two words", "ungroup" }));
}

TEST(Script, PutsWhatIsSelectedInALayer)
{
    RecordingShell shell;
    const std::string log
        = run_script(shell, "layer first\nlayer last two words\nlayer middle\nlayer\n");
    EXPECT_EQ(log.substr(0, log.find("--- text")),
        "ok   layer first\nok   layer last two words\nFAIL layer middle\nFAIL layer\n");
    EXPECT_EQ(shell.calls,
        (std::vector<std::string> { "layer first/", "layer last/two words", "layer middle/" }));
}

TEST(Script, ReorderNamesTheWayTheSelectionMoves)
{
    RecordingShell shell;
    const std::string log
        = run_script(shell, "reorder up\nreorder out\nreorder sideways\nreorder\n");
    EXPECT_EQ(log.substr(0, log.find("--- text")),
        "ok   reorder up\nok   reorder out\nFAIL reorder sideways\nFAIL reorder\n");
    EXPECT_EQ(shell.calls,
        (std::vector<std::string> { "reorder up", "reorder out", "reorder sideways" }));
}

TEST(Script, MoveViewNamesTheWayTheViewMoves)
{
    RecordingShell shell;
    const std::string log = run_script(shell, "move-view up\nmove-view down\nmove-view\n");
    EXPECT_EQ(log.substr(0, log.find("--- text")),
        "ok   move-view up\nFAIL move-view down\nFAIL move-view\n");
    EXPECT_EQ(shell.calls, (std::vector<std::string> { "move-view up", "move-view down" }));
}

TEST(Script, AThemeGoesFromThePanelOfAnEmptySelection)
{
    RecordingShell shell;
    const std::string log = run_script(shell, "remove-theme\n");
    EXPECT_EQ(log.substr(0, log.find("--- text")), "FAIL remove-theme\n");
    EXPECT_EQ(shell.calls, (std::vector<std::string> { "clear-selection", "remove-theme" }));
}

TEST(Script, KindsAreAddedAndRemovedInThePanelOfAnEmptySelection)
{
    RecordingShell shell;
    const std::string log
        = run_script(shell, "add-kind phase\nadd-kind step system\nremove-kind phase\n");
    EXPECT_EQ(log.substr(0, log.find("--- text")),
        "ok   add-kind phase\nok   add-kind step system\nFAIL remove-kind phase\n");
    EXPECT_EQ(shell.calls,
        (std::vector<std::string> { "clear-selection", "add-kind phase []", "clear-selection",
            "add-kind step [system]", "clear-selection", "remove-kind phase" }));
}

TEST(Script, ImportsAreAddedAndRemovedInThePanelOfAnEmptySelection)
{
    RecordingShell shell;
    const std::string log = run_script(shell, "add-import uml\nremove-import people.draw\n");
    EXPECT_EQ(log.substr(0, log.find("--- text")),
        "ok   add-import uml\nFAIL remove-import people.draw\n");
    EXPECT_EQ(shell.calls,
        (std::vector<std::string> {
            "clear-selection", "add-import uml", "clear-selection", "remove-import people.draw" }));
}

TEST(Script, AScenarioTakesATitleOfSeveralWordsAndGoes)
{
    RecordingShell shell;
    const std::string log
        = run_script(shell, "scenario-title Log in\nscenario-title\nremove-scenario\n");
    EXPECT_EQ(log.substr(0, log.find("--- text")),
        "ok   scenario-title Log in\nFAIL scenario-title\nok   remove-scenario\n");
    EXPECT_EQ(shell.calls,
        (std::vector<std::string> {
            "scenario-title [Log in]", "scenario-title []", "remove-scenario" }));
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

TEST(Script, RotateDragsTheRoundHandleRoundTheMiddle)
{
    RecordingShell shell;
    ScriptRun run(shell);
    run.step("rotate shop 90");
    EXPECT_EQ(shell.calls.size(), 2U + 7U); // the click, then the drag
    // From 60 right and 40 up of the middle at 300, 100.
    ASSERT_TRUE(shell.let_go);
    EXPECT_NEAR(shell.let_go->x, 340, 1e-9);
    EXPECT_NEAR(shell.let_go->y, 160, 1e-9);
    run.step("rotate shop far");
    run.step("rotate nothing 90");
    const std::string log = run.finish();
    EXPECT_EQ(log.substr(0, log.find("--- text")),
        "ok   rotate shop 90\nFAIL rotate shop far\nFAIL rotate nothing 90\n");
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
