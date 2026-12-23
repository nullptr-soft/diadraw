#include "add_panel.hpp"

#include "automation.hpp"
#include "host/automation_ids.hpp"

#include "host/document.hpp"
#include "painter.hpp"

namespace dd::gtk {

namespace {

    /// An entry's picture, in points; the button around it is a little wider for the name.
    constexpr int kIcon = 36;

} // namespace

AddPanel::AddPanel()
    : Gtk::Box(Gtk::Orientation::VERTICAL, 6)
{
    set_size_request(240, -1);
    set_hexpand(false);
    set_margin(8);

    auto head = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
    search_.set_placeholder_text("Search kinds…");
    search_.set_hexpand(true);
    set_automation_id(search_, dd::host::automation_id::kAddSearch);
    search_.signal_search_changed().connect(sigc::mem_fun(*this, &AddPanel::filter));
    head->append(search_);
    auto close = Gtk::make_managed<Gtk::Button>();
    close->set_icon_name("window-close-symbolic");
    close->set_has_frame(false);
    close->set_tooltip_text("Close the Add panel");
    close->signal_clicked().connect([this] {
        if (closed) {
            closed();
        }
    });
    head->append(*close);
    append(*head);

    const auto& choices = dd::host::add_choices();
    std::string heading;
    for (std::size_t i = 0; i < choices.size(); ++i) {
        const auto& choice = choices[i];
        if (sections_.empty() || dd::host::add_choice_heading(choice) != heading) {
            heading = dd::host::add_choice_heading(choice);
            auto* label = Gtk::make_managed<Gtk::Label>(heading);
            label->set_xalign(0);
            label->set_margin_top(sections_.empty() ? 0 : 8);
            label->add_css_class("heading");
            auto* grid = Gtk::make_managed<Gtk::FlowBox>();
            grid->set_selection_mode(Gtk::SelectionMode::NONE);
            grid->set_homogeneous(true);
            grid->set_min_children_per_line(3);
            grid->set_max_children_per_line(3);
            grid->set_column_spacing(2);
            grid->set_row_spacing(2);
            list_.append(*label);
            list_.append(*grid);
            sections_.push_back({ label, grid, { } });
        }
        auto* button = Gtk::make_managed<Gtk::Button>();
        button->set_has_frame(false);
        button->set_tooltip_text(choice.label + "\n" + choice.value);
        set_automation_id(*button, dd::host::automation_id::add(choice.value));
        auto* content = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);
        auto* picture = Gtk::make_managed<Gtk::DrawingArea>();
        picture->set_content_width(kIcon);
        picture->set_content_height(kIcon);
        picture->set_halign(Gtk::Align::CENTER);
        picture->set_draw_func(
            [value = choice.value](const Cairo::RefPtr<Cairo::Context>& cr, int, int) {
                if (auto icon = dd::host::add_choice_icon(value, kIcon)) {
                    paint(cr->cobj(), *icon);
                }
            });
        auto* name = Gtk::make_managed<Gtk::Label>(choice.label);
        // Long names wrap to two lines, then end in an ellipsis; the tooltip has the whole name.
        name->set_wrap(true);
        name->set_wrap_mode(Pango::WrapMode::WORD);
        name->set_lines(2);
        name->set_ellipsize(Pango::EllipsizeMode::END);
        name->set_justify(Gtk::Justification::CENTER);
        name->set_max_width_chars(10);
        name->add_css_class("caption");
        content->append(*picture);
        content->append(*name);
        button->set_child(*content);
        button->signal_clicked().connect([this, value = choice.value] {
            if (chosen) {
                chosen(value);
            }
        });
        auto* child = Gtk::make_managed<Gtk::FlowBoxChild>();
        child->set_child(*button);
        sections_.back().grid->append(*child);
        sections_.back().entries.push_back({ i, child });
    }
    empty_.set_text("No kind matches.");
    empty_.set_xalign(0);
    empty_.add_css_class("dim-label");
    empty_.set_visible(false);
    list_.append(empty_);

    scroll_.set_child(list_);
    scroll_.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
    scroll_.set_vexpand(true);
    append(scroll_);
}

void AddPanel::focus_search()
{
    search_.set_text("");
    search_.grab_focus();
}

void AddPanel::filter()
{
    const auto& choices = dd::host::add_choices();
    std::string query = search_.get_text();
    bool any = false;
    for (auto& section : sections_) {
        bool shown = false;
        for (auto& entry : section.entries) {
            bool match = dd::host::add_choice_matches(choices[entry.choice], query);
            entry.child->set_visible(match);
            shown = shown || match;
        }
        section.heading->set_visible(shown);
        section.grid->set_visible(shown);
        any = any || shown;
    }
    empty_.set_visible(!any);
}

} // namespace dd::gtk
