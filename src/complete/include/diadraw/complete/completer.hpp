#pragma once

// The completion list as every app's text editor drives it: when it opens and closes as the
// person types, which item is selected, and the edit an accepted item makes. The engine
// (complete.hpp) finds and ranks the items; an app only draws the list at the caret, in the order
// given, and passes text changes and keys here. The web app's CodeMirror drives it through the
// WebAssembly module, and so do the apps built on the web app.
//
// Offsets are UTF-8 bytes into the editor's text.

#include <cstddef>
#include <functional>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/complete/complete.hpp"
#include "diadraw/dsl/patch.hpp"

namespace dd::complete {

/// Whether typing `c` opens the list. After `:` `.` `=` `[` `"` and a space comes a part of a
/// statement with its own words (a kind, a member, a value, a library…).
[[nodiscard]] bool opens_completion(char c);

/// A part of an item's label: what the typed word matched, which a list draws in bold, or not.
struct LabelRun {
    std::string_view text; ///< into the item's label
    bool matched = false;
};
/// The label in runs, in order; spans out of the label or overlapping one before are ignored.
[[nodiscard]] std::vector<LabelRun> label_runs(const Item& item);

/// An accepted item as the editor applies it: one edit, as one undo step, then the selection in
/// the text after the edit (from == to for a caret): a snippet's first field, or after the
/// inserted text.
struct Accepted {
    dsl::TextEdit edit;
    std::size_t select_from = 0;
    std::size_t select_to = 0;
};

class Completer {
public:
    /// What fits at a caret in a text: the engine, with the document's parse and libraries.
    using Source = std::function<Result(std::string_view text, std::size_t caret)>;
    /// The keys an open list takes from the editor.
    enum class Key { Up, Down, PageUp, PageDown, Close };

    /// A closed list that asks `source` for its items.
    explicit Completer(Source source)
        : source_(std::move(source))
    {
    }

    /// The person changed the text: `inserted` is what they typed (empty for a deletion) and the
    /// caret is at `caret` after it; `text` is the editor's text now. Opens the list after a
    /// character that opens_completion, or after the first letter of a word, when anything fits;
    /// filters an open list again, and closes it when the caret left the word, a paste or a line
    /// break came, or nothing fits. Returns whether the list is open.
    bool text_changed(std::string_view text, std::string_view inserted, std::size_t caret);
    /// Whether text_changed would do anything for `inserted` typed after `before` (the character
    /// before it, '\0' at the start), so an editor reads its whole text only then.
    [[nodiscard]] bool wants(std::string_view inserted, char before) const;
    /// Ctrl+Space (⌥Esc on macOS): the list at `caret` whatever was typed, and filtered again as
    /// typing goes on. Returns whether anything fits.
    bool invoke(std::string_view text, std::size_t caret);
    /// The caret moved with no typing (a click, an arrow key while the list is closed): the list
    /// closes when the caret is out of the word it completes.
    void caret_moved(std::size_t caret);
    /// A key while the list is open. Returns whether the list took it, so the editor must not.
    bool key(Key key, std::size_t page = 8);
    /// Enter or Tab while the list is open (or a click on item `index`): the edit the selected item
    /// makes, and the list closes. Nullopt when the list is closed, so the key goes to the editor.
    [[nodiscard]] std::optional<Accepted> accept();
    [[nodiscard]] std::optional<Accepted> accept(std::size_t index);
    /// Closes the list and forgets its items.
    void close();

    /// Whether the list is open.
    [[nodiscard]] bool is_open() const { return open_; }
    /// The items, best first, as the list shows them.
    [[nodiscard]] const std::vector<Item>& items() const { return result_.items; }
    /// The index of the selected item in items().
    [[nodiscard]] std::size_t selected() const { return selected_; }
    /// The text the selected item replaces, where the list is drawn: at `replaced().from`.
    [[nodiscard]] dsl::Span replaced() const { return result_.replace; }

private:
    bool run(std::string_view text, std::size_t caret);

    Source source_;
    Result result_;
    std::size_t selected_ = 0;
    /// Where the word the list opened for starts: deleting back past it closes the list.
    std::size_t anchor_ = 0;
    bool open_ = false;
};

} // namespace dd::complete
