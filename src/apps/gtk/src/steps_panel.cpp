#include "steps_panel.hpp"

#include "automation.hpp"
#include "host/automation_ids.hpp"

namespace dd::gtk {

using dd::editor::StepEdit;
using dd::editor::StepRow;

StepsPanel::StepsPanel()
    : Gtk::Box(Gtk::Orientation::VERTICAL, 6)
{
    set_margin(12);
    auto title = Gtk::make_managed<Gtk::Label>();
    title->set_markup("<b>Steps</b>");
    title->set_xalign(0);
    append(*title);

    auto tools = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
    add_names_ = Gtk::StringList::create({ "Add…" });
    add_.set_model(add_names_);
    add_.set_hexpand(true);
    add_.set_tooltip_text("Add a step below the selected one (at the end when none is selected)");
    add_.property_selected().signal_changed().connect([this] {
        if (updating_) {
            return;
        }
        guint at = add_.get_selected();
        if (at == 0 || at == GTK_INVALID_LIST_POSITION || at > templates_.size()) {
            return;
        }
        std::string text = templates_[at - 1].text;
        updating_ = true;
        add_.set_selected(0);
        updating_ = false;
        run(StepEdit::Insert, selected_, text);
    });
    namespace ids = dd::host::automation_id;
    set_automation_id(add_, ids::kStepsAdd);
    set_automation_id(up_, ids::kStepsUp);
    set_automation_id(down_, ids::kStepsDown);
    set_automation_id(remove_, ids::kStepsRemove);
    up_.set_tooltip_text("Move the selected step up");
    down_.set_tooltip_text("Move the selected step down");
    remove_.set_tooltip_text("Remove the selected step, with the steps inside it");
    up_.signal_clicked().connect([this] {
        if (selected_) {
            run(StepEdit::MoveUp, selected_, "");
        }
    });
    down_.signal_clicked().connect([this] {
        if (selected_) {
            run(StepEdit::MoveDown, selected_, "");
        }
    });
    remove_.signal_clicked().connect([this] {
        if (selected_) {
            run(StepEdit::Remove, selected_, "");
        }
    });
    tools->append(add_);
    tools->append(up_);
    tools->append(down_);
    tools->append(remove_);
    append(*tools);

    append(list_);
    empty_.set_text("No steps yet: add the first one with Add.");
    empty_.set_xalign(0);
    empty_.set_wrap(true);
    empty_.add_css_class("dim-label");
    append(empty_);
    error_.set_xalign(0);
    error_.set_wrap(true);
    error_.add_css_class("error");
    error_.set_visible(false);
    append(error_);
    set_visible(false);
}

void StepsPanel::show_steps(const std::optional<std::vector<StepRow>>& rows,
    const std::vector<dd::editor::StepTemplate>& templates)
{
    set_visible(rows.has_value());
    if (templates != templates_) {
        templates_ = templates;
        std::vector<Glib::ustring> names { "Add…" };
        for (const auto& t : templates_) {
            names.emplace_back(t.label);
        }
        updating_ = true;
        add_names_->splice(0, add_names_->get_n_items(), names);
        add_.set_selected(0);
        updating_ = false;
    }
    std::vector<StepRow> next = rows.value_or(std::vector<StepRow> { });
    if (next == rows_) {
        return;
    }
    rows_ = std::move(next);
    if (selected_ && *selected_ >= rows_.size()) {
        selected_ = rows_.empty() ? std::nullopt : std::optional<std::size_t>(rows_.size() - 1);
    }
    rebuild();
}

std::vector<StepRow> StepsPanel::shown_rows() const
{
    std::vector<StepRow> out = rows_;
    for (std::size_t i = 0; i < out.size() && i < entries_.size(); ++i) {
        out[i].text = entries_[i]->get_text().raw();
    }
    return out;
}

void StepsPanel::select(std::optional<std::size_t> row)
{
    selected_ = row && *row < rows_.size() ? row : std::nullopt;
    mark();
}

void StepsPanel::run(StepEdit e, std::optional<std::size_t> row, const std::string& text)
{
    std::optional<std::string> problem = edit ? edit(e, row, text) : std::nullopt;
    error_.set_text(problem.value_or(""));
    error_.set_visible(problem.has_value());
    // An edit that changes nothing (spacing only) leaves the rows as they were: show them so.
    if (!problem) {
        for (std::size_t i = 0; i < entries_.size() && i < rows_.size(); ++i) {
            if (entries_[i]->get_text().raw() != rows_[i].text) {
                entries_[i]->set_text(rows_[i].text);
            }
        }
    }
}

void StepsPanel::rebuild()
{
    // Taking out the focused row makes it lose the focus: that is not the person leaving it.
    updating_ = true;
    while (auto* child = list_.get_first_child()) {
        list_.remove(*child);
    }
    updating_ = false;
    entries_.clear();
    for (std::size_t i = 0; i < rows_.size(); ++i) {
        const StepRow& row = rows_[i];
        auto entry = Gtk::make_managed<Gtk::Entry>();
        entry->set_text(row.text);
        entry->set_margin_start(row.depth * 16);
        entry->add_css_class("monospace");
        if (row.kind != StepRow::Kind::Step) {
            entry->add_css_class("heading");
        }
        entry->set_tooltip_text("Step " + std::to_string(i + 1) + ": Enter applies the change");
        auto focus = Gtk::EventControllerFocus::create();
        focus->signal_enter().connect([this, i] {
            selected_ = i;
            mark();
            if (chosen && !updating_) {
                chosen(selected_);
            }
        });
        // Leaving the row after a change applies it, as Enter does.
        focus->signal_leave().connect([this, i, entry] {
            if (!updating_ && i < rows_.size() && entry->get_text().raw() != rows_[i].text) {
                run(StepEdit::Replace, i, entry->get_text().raw());
            }
        });
        entry->add_controller(focus);
        entry->signal_activate().connect([this, i, entry] {
            if (i < rows_.size() && entry->get_text().raw() != rows_[i].text) {
                run(StepEdit::Replace, i, entry->get_text().raw());
            }
        });
        list_.append(*entry);
        entries_.push_back(entry);
    }
    empty_.set_visible(rows_.empty());
    mark();
}

void StepsPanel::mark()
{
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (selected_ == i) {
            entries_[i]->add_css_class("accent");
        } else {
            entries_[i]->remove_css_class("accent");
        }
    }
    const StepRow* row = selected_ && *selected_ < rows_.size() ? &rows_[*selected_] : nullptr;
    up_.set_sensitive(row && row->can_move_up);
    down_.set_sensitive(row && row->can_move_down);
    remove_.set_sensitive(row != nullptr);
}

