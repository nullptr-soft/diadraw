// Completion in the text pane: a popup under the word being typed, with what
// fits there (dd::complete::Completer decides when it opens, what it holds and
// what an accepted item writes, as in the other apps). It opens by itself after
// `:` `.` `=` `[` `"`, a space, or a word's first letter when anything fits,
// and on Ctrl+Space; Up, Down, Page Up and Page Down move the selection, Enter
// or Tab (or a click) accept it, and Esc closes it. The text box keeps the
// focus, so typing filters the list.

#pragma once

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "diadraw/canvas/script.hpp"
#include "diadraw/complete/completer.hpp"
#include "winrt.hpp"

namespace dd::winui {

class TextCompletion {
public:
    /// `text_of` reads the box's text (lines ending in \n); `source` is the
    /// document's completion; `app_edit` says whether the window itself is
    /// changing the box (an edit from the canvas, an undo), which closes the list
    /// rather than filters it.
    TextCompletion(winrt::Microsoft::UI::Xaml::Controls::RichEditBox box,
        std::function<std::string()> text_of, dd::complete::Completer::Source source,
        std::function<bool()> app_edit);
    // XAML handlers hold `this`.
    TextCompletion(const TextCompletion&) = delete;
    TextCompletion& operator=(const TextCompletion&) = delete;

    /// From the box's TextChanged: works out what was typed since the text it
    /// last saw (a format change is no change). Safe to call again for the same
    /// change. The window's own changes are not read: it tells the text it
    /// left with seen(), which closes the list, and a restyle changes no text.
    void text_changed();
    /// The box's text after the window changed it (loaded, undone, edited from
    /// the canvas), which the next typing is told against.
    void seen(std::string text)
    {
        last_ = std::move(text);
        close(); // the window's own change always ends the list
    }
    /// From the box's SelectionChanged.
    void selection_changed();
    /// A key pressed in the box (from its PreviewKeyDown); true when the list
    /// took it.
    bool key_down(winrt::Windows::System::VirtualKey key, bool control);
    void close();
    /// The list as it shows, for the gesture tests.
    [[nodiscard]] dd::canvas::CompletionList list() const;

private:
    void show();
    void select_row();
    /// Fills a row the list makes or reuses, for the item at its index.
    void fill_row(winrt::Microsoft::UI::Xaml::Controls::ListViewBase const& list,
        winrt::Microsoft::UI::Xaml::Controls::ContainerContentChangingEventArgs const& args);
    /// Whether the element with the focus is in the list, as it is while a row is clicked.
    [[nodiscard]] bool focus_in_list() const;
    void accept(std::optional<std::size_t> index = std::nullopt);
    [[nodiscard]] std::size_t caret_in(const std::string& text) const;

    winrt::Microsoft::UI::Xaml::Controls::RichEditBox box_;
    std::function<std::string()> text_of_;
    std::function<bool()> app_edit_;
    dd::complete::Completer completer_;
    winrt::Microsoft::UI::Xaml::Controls::Primitives::Popup popup_;
    winrt::Microsoft::UI::Xaml::Controls::Border frame_;
    winrt::Microsoft::UI::Xaml::Controls::ListView rows_;
    /// The items' indexes, the list's source: the list makes rows only for the
    /// items in sight, and fill_row draws them from the completer.
    winrt::Windows::Foundation::Collections::IObservableVector<
        winrt::Windows::Foundation::IInspectable>
        indexes_
        = winrt::single_threaded_observable_vector<winrt::Windows::Foundation::IInspectable>();
    /// What every row draws with.
    winrt::Microsoft::UI::Xaml::Media::FontFamily font_ { L"Consolas" };
    winrt::Microsoft::UI::Xaml::Media::SolidColorBrush dim_ {
        winrt::Microsoft::UI::Colors::Gray()
    };
    /// The box's text as the last change left it, to tell what the next one
    /// typed.
    std::string last_;
    /// Set while an accepted item is written, which the list must not take for
    /// typing.
    bool accepting_ = false;
    /// Last: the box outlives the list, so its handler goes first.
    winrt::Microsoft::UI::Xaml::Controls::RichEditBox::LostFocus_revoker lost_focus_;
};

} // namespace dd::winui
