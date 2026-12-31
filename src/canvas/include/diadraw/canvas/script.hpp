// The gesture scripts' interpreter (src/apps/shell-tests). It is in the core so that every app,
// the web app through the WebAssembly module included, can share it; it knows the app only
// through ScriptShell. The web app's test build (the desktop app's too) runs on it through the
// WebAssembly module.
//
// A script is one command per line (`select shop`, `drag db 300 0 option`, `set tags pii`); the
// interpreter turns each into what a person does (a press, drags and a release on the canvas, a
// field typed into, a menu command) through the ScriptShell the app implements, and logs
// `ok   <line>` or `FAIL <line>` per step, after what an observing step (`selection`, `views`,
// `invalid`, …) saw, then the text and the status. Every app must write the same log as the
// scenario's `.expected` file; the end-to-end runner (src/apps/e2e) writes it the same way through
// accessibility.
#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/base/geometry.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/editor/steps.hpp"

namespace dd::canvas {

/// A fold marker in the text pane: its line (0-based) and whether its block is folded.
struct FoldMarker {
    int line = 0;
    bool folded = false;
};

/// The completion list in the text pane: its labels as it shows them, best first, and the
/// selected one. No labels while it is closed.
struct CompletionList {
    std::vector<std::string> labels;
    std::size_t selected = 0;
};

/// The keys held with a press, a move or a release.
struct Modifiers {
    bool shift = false; ///< add to / remove from the selection; on a resize, keep the proportions
    /// Place a drop by its neighbours, not at the exact spot (Option on macOS, Alt elsewhere).
    bool snap = false;
    /// On a press, add to / remove from the selection only (Command on macOS, Ctrl elsewhere); held
    /// during a move, the drop lines up with neither the guides nor the grid.
    bool toggle = false;
};

/// What either holds: `a` with the keys of `b` held as well.
[[nodiscard]] constexpr Modifiers operator|(Modifiers a, Modifiers b)
{
    return {
        .shift = a.shift || b.shift, .snap = a.snap || b.snap, .toggle = a.toggle || b.toggle
    };
}

/// What the interpreter asks of an app. Points are in the canvas view's coordinates.
class ScriptShell {
public:
    virtual ~ScriptShell() = default;

    // ── Where things are on the canvas ──
    /// An element's middle; nothing when the canvas does not draw it.
    [[nodiscard]] virtual std::optional<Point> center_of(const std::string& element) = 0;
    /// The middle of a relationship's label, or of its line.
    [[nodiscard]] virtual std::optional<Point> label_point(const std::string& relationship) = 0;
    /// Where to press a note, text, box or legend, by its index in the view.
    [[nodiscard]] virtual std::optional<Point> decoration_point(std::size_t index) = 0;
    /// Where to press a `group` block's frame, by the group's id.
    [[nodiscard]] virtual std::optional<Point> group_point(const std::string& group) = 0;
    /// The selected element's connect handle, and the selected line's ends.
    [[nodiscard]] virtual std::optional<Point> handle_point() = 0;
    /// One of the selected line's ends.
    [[nodiscard]] virtual std::optional<Point> end_point(editor::End end) = 0;
    /// The selected element's resize corners, from the top left clockwise; none when it has none.
    [[nodiscard]] virtual std::vector<Point> resize_points() = 0;
    /// The selected element's rotate handle; nothing when it has none.
    [[nodiscard]] virtual std::optional<Point> rotate_point() = 0;
    /// A point in diagram units, on the canvas.
    [[nodiscard]] virtual Point to_view(double x, double y) = 0;
    /// Diagram units per view unit, at the canvas's zoom.
    [[nodiscard]] virtual double units_per_pixel() = 0;
    /// What is selected on the canvas.
    [[nodiscard]] virtual editor::Selection selection() = 0;
    /// Sequence views: where line `line` of the scenario is drawn, a point that picks it; and the
    /// point on `element`'s lifeline at the height of gap `gap`.
    [[nodiscard]] virtual std::optional<Point> step_point(std::size_t line) = 0;
    /// A point on `element`'s lifeline at the height of gap `gap`, as above.
    [[nodiscard]] virtual std::optional<Point> lifeline_point(
        const std::string& element, std::size_t gap) = 0;
    /// Selects nothing, so the panel shows the document's theme and styles.
    virtual void clear_selection() = 0;

