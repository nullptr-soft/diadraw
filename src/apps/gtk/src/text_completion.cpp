#include "text_completion.hpp"

#include <algorithm>

namespace dd::gtk {

namespace {

    constexpr int kCompletionWidth = 320;
    constexpr int kCompletionHeight = 240;
    /// Rows a Page Up or Page Down moves by.
    constexpr std::size_t kCompletionPage = 8;

    /// The label with what the typed word matched in bold, as Pango markup.
    Glib::ustring completion_markup(const dd::complete::Item& item)
    {
        std::string out;
        for (const auto& run : dd::complete::label_runs(item)) {
            // Glib::ustring(const char*, n) counts characters: the run's bytes go through
            // std::string.
            const std::string text = Glib::Markup::escape_text(std::string(run.text)).raw();
            out += run.matched ? "<b>" + text + "</b>" : text;
        }
        return out;
    }

    /// The byte in `text` at character `offset`, as a text buffer counts them.
    std::size_t byte_of(std::string_view text, int offset)
    {
        const char* at = g_utf8_offset_to_pointer(text.data(), offset);
        return std::min(static_cast<std::size_t>(at - text.data()), text.size());
    }

} // namespace

TextCompletion::TextCompletion(Gtk::TextView& view,
    std::function<const dd::host::Document*()> document, std::function<bool()> app_edit)
    : view_(view)
    , buffer_(view.get_buffer())
    , document_(std::move(document))
    , app_edit_(std::move(app_edit))
    , completer_([this](std::string_view text, std::size_t caret) {
        const dd::host::Document* doc = document_();
        return doc ? doc->complete(text, caret) : dd::complete::Result { };
    })
{
    labels_ = Gtk::StringList::create({ });
    selection_ = Gtk::SingleSelection::create(labels_);
    selection_->set_autoselect(false);
    selection_->set_can_unselect(true);
    auto factory = Gtk::SignalListItemFactory::create();
    factory->signal_setup().connect([this](const Glib::RefPtr<Gtk::ListItem>& row) {
        auto box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 12);
        auto label = Gtk::make_managed<Gtk::Label>();
        label->set_xalign(0);
        label->set_hexpand(true);
        label->set_ellipsize(Pango::EllipsizeMode::END);
        box->append(*label);
        auto detail = Gtk::make_managed<Gtk::Label>();
        detail->add_css_class("dim-label");
        detail->set_ellipsize(Pango::EllipsizeMode::END);
        detail->set_max_width_chars(28);
        box->append(*detail);
        row->set_child(*box);
        // Only the completer selects (a click on a row's edge would select it otherwise).
        row->set_selectable(false);
        row->set_activatable(false);
        // A click on the row accepts its item. (The list's own single-click activation would also
        // select the row under the pointer as it moves, while Enter accepts the completer's.)
        auto click = Gtk::GestureClick::create();
        click->signal_pressed().connect([this, item = row.get()](int, double, double) {
            const guint at = item->get_position();
            if (at != GTK_INVALID_LIST_POSITION) {
                accept(at);
            }
        });
        box->add_controller(click);
    });
    factory->signal_bind().connect([this](const Glib::RefPtr<Gtk::ListItem>& row) {
        const auto& items = completer_.items();
        const std::size_t at = row->get_position();
        auto* box = dynamic_cast<Gtk::Box*>(row->get_child());
        if (!box || at >= items.size()) {
            return;
        }
        auto* label = dynamic_cast<Gtk::Label*>(box->get_first_child());
        auto* detail = label ? dynamic_cast<Gtk::Label*>(label->get_next_sibling()) : nullptr;
        if (!label || !detail) {
            return;
        }
        label->set_markup(completion_markup(items[at]));
        detail->set_text(items[at].detail);
        detail->set_visible(!items[at].detail.empty());
    });
    rows_.set_model(selection_);
    rows_.set_factory(factory);
    rows_.set_can_focus(false);
    scroll_.set_child(rows_);
    scroll_.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
    scroll_.set_propagate_natural_height(true);
    scroll_.set_max_content_height(kCompletionHeight);
    scroll_.set_size_request(kCompletionWidth, -1);
    popover_.set_child(scroll_);
    popover_.set_autohide(false); // the text keeps the focus, so typing filters the list
    popover_.set_has_arrow(false);
    popover_.set_can_focus(false);
    popover_.set_position(Gtk::PositionType::BOTTOM);
    popover_.set_parent(view_);

