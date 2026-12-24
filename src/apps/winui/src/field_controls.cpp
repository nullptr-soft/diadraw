#include "field_controls.hpp"

#include <winrt/Microsoft.UI.Xaml.Automation.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iterator>

#include "diadraw/base/text.hpp"
#include "diadraw/render/svg.hpp"
#include "host/swatches.hpp"
#include "painter.hpp"

namespace dd::winui {

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using namespace winrt::Microsoft::UI::Xaml::Input;
using dd::host::StyleControl;
using dd::host::StyleKey;
using winrt::Microsoft::UI::Xaml::Automation::AutomationProperties;
using winrt::Windows::Foundation::IInspectable;
using winrt::Windows::System::VirtualKey;
using Color = winrt::Windows::UI::Color;

namespace {

    constexpr Color kInk { 255, 31, 31,
        31 }; ///< the window's text colour (it keeps the light theme)
    constexpr Color kDefaultLine { 255, 0xe1, 0x1d,
        0x48 }; ///< #e11d48, as the other apps draw "default"

    Media::SolidColorBrush brush(Color c) { return Media::SolidColorBrush(c); }

    std::string hex_of(Color c)
    {
        char out[8];
        std::snprintf(out, sizeof out, "#%02x%02x%02x", c.R, c.G, c.B);
        return out;
    }

    winrt::Windows::Foundation::IReference<bool> checked(bool on)
    {
        return winrt::Windows::Foundation::IReference<bool>(on);
    }

    bool is_checked(IInspectable const& sender)
    {
        auto value = sender.as<Primitives::ToggleButton>().IsChecked();
        return value && value.Value();
    }

    void set_tip(DependencyObject const& element, const std::string& tip)
    {
        ToolTipService::SetToolTip(element, winrt::box_value(wide(tip)));
    }

    /// A small borderless button, named `tip` for the tooltip and screen readers; its content is
    /// set by the caller.
    void style_flat_button(Button const& button, const std::string& tip)
    {
        button.Background(brush(kTransparent));
        button.BorderThickness(ThicknessHelper::FromUniformLength(0));
        button.Padding(ThicknessHelper::FromUniformLength(4));
        button.MinWidth(0);
        button.MinHeight(0);
        button.VerticalAlignment(VerticalAlignment::Center);
        set_tip(button, tip);
        AutomationProperties::SetName(button, wide(tip));
    }

    /// A small borderless button showing `symbol`, named `tip` for the tooltip and screen readers.
    void style_icon_button(Button const& button, Symbol symbol, const std::string& tip)
    {
        button.Content(SymbolIcon(symbol));
        style_flat_button(button, tip);
    }

    Button icon_button(Symbol symbol, const std::string& tip)
    {
        Button button;
        style_icon_button(button, symbol, tip);
        return button;
    }

    /// Calls `enter` on Enter and `escape` on Escape in a text box (each marks the key handled).
    template <class Enter, class Escape>
    void on_keys(TextBox const& box, Enter enter, Escape escape)
    {
        box.PreviewKeyDown([enter, escape](IInspectable const&, KeyRoutedEventArgs const& e) {
            if (e.Key() == VirtualKey::Enter) {
                enter();
                e.Handled(true);
            } else if (e.Key() == VirtualKey::Escape) {
                escape();
                e.Handled(true);
            }
        });
    }

    /// A swatch (or the colour button's well) in `color`, with a thin edge so white shows on white;
    /// no colour draws the diagonal line that means "default".
    FrameworkElement swatch(const std::string& color, double width, double height)
    {
        Border edge;
        edge.Width(width);
        edge.Height(height);
        edge.BorderThickness(ThicknessHelper::FromUniformLength(1));
        edge.BorderBrush(brush(Color { 64, 0, 0, 0 }));
        if (auto n = dd::host::normalized_color(color)) {
            edge.Background(brush(color_of(*n)));
        } else {
            edge.Background(brush(Color { 255, 255, 255, 255 }));
            Shapes::Line line;
            line.X1(1);
            line.Y1(height - 3);
            line.X2(width - 3);
            line.Y2(1);
            line.Stroke(brush(kDefaultLine));
            line.StrokeThickness(1.5);
            edge.Child(line);
        }
        return edge;
    }

    /// Set by a FocusMove: where the focus is going.
    thread_local std::optional<DependencyObject> g_moving_to;

} // namespace

winrt::Windows::UI::Color color_of(const std::string& hex)
{
    auto byte = [&](std::size_t at) {
        return static_cast<uint8_t>(std::stoi(hex.substr(at, 2), nullptr, 16));
    };
    return { 255, byte(1), byte(3), byte(5) };
}

void on_leaving(UIElement const& element, std::function<void()> f)
{
    element.LosingFocus([f = std::move(f)](auto const&, LosingFocusEventArgs const& e) {
        FocusMove move(e.NewFocusedElement());
        f();
    });
}

FocusMove::FocusMove(DependencyObject const& to)
    : previous_(std::move(g_moving_to))
{
    g_moving_to = to;
}

FocusMove::~FocusMove() { g_moving_to = std::move(previous_); }

bool has_focus_within(UIElement const& element)
{
    if (!element) {
        return false;
    }
    DependencyObject focused { nullptr };
    if (g_moving_to) {
        focused = *g_moving_to;
    } else {
        auto root = element.XamlRoot();
        if (!root) {
            return false;
        }
        focused = FocusManager::GetFocusedElement(root).try_as<DependencyObject>();
    }
    for (DependencyObject at = focused; at; at = Media::VisualTreeHelper::GetParent(at)) {
        if (at == element) {
            return true;
        }
    }
    return false;
}

std::string text_of(TextBox const& box)
{
    std::string s = narrow(box.Text());
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '\r') {
            out += s[i];
        } else if (i + 1 >= s.size() || s[i + 1] != '\n') {
            out += '\n'; // a lone \r; a \r\n keeps only its \n
        }
    }
    return out;
}

void FieldControl::later(std::function<void()> f) const
{
    auto queue = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
    if (!queue) {
        return;
    }
    std::weak_ptr<char> alive = alive_;
    queue.TryEnqueue([alive, f = std::move(f)] {
        if (!alive.expired()) {
            f();
        }
    });
}

