// The window's menus and the app's shortcuts, drawn from the host's table of commands.

#include "menus.hpp"

#include <giomm/menuitem.h>
#include <giomm/menumodel.h>
#include <glibmm/ustring.h>
#include <glibmm/variant.h>

#include <string>
#include <string_view>

#include "host/commands.hpp"
#include "host/examples.hpp"
#include "host/help_pages.hpp"
#include "host/settings.hpp"

namespace dd::gtk {

namespace {

    /// File › Export's formats.
    constexpr ExportFormat kExportFormats[] = {
        { "SVG…", "svg" },
        { "PNG…", "png" },
        { "PDF…", "pdf" },
        { "draw.io…", "drawio" },
        { "BPMN…", "bpmn" },
    };

    /// The View menu's group that the button beside the view picker shows: the one with this
    /// command.
    constexpr std::string_view kViewMenuCommand = "new-view";

    /// An item that runs `action` with `target`.
    template <typename T>
    Glib::RefPtr<Gio::MenuItem> menu_item_with_target(
        const std::string& label, const std::string& action, const T& target)
    {
        auto entry = Gio::MenuItem::create(label, "");
        entry->set_action_and_target(action, Glib::Variant<T>::create(target));
        return entry;
    }

    /// The entries of a submenu or list command, or null for one the GTK app does not know.
    Glib::RefPtr<Gio::Menu> menu_entries_of(std::string_view id)
    {
        auto menu = Gio::Menu::create();
        if (id == "examples") {
            for (const auto& e : host::examples()) {
                std::string name(e.name);
                menu->append_item(
                    menu_item_with_target(name, "app.open-example", Glib::ustring(name)));
            }
        } else if (id == "export") {
            for (const auto& format : kExportFormats) {
                menu->append(std::string(format.label), "win.export-" + std::string(format.ext));
            }
        } else if (id == "grid-size") {
            for (int size : host::kGridSizes) {
                menu->append_item(
                    menu_item_with_target(std::to_string(size), "win.grid-size", size));
            }
        } else if (id == "indent-size") {
            for (int size : host::kIndentSizes) {
                menu->append_item(
                    menu_item_with_target(std::to_string(size), "win.indent-size", size));
            }
        } else if (id == "wrap-properties") {
            for (const auto& choice : host::kWrapChoices) {
                menu->append_item(menu_item_with_target(
                    std::string(choice.label), "win.wrap", Glib::ustring(std::string(choice.key))));
            }
        } else if (id == "help-pages") {
            for (const auto& page : host::kHelpPages) {
                menu->append_item(menu_item_with_target(
                    std::string(page.title), "app.help-page", Glib::ustring(std::string(page.id))));
            }
        } else {
            return { };
        }
        return menu;
    }

    /// The action a command's item runs: `app.<id>` when the app has that action (the commands that
    /// open windows, pages or dialogs of their own), else `win.<id>`.
    std::string command_action(const host::Command& command, const Gio::ActionMap& app)
    {
        return (app.lookup_action(command.id) ? "app." : "win.") + command.id;
    }

    /// Adds `command` to `section`, as an item, a submenu or the items of its list.
    void append_command(Gio::Menu& section, const host::Command& command, const Gio::ActionMap& app)
    {
        switch (command.kind) {
        case host::CommandKind::run:
        case host::CommandKind::toggle:
            section.append(command.label, command_action(command, app));
            break;
        case host::CommandKind::submenu:
            if (auto entries = menu_entries_of(command.id)) {
                section.append_submenu(command.label, entries);
            }
            break;
        case host::CommandKind::inline_list:
            if (auto entries = menu_entries_of(command.id)) {
                section.append_section(entries);
            }
            break;
        }
    }

