// The model's title and description, and the document's theme and `style` blocks, as fields (see
// dd::host::DocumentFields), in place of the inspector while nothing is selected, as in the macOS
// and gtkmm apps. Committing a field (Enter, leaving it after a change, or a change in one of its
// controls) hands every field to `committed`. The title and description are text boxes, the
// themes and the view's notation text boxes with a list to pick from; the style blocks, a
// declared theme's keys and its style rules are edited visually (field_controls.hpp).

#pragma once

#include "winrt.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "automation.hpp"
#include "field_controls.hpp"
#include "host/field_editors.hpp"
#include "host/styles.hpp"

namespace dd::winui {

/// One field of the panel: its key, label, how it is edited and the member it shows.
struct StyleFieldSpec;

class StylePanel {
public:
    StylePanel();
    StylePanel(const StylePanel&) = delete;
    StylePanel& operator=(const StylePanel&) = delete;

    /// The element to put in the window.
    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement root() const { return panel_; }

    /// Called with the fields as typed when one of them is committed.
    std::function<void(const dd::host::DocumentFields&)> committed;

    /// What the theme lists, the notation list and the selector lists of the style blocks and the
    /// theme's rules offer.
    void set_choices(const dd::host::FieldChoices& choices);
    /// Shows the fields; nothing hides the panel. A field being typed in keeps its text.
    void show_fields(const std::optional<dd::host::DocumentFields>& fields);
    /// For scripted tests: sets the field `key` (title, description, theme, view-theme,
    /// view-notation, styles, extends, theme-keys, theme-rules) to the whole text `value` and
    /// commits it. False when hidden, the key is unknown or its field is hidden (the declared
    /// theme's, with no theme declared).
    bool set_field(const std::string& key, const std::string& value);

private:
    struct Row {
        const StyleFieldSpec* spec;
        /// A TextField, a ChoiceEntry of themes or notations, StyleBlocks or ThemeKeys.
        std::unique_ptr<FieldControl> control;
        /// The caption and the control, hidden with the declared theme's section.
        std::vector<winrt::Microsoft::UI::Xaml::FrameworkElement> widgets;
    };
    /// Shows a row and its caption, or hides them.
    static void show_row(const Row& row, bool shown);
    [[nodiscard]] static bool row_shown(const Row& row);
    void commit();
    /// Puts the theme field whose text box is `box` back to the value shown (Escape).
    void revert(winrt::Microsoft::UI::Xaml::Controls::TextBox const& box);

    winrt::Microsoft::UI::Xaml::Controls::StackPanel panel_
        = group_panel(); // a group to UI Automation
    winrt::Microsoft::UI::Xaml::Controls::TextBlock title_;
    /// "Theme <name>", above the declared theme's fields.
    winrt::Microsoft::UI::Xaml::Controls::TextBlock theme_title_;
    std::vector<Row> rows_;
    std::optional<dd::host::DocumentFields> shown_;
    bool filling_ = false;
};

} // namespace dd::winui
