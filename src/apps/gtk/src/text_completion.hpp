#pragma once

// Completion in the text pane: a popover under the word being typed, with what fits there
// (dd::complete::Completer decides when it opens, what it holds and what an accepted item writes).
// It opens by itself after `:` `.` `=` `[` `"`, a space, or a word's first letter when anything
// fits, and on Ctrl+Space; Up, Down, Page Up and Page Down move the selection, Enter or Tab (or a
// click) accept it, and Esc closes it. The focus stays in the text, so typing filters the list.

#include <gtkmm.h>

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/canvas/script.hpp"
#include "diadraw/complete/completer.hpp"
#include "host/document.hpp"

namespace dd::gtk {

class TextCompletion {
public:
    /// Attaches to `view`, which already has its buffer. `document` is the open document;
    /// `app_edit` says whether a change to the text is the app's own (an edit made on the canvas),
    /// which closes the list rather than filters it.
    TextCompletion(Gtk::TextView& view, std::function<const dd::host::Document*()> document,
        std::function<bool()> app_edit);
    TextCompletion(const TextCompletion&) = delete;
    TextCompletion& operator=(const TextCompletion&) = delete;
    ~TextCompletion();

    /// A key pressed in the text view; true when the list took it. The gesture tests press keys
    /// through here.
    bool press(guint keyval, Gdk::ModifierType state);
    /// The list as it shows, for the gesture tests.
    [[nodiscard]] dd::canvas::CompletionList list() const;
    void close();

private:
    void inserted(const Gtk::TextIter& end, const Glib::ustring& text);
    void erased();
    void caret_moved();
    /// Shows the completer's items in the popover at the word, or hides it when it closed; `text`
    /// is the buffer's.
    void show(std::string_view text);
    void select_row();
    void accept(std::optional<std::size_t> index = std::nullopt);
    [[nodiscard]] std::size_t caret_in(std::string_view text) const;
    [[nodiscard]] Gtk::TextIter iter_at(std::string_view text, std::size_t byte) const;

    Gtk::TextView& view_;
    Glib::RefPtr<Gtk::TextBuffer> buffer_;
    std::function<const dd::host::Document*()> document_;
    std::function<bool()> app_edit_;
    dd::complete::Completer completer_;
    Gtk::Popover popover_;
    Gtk::ScrolledWindow scroll_;
    /// One string per item, for the list's rows; a row draws its item from the completer, by its
    /// position, so only the rows in sight are made and bound.
    Glib::RefPtr<Gtk::StringList> labels_;
    Glib::RefPtr<Gtk::SingleSelection> selection_;
    Gtk::ListView rows_;
    /// The text view's controllers, removed with the list, which they call.
    Glib::RefPtr<Gtk::EventControllerKey> keys_;
    Glib::RefPtr<Gtk::EventControllerFocus> focus_;
    /// The character offset of the word the list completes.
    int word_ = 0;
    /// Set while the buffer inserts or erases, when its caret moves before the change is told.
    bool editing_ = false;
    /// Set while an accepted item is written, which the list must not take for typing.
    bool accepting_ = false;
    std::vector<sigc::connection> connections_;
};

} // namespace dd::gtk