    /// A section of the commands in `group` that the GTK app has, or null when it has none of them.
    Glib::RefPtr<Gio::Menu> section_of(const host::CommandGroup& group, const Gio::ActionMap& app)
    {
        Glib::RefPtr<Gio::Menu> section;
        for (const host::Command& command : group.commands) {
            if (!command.available_in(host::App::gtk)) {
                continue;
            }
            if (!section) {
                section = Gio::Menu::create();
            }
            append_command(*section, command, app);
        }
        return section;
    }

    /// Calls `f` with every command the GTK app has, in menu order.
    template <typename F> void for_each_gtk_command(F&& f)
    {
        for (const auto& menu : host::command_menus()) {
            for (const auto& group : menu.groups) {
                for (const host::Command& command : group.commands) {
                    if (command.available_in(host::App::gtk)) {
                        f(command);
                    }
                }
            }
        }
    }

    /// Whether `app` or `window` has the action that `detailed` (`app.<name>` or `win.<name>`)
    /// names.
    bool has_action(
        std::string_view detailed, const Gio::ActionMap& app, const Gio::ActionMap& window)
    {
        if (detailed.starts_with("app.")) {
            return static_cast<bool>(app.lookup_action(std::string(detailed.substr(4))));
        }
        if (detailed.starts_with("win.")) {
            return static_cast<bool>(window.lookup_action(std::string(detailed.substr(4))));
        }
        return false;
    }

} // namespace

std::span<const ExportFormat> export_formats() { return kExportFormats; }

Glib::RefPtr<Gio::Menu> main_menu(const Gio::ActionMap& app)
{
    auto menu = Gio::Menu::create();
    for (const auto& m : host::command_menus()) {
        for (const auto& group : m.groups) {
            if (auto section = section_of(group, app)) {
                menu->append_section(section);
            }
        }
    }
    auto quit = Gio::Menu::create();
    quit->append("Quit", "app.quit");
    menu->append_section(quit);
    return menu;
}

Glib::RefPtr<Gio::Menu> view_menu(const Gio::ActionMap& app)
{
    if (const auto* group = host::command_group_of(kViewMenuCommand)) {
        if (auto section = section_of(*group, app)) {
            return section;
        }
    }
    return Gio::Menu::create();
}

void set_shortcuts(Gtk::Application& app)
{
    for_each_gtk_command([&app](const host::Command& command) {
        std::string keys = command.shortcut_text(host::ShortcutStyle::gtk);
        // The canvas owns Shift+A. A global binding would take it from text fields.
        if (command.id == "add-shape" || keys.empty() || command.kind == host::CommandKind::submenu
            || command.kind == host::CommandKind::inline_list) {
            return;
        }
        app.set_accel_for_action(command_action(command, app), keys);
    });
    app.set_accel_for_action("app.quit", "<Primary>q");
}

std::vector<std::string> missing_commands(const Gio::ActionMap& app, const Gio::ActionMap& window)
{
    std::vector<std::string> missing;
    for_each_gtk_command([&](const host::Command& command) {
        bool there = false;
        if (command.kind == host::CommandKind::run || command.kind == host::CommandKind::toggle) {
            there = app.lookup_action(command.id) || window.lookup_action(command.id);
        } else if (auto entries = menu_entries_of(command.id)) {
            // Every entry's action too: the examples, the export formats, the indent sizes and so
            // on.
            there = true;
            for (int i = 0; i < entries->get_n_items(); ++i) {
                auto attribute = entries->get_item_attribute(
                    i, Gio::MenuModel::Attribute::ACTION, Glib::VARIANT_TYPE_STRING);
                if (!attribute) { // an entry without an action is itself missing
                    there = false;
                    break;
                }
                auto action
                    = Glib::VariantBase::cast_dynamic<Glib::Variant<Glib::ustring>>(attribute);
                there = there && has_action(action.get().raw(), app, window);
            }
        }
        if (!there) {
            missing.push_back(command.id);
        }
    });
    if (view_menu(app)->get_n_items() == 0) {
        missing.push_back(std::string(kViewMenuCommand) + " (the view menu's group)");
    }
    return missing;
}

} // namespace dd::gtk
