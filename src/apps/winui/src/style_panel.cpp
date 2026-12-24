#include "style_panel.hpp"

#include "host/automation_ids.hpp"

namespace dd::winui {

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using namespace winrt::Microsoft::UI::Xaml::Input;
using winrt::Windows::Foundation::IInspectable;
using winrt::Windows::System::VirtualKey;
using Fields = dd::host::DocumentFields;

/// How a field is edited.
enum class StyleFieldKind {
    Line, ///< plain text on one line (TextField)
    Lines, ///< plain text on several lines (TextField)
    Theme, ///< text with the themes to pick from
    Notation, ///< text with the notations to pick from
    Blocks, ///< `selector: style` lines (StyleBlocks)
    Keys, ///< a theme's own keys (ThemeKeys)
};

struct StyleFieldSpec {
    const char* key; ///< what the test scripts and the automation ids call the field
    const char* label;
    const char* placeholder;
    std::string Fields::* member;
    StyleFieldKind kind;
    bool declared; ///< in the declared theme's section
};

namespace {

    using K = StyleFieldKind;

    /// The panel's fields, in the order shown, as the gtkmm app's.
    const StyleFieldSpec kSpecs[] = {
        { "title", "Title", "what the model is called", &Fields::title, K::Line, false },
        { "description", "Description", "", &Fields::description, K::Lines, false },
        { "theme", "Theme", "a built-in theme such as dark or ocean, or a new name", &Fields::theme,
            K::Theme, false },
        { "view-theme", "This view's theme", "the document's", &Fields::view_theme, K::Theme,
            false },
        { "view-notation", "This view's notation", "the libraries' own", &Fields::view_notation,
            K::Notation, false },
        { "styles", "Style blocks", "", &Fields::styles, K::Blocks, false },
        { "extends", "Extends", "default", &Fields::extends, K::Theme, true },
        { "theme-keys", "Theme keys", "", &Fields::theme_keys, K::Keys, true },
        { "theme-rules", "Rules", "", &Fields::theme_rules, K::Blocks, true },
    };

} // namespace

StylePanel::StylePanel()
{
    panel_.Padding(ThicknessHelper::FromLengths(10, 8, 10, 8));
    panel_.Spacing(2);
    title_.Text(L"Document");
    title_.FontWeight(winrt::Microsoft::UI::Text::FontWeights::SemiBold());
    title_.Margin(ThicknessHelper::FromLengths(0, 0, 0, 6));
    panel_.Children().Append(title_);
    theme_title_.FontWeight(winrt::Microsoft::UI::Text::FontWeights::SemiBold());
    theme_title_.Margin(ThicknessHelper::FromLengths(0, 8, 0, 6));
    bool titled = false; // whether the declared theme's section has begun
    for (const auto& spec : kSpecs) {
        if (spec.declared
            && !titled) { // theme_title_.Parent() stays null until the window shows it
            panel_.Children().Append(theme_title_);
            titled = true;
        }
        Row row { &spec };
        TextBlock caption;
        caption.Text(wide(spec.label));
        caption.FontSize(12);
        caption.Opacity(0.7);
        caption.TextWrapping(TextWrapping::Wrap);
        panel_.Children().Append(caption);
        row.widgets.push_back(caption);
        const std::string id = dd::host::automation_id::style(spec.key);
        switch (spec.kind) {
        case K::Line:
        case K::Lines: {
            auto text = std::make_unique<TextField>(spec.kind == K::Lines, spec.placeholder);
            set_automation_id(text->box(), id);
            row.control = std::move(text);
            break;
        }
        case K::Theme:
        case K::Notation: {
            auto choice = std::make_unique<ChoiceEntry>();
            auto box = choice->entry();
            box.PlaceholderText(wide(spec.placeholder));
            box.PreviewKeyDown([this](IInspectable const& sender, KeyRoutedEventArgs const& e) {
                if (e.Key() == VirtualKey::Escape) {
                    revert(sender.as<TextBox>()); // Escape puts the field back
                    e.Handled(true);
                } else if (e.Key() == VirtualKey::Enter) {
                    commit();
                    e.Handled(true);
                }
            });
            on_leaving(box, [this] { commit(); });
            set_automation_id(box, id); // the box typed into
            row.control = std::move(choice);
            break;
        }
        case K::Blocks:
            row.control = std::make_unique<StyleBlocks>();
            set_group_automation_id(row.control->root(), id, spec.label);
            break;
        case K::Keys:
            row.control = std::make_unique<ThemeKeys>();
            set_group_automation_id(row.control->root(), id, spec.label);
            break;
        }
        row.control->changed = [this] { commit(); }; // picked from a list, or changed in a control
        auto widget = row.control->root();
        widget.Margin(ThicknessHelper::FromLengths(0, 0, 0, 8));
        panel_.Children().Append(widget);
        row.widgets.push_back(widget);
        rows_.push_back(std::move(row));
    }
    set_group_automation_id(panel_, dd::host::automation_id::kStyles, "Document");
    panel_.Visibility(Visibility::Collapsed);
}

void StylePanel::show_row(const Row& row, bool shown)
{
    for (const auto& w : row.widgets) {
        w.Visibility(shown ? Visibility::Visible : Visibility::Collapsed);
    }
}

bool StylePanel::row_shown(const Row& row)
{
    return row.widgets.back().Visibility() == Visibility::Visible;
}

void StylePanel::set_choices(const dd::host::FieldChoices& choices)
{
    const std::vector<std::string> selectors = choices.selectors();
    for (auto& row : rows_) {
        if (auto* names = dynamic_cast<ChoiceEntry*>(row.control.get())) {
            names->set_choices(row.spec->kind == K::Notation ? choices.notations : choices.themes);
        } else if (auto* blocks = dynamic_cast<StyleBlocks*>(row.control.get())) {
            blocks->set_selectors(selectors);
        }
    }
}

void StylePanel::show_fields(const std::optional<Fields>& fields)
{
    const bool same_theme = fields && shown_ && fields->declared == shown_->declared;
    shown_ = fields;
    panel_.Visibility(fields ? Visibility::Visible : Visibility::Collapsed);
    if (!fields) {
        return;
    }
    filling_ = true;
    const bool declared = !fields->declared.empty();
    theme_title_.Text(wide("Theme " + fields->declared));
    theme_title_.Visibility(declared ? Visibility::Visible : Visibility::Collapsed);
    for (auto& row : rows_) {
        if (row.spec->declared) {
            show_row(row, declared);
        }
        // What is being typed stays, unless it belongs to another theme.
        const bool keep = !row.spec->declared || same_theme;
        row.control->show_text((*fields).*(row.spec->member), keep);
    }
    filling_ = false;
}

void StylePanel::commit()
{
    if (filling_ || !shown_ || !committed) {
        return;
    }
    Fields typed = *shown_;
    for (const auto& row : rows_) {
        typed.*(row.spec->member) = row.control->text();
    }
    if (!(typed == *shown_)) {
        committed(typed);
    }
}

void StylePanel::revert(TextBox const& box)
{
    if (!shown_) {
        return;
    }
    for (auto& row : rows_) {
        auto* choice = dynamic_cast<ChoiceEntry*>(row.control.get());
        if (choice && choice->entry() == box) {
            choice->show_text((*shown_).*(row.spec->member), false);
        }
    }
}

bool StylePanel::set_field(const std::string& key, const std::string& value)
{
    if (!shown_) {
        return false;
    }
    for (auto& row : rows_) {
        if (row.spec->key != key) {
            continue;
        }
        if (!row_shown(row)) {
            return false;
        }
        row.control->show_text(value, false);
        commit();
        return true;
    }
    return false;
}

} // namespace dd::winui