    connections_.push_back(buffer_->signal_insert().connect(
        [this](Gtk::TextIter&, const Glib::ustring&, int) { editing_ = true; }, false));
    connections_.push_back(buffer_->signal_insert().connect(
        [this](Gtk::TextIter& end, const Glib::ustring& text, int) { inserted(end, text); }, true));
    connections_.push_back(buffer_->signal_erase().connect(
        [this](Gtk::TextIter&, Gtk::TextIter&) { editing_ = true; }, false));
    connections_.push_back(buffer_->signal_erase().connect(
        [this](Gtk::TextIter&, Gtk::TextIter&) { erased(); }, true));
    connections_.push_back(
        buffer_->property_cursor_position().signal_changed().connect([this] { caret_moved(); }));

    // The keys go to the list first while it is open; the text view gets the rest.
    keys_ = Gtk::EventControllerKey::create();
    keys_->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
    keys_->signal_key_pressed().connect(
        [this](guint keyval, guint, Gdk::ModifierType state) { return press(keyval, state); },
        false);
    view_.add_controller(keys_);
    focus_ = Gtk::EventControllerFocus::create();
    focus_->signal_leave().connect([this] { close(); });
    view_.add_controller(focus_);
}

TextCompletion::~TextCompletion()
{
    for (auto& c : connections_) {
        c.disconnect();
    }
    view_.remove_controller(keys_);
    view_.remove_controller(focus_);
    popover_.unparent();
}

std::size_t TextCompletion::caret_in(std::string_view text) const
{
    return byte_of(text, buffer_->get_iter_at_mark(buffer_->get_insert()).get_offset());
}

Gtk::TextIter TextCompletion::iter_at(std::string_view text, std::size_t byte) const
{
    byte = std::min(byte, text.size());
    return buffer_->get_iter_at_offset(
        static_cast<int>(g_utf8_strlen(text.data(), static_cast<gssize>(byte))));
}

void TextCompletion::inserted(const Gtk::TextIter& end, const Glib::ustring& text)
{
    editing_ = false;
    if (accepting_) {
        return;
    }
    if (app_edit_()) {
        return close();
    }
    // The character before what was typed: most keys neither open nor filter a list, so the whole
    // text is read only for those that do.
    const int from = end.get_offset() - static_cast<int>(text.length());
    const gunichar before = from > 0 ? buffer_->get_iter_at_offset(from - 1).get_char() : 0;
    if (!completer_.wants(text.raw(), before < 0x80 ? static_cast<char>(before) : '\x80')) {
        return;
    }
    const std::string all = buffer_->get_text(true).raw();
    completer_.text_changed(all, text.raw(), byte_of(all, end.get_offset()));
    show(all);
}

void TextCompletion::erased()
{
    editing_ = false;
    if (accepting_) {
        return;
    }
    if (app_edit_()) {
        return close();
    }
    if (!completer_.is_open()) {
        return;
    }
    const std::string all = buffer_->get_text(true).raw();
    completer_.text_changed(all, "", caret_in(all));
    show(all);
}

void TextCompletion::caret_moved()
{
    if (editing_ || accepting_ || !completer_.is_open()) {
        return;
    }
    // The word the list completes is ASCII, a byte a character, so the caret's byte is counted
    // from the word's start; before it, any byte before the word does.
    const int caret = buffer_->get_iter_at_mark(buffer_->get_insert()).get_offset();
    const std::size_t from = completer_.replaced().from;
    completer_.caret_moved(caret >= word_ ? from + static_cast<std::size_t>(caret - word_) : 0);
    if (!completer_.is_open()) {
        popover_.popdown();
    }
}

