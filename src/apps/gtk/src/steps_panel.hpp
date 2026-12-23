// The steps of the scenario the current view draws, below the properties: an outline of rows, one
// line of the language each (`user -> web "Log in"`, `alt "ok"`, `else "declined"`), indented
// inside frames and coregions (see dd::editor::scenario_steps).
//
// A row is typed into and committed with Enter or by leaving it. Add puts the chosen step below the
// selected row (at the end without one); Up and Down move the selected row one line of the
// outline, into and out of frames; Remove takes it out with its steps. Each edit goes to `edit`
// (dd::host::Document::edit_steps); one the language refuses leaves the row as typed, with the
// reason below the rows.

#pragma once

#include <gtkmm.h>

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "diadraw/editor/steps.hpp"

namespace dd::gtk {

class StepsPanel : public Gtk::Box {
public:
    StepsPanel();

    /// Makes an edit; returns why it was refused, or nothing when it applied.
    std::function<std::optional<std::string>(
        dd::editor::StepEdit, std::optional<std::size_t>, const std::string&)>
        edit;

    /// The person picked a row (the canvas outlines its step).
    std::function<void(std::optional<std::size_t>)> chosen;

    /// Shows a scenario's rows and Add menu; nothing hides the panel (a view of elements).
    void show_steps(const std::optional<std::vector<dd::editor::StepRow>>& rows,
        const std::vector<dd::editor::StepTemplate>& templates);
    /// Selects a row (after an edit, the one the edit leaves selected); nothing selects none.
    void select(std::optional<std::size_t> row);
    [[nodiscard]] std::optional<std::size_t> selected() const { return selected_; }
    [[nodiscard]] const std::vector<dd::editor::StepRow>& rows() const { return rows_; }
    /// The rows as they show: one typed into that the language refused shows what was typed.
    [[nodiscard]] std::vector<dd::editor::StepRow> shown_rows() const;
    /// What the last edit was refused with; empty when it applied.
    [[nodiscard]] std::string error() const { return error_.get_text(); }

    // For scripted tests, each as a person would do it. False when the panel is hidden or the
    // row, template or button is not there.
    /// Chooses the Add menu's template labelled `label`.
    bool add(const std::string& label);
    /// Types `text` into row `row` and presses Enter.
    bool type_row(std::size_t row, const std::string& text);
    /// Presses `up`, `down` or `remove`.
    bool press(const std::string& button);

private:
    void run(dd::editor::StepEdit edit, std::optional<std::size_t> row, const std::string& text);
    void rebuild();
    void mark();

    std::vector<dd::editor::StepRow> rows_;
    std::vector<dd::editor::StepTemplate> templates_;
    std::optional<std::size_t> selected_;
    Glib::RefPtr<Gtk::StringList> add_names_;
    Gtk::DropDown add_;
    Gtk::Button up_ { "↑" };
    Gtk::Button down_ { "↓" };
    Gtk::Button remove_ { "Remove" };
    Gtk::Box list_ { Gtk::Orientation::VERTICAL, 2 };
    std::vector<Gtk::Entry*> entries_;
    Gtk::Label empty_;
    Gtk::Label error_;
    bool updating_ = false;
};

} // namespace dd::gtk
