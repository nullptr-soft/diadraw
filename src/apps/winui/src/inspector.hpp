// The selected element's or relationship's properties as fields, beside the canvas, as in the
// macOS and gtkmm apps. Committing a field (Enter, leaving it after a change, or a change in one of
// its controls) hands every field to `committed` (elements) or `committed_relationship`, which
// turn them into a text change through dd::host::Document::update.
//
// Kind and Shape are text boxes with a list to pick from, Tags and Classifiers are chips, Style is
// the visual style editor, Properties a key/value table (field_controls.hpp); each writes the
// field's text. While a field is typed in, `check` (or `check_relationship`) says which fields the
// edit would refuse; those get a red outline and the reason as their tooltip.
//
// Adding a field: give dd::host::ElementFields or RelationshipFields the member (host/document.hpp)
// and add a row to the panel's table in inspector.cpp, with the key the test scripts and
// dd::editor::FieldProblem use, its label, and how it is edited (`Kind`). A field edited in a way
// no `Kind` covers gets a FieldControl of its own (field_controls.hpp) and a `Kind` for it.

#pragma once

#include "winrt.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "automation.hpp"
#include "field_controls.hpp"
#include "host/document.hpp"
#include "host/field_editors.hpp"

namespace dd::winui {

class Inspector {
public:
    Inspector();
    Inspector(const Inspector&) = delete;
    Inspector& operator=(const Inspector&) = delete;

    /// The element to put in the window: the title and the panel of the item shown.
    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement root() const { return panel_; }
    /// Whether an element's or a relationship's fields are shown.
    [[nodiscard]] bool visible() const { return element_.shown || relationship_.shown; }

    /// Called with the fields as typed when one of them is committed.
    std::function<void(const dd::host::ElementFields&)> committed;
    std::function<void(const dd::host::RelationshipFields&)> committed_relationship;
    /// The fields the edit as typed would refuse, and why (dd::host::Document::problems).
    std::function<std::vector<dd::editor::FieldProblem>(const dd::host::ElementFields&)> check;
    std::function<std::vector<dd::editor::FieldProblem>(const dd::host::RelationshipFields&)>
        check_relationship;

    /// Called with a predefined style's tag when its swatch is clicked (Document::set_style_tag).
    std::function<void(const std::string&)> style_tag_clicked;
    /// Shows the predefined styles of the view's theme above the fields, one swatch each in the
    /// fill and line colour its look gives an element, ringed when the item has it; none hides
    /// the row. Call before show_fields.
    void show_swatches(const std::vector<dd::editor::StyleSwatch>& swatches);
    /// For scripted tests: clicks the swatch of `tag`. False when it is not shown.
    bool click_swatch(const std::string& tag);
    /// Shows an element's fields; nothing hides the inspector. A field being typed in keeps its
    /// text when the same element is shown again.
    void show_fields(const std::optional<dd::host::ElementFields>& fields);
    /// The same for a relationship.
    void show_fields(const std::optional<dd::host::RelationshipFields>& fields);
    /// What Kind, Shape, Classifiers, Tags and the ends' Multiplicity offer (Document::choices).
    void set_choices(const dd::host::FieldChoices& choices);
    /// For scripted tests: types `value` into the field `key` of the panel shown (an element's id,
    /// kind, name, classifiers, shape, tags, description, compartments, on, in, facts, style,
    /// props, shared-styles; a relationship's label, an end's role, multiplicity, navigable,
    /// aggregation, owned and qualifiers (`source-role`, `target-owned`, …), in, classifiers, kind,
    /// name, tags, style, props, facts) and commits it; `style.<key>` sets one key in the style
    /// editor as its control would. False when hidden or the key is unknown.
    bool set_field(const std::string& key, const std::string& value);
    /// For scripted tests (`enter`): types `value` into the text field `key` as set_field does,
    /// without committing it. False when hidden, the key is unknown or the field is not text.
    bool type_field(const std::string& key, const std::string& value);
    /// The fields outlined as invalid, with why, in the order shown.
    [[nodiscard]] const std::vector<dd::editor::FieldProblem>& invalid_fields() const
    {
        return invalid_;
    }

private:
    /// How a field is edited.
    enum class Kind {
        Text, ///< one line
        Multiline, ///< several lines
        Choice, ///< one of a fixed list (the spec's `choices`)
        Kinds, ///< text with the element kinds to pick from
        Shapes, ///< text with the shapes to pick from
        RelationshipKinds, ///< text with the relationship kinds to pick from
        Multiplicities, ///< text with the multiplicities the shown line's kind offers to pick from
        Tags, ///< chips, with the document's tags to pick from
        Classifiers, ///< chips, with the document's classifiers to pick from
        Properties, ///< a key/value table
        Style, ///< the style editor for elements
        RelationshipStyle, ///< the style editor for relationships
    };
    struct Spec;
    /// One field: a text box, a fixed choice, or a control (a ChoiceEntry's text box is `box`).
    struct Field {
        std::string key;
        Kind kind = Kind::Text;
        /// Around the field's widget: shows the red outline and the tooltip of a refused value.
        winrt::Microsoft::UI::Xaml::Controls::Border outline { nullptr };
        winrt::Microsoft::UI::Xaml::Controls::TextBox box { nullptr };
        winrt::Microsoft::UI::Xaml::Controls::ComboBox choice { nullptr };
        std::vector<std::string> choices;
        std::unique_ptr<FieldControl> control;
        /// Under the Facts field: what the item's kind declares (`facts_hint`), hidden when
        /// nothing.
        winrt::Microsoft::UI::Xaml::Controls::TextBlock hint { nullptr };
        /// Under the Facts field: a pop-up for each fact that names an element (fact_pickers).
        winrt::Microsoft::UI::Xaml::Controls::StackPanel pickers { nullptr };
    };
    /// One of those pop-ups: the fact it sets and the element ids its entries stand for.
    struct FactPopUp {
        std::string fact;
        std::vector<std::string> values;
        winrt::Microsoft::UI::Xaml::Controls::ComboBox choice { nullptr };
    };
    /// The fields of one kind of item, in a panel of their own.
    template <class Fields> struct Panel {
        winrt::Microsoft::UI::Xaml::Controls::StackPanel box;
        std::vector<std::pair<Field, std::string Fields::*>> fields;
        std::optional<Fields> shown;
    };