// ── ChoiceEntry ──────────────────────────────────────────────────────────────────────────────

ChoiceEntry::ChoiceEntry()
{
    set_root(grid_);
    ColumnDefinition text, button;
    text.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    button.Width(GridLengthHelper::Auto());
    grid_.ColumnDefinitions().Append(text);
    grid_.ColumnDefinitions().Append(button);
    grid_.ColumnSpacing(2);
    Grid::SetColumn(entry_, 0);
    Grid::SetColumn(button_, 1);
    grid_.Children().Append(entry_);
    grid_.Children().Append(button_);
    button_.Flyout(menu_);
    button_.IsEnabled(false); // until there is something to choose
    set_tip(button_, "Choose");
    AutomationProperties::SetName(button_, L"Choose");
    menu_.Placement(Primitives::FlyoutPlacementMode::BottomEdgeAlignedRight);
    menu_.Opening([this](IInspectable const&, IInspectable const&) {
        if (!menu_built_) {
            build_menu();
        }
    });
}

void ChoiceEntry::set_choices(const std::vector<dd::host::Choice>& choices)
{
    if (choices == choices_) {
        return;
    }
    choices_ = choices;
    menu_built_ = false;
    button_.IsEnabled(!choices_.empty());
}

void ChoiceEntry::build_menu()
{
    menu_.Items().Clear();
    // Built-in entries at the top level; a submenu per group (a library, or kinds the document
    // uses that nothing lists), in the order the groups first come.
    std::vector<std::pair<std::string, MenuFlyoutSubItem>> groups;
    for (const auto& c : choices_) {
        MenuFlyoutItem item;
        item.Text(
            wide(c.group.empty() || c.label == c.value ? c.label : c.label + "  ·  " + c.value));
        item.Click([this, value = c.value](IInspectable const&, RoutedEventArgs const&) {
            entry_.Text(wide(value));
            notify();
        });
        if (c.group.empty()) {
            menu_.Items().Append(item);
            continue;
        }
        auto group = std::find_if(
            groups.begin(), groups.end(), [&](const auto& g) { return g.first == c.group; });
        if (group == groups.end()) {
            if (groups.empty() && menu_.Items().Size() > 0) {
                menu_.Items().Append(MenuFlyoutSeparator());
            }
            MenuFlyoutSubItem sub;
            sub.Text(wide(c.group));
            menu_.Items().Append(sub);
            group = groups.emplace(groups.end(), c.group, sub);
        }
        group->second.Items().Append(item);
    }
    menu_built_ = true;
}

void ChoiceEntry::show_text(const std::string& text, bool keep_typing)
{
    if (keep_typing && editing()) {
        return;
    }
    entry_.Text(wide(text));
}

// ── TextField ────────────────────────────────────────────────────────────────────────────────

TextField::TextField(bool multiline, const std::string& placeholder)
{
    set_root(box_);
    box_.PlaceholderText(wide(placeholder));
    if (multiline) {
        box_.AcceptsReturn(true);
        box_.TextWrapping(TextWrapping::Wrap);
        box_.MinHeight(72);
    }
    box_.PreviewKeyDown([this, multiline](IInspectable const&, KeyRoutedEventArgs const& e) {
        if (e.Key() == VirtualKey::Escape) {
            box_.Text(wide(shown_)); // Escape puts the field back
            e.Handled(true);
        } else if (e.Key() == VirtualKey::Enter && !multiline) {
            if (text() != shown_) {
                notify();
            }
            e.Handled(true);
        }
    });
    on_leaving(box_, [this] {
        if (text() != shown_) {
            notify();
        }
    });
}

void TextField::show_text(const std::string& text, bool keep_typing)
{
    shown_ = text; // what Escape puts back, also while the box keeps what is typed
    if (keep_typing && editing()) {
        return;
    }
    box_.Text(wide(text));
}

// ── TagsField ────────────────────────────────────────────────────────────────────────────────

TagsField::TagsField()
{
    set_root(panel_);
    panel_.Spacing(2);
    chips_.Orientation(Orientation::Horizontal);
    chips_.Spacing(4);
    chips_scroll_.Content(chips_);
    chips_scroll_.HorizontalScrollMode(ScrollMode::Enabled);
    chips_scroll_.HorizontalScrollBarVisibility(ScrollBarVisibility::Auto);
    chips_scroll_.VerticalScrollMode(ScrollMode::Disabled);
    chips_scroll_.VerticalScrollBarVisibility(ScrollBarVisibility::Disabled);
    chips_scroll_.Visibility(Visibility::Collapsed);
    panel_.Children().Append(chips_scroll_);
    panel_.Children().Append(entry_.root());
    auto entry = entry_.entry();
    entry.PlaceholderText(L"add a tag");
    entry_.changed = [this] { add_typed(); }; // a tag picked from the list
    on_keys(entry, [this] { add_typed(); }, [this] { entry_.entry().Text(L""); });
    on_leaving(entry, [this] { add_typed(); });
    // A comma adds the tag typed so far.
    entry.TextChanged([this](IInspectable const&, TextChangedEventArgs const&) {
        if (text_of(entry_.entry()).find(',') != std::string::npos) {
            add_typed();
        }
    });
}

void TagsField::set_suggestions(const std::vector<std::string>& tags)
{
    std::vector<dd::host::Choice> choices;
    choices.reserve(tags.size());
    for (const auto& t : tags) {
        choices.push_back({ t, t, "" });
    }
    entry_.set_choices(choices);
}

void TagsField::add_typed()
{
    auto typed = dd::host::split_tags(entry_.text());
    if (typed.empty()) {
        return;
    }
    auto tags = dd::host::split_tags(text_);
    for (auto& t : typed) {
        if (std::find(tags.begin(), tags.end(), t) == tags.end()) {
            tags.push_back(std::move(t));
        }
    }
    entry_.entry().Text(L"");
    set(tags);
}

void TagsField::set(const std::vector<std::string>& tags)
{
    std::string text = dd::host::join_tags(tags);
    if (text == text_) {
        return;
    }
    text_ = std::move(text);
    rebuild();
    notify();
}

