// The document window driven by the shared gesture scripts (diadraw/canvas/script.hpp), for the
// GTK app's tests.

#include "window.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "diadraw/canvas/script.hpp"
#include "host/settings.hpp"
#include "menus.hpp"

namespace dd::gtk {

/// The window as the shared script interpreter (diadraw/canvas/script.hpp) drives it.
class WindowScriptShell final : public dd::canvas::CanvasScriptShell {
public:
    explicit WindowScriptShell(DocumentWindow& w)
        : w_(w)
    {
    }

    dd::canvas::Canvas& canvas() override { return w_.canvas_.canvas(); }
    std::vector<std::string> views() override { return w_.doc_->views(); }
    std::string current_view() override { return w_.doc_->view(); }
    void choose_view(const std::string& id) override
    {
        w_.doc_->choose_view(id);
        w_.refresh();
    }
    void redraw() override { w_.canvas_.redraw(); }
    void inspect() override { w_.inspect(); }

    void press(dd::Point at, int clicks, dd::canvas::Modifiers modifiers) override
    {
        w_.canvas_.press(at.x, at.y, clicks, modifiers);
    }
    void drag_to(dd::Point at, dd::canvas::Modifiers modifiers) override
    {
        w_.canvas_.drag_to(at.x, at.y, modifiers);
    }
    void release(dd::Point at, dd::canvas::Modifiers modifiers) override
    {
        w_.canvas_.release(at.x, at.y, modifiers);
    }
    bool commit_editing(const std::string& text) override
    {
        return w_.canvas_.commit_editing(text);
    }
    void select_all() override
    {
        if (canvas().select_all()) {
            w_.canvas_.redraw();
        }
    }
    void delete_selection() override { w_.canvas_.delete_selection(); }
    void set_grid(double step) override
    {
        canvas().set_grid(step);
        w_.grid_action_->change_state(
            canvas().grid() > 0); // keeps Show Grid's check mark and next toggle right
        w_.canvas_.redraw();
    }
    void set_guides(bool on) override
    {
        canvas().set_guides(on);
        w_.guides_action_->change_state(on); // keeps Snap to Guides' check mark right
    }

    void undo() override { w_.undo(); }
    void redo() override { w_.redo(); }
    bool add_element(const std::string& kind) override
    {
        if (!dd::host::is_add_choice(kind)) {
            return false;
        }
        w_.add_element(kind);
        return true;
    }
    bool add_port(const std::string& element) override { return w_.add_port(element); }
    bool add_interface(const std::string& element, bool provided) override
    {
        return w_.add_interface(element, provided);
    }
    bool switch_interface_line(const std::string& relationship) override
    {
        return w_.switch_interface_line(relationship);
    }
    std::string suggested_connector_label(const std::string& relationship) override
    {
        return w_.doc_->suggested_connector_label(relationship);
    }
    void set_connector(
        const std::string& relationship, const std::optional<std::string>& label) override
    {
        w_.set_connector(relationship, label);
    }
    void open_inside(const std::string& element) override { w_.open_inside(element); }
    void new_view(const std::string& name) override { w_.new_view(name); }
    void new_scenario(const std::string& name) override { w_.new_scenario(name); }
    void rename_view(const std::string& name) override { w_.rename_view(name); }
    void remove_view() override { w_.remove_view(); }
    void clear_canvas() override { w_.clear_canvas(); }
    std::optional<std::string> element_at_caret() override
    {
        return or_say_why(w_.doc_->element_at(w_.cursor_byte()));
    }
    std::optional<std::string> selected_element_to_rename() override
    {
        return or_say_why(
            w_.doc_->element_to_rename(canvas().selection(), false, dd::host::Document::kNoCaret));
    }
    void rename_element(const std::string& element, const std::string& name) override
    {
        w_.rename_element(element, name);
    }
    void format_text() override { w_.format_text(); }
    bool set_indent(int size) override
    {
        if (std::ranges::find(dd::host::kIndentSizes, size) == std::end(dd::host::kIndentSizes)) {
            return false;
        }
        w_.kept_indent_ = size; // for this run: the settings file stays as it is
        w_.sync_indent_size();
        return true;
    }
    bool set_wrap(const std::string& choice) override
    {
        const dd::host::WrapChoice* wrap = dd::host::find_wrap(choice);
        if (!wrap) {
            return false;
        }
        w_.kept_wrap_ = wrap; // for this run, as the indent size
        w_.sync_wrap();
        return true;
    }
    void set_group(bool group) override
    {
        w_.kept_group_ = group; // for this run, as the indent size
        w_.sync_group();
    }