bool TextCompletion::press(guint keyval, Gdk::ModifierType state)
{
    using Key = dd::complete::Completer::Key;
    const bool control
        = (state & Gdk::ModifierType::CONTROL_MASK) == Gdk::ModifierType::CONTROL_MASK;
    if (control && keyval == GDK_KEY_space) {
        const std::string all = buffer_->get_text(true).raw();
        completer_.invoke(all, caret_in(all));
        show(all);
        return true;
    }
    if (!completer_.is_open()) {
        return false;
    }
    switch (keyval) {
    case GDK_KEY_Up:
    case GDK_KEY_KP_Up:
        completer_.key(Key::Up);
        break;
    case GDK_KEY_Down:
    case GDK_KEY_KP_Down:
        completer_.key(Key::Down);
        break;
    case GDK_KEY_Page_Up:
    case GDK_KEY_KP_Page_Up:
        completer_.key(Key::PageUp, kCompletionPage);
        break;
    case GDK_KEY_Page_Down:
    case GDK_KEY_KP_Page_Down:
        completer_.key(Key::PageDown, kCompletionPage);
        break;
    case GDK_KEY_Escape:
        completer_.key(Key::Close);
        break;
    case GDK_KEY_Return:
    case GDK_KEY_KP_Enter:
    case GDK_KEY_Tab:
        accept();
        return true;
    default:
        return false;
    }
    if (completer_.is_open()) {
        select_row();
    } else {
        popover_.popdown();
    }
    return true;
}

void TextCompletion::accept(std::optional<std::size_t> index)
{
    auto edit = index ? completer_.accept(*index) : completer_.accept();
    popover_.popdown();
    if (!edit) {
        return;
    }
    const std::string before = buffer_->get_text(true).raw();
    accepting_ = true;
    buffer_->begin_user_action();
    auto at = buffer_->erase(iter_at(before, edit->edit.from), iter_at(before, edit->edit.to));
    buffer_->insert(at, edit->edit.insert);
    buffer_->end_user_action();
    // The text after the edit, up to its selection, is the text before it to the edit's start and
    // then what it inserted.
    std::string after = before.substr(0, edit->edit.from);
    after += edit->edit.insert;
    after += std::string_view(before).substr(std::min<std::size_t>(edit->edit.to, before.size()));
    buffer_->select_range(iter_at(after, edit->select_to), iter_at(after, edit->select_from));
    accepting_ = false;
    view_.scroll_to(buffer_->get_insert());
}

void TextCompletion::close()
{
    completer_.close();
    popover_.popdown();
}

void TextCompletion::show(std::string_view text)
{
    if (!completer_.is_open()) {
        popover_.popdown();
        return;
    }
    // The rows are made again only for the items in sight.
    // The rows draw from the completer by position: the strings only count the items.
    labels_->splice(
        0, labels_->get_n_items(), std::vector<Glib::ustring>(completer_.items().size()));
    // Under the word being completed.
    const Gtk::TextIter word = iter_at(text, completer_.replaced().from);
    word_ = word.get_offset();
    Gdk::Rectangle where;
    view_.get_iter_location(word, where);
    int x = 0;
    int y = 0;
    view_.buffer_to_window_coords(Gtk::TextWindowType::WIDGET, where.get_x(), where.get_y(), x, y);
    popover_.set_pointing_to(Gdk::Rectangle(x, y, 1, where.get_height()));
    popover_.popup();
    select_row();
}

void TextCompletion::select_row()
{
    const auto at = static_cast<guint>(completer_.selected());
    selection_->set_selected(at);
    rows_.activate_action(
        "list.scroll-to-item", Glib::Variant<guint32>::create(at)); // keeps it in sight
}

dd::canvas::CompletionList TextCompletion::list() const
{
    if (!popover_.get_visible()) {
        return { };
    }
    return dd::canvas::completion_list(completer_);
}

} // namespace dd::gtk
