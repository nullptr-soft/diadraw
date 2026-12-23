#include "text_completion.hpp"

#include <winrt/Microsoft.UI.Xaml.Documents.h>

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "diadraw/base/text.hpp"

namespace dd::winui {

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
namespace text = winrt::Microsoft::UI::Text;
using winrt::Windows::System::VirtualKey;

namespace {

    constexpr double kCompletionWidth = 320;
    constexpr double kCompletionHeight = 240;
    /// Rows a Page Up or Page Down moves by.
    constexpr std::size_t kCompletionPage = 8;

} // namespace

TextCompletion::TextCompletion(RichEditBox box, std::function<std::string()> text_of,
    dd::complete::Completer::Source source, std::function<bool()> app_edit)
    : box_(std::move(box))
    , text_of_(std::move(text_of))
    , app_edit_(std::move(app_edit))
    , completer_(std::move(source))
{
    rows_.SelectionMode(ListViewSelectionMode::Single);
    rows_.IsItemClickEnabled(true);
    // The text keeps the focus, so typing filters the list.
    rows_.IsTabStop(false);
    rows_.AllowFocusOnInteraction(false);
    rows_.Width(kCompletionWidth);
    rows_.MaxHeight(kCompletionHeight);
    rows_.ItemsSource(indexes_);
    rows_.ContainerContentChanging(
        [this](ListViewBase const& list, ContainerContentChangingEventArgs const& args) {
            fill_row(list, args);
        });
    rows_.ItemClick([this](auto const&, ItemClickEventArgs const& e) {
        const auto index = winrt::unbox_value_or<std::uint32_t>(e.ClickedItem(), UINT32_MAX);
        if (index != UINT32_MAX) {
            accept(index);
        }
        box_.Focus(FocusState::Programmatic);
    });
    frame_.Child(rows_);
    frame_.BorderThickness(ThicknessHelper::FromUniformLength(1));
    frame_.BorderBrush(Media::SolidColorBrush(winrt::Microsoft::UI::Colors::LightGray()));
    frame_.Background(Media::SolidColorBrush(winrt::Microsoft::UI::Colors::White()));
    popup_.Child(frame_);
    popup_.IsLightDismissEnabled(false);
    lost_focus_ = box_.LostFocus(winrt::auto_revoke, [this](auto const&, auto const&) {
        // A click on a row may take the focus before the row tells of the click.
        if (!accepting_ && !focus_in_list()) {
            close();
        }
    });
}

void TextCompletion::fill_row(ListViewBase const&, ContainerContentChangingEventArgs const& args)
{
    if (args.InRecycleQueue()) {
        return;
    }
    auto container = args.ItemContainer();
    container.IsTabStop(false);
    container.AllowFocusOnInteraction(false);
    const auto index = winrt::unbox_value_or<std::uint32_t>(args.Item(), UINT32_MAX);
    const auto& items = completer_.items();
    if (index >= items.size()) {
        return;
    }
    const auto& item = items[index];
    // The label with what the typed word matched in bold, and the detail after it, dimmed.
    TextBlock block;
    block.FontFamily(font_);
    block.FontSize(12);
    for (const auto& part : dd::complete::label_runs(item)) {
        Documents::Run run;
        run.Text(wide(std::string(part.text)));
        if (part.matched) {
            run.FontWeight(text::FontWeights::Bold());
        }
        block.Inlines().Append(run);
    }
    if (!item.detail.empty()) {
        Documents::Run run;
        run.Text(wide("   " + item.detail));
        run.Foreground(dim_);
        block.Inlines().Append(run);
    }
    container.Content(block);
    args.Handled(true);
}

bool TextCompletion::focus_in_list() const
{
    if (!box_.XamlRoot()) {
        return false;
    }
    auto focused
        = Input::FocusManager::GetFocusedElement(box_.XamlRoot()).try_as<DependencyObject>();
    for (; focused; focused = Media::VisualTreeHelper::GetParent(focused)) {
        if (focused == frame_) {
            return true;
        }
    }
    return false;
}

std::size_t TextCompletion::caret_in(const std::string& text) const
{
    const int caret = std::max(0, box_.Document().Selection().StartPosition());
    return dd::byte_offset(text, static_cast<std::size_t>(caret));
}

void TextCompletion::text_changed()
{
    // The window's own change (seen() closes the list) or a restyle, which changes no text.
    if (accepting_ || app_edit_()) {
        return;
    }
    std::string now = text_of_();
    if (now == last_) {
        return; // a format change, or one told already
    }
    const std::string before = std::exchange(last_, now);
    // What changed: the part between what stayed at the start and at the end.
    std::size_t prefix = 0;
    while (prefix < before.size() && prefix < now.size() && before[prefix] == now[prefix]) {
        ++prefix;
    }
    std::size_t suffix = 0;
    while (suffix < before.size() - prefix && suffix < now.size() - prefix
        && before[before.size() - 1 - suffix] == now[now.size() - 1 - suffix]) {
        ++suffix;
    }
    const std::string inserted = now.substr(prefix, now.size() - prefix - suffix);
    // A key typed over a selection types it, as in the other apps; a paste
    // closes the list (Completer::text_changed).
    if (inserted.empty() && !completer_.is_open()) {
        return;
    }
    completer_.text_changed(now, inserted, caret_in(now));
    show();
}

void TextCompletion::selection_changed()
{
    if (accepting_ || !completer_.is_open()) {
        return;
    }
    // The box may move its caret before it tells of the text it typed.
    if (text_of_() != last_) {
        return text_changed();
    }
    completer_.caret_moved(caret_in(last_));
    if (!completer_.is_open()) {
        show();
    }
}

bool TextCompletion::key_down(VirtualKey key, bool control)
{
    using Key = dd::complete::Completer::Key;
    if (control && key == VirtualKey::Space) {
        last_ = text_of_();
        completer_.invoke(last_, caret_in(last_));
        show();
        return true;
    }
    if (!completer_.is_open()) {
        return false;
    }
    switch (key) {
    case VirtualKey::Up:
        completer_.key(Key::Up);
        break;
    case VirtualKey::Down:
        completer_.key(Key::Down);
        break;
    case VirtualKey::PageUp:
        completer_.key(Key::PageUp, kCompletionPage);
        break;
    case VirtualKey::PageDown:
        completer_.key(Key::PageDown, kCompletionPage);
        break;
    case VirtualKey::Escape:
        completer_.key(Key::Close);
        break;
    case VirtualKey::Enter:
    case VirtualKey::Tab:
        accept();
        return true;
    default:
        return false;
    }
    if (completer_.is_open()) {
        select_row();
    } else {
        show();
    }
    return true;
}

void TextCompletion::accept(std::optional<std::size_t> index)
{
    auto accepted = index ? completer_.accept(*index) : completer_.accept();
    show();
    if (!accepted) {
        return;
    }
    const std::string before = text_of_();
    accepting_ = true;
    auto document = box_.Document();
    document
        .GetRange(static_cast<int>(dd::utf16_offset(before, accepted->edit.from)),
            static_cast<int>(dd::utf16_offset(before, accepted->edit.to)))
        .SetText(text::TextSetOptions::None, wide(accepted->edit.insert));
    last_ = text_of_();
    document.Selection().SetRange(static_cast<int>(dd::utf16_offset(last_, accepted->select_from)),
        static_cast<int>(dd::utf16_offset(last_, accepted->select_to)));
    accepting_ = false;
}

void TextCompletion::close()
{
    completer_.close();
    show();
}

void TextCompletion::show()
{
    if (!completer_.is_open()) {
        popup_.IsOpen(false);
        return;
    }
    // The list makes rows again only for the items in sight.
    // Fresh boxes, so the list makes every row in sight again: an index keeps its number when
    // the items under it change.
    std::vector<winrt::Windows::Foundation::IInspectable> indexes;
    indexes.reserve(completer_.items().size());
    for (std::uint32_t i = 0; i < completer_.items().size(); ++i) {
        indexes.push_back(winrt::box_value(i));
    }
    indexes_.ReplaceAll(indexes);
    // Under the word being completed.
    const int from = static_cast<int>(dd::utf16_offset(last_, completer_.replaced().from));
    winrt::Windows::Foundation::Rect word { };
    int hit = 0;
    box_.Document().GetRange(from, from).GetRect(text::PointOptions::ClientCoordinates, word, hit);
    const auto at
        = box_.TransformToVisual(nullptr).TransformPoint({ word.X, word.Y + word.Height });
    popup_.XamlRoot(box_.XamlRoot());
    popup_.HorizontalOffset(at.X);
    popup_.VerticalOffset(at.Y + 2);
    popup_.IsOpen(true);
    select_row();
}

void TextCompletion::select_row()
{
    const auto row = static_cast<std::uint32_t>(completer_.selected());
    if (row >= indexes_.Size()) {
        return;
    }
    rows_.SelectedIndex(static_cast<std::int32_t>(row));
    rows_.ScrollIntoView(indexes_.GetAt(row));
}

dd::canvas::CompletionList TextCompletion::list() const
{
    return dd::canvas::completion_list(completer_);
}

} // namespace dd::winui
