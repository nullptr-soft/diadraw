// The steps of the scenario the current view draws, in the side panel below the inspector: an
// outline of rows, one line of the language each (`user -> web "Log in"`, `alt "ok"`, `else
// "declined"`), indented inside frames and coregions (see dd::editor::scenario_steps). The same
// panel as the macOS and gtkmm apps' (DDStepsPanel, steps_panel.cpp there).
//
// A row is typed into and committed with Enter or by leaving it. Add puts the chosen step below the
// selected row (at the end without one); ↑ and ↓ move the selected row one line of the outline,
// into and out of frames; Remove takes it out with its steps. Each edit goes to `edit`
// (dd::host::Document::edit_steps); one the language refuses leaves the row as typed, with the
// reason below the rows.

#pragma once

#include "winrt.hpp"

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "automation.hpp"
#include "diadraw/editor/steps.hpp"

namespace dd::winui {

class StepsPanel {
public:
    StepsPanel();

    /// The panel's element, for the window's side panel, which scrolls it; collapsed while the view
    /// draws no scenario.
    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement root() const { return root_; }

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
    [[nodiscard]] const std::string& error() const { return error_text_; }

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
    void commit(std::size_t row);

    std::vector<dd::editor::StepRow> rows_;
    std::vector<dd::editor::StepTemplate> templates_;
    std::optional<std::size_t> selected_;
    std::string error_text_;
    bool rebuilding_ = false;
    winrt::Microsoft::UI::Xaml::Controls::StackPanel root_
        = group_panel(); // a group to UI Automation
    winrt::Microsoft::UI::Xaml::Controls::ComboBox add_;
    winrt::Microsoft::UI::Xaml::Controls::Button up_;
    winrt::Microsoft::UI::Xaml::Controls::Button down_;
    winrt::Microsoft::UI::Xaml::Controls::Button remove_;
    winrt::Microsoft::UI::Xaml::Controls::StackPanel list_;
    std::vector<winrt::Microsoft::UI::Xaml::Controls::TextBox> boxes_;
    winrt::Microsoft::UI::Xaml::Controls::TextBlock empty_;
    winrt::Microsoft::UI::Xaml::Controls::TextBlock error_;
};

} // namespace dd::winui
