// The window's menus and the app's shortcuts, drawn from the host's table of commands
// (host/commands.hpp, docs/decisions/menus-and-commands-are-described-once.md).

#pragma once

#include <giomm/actionmap.h>
#include <giomm/menu.h>
#include <glibmm/refptr.h>
#include <gtkmm/application.h>

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dd::gtk {

/// One of File › Export's formats: the menu's label and the extension that `win.export-<ext>`
/// writes.
struct ExportFormat {
    std::string_view label;
    std::string_view ext;
};

/// File › Export's formats, in menu order; the window adds an action for each.
[[nodiscard]] std::span<const ExportFormat> export_formats();

/// The main menu: every command the GTK app has, menu by menu, each group a section of its own,
/// then Quit. A command whose id is one of `app`'s actions runs `app.<id>`, any other `win.<id>`.
[[nodiscard]] Glib::RefPtr<Gio::Menu> main_menu(const Gio::ActionMap& app);

/// The menu beside the view picker: the group of the View menu that adds and removes views.
[[nodiscard]] Glib::RefPtr<Gio::Menu> view_menu(const Gio::ActionMap& app);

/// Gives every command its shortcut, and Quit `Ctrl+Q`. Called once the app's actions are added.
void set_shortcuts(Gtk::Application& app);

/// What the table asks of the GTK app that it does not have: a command whose action is in neither
/// `app` nor `window`, a submenu or list it has no entries for or whose entries run a missing
/// action, or an empty view menu. Empty when everything is there.
[[nodiscard]] std::vector<std::string> missing_commands(
    const Gio::ActionMap& app, const Gio::ActionMap& window);

} // namespace dd::gtk
