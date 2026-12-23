// The Add panel, left of the canvas: every kind Add offers (dd::host::add_choices), each with its
// picture as the canvas draws it, under a heading per library and category, and a search above
// them. Clicking an entry adds an element of its kind; the panel stays open for the next one.

#pragma once

#include <gtkmm.h>

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace dd::gtk {

class AddPanel : public Gtk::Box {
public:
    AddPanel();

    /// An entry was clicked: its value, for dd::host::Document::add.
    std::function<void(const std::string&)> chosen;
    /// The panel's close button was clicked.
    std::function<void()> closed;

    /// Clears the search and puts the cursor in it, as the panel opens.
    void focus_search();

private:
    /// Shows the entries the search finds, and the headings of the sections that have one.
    void filter();

    struct Entry {
        std::size_t choice; ///< index into dd::host::add_choices()
        Gtk::FlowBoxChild* child;
    };
    struct Section {
        Gtk::Label* heading;
        Gtk::FlowBox* grid;
        std::vector<Entry> entries;
    };

    Gtk::SearchEntry search_;
    Gtk::ScrolledWindow scroll_;
    Gtk::Box list_ { Gtk::Orientation::VERTICAL, 4 };
    Gtk::Label empty_;
    std::vector<Section> sections_;
};

} // namespace dd::gtk