    template <class Fields>
    void build(
        Panel<Fields>& panel, const std::vector<std::pair<Spec, std::string Fields::*>>& specs);
    template <class Fields>
    void show(Panel<Fields>& panel, const std::optional<Fields>& fields, const std::string& title);
    template <class Fields>
    void commit(Panel<Fields>& panel, const std::function<void(const Fields&)>& to);
    template <class Fields>
    bool set(Panel<Fields>& panel, const std::string& key, const std::string& value);
    template <class Fields>
    void check_panel(Panel<Fields>& panel,
        const std::function<std::vector<dd::editor::FieldProblem>(const Fields&)>& with);
    /// Outlines the fields of the shown panel the edit as typed would refuse.
    void check_shown();
    void commit_shown();
    /// Puts the field whose text box is `box` back to the value shown (Escape).
    void revert(winrt::Microsoft::UI::Xaml::Controls::TextBox const& box);
    void show_panel();

    [[nodiscard]] static std::string field_text(const Field& field);
    void set_text(Field& field, const std::string& text);
    /// Shows the pickers a pick left for later (pending_pickers_), if any.
    void show_pending_pickers();
    /// Shows the pickers of the element shown under its Facts field, set to what `facts` says.
    void show_fact_pickers(Field& facts_field, const std::vector<dd::host::FactPicker>& pickers,
        const std::string& facts);
    /// Sets the fact of fact_pop_ups_[index] in the Facts field to its entry `at` and commits.
    void pick_fact(std::size_t index, int32_t at);

    winrt::Microsoft::UI::Xaml::Controls::StackPanel panel_
        = group_panel(); // a group to UI Automation
    winrt::Microsoft::UI::Xaml::Controls::TextBlock title_;
    /// The predefined styles' swatches, in rows, and what they show.
    winrt::Microsoft::UI::Xaml::Controls::StackPanel swatch_rows_;
    std::vector<dd::editor::StyleSwatch> swatches_;
    Panel<dd::host::ElementFields> element_;
    Panel<dd::host::RelationshipFields> relationship_;
    bool filling_ = false;
    std::vector<dd::editor::FieldProblem> invalid_;
    /// Only the multiplicities of the last choices given (set_choices), which show_fields offers
    /// for the line it shows.
    dd::host::FieldChoices choices_;
    /// The pickers under the element's Facts field, as last built.
    std::vector<dd::host::FactPicker> pickers_shown_;
    std::vector<FactPopUp> fact_pop_ups_;
    /// While a pick commits: the pop-up that picked is still handling its change, so pop-ups whose
    /// entries changed are rebuilt once it returns, from the last pickers asked for
    /// (pending_pickers_).
    bool picking_ = false;
    std::optional<std::pair<std::vector<dd::host::FactPicker>, std::string>> pending_pickers_;
    /// Expires with the inspector, so a swatch click or a fact-picker rebuild queued for later
    /// does nothing once the inspector is gone.
    std::shared_ptr<char> alive_ = std::make_shared<char>();
};

} // namespace dd::winui
