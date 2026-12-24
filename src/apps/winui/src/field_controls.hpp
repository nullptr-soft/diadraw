// The inspector's controls for fields that are more than a line of text (see dd::host's
// field_editors.hpp for the rules they share with the macOS, gtkmm and web apps). Each shows one
// text field and writes the same text back, so the inspector reads and commits it as text:
//
// - ChoiceEntry: a text box with a button that lists choices (Kind, Shape); typing still works.
// - TagsField: tags as chips with a remove button, and a ChoiceEntry that adds one on Enter or a
//   comma, or picks one of the document's tags (Tags, Classifiers).
// - PropertiesTable: `key=value` lines as a table of two text boxes per row, with + and −.
// - ColorField: a colour button with a button that clears it; `#rrggbb` or empty for the default.
//   The colour button opens the preset swatches (host/swatches.hpp), Custom… and Default.
// - StyleEditor: an inline style as a control per key the renderer knows, and an Other box.
// - StyleBlocks: `selector: style` lines as a selector box per block, with a StyleEditor that
//   opens below it, + and − (the theme and styles panel's Style blocks and Rules).
// - ThemeKeys: a theme's `key=value` lines as a colour button or a text box per theme key.
// - TextField: plain text on one line or on several (the model's title and description), which
//   reports a change on Enter (one line) or as the focus leaves it after a change.
//
// The controls are code only (no XAML), like the rest of the app. A control's XAML elements hold
// handlers that call back into it, so it lives as long as the window that shows it.

#pragma once

#include "winrt.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "automation.hpp"
#include "host/field_editors.hpp"

namespace dd::winui {

/// `#rrggbb` (as dd::host::normalized_color writes it) as a colour.
[[nodiscard]] winrt::Windows::UI::Color color_of(const std::string& hex);

/// Whether the keyboard focus is on `element` or inside it; while a FocusMove lives, whether the
/// element the focus is moving to is.
[[nodiscard]] bool has_focus_within(winrt::Microsoft::UI::Xaml::UIElement const& element);

/// A field commits as the focus leaves it, in LosingFocus: LostFocus comes only after the focus
/// moved, so a click on the canvas would select another item before the typed value is committed.
/// But during LosingFocus the focus is still on the field, and the commit's refresh would leave
/// the field as typed instead of showing the committed value. While a FocusMove lives,
/// has_focus_within answers as if the focus were on `to` already (on this thread).
class FocusMove {
public:
    explicit FocusMove(winrt::Microsoft::UI::Xaml::DependencyObject const& to);
    ~FocusMove();
    FocusMove(const FocusMove&) = delete;
    FocusMove& operator=(const FocusMove&) = delete;

private:
    std::optional<winrt::Microsoft::UI::Xaml::DependencyObject> previous_;
};

/// Calls `f` as the focus leaves `element`, within a FocusMove: how a field commits.
void on_leaving(winrt::Microsoft::UI::Xaml::UIElement const& element, std::function<void()> f);

/// A text box's text with its line breaks as `\n` (a multi-line TextBox writes `\r`).
[[nodiscard]] std::string text_of(winrt::Microsoft::UI::Xaml::Controls::TextBox const& box);

/// What the inspector needs of a control: its text, showing a text, and hearing a change.
class FieldControl {
public:
    virtual ~FieldControl() = default;
    FieldControl(const FieldControl&) = delete;
    FieldControl& operator=(const FieldControl&) = delete;

    /// Called after the person changed the text (not after show_text).
    std::function<void()> changed;
    [[nodiscard]] virtual std::string text() const = 0;
    /// Shows a text; a part being typed in keeps its text when `keep_typing`.
    virtual void show_text(const std::string& text, bool keep_typing) = 0;
    /// The element to put in a panel.
    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement const& root() const { return root_; }
    /// Whether the keyboard focus is inside the control.
    [[nodiscard]] bool editing() const { return has_focus_within(root_); }

protected:
    FieldControl() = default;
    /// The control's outermost element; set once by the constructor of the control. A control of
    /// several elements is rooted in a group_panel(), so UI Automation shows the field's id on it.
    void set_root(winrt::Microsoft::UI::Xaml::FrameworkElement root) { root_ = std::move(root); }
    void notify() const
    {
        if (changed) {
            changed();
        }
    }
    /// Runs `f` once the event being handled is over (as for a button that removes its own row),
    /// unless the control is gone by then.
    void later(std::function<void()> f) const;

private:
    winrt::Microsoft::UI::Xaml::FrameworkElement root_ { nullptr };
    std::shared_ptr<char> alive_ = std::make_shared<char>();
};

/// A text box and a button that lists choices; picking one sets the text box and reports a change.
/// Entries with a group (a library's kinds) are listed in a submenu per group.
class ChoiceEntry : public FieldControl {
public:
    ChoiceEntry();
    void set_choices(const std::vector<dd::host::Choice>& choices);
    [[nodiscard]] std::string text() const override { return text_of(entry_); }
    void show_text(const std::string& text, bool keep_typing) override;
    [[nodiscard]] winrt::Microsoft::UI::Xaml::Controls::TextBox const& entry() const
    {
        return entry_;
    }

private:
    /// Fills the menu, when it opens after the choices changed: most menus are never opened.
    void build_menu();

