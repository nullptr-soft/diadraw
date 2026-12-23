#include "inspector.hpp"

#include "automation.hpp"
#include "host/automation_ids.hpp"

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace dd::winui {

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using namespace winrt::Microsoft::UI::Xaml::Input;
using dd::host::ElementFields;
using dd::host::RelationshipFields;
using winrt::Windows::Foundation::IInspectable;
using winrt::Windows::System::VirtualKey;
using Color = winrt::Windows::UI::Color;

struct Inspector::Spec {
    const char* key;
    const char* label;
    const char* placeholder = "";
    Kind kind = Kind::Text;
    /// For Kind::Choice: the values, and what the list shows for each.
    std::vector<std::string> choices = { };
    std::vector<std::string> labels = { };
};

namespace {

    constexpr Color kInvalid { 255, 229, 52, 29 }; ///< the status line's error colour
    constexpr Color kNone { 0, 255, 255, 255 };

} // namespace

void Inspector::show_swatches(const std::vector<dd::editor::StyleSwatch>& swatches)
{
    if (swatches == swatches_) {
        return;
    }
    swatches_ = swatches;
    swatch_rows_.Children().Clear();
    constexpr std::size_t kPerRow = 5;
    StackPanel row { nullptr };
    for (std::size_t i = 0; i < swatches_.size(); ++i) {
        const auto& swatch = swatches_[i];
        if (i % kPerRow == 0) {
            row = StackPanel();
            row.Orientation(Orientation::Horizontal);
            row.Spacing(4);
            swatch_rows_.Children().Append(row);
        }
        // The swatch: its fill, framed in its line colour.
        Border picture;
        picture.Width(30);
        picture.Height(18);
        picture.CornerRadius(CornerRadiusHelper::FromUniformRadius(3));
        picture.BorderThickness(ThicknessHelper::FromUniformLength(1.5));
        picture.Background(
            Media::SolidColorBrush(swatch.fill.empty() ? kNone : color_of(swatch.fill)));
        picture.BorderBrush(
            Media::SolidColorBrush(swatch.stroke.empty() ? kNone : color_of(swatch.stroke)));
        Button button;
        button.Content(picture);
        button.Padding(ThicknessHelper::FromUniformLength(2));
        button.MinWidth(0);
        button.MinHeight(0);
        // Ringed when the item has it.
        button.BorderThickness(ThicknessHelper::FromUniformLength(swatch.on ? 2 : 0));
        button.BorderBrush(Media::SolidColorBrush(Color { 255, 31, 31, 31 }));
        const std::string tip
            = swatch.on ? "Remove tag \"" + swatch.tag + "\"" : "Tag \"" + swatch.tag + "\"";
        ToolTipService::SetToolTip(button, winrt::box_value(winrt::to_hstring(tip)));
        winrt::Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(
            button, winrt::to_hstring(swatch.tag));
        set_automation_id(button, dd::host::automation_id::look(swatch.tag));
        // Once the click has returned: the change shows the swatches again, which removes this
        // button.
        button.Click([this, tag = swatch.tag](IInspectable const&, RoutedEventArgs const&) {
            auto queue = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
            if (!queue) {
                return;
            }
            std::weak_ptr<char> alive = alive_;
            queue.TryEnqueue([this, alive, tag] {
                if (!alive.expired() && style_tag_clicked) {
                    style_tag_clicked(tag);
                }
            });
        });
        row.Children().Append(button);
    }
    swatch_rows_.Visibility(swatches_.empty() ? Visibility::Collapsed : Visibility::Visible);
}

bool Inspector::click_swatch(const std::string& tag)
{
    if (!visible()
        || std::ranges::find(swatches_, tag, &dd::editor::StyleSwatch::tag) == swatches_.end()) {
        return false;
    }
    if (style_tag_clicked) {
        style_tag_clicked(tag);
    }
    return true;
}

Inspector::Inspector()
{
    panel_.Padding(ThicknessHelper::FromLengths(10, 8, 10, 8));
    panel_.Spacing(2);
    title_.FontFamily(Media::FontFamily(L"Consolas"));
    title_.Opacity(0.7);
    title_.TextTrimming(TextTrimming::CharacterEllipsis);
    title_.Margin(ThicknessHelper::FromLengths(0, 0, 0, 6));
    panel_.Children().Append(title_);
    swatch_rows_.Spacing(4);
    swatch_rows_.Margin(ThicknessHelper::FromLengths(0, 0, 0, 8));
    swatch_rows_.Visibility(Visibility::Collapsed);
    panel_.Children().Append(swatch_rows_);
    using K = Kind;
    build<ElementFields>(element_,
        {
            { { "id", "Id" }, &ElementFields::local_id },
            { { "kind", "Kind", "container", K::Kinds }, &ElementFields::kind },
            { { "name", "Name" }, &ElementFields::name },
            { { "classifiers", "Classifiers", "", K::Classifiers }, &ElementFields::classifiers },
            { { "shape", "Shape", "from the kind", K::Shapes }, &ElementFields::shape },
            { { "tags", "Tags", "", K::Tags }, &ElementFields::tags },
            { { "description", "Description", "", K::Multiline }, &ElementFields::description },
            { { "compartments", "Compartments (one line each, its word first)", "", K::Multiline },
                &ElementFields::compartments },
            { { "on", "Attached to", "none (an element id or a line name)" }, &ElementFields::on },
            { { "in", "In groups", "none (element ids, comma-separated)" }, &ElementFields::in },
            { { "facts", "Facts (one per line: name value)", "", K::Multiline },
                &ElementFields::facts },
            { { "style", "Style", "", K::Style }, &ElementFields::style },
            { { "props", "Properties", "", K::Properties }, &ElementFields::props },
            { { "shared-styles", "Shared styles (selector: key=value;… per line)", "",
                  K::Multiline },
                &ElementFields::shared_styles },
        });
    // An end's list of one of host/field_editors.hpp's choices (Navigable, Aggregation, Owned).
    auto end_choice
        = [](const char* key, const char* label, const std::vector<dd::host::Choice>& choices,
              std::string RelationshipFields::* member) {
              return std::pair<Spec, std::string RelationshipFields::*> {
                  { key, label, "", Kind::Choice, dd::host::choice_values(choices),
                      dd::host::choice_labels(choices) },
                  member
              };
          };
    build<RelationshipFields>(relationship_,
        {
            { { "label", "Label" }, &RelationshipFields::label },
            { { "source-role", "Source role", "none" }, &RelationshipFields::source_role },
            { { "source-multiplicity", "Source multiplicity", "none", K::Multiplicities },
                &RelationshipFields::source_multiplicity },
            end_choice("source-navigable", "Source navigable", dd::host::navigable_choices(),
                &RelationshipFields::source_navigable),
            end_choice("source-aggregation", "Source aggregation", dd::host::aggregation_choices(),
                &RelationshipFields::source_aggregation),
            end_choice("source-owned", "Source owned", dd::host::owned_choices(),
                &RelationshipFields::source_owned),
            { { "source-qualifiers", "Source qualifiers (one per line)", "", K::Multiline },
                &RelationshipFields::source_qualifiers },
            { { "target-role", "Target role", "none" }, &RelationshipFields::target_role },
            { { "target-multiplicity", "Target multiplicity", "none", K::Multiplicities },
                &RelationshipFields::target_multiplicity },
            end_choice("target-navigable", "Target navigable", dd::host::navigable_choices(),
                &RelationshipFields::target_navigable),
            end_choice("target-aggregation", "Target aggregation", dd::host::aggregation_choices(),
                &RelationshipFields::target_aggregation),
            end_choice("target-owned", "Target owned", dd::host::owned_choices(),
                &RelationshipFields::target_owned),
            { { "target-qualifiers", "Target qualifiers (one per line)", "", K::Multiline },
                &RelationshipFields::target_qualifiers },
            { { "in", "In groups", "none (element ids, comma-separated)" },
                &RelationshipFields::in },
            { { "classifiers", "Classifiers", "", K::Classifiers },
                &RelationshipFields::classifiers },
            { { "kind", "Kind", "none", K::RelationshipKinds }, &RelationshipFields::kind },
            { { "name", "Name (optional id)", "derived from the ends" },
                &RelationshipFields::name },
            { { "tags", "Tags", "", K::Tags }, &RelationshipFields::tags },
            { { "style", "Style", "", K::RelationshipStyle }, &RelationshipFields::style },
            { { "props", "Properties", "", K::Properties }, &RelationshipFields::props },
            { { "facts", "Facts (one per line: name value)", "", K::Multiline },
                &RelationshipFields::facts },
        });
    panel_.Visibility(Visibility::Collapsed);
}

template <class Fields>
void Inspector::build(
    Panel<Fields>& panel, const std::vector<std::pair<Spec, std::string Fields::*>>& specs)
{
    panel.box.Spacing(2);
    panel_.Children().Append(panel.box);
    for (const auto& [spec, member] : specs) {
        TextBlock label;
        label.Text(wide(spec.label));
        label.FontSize(12);
        label.Opacity(0.7);
        panel.box.Children().Append(label);
        Field field { spec.key, spec.kind };
        FrameworkElement widget { nullptr };
        switch (spec.kind) {
        case Kind::Kinds:
        case Kind::Shapes:
        case Kind::RelationshipKinds:
        case Kind::Multiplicities: {
            auto entry = std::make_unique<ChoiceEntry>();
            field.box = entry->entry();
            entry->changed = [this] { commit_shown(); }; // picked from the list
            field.control = std::move(entry);
            break;
        }
        case Kind::Tags:
        case Kind::Classifiers:
            field.control = std::make_unique<TagsField>();
            break;
        case Kind::Properties:
            field.control = std::make_unique<PropertiesTable>();
            break;
        case Kind::Style:
        case Kind::RelationshipStyle:
            field.control = std::make_unique<StyleEditor>(spec.kind == Kind::Style
                    ? dd::StyleTarget::Elements
                    : dd::StyleTarget::Relationships);
            break;
        case Kind::Choice: {
            field.choices = spec.choices;
            field.choice = ComboBox();
            for (const auto& shown : spec.labels.empty() ? spec.choices : spec.labels) {
                field.choice.Items().Append(winrt::box_value(wide(shown)));
            }
            field.choice.HorizontalAlignment(HorizontalAlignment::Stretch);
            // Picking a value applies it at once.
            field.choice.SelectionChanged(
                [this](IInspectable const&, SelectionChangedEventArgs const&) {
                    if (!filling_) {
                        commit_shown();
                    }
                });
            widget = field.choice;
            break;
        }
        case Kind::Multiline:
        case Kind::Text: {
            field.box = TextBox();
            if (spec.kind == Kind::Multiline) {
                field.box.AcceptsReturn(true);
                field.box.TextWrapping(TextWrapping::Wrap);
                field.box.MinHeight(54);
            }
            widget = field.box;
            break;
        }
        }
        if (field.control) {
            if (spec.kind != Kind::Kinds && spec.kind != Kind::Shapes
                && spec.kind != Kind::RelationshipKinds && spec.kind != Kind::Multiplicities) {
                field.control->changed = [this] { commit_shown(); };
            }
            widget = field.control->root();
        }
        if (field.box) {
            field.box.PlaceholderText(wide(spec.placeholder));
            // WinUI raises TextChanged after the change, also after show() set the text: checking
            // again then finds what show() checked.
            field.box.TextChanged(
                [this](IInspectable const&, TextChangedEventArgs const&) { check_shown(); });
            bool multiline = spec.kind == Kind::Multiline;
            field.box.PreviewKeyDown(
                [this, multiline](IInspectable const& sender, KeyRoutedEventArgs const& e) {
                    if (e.Key() == VirtualKey::Escape) {
                        revert(sender.as<TextBox>()); // Escape puts the field back
                        e.Handled(true);
                    } else if (e.Key() == VirtualKey::Enter && !multiline) {
                        commit_shown();
                        e.Handled(true);
                    }
                });
            on_leaving(field.box, [this] { commit_shown(); });
        }
        field.outline = Border();
        field.outline.BorderThickness(ThicknessHelper::FromUniformLength(2));
        field.outline.CornerRadius(CornerRadiusHelper::FromUniformRadius(4));
        field.outline.BorderBrush(Media::SolidColorBrush(kNone));
        field.outline.Margin(ThicknessHelper::FromLengths(0, 0, 0, 6));
        field.outline.Child(widget);
        // The id the end-to-end tests find the field by (host/automation_ids.hpp): the box typed
        // into where there is one, else the pop-up, else the group of the field's own controls.
        std::string id = std::is_same_v<Fields, ElementFields>
            ? dd::host::automation_id::element(spec.key)
            : dd::host::automation_id::relationship(spec.key);
        if (field.box) {
            set_automation_id(field.box, id);
        } else if (field.control) { // several controls in a panel: a group, named as the field
            set_group_automation_id(widget, id, spec.label);
        } else {
            set_automation_id(widget, id);
        }
        panel.box.Children().Append(field.outline);
        if (std::string_view(spec.key) == "facts") {
            // Under Facts: what the item's kind declares (`facts_hint`), hidden when nothing.
            field.hint = TextBlock();
            field.hint.FontSize(12);
            field.hint.Opacity(0.7);
            field.hint.TextWrapping(TextWrapping::Wrap);
            field.hint.Margin(ThicknessHelper::FromLengths(0, -4, 0, 6));
            field.hint.Visibility(Visibility::Collapsed);
            panel.box.Children().Append(field.hint);
            if constexpr (std::is_same_v<Fields, ElementFields>) {
                field.pickers = StackPanel();
                field.pickers.Spacing(4);
                field.pickers.Margin(ThicknessHelper::FromLengths(0, 0, 0, 6));
                field.pickers.Visibility(Visibility::Collapsed);
                panel.box.Children().Append(field.pickers);
            }
        }
        panel.fields.emplace_back(std::move(field), member);
    }
    panel.box.Visibility(Visibility::Collapsed);
}

std::string Inspector::field_text(const Field& field)
{
    if (field.control) {
        return field.control->text();
    }
    if (field.box) {
        return text_of(field.box);
    }
    auto at = field.choice.SelectedIndex();
    return at >= 0 && static_cast<std::size_t>(at) < field.choices.size()
        ? field.choices[static_cast<std::size_t>(at)]
        : "";
}

void Inspector::set_text(Field& field, const std::string& text)
{
    if (field.control) {
        field.control->show_text(text, false);
    } else if (field.box) {
        field.box.Text(wide(text));
    } else {
        auto it = std::find(field.choices.begin(), field.choices.end(), text);
        field.choice.SelectedIndex(
            it == field.choices.end() ? -1 : static_cast<int32_t>(it - field.choices.begin()));
    }
}

template <class Fields>
void Inspector::show(
    Panel<Fields>& panel, const std::optional<Fields>& fields, const std::string& title)
{
    bool same = fields && panel.shown && fields->id == panel.shown->id;
    panel.shown = fields;
    panel.box.Visibility(fields ? Visibility::Visible : Visibility::Collapsed);
    if (!fields) {
        // A hidden panel keeps no outlines; the panel shown next checks its own.
        invalid_.clear();
        check_panel<Fields>(panel, { });
        return;
    }
    filling_ = true;
    title_.Text(wide(title));
    for (auto& [field, member] : panel.fields) {
        if (field.hint) {
            field.hint.Text(wide(fields->facts_hint));
            field.hint.Visibility(
                fields->facts_hint.empty() ? Visibility::Collapsed : Visibility::Visible);
        }
        if constexpr (std::is_same_v<Fields, ElementFields>) {
            if (field.pickers) {
                show_fact_pickers(field, fields->fact_pickers, fields->facts);
            }
        }
        if (same && has_focus_within(field.outline)) {
            // A control keeps what is being typed, and shows the rest.
            if (field.control && !field.box) {
                field.control->show_text((*fields).*member, true);
            }
            continue;
        }
        set_text(field, (*fields).*member);
    }
    filling_ = false;
    check_shown();
}

void Inspector::set_choices(const dd::host::FieldChoices& choices)
{
    choices_.end_multiplicities = choices.end_multiplicities; // all show_fields needs
    auto fill = [&](auto& panel) {
        for (auto& [field, member] : panel.fields) {
            switch (field.kind) {
            case Kind::Tags:
                static_cast<TagsField&>(*field.control).set_suggestions(choices.tags);
                break;
            case Kind::Classifiers:
                static_cast<TagsField&>(*field.control).set_suggestions(choices.classifiers);
                break;
            case Kind::Kinds:
                static_cast<ChoiceEntry&>(*field.control).set_choices(choices.kinds);
                break;
            case Kind::Shapes:
                static_cast<ChoiceEntry&>(*field.control).set_choices(choices.shapes);
                break;
            case Kind::RelationshipKinds:
                static_cast<ChoiceEntry&>(*field.control).set_choices(choices.relationship_kinds);
                break;
            default:
                break;
            }
        }
    };
    fill(element_);
    fill(relationship_);
}

void Inspector::show_panel()
{
    panel_.Visibility(visible() ? Visibility::Visible : Visibility::Collapsed);
}

void Inspector::show_fields(const std::optional<ElementFields>& fields)
{
    // One panel at a time: showing an element or nothing hides a relationship, and the other way
    // round.
    show<RelationshipFields>(relationship_, std::nullopt, "");
    show(element_, fields, fields ? fields->id : "");
    // A port's style editor offers its side, and a frame's or a UML
    // container's its body's fill; another
    // element's does not.
    if (fields) {
        for (auto& [field, member] : element_.fields) {
            if (field.kind == Kind::Style) {
                auto& editor = static_cast<StyleEditor&>(*field.control);
                editor.show_port_keys(fields->port);
                editor.show_body_keys(fields->body);
            }
        }
    }
    show_panel();
}

void Inspector::show_fields(const std::optional<RelationshipFields>& fields)
{
    show<ElementFields>(element_, std::nullopt, "");
    std::string title;
    if (fields) {
        title = fields->source + " " + dd::host::written_arrow(*fields) + " " + fields->target;
        if (!fields->name.empty()) {
            title = fields->name + " = " + title;
        }
    }
    show(relationship_, fields, title);
    for (auto& [field, member] : relationship_.fields) {
        // Without a name, the field shows the id derived from the ends, greyed.
        if (field.key == "name" && fields) {
            field.box.PlaceholderText(wide(fields->name.empty() ? fields->id : ""));
        }
        // An end offers the multiplicities its line's kind draws (er:relates' crow's feet).
        if (field.kind == Kind::Multiplicities && fields) {
            static_cast<ChoiceEntry&>(*field.control)
                .set_choices(dd::host::multiplicity_choices(choices_, fields->kind));
        }
    }
    show_panel();
}

template <class Fields>
void Inspector::commit(Panel<Fields>& panel, const std::function<void(const Fields&)>& to)
{
    if (filling_ || !panel.shown || !to) {
        return;
    }
    Fields typed = *panel.shown;
    bool changed = false;
    for (const auto& [field, member] : panel.fields) {
        typed.*member = field_text(field);
        changed = changed || typed.*member != (*panel.shown).*member;
    }
    if (changed) {
        to(typed);
    }
}

void Inspector::commit_shown()
{
    if (element_.shown) {
        commit(element_, committed);
    }
    if (relationship_.shown) {
        commit(relationship_, committed_relationship);
    }
    // A refused commit keeps the typed text: it stays outlined.
    check_shown();
}

template <class Fields>
void Inspector::check_panel(Panel<Fields>& panel,
    const std::function<std::vector<dd::editor::FieldProblem>(const Fields&)>& with)
{
    std::vector<dd::editor::FieldProblem> problems;
    if (panel.shown && with) {
        Fields typed = *panel.shown;
        for (const auto& [field, member] : panel.fields) {
            typed.*member = field_text(field);
        }
        problems = with(typed);
    }
    for (auto& [field, member] : panel.fields) {
        auto it = std::ranges::find(problems, field.key, &dd::editor::FieldProblem::field);
        if (it == problems.end()) {
            field.outline.BorderBrush(Media::SolidColorBrush(kNone));
            ToolTipService::SetToolTip(field.outline, nullptr);
        } else {
            field.outline.BorderBrush(Media::SolidColorBrush(kInvalid));
            ToolTipService::SetToolTip(field.outline, winrt::box_value(wide(it->message)));
            invalid_.push_back(*it);
        }
    }
}

void Inspector::check_shown()
{
    invalid_.clear();
    check_panel(element_, check);
    check_panel(relationship_, check_relationship);
}

void Inspector::revert(TextBox const& box)
{
    auto back = [&](auto& panel) {
        if (!panel.shown) {
            return;
        }
        for (auto& [field, member] : panel.fields) {
            if (field.box && field.box == box) {
                set_text(field, (*panel.shown).*member);
            }
        }
    };
    back(element_);
    back(relationship_);
    check_shown();
}

void Inspector::show_pending_pickers()
{
    if (!pending_pickers_) {
        return;
    }
    auto [later, text] = std::move(*pending_pickers_);
    pending_pickers_.reset();
    for (auto& [field, member] : element_.fields) {
        if (field.pickers) {
            show_fact_pickers(field, later, text);
        }
    }
}

void Inspector::show_fact_pickers(
    Field& facts_field, const std::vector<dd::host::FactPicker>& pickers, const std::string& facts)
{
    // Not under the pop-up that picked, which is still raising its change: once it returns. (A
    // thread without a queue, which the UI thread never is, rebuilds now: a ComboBox is reference
    // counted, and its SelectionChanged handler checks its index against fact_pop_ups_.)
    auto queue = picking_ && pickers != pickers_shown_
        ? winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()
        : nullptr;
    if (queue) {
        const bool scheduled = pending_pickers_.has_value();
        pending_pickers_.emplace(pickers, facts);
        if (!scheduled) {
            std::weak_ptr<char> alive = alive_;
            queue.TryEnqueue([this, alive] {
                if (!alive.expired()) {
                    show_pending_pickers();
                }
            });
        }
        return;
    }
    pending_pickers_.reset(); // shown now, so nothing older is left to show
    if (pickers != pickers_shown_) {
        facts_field.pickers.Children().Clear();
        fact_pop_ups_.clear();
        for (const auto& picker : pickers) {
            // Its name, then the pop-up across the rest of the width.
            Grid row;
            row.ColumnSpacing(6);
            ColumnDefinition name_column;
            name_column.Width(GridLengthHelper::Auto());
            ColumnDefinition pop_up_column;
            pop_up_column.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
            row.ColumnDefinitions().Append(name_column);
            row.ColumnDefinitions().Append(pop_up_column);
            TextBlock label;
            label.Text(wide(picker.fact));
            label.FontSize(12);
            label.VerticalAlignment(VerticalAlignment::Center);
            FactPopUp pop_up { picker.fact, { }, ComboBox() };
            for (const auto& c : picker.choices) {
                pop_up.choice.Items().Append(winrt::box_value(wide(c.label)));
                pop_up.values.push_back(c.value);
            }
            pop_up.choice.HorizontalAlignment(HorizontalAlignment::Stretch);
            if (!picker.description.empty()) {
                ToolTipService::SetToolTip(
                    pop_up.choice, winrt::box_value(wide(picker.description)));
            }
            const std::size_t index = fact_pop_ups_.size();
            pop_up.choice.SelectionChanged(
                [this, index](IInspectable const&, SelectionChangedEventArgs const&) {
                    if (!filling_ && index < fact_pop_ups_.size()) {
                        pick_fact(index, fact_pop_ups_[index].choice.SelectedIndex());
                    }
                });
            Grid::SetColumn(pop_up.choice, 1);
            row.Children().Append(label);
            row.Children().Append(pop_up.choice);
            facts_field.pickers.Children().Append(row);
            fact_pop_ups_.push_back(std::move(pop_up));
        }
        pickers_shown_ = pickers;
    }
    facts_field.pickers.Visibility(
        fact_pop_ups_.empty() ? Visibility::Collapsed : Visibility::Visible);
    const bool was_filling = filling_;
    filling_ = true;
    for (const auto& pop_up : fact_pop_ups_) {
        // Selects the value written (the list always has it), or none when nothing is.
        auto it = std::ranges::find(pop_up.values, dd::host::facts_field_value(facts, pop_up.fact));
        pop_up.choice.SelectedIndex(
            it == pop_up.values.end() ? -1 : static_cast<int32_t>(it - pop_up.values.begin()));
    }
    filling_ = was_filling;
}

void Inspector::pick_fact(std::size_t index, int32_t at)
{
    if (index >= fact_pop_ups_.size() || at < 0
        || static_cast<std::size_t>(at) >= fact_pop_ups_[index].values.size()) {
        return;
    }
    const std::string fact = fact_pop_ups_[index].fact;
    const std::string value = fact_pop_ups_[index].values[static_cast<std::size_t>(at)];
    for (auto& [field, member] : element_.fields) {
        if (!field.pickers) {
            continue;
        }
        filling_ = true;
        set_text(field, dd::host::with_fact(field_text(field), fact, value));
        filling_ = false;
        picking_ = true;
        commit_shown();
        picking_ = false;
        return;
    }
}

template <class Fields>
bool Inspector::set(Panel<Fields>& panel, const std::string& key, const std::string& value)
{
    if (key.starts_with("fact.")) {
        // As its pop-up under the Facts field sets it; a value it does not list is refused.
        if constexpr (std::is_same_v<Fields, ElementFields>) {
            for (std::size_t i = 0; i < fact_pop_ups_.size(); ++i) {
                if (fact_pop_ups_[i].fact != key.substr(5)) {
                    continue;
                }
                auto it = std::ranges::find(fact_pop_ups_[i].values, value);
                if (it == fact_pop_ups_[i].values.end()) {
                    return false;
                }
                const auto at = static_cast<int32_t>(it - fact_pop_ups_[i].values.begin());
                // Through the pop-up, as a click picks: it commits when its entry changes.
                if (fact_pop_ups_[i].choice.SelectedIndex() == at) {
                    return true;
                }
                fact_pop_ups_[i].choice.SelectedIndex(at);
                // The pop-up has raised its change, so its entries are rebuilt now rather than from
                // the queue: the next step sees them as a person would.
                show_pending_pickers();
                return true;
            }
        }
        return false;
    }
    if (key.starts_with("style.")) {
        for (auto& [field, member] : panel.fields) {
            if (auto* editor = dynamic_cast<StyleEditor*>(field.control.get())) {
                return editor->set_key(key.substr(6), value);
            }
        }
        return false;
    }
    for (auto& [field, member] : panel.fields) {
        if (field.key != key) {
            continue;
        }
        if (field.choice
            && std::find(field.choices.begin(), field.choices.end(), value)
                == field.choices.end()) {
            return false;
        }
        filling_ = true; // a choice commits when it changes; commit once, below
        set_text(field, value);
        filling_ = false;
        commit_shown();
        return true;
    }
    return false;
}

bool Inspector::type_field(const std::string& key, const std::string& value)
{
    auto type = [&](auto& panel) {
        for (auto& [field, member] : panel.fields) {
            if (field.key != key || !field.box) {
                continue;
            }
            set_text(field, value);
            // As typing is checked; TextChanged would only come after this returns.
            check_shown();
            return true;
        }
        return false;
    };
    if (element_.shown) {
        return type(element_);
    }
    if (relationship_.shown) {
        return type(relationship_);
    }
    return false;
}

bool Inspector::set_field(const std::string& key, const std::string& value)
{
    if (element_.shown) {
        return set(element_, key, value);
    }
    if (relationship_.shown) {
        return set(relationship_, key, value);
    }
    return false;
}

} // namespace dd::winui