void TagsField::show_text(const std::string& text, bool keep_typing)
{
    if (keep_typing && editing() && text == text_) {
        return;
    }
    std::string normal = dd::host::join_tags(dd::host::split_tags(text));
    // The same chips stay: a refresh between pressing a chip's button and letting go would
    // otherwise replace the button and lose the click.
    if (normal == text_) {
        return;
    }
    text_ = std::move(normal);
    rebuild();
}

void TagsField::rebuild()
{
    chips_.Children().Clear();
    for (const auto& tag : dd::host::split_tags(text_)) {
        Border chip;
        chip.Background(brush(Color { 255, 0xe6, 0xec, 0xf5 }));
        chip.CornerRadius(CornerRadiusHelper::FromUniformRadius(4));
        chip.Padding(ThicknessHelper::FromLengths(8, 0, 0, 0));
        StackPanel content;
        content.Orientation(Orientation::Horizontal);
        TextBlock label;
        label.Text(wide(tag));
        label.VerticalAlignment(VerticalAlignment::Center);
        content.Children().Append(label);
        auto remove = icon_button(Symbol::Cancel, "Remove " + tag);
        remove.Click([this, tag](IInspectable const&, RoutedEventArgs const&) {
            // After this handler: the chip holding the button goes away.
            later([this, tag] {
                auto tags = dd::host::split_tags(text_);
                tags.erase(std::remove(tags.begin(), tags.end(), tag), tags.end());
                set(tags);
            });
        });
        content.Children().Append(remove);
        chip.Child(content);
        chips_.Children().Append(chip);
    }
    chips_scroll_.Visibility(text_.empty() ? Visibility::Collapsed : Visibility::Visible);
}

// ── PropertiesTable ──────────────────────────────────────────────────────────────────────────

PropertiesTable::PropertiesTable()
{
    set_root(panel_);
    panel_.Spacing(2);
    rows_panel_.Spacing(2);
    panel_.Children().Append(rows_panel_);
    auto add = icon_button(Symbol::Add, "Add a property");
    add.HorizontalAlignment(HorizontalAlignment::Left);
    add.Click([this](IInspectable const&, RoutedEventArgs const&) {
        add_row("", "");
        rows_.back().key.Focus(FocusState::Programmatic);
    });
    panel_.Children().Append(add);
}

void PropertiesTable::add_row(const std::string& key, const std::string& value)
{
    Grid grid;
    ColumnDefinition k, v, button;
    k.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    v.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    button.Width(GridLengthHelper::Auto());
    grid.ColumnDefinitions().Append(k);
    grid.ColumnDefinitions().Append(v);
    grid.ColumnDefinitions().Append(button);
    grid.ColumnSpacing(2);
    TextBox key_box, value_box;
    key_box.Text(wide(key));
    value_box.Text(wide(value));
    key_box.PlaceholderText(L"key");
    value_box.PlaceholderText(L"value");
    int column = 0;
    for (const auto& box : { key_box, value_box }) {
        box.MinWidth(0);
        // Escape puts the rows back to the field's text.
        on_keys(box, [this] { commit_rows(); }, [this] { later([this] { show_rows(text_); }); });
        on_leaving(box, [this] { commit_rows(); });
        Grid::SetColumn(box, column++);
        grid.Children().Append(box);
    }
    auto remove = icon_button(Symbol::Remove, "Remove this property");
    // Weak: the row holds the button, which holds this handler.
    remove.Click([this, row = winrt::make_weak(grid)](IInspectable const&, RoutedEventArgs const&) {
        later([this, row] {
            auto removed = row.get();
            if (!removed) {
                return;
            }
            auto at = std::find_if(
                rows_.begin(), rows_.end(), [&](const Row& r) { return r.grid == removed; });
            if (at == rows_.end()) {
                return;
            }
            rows_.erase(at);
            uint32_t index = 0;
            if (rows_panel_.Children().IndexOf(removed, index)) {
                rows_panel_.Children().RemoveAt(index);
            }
            commit_rows();
        });
    });
    Grid::SetColumn(remove, 2);
    grid.Children().Append(remove);
    rows_panel_.Children().Append(grid);
    rows_.push_back({ grid, key_box, value_box });
}

std::string PropertiesTable::rows_text() const
{
    std::vector<std::pair<std::string, std::string>> rows;
    rows.reserve(rows_.size());
    for (const auto& r : rows_) {
        rows.emplace_back(text_of(r.key), text_of(r.value));
    }
    return dd::host::property_text(rows);
}

void PropertiesTable::commit_rows()
{
    if (rebuilding_) {
        return; // a box removed while the rows are rebuilt may report losing the focus
    }
    std::string text = rows_text();
    if (text == text_) {
        return;
    }
    text_ = std::move(text);
    notify();
}

bool PropertiesTable::shows(const std::string& text) const
{
    auto rows = dd::host::property_rows(text);
    return std::ranges::equal(rows, rows_, [](const auto& p, const Row& r) {
        return text_of(r.key) == p.first && text_of(r.value) == p.second;
    });
}

void PropertiesTable::show_text(const std::string& text, bool keep_typing)
{
    if (keep_typing && editing()) {
        return;
    }
    // The same rows stay when they show exactly this text: a refresh between pressing a row's
    // button and letting go would otherwise replace the button and lose the click.
    if (shows(text)) {
        text_ = text;
        return;
    }
    show_rows(text);
}

void PropertiesTable::show_rows(std::string text)
{
    if (rebuilding_) {
        return;
    }
    rebuilding_ = true;
    text_ = std::move(text);
    rows_.clear();
    rows_panel_.Children().Clear();
    for (const auto& [k, v] : dd::host::property_rows(text_)) {
        add_row(k, v);
    }
    rebuilding_ = false;
}

// ── ColorField ───────────────────────────────────────────────────────────────────────────────

