#include "add_panel.hpp"

#include "automation.hpp"
#include "host/automation_ids.hpp"

#include "host/document.hpp"
#include "painter.hpp"

namespace dd::winui {

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using winrt::Windows::Foundation::IInspectable;
using Color = winrt::Windows::UI::Color;

namespace {

    /// An entry's picture, in pixels at 96 dpi, and the width of its button (wider, for the name).
    constexpr float kIcon = 36;
    constexpr double kCell = 74, kPanelWidth = 264;
    constexpr std::size_t kColumns = 3;

} // namespace

AddPanel::AddPanel()
{
    root_.Width(kPanelWidth);
    root_.Visibility(Visibility::Collapsed);
    RowDefinition head_row, list_row;
    head_row.Height(GridLengthHelper::Auto());
    list_row.Height(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    root_.RowDefinitions().Append(head_row);
    root_.RowDefinitions().Append(list_row);

    Grid head;
    head.Margin(ThicknessHelper::FromLengths(8, 8, 8, 6));
    ColumnDefinition search_column, close_column;
    search_column.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    close_column.Width(GridLengthHelper::Auto());
    head.ColumnDefinitions().Append(search_column);
    head.ColumnDefinitions().Append(close_column);
    search_.PlaceholderText(L"Search kinds…");
    set_automation_id(search_, dd::host::automation_id::kAddSearch);
    search_.TextChanged([this](IInspectable const&, TextChangedEventArgs const&) { fill(); });
    Grid::SetColumn(search_, 0);
    head.Children().Append(search_);
    Button close;
    close.Content(winrt::box_value(L"✕")); // ✕
    close.Margin(ThicknessHelper::FromLengths(4, 0, 0, 0));
    close.Background(Media::SolidColorBrush(kTransparent));
    close.BorderThickness(ThicknessHelper::FromUniformLength(0));
    ToolTipService::SetToolTip(close, winrt::box_value(L"Close the Add panel"));
    close.Click([this](IInspectable const&, RoutedEventArgs const&) {
        if (closed) {
            closed();
        }
    });
    Grid::SetColumn(close, 1);
    head.Children().Append(close);
    Grid::SetRow(head, 0);
    root_.Children().Append(head);

    ScrollViewer scroll;
    scroll.HorizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
    scroll.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
    list_.Spacing(2);
    list_.Padding(ThicknessHelper::FromLengths(8, 0, 8, 8));
    scroll.Content(list_);
    Grid::SetRow(scroll, 1);
    root_.Children().Append(scroll);
}

bool AddPanel::shown() const { return root_.Visibility() == Visibility::Visible; }

void AddPanel::show(bool shown)
{
    root_.Visibility(shown ? Visibility::Visible : Visibility::Collapsed);
    if (!shown) {
        return;
    }
    // The list is filled when the panel first opens; clearing a search fills it again
    // (TextChanged).
    if (search_.Text().empty()) {
        fill();
    } else {
        search_.Text(L"");
    }
    search_.Focus(FocusState::Programmatic);
}

Media::ImageSource AddPanel::icon(const std::string& value)
{
    if (auto it = icons_.find(value); it != icons_.end()) {
        return it->second;
    }
    Media::ImageSource source { nullptr };
    if (auto list = dd::host::add_choice_icon(value, kIcon)) {
        namespace canvas = winrt::Microsoft::Graphics::Canvas;
        try {
            // At twice the size in pixels, so the picture stays sharp on a high-DPI screen.
            canvas::UI::Xaml::CanvasImageSource drawn(
                canvas::CanvasDevice::GetSharedDevice(), kIcon, kIcon, 192.0f);
            auto ds = drawn.CreateDrawingSession(kTransparent);
            paint(ds, *list);
            ds.Close();
            source = drawn;
        } catch (const winrt::hresult_error&) {
            // No device (a lost one, or none in a test run): the entry keeps its name only.
        }
    }
    icons_.emplace(value, source);
    return source;
}

void AddPanel::fill()
{
    list_.Children().Clear();
    std::string query = narrow(search_.Text());
    std::string heading;
    StackPanel row { nullptr };
    for (const auto& choice : dd::host::add_choices()) {
        if (!dd::host::add_choice_matches(choice, query)) {
            continue;
        }
        std::string next = dd::host::add_choice_heading(choice);
        if (!row || next != heading) {
            heading = next;
            TextBlock label;
            label.Text(wide(heading));
            label.FontSize(12);
            label.FontWeight(winrt::Microsoft::UI::Text::FontWeights::SemiBold());
            label.Opacity(0.7);
            label.Margin(ThicknessHelper::FromLengths(0, list_.Children().Size() ? 8 : 0, 0, 2));
            list_.Children().Append(label);
            row = nullptr;
        }
        if (!row || row.Children().Size() == kColumns) {
            row = StackPanel();
            row.Orientation(Orientation::Horizontal);
            row.Spacing(2);
            list_.Children().Append(row);
        }
        StackPanel content;
        content.Spacing(2);
        Image picture;
        picture.Width(kIcon);
        picture.Height(kIcon);
        if (auto source = icon(choice.value)) {
            picture.Source(source);
        }
        content.Children().Append(picture);
        TextBlock name;
        name.Text(wide(choice.label));
        name.FontSize(11);
        name.TextAlignment(TextAlignment::Center);
        name.TextWrapping(TextWrapping::Wrap);
        name.MaxLines(2);
        name.TextTrimming(TextTrimming::CharacterEllipsis);
        content.Children().Append(name);
        Button button;
        button.Width(kCell);
        button.Padding(ThicknessHelper::FromUniformLength(2));
        button.Background(Media::SolidColorBrush(kTransparent));
        button.BorderThickness(ThicknessHelper::FromUniformLength(0));
        button.Content(content);
        ToolTipService::SetToolTip(
            button, winrt::box_value(wide(choice.label + "\n" + choice.value)));
        set_automation_id(button, dd::host::automation_id::add(choice.value));
        button.Click([this, value = choice.value](IInspectable const&, RoutedEventArgs const&) {
            if (chosen) {
                chosen(value);
            }
        });
        row.Children().Append(button);
    }
    if (list_.Children().Size() == 0) {
        TextBlock none;
        none.Text(L"No kind matches.");
        none.Opacity(0.6);
        list_.Children().Append(none);
    }
}

} // namespace dd::winui
