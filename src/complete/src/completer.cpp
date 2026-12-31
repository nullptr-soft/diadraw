#include "diadraw/complete/completer.hpp"

#include <algorithm>

#include "diadraw/base/text.hpp"

namespace dd::complete {

std::vector<LabelRun> label_runs(const Item& item)
{
    const std::string_view label = item.label;
    std::vector<LabelRun> out;
    std::size_t at = 0;
    for (const auto& span : item.matched) {
        const std::size_t from = std::min<std::size_t>(span.from, label.size());
        const std::size_t to = std::clamp<std::size_t>(span.to, from, label.size());
        if (from < at || from == to) {
            continue;
        }
        if (from > at) {
            out.push_back({ label.substr(at, from - at), false });
        }
        out.push_back({ label.substr(from, to - from), true });
        at = to;
    }
    if (at < label.size()) {
        out.push_back({ label.substr(at), false });
    }
    return out;
}

bool opens_completion(char c)
{
    return c == ':' || c == '.' || c == '=' || c == '[' || c == '"' || c == ' ';
}

/// Asks the source again and selects the first item. The list is open when there is one.
bool Completer::run(std::string_view text, std::size_t caret)
{
    result_ = source_ ? source_(text, caret) : Result { };
    selected_ = 0;
    open_ = !result_.items.empty();
    return open_;
}

bool Completer::text_changed(std::string_view text, std::string_view inserted, std::size_t caret)
{
    if (inserted.empty()) { // a deletion: the open list follows it until the word is gone
        if (!open_) {
            return false;
        }
        if (caret < anchor_) {
            close();
            return false;
        }
        return run(text, caret);
    }
    // A paste, a line break or a letter outside ASCII ends the word.
    const char c = inserted.front();
    if (inserted.size() != 1 || c == '\n' || static_cast<unsigned char>(c) >= 0x80) {
        close();
        return false;
    }
    if (opens_completion(c)) {
        run(text, caret);
        anchor_ = result_.replace.from;
        return open_;
    }
    if (open_) {
        // Typing on in the word filters the list; a character that starts another word closes it.
        if (run(text, caret) && result_.replace.from == anchor_) {
            return true;
        }
        close();
        return false;
    }
    // The first letter of a word, when something fits there.
    const bool first_letter = caret >= 1 && caret <= text.size() && is_ascii_word(c)
        && (caret < 2 || !is_ascii_word(text[caret - 2]));
    if (!first_letter) {
        return false;
    }
    run(text, caret);
    anchor_ = result_.replace.from;
    return open_;
}

bool Completer::wants(std::string_view inserted, char before) const
{
    if (open_) {
        return true; // to filter, or to close
    }
    if (inserted.size() != 1) {
        return false;
    }
    const char c = inserted.front();
    return opens_completion(c) || (is_ascii_word(c) && !is_ascii_word(before));
}

bool Completer::invoke(std::string_view text, std::size_t caret)
{
    run(text, caret);
    anchor_ = result_.replace.from;
    return open_;
}

void Completer::caret_moved(std::size_t caret)
{
    if (open_ && (caret < result_.replace.from || caret > result_.replace.to)) {
        close();
    }
}

bool Completer::key(Key key, std::size_t page)
{
    if (!open_) {
        return false;
    }
    const std::size_t last = result_.items.size() - 1;
    page = std::max<std::size_t>(page, 1);
    switch (key) {
    case Key::Up:
        selected_ = selected_ == 0 ? last : selected_ - 1;
        break;
    case Key::Down:
        selected_ = selected_ == last ? 0 : selected_ + 1;
        break;
    case Key::PageUp:
        selected_ = selected_ > page ? selected_ - page : 0;
        break;
    case Key::PageDown:
        selected_ = std::min(last, selected_ + page);
        break;
    case Key::Close:
        close();
        break;
    }
    return true;
}

std::optional<Accepted> Completer::accept() { return accept(selected_); }

std::optional<Accepted> Completer::accept(std::size_t index)
{
    if (!open_ || index >= result_.items.size()) {
        return std::nullopt;
    }
    const Item& item = result_.items[index];
    const std::string& insert = item.insert.empty() ? item.label : item.insert;
    Accepted out;
    out.edit.from = result_.replace.from;
    out.edit.to = result_.replace.to;
    if (item.snippet) {
        Expanded expanded = expand_snippet(insert);
        out.select_from = out.edit.from + expanded.first.from;
        out.select_to = out.edit.from + expanded.first.to;
        out.edit.insert = std::move(expanded.text);
    } else {
        out.edit.insert = insert;
        out.select_from = out.select_to = out.edit.from + insert.size();
    }
    close();
    return out;
}

void Completer::close()
{
    open_ = false;
    result_ = { };
    selected_ = 0;
}

} // namespace dd::complete