ColorField::ColorField(bool compact)
    : compact_(compact)
{
    set_root(row_);
    row_.Orientation(Orientation::Horizontal);
    row_.Spacing(4);
    button_.Padding(ThicknessHelper::FromUniformLength(4));
    button_.MinWidth(0);
    button_.MinHeight(0);
    button_.Flyout(flyout_);
    // The swatches are built when first opened: most fields never are.
    flyout_.Opening([this](IInspectable const&, IInspectable const&) {
        if (!swatches_page_) {
            build_flyout();
        }
        swatches_page_.Visibility(Visibility::Visible);
        custom_page_.Visibility(Visibility::Collapsed);
    });
    row_.Children().Append(button_);
    style_icon_button(clear_, Symbol::Clear, "Use the default colour");
    clear_.Click([this](IInspectable const&, RoutedEventArgs const&) { pick(""); });
    row_.Children().Append(clear_);
    if (!compact_) {
        hex_.FontFamily(Media::FontFamily(L"Consolas"));
        hex_.FontSize(12);
        hex_.Opacity(0.7);
        hex_.VerticalAlignment(VerticalAlignment::Center);
        row_.Children().Append(hex_);
    }
    show();
}

void ColorField::build_flyout()
{
    StackPanel content;
    swatches_page_ = StackPanel();
    swatches_page_.Spacing(6);
    // The swatches, row by row.
    Grid grid;
    grid.RowSpacing(2);
    grid.ColumnSpacing(2);
    const auto& rows = dd::host::color_swatches();
    std::size_t columns = 0;
    for (const auto& r : rows) {
        columns = std::max(columns, r.size());
    }
    for (std::size_t c = 0; c < columns; ++c) {
        ColumnDefinition column;
        column.Width(GridLengthHelper::Auto());
        grid.ColumnDefinitions().Append(column);
    }
    for (std::size_t r = 0; r < rows.size(); ++r) {
        RowDefinition row;
        row.Height(GridLengthHelper::Auto());
        grid.RowDefinitions().Append(row);
        for (std::size_t c = 0; c < rows[r].size(); ++c) {
            const auto& s = rows[r][c];
            Border ring; // marks the current colour
            ring.BorderThickness(ThicknessHelper::FromUniformLength(2));
            ring.CornerRadius(CornerRadiusHelper::FromUniformRadius(2));
            ring.Padding(ThicknessHelper::FromUniformLength(1));
            ring.Child(swatch(s.color, 18, 18));
            Button b;
            b.Content(ring);
            b.Padding(ThicknessHelper::FromUniformLength(0));
            b.MinWidth(0);
            b.MinHeight(0);
            b.Background(brush(kTransparent));
            b.BorderThickness(ThicknessHelper::FromUniformLength(0));
            set_tip(b, s.name + "  " + s.color);
            AutomationProperties::SetName(b, wide(s.name));
            b.Click([this, color = s.color](IInspectable const&, RoutedEventArgs const&) {
                flyout_.Hide();
                pick(color);
            });
            // A gap between the first row (the greys) and the colours.
            if (r == 1) {
                b.Margin(ThicknessHelper::FromLengths(0, 4, 0, 0));
            }
            Grid::SetRow(b, static_cast<int32_t>(r));
            Grid::SetColumn(b, static_cast<int32_t>(c));
            grid.Children().Append(b);
            rings_.emplace_back(s.color, ring);
        }
    }
    swatches_page_.Children().Append(grid);

    // Custom… opens a colour picker in the same flyout; Default clears the colour.
    Grid actions;
    ColumnDefinition left, right;
    left.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    right.Width(GridLengthHelper::Auto());
    actions.ColumnDefinitions().Append(left);
    actions.ColumnDefinitions().Append(right);
    Button custom;
    custom.Content(winrt::box_value(L"Custom…"));
    custom.Click([this](IInspectable const&, RoutedEventArgs const&) {
        picker_.Color(color_of(dd::host::normalized_color(value_).value_or("#ffffff")));
        swatches_page_.Visibility(Visibility::Collapsed);
        custom_page_.Visibility(Visibility::Visible);
    });
    default_ = Button();
    default_.Content(winrt::box_value(L"Default"));
    set_tip(default_, "Use the default colour");
    default_.Click([this](IInspectable const&, RoutedEventArgs const&) {
        flyout_.Hide();
        pick("");
    });
    Grid::SetColumn(default_, 1);
    actions.Children().Append(custom);
    actions.Children().Append(default_);
    swatches_page_.Children().Append(actions);

    custom_page_ = StackPanel();
    custom_page_.Spacing(6);
    picker_ = ColorPicker();
    picker_.IsAlphaEnabled(false);
    picker_.IsHexInputVisible(true);
    picker_.IsMoreButtonVisible(false);
    custom_page_.Children().Append(picker_);
    StackPanel buttons;
    buttons.Orientation(Orientation::Horizontal);
    buttons.Spacing(6);
    buttons.HorizontalAlignment(HorizontalAlignment::Right);
    Button back, use;
    back.Content(winrt::box_value(L"Back"));
    back.Click([this](IInspectable const&, RoutedEventArgs const&) {
        custom_page_.Visibility(Visibility::Collapsed);
        swatches_page_.Visibility(Visibility::Visible);
    });
    use.Content(winrt::box_value(L"Use Colour"));
    if (auto accent
        = Application::Current().Resources().TryLookup(winrt::box_value(L"AccentButtonStyle"))) {
        if (auto style = accent.try_as<winrt::Microsoft::UI::Xaml::Style>()) {
            use.Style(style);
        }
    }
    use.Click([this](IInspectable const&, RoutedEventArgs const&) {
        flyout_.Hide();
        pick(hex_of(picker_.Color()));
    });
    buttons.Children().Append(back);
    buttons.Children().Append(use);
    custom_page_.Children().Append(buttons);
    custom_page_.Visibility(Visibility::Collapsed);

    content.Children().Append(swatches_page_);
    content.Children().Append(custom_page_);
    flyout_.Content(content);
    show();
}

void ColorField::pick(const std::string& value)
{
    if (value == value_) {
        return;
    }
    value_ = value;
    show();
    notify();
}

void ColorField::show_text(const std::string& text, bool)
{
    value_ = text;
    show();
}

