#include "inspector.hpp"

#include <algorithm>
#include <string_view>
#include <type_traits>

#include <sigc++/adaptors/track_obj.h>

#include "automation.hpp"
#include "host/automation_ids.hpp"

namespace dd::gtk {

using dd::host::ElementFields;
using dd::host::RelationshipFields;

struct Inspector::Spec {
    const char* key;
    const char* label;
    const char* placeholder;
    bool multiline = false;
    std::vector<std::string> choices = { };
    /// A control instead of an entry: `kinds`, `shapes`, `relationship-kinds` or `multiplicities`
    /// (a ChoiceEntry; the multiplicities the shown line's kind offers),
    /// `tags` or `classifiers` (a TagsField), `props`, or `style`/`relationship-style`.
    const char* control = nullptr;
    /// What the pop-up shows for each of `choices`; the choices themselves when empty.
    std::vector<std::string> labels = { };
};

namespace {

    /// The outline of a field the edit would refuse; the style sheet goes to the display once.
    void install_invalid_style()
    {
        [[maybe_unused]] static const bool installed = [] {
            auto css = Gtk::CssProvider::create();
            css->load_from_data(R"(
      .dd-invalid, .dd-invalid:focus, .dd-invalid:focus-within {
        outline: 2px solid @error_color;
        outline-offset: -2px;
      }
      .dd-look { padding: 2px; min-height: 0; min-width: 0; }
      .dd-look-on { outline: 2px solid @theme_fg_color; outline-offset: 1px; }
    )");
            Gtk::StyleProvider::add_provider_for_display(
                Gdk::Display::get_default(), css, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
            return true;
        }();
    }

} // namespace

Inspector::Inspector()
    : Gtk::Box(Gtk::Orientation::VERTICAL, 2)
{
    set_margin_start(10);
    set_margin_end(10);
    set_margin_top(8);
    set_margin_bottom(8);
    set_size_request(240, -1);
    title_.set_xalign(0);
    title_.set_ellipsize(Pango::EllipsizeMode::MIDDLE);
    title_.add_css_class("dim-label");
    title_.add_css_class("monospace");
    title_.set_margin_bottom(6);
    append(title_);
    install_invalid_style();
    swatch_row_.set_selection_mode(Gtk::SelectionMode::NONE);
    swatch_row_.set_homogeneous(true);
    swatch_row_.set_min_children_per_line(3);
    swatch_row_.set_max_children_per_line(10);
    swatch_row_.set_column_spacing(4);
    swatch_row_.set_row_spacing(4);
    swatch_row_.set_margin_bottom(8);
    swatch_row_.set_visible(false);
    append(swatch_row_);
    build<ElementFields>(element_,
        {
            { { "id", "Id", "" }, &ElementFields::local_id },
            { { "kind", "Kind", "container", false, { }, "kinds" }, &ElementFields::kind },
            { { "name", "Name", "" }, &ElementFields::name },
            { { "classifiers", "Classifiers", "", false, { }, "classifiers" },
                &ElementFields::classifiers },
            { { "shape", "Shape", "from the kind", false, { }, "shapes" }, &ElementFields::shape },
            { { "tags", "Tags", "", false, { }, "tags" }, &ElementFields::tags },
            { { "description", "Description", "", true }, &ElementFields::description },
            { { "compartments", "Compartments (one line each, its word first)", "", true },
                &ElementFields::compartments },
            { { "on", "Attached to", "none (an element id or a line name)" }, &ElementFields::on },
            { { "in", "In groups", "none (element ids, comma-separated)" }, &ElementFields::in },
            { { "facts", "Facts (one per line: name value)", "", true }, &ElementFields::facts },
            { { "style", "Style", "", false, { }, "style" }, &ElementFields::style },
            { { "props", "Properties", "", false, { }, "props" }, &ElementFields::props },
            { { "shared-styles", "Shared styles (selector: key=value;… per line)", "", true },
                &ElementFields::shared_styles },
        });
    // An end's pop-up of one of host/field_editors.hpp's lists (Navigable, Aggregation, Owned).
    auto end_choice
        = [](const char* key, const char* label, const std::vector<dd::host::Choice>& choices,
              std::string RelationshipFields::* member) {
              return std::pair<Spec, std::string RelationshipFields::*> {
                  { key, label, "", false, dd::host::choice_values(choices), nullptr,
                      dd::host::choice_labels(choices) },
                  member
              };
          };
    build<RelationshipFields>(relationship_,
        {
            { { "label", "Label", "" }, &RelationshipFields::label },
            { { "source-role", "Source role", "none" }, &RelationshipFields::source_role },
            { { "source-multiplicity", "Source multiplicity", "none", false, { },
                  "multiplicities" },
                &RelationshipFields::source_multiplicity },
            end_choice("source-navigable", "Source navigable", dd::host::navigable_choices(),
                &RelationshipFields::source_navigable),
            end_choice("source-aggregation", "Source aggregation", dd::host::aggregation_choices(),
                &RelationshipFields::source_aggregation),
            end_choice("source-owned", "Source owned", dd::host::owned_choices(),
                &RelationshipFields::source_owned),
            { { "source-qualifiers", "Source qualifiers (one per line)", "", true },
                &RelationshipFields::source_qualifiers },
            { { "target-role", "Target role", "none" }, &RelationshipFields::target_role },
            { { "target-multiplicity", "Target multiplicity", "none", false, { },
                  "multiplicities" },
                &RelationshipFields::target_multiplicity },
            end_choice("target-navigable", "Target navigable", dd::host::navigable_choices(),
                &RelationshipFields::target_navigable),
            end_choice("target-aggregation", "Target aggregation", dd::host::aggregation_choices(),
                &RelationshipFields::target_aggregation),
            end_choice("target-owned", "Target owned", dd::host::owned_choices(),
                &RelationshipFields::target_owned),
            { { "target-qualifiers", "Target qualifiers (one per line)", "", true },
                &RelationshipFields::target_qualifiers },
            { { "in", "In groups", "none (element ids, comma-separated)" },
                &RelationshipFields::in },
            { { "classifiers", "Classifiers", "", false, { }, "classifiers" },
                &RelationshipFields::classifiers },
            { { "kind", "Kind", "none", false, { }, "relationship-kinds" },
                &RelationshipFields::kind },
            { { "name", "Name (optional id)", "derived from the ends" },
                &RelationshipFields::name },
            { { "tags", "Tags", "", false, { }, "tags" }, &RelationshipFields::tags },
            { { "style", "Style", "", false, { }, "relationship-style" },
                &RelationshipFields::style },
            { { "props", "Properties", "", false, { }, "props" }, &RelationshipFields::props },
            { { "facts", "Facts (one per line: name value)", "", true },
                &RelationshipFields::facts },
        });
    set_visible(false);
}

namespace {

