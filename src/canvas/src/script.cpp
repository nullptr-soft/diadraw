#include "diadraw/canvas/script.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <memory>
#include <sstream>
#include <system_error>

#include "diadraw/base/text.hpp"

namespace dd::canvas {

namespace {

    /// A number written in a script (in any locale, as the DSL reads numbers), or nothing when the
    /// word is not a finite one.
    std::optional<double> number(const std::string& word)
    {
        double value = 0;
        const char* last = word.data() + word.size();
        const auto [end, ec] = from_chars_double(word.data(), last, value);
        if (ec != std::errc { } || end != last || !std::isfinite(value)) {
            return std::nullopt;
        }
        return value;
    }

    /// A whole number written in a script (a line, a row, a size), or nothing.
    std::optional<int> whole(const std::string& word)
    {
        int value = 0;
        const char* last = word.data() + word.size();
        const auto [end, ec] = std::from_chars(word.data(), last, value);
        if (ec != std::errc { } || end != last) {
            return std::nullopt;
        }
        return value;
    }

} // namespace

/// One run of a script: the shell, the log, and the gestures every command is made of.
class ScriptRun::Run {
public:
    /// A run in `shell`, which must outlive it.
    explicit Run(ScriptShell& shell)
        : shell_(shell)
    {
    }

    /// Runs one line, and writes to the log whether it worked. Blank lines and comments are not run
    /// or logged.
    void step(std::string_view raw)
    {
        // Scripts start without guides, whatever the person chose, so a drag goes exactly where it
        // says; `guides on` turns them on. Set at the first line, once the shell is ready for it.
        if (!started_) {
            started_ = true;
            shell_.set_guides(false);
        }
        words_ = script_words(raw);
        if (words_.empty() || words_[0].starts_with('#')) {
            return;
        }
        const bool ok = perform();
        log_ << (ok ? "ok   " : "FAIL ") << raw << "\n";
    }

    /// The whole log, with the text and the status at its end.
    std::string finish()
    {
        log_ << "--- text\n" << shell_.text() << "--- status\n" << shell_.status() << "\n";
        return log_.str();
    }

private:
    /// The words from `from` on, joined by single spaces.
    [[nodiscard]] std::string rest(std::size_t from) const
    {
        std::string out;
        for (std::size_t i = from; i < words_.size(); ++i) {
            if (i > from) {
                out += ' ';
            }
            out += words_[i];
        }
        return out;
    }

    /// An element's middle, or a relationship's label (the middle of its line).
    [[nodiscard]] std::optional<Point> item_point(const std::string& id)
    {
        auto p = shell_.center_of(id);
        return p ? p : shell_.label_point(id);
    }

    /// Where the note, text, box or legend of index `word` is pressed.
    [[nodiscard]] std::optional<Point> decoration_point(const std::string& word)
    {
        const auto index = whole(word);
        return index && *index >= 0 ? shell_.decoration_point(static_cast<std::size_t>(*index))
                                    : std::nullopt;
    }

    /// Drags the selected item's bottom-right corner by the diagram units in words `dx` and
    /// `dx + 1`.
    bool drag_corner(std::size_t dx)
    {
        const auto corners = shell_.resize_points();
        const auto to = corners.size() > 2 ? moved(corners[2], dx) : std::nullopt;
        if (to) {
            drag(corners[2], *to);
        }
        return to.has_value();
    }

    /// Double-clicks the selected item's top-left corner, as the toolkits report a double-click:
    /// two single clicks, then the double-click.
    bool double_click_corner()
    {
        const auto corners = shell_.resize_points();
        if (corners.empty()) {
            return false;
        }
        click(corners[0]);
        click(corners[0]);
        click(corners[0], 2);
        return true;
    }

    /// Clicks at a point. A double-click is a press only, as ScriptShell::press says.
    void click(Point p, int clicks = 1, Modifiers modifiers = { })
    {
        shell_.press(p, clicks, modifiers);
        if (clicks == 1) {
            shell_.release(p, modifiers);
        }
    }

    /// Presses at `a`, moves to `b` in five steps and lets go. `held` joins `modifiers` once the
    /// drag has started, as a key pressed mid-drag does (Command/Ctrl at the press would toggle the
    /// selection instead).
    void drag(Point a, Point b, Modifiers modifiers = { }, Modifiers held = { })
    {
        shell_.press(a, 1, modifiers);
        modifiers = modifiers | held;
        for (int i = 1; i <= 5; ++i) {
            shell_.drag_to({ a.x + (b.x - a.x) * i / 5, a.y + (b.y - a.y) * i / 5 }, modifiers);
        }
        shell_.release(b, modifiers);
    }