void ColorField::show()
{
    button_.Content(swatch(value_, compact_ ? 22 : 28, 16));
    auto current = dd::host::normalized_color(value_);
    for (const auto& [color, ring] : rings_) {
        ring.BorderBrush(brush(current == color ? kInk : kTransparent));
    }
    if (default_) {
        default_.IsEnabled(!value_.empty());
    }
    clear_.Visibility(value_.empty() ? Visibility::Collapsed : Visibility::Visible);
    std::string shown = value_.empty() ? "default" : value_;
    hex_.Text(wide(shown));
    set_tip(button_, shown);
    AutomationProperties::SetName(button_, wide("Colour: " + shown));
}

// ── StyleEditor ──────────────────────────────────────────────────────────────────────────────

void StyleEditor::show_port_keys(bool shown)
{
    for (auto& element : port_rows_) {
        element.Visibility(shown ? Visibility::Visible : Visibility::Collapsed);
    }
}

void StyleEditor::show_body_keys(bool shown)
{
    for (auto& element : body_rows_) {
        element.Visibility(shown ? Visibility::Visible : Visibility::Collapsed);
    }
}

StyleEditor::StyleEditor(dd::StyleTarget target)
    : target_(target)
{
    set_root(card_);
    card_.Background(brush(Color { 255, 0xf7, 0xf7, 0xf8 }));
    card_.BorderBrush(brush(Color { 255, 0xe0, 0xe0, 0xe0 }));
    card_.BorderThickness(ThicknessHelper::FromUniformLength(1));
    card_.CornerRadius(CornerRadiusHelper::FromUniformRadius(6));
    card_.Padding(ThicknessHelper::FromLengths(8, 6, 8, 8));
    Grid grid;
    ColumnDefinition labels, fields;
    labels.Width(GridLengthHelper::Auto());
    fields.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    grid.ColumnDefinitions().Append(labels);
    grid.ColumnDefinitions().Append(fields);
    grid.ColumnSpacing(8);
    grid.RowSpacing(4);
    int32_t row = 0;
    // A key only a port has (Port's side) is placed in a row hidden with the others like it.
    bool port_row = false;
    // So is a key only an element drawn with a body has (Body fill), its section's heading aside.
    bool body_row = false;
    auto place = [&](FrameworkElement const& element, int32_t column, int32_t span = 1) {
        if (port_row) {
            port_rows_.push_back(element);
        }
        if (body_row) {
            body_rows_.push_back(element);
        }
        while (static_cast<int32_t>(grid.RowDefinitions().Size()) <= row) {
            RowDefinition r;
            r.Height(GridLengthHelper::Auto());
            grid.RowDefinitions().Append(r);
        }
        Grid::SetRow(element, row);
        Grid::SetColumn(element, column);
        Grid::SetColumnSpan(element, span);
        grid.Children().Append(element);
    };
    auto caption = [](const std::string& text) {
        TextBlock label;
        label.Text(wide(text));
        label.Opacity(0.7);
        label.HorizontalAlignment(HorizontalAlignment::Right);
        label.VerticalAlignment(VerticalAlignment::Center);
        return label;
    };

    std::string section;
    const auto& keys = dd::host::style_keys(target);
    controls_.reserve(keys.size());
    for (const auto& k : keys) {
        port_row = k.port_only;
        body_row = false;
        if (k.section != section) {
            section = k.section;
            TextBlock heading;
            heading.Text(wide(section));
            heading.FontWeight(winrt::Microsoft::UI::Text::FontWeights::SemiBold());
            if (row) {
                heading.Margin(ThicknessHelper::FromLengths(0, 6, 0, 0));
            }
            place(heading, 0, 2);
            ++row;
        }
        body_row = k.body_only;
        place(caption(k.label), 0);
        Control c { &k };
        const std::size_t at = controls_.size();
        FrameworkElement widget { nullptr };
        switch (k.control) {
        case StyleControl::Color: {
            c.color = std::make_unique<ColorField>(true);
            c.color->changed = [this, &k, field = c.color.get()] { set(k, field->text()); };
            widget = c.color->root();
            break;
        }
        case StyleControl::Number: {
            c.entry = TextBox();
            c.entry.PlaceholderText(wide(k.fallback));
            c.entry.Width(72);
            // The handlers find the box through `controls_`: one holding the box would keep it
            // alive.
            auto typed
                = [this, &k, at] { set(k, std::string(dd::trim(text_of(controls_[at].entry)))); };
            // Escape puts the box back to the style's value (show() leaves a focused box alone).
            on_keys(c.entry, typed, [this, &k, at] {
                controls_[at].entry.Text(
                    wide(dd::host::style_control_value(style_, k).value_or("")));
            });
            on_leaving(c.entry, typed);
            widget = c.entry;
            break;
        }
        case StyleControl::Flag: {
            c.check = CheckBox();
            c.check.MinWidth(0);
            auto toggled = [this, &k](IInspectable const& sender, RoutedEventArgs const&) {
                if (!filling_) {
                    set(k, is_checked(sender) ? "1" : "0");
                }
            };
            c.check.Checked(toggled);
            c.check.Unchecked(toggled);
            widget = c.check;
            break;
        }
        case StyleControl::Choice: {
            c.choice = ComboBox();
            c.choice.MinWidth(120);
            // Ends and dash patterns show a preview of the line beside their name.
            bool previews = k.sample("").has_value();
            for (const auto& choice : k.choices) {
                ComboBoxItem item;
                if (previews) {
                    StackPanel entry;
                    entry.Orientation(Orientation::Horizontal);
                    entry.Spacing(6);
                    Image image;
                    image.Width(48);
                    image.Height(14);
                    TextBlock label;
                    label.Text(wide(choice.label));
                    entry.Children().Append(image);
                    entry.Children().Append(label);
                    item.Content(entry);
                    c.previews.push_back(image);
                } else {
                    item.Content(winrt::box_value(wide(choice.label)));
                }
                c.choice.Items().Append(item);
            }
            c.drawn.assign(c.previews.size(), false);
            c.choice.SelectionChanged(
                [this, &k](IInspectable const& sender, SelectionChangedEventArgs const&) {
                    if (filling_) {
                        return;
                    }
                    int32_t i = sender.as<ComboBox>().SelectedIndex();
                    if (i >= 0 && static_cast<std::size_t>(i) < k.choices.size()) {
                        set(k, k.choices[static_cast<std::size_t>(i)].value);
                    }
                });
            if (previews) {
                c.choice.DropDownOpened([this, at](IInspectable const&, IInspectable const&) {
                    auto& control = controls_[at];
                    for (std::size_t i = 0; i < control.previews.size(); ++i) {
                        draw_preview(control, i);
                    }
                });
            }
            widget = c.choice;
            break;
        }
        case StyleControl::FontStyle: {
            StackPanel toggles;
            toggles.Orientation(Orientation::Horizontal);
            toggles.Spacing(2);
            // Segoe Fluent Icons' Bold, Italic and Underline.
            const std::pair<const wchar_t*, const char*> names[]
                = { { L"\uE8DD", "Bold" }, { L"\uE8DB", "Italic" }, { L"\uE8DC", "Underline" } };
            for (int bit = 0; bit < 3; ++bit) {
                Primitives::ToggleButton t;
                FontIcon icon;
                icon.Glyph(names[bit].first);
                icon.FontSize(14);
                t.Content(icon);
                t.Padding(ThicknessHelper::FromLengths(8, 4, 8, 4));
                set_tip(t, names[bit].second);
                AutomationProperties::SetName(t, wide(names[bit].second));
                // From the button's state, not a flip of the bit: a state shown by show() must not
                // change the style, even if its event arrives late.
                auto toggled = [this, &k, bit](IInspectable const& sender, RoutedEventArgs const&) {
                    if (filling_) {
                        return;
                    }
                    int bits = dd::host::font_style_bits(
                        dd::host::style_value(style_, k.key).value_or(""));
                    int next = is_checked(sender) ? bits | (1 << bit) : bits & ~(1 << bit);
                    if (next != bits) {
                        set(k, std::to_string(next));
                    }
                };
                t.Checked(toggled);
                t.Unchecked(toggled);
                toggles.Children().Append(t);
                c.toggles.push_back(t);
            }
            widget = toggles;
            break;
        }
        }
        widget.HorizontalAlignment(HorizontalAlignment::Left);
        place(widget, 1);
        ++row;
        controls_.push_back(std::move(c));
    }
    port_row = body_row = false;
    place(caption("Other"), 0);
    other_.PlaceholderText(L"shadow=1;whiteSpace=wrap");
    other_.FontFamily(Media::FontFamily(L"Consolas"));
    other_.MinWidth(0);
    auto typed = [this] { apply(dd::host::with_other_style(style_, target_, text_of(other_))); };
    on_keys(other_, typed, [this] { other_.Text(wide(dd::host::other_style(style_, target_))); });
    on_leaving(other_, typed);
    place(other_, 1);
    ++row;
    clear_.Content(winrt::box_value(L"Clear style"));
    clear_.Margin(ThicknessHelper::FromLengths(0, 6, 0, 0));
    clear_.Click([this](IInspectable const&, RoutedEventArgs const&) { apply(""); });
    place(clear_, 0, 2);

    card_.Children().Append(grid);
    show();
}

