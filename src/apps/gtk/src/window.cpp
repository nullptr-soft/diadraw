#include "window.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "diadraw/dsl/highlight.hpp"
#include "host/settings.hpp"

namespace dd::gtk {

std::function<DocumentWindow*(const std::string&, const std::string&)> DocumentWindow::open_window;

namespace {

    const char* kDefaultText = "model {\n  user = person \"Customer\"\n  shop = system \"Shop\"\n  "
                               "user -> shop \"browses\"\n}\n";

    /// Character offset (what GtkTextBuffer counts) of each UTF-8 byte offset of `text`.
    std::vector<int> char_map(const std::string& text)
    {
        std::vector<int> map(text.size() + 1);
        int n = 0;
        for (std::size_t i = 0; i < text.size(); ++i) {
            map[i] = n;
            if ((static_cast<unsigned char>(text[i]) & 0xC0) != 0x80) {
                ++n;
            }
        }
        map[text.size()] = n;
        return map;
    }

    const char* tag_name(dd::dsl::TokenKind kind)
    {
        using K = dd::dsl::TokenKind;
        switch (kind) {
        case K::Comment:
            return "dd-comment";
        case K::String:
            return "dd-string";
        case K::Number:
            return "dd-number";
        case K::Keyword:
            return "dd-keyword";
        case K::Kind:
            return "dd-kind";
        case K::Definition:
            return "dd-definition";
        case K::Operator:
        case K::Bracket:
            return "dd-punctuation";
        case K::Name:
            return nullptr;
        }
        return nullptr;
    }

} // namespace

DocumentWindow::DocumentWindow(
    const Glib::RefPtr<Gtk::Application>& app, std::string path, const std::string& text)
    : path_(std::move(path))
{
    set_application(app);
    set_default_size(1280, 800);
    build();
    load(text.empty() && path_.empty() ? kDefaultText : text);
}

void DocumentWindow::load(const std::string& text)
{
    std::string file = path_.empty() ? Glib::get_current_dir() + "/untitled.draw" : path_;
    doc_ = std::make_unique<dd::host::Document>(text, file);
    doc_->session().set_check_notation(
        kept_check_notation_.value_or(dd::host::read_check_notation()));
    if (check_notation_action_) {
        check_notation_action_->change_state(doc_->session().check_notation());
    }
    doc_->attach(canvas_.canvas());
    applying_ = true;
    buffer_->begin_irreversible_action();
    buffer_->set_text(text);
    buffer_->end_irreversible_action();
    buffer_->set_modified(false);
    buffer_->place_cursor(buffer_->begin());
    applying_ = false;
    update_title();
    refresh();
}

Gtk::TextIter DocumentWindow::iter_at_byte(const std::string& text, std::size_t byte)
{
    int chars = 0;
    for (std::size_t i = 0; i < std::min(byte, text.size()); ++i) {
        if ((static_cast<unsigned char>(text[i]) & 0xC0) != 0x80) {
            ++chars;
        }
    }
    return buffer_->get_iter_at_offset(chars);
}

void DocumentWindow::sync_from_text()
{
    timer_.disconnect();
    doc_->set_text(buffer_->get_text(true));
    refresh();
}

void DocumentWindow::refresh()
{
    auto refreshed = doc_->refresh();
    updating_views_ = true;
    std::vector<Glib::ustring> names;
    for (const auto& id : doc_->views()) {
        names.push_back("view " + id);
    }
    view_names_->splice(0, view_names_->get_n_items(), names);
    const auto& views = doc_->views();
    auto it = std::find(views.begin(), views.end(), doc_->view());
    if (it != views.end()) {
        views_.set_selected(static_cast<guint>(it - views.begin()));
    }
    views_.set_sensitive(views.size() > 1); // nothing to choose between with one view
    remove_view_action_->set_enabled(views.size() > 1); // a document keeps one view
    updating_views_ = false;
    if (refreshed.render) {
        canvas_.show_render(*refreshed.render);
    } else {
        canvas_.clear();
    }
    inspect();

    // Diagnostics: underlined in the text, the one under the caret named in the status line.
    marks_.clear();
    buffer_->remove_tag_by_name("dd-error", buffer_->begin(), buffer_->end());
    buffer_->remove_tag_by_name("dd-warning", buffer_->begin(), buffer_->end());
    const std::string& text = doc_->text();
    if (buffer_->get_text(true).raw() == text) {
        auto map = char_map(text);
        int length = buffer_->get_char_count();
        for (const auto& d : doc_->session().parsed().diagnostics) {
            int from = map[std::min<std::size_t>(d.span.from, text.size())];
            int to = map[std::min<std::size_t>(std::max(d.span.to, d.span.from), text.size())];
            if (to == from) {
                if (to < length) {
                    ++to;
                } else if (from > 0) {
                    --from;
                }
            }
            bool error = d.severity == dd::dsl::Severity::Error;
            buffer_->apply_tag_by_name(error ? "dd-error" : "dd-warning",
                buffer_->get_iter_at_offset(from), buffer_->get_iter_at_offset(to));
            marks_.push_back({ from, to, error, d.message });
        }
    }
    summary_ = refreshed.status;
    summary_error_ = refreshed.error;
    showing_mark_ = false;
    flash(summary_, summary_error_);
    show_caret_diagnostic();
}

void DocumentWindow::restyle()
{
    for (const char* tag : { "dd-comment", "dd-string", "dd-number", "dd-keyword", "dd-kind",
             "dd-definition", "dd-punctuation" }) {
        buffer_->remove_tag_by_name(tag, buffer_->begin(), buffer_->end());
    }
    std::string text = buffer_->get_text(true);
    auto map = char_map(text);
    for (const auto& t : dd::dsl::highlight(text)) {
        if (const char* tag = tag_name(t.kind)) {
            buffer_->apply_tag_by_name(tag, buffer_->get_iter_at_offset(map[t.from]),
                buffer_->get_iter_at_offset(map[t.to]));
        }
    }
}

void DocumentWindow::show_caret_diagnostic()
{
    int caret = buffer_->property_cursor_position();
    for (const auto& m : marks_) {
        if (caret >= m.from && caret <= m.to) {
            flash((m.error ? "error: " : "warning: ") + m.message, true);
            showing_mark_ = true;
            return;
        }
    }
    if (showing_mark_) {
        flash(summary_, summary_error_);
    }
    showing_mark_ = false;
}

void DocumentWindow::flash(const std::string& message, bool error)
{
    status_.set_text(message);
    if (error) {
        status_.add_css_class("error");
    } else {
        status_.remove_css_class("error");
    }
}

void DocumentWindow::apply(
    const Result<std::optional<dd::host::Change>>& result, const std::string& before)
{
    if (!result) {
        return flash(result.error().message, true);
    }
    if (!*result) {
        return;
    }
    applying_ = true;
    buffer_->begin_user_action();
    for (const auto& e : (*result)->edits) { // last first, so earlier offsets stay valid
        auto from = iter_at_byte(before, e.from), to = iter_at_byte(before, e.to);
        auto at = buffer_->erase(from, to);
        buffer_->insert(at, e.insert);
    }
    buffer_->end_user_action();
    applying_ = false;
    // Lines named for their routes stay selected under their names.
    if (!(*result)->renamed_lines.empty()) {
        canvas_.canvas().set_selection(dd::editor::follow_line_renames(
            canvas_.canvas().selection(), (*result)->renamed_lines));
    }
    refresh();
    if ((*result)->note) {
        flash(*(*result)->note);
    }
}

void DocumentWindow::add_element(const std::string& kind)
{
    std::string created, before = doc_->text();
    apply(doc_->add(kind, &created, canvas_.canvas().selection()), before);
    if (!created.empty()) {
        canvas_.canvas().set_selection({ { created }, { } });
        canvas_.redraw();
        inspect();
    }
}

bool DocumentWindow::add_port(const std::string& owner)
{
    std::string created, before = doc_->text();
    apply(doc_->add_port(owner, &created), before);
    if (created.empty()) {
        return false;
    }
    canvas_.canvas().set_selection({ { created }, { } });
    canvas_.redraw();
    inspect();
    return true;
}

bool DocumentWindow::add_interface(const std::string& owner, bool provided)
{
    std::string created, before = doc_->text();
    apply(doc_->add_interface(owner, provided, &created), before);
    if (created.empty()) {
        return false;
    }
    canvas_.canvas().set_selection({ { created }, { } });
    canvas_.redraw();
    inspect();
    return true;
}

bool DocumentWindow::switch_interface_line(const std::string& relationship)
{
    if (!doc_->is_interface_line(relationship)) {
        return false;
    }
    std::string before = doc_->text();
    apply(doc_->switch_interface_line(relationship), before);
    return doc_->text() != before;
}

void DocumentWindow::new_view(const std::string& id)
{
    std::string before = doc_->text();
    apply(doc_->add_view(id), before);
}

void DocumentWindow::new_scenario(const std::string& id)
{
    std::string before = doc_->text();
    apply(doc_->add_scenario(id), before);
}

void DocumentWindow::open_inside(const std::string& element)
{
    std::string before = doc_->text();
    auto change = doc_->open_inside(element);
    if (change && !*change) {
        return refresh(); // a view of it was there already: show it
    }
    apply(change, before);
}

void DocumentWindow::rename_view(const std::string& id)
{
    std::string before = doc_->text();
    apply(doc_->rename_view(id), before);
}

void DocumentWindow::rename_element(const std::string& element, const std::string& to)
{
    std::string before = doc_->text(), renamed;
    auto selection = canvas_.canvas().selection();
    apply(doc_->rename_element(element, to, &renamed), before);
    if (renamed == element) {
        return;
    }
    selection = doc_->follow_rename(std::move(selection), element, renamed);
    canvas_.canvas().set_selection(selection);
    canvas_.redraw();
    inspect();
}

std::size_t DocumentWindow::cursor_byte()
{
    // A text change still waiting for its sync goes in first, so the cursor and the parse agree.
    if (timer_.connected()) {
        sync_from_text();
    }
    auto cursor = buffer_->get_iter_at_mark(buffer_->get_insert());
    return buffer_->get_text(buffer_->begin(), cursor, true).bytes();
}

std::optional<std::string> DocumentWindow::element_to_rename()
{
    const auto* root = get_root();
    const Gtk::Widget* focus = root ? root->get_focus() : nullptr;
    bool in_text = focus && (focus == &text_ || focus->is_ancestor(text_));
    std::size_t caret = cursor_byte();
    return doc_->element_to_rename(canvas_.canvas().selection(), in_text, caret);
}

void DocumentWindow::ask_rename_element()
{
    auto element = element_to_rename();
    if (!element) {
        flash(std::string(dd::host::Document::kNothingToRename), true);
        return;
    }
    auto fields = doc_->fields(*element);
    if (!fields) {
        return;
    }
    ask_name("Rename Element", "New name for " + *element + " (letters, digits and _):", "Rename",
        fields->local_id, [this, id = *element](const std::string& to) { rename_element(id, to); });
}

void DocumentWindow::ask_connector_label()
{
    auto line = dd::host::selected_line(canvas_.canvas().selection());
    if (!line) {
        return flash("Select one line to draw it as connectors", true);
    }
    ask_name("Draw as Connectors", std::string(dd::host::kConnectorLabelPrompt) + ":", "Draw",
        doc_->suggested_connector_label(*line),
        [this, line = *line](const std::string& label) { set_connector(line, label); });
}

void DocumentWindow::set_connector(std::string relationship, std::optional<std::string> label)
{
    std::string before = doc_->text();
    apply(doc_->set_connector(relationship, std::move(label)), before);
}

void DocumentWindow::remove_view()
{
    std::string before = doc_->text();
    apply(doc_->remove_view(), before);
}

void DocumentWindow::ask_clear_canvas()
{
    if (timer_.connected()) {
        sync_from_text();
    }
    // Saved or untouched, undo is enough; an empty diagram has nothing to clear.
    if (!buffer_->get_modified() || doc_->text() == dd::host::Document::kEmptyText) {
        return clear_canvas();
    }
    auto alert = Gtk::AlertDialog::create("Clear the canvas?");
    alert->set_detail(std::string(dd::host::Document::kClearDetail));
    alert->set_buttons({ "Cancel", "Clear" });
    alert->set_cancel_button(0);
    alert->set_default_button(0); // Return keeps the changes, as cloud_dialog.cpp's Delete does
    alert->choose(*this, [this, alert](const Glib::RefPtr<Gio::AsyncResult>& answer) {
        try {
            if (alert->choose_finish(answer) == 1) {
                clear_canvas();
            }
        } catch (const Glib::Error&) {
            // dismissed
        }
    });
}

void DocumentWindow::clear_canvas()
{
    if (timer_.connected()) {
        sync_from_text(); // the change replaces the whole text, typing included
    }
    std::string before = doc_->text();
    apply(doc_->clear(), before); // the refresh drops the selection, as nothing selected is left
}

int DocumentWindow::sync_indent_size()
{
    int size = kept_indent_ > 0 ? kept_indent_ : dd::host::read_indent_size();
    indent_action_->change_state(size);
    return size;
}

const dd::host::WrapChoice& DocumentWindow::sync_wrap()
{
    const dd::host::WrapChoice& choice = kept_wrap_ ? *kept_wrap_ : dd::host::read_wrap();
    wrap_action_->change_state(Glib::ustring(std::string(choice.key)));
    return choice;
}

void DocumentWindow::set_check_notation(bool on)
{
    if (check_notation_action_) {
        check_notation_action_->change_state(on);
    }
    if (!doc_ || doc_->session().check_notation() == on) {
        return;
    }
    if (timer_.connected()) {
        sync_from_text(); // check what is typed
    }
    doc_->session().set_check_notation(on);
    refresh();
}

bool DocumentWindow::sync_group()
{
    const bool group = kept_group_ ? *kept_group_ : dd::host::read_group();
    group_action_->change_state(group);
    return group;
}

void DocumentWindow::format_text()
{
    if (timer_.connected()) {
        sync_from_text(); // format what is typed, not what was last read
    }
    int size = sync_indent_size();
    std::string before = doc_->text();
    apply(doc_->format(dd::host::format_options(size, sync_wrap(), sync_group())), before);
}

void DocumentWindow::ask_name(const std::string& title, const std::string& prompt,
    const std::string& verb, const std::string& initial,
    std::function<void(const std::string&)> done)
{
    prompt_ = std::make_unique<Gtk::Window>();
    prompt_->set_title(title);
    prompt_->set_transient_for(*this);
    prompt_->set_modal(true);
    prompt_->set_resizable(false);
    prompt_->set_hide_on_close(true);
    auto box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 8);
    box->set_margin(12);
    auto label = Gtk::make_managed<Gtk::Label>(prompt);
    label->set_halign(Gtk::Align::START);
    auto entry = Gtk::make_managed<Gtk::Entry>();
    entry->set_text(initial);
    entry->set_activates_default(true);
    auto buttons = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
    buttons->set_halign(Gtk::Align::END);
    auto cancel = Gtk::make_managed<Gtk::Button>("Cancel");
    auto ok = Gtk::make_managed<Gtk::Button>(verb);
    ok->add_css_class("suggested-action");
    buttons->append(*cancel);
    buttons->append(*ok);
    box->append(*label);
    box->append(*entry);
    box->append(*buttons);
    prompt_->set_child(*box);
    prompt_->set_default_widget(*ok);
    cancel->signal_clicked().connect([this] { prompt_->hide(); });
    // Escape cancels, as in the other shells' dialogs.
    auto keys = Gtk::ShortcutController::create();
    keys->add_shortcut(Gtk::Shortcut::create(Gtk::KeyvalTrigger::create(GDK_KEY_Escape),
        Gtk::CallbackAction::create([this](Gtk::Widget&, const Glib::VariantBase&) {
            prompt_->hide();
            return true;
        })));
    prompt_->add_controller(keys);
    ok->signal_clicked().connect([this, entry, done = std::move(done)] {
        std::string name = entry->get_text();
        prompt_->hide();
        done(name);
    });
    prompt_->present();
    entry->grab_focus();
}

