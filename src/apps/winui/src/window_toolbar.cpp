// The document window's menu bar and toolbar: the File, Edit, View and Help menus, the Add,
// Style and view controls, and what Help opens (the website, a bug report, About).

#include "window.hpp"

#include <shellapi.h>

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "automation.hpp"
#include "diadraw/diadraw.h"
#include "files.hpp"
#include "host/about.hpp"
#include "host/automation_ids.hpp"
#include "host/commands.hpp"
#include "host/credits.hpp"
#include "host/examples.hpp"
#include "host/feedback.hpp"
#include "host/help_pages.hpp"
#include "host/settings.hpp"

namespace dd::winui {

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using namespace winrt::Microsoft::UI::Xaml::Input;
using winrt::Windows::System::VirtualKey;
using winrt::Windows::System::VirtualKeyModifiers;

namespace {

    /// The View menu's group that the button beside the view picker shows: the one with this
    /// command.
    constexpr std::string_view kViewMenuCommand = "new-view";

    MenuFlyoutItem menu_item(const wchar_t* label, std::function<void()> action,
        VirtualKey key = VirtualKey::None,
        VirtualKeyModifiers modifiers = VirtualKeyModifiers::Control)
    {
        MenuFlyoutItem item;
        item.Text(label);
        item.Click([action](auto const&, auto const&) { action(); });
        if (key != VirtualKey::None) {
            KeyboardAccelerator accelerator;
            accelerator.Key(key);
            accelerator.Modifiers(modifiers);
            item.KeyboardAccelerators().Append(accelerator);
        }
        return item;
    }

    /// The keys a shortcut of the table names (host/commands.hpp) on a Windows keyboard: the main
    /// one, and the number pad's where it has the same key. Empty for a key Windows has no code
    /// for.
    std::vector<VirtualKey> virtual_keys(std::string_view key)
    {
        auto code = [](int c) { return static_cast<VirtualKey>(c); };
        if (key.size() == 1 && key[0] >= 'A' && key[0] <= 'Z') {
            return { code(key[0]) }; // VK_A to VK_Z
        }
        if (key.size() == 1 && key[0] >= '0' && key[0] <= '9') {
            return { code(key[0]) }; // VK_0 to VK_9
        }
        if (auto n = dd::host::function_key(key)) {
            return { code(VK_F1 + *n - 1) };
        }
        if (key == "=") {
            return { code(VK_OEM_PLUS) };
        }
        if (key == "Plus") {
            return { code(VK_OEM_PLUS), VirtualKey::Add };
        }
        if (key == "Minus") {
            return { code(VK_OEM_MINUS), VirtualKey::Subtract };
        }
        if (key == "'") {
            return { code(VK_OEM_7) };
        }
        if (key == "?") {
            return { code(VK_OEM_2) };
        }
        return { };
    }

    /// Gives `item` `command`'s shortcut on Windows, and shows it as the other platforms write it.
    void add_shortcut(MenuFlyoutItem const& item, const dd::host::Command& command)
    {
        auto keys = command.shortcut_keys(dd::host::App::windows);
        if (!keys) {
            return;
        }
        VirtualKeyModifiers modifiers = VirtualKeyModifiers::None;
        if (keys->primary || keys->ctrl) {
            modifiers |= VirtualKeyModifiers::Control;
        }
        if (keys->shift) {
            modifiers |= VirtualKeyModifiers::Shift;
        }
        if (keys->alt) {
            modifiers |= VirtualKeyModifiers::Menu;
        }
        for (VirtualKey key : virtual_keys(keys->key)) {
            KeyboardAccelerator accelerator;
            accelerator.Key(key);
            accelerator.Modifiers(modifiers);
            item.KeyboardAccelerators().Append(accelerator);
        }
        item.KeyboardAcceleratorTextOverride(
            wide(command.shortcut_text(dd::host::ShortcutStyle::windows)));
    }

    /// "Windows 11 (build 26100)": RtlGetVersion, since GetVersionEx reports what the manifest asks
    /// for.
    std::string windows_version()
    {
        using RtlGetVersionFn = LONG(WINAPI*)(OSVERSIONINFOW*);
        OSVERSIONINFOW info { };
        info.dwOSVersionInfoSize = sizeof(info);
        HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        auto get = ntdll ? reinterpret_cast<RtlGetVersionFn>(GetProcAddress(ntdll, "RtlGetVersion"))
                         : nullptr;
        if (!get || get(&info) != 0) {
            return "Windows";
        }
        // Windows 11 still reports 10.0; its builds start at 22000.
        std::string name = info.dwMajorVersion == 10
            ? (info.dwBuildNumber >= 22000 ? "Windows 11" : "Windows 10")
            : "Windows " + std::to_string(info.dwMajorVersion) + "."
                + std::to_string(info.dwMinorVersion);
        return name + " (build " + std::to_string(info.dwBuildNumber) + ")";
    }