void StyleEditor::draw_preview(Control& control, std::size_t i)
{
    if (i >= control.previews.size() || control.drawn[i]) {
        return;
    }
    control.drawn[i] = true;
    auto sample = control.key->sample(control.key->choices[i].value);
    if (!sample) {
        return;
    }
    constexpr float kWidth = 48, kHeight = 14;
    dd::host::LinePreview preview(std::move(*sample));
    // Hollow ends are filled with the list's white.
    const auto& list = preview.list(hex_of(kInk), "#ffffff", kWidth, kHeight);
    if (!list) {
        return;
    }
    namespace canvas = winrt::Microsoft::Graphics::Canvas;
    try {
        // At twice the size in pixels, so the line stays sharp on a high-DPI screen.
        canvas::UI::Xaml::CanvasImageSource source(
            canvas::CanvasDevice::GetSharedDevice(), kWidth, kHeight, 192.0f);
        auto ds = source.CreateDrawingSession(kTransparent);
        paint(ds, *list);
        ds.Close();
        control.previews[i].Source(source);
    } catch (const winrt::hresult_error&) {
        // No device (a lost one, or none in a test run): the entry keeps its name only.
    }
}

void StyleEditor::set(const StyleKey& key, const std::string& value)
{
    apply(dd::host::with_style_setting(style_, key, value));
}

void StyleEditor::apply(std::string style)
{
    if (style == style_) {
        show();
        return;
    }
    style_ = std::move(style);
    show();
    notify();
}

void StyleEditor::show_text(const std::string& text, bool keep_typing)
{
    if (keep_typing && editing() && text == style_) {
        return;
    }
    style_ = text;
    show();
}

void StyleEditor::show()
{
    filling_ = true;
    for (auto& c : controls_) {
        std::string value = dd::host::style_control_value(style_, *c.key).value_or("");
        if (c.color) {
            c.color->show_text(value, false);
        } else if (c.entry) {
            if (!has_focus_within(c.entry)) {
                c.entry.Text(wide(value));
            }
        } else if (c.check) {
            c.check.IsChecked(checked((value.empty() ? c.key->fallback : value) == "1"));
        } else if (c.choice) {
            const auto& choices = c.key->choices;
            auto at = std::find_if(
                choices.begin(), choices.end(), [&](const auto& ch) { return ch.value == value; });
            // A value the list does not have shows as nothing picked; Other does not take it
            // either.
            if (at == choices.end()) {
                c.choice.SelectedIndex(-1);
            } else {
                auto i = static_cast<std::size_t>(at - choices.begin());
                draw_preview(c, i);
                c.choice.SelectedIndex(static_cast<int32_t>(i));
            }
        } else {
            int bits = dd::host::font_style_bits(value);
            for (std::size_t i = 0; i < c.toggles.size(); ++i) {
                c.toggles[i].IsChecked(checked(((bits >> i) & 1) != 0));
            }
        }
    }
    if (!has_focus_within(other_)) {
        other_.Text(wide(dd::host::other_style(style_, target_)));
    }
    clear_.IsEnabled(!style_.empty());
    filling_ = false;
}