    /// A swatch's picture: its fill, framed in its line colour (a colour left out is not drawn).
    Gtk::DrawingArea* swatch_picture(const dd::editor::StyleSwatch& swatch)
    {
        auto* area = Gtk::make_managed<Gtk::DrawingArea>();
        area->set_content_width(30);
        area->set_content_height(20);
        area->set_draw_func([fill = swatch.fill, stroke = swatch.stroke](
                                const Cairo::RefPtr<Cairo::Context>& cr, int w, int h) {
            Gdk::RGBA colour;
            cr->rectangle(1, 1, w - 2, h - 2);
            if (!fill.empty() && colour.set(fill)) {
                Gdk::Cairo::set_source_rgba(cr, colour);
                cr->fill_preserve();
            }
            if (!stroke.empty() && colour.set(stroke)) {
                Gdk::Cairo::set_source_rgba(cr, colour);
                cr->set_line_width(1.5);
                cr->stroke();
            }
            cr->begin_new_path();
        });
        return area;
    }

} // namespace

void Inspector::show_swatches(const std::vector<dd::editor::StyleSwatch>& swatches)
{
    if (swatches == swatches_) {
        return;
    }
    swatches_ = swatches;
    while (Gtk::Widget* child = swatch_row_.get_first_child()) {
        swatch_row_.remove(*child);
    }
    for (const auto& swatch : swatches_) {
        auto* button = Gtk::make_managed<Gtk::Button>();
        button->add_css_class("dd-look");
        if (swatch.on) {
            button->add_css_class("dd-look-on");
        }
        button->set_child(*swatch_picture(swatch));
        button->set_tooltip_text(
            swatch.on ? "Remove tag \"" + swatch.tag + "\"" : "Tag \"" + swatch.tag + "\"");
        Glib::Value<Glib::ustring>
            name; // what a screen reader says for it (a tooltip only describes it)
        name.init(Glib::Value<Glib::ustring>::value_type());
        name.set(swatch.tag);
        button->update_property(Gtk::Accessible::Property::LABEL, name);
        set_automation_id(*button, dd::host::automation_id::look(swatch.tag));
        // Once the click has returned: the change shows the swatches again, which removes this
        // button.
        button->signal_clicked().connect([this, tag = swatch.tag] {
            Glib::signal_idle().connect_once(sigc::track_object(
                [this, tag] {
                    if (style_tag_clicked) {
                        style_tag_clicked(tag);
                    }
                },
                *this));
        });
        swatch_row_.append(*button);
    }
    swatch_row_.set_visible(!swatches_.empty());
}

bool Inspector::click_swatch(const std::string& tag)
{
    if (!get_visible()
        || std::ranges::find(swatches_, tag, &dd::editor::StyleSwatch::tag) == swatches_.end()) {
        return false;
    }
    if (style_tag_clicked) {
        style_tag_clicked(tag);
    }
    return true;
}

template <class Fields>
void Inspector::build(
    Panel<Fields>& panel, const std::vector<std::pair<Spec, std::string Fields::*>>& specs)
{
    panel.box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);
    append(*panel.box);
    // Keeps a field, after giving its control the id the end-to-end tests find it by
    // (host/automation_ids.hpp): the box typed into where there is one, else the pop-up or the
    // field's own control.
    auto keep = [&panel](Field&& field, std::string Fields::* member) {
        namespace ids = dd::host::automation_id;
        std::string id = std::is_same_v<Fields, dd::host::ElementFields>
            ? ids::element(field.key)
            : ids::relationship(field.key);
        if (field.entry) {
            set_automation_id(*field.entry, id);
        } else if (field.view) {
            set_automation_id(*field.view, id);
        } else if (field.choice) {
            set_automation_id(*field.choice, id);
        } else if (field.control) {
            set_automation_id(*field.control, id);
        }
        panel.fields.emplace_back(std::move(field), member);
    };
    for (const auto& [spec, member] : specs) {
        auto label = Gtk::make_managed<Gtk::Label>(spec.label);
        label->set_xalign(0);
        label->add_css_class("caption");
        label->add_css_class("dim-label");
        panel.box->append(*label);
        Field field { spec.key };
        std::string control = spec.control ? spec.control : "";
        if (control == "kinds" || control == "shapes" || control == "relationship-kinds"
            || control == "multiplicities") {
            auto choice = Gtk::make_managed<ChoiceEntry>();
            field.control = choice;
            field.list = control;
            field.entry = &choice->entry();
            field.entry->set_placeholder_text(spec.placeholder);
            choice->changed = [this] { commit_shown(); }; // picked from the list
            choice->set_margin_bottom(6);
            panel.box->append(*choice);
        } else if (!control.empty()) {
            if (control == "tags" || control == "classifiers") {
                field.control = Gtk::make_managed<TagsField>();
            } else if (control == "props") {
                field.control = Gtk::make_managed<PropertiesTable>();
            } else {
                field.control = Gtk::make_managed<StyleEditor>(control == "style"
                        ? dd::StyleTarget::Elements
                        : dd::StyleTarget::Relationships);
            }
            field.control->changed = [this] { commit_shown(); };
            field.control->set_margin_bottom(6);
            panel.box->append(*field.control);
            keep(std::move(field), member);
            continue;
        } else if (!spec.choices.empty()) {
            field.choices = spec.choices;
            const auto& shown = spec.labels.empty() ? spec.choices : spec.labels;
            std::vector<Glib::ustring> names(shown.begin(), shown.end());
            field.choice = Gtk::make_managed<Gtk::DropDown>(Gtk::StringList::create(names));
            field.choice->set_margin_bottom(6);
            // Picking an entry (an end's fact) applies it at once.
            field.choice->property_selected().signal_changed().connect([this] { commit_shown(); });
            panel.box->append(*field.choice);
        } else if (spec.multiline) {
            field.view = Gtk::make_managed<Gtk::TextView>();
            field.view->set_wrap_mode(Gtk::WrapMode::WORD_CHAR);
            field.view->set_size_request(-1, 54);
            field.view->add_css_class("view");
            field.view->set_left_margin(6);
            field.view->set_right_margin(6);
            field.view->set_top_margin(4);
            field.view->set_bottom_margin(4);
            auto focus = Gtk::EventControllerFocus::create();
            focus->signal_leave().connect([this] { commit_shown(); });
            field.view->add_controller(focus);
            field.view->get_buffer()->signal_changed().connect([this] {
                if (!filling_) {
                    check_shown();
                }
            });
            auto frame = Gtk::make_managed<Gtk::Frame>();
            frame->set_child(*field.view);
            frame->set_margin_bottom(6);
            panel.box->append(*frame);
            if (std::string_view(spec.key) == "facts") {
                field.hint = Gtk::make_managed<Gtk::Label>();
                field.hint->set_xalign(0);
                field.hint->set_wrap(true);
                field.hint->add_css_class("caption");
                field.hint->add_css_class("dim-label");
                field.hint->set_margin_bottom(6);
                frame->set_margin_bottom(2);
                panel.box->append(*field.hint);
                if constexpr (std::is_same_v<Fields, dd::host::ElementFields>) {
                    field.pickers = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 4);
                    field.pickers->set_visible(false);
                    field.pickers->set_margin_bottom(6);
                    panel.box->append(*field.pickers);
                }
            }
        } else {
            field.entry = Gtk::make_managed<Gtk::Entry>();
            field.entry->set_placeholder_text(spec.placeholder);
            field.entry->set_margin_bottom(6);
            panel.box->append(*field.entry);
        }
        if (field.entry) {
            field.entry->signal_changed().connect([this] {
                if (!filling_) {
                    check_shown();
                }
            });
            field.entry->signal_activate().connect([this] { commit_shown(); });
            auto focus = Gtk::EventControllerFocus::create();
            focus->signal_leave().connect([this] { commit_shown(); });
            field.entry->add_controller(focus);
            auto keys = Gtk::EventControllerKey::create();
            keys->signal_key_pressed().connect(
                [this, f = field](guint key, guint, Gdk::ModifierType) {
                    if (key != GDK_KEY_Escape) {
                        return false;
                    }
                    revert(f); // Escape puts the field back
                    return true;
                },
                false);
            field.entry->add_controller(keys);
        }
        keep(std::move(field), member);
    }
    panel.box->set_visible(false);
}