    std::vector<dd::host::Choice> choices_;
    bool menu_built_ = false;
    winrt::Microsoft::UI::Xaml::Controls::Grid grid_;
    winrt::Microsoft::UI::Xaml::Controls::TextBox entry_;
    winrt::Microsoft::UI::Xaml::Controls::DropDownButton button_;
    winrt::Microsoft::UI::Xaml::Controls::MenuFlyout menu_;
};

/// Plain text: a text box, which with `multiline` takes Enter as a line break and wraps. Escape
/// puts the shown text back.
class TextField : public FieldControl {
public:
    explicit TextField(bool multiline, const std::string& placeholder = { });
    [[nodiscard]] std::string text() const override { return text_of(box_); }
    void show_text(const std::string& text, bool keep_typing) override;
    [[nodiscard]] winrt::Microsoft::UI::Xaml::Controls::TextBox const& box() const { return box_; }

private:
    std::string shown_;
    winrt::Microsoft::UI::Xaml::Controls::TextBox box_;
};

class TagsField : public FieldControl {
public:
    TagsField();
    void set_suggestions(const std::vector<std::string>& tags);
    [[nodiscard]] std::string text() const override { return text_; }
    void show_text(const std::string& text, bool keep_typing) override;

private:
    void add_typed();
    void set(const std::vector<std::string>& tags);
    void rebuild();

    std::string text_;
    winrt::Microsoft::UI::Xaml::Controls::StackPanel panel_
        = group_panel(); // a group to UI Automation
    /// The chips in a row that scrolls sideways when they do not fit.
    winrt::Microsoft::UI::Xaml::Controls::ScrollViewer chips_scroll_;
    winrt::Microsoft::UI::Xaml::Controls::StackPanel chips_;
    /// Where a tag is typed, or picked from the document's tags.
    ChoiceEntry entry_;
};

class PropertiesTable : public FieldControl {
public:
    PropertiesTable();
    [[nodiscard]] std::string text() const override { return text_; }
    void show_text(const std::string& text, bool keep_typing) override;

private:
    struct Row {
        winrt::Microsoft::UI::Xaml::Controls::Grid grid;
        winrt::Microsoft::UI::Xaml::Controls::TextBox key;
        winrt::Microsoft::UI::Xaml::Controls::TextBox value;
    };
    void add_row(const std::string& key, const std::string& value);
    void commit_rows();
    /// Whether the rows show exactly the rows of `text`.
    [[nodiscard]] bool shows(const std::string& text) const;
    /// The rows' text, as committing them would write it.
    [[nodiscard]] std::string rows_text() const;
    /// Replaces the rows with those of `text` (taken by value: it may be `text_`).
    void show_rows(std::string text);

    std::string text_;
    bool rebuilding_ = false;
    winrt::Microsoft::UI::Xaml::Controls::StackPanel panel_
        = group_panel(); // a group to UI Automation
    winrt::Microsoft::UI::Xaml::Controls::StackPanel rows_panel_;
    std::vector<Row> rows_;
};

class ColorField : public FieldControl {
public:
    /// A compact field (in the style editor) has no `#rrggbb` beside its button.
    explicit ColorField(bool compact = false);
    [[nodiscard]] std::string text() const override { return value_; }
    void show_text(const std::string& text, bool keep_typing) override;

private:
    void show();
    /// Sets the value as the person picked it and reports the change.
    void pick(const std::string& value);
    /// Builds the swatches, Custom… and Default, the first time the flyout opens.
    void build_flyout();