bool StyleEditor::set_key(const std::string& key, const std::string& value)
{
    if (key == "other") {
        apply(dd::host::with_other_style(style_, target_, value));
        return true;
    }
    for (const auto& c : controls_) {
        if (c.key->key != key) {
            continue;
        }
        std::string v = value;
        if (c.key->control == StyleControl::Color && !v.empty()) {
            // As the colour button would write it.
            auto n = dd::host::normalized_color(v);
            if (!n) {
                return false;
            }
            v = *n;
        }
        if (v.empty() && c.key->control == StyleControl::Flag) {
            v = c.key->fallback;
        }
        set(*c.key, v);
        return true;
    }
    return false;
}

// ── StyleBlocks ──────────────────────────────────────────────────────────────────────────────

namespace {

    /// What a closed block shows of its keys.
    winrt::hstring summary_of(const std::string& style)
    {
        return style.empty() ? L"no keys yet" : wide(style);
    }

} // namespace

StyleBlocks::StyleBlocks()
{
    set_root(panel_);
    panel_.Spacing(4);
    list_.Spacing(6);
    panel_.Children().Append(list_);
    Button add;
    add.Content(winrt::box_value(L"Add style block"));
    add.HorizontalAlignment(HorizontalAlignment::Left);
    add.Click([this](IInspectable const&, RoutedEventArgs const&) {
        rows_.push_back({ "", "", true });
        open_.push_back(true);
        rebuild();
        blocks_.back().selector->entry().Focus(FocusState::Programmatic);
    });
    panel_.Children().Append(add);
}

void StyleBlocks::set_selectors(const std::vector<std::string>& selectors)
{
    std::vector<dd::host::Choice> choices;
    choices.reserve(selectors.size());
    for (const auto& s : selectors) {
        choices.push_back({ s, s, "" });
    }
    if (choices == selectors_) {
        return;
    }
    selectors_ = std::move(choices);
    for (auto& b : blocks_) {
        b.selector->set_choices(selectors_);
    }
}

void StyleBlocks::show_text(const std::string& text, bool keep_typing)
{
    if (keep_typing && editing()) {
        return;
    }
    // A block being added is not in the text yet: it stays while the rest is what the text says.
    if (dd::host::keeps_unwritten(rows_, text, keep_typing)) {
        text_ = text;
        return;
    }
    auto rows = dd::host::block_rows(text);
    const bool same_shape = blocks_.size() == rows_.size()
        && std::ranges::equal(
            rows, rows_, [](const auto& a, const auto& b) { return a.selector == b.selector; });
    text_ = text;
    rows_ = std::move(rows);
    open_.resize(rows_.size(), false);
    if (same_shape) {
        refresh();
    } else {
        rebuild();
    }
}

void StyleBlocks::refresh()
{
    for (std::size_t i = 0; i < rows_.size(); ++i) {
        auto& b = blocks_[i];
        if (!b.selector->editing()) {
            b.selector->show_text(rows_[i].selector, false);
        }
        b.summary.Text(summary_of(rows_[i].style));
        if (b.editor) {
            b.editor->show_text(rows_[i].style, true);
        }
    }
}

void StyleBlocks::rebuild()
{
    if (rebuilding_) {
        return;
    }
    rebuilding_ = true; // a box removed below may report losing the focus
    list_.Children().Clear();
    // The blocks replaced live until the event being handled is over: it may be one of theirs (a
    // selector picked from its list, a key changed in its editor) that led here.
    if (retired_.empty()) {
        later([this] { retired_.clear(); });
    }
    std::move(blocks_.begin(), blocks_.end(), std::back_inserter(retired_));
    blocks_.clear();
    open_.resize(rows_.size(), false);
    for (std::size_t i = 0; i < rows_.size(); ++i) {
        Grid head;
        ColumnDefinition toggle_column, selector_column, remove_column;
        toggle_column.Width(GridLengthHelper::Auto());
        selector_column.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
        remove_column.Width(GridLengthHelper::Auto());
        head.ColumnDefinitions().Append(toggle_column);
        head.ColumnDefinitions().Append(selector_column);
        head.ColumnDefinitions().Append(remove_column);
        head.ColumnSpacing(2);
        Button toggle;
        style_flat_button(toggle, "Edit this block's keys");
        FontIcon chevron; // Segoe Fluent Icons' ChevronDown and ChevronRight
        chevron.Glyph(open_[i] ? L"\uE70D" : L"\uE76C");
        chevron.FontSize(12);
        toggle.Content(chevron);
        // After this handler: rebuilding replaces the button.
        toggle.Click([this, i](IInspectable const&, RoutedEventArgs const&) {
            later([this, i] {
                if (i >= open_.size()) {
                    return;
                }
                open_[i] = !open_[i];
                rebuild();
            });
        });
        Grid::SetColumn(toggle, 0);
        head.Children().Append(toggle);
        Block block;
        block.selector = std::make_unique<ChoiceEntry>();
        auto& selector = *block.selector;
        selector.set_choices(selectors_);
        selector.show_text(rows_[i].selector, false);
        auto entry = selector.entry();
        entry.PlaceholderText(L"container, tag \"external\", relationship");
        entry.FontFamily(Media::FontFamily(L"Consolas"));
        entry.MinWidth(0);
        selector.changed = [this, i] { selector_typed(i); }; // picked from the list
        // Escape puts the selector back; the handler finds the box through `blocks_`.
        on_keys(
            entry, [this, i] { selector_typed(i); },
            [this, i] {
                if (i < rows_.size() && i < blocks_.size()) {
                    blocks_[i].selector->entry().Text(wide(rows_[i].selector));
                }
            });
        on_leaving(entry, [this, i] { selector_typed(i); });
        Grid::SetColumn(selector.root(), 1);
        head.Children().Append(selector.root());
        auto remove = icon_button(Symbol::Remove, "Remove this style block");
        remove.Click([this, i](IInspectable const&, RoutedEventArgs const&) {
            later([this, i] {
                if (i >= rows_.size()) {
                    return;
                }
                rows_.erase(rows_.begin() + static_cast<std::ptrdiff_t>(i));
                open_.erase(open_.begin() + static_cast<std::ptrdiff_t>(i));
                rebuild();
                commit_rows();
            });
        });
        Grid::SetColumn(remove, 2);
        head.Children().Append(remove);
        list_.Children().Append(head);

        block.summary = TextBlock();
        block.summary.Text(summary_of(rows_[i].style));
        block.summary.FontFamily(Media::FontFamily(L"Consolas"));
        block.summary.FontSize(11);
        block.summary.Opacity(0.6);
        block.summary.TextTrimming(TextTrimming::CharacterEllipsis);
        block.summary.Margin(ThicknessHelper::FromLengths(28, 0, 0, 0));
        block.summary.Visibility(open_[i] ? Visibility::Collapsed : Visibility::Visible);
        list_.Children().Append(block.summary);
        if (open_[i]) {
            block.editor
                = std::make_unique<StyleEditor>(dd::host::selector_target(rows_[i].selector));
            block.editor->show_text(rows_[i].style, false);
            block.editor->root().Margin(ThicknessHelper::FromLengths(12, 0, 0, 0));
            // The editor that changed: the handler is the editor's own, so it dies with it.
            block.editor->changed = [this, i, editor = block.editor.get()] {
                if (rebuilding_ || i >= rows_.size() || i >= blocks_.size()
                    || blocks_[i].editor.get() != editor) {
                    return;
                }
                rows_[i].style = editor->text();
                blocks_[i].summary.Text(summary_of(rows_[i].style));
                commit_rows();
            };
            list_.Children().Append(block.editor->root());
        }
        blocks_.push_back(std::move(block));
    }
    rebuilding_ = false;
}