std::string Inspector::text_of(const Field& field) const
{
    if (field.control) {
        return field.control->text();
    }
    if (field.entry) {
        return field.entry->get_text();
    }
    if (field.view) {
        return field.view->get_buffer()->get_text(true);
    }
    auto at = field.choice->get_selected();
    return at < field.choices.size() ? field.choices[at] : "";
}

void Inspector::set_text(Field& field, const std::string& text)
{
    if (field.control) {
        field.control->show_text(text, false);
    } else if (field.entry) {
        field.entry->set_text(text);
    } else if (field.view) {
        field.view->get_buffer()->set_text(text);
    } else {
        auto it = std::find(field.choices.begin(), field.choices.end(), text);
        field.choice->set_selected(it == field.choices.end()
                ? GTK_INVALID_LIST_POSITION
                : static_cast<guint>(it - field.choices.begin()));
    }
}

bool Inspector::has_focus_in(const Field& field) const
{
    if (field.control) {
        return field.control->editing();
    }
    Gtk::Widget* w = field.entry ? static_cast<Gtk::Widget*>(field.entry)
        : field.view             ? static_cast<Gtk::Widget*>(field.view)
                                 : static_cast<Gtk::Widget*>(field.choice);
    const auto* root = get_root();
    const Gtk::Widget* focus = root ? root->get_focus() : nullptr;
    // An entry's focus sits on the text widget inside it.
    return focus && (focus == w || focus->is_ancestor(*w));
}