    std::string value_;
    bool compact_;
    winrt::Microsoft::UI::Xaml::Controls::StackPanel row_;
    winrt::Microsoft::UI::Xaml::Controls::Button button_; ///< shows the colour; opens the swatches
    winrt::Microsoft::UI::Xaml::Controls::Button clear_;
    winrt::Microsoft::UI::Xaml::Controls::TextBlock hex_;
    winrt::Microsoft::UI::Xaml::Controls::Flyout flyout_;
    /// Built with the flyout: the swatches' rings (to mark the current colour) and the two pages.
    std::vector<std::pair<std::string, winrt::Microsoft::UI::Xaml::Controls::Border>> rings_;
    winrt::Microsoft::UI::Xaml::Controls::Button default_ { nullptr };
    winrt::Microsoft::UI::Xaml::Controls::StackPanel swatches_page_ { nullptr };
    winrt::Microsoft::UI::Xaml::Controls::StackPanel custom_page_ { nullptr };
    winrt::Microsoft::UI::Xaml::Controls::ColorPicker picker_ { nullptr };
};

class StyleEditor : public FieldControl {
public:
    explicit StyleEditor(dd::StyleTarget target);
    [[nodiscard]] std::string text() const override { return style_; }
    void show_text(const std::string& text, bool keep_typing) override;
    /// For scripted tests: sets one key as its control would (`fill`, `lineStyle`, `fontStyle`, …;
    /// `other` for the Other box); an empty value puts the control back to its default. False for a
    /// key without a control.
    bool set_key(const std::string& key, const std::string& value);
    /// Shows or hides the keys only a port has (StyleKey::port_only): a port's editor offers its
    /// side, another element's does not.
    void show_port_keys(bool shown);
    /// Shows or hides the keys only an element drawn with a body has (StyleKey::body_only): a
    /// frame's or a package's editor offers its body's fill, another element's does not.
    void show_body_keys(bool shown);

private:
    struct Control {
        const dd::host::StyleKey* key;
        std::unique_ptr<ColorField> color;
        winrt::Microsoft::UI::Xaml::Controls::TextBox entry { nullptr };
        winrt::Microsoft::UI::Xaml::Controls::CheckBox check { nullptr };
        winrt::Microsoft::UI::Xaml::Controls::ComboBox choice { nullptr };
        /// For a choice whose entries preview a line (ends, dash patterns): one image per entry,
        /// drawn when first shown.
        std::vector<winrt::Microsoft::UI::Xaml::Controls::Image> previews;
        std::vector<bool> drawn;
        std::vector<winrt::Microsoft::UI::Xaml::Controls::Primitives::ToggleButton> toggles;
    };
    void set(const dd::host::StyleKey& key, const std::string& value);
    void apply(std::string style);
    void show();
    /// Draws the preview of entry `i` of a choice, once.
    static void draw_preview(Control& control, std::size_t i);

    dd::StyleTarget target_;
    std::string style_;
    winrt::Microsoft::UI::Xaml::Controls::StackPanel card_
        = group_panel(); // a group to UI Automation
    std::vector<Control> controls_;
    winrt::Microsoft::UI::Xaml::Controls::TextBox other_;
    winrt::Microsoft::UI::Xaml::Controls::Button clear_;
    /// The headings, captions and controls of the port-only keys, hidden by show_port_keys.
    std::vector<winrt::Microsoft::UI::Xaml::FrameworkElement> port_rows_;
    /// The captions and controls of the body-only keys, hidden by show_body_keys.
    std::vector<winrt::Microsoft::UI::Xaml::FrameworkElement> body_rows_;
    bool filling_ = false;
};

/// A document's style blocks or a theme's rules, one `selector: style` line each.
class StyleBlocks : public FieldControl {
public:
    StyleBlocks();
    /// What the selector lists offer (dd::host::FieldChoices::selectors).
    void set_selectors(const std::vector<std::string>& selectors);
    [[nodiscard]] std::string text() const override { return text_; }
    void show_text(const std::string& text, bool keep_typing) override;

private:
    /// The controls of rows_[i]: its selector, the summary of its keys while closed, and its
    /// style editor while open.
    struct Block {
        std::unique_ptr<ChoiceEntry> selector;
        winrt::Microsoft::UI::Xaml::Controls::TextBlock summary { nullptr };
        std::unique_ptr<StyleEditor> editor;
    };
    void rebuild();
    void refresh();
    void commit_rows();
    void selector_typed(std::size_t i);

    std::string text_;
    std::vector<dd::host::BlockRow> rows_;
    /// Per row: whether its style editor is open.
    std::vector<bool> open_;
    std::vector<dd::host::Choice> selectors_;
    bool rebuilding_ = false;
    winrt::Microsoft::UI::Xaml::Controls::StackPanel panel_
        = group_panel(); // a group to UI Automation
    winrt::Microsoft::UI::Xaml::Controls::StackPanel list_;
    std::vector<Block> blocks_;
    /// Blocks a rebuild replaced, kept until the event being handled is over.
    std::vector<Block> retired_;
};

/// A declared theme's own keys (background, fontFamily, …; dd::theme_keys()), `key=value` per line.
class ThemeKeys : public FieldControl {
public:
    ThemeKeys();
    [[nodiscard]] std::string text() const override { return text_; }
    void show_text(const std::string& text, bool keep_typing) override;

private:
    /// Sets `key` to `value` in the text (taking it out when empty) and reports a change.
    void set(const std::string& key, const std::string& value);

    std::string text_;
    winrt::Microsoft::UI::Xaml::Controls::StackPanel panel_
        = group_panel(); // a group to UI Automation
    winrt::Microsoft::UI::Xaml::Controls::Grid grid_;
    /// Per key of dd::theme_keys(), in that order: a colour field, or else a text box.
    std::vector<std::unique_ptr<ColorField>> colors_;
    std::vector<winrt::Microsoft::UI::Xaml::Controls::TextBox> entries_;
};

} // namespace dd::winui