    /// `a` moved by the diagram units in words `dx` and `dx + 1`, at the canvas's zoom.
    [[nodiscard]] std::optional<Point> moved(Point a, std::size_t dx)
    {
        const auto x = number(words_[dx]);
        const auto y = number(words_[dx + 1]);
        if (!x || !y) {
            return std::nullopt;
        }
        const double scale = 1 / shell_.units_per_pixel();
        return Point { a.x + *x * scale, a.y + *y * scale };
    }

    bool perform();

    ScriptShell& shell_;
    bool started_ = false;
    std::ostringstream log_;
    std::vector<std::string> words_;
};

bool ScriptRun::Run::perform()
{
    const std::vector<std::string>& w = words_;
    const std::string& cmd = w[0];
    const std::size_t n = w.size();
    if (cmd == "view" && n > 1) {
        shell_.choose_view(w[1]);
        return true;
    }
    if (cmd == "select" && n > 1) {
        // An element by its id, or a relationship (clicked on the middle of its line).
        auto p = item_point(w[1]);
        if (p) {
            click(*p);
        }
        return p.has_value();
    }
    if (cmd == "add-select" && n > 1) {
        // Command-click on macOS, Ctrl-click elsewhere: adds to the selection, or takes out.
        auto p = item_point(w[1]);
        if (p) {
            click(*p, 1, { .toggle = true });
        }
        return p.has_value();
    }
    if (cmd == "select-decoration" && n > 1) {
        // select-decoration <index>: clicks a note, text, box or legend of the view.
        const auto p = decoration_point(w[1]);
        if (p) {
            click(*p);
        }
        return p.has_value();
    }
    if (cmd == "select-group" && n > 1) {
        // select-group <id>: clicks the frame of a `group` block, whose id can have spaces.
        const auto p = shell_.group_point(rest(1));
        if (p) {
            click(*p);
        }
        return p.has_value();
    }
    if (cmd == "rename-group" && n > 1) {
        // rename-group <id> [<title>]: double-clicks its frame and types the title.
        const auto p = shell_.group_point(w[1]);
        if (!p) {
            return false;
        }
        click(*p, 2);
        return shell_.commit_editing(rest(2));
    }
    if (cmd == "group-selection") {
        return shell_.group_selection();
    }
    if (cmd == "type-title") {
        // type-title [<title>]: types in the field that group-selection opened, once it is drawn.
        return shell_.commit_editing(rest(1));
    }
    if (cmd == "ungroup") {
        return shell_.ungroup_selection();
    }
    if (cmd == "layer" && n > 1) {
        // layer <first|last|same|release> [<tag>]: of what is selected, or of all with the tag.
        return shell_.layer(w[1], rest(2));
    }
    if (cmd == "reorder" && n == 2) {
        // reorder up|down|in|out: moves what is selected by one place in the text.
        return shell_.reorder_selection(w[1]);
    }
    if (cmd == "drag-decoration" && n > 3) {
        // drag-decoration <index> <dx> <dy>: in diagram units, from where it is pressed.
        const auto p = decoration_point(w[1]);
        const auto to = p ? moved(*p, 2) : std::nullopt;
        if (to) {
            drag(*p, *to);
        }
        return to.has_value();
    }
    if (cmd == "attach-decoration" && n > 3) {
        // attach-decoration <index> <element> right|left|above|below: drops it on the element, off
        // its middle toward that side.
        const auto from = decoration_point(w[1]);
        const auto middle = from ? shell_.center_of(w[2]) : std::nullopt;
        if (!middle) {
            return false;
        }
        const double by = 12 / shell_.units_per_pixel();
        const bool across = w[3] == "right" || w[3] == "left";
        if (!across && w[3] != "above" && w[3] != "below") {
            return false;
        }
        const double off = w[3] == "right" || w[3] == "below" ? by : -by;
        drag(*from, { middle->x + (across ? off : 0), middle->y + (across ? 0 : off) });
        return true;
    }
    if (cmd == "resize-decoration" && n > 3) {
        // resize-decoration <index> <dx> <dy>: as `resize`, a note, text, legend or box.
        const auto p = decoration_point(w[1]);
        if (p) {
            click(*p);
        }
        return p && drag_corner(2);
    }
    if (cmd == "fit-decoration" && n > 1) {
        // fit-decoration <index>: as `fit`.
        const auto p = decoration_point(w[1]);
        if (p) {
            click(*p);
        }
        return p && double_click_corner();
    }
    if (cmd == "resize" && n > 3) {
        // resize <id> <dx> <dy>: select it and drag its bottom-right corner, in diagram units.
        auto p = shell_.center_of(w[1]);
        if (!p) {
            return false;
        }
        click(*p);
        return drag_corner(2);
    }
    if (cmd == "rotate" && n > 2) {
        // rotate <id> <degrees>: select it and drag its round handle that far round its middle.
        const auto degrees = number(w[2]);
        auto p = shell_.center_of(w[1]);
        if (!p || !degrees) {
            return false;
        }
        click(*p);
        const auto corners = shell_.resize_points();
        const auto handle = shell_.rotate_point();
        if (corners.size() <= 2 || !handle) {
            return false;
        }
        // A press on a container is not in its middle, where its children are.
        const Point middle { (corners[0].x + corners[2].x) / 2, (corners[0].y + corners[2].y) / 2 };
        drag(*handle, handle->rotated(middle, *degrees));
        return true;
    }
    if (cmd == "fit" && n > 1) {
        // fit <id>: select it and double-click its top-left resize corner.
        auto p = shell_.center_of(w[1]);
        if (!p) {
            return false;
        }
        click(*p);
        return double_click_corner();
    }
    if (cmd == "drag" && n > 3) {
        // drag <id> <dx> <dy> [option|command]: in diagram units; `option` (or any other fifth
        // word) places it by its neighbours, `command` drops it where it is let go, lined up with
        // nothing (Command/Ctrl pressed once the drag has started).
        auto p = shell_.center_of(w[1]);
        if (!p) {
            return false;
        }
        auto to = moved(*p, 2);
        const bool command = n > 4 && w[4] == "command";
        if (to) {
            drag(*p, *to, { .snap = n > 4 && !command }, { .toggle = command });
        }
        return to.has_value();
    }
    if (cmd == "drag-onto" && n > 2) {
        // drag-onto <id> <element>: drags it from its middle to the other's (a ball onto a socket).
        const std::string before = shell_.text();
        auto a = shell_.center_of(w[1]);
        auto b = shell_.center_of(w[2]);
        if (a && b) {
            drag(*a, *b);
        }
        return a && b && shell_.text() != before;
    }
    if (cmd == "connect" && n > 2) {
        // connect <element> <element or relationship>: drags its handle there.
        auto a = shell_.center_of(w[1]);
        if (!a) {
            return false;
        }
        click(*a);
        auto h = shell_.handle_point();
        auto b = item_point(w[2]);
        if (h && b) {
            drag(*h, *b);
        }
        return h && b;
    }
    if (cmd == "reconnect" && n > 3) {
        // reconnect <relationship> source|target <element or relationship>: select the line, drag
        // that end.
        if (w[2] != "source" && w[2] != "target") {
            return false;
        }
        auto l = shell_.label_point(w[1]);
        if (!l) {
            return false;
        }
        click(*l);
        auto a = shell_.end_point(w[2] == "source" ? editor::End::Source : editor::End::Target);
        auto b = item_point(w[3]);
        if (a && b) {
            drag(*a, *b);
        }
        return a && b;
    }
    if (cmd == "drag-end" && n > 4) {
        // drag-end <relationship> source|target <dx> <dy>: select the line, drag that end, in
        // diagram units (in a fixed view, along the border of its box).
        if (w[2] != "source" && w[2] != "target") {
            return false;
        }
        auto l = shell_.label_point(w[1]);
        if (!l) {
            return false;
        }
        click(*l);
        auto a = shell_.end_point(w[2] == "source" ? editor::End::Source : editor::End::Target);
        auto b = a ? moved(*a, 3) : std::nullopt;
        if (b) {
            drag(*a, *b);
        }
        return b.has_value();
    }
    if ((cmd == "rename" || cmd == "relabel") && n > 1) {
        auto p = cmd == "rename" ? shell_.center_of(w[1]) : shell_.label_point(w[1]);
        if (!p) {
            return false;
        }
        click(*p, 2);
        return shell_.commit_editing(rest(2));
    }
    if (cmd == "band" && n > 4) {
        // band <x1> <y1> <x2> <y2> [shift]: drags a selection band between two points in diagram
        // units
        const auto x1 = number(w[1]), y1 = number(w[2]), x2 = number(w[3]), y2 = number(w[4]);
        if (!x1 || !y1 || !x2 || !y2) {
            return false;
        }
        drag(shell_.to_view(*x1, *y1), shell_.to_view(*x2, *y2), { .shift = n > 5 });
        return true;
    }
    if (cmd == "select-all") {
        shell_.select_all();
        return true;
    }
    if (cmd == "delete-selection") {
        shell_.delete_selection();
        return true;
    }
    if (cmd == "selection") {
        // selection: logs what is selected
        log_ << "selected:";
        const editor::Selection selected = shell_.selection();
        for (const auto& id : selected.elements) {
            log_ << " " << id;
        }
        for (const auto& id : selected.relationships) {
            log_ << " " << id;
        }
        for (const auto& id : selected.groups) {
            log_ << " group:" << id;
        }
        for (std::size_t d : selected.decorations) {
            log_ << " decoration:" << d;
        }
        log_ << "\n";
        return true;
    }
    if (cmd == "delete" && n > 1) {
        auto p = shell_.center_of(w[1]);
        if (!p) {
            return false;
        }
        click(*p);
        shell_.delete_selection();
        return true;
    }
    if (cmd == "set" && n > 1) {
        // set <field> <value…>: types into the properties panel of the selected element or
        // relationship, or into the theme and styles panel when nothing is selected, and commits;
        // `\n` is a new line.
        std::string value = rest(2);
        for (std::size_t at = 0; (at = value.find("\\n", at)) != std::string::npos; ++at) {
            value.replace(at, 2, "\n");
        }
        return shell_.inspecting() ? shell_.set_inspector_field(w[1], value)
                                   : shell_.set_style_field(w[1], value);
    }
    if (cmd == "look" && n > 1) {
        // look <tag…>: clicks the swatch of a predefined style in the properties panel, which gives
        // the selection the tag, or takes it off when the selection has it.
        return shell_.inspecting() && shell_.click_swatch(rest(1));
    }
    if (cmd == "enter" && n > 1) {
        // enter <field> <value…>: types into a field of the properties panel without committing it
        return shell_.type_inspector_field(w[1], rest(2));
    }
    if (cmd == "invalid") {
        // invalid: logs the fields outlined as invalid, with why
        const auto invalid = shell_.invalid_fields();
        log_ << "invalid:";
        for (const auto& p : invalid) {
            log_ << " " << p.field;
        }
        log_ << "\n";
        for (const auto& p : invalid) {
            log_ << "  " << p.field << ": " << p.message << "\n";
        }
        return true;
    }
    if (cmd == "notation") {
        // notation [<alias:name>]: picks the current view's notation in the theme and styles panel
        // (none: the libraries' own drawing), as the person does.
        shell_.clear_selection();
        return shell_.set_style_field("view-notation", rest(1));
    }
    if (cmd == "styles") {
        // styles: clears the selection, so the panel shows the document's theme and styles.
        shell_.clear_selection();
        return true;
    }
    if (cmd == "remove-theme") {
        // remove-theme: clears the selection and clicks Remove theme in the panel it shows then.
        shell_.clear_selection();
        return shell_.remove_theme();
    }
    if (cmd == "add-kind" && n > 1) {
        // add-kind <name> [<base>]: clears the selection and adds a kind in the panel it shows
        // then. `set kind.<name>.<field> <value…>` changes its fields there.
        shell_.clear_selection();
        return shell_.add_kind(w[1], n > 2 ? w[2] : std::string { });
    }
    if (cmd == "remove-kind" && n > 1) {
        // remove-kind <name>: clears the selection and removes the kind in the panel it shows then.
        shell_.clear_selection();
        return shell_.remove_kind(w[1]);
    }
    if (cmd == "add-import" && n > 1) {
        // add-import <library or file>: clears the selection and imports it in the panel it shows
        // then. `set import.<alias>.alias <name>` and `set import.<alias>.version <range>` change
        // a library's there.
        shell_.clear_selection();
        return shell_.add_import(w[1]);
    }
    if (cmd == "remove-import" && n > 1) {
        // remove-import <alias or file>: clears the selection and removes the import in the panel
        // it shows then.
        shell_.clear_selection();
        return shell_.remove_import(w[1]);
    }
    if (cmd == "grid" && n > 1) {
        // grid <step>: shows the grid with that step in diagram units (0 hides it)
        const auto step = number(w[1]);
        if (step) {
            shell_.set_grid(*step);
        }
        return step.has_value();
    }
    if (cmd == "guides" && n > 1 && (w[1] == "on" || w[1] == "off")) {
        // guides on|off: View › Snap to Guides (scripts start with it off)
        shell_.set_guides(w[1] == "on");
        return true;
    }
    if (cmd == "add" && n > 1) {
        // add <kind>: adds an element of that kind, as clicking it in Add does (`process`,
        // `flowchart:loop`)
        return shell_.add_element(w[1]);
    }
    if (cmd == "add-port" && n > 1) {
        return shell_.add_port(w[1]);
    }
    if (cmd == "remove-from-view" && n > 1) {
        // remove-from-view <element>: Edit › Remove from This View on it
        return shell_.remove_from_view(w[1]);
    }
    // provided-interface <element> / required-interface <element>: Edit › Add Provided Interface
    // or Add Required Interface; switch-interface <relationship>: Edit › Provided ⇄ Required
    if ((cmd == "provided-interface" || cmd == "required-interface") && n > 1) {
        return shell_.add_interface(w[1], cmd == "provided-interface");
    }
    if (cmd == "switch-interface" && n > 1) {
        return shell_.switch_interface_line(w[1]);
    }
    if ((cmd == "connectors" || cmd == "draw-line") && n > 1) {
        // connectors <relationship> [label]: Edit › Draw as Connectors… with that label, or the one
        // its dialog suggests; draw-line <relationship>: Edit › Draw as Line
        std::optional<std::string> label;
        if (cmd == "connectors") {
            label = n > 2 ? rest(2) : shell_.suggested_connector_label(w[1]);
        }
        const std::string before = shell_.text();
        shell_.set_connector(w[1], label);
        return shell_.text() != before;
    }
    if (cmd == "open-inside" && n > 1) {
        shell_.open_inside(w[1]);
        return true;
    }
    if (cmd == "new-view" && n > 1) {
        shell_.new_view(w[1]);
        return true;
    }
    if (cmd == "new-sequence-diagram" && n > 1) {
        shell_.new_scenario(w[1]);
        return true;
    }
    if (cmd == "rename-view" && n > 1) {
        shell_.rename_view(w[1]);
        return true;
    }
    if (cmd == "remove-view") {
        shell_.remove_view();
        return true;
    }
    if (cmd == "move-view" && n == 2) {
        // move-view up|down: one place among the views.
        return shell_.move_view(w[1]);
    }
    if (cmd == "scenario-title") {
        // scenario-title [title]: the title field of the Steps panel, emptied without one.
        return shell_.set_scenario_title(rest(1));
    }
    if (cmd == "remove-scenario") {
        return shell_.remove_scenario();
    }
    if (cmd == "remove-import-properties") {
        shell_.remove_import_properties();
        return true;
    }
    if (cmd == "clear-canvas") {
        shell_.clear_canvas();
        return true;
    }
    if ((cmd == "rename-at" || cmd == "rename-selected") && n > 1) {
        // rename-at <name>: Rename Element… in the text, on the element named at the cursor;
        // rename-selected <name>: on the canvas, on the one selected element
        auto element
            = cmd == "rename-at" ? shell_.element_at_caret() : shell_.selected_element_to_rename();
        if (element) {
            shell_.rename_element(*element, rest(1));
        }
        return element.has_value();
    }
    if (cmd == "indent" && n > 1) {
        // indent <size>: chooses Indent Size for this run
        const auto size = whole(w[1]);
        return size && shell_.set_indent(*size);
    }
    if (cmd == "wrap" && n > 1) {
        // wrap <never|80|100|120|always>: chooses Wrap Properties for this run
        return shell_.set_wrap(w[1]);
    }
    if (cmd == "group-statements" && n > 1) {
        // group-statements <true|false>: turns Group Statements on or off for this run
        if (w[1] != "true" && w[1] != "false") {
            return false;
        }
        shell_.set_group(w[1] == "true");
        return true;
    }
    if (cmd == "format") {
        shell_.format_text();
        return true;
    }
    if (cmd == "fold" && n > 1) {
        // fold <line>: clicks the fold marker on that line (1-based), folding or unfolding its
        // block
        const auto line = whole(w[1]);
        return line && *line >= 1 && shell_.toggle_fold(*line - 1);
    }
    if (cmd == "folds") {
        // folds: logs the lines with a fold marker, the folded ones marked with *
        log_ << "folds:";
        for (const auto& m : shell_.folds()) {
            log_ << " " << m.line + 1 << (m.folded ? "*" : "");
        }
        log_ << "\n";
        return true;
    }
    if (cmd == "steps") {
        // steps: logs the scenario's rows, indented, the selected one marked with *, and the last
        // edit's error
        const auto rows = shell_.step_rows();
        const auto selected = shell_.selected_step();
        log_ << "steps:\n";
        for (std::size_t i = 0; i < rows.size(); ++i) {
            log_ << "  " << (selected == i ? "*" : " ")
                 << std::string(static_cast<std::size_t>(rows[i].depth) * 2, ' ') << rows[i].text
                 << "\n";
        }
        if (const std::string error = shell_.step_error(); !error.empty()) {
            log_ << "  error: " << error << "\n";
        }
        return true;
    }
    if (cmd == "click-step" && n > 1) {
        // click-step <line>: clicks where line <line> of the scenario is drawn (from 0, as the
        // canvas counts the scenario's lines: steps, frame heads, sections and closing braces)
        const auto line = whole(w[1]);
        auto p = line && *line >= 0 ? shell_.step_point(static_cast<std::size_t>(*line))
                                    : std::nullopt;
        if (p) {
            click(*p);
        }
        return p.has_value();
    }
    if (cmd == "drag-step" && n > 2) {
        // drag-step <line> <gap>: drags line <line> straight up or down to the height of gap <gap>
        // (the place before line <gap>)
        const auto line = whole(w[1]);
        const auto gap = whole(w[2]);
        if (!line || !gap || *line < 0 || *gap < 0) {
            return false;
        }
        auto a = shell_.step_point(static_cast<std::size_t>(*line));
        if (!a) {
            return false;
        }
        // The first lifeline gives the gap's height.
        auto b = shell_.lifeline_point("", static_cast<std::size_t>(*gap));
        if (b) {
            drag(*a, { a->x, b->y });
        }
        return b.has_value();
    }
    if (cmd == "draw-message" && n > 3) {
        // draw-message <from> <to> <gap>: drags from one lifeline to another at the height of gap
        // <gap>
        const auto gap = whole(w[3]);
        if (!gap || *gap < 0) {
            return false;
        }
        auto a = shell_.lifeline_point(w[1], static_cast<std::size_t>(*gap));
        auto b = shell_.lifeline_point(w[2], static_cast<std::size_t>(*gap));
        if (a && b) {
            drag(*a, *b);
        }
        return a && b;
    }
    if (cmd == "message-end" && n > 3) {
        // message-end <line> source|target <element>: clicks the message on line <line> and drags
        // that end onto <element>'s lifeline
        if (w[2] != "source" && w[2] != "target") {
            return false;
        }
        const auto line = whole(w[1]);
        auto p = line && *line >= 0 ? shell_.step_point(static_cast<std::size_t>(*line))
                                    : std::nullopt;
        if (!p) {
            return false;
        }
        click(*p);
        auto a = shell_.end_point(w[2] == "source" ? editor::End::Source : editor::End::Target);
        auto b = shell_.lifeline_point(w[3], 0);
        if (a && b) {
            drag(*a, { b->x, a->y });
        }
        return a && b;
    }
    if (cmd == "add-step" && n > 1) {
        return shell_.add_step(rest(1));
    }
    if ((cmd == "select-step" || cmd == "edit-step") && n > (cmd == "edit-step" ? 2U : 1U)) {
        // select-step <n>: clicks row n (1-based); edit-step <n> <text…>: types into it and presses
        // Enter
        const auto row = whole(w[1]);
        if (!row || *row < 1 || static_cast<std::size_t>(*row) > shell_.step_rows().size()) {
            return false;
        }
        const auto at = static_cast<std::size_t>(*row - 1);
        if (cmd == "edit-step") {
            return shell_.type_step(at, rest(2));
        }
        shell_.select_step(at);
        return true;
    }
    if (cmd == "step-up" || cmd == "step-down" || cmd == "remove-step") {
        return shell_.press_step_button(cmd == "step-up" ? "up"
                : cmd == "step-down"                     ? "down"
                                                         : "remove");
    }
    if (cmd == "views") {
        // views: logs the views, the one on the canvas marked with *
        const std::string current = shell_.current_view();
        log_ << "views:";
        for (const auto& id : shell_.views()) {
            log_ << " " << id << (id == current ? "*" : "");
        }
        log_ << "\n";
        return true;
    }
    if (cmd == "text-pane") {
        // text-pane: View › Show Text Pane, which shows or hides it
        shell_.toggle_text_pane();
        return true;
    }
    if (cmd == "properties-panel") {
        shell_.toggle_properties_panel();
        return true;
    }
    if (cmd == "panels") {
        // panels: logs the side panels in sight (and whether the menu's check marks say otherwise)
        const bool text = shell_.text_pane_shown();
        const bool properties = shell_.properties_panel_shown();
        log_ << "panels:" << (text ? " text" : "") << (properties ? " properties" : "")
             << (text || properties ? "" : " none")
             << (shell_.panel_checks_agree() ? "" : " (the menu differs)") << "\n";
        return true;
    }
    if (cmd == "undo") {
        shell_.undo();
        return true;
    }
    if (cmd == "redo") {
        shell_.redo();
        return true;
    }
    if (cmd == "type" && n > 1) {
        // type <text…>: appends a line at the end of the text, as typing would
        return shell_.type_line(rest(1));
    }
    if (cmd == "keys" && n > 1) {
        // keys <text…>: typed at the caret key by key; `\s` is a space (the line's words are
        // joined by one, and a space at either end would be lost), `\n` a line break, typed as
        // it is (Enter would indent the new line as each editor does), and `\\` a backslash
        const std::string written = rest(1);
        std::string text;
        text.reserve(written.size());
        for (std::size_t at = 0; at < written.size(); ++at) {
            const char next = at + 1 < written.size() ? written[at + 1] : '\0';
            if (written[at] != '\\' || (next != 's' && next != 'n' && next != '\\')) {
                text += written[at];
                continue;
            }
            text += next == 's' ? ' ' : next == 'n' ? '\n' : '\\';
            ++at;
        }
        return shell_.type_keys(text);
    }
    if (cmd == "text-key" && n > 1) {
        return shell_.press_text_key(w[1]);
    }
    if (cmd == "completions") {
        // completions: the list's first labels, the selected one starred, and how many more
        constexpr std::size_t kShown = 8;
        const CompletionList list = shell_.completions();
        log_ << "completions:";
        for (std::size_t i = 0; i < std::min(list.labels.size(), kShown); ++i) {
            log_ << ' ' << list.labels[i] << (i == list.selected ? "*" : "");
        }
        if (list.labels.size() > kShown) {
            log_ << " +" << list.labels.size() - kShown;
        }
        if (list.labels.empty()) {
            log_ << " none";
        }
        log_ << "\n";
        return true;
    }
    if (cmd == "caret" && n > 2) {
        // caret <line> <column>: both from 1
        const auto line = whole(w[1]);
        const auto column = whole(w[2]);
        if (!line || !column || *line < 1 || *column < 1) {
            return false;
        }
        shell_.place_caret(*line, *column);
        return true;
    }
    return false;
}

ScriptRun::ScriptRun(ScriptShell& shell)
    : run_(std::make_unique<Run>(shell))
{
}
ScriptRun::~ScriptRun() = default;
void ScriptRun::step(std::string_view line) { run_->step(line); }
std::string ScriptRun::finish() { return run_->finish(); }

std::vector<std::string> script_words(std::string_view line)
{
    std::vector<std::string> words;
    std::size_t at = 0;
    auto space
        = [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\v' || c == '\f'; };
    while (at < line.size()) {
        while (at < line.size() && space(line[at])) {
            ++at;
        }
        const std::size_t from = at;
        while (at < line.size() && !space(line[at])) {
            ++at;
        }
        if (at > from) {
            words.emplace_back(line.substr(from, at - from));
        }
    }
    return words;
}

std::string run_script(ScriptShell& shell, std::string_view script)
{
    ScriptRun run(shell);
    for (const std::string& line : split_lines(script)) {
        run.step(line);
    }
    return run.finish();
}

} // namespace dd::canvas
