// The Add panel, left of the canvas: every kind Add offers (dd::host::add_choices), each with its
// picture as the canvas draws it, under a heading per library and category, and a search above
// them. Clicking an entry adds an element of its kind; the panel stays open for the next one. The
// same panel as the macOS and gtkmm apps' (DDAddPanel, add_panel.cpp there).

#pragma once

#include "winrt.hpp"

#include <cstddef>
#include <functional>
#include <map>
#include <string>

namespace dd::winui {

class AddPanel {
public:
    AddPanel();
    /// Not copied: its handlers keep `this`.
    AddPanel(const AddPanel&) = delete;
    AddPanel& operator=(const AddPanel&) = delete;

    /// The panel's element, for the window's canvas column; collapsed until show(true).
    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement root() const { return root_; }

    /// An entry was clicked: its value, for dd::host::Document::add.
    std::function<void(const std::string&)> chosen;
    /// The panel's close button was clicked.
    std::function<void()> closed;

    /// Shows the panel with its search cleared and focused, or hides it.
    void show(bool shown);
    [[nodiscard]] bool shown() const;

private:
    /// Lists the entries the search finds, under the headings of their sections, three to a row.
    void fill();
    /// An entry's picture, drawn once and kept; nothing when its kind cannot be drawn.
    winrt::Microsoft::UI::Xaml::Media::ImageSource icon(const std::string& value);

    winrt::Microsoft::UI::Xaml::Controls::Grid root_;
    winrt::Microsoft::UI::Xaml::Controls::TextBox search_;
    winrt::Microsoft::UI::Xaml::Controls::StackPanel list_;
    std::map<std::string, winrt::Microsoft::UI::Xaml::Media::ImageSource, std::less<>> icons_;
};

} // namespace dd::winui