    bool type_line(const std::string& line) override
    {
        w_.buffer_->begin_user_action();
        w_.buffer_->insert(w_.buffer_->end(), line + "\n");
        w_.buffer_->end_user_action();
        w_.sync_from_text();
        return true;
    }
    void place_caret(int line, int column) override
    {
        auto at = w_.buffer_->get_iter_at_line(line - 1);
        at.forward_chars(column - 1);
        w_.buffer_->place_cursor(at);
        w_.text_.grab_focus();
    }
    bool type_keys(const std::string& text) override
    {
        w_.text_.grab_focus();
        const Glib::ustring typed(text);
        for (auto it = typed.begin(); it != typed.end(); ++it) { // one key at a time
            w_.buffer_->begin_user_action();
            w_.buffer_->insert_at_cursor(Glib::ustring(1, *it));
            w_.buffer_->end_user_action();
        }
        return true;
    }
    bool press_text_key(const std::string& key) override
    {
        static const std::pair<const char*, guint> kKeys[] = { { "up", GDK_KEY_Up },
            { "down", GDK_KEY_Down }, { "pageup", GDK_KEY_Page_Up },
            { "pagedown", GDK_KEY_Page_Down }, { "enter", GDK_KEY_Return }, { "tab", GDK_KEY_Tab },
            { "escape", GDK_KEY_Escape }, { "complete", GDK_KEY_space } };
        const auto* found
            = std::ranges::find_if(kKeys, [&](const auto& k) { return key == k.first; });
        if (found == std::end(kKeys)) {
            return false;
        }
        w_.text_.grab_focus();
        const auto state
            = key == "complete" ? Gdk::ModifierType::CONTROL_MASK : Gdk::ModifierType { };
        if (w_.completion_->press(found->second, state)) {
            return true;
        }
        // What the text view does with the key when the list does not take it.
        if (key == "enter" || key == "tab") {
            w_.buffer_->begin_user_action();
            w_.buffer_->insert_at_cursor(key == "enter" ? "\n" : "\t");
            w_.buffer_->end_user_action();
        }
        return true;
    }
    dd::canvas::CompletionList completions() override { return w_.completion_->list(); }
    std::vector<dd::canvas::FoldMarker> folds() override
    {
        std::vector<dd::canvas::FoldMarker> out;
        for (const auto& m : w_.folds_->markers()) {
            out.push_back({ m.line, m.folded });
        }
        return out;
    }
    bool toggle_fold(int line) override { return w_.folds_->toggle(line); }

    bool inspecting() override { return w_.inspector_.get_visible(); }
    bool set_inspector_field(const std::string& field, const std::string& value) override
    {
        return w_.inspector_.set_field(field, value);
    }
    bool type_inspector_field(const std::string& field, const std::string& value) override
    {
        return w_.inspector_.type_field(field, value);
    }
    std::vector<dd::editor::FieldProblem> invalid_fields() override
    {
        return w_.inspector_.invalid_fields();
    }
    bool click_swatch(const std::string& tag) override { return w_.inspector_.click_swatch(tag); }
    bool set_style_field(const std::string& field, const std::string& value) override
    {
        return w_.style_panel_.set_field(field, value);
    }

    std::vector<dd::editor::StepRow> step_rows() override { return w_.steps_.shown_rows(); }
    std::optional<std::size_t> selected_step() override { return w_.steps_.selected(); }
    std::string step_error() override { return w_.steps_.error(); }
    bool add_step(const std::string& label) override { return w_.steps_.add(label); }
    void select_step(std::size_t row) override { w_.steps_.select(row); }
    bool type_step(std::size_t row, const std::string& text) override
    {
        return w_.steps_.type_row(row, text);
    }
    bool press_step_button(const std::string& button) override { return w_.steps_.press(button); }

    void toggle_text_pane() override { w_.show_text_pane(!w_.text_scroll_->get_visible()); }
    void toggle_properties_panel() override
    {
        w_.show_properties_panel(!w_.inspector_scroll_.get_visible());
    }
    bool text_pane_shown() override { return w_.text_scroll_->get_visible(); }
    bool properties_panel_shown() override { return w_.inspector_scroll_.get_visible(); }
    bool panel_checks_agree() override
    {
        bool text_checked = false;
        bool properties_checked = false;
        w_.text_pane_action_->get_state(text_checked);
        w_.properties_action_->get_state(properties_checked);
        return text_checked == text_pane_shown() && properties_checked == properties_panel_shown();
    }

    // raw(): streaming a Glib::ustring converts it to the locale's charset, which throws on any
    // non-ASCII text under the C locale (as on CI); the log is UTF-8 like the expected files.
    std::string text() override { return w_.buffer_->get_text(true).raw(); }
    std::string status() override { return w_.status_.get_text().raw(); }

private:
    /// Rename Element… with nothing to rename says why, as for a person.
    std::optional<std::string> or_say_why(std::optional<std::string> element)
    {
        if (!element) {
            w_.flash(std::string(dd::host::Document::kNothingToRename), true);
        }
        return element;
    }
    DocumentWindow& w_;
};

std::string DocumentWindow::run_script(const std::string& script)
{
    sync_from_text();
    canvas_.scripted = true;
    WindowScriptShell shell(*this);
    std::string log = dd::canvas::run_script(shell, script);
    canvas_.scripted = false;
    // A command of the table (host/commands.hpp) with no action here fails every gesture test.
    std::string missing;
    // (build() needs the app already, so the else is only a guard.)
    if (auto app = get_application()) {
        for (const std::string& id : missing_commands(*app, *this)) {
            missing += "no action for the command " + id + "\n";
        }
    } else {
        missing = "no application to check the commands against\n";
    }
    return missing + log;
}

} // namespace dd::gtk