void DocumentWindow::inspect()
{
    const auto& selection = canvas_.canvas().selection();
    std::optional<dd::host::ElementFields> element;
    std::optional<dd::host::RelationshipFields> relationship;
    if (selection.elements.size() == 1 && selection.relationships.empty()) {
        element = doc_->fields(selection.elements[0]);
    } else if (selection.relationships.size() == 1 && selection.elements.empty()) {
        relationship = doc_->relationship_fields(selection.relationships[0]);
    }
    if (element || relationship) {
        inspector_.set_choices(doc_->choices());
    }
    inspector_.show_swatches(element || relationship ? doc_->style_swatches(selection)
                                                     : std::vector<dd::editor::StyleSwatch> { });
    if (relationship) {
        inspector_.show_fields(relationship);
    } else {
        inspector_.show_fields(element);
    }
    std::size_t selected = selection.elements.size() + selection.relationships.size();
    std::optional<dd::host::DocumentFields> document;
    if (selected == 0) {
        document = dd::host::document_fields(doc_->session().model(), doc_->view());
        style_panel_.set_choices(doc_->choices());
    }
    style_panel_.show_fields(document);
    // A view of a scenario shows its steps below, whatever is selected.
    bool scenario = !doc_->scenario().empty();
    steps_.show_steps(
        scenario ? std::optional(doc_->steps()) : std::nullopt, doc_->step_templates());
    bool note = !element && !relationship && !document;
    panel_note_.set_visible(note);
    if (note) {
        panel_note_.set_text(selected > 1 ? std::to_string(selected)
                    + " items selected. Select one element or relationship to "
                      "edit its properties."
                                          : "Nothing to edit here.");
    }
}

void DocumentWindow::undo()
{
    if (buffer_->get_can_undo()) {
        buffer_->undo();
    }
    sync_from_text();
}

void DocumentWindow::redo()
{
    if (buffer_->get_can_redo()) {
        buffer_->redo();
    }
    sync_from_text();
}

void DocumentWindow::zoom_by(double factor) { canvas_.set_zoom(canvas_.zoom() * factor); }
void DocumentWindow::zoom_actual() { canvas_.set_zoom(1); }

void DocumentWindow::zoom_to_fit()
{
    canvas_.set_zoom(
        canvas_.canvas().fit_zoom(canvas_scroll_->get_width(), canvas_scroll_->get_height()));
    canvas_scroll_->get_hadjustment()->set_value(0);
    canvas_scroll_->get_vadjustment()->set_value(0);
}

} // namespace dd::gtk