void StyleBlocks::selector_typed(std::size_t i)
{
    if (rebuilding_ || i >= rows_.size() || i >= blocks_.size()) {
        return;
    }
    std::string typed(dd::trim(blocks_[i].selector->text()));
    if (typed == rows_[i].selector) {
        return;
    }
    bool retarget
        = dd::host::selector_target(typed) != dd::host::selector_target(rows_[i].selector);
    rows_[i].selector = typed;
    // An editor for elements does not fit a relationship block, and the other way round.
    if (retarget && open_[i]) {
        later([this] { rebuild(); });
    }
    commit_rows();
}

void StyleBlocks::commit_rows()
{
    if (rebuilding_) {
        return; // a box removed while the blocks are rebuilt may report losing the focus
    }
    std::string text = dd::host::write_blocks(rows_);
    if (text == text_) {
        return;
    }
    text_ = std::move(text);
    notify();
}

// ── ThemeKeys ────────────────────────────────────────────────────────────────────────────────

ThemeKeys::ThemeKeys()
{
    set_root(panel_);
    panel_.Children().Append(grid_);
    ColumnDefinition labels, fields;
    labels.Width(GridLengthHelper::Auto());
    fields.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    grid_.ColumnDefinitions().Append(labels);
    grid_.ColumnDefinitions().Append(fields);
    grid_.ColumnSpacing(8);
    grid_.RowSpacing(4);
    const auto& keys = dd::theme_keys();
    colors_.reserve(keys.size());
    entries_.reserve(keys.size());
    for (std::size_t i = 0; i < keys.size(); ++i) {
        const std::string& key = keys[i];
        RowDefinition row;
        row.Height(GridLengthHelper::Auto());
        grid_.RowDefinitions().Append(row);
        TextBlock label;
        label.Text(wide(key));
        label.Opacity(0.7);
        label.HorizontalAlignment(HorizontalAlignment::Right);
        label.VerticalAlignment(VerticalAlignment::Center);
        Grid::SetRow(label, static_cast<int32_t>(i));
        grid_.Children().Append(label);
        FrameworkElement widget { nullptr };
        if (dd::host::is_color_key(key)) {
            auto color = std::make_unique<ColorField>();
            color->changed = [this, &key, field = color.get()] { set(key, field->text()); };
            widget = color->root();
            widget.HorizontalAlignment(HorizontalAlignment::Left);
            colors_.push_back(std::move(color));
            entries_.push_back(TextBox { nullptr });
        } else {
            TextBox entry;
            entry.PlaceholderText(L"the base theme's");
            entry.MinWidth(0);
            // The handlers find the box through `entries_`: one holding the box would keep it
            // alive.
            auto typed = [this, &key, i] { set(key, text_of(entries_[i])); };
            on_keys(entry, typed, [this] { show_text(text_, false); }); // Escape puts the keys back
            on_leaving(entry, typed);
            widget = entry;
            colors_.push_back(nullptr);
            entries_.push_back(entry);
        }
        AutomationProperties::SetName(widget, wide(key));
        Grid::SetRow(widget, static_cast<int32_t>(i));
        Grid::SetColumn(widget, 1);
        grid_.Children().Append(widget);
    }
}

void ThemeKeys::show_text(const std::string& text, bool keep_typing)
{
    text_ = text;
    auto rows = dd::host::property_rows(text);
    const auto& keys = dd::theme_keys();
    for (std::size_t i = 0; i < keys.size(); ++i) {
        std::string value;
        for (const auto& [k, v] : rows) {
            if (k == keys[i]) {
                value = v;
            }
        }
        if (colors_[i]) {
            colors_[i]->show_text(value, false);
        } else if (!(keep_typing && has_focus_within(entries_[i]))) {
            entries_[i].Text(wide(value));
        }
    }
}

void ThemeKeys::set(const std::string& key, const std::string& value)
{
    auto rows = dd::host::property_rows(text_);
    std::string v(dd::trim(value));
    auto at = std::find_if(rows.begin(), rows.end(), [&](const auto& r) { return r.first == key; });
    if (v.empty()) {
        if (at == rows.end()) {
            return;
        }
        rows.erase(at);
    } else if (at != rows.end()) {
        at->second = v;
    } else {
        rows.emplace_back(key, v);
    }
    std::string text = dd::host::property_text(rows);
    if (text == text_) {
        return;
    }
    text_ = std::move(text);
    notify();
}

} // namespace dd::winui
