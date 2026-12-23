// The gesture scripts' interpreter (src/apps/shell-tests). It is in the core so that every app,
// the web app through the WebAssembly module included, can share it; it knows the app only
// through ScriptShell. The macOS, GTK and WinUI apps run on it, and the web app's test build
// through the WebAssembly module.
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
#include "diadraw/canvas/canvas.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/editor/steps.hpp"

namespace dd::complete {
class Completer;
}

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

/// The list a completer shows, as `completions` logs it.
[[nodiscard]] CompletionList completion_list(const complete::Completer& completer);

/// What the interpreter asks of an app. Points are in the canvas view's coordinates. A native
/// app, whose canvas is a `Canvas`, derives from CanvasScriptShell, which answers the canvas
/// questions from it; an app whose canvas is not a `Canvas`
/// derives from ScriptShell and answers them itself.
class ScriptShell {
public:
    virtual ~ScriptShell() = default;

    // ── Where things are on the canvas (as Canvas's helpers of the same names say) ──
    /// An element's middle; nothing when the canvas does not draw it.
    [[nodiscard]] virtual std::optional<Point> center_of(const std::string& element) = 0;
    /// The middle of a relationship's label, or of its line.
    [[nodiscard]] virtual std::optional<Point> label_point(const std::string& relationship) = 0;
    /// Where to press a note, text, box or legend, by its index in the view
    /// (Canvas::decoration_point).
    [[nodiscard]] virtual std::optional<Point> decoration_point(std::size_t index) = 0;
    /// The selected element's connect handle, and the selected line's ends.
    [[nodiscard]] virtual std::optional<Point> handle_point() = 0;
    [[nodiscard]] virtual std::optional<Point> end_point(editor::End end) = 0;
    /// The selected element's resize corners, from the top left clockwise; none when it has none.
    [[nodiscard]] virtual std::vector<Point> resize_points() = 0;
    /// A point in diagram units, on the canvas.
    [[nodiscard]] virtual Point to_view(double x, double y) = 0;
    /// Diagram units per view unit, at the canvas's zoom.
    [[nodiscard]] virtual double units_per_pixel() = 0;
    [[nodiscard]] virtual editor::Selection selection() = 0;
    /// Sequence views: where line `line` of the scenario is drawn, a point that picks it; and the
    /// point on `element`'s lifeline at the height of gap `gap` (Canvas::step_point,
    /// lifeline_point).
    [[nodiscard]] virtual std::optional<Point> step_point(std::size_t line) = 0;
    [[nodiscard]] virtual std::optional<Point> lifeline_point(
        const std::string& element, std::size_t gap) = 0;
    /// Selects nothing, so the panel shows the document's theme and styles.
    virtual void clear_selection() = 0;

    // ── The document's views ──
    /// The document's views, and the one on the canvas.
    [[nodiscard]] virtual std::vector<std::string> views() = 0;
    [[nodiscard]] virtual std::string current_view() = 0;
    /// Puts view `id` on the canvas, as the view picker does.
    virtual void choose_view(const std::string& id) = 0;