    // ── The document's views ──
    /// The document's views, and the one on the canvas.
    [[nodiscard]] virtual std::vector<std::string> views() = 0;
    /// The view on the canvas.
    [[nodiscard]] virtual std::string current_view() = 0;
    /// Puts view `id` on the canvas, as the view picker does.
    virtual void choose_view(const std::string& id) = 0;

    // ── The pointer and the keys on the canvas, as the toolkit reports them ──
    /// A press; `clicks` is 2 for the second press of a double-click, which the interpreter never
    /// follows with a release (a double-click is two clicks, then a press with `clicks` 2).
    virtual void press(Point at, int clicks, Modifiers modifiers) = 0;
    /// Moves the pointer with the button held.
    virtual void drag_to(Point at, Modifiers modifiers) = 0;
    /// Lets the button go.
    virtual void release(Point at, Modifiers modifiers) = 0;
    /// Types `text` into the name or label field a double-click opened and commits it; false when
    /// none is open.
    [[nodiscard]] virtual bool commit_editing(const std::string& text) = 0;
    /// Select All on the canvas.
    virtual void select_all() = 0;
    /// Delete on the canvas: removes the selection.
    virtual void delete_selection() = 0;
    /// View › Grid: shows the grid with that step in diagram units, 0 hides it.
    virtual void set_grid(double step) = 0;
    /// View › Snap to Guides: whether a drag lines up with what else is drawn. Only the canvas's
    /// setting for this window, not the person's saved preference.
    virtual void set_guides(bool on) = 0;