    /// Opens `address` in the browser. When no browser opens, shows it after `why` (Ctrl+C copies a
    /// message box's text).
    void open_address(const std::string& address, const wchar_t* why, HWND owner)
    {
        auto url = wide(address);
        auto result = ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        if (reinterpret_cast<INT_PTR>(result) > 32) {
            return;
        }
        std::wstring text = L"Could not open a web browser. ";
        text += why;
        text += L"\n\n";
        text += url.c_str();
        MessageBoxW(owner, text.c_str(), L"DiaDraw", MB_OK | MB_ICONWARNING);
    }

    /// Opens the issue form for `kind` in the browser, with the app, version and Windows version
    /// filled in.
    void open_feedback(dd::host::FeedbackKind kind, HWND owner)
    {
        open_address(dd::host::feedback_url(kind, { "Windows", windows_version() }),
            L"Open this address to report it:", owner);
    }

    /// Help › About DiaDraw: the name, version, project page, licence and the open-source software
    /// the app ships, with the address of the full list (its Credits page).
    void show_about(HWND owner)
    {
        std::string text = std::string("DiaDraw ") + dd_version() + "\n\n" + dd::host::kSummary
            + "\n\n" + dd::host::kProjectUrl + "\n\n" + dd::host::kCopyright
            + "\nFree software under the " + dd::host::kLicense + ".\n\nOpen-source software:\n";
        for (const auto& credit : dd::host::credits_for("winui")) {
            text += "  " + credit.label() + "\n";
        }
        text += std::string("\nEverything DiaDraw uses, and what for:\n") + dd::host::kCreditsUrl;
        auto wtext = wide(text);
        MessageBoxW(owner, wtext.c_str(), L"About DiaDraw", MB_OK | MB_ICONINFORMATION);
    }

} // namespace

void DocumentWindow::set_grid(dd::host::GridSettings grid)
{
    grid_ = grid;
    grid_item_.IsChecked(grid.visible);
    for (std::size_t i = 0; i < grid_sizes_.size(); ++i) {
        grid_sizes_[i].IsChecked(dd::host::kGridSizes[i] == grid.size);
    }
    canvas_.canvas().set_grid(grid.step());
    canvas_.redraw();
}

void DocumentWindow::set_guides(bool on)
{
    guides_item_.IsChecked(on);
    canvas_.canvas().set_guides(on);
}

UIElement DocumentWindow::build_toolbar()
{
    // What each command of the table (host/commands.hpp) runs here.
    canvas_.add_shape = [this] {
        add_button_.IsChecked(true);
        add_panel_.show(true);
    };
    const std::map<std::string_view, std::function<void()>> runs = {
        { "new", actions_.new_document },
        { "open", actions_.open },
        { "import", actions_.import },
        { "import-without-drawio-properties", actions_.import_without_drawio_properties },
        { "save", [this] { save(); } },
        { "save-as", [this] { save_as(); } },
        { "cloud", [this] { show_cloud(); } },
        { "share", [this] { share_link(); } },
        { "undo", [this] { undo(); } },
        { "redo", [this] { redo(); } },
        { "clear-canvas", [this] { ask_clear_canvas(); } },
        { "rename-element", [this] { ask_rename_element(); } },
        { "add-shape", canvas_.add_shape },
        { "add-port", [this] { ask_add_port(); } },
        { "add-provided-interface", [this] { ask_add_interface(true); } },
        { "add-required-interface", [this] { ask_add_interface(false); } },
        { "switch-interface",
            [this] {
                // A copy of the id: switch_interface_line syncs the text first, and the refresh
                // replaces the selection.
                auto line = dd::host::selected_line(canvas_.canvas().selection());
                if (!line || (!switch_interface_line(*line) && !doc_->is_interface_line(*line))) {
                    flash("Select one line that provides or requires an interface to switch it",
                        true);
                }
            } },
        { "fit",
            [this] {
                std::vector<std::string> elements = canvas_.canvas().selection().elements;
                std::string before = doc_->text();
                apply(doc_->fit(elements), before);
            } },
        { "draw-connectors", [this] { ask_connector_label(); } },
        { "draw-line",
            [this] {
                // A copy of the id: set_connector syncs the text first, and the refresh replaces
                // the selection.
                auto line = dd::host::selected_line(canvas_.canvas().selection());
                if (!line) {
                    return flash("Select one line to draw it as a line again", true);
                }
                set_connector(*line, std::nullopt);
            } },
        { "format", [this] { format_text(); } },
        { "zoom-in", [this] { canvas_.set_zoom(canvas_.zoom() * 1.25); } },
        { "zoom-out", [this] { canvas_.set_zoom(canvas_.zoom() / 1.25); } },
        { "zoom-actual", [this] { canvas_.set_zoom(1); } },
        { "present", [this] { present_diagram(); } },
        { "zoom-fit", [this] { canvas_.zoom_to_fit(); } },
        { "new-view", [this] { ask_new_view(); } },
        { "new-scenario", [this] { ask_new_scenario(); } },
        { "rename-view", [this] { ask_rename_view(); } },
        { "remove-view", [this] { remove_view(); } },
        { "open-inside", [this] { ask_open_inside(); } },
        { "help", [this] { show_help(); } },
        { "report-bug",
            [this] { open_feedback(dd::host::FeedbackKind::Bug, handle_of(window_)); } },
        { "send-feedback",
            [this] { open_feedback(dd::host::FeedbackKind::Feedback, handle_of(window_)); } },
        { "about", [this] { show_about(handle_of(window_)); } },
    };

    // The on-off commands: each item flips its own check mark, and the window decides it.
    grid_item_.Click([this](auto const&, auto const&) {
        set_grid({ grid_.size, !grid_.visible });
        keep_grid_ = !dd::host::write_grid(grid_);
    });
    guides_item_.Click([this](auto const&, auto const&) {
        set_guides(!canvas_.canvas().guides());
        keep_guides_ = !dd::host::write_guides(canvas_.canvas().guides());
    });
    // The window's two sides, as VS Code's side bars.
    for (Side* side : { &text_side_, &panel_side_ }) {
        side->item.IsChecked(true);
        side->item.Click(
            [this, side](auto const&, auto const&) { show_side(*side, !shown(*side)); });
    }
    // Check Notation and Group Statements: remembered in the settings file, as Indent Size is.
    check_notation_item_.Click(
        [this](auto const&, auto const&) { set_check_notation(!check_notation_, true); });
    group_item_.Click([this](auto const&, auto const&) { set_group(!group_, true); });
    const std::map<std::string_view, ToggleMenuFlyoutItem*> toggles = {
        { "text-pane", &text_side_.item },
        { "properties-panel", &panel_side_.item },
        { "grid", &grid_item_ },
        { "guides", &guides_item_ },
        { "check-notation", &check_notation_item_ },
        { "group-statements", &group_item_ },
    };

    // The submenus, filled from the host's lists.
    auto submenu = [this](std::string_view id) -> std::optional<MenuFlyoutSubItem> {
        MenuFlyoutSubItem sub;
        if (id == "examples") {
            for (const auto& e : dd::host::examples()) {
                winrt::hstring label = wide(std::string(e.name));
                sub.Items().Append(menu_item(
                    label.c_str(), [this, name = e.name] { actions_.open_example(name); }));
            }
        } else if (id == "export") {
            for (auto [label, ext] : { std::pair { L"SVG…", "svg" }, { L"PNG…", "png" },
                     { L"PDF…", "pdf" }, { L"draw.io…", "drawio" }, { L"BPMN…", "bpmn" } }) {
                sub.Items().Append(
                    menu_item(label, [this, e = std::string(ext)] { export_as(e); }));
            }
        } else if (id == "grid-size") {
            // WinUI groups radio items across windows on the same UI thread.
            const auto group
                = winrt::hstring(L"grid-size-") + winrt::to_hstring(window_.AppWindow().Id().Value);
            for (int size : dd::host::kGridSizes) {
                RadioMenuFlyoutItem item;
                item.Text(winrt::to_hstring(size));
                item.GroupName(group);
                item.Click([this, size](auto const&, auto const&) {
                    set_grid({ size, true });
                    keep_grid_ = !dd::host::write_grid(grid_);
                });
                sub.Items().Append(item);
                grid_sizes_.push_back(item);
            }
        } else if (id == "indent-size") {
            for (int size : dd::host::kIndentSizes) {
                RadioMenuFlyoutItem item;
                item.Text(winrt::to_hstring(size));
                item.GroupName(L"indent-size");
                item.Click([this, size](auto const&, auto const&) { set_indent_size(size, true); });
                sub.Items().Append(item);
                indent_items_.push_back(item);
            }
        } else if (id == "wrap-properties") {
            for (const auto& choice : dd::host::kWrapChoices) {
                RadioMenuFlyoutItem item;
                item.Text(winrt::to_hstring(choice.label));
                item.GroupName(L"wrap");
                item.Click([this, &choice](auto const&, auto const&) { set_wrap(choice, true); });
                sub.Items().Append(item);
                wrap_items_.push_back(item);
            }
        } else {
            return std::nullopt;
        }
        return sub;
    };

    // Adds `command` to `items` as Windows shows it; `remove_view` gets Remove View's item.
    auto add
        = [&](winrt::Windows::Foundation::Collections::IVector<MenuFlyoutItemBase> const& items,
              const dd::host::Command& command, MenuFlyoutItem& remove_view) {
              winrt::hstring label = wide(command.label);
              winrt::hstring tip = wide(command.tip);
              MenuFlyoutItemBase added { nullptr };
              switch (command.kind) {
              case dd::host::CommandKind::run: {
                  auto run = runs.find(command.id);
                  if (run == runs.end()) {
                      return missing_commands_.push_back(command.id);
                  }
                  MenuFlyoutItem item = menu_item(label.c_str(), run->second);
                  // The text box undoes and redoes itself (window.cpp), so these two only name
                  // their keys.
                  // Shift+A is scoped to the canvas so labels and source can still type A.
                  if (command.id == "undo" || command.id == "redo" || command.id == "add-shape") {
                      item.KeyboardAcceleratorTextOverride(
                          wide(command.shortcut_text(dd::host::ShortcutStyle::windows)));
                  } else {
                      add_shortcut(item, command);
                  }
                  if (command.id == "remove-view") {
                      remove_view = item;
                  }
                  added = item;
                  break;
              }
              case dd::host::CommandKind::toggle: {
                  auto toggle = toggles.find(command.id);
                  if (toggle == toggles.end()) {
                      return missing_commands_.push_back(command.id);
                  }
                  ToggleMenuFlyoutItem& item = *toggle->second;
                  item.Text(label);
                  add_shortcut(item, command);
                  added = item;
                  break;
              }
              case dd::host::CommandKind::submenu: {
                  auto sub = submenu(command.id);
                  if (!sub) {
                      return missing_commands_.push_back(command.id);
                  }
                  sub->Text(label);
                  added = *sub;
                  break;
              }
              case dd::host::CommandKind::inline_list: {
                  if (command.id != "help-pages") {
                      return missing_commands_.push_back(command.id);
                  }
                  // Help's pages on the website (host/help_pages.hpp), in the browser.
                  for (const auto& page : dd::host::kHelpPages) {
                      auto title = wide(std::string(page.title));
                      auto item = menu_item(title.c_str(), [this, url = page.url()] {
                          open_address(url, L"Open this address to read it:", handle_of(window_));
                      });
                      ToolTipService::SetToolTip(
                          item, winrt::box_value(wide(std::string(page.about))));
                      items.Append(item);
                  }
                  return;
              }
              }
              if (!tip.empty()) {
                  ToolTipService::SetToolTip(added, winrt::box_value(tip));
              }
              items.Append(added);
          };

    // The menus, from the table; Windows adds Delete beside Undo and Redo, and Close and Quit at
    // the end of the menu with Save (File).
    const dd::host::CommandMenu* file_menu = dd::host::command_menu_of("save");
    if (!file_menu) {
        missing_commands_.push_back("save (the menu for Close and Quit)");
    }
    MenuBar menu;
    for (const auto& m : dd::host::command_menus()) {
        MenuBarItem bar;
        bar.Title(wide(m.title));
        for (const auto& group : m.groups) {
            bool first = true;
            for (const auto& command : group.commands) {
                if (!command.available_in(dd::host::App::windows)) {
                    continue;
                }
                if (first && bar.Items().Size() > 0) {
                    bar.Items().Append(MenuFlyoutSeparator());
                }
                first = false;
                add(bar.Items(), command, remove_view_item_);
                if (command.id == "redo") {
                    bar.Items().Append(
                        menu_item(L"Delete", [this] { canvas_.delete_selection(); }));
                }
            }
        }
        if (&m == file_menu) {
            bar.Items().Append(MenuFlyoutSeparator());
            bar.Items().Append(menu_item(L"Close", [this] { window_.Close(); }, VirtualKey::W));
            bar.Items().Append(menu_item(L"Quit", actions_.quit, VirtualKey::Q));
        }
        menu.Items().Append(bar);
    }
    set_grid(dd::host::read_grid());
    set_guides(dd::host::read_guides());
    set_indent_size(dd::host::read_indent_size(), false);
    set_wrap(dd::host::read_wrap(), false);
    set_check_notation(dd::host::read_check_notation(), false);
    set_group(dd::host::read_group(), false);

    views_.MinWidth(180);
    set_automation_id(views_, dd::host::automation_id::kViews);
    views_.SelectionChanged([this](auto const&, auto const&) {
        if (updating_views_) {
            return;
        }
        int i = views_.SelectedIndex();
        if (i >= 0 && i < static_cast<int>(doc_->views().size())) {
            doc_->choose_view(doc_->views()[i]);
            refresh();
        }
    });
    // Beside the picker: the View menu's group that adds, renames and removes views. Commands that
    // run only: a switch's item or a submenu's radio items can be in one menu alone.
    MenuFlyout view_actions;
    if (const auto* group = dd::host::command_group_of(kViewMenuCommand)) {
        for (const auto& command : group->commands) {
            if (command.available_in(dd::host::App::windows)
                && command.kind == dd::host::CommandKind::run) {
                add(view_actions.Items(), command, remove_view_button_item_);
            }
        }
    }
    if (view_actions.Items().Size() == 0) {
        missing_commands_.push_back(std::string(kViewMenuCommand) + " (the view menu's group)");
    }
    DropDownButton view_button;
    view_button.Content(winrt::box_value(L"\u22EF")); // ⋯
    view_button.Flyout(view_actions);
    ToolTipService::SetToolTip(view_button,
        winrt::box_value(L"Add, rename or remove views, or open what an element holds"));
    // Add: shows the panel of kinds beside the canvas, where clicking one adds an element of it.
    add_button_.Content(winrt::box_value(L"Add"));
    set_automation_id(add_button_, dd::host::automation_id::kAdd);
    ToolTipService::SetToolTip(
        add_button_, winrt::box_value(L"Show the kinds of element to add, with their pictures"));
    add_button_.Click([this](auto const&, auto const&) {
        auto checked = add_button_.IsChecked();
        add_panel_.show(checked && checked.Value());
    });

    StackPanel bar;
    bar.Orientation(Orientation::Horizontal);
    bar.Spacing(8);
    bar.Padding(ThicknessHelper::FromLengths(4, 2, 8, 2));
    bar.Children().Append(menu);
    bar.Children().Append(views_);
    bar.Children().Append(view_button);
    bar.Children().Append(add_button_);

    // Give Feedback: always in sight and one click away, at the right end of the toolbar.
    Button feedback;
    feedback.Content(winrt::box_value(L"Give Feedback"));
    // The accent colour, from the XAML controls' resources the app merges in (main.cpp).
    // Named in full: dd::Style (model.hpp) hides the XAML Style the using-directive brings in.
    if (auto accent
        = Application::Current().Resources().TryLookup(winrt::box_value(L"AccentButtonStyle"))) {
        if (auto style = accent.try_as<winrt::Microsoft::UI::Xaml::Style>()) {
            feedback.Style(style);
        }
    }
    feedback.Click([this](auto const&, auto const&) {
        open_feedback(dd::host::FeedbackKind::Feedback, handle_of(window_));
    });
    ToolTipService::SetToolTip(feedback,
        winrt::box_value(
            L"Send an idea, a wish or anything that could be easier (opens a form on GitHub)"));
    feedback.VerticalAlignment(VerticalAlignment::Center);

    // Help: what the canvas does with the mouse and the keyboard, beside Give Feedback.
    Button help_button; // `help` is the Help menu above, in the same scope
    help_button.Content(winrt::box_value(L"Help"));
    help_button.Click([this](auto const&, auto const&) { show_help(); });
    ToolTipService::SetToolTip(
        help_button, winrt::box_value(L"What the canvas does with the mouse and the keyboard"));
    help_button.VerticalAlignment(VerticalAlignment::Center);
    StackPanel end;
    end.Orientation(Orientation::Horizontal);
    end.Spacing(8);
    end.Children().Append(help_button);
    end.Children().Append(feedback);

    Grid toolbar;
    ColumnDefinition left, right;
    left.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    right.Width(GridLengthHelper::Auto());
    toolbar.ColumnDefinitions().Append(left);
    toolbar.ColumnDefinitions().Append(right);
    toolbar.Padding(ThicknessHelper::FromLengths(0, 0, 8, 0));
    Grid::SetColumn(bar, 0);
    Grid::SetColumn(end, 1);
    toolbar.Children().Append(bar);
    toolbar.Children().Append(end);
    return toolbar;
}

} // namespace dd::winui