    // ── The pointer and the keys on the canvas, as the toolkit reports them ──
    /// A press; `clicks` is 2 for the second press of a double-click, which the interpreter never
    /// follows with a release (a double-click is two clicks, then a press with `clicks` 2).
    virtual void press(Point at, int clicks, Modifiers modifiers) = 0;
    virtual void drag_to(Point at, Modifiers modifiers) = 0;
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
    virtual void undo() = 0;
    virtual void redo() = 0;
    /// Add: an element of `kind` (`process`, `flowchart:loop`); false when Add has no such entry.
    [[nodiscard]] virtual bool add_element(const std::string& kind) = 0;
    /// Edit › Add Port on `element`; false when it cannot have one.
    [[nodiscard]] virtual bool add_port(const std::string& element) = 0;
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
    virtual void new_view(const std::string& name) = 0;
    /// New Sequence Diagram… once the person typed `name` into its dialog.
    virtual void new_scenario(const std::string& name) = 0;
    virtual void rename_view(const std::string& name) = 0;
    virtual void remove_view() = 0;
    virtual void clear_canvas() = 0;
    /// The element Rename Element… acts on in the text (named at the cursor), or on the canvas
    /// (the one selected element); nothing when there is none, and then the app says why, as
    /// Rename Element… does for a person.
    [[nodiscard]] virtual std::optional<std::string> element_at_caret() = 0;
    [[nodiscard]] virtual std::optional<std::string> selected_element_to_rename() = 0;
    /// Rename Element… once the person typed `name` into its dialog.
    virtual void rename_element(const std::string& element, const std::string& name) = 0;
    /// Format Document.
    virtual void format_text() = 0;
    /// Indent Size and Wrap Properties (`never`, `80`, …, `always`) for this run (the person's
    /// settings stay as they are); false for a choice the menu does not have.
    [[nodiscard]] virtual bool set_indent(int size) = 0;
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
    [[nodiscard]] virtual CompletionList completions() = 0;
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
    [[nodiscard]] virtual std::optional<std::size_t> selected_step() = 0;
    /// The last step edit's error, or empty.
    [[nodiscard]] virtual std::string step_error() = 0;
    /// Chooses the template labelled `label` from the Steps panel's Add menu.
    [[nodiscard]] virtual bool add_step(const std::string& label) = 0;
    virtual void select_step(std::size_t row) = 0;
    /// Types `text` into a row and presses Enter.
    [[nodiscard]] virtual bool type_step(std::size_t row, const std::string& text) = 0;
    /// Presses a Steps panel button: `up`, `down` or `remove`; false when it is off.
    [[nodiscard]] virtual bool press_step_button(const std::string& button) = 0;

    /// View › Show Text Pane and Show Properties Panel, which show or hide them.
    virtual void toggle_text_pane() = 0;
    virtual void toggle_properties_panel() = 0;
    [[nodiscard]] virtual bool text_pane_shown() = 0;
    [[nodiscard]] virtual bool properties_panel_shown() = 0;
    /// Whether the menu's check marks agree with what shows (true where the menu has none).
    [[nodiscard]] virtual bool panel_checks_agree() = 0;

    // ── What the log ends with ──
    [[nodiscard]] virtual std::string text() = 0;
    [[nodiscard]] virtual std::string status() = 0;
};

/// A ScriptShell whose canvas is a `Canvas`: it answers where things are from it, and clears
/// the selection there (then draws and inspects it again).
class CanvasScriptShell : public ScriptShell {
public:
    [[nodiscard]] std::optional<Point> center_of(const std::string& element) override
    {
        return canvas().center_of(element);
    }
    [[nodiscard]] std::optional<Point> label_point(const std::string& relationship) override
    {
        return canvas().label_point(relationship);
    }
    [[nodiscard]] std::optional<Point> decoration_point(std::size_t index) override
    {
        return canvas().decoration_point(index);
    }
    [[nodiscard]] std::optional<Point> handle_point() override { return canvas().handle_point(); }
    [[nodiscard]] std::optional<Point> end_point(editor::End end) override
    {
        return canvas().end_point(end);
    }
    [[nodiscard]] std::vector<Point> resize_points() override { return canvas().resize_points(); }
    [[nodiscard]] Point to_view(double x, double y) override { return canvas().to_view(x, y); }
    [[nodiscard]] double units_per_pixel() override { return canvas().units_per_pixel(); }
    [[nodiscard]] editor::Selection selection() override { return canvas().selection(); }
    [[nodiscard]] std::optional<Point> step_point(std::size_t line) override
    {
        return canvas().step_point(line);
    }
    [[nodiscard]] std::optional<Point> lifeline_point(
        const std::string& element, std::size_t gap) override
    {
        return canvas().lifeline_point(element, gap);
    }
    void clear_selection() override
    {
        canvas().set_selection({ });
        redraw();
        inspect();
    }

protected:
    [[nodiscard]] virtual Canvas& canvas() = 0;
    /// Draws the canvas again after the interpreter changed its selection.
    virtual void redraw() = 0;
    /// Shows the canvas's selection in the properties panel (or the theme and styles panel).
    virtual void inspect() = 0;
};

/// The script's words: the line split on white space.
[[nodiscard]] std::vector<std::string> script_words(std::string_view line);

/// A script run one step at a time, for an app that must let itself settle between steps (the web
/// app draws what a step changed on the next frame). run_script is the same run in one go.
class ScriptRun {
public:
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