    // ── Menu commands ──
    /// Edit › Undo.
    virtual void undo() = 0;
    /// Edit › Redo.
    virtual void redo() = 0;
    /// Add: an element of `kind` (`process`, `flowchart:loop`); false when Add has no such entry.
    [[nodiscard]] virtual bool add_element(const std::string& kind) = 0;
    /// Edit › Add Port on `element`; false when it cannot have one.
    [[nodiscard]] virtual bool add_port(const std::string& element) = 0;
    /// Edit › Remove from This View on `element`; false when the text stays as it is.
    [[nodiscard]] virtual bool remove_from_view(const std::string& element) = 0;
    /// Edit › Group Selection on what is selected, which opens the new group's title for typing;
    /// false when the text stays as it is.
    [[nodiscard]] virtual bool group_selection() = 0;
    /// Edit › Ungroup on what is selected; false when the text stays as it is.
    [[nodiscard]] virtual bool ungroup_selection() = 0;
    /// Diagram › Layer on what is selected: `command` is `first`, `last` or `same`, for every
    /// element with `tag` unless it is empty, or `release` for Let the Layout Place It. False when
    /// the text stays as it is.
    [[nodiscard]] virtual bool layer(const std::string& command, const std::string& tag) = 0;
    /// Edit › Order, on what is selected: its line `way` "up" or "down" in the text, or, for a
    /// table's row, "in" the row above it or "out" of its row; false when the text stays as it is.
    [[nodiscard]] virtual bool reorder_selection(const std::string& way) = 0;
    /// Edit › Add Provided Interface, or Add Required Interface, on `element`; false when none was
    /// added.
    [[nodiscard]] virtual bool add_interface(const std::string& element, bool provided) = 0;
    /// Edit › Provided ⇄ Required on `relationship`; false when it is not such a line.
    [[nodiscard]] virtual bool switch_interface_line(const std::string& relationship) = 0;
    /// The label Draw as Connectors… suggests for `relationship`'s connectors.
    [[nodiscard]] virtual std::string suggested_connector_label(const std::string& relationship)
        = 0;
    /// Edit › Draw as Connectors… with `label`, or Draw as Line without one.
    virtual void set_connector(
        const std::string& relationship, const std::optional<std::string>& label) = 0;
    /// View › Open Inside on `element`.
    virtual void open_inside(const std::string& element) = 0;
    /// New View… once the person typed `name` into its dialog.
    virtual void new_view(const std::string& name) = 0;
    /// New Sequence Diagram… once the person typed `name` into its dialog.
    virtual void new_scenario(const std::string& name) = 0;
    /// Rename View… once the person typed `name` into its dialog.
    virtual void rename_view(const std::string& name) = 0;
    /// Removes the view on the canvas.
    virtual void remove_view() = 0;
    /// Moves the view on the canvas one place `way` "up" or "down" among the views; false when the
    /// text stays as it is.
    [[nodiscard]] virtual bool move_view(const std::string& way) = 0;
    /// Types `title` into the title field of the scenario that the view on the canvas draws; false
    /// when the text stays as it is.
    [[nodiscard]] virtual bool set_scenario_title(const std::string& title) = 0;
    /// Removes the scenario that the view on the canvas draws; false when the text stays as it is.
    [[nodiscard]] virtual bool remove_scenario() = 0;
    /// Clicks Remove theme in the theme and styles panel, which removes the declared theme that the
    /// view on the canvas is drawn with; false when the text stays as it is.
    [[nodiscard]] virtual bool remove_theme() = 0;
    /// Clicks Add kind in the theme and styles panel and types its name, and what it is built on
    /// unless `base` is empty; false when the text stays as it is.
    [[nodiscard]] virtual bool add_kind(const std::string& name, const std::string& base) = 0;
    /// Clicks the button that removes the kind `name` in the theme and styles panel; false when the
    /// text stays as it is.
    [[nodiscard]] virtual bool remove_kind(const std::string& name) = 0;
    /// Clicks Add import in the theme and styles panel and types `name`, a library's or a file's;
    /// false when the text stays as it is.
    [[nodiscard]] virtual bool add_import(const std::string& name) = 0;
    /// Clicks the button that removes the import of the library known as `name`, or of the file
    /// written so, in the theme and styles panel; false when the text stays as it is.
    [[nodiscard]] virtual bool remove_import(const std::string& name) = 0;
    /// Clear Canvas: the whole text becomes an empty diagram.
    virtual void clear_canvas() = 0;
    /// Remove Import Properties: the text without what an import kept for its own format.
    virtual void remove_import_properties() = 0;
    /// Whether Rename Element… asks for a name for the name at the cursor in the text: a value to
    /// pass to rename_element, which stands for that element. Nothing when there is none, and then
    /// the app says why, as Rename Element… does for a person.
    [[nodiscard]] virtual std::optional<std::string> element_at_caret() = 0;
    /// The same on the canvas, for the one selected element.
    [[nodiscard]] virtual std::optional<std::string> selected_element_to_rename() = 0;
    /// Rename Element… once the person typed `name` into its dialog.
    virtual void rename_element(const std::string& element, const std::string& name) = 0;
    /// Format Document.
    virtual void format_text() = 0;
    /// Indent Size and Wrap Properties (`never`, `80`, …, `always`) for this run (the person's
    /// settings stay as they are); false for a choice the menu does not have.
    [[nodiscard]] virtual bool set_indent(int size) = 0;
    /// Wrap Properties for this run, as above.
    [[nodiscard]] virtual bool set_wrap(const std::string& choice) = 0;
    /// Group Statements on or off for this run, as set_wrap.
    virtual void set_group(bool group) = 0;

    // ── The text pane ──
    /// Appends `line` and a new line at the end of the text, as typing would, as one undo step;
    /// false when the text did not take it.
    [[nodiscard]] virtual bool type_line(const std::string& line) = 0;
    /// Puts the cursor on `line`, `column` (both from 1; the column in the toolkit's text units).
    virtual void place_caret(int line, int column) = 0;
    /// Types `text` at the caret one key at a time, as a person types it, so the completion list
    /// opens, filters and closes as it would; false when the text did not take it.
    [[nodiscard]] virtual bool type_keys(const std::string& text) = 0;
    /// Presses a key in the text pane: `up`, `down`, `pageup`, `pagedown`, `enter`, `tab`,
    /// `escape`, or `complete` (Ctrl+Space; ⌥Esc on macOS); false for any other.
    [[nodiscard]] virtual bool press_text_key(const std::string& key) = 0;
    /// The completion list as it shows.
    [[nodiscard]] virtual CompletionList completions() = 0;
    /// The fold markers beside the text.
    [[nodiscard]] virtual std::vector<FoldMarker> folds() = 0;
    /// Clicks the fold marker on `line` (0-based); false when it has none.
    [[nodiscard]] virtual bool toggle_fold(int line) = 0;