template <class Fields>
void Inspector::show(
    Panel<Fields>& panel, const std::optional<Fields>& fields, const std::string& title)
{
    bool same = fields && panel.shown && fields->id == panel.shown->id;
    panel.shown = fields;
    panel.box->set_visible(fields.has_value());
    if (!fields) {
        // A hidden panel keeps no outlines; the panel shown next checks its own.
        invalid_.clear();
        check_panel<Fields>(panel, { });
        return;
    }
    filling_ = true;
    title_.set_text(title);
    for (auto& [field, member] : panel.fields) {
        if (field.hint) {
            field.hint->set_text(fields->facts_hint);
            field.hint->set_visible(!fields->facts_hint.empty());
        }
        if constexpr (std::is_same_v<Fields, dd::host::ElementFields>) {
            if (field.pickers) {
                show_fact_pickers(field, fields->fact_pickers, fields->facts);
            }
        }
        if (same && has_focus_in(field)) {
            // A control keeps what is being typed, and shows the rest.
            if (field.control && !field.entry) {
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
            if (auto* tags = dynamic_cast<TagsField*>(field.control)) {
                tags->set_suggestions(
                    field.key == "classifiers" ? choices.classifiers : choices.tags);
            }
            auto* choice = dynamic_cast<ChoiceEntry*>(field.control);
            if (!choice) {
                continue;
            }
            if (field.list == "multiplicities") {
                const auto& shown = relationship_.shown;
                choice->set_choices(
                    dd::host::multiplicity_choices(choices, shown ? shown->kind : std::string()));
                continue;
            }
            choice->set_choices(field.list == "kinds"    ? choices.kinds
                    : field.list == "relationship-kinds" ? choices.relationship_kinds
                                                         : choices.shapes);
        }
    };
    fill(element_);
    fill(relationship_);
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
            if (auto* editor = dynamic_cast<StyleEditor*>(field.control)) {
                editor->show_port_keys(fields->port);
                editor->show_body_keys(fields->body);
            }
        }
    }
    set_visible(fields.has_value());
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
            field.entry->set_placeholder_text(fields->name.empty() ? fields->id : "");
        }
        // An end offers the multiplicities its line's kind draws (er:relates' crow's feet).
        if (field.list == "multiplicities" && fields) {
            if (auto* choice = dynamic_cast<ChoiceEntry*>(field.control)) {
                choice->set_choices(dd::host::multiplicity_choices(choices_, fields->kind));
            }
        }
    }
    set_visible(fields.has_value());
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
        typed.*member = text_of(field);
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