bool StepsPanel::add(const std::string& label)
{
    if (!get_visible()) {
        return false;
    }
    for (std::size_t i = 0; i < templates_.size(); ++i) {
        if (templates_[i].label != label) {
            continue;
        }
        add_.set_selected(static_cast<guint>(i + 1));
        return true;
    }
    return false;
}

bool StepsPanel::type_row(std::size_t row, const std::string& text)
{
    if (!get_visible() || row >= entries_.size()) {
        return false;
    }
    selected_ = row;
    mark();
    entries_[row]->set_text(text);
    // As Enter does (a widget's activate signal reaches an entry's text only from the keyboard).
    if (text != rows_[row].text) {
        run(StepEdit::Replace, row, text);
    }
    return true;
}

bool StepsPanel::press(const std::string& button)
{
    if (!get_visible() || !selected_) {
        return false;
    }
    // As a click does: a button's activate signal clicks it only after its press animation.
    if (button == "up" && up_.get_sensitive()) {
        run(StepEdit::MoveUp, selected_, "");
    } else if (button == "down" && down_.get_sensitive()) {
        run(StepEdit::MoveDown, selected_, "");
    } else if (button == "remove" && remove_.get_sensitive()) {
        run(StepEdit::Remove, selected_, "");
    } else {
        return false;
    }
    return true;
}

} // namespace dd::gtk