    // ── The side panels ──
    /// Whether the properties panel shows the selected element or relationship (else the theme
    /// and styles panel shows).
    [[nodiscard]] virtual bool inspecting() = 0;
    /// Types `value` into a field of the properties panel and commits it.
    [[nodiscard]] virtual bool set_inspector_field(
        const std::string& field, const std::string& value) = 0;
    /// Types `value` into a field of the properties panel without committing it.
    [[nodiscard]] virtual bool type_inspector_field(
        const std::string& field, const std::string& value) = 0;
    /// The properties panel's fields outlined as invalid, and why.
    [[nodiscard]] virtual std::vector<editor::FieldProblem> invalid_fields() = 0;
    /// Clicks the properties panel's swatch of the predefined style `tag`; false when it shows
    /// none.
    [[nodiscard]] virtual bool click_swatch(const std::string& tag) = 0;
    /// Types `value` into a field of the theme and styles panel and commits it.
    [[nodiscard]] virtual bool set_style_field(const std::string& field, const std::string& value)
        = 0;

    /// The Steps panel's rows as they show: a row the language refused shows what was typed.
    [[nodiscard]] virtual std::vector<editor::StepRow> step_rows() = 0;
    /// The row selected in the Steps panel, or nothing.
    [[nodiscard]] virtual std::optional<std::size_t> selected_step() = 0;
    /// The last step edit's error, or empty.
    [[nodiscard]] virtual std::string step_error() = 0;
    /// Chooses the template labelled `label` from the Steps panel's Add menu.
    [[nodiscard]] virtual bool add_step(const std::string& label) = 0;
    /// Selects a row of the Steps panel.
    virtual void select_step(std::size_t row) = 0;
    /// Types `text` into a row and presses Enter.
    [[nodiscard]] virtual bool type_step(std::size_t row, const std::string& text) = 0;
    /// Presses a Steps panel button: `up`, `down` or `remove`; false when it is off.
    [[nodiscard]] virtual bool press_step_button(const std::string& button) = 0;

    /// View › Show Text Pane and Show Properties Panel, which show or hide them.
    virtual void toggle_text_pane() = 0;
    /// Shows or hides the properties panel.
    virtual void toggle_properties_panel() = 0;
    /// Whether the text pane shows.
    [[nodiscard]] virtual bool text_pane_shown() = 0;
    /// Whether the properties panel shows.
    [[nodiscard]] virtual bool properties_panel_shown() = 0;
    /// Whether the menu's check marks agree with what shows (true where the menu has none).
    [[nodiscard]] virtual bool panel_checks_agree() = 0;

    // ── What the log ends with ──
    /// The document's text.
    [[nodiscard]] virtual std::string text() = 0;
    /// What the status bar says.
    [[nodiscard]] virtual std::string status() = 0;
};

/// The script's words: the line split on white space.
[[nodiscard]] std::vector<std::string> script_words(std::string_view line);

/// A script run one step at a time, for an app that must let itself settle between steps (the web
/// app draws what a step changed on the next frame). run_script is the same run in one go.
class ScriptRun {
public:
    /// A run in `shell`, which must outlive it.
    explicit ScriptRun(ScriptShell& shell);
    ~ScriptRun();
    ScriptRun(const ScriptRun&) = delete;
    ScriptRun& operator=(const ScriptRun&) = delete;
    ScriptRun(ScriptRun&&) = delete;
    ScriptRun& operator=(ScriptRun&&) = delete;

    /// Performs one line of the script (nothing for a blank line or a comment) and logs it. The
    /// shell must not call back into its run while a step is under way.
    void step(std::string_view line);
    /// The log, ended with the text and the status. The run ends here: call it once, last.
    [[nodiscard]] std::string finish();

private:
    class Run;
    std::unique_ptr<Run> run_;
};

/// Runs `script` against `shell` and returns its log.
[[nodiscard]] std::string run_script(ScriptShell& shell, std::string_view script);

} // namespace dd::canvas