Gtk::Widget* Inspector::outlined(const Field& field)
{
    if (field.control) {
        return field.control;
    }
    if (field.entry) {
        return field.entry;
    }
    if (field.view) {
        return field.view->get_parent(); // the frame around it
    }
    return field.choice;
}

template <class Fields>
void Inspector::check_panel(Panel<Fields>& panel,
    const std::function<std::vector<dd::editor::FieldProblem>(const Fields&)>& with)
{
    std::vector<dd::editor::FieldProblem> problems;
    if (panel.shown && with) {
        Fields typed = *panel.shown;
        for (const auto& [field, member] : panel.fields) {
            typed.*member = text_of(field);
        }
        problems = with(typed);
    }
    for (auto& [field, member] : panel.fields) {
        auto it = std::ranges::find(problems, field.key, &dd::editor::FieldProblem::field);
        Gtk::Widget* widget = outlined(field);
        // The theme's `error` colours an entry's text; on a box of controls it would colour every
        // label.
        bool entry = widget == field.entry;
        if (it == problems.end()) {
            if (!widget->has_css_class("dd-invalid")) {
                continue;
            }
            widget->remove_css_class("dd-invalid");
            if (entry) {
                widget->remove_css_class("error");
            }
            widget->set_tooltip_text("");
        } else {
            widget->add_css_class("dd-invalid");
            if (entry) {
                widget->add_css_class("error");
            }
            widget->set_tooltip_text(it->message);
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

void Inspector::revert(const Field& field)
{
    auto back = [&](auto& panel) {
        if (!panel.shown) {
            return;
        }
        for (auto& [f, member] : panel.fields) {
            if (f.entry == field.entry) {
                set_text(f, (*panel.shown).*member);
            }
        }
    };
    back(element_);
    back(relationship_);
}

template <class Fields>
bool Inspector::set(Panel<Fields>& panel, const std::string& key, const std::string& value)
{
    if (key.rfind("fact.", 0) == 0) {
        // As its picker under the Facts field sets it; a value it does not list is refused.
        if constexpr (std::is_same_v<Fields, dd::host::ElementFields>) {
            for (const auto& pop_up : fact_pop_ups_) {
                if (pop_up.fact != key.substr(5)) {
                    continue;
                }
                auto it = std::ranges::find(pop_up.values, value);
                if (it == pop_up.values.end()) {
                    return false;
                }
                const auto at = static_cast<guint>(it - pop_up.values.begin());
                // Through the pop-up, as a click picks: it commits when its entry changes.
                if (pop_up.choice->get_selected() == at) {
                    return true;
                }
                pop_up.choice->set_selected(at);
                // The pop-up has returned, so its entries are rebuilt now rather than when idle:
                // the next step sees them as a person would. That frees `pop_up`, so nothing
                // follows but return.
                show_pending_pickers();
                return true;
            }
        }
        return false;
    }
    if (key.rfind("style.", 0) == 0) {
        for (auto& [field, member] : panel.fields) {
            if (auto* editor = dynamic_cast<StyleEditor*>(field.control)) {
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
    if (pickers != pickers_shown_ && picking_) {
        // Not under the pop-up that picked, which would be freed while it notifies: once it
        // returns.
        const bool scheduled = pending_pickers_.has_value();
        pending_pickers_.emplace(pickers, facts);
        if (!scheduled) {
            // Tracked, so a window closed before then drops the call rather than reach a freed
            // inspector.
            Glib::signal_idle().connect_once(
                sigc::track_object([this] { show_pending_pickers(); }, *this));
        }
        return;
    }
    pending_pickers_.reset(); // shown now, so nothing older is left to show
    if (pickers != pickers_shown_) {
        while (auto* child = facts_field.pickers->get_first_child()) {
            facts_field.pickers->remove(*child);
        }
        fact_pop_ups_.clear();
        for (const auto& picker : pickers) {
            auto row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
            auto label = Gtk::make_managed<Gtk::Label>(picker.fact);
            label->add_css_class("caption");
            std::vector<Glib::ustring> labels;
            FactPopUp pop_up { picker.fact, { }, nullptr };
            for (const auto& c : picker.choices) {
                labels.emplace_back(c.label);
                pop_up.values.push_back(c.value);
            }
            pop_up.choice = Gtk::make_managed<Gtk::DropDown>(Gtk::StringList::create(labels));
            pop_up.choice->set_hexpand(true);
            pop_up.choice->set_tooltip_text(picker.description);
            row->append(*label);
            row->append(*pop_up.choice);
            facts_field.pickers->append(*row);
            fact_pop_ups_.push_back(std::move(pop_up));
        }
        // Connected once every pop-up is in place, so each finds its own by position.
        for (std::size_t i = 0; i < fact_pop_ups_.size(); ++i) {
            fact_pop_ups_[i].choice->property_selected().signal_changed().connect([this, i] {
                if (filling_ || i >= fact_pop_ups_.size()) {
                    return;
                }
                const auto at = fact_pop_ups_[i].choice->get_selected();
                if (at < fact_pop_ups_[i].values.size()) {
                    pick_fact(fact_pop_ups_[i].fact, fact_pop_ups_[i].values[at]);
                }
            });
        }
        pickers_shown_ = pickers;
    }
    facts_field.pickers->set_visible(!fact_pop_ups_.empty());
    const bool was_filling = filling_;
    filling_ = true;
    for (const auto& pop_up : fact_pop_ups_) {
        // Selects the value written (the list always has it), or none when nothing is.
        auto it = std::ranges::find(pop_up.values, dd::host::facts_field_value(facts, pop_up.fact));
        pop_up.choice->set_selected(it == pop_up.values.end()
                ? GTK_INVALID_LIST_POSITION
                : static_cast<guint>(it - pop_up.values.begin()));
    }
    filling_ = was_filling;
}

void Inspector::pick_fact(std::string fact, std::string value)
{
    for (auto& [field, member] : element_.fields) {
        if (!field.pickers) {
            continue;
        }
        filling_ = true;
        set_text(field, dd::host::with_fact(text_of(field), fact, value));
        filling_ = false;
        picking_ = true;
        commit_shown();
        picking_ = false;
        return;
    }
}

bool Inspector::type_field(const std::string& key, const std::string& value)
{
    if (!get_visible()) {
        return false;
    }
    auto type = [&](auto& panel) {
        for (auto& [field, member] : panel.fields) {
            if (field.key != key || !(field.entry || field.view)) {
                continue;
            }
            set_text(field, value); // checked as it changes, as typing is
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
    if (!get_visible()) {
        return false;
    }
    if (element_.shown) {
        return set(element_, key, value);
    }
    if (relationship_.shown) {
        return set(relationship_, key, value);
    }
    return false;
}

} // namespace dd::gtk
