#pragma once

// The commands of every app's menus, described once: their names, menus, shortcuts and when they
// can run, from src/host/data/commands.txt (compiled into the core). Each app is to draw its menus
// from this list and map each id to its handler; the web app reads the same file (commands.ts)
// (docs/decisions/menus-and-commands-are-described-once.md).

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dd::host {

/// What choosing the command does.
enum class CommandKind {
    run, ///< runs it
    toggle, ///< turns something on or off; the menu ticks it while on
    submenu, ///< opens a submenu that the app fills from the host's list for it
    inline_list, ///< puts that list's entries in the menu itself
};

/// When the command can run; the app disables it otherwise.
enum class CommandWhen {
    always,
    one_element, ///< one element selected, or the text cursor on its name
    elements, ///< at least one element selected
    one_line, ///< one line selected
    views, ///< more than one view
};

/// The apps, one bit each.
enum class App : std::uint8_t {
    mac = 1,
    gtk = 2,
    windows = 4,
    web = 8,
};

/// A set of apps: App bits or-ed together.
using AppSet = std::uint8_t;
inline constexpr AppSet kAllApps = static_cast<AppSet>(App::mac) | static_cast<AppSet>(App::gtk)
    | static_cast<AppSet>(App::windows) | static_cast<AppSet>(App::web);

/// A shortcut's keys: the modifiers held and the key pressed.
struct ShortcutKeys {
    bool primary = false; ///< ⌘ on a Mac, Ctrl elsewhere
    bool shift = false;
    bool alt = false; ///< ⌥ on a Mac
    bool ctrl = false; ///< the Control key, on a Mac too
    std::string key; ///< `Z`, `0`, `F2`, `=`, `'`, `Plus`, `Minus` or `?`
    bool operator==(const ShortcutKeys&) const = default;
};

/// How a shortcut is written for the people who press it.
enum class ShortcutStyle {
    mac, ///< `⇧⌘Z`, from the Mac's shortcut when it has its own
    windows, ///< `Ctrl+Shift+Z`, from Windows's shortcut when it has its own
    gtk, ///< `<Primary><Shift>z`, the accelerator GTK parses
};

/// One command of the menus.
struct Command {
    std::string id; ///< `add-port`: the name each app maps to a handler, and `action.<id>`
    CommandKind kind = CommandKind::run;
    std::string label; ///< `Add Port`, in Title Case
    std::string shortcut; ///< `Primary+Shift+Z`, or empty for none
    std::string mac_shortcut; ///< the Mac's when it differs (`Primary+?`, `-` for none), else empty
    std::string
        windows_shortcut; ///< Windows's when it differs (`Primary+Y`, `-` for none), else empty
    CommandWhen when = CommandWhen::always;
    AppSet apps = kAllApps; ///< the apps that have it today
    std::string tip; ///< the tooltip, or empty
    bool operator==(const Command&) const = default;

    /// Whether `app` has this today.
    [[nodiscard]] constexpr bool available_in(App app) const
    {
        return (apps & static_cast<AppSet>(app)) != 0;
    }
    /// Its shortcut in `app` (the app's own when it has one), or nothing when it has none.
    [[nodiscard]] std::optional<ShortcutKeys> shortcut_keys(App app) const;
    /// Its shortcut in `style`, or empty when it has none there.
    [[nodiscard]] std::string shortcut_text(ShortcutStyle style) const;
};

/// A run of commands between separators.
struct CommandGroup {
    std::vector<Command> commands;
    bool operator==(const CommandGroup&) const = default;
};

/// A menu: its title and its groups, in order.
struct CommandMenu {
    std::string title; ///< `Edit`
    std::vector<CommandGroup> groups;
    bool operator==(const CommandMenu&) const = default;
};

/// Reads the file's format: `# Menu` starts a menu, `---` a group, and every other line is
/// `id<TAB>kind<TAB>label<TAB>shortcut<TAB>when<TAB>apps<TAB>tip`. Blank lines, `//` comments,
/// malformed lines (a field missing or unknown, a duplicate id) and empty groups and menus are
/// skipped.
[[nodiscard]] std::vector<CommandMenu> parse_commands(std::string_view text);

/// The built-in menus, read once from the file compiled into the core.
[[nodiscard]] const std::vector<CommandMenu>& command_menus();

/// The command `id` in the built-in menus, or null.
[[nodiscard]] const Command* find_command(std::string_view id);

/// Match a printable Add Shape shortcut only when the canvas has focus. On Windows,
/// Control is the primary modifier and Windows keys are reserved for the system.
[[nodiscard]] bool matches_add_shape(App app, const ShortcutKeys& pressed);

/// The group of the menus that holds the command `id` (the menu beside the native apps' view
/// picker shows the one with `new-view`), or null when no command has that id.
[[nodiscard]] const CommandGroup* command_group_of(std::string_view id);

/// The menu that holds the command `id` (the WinUI app adds Close and Quit to the one with
/// `save`), or null when no command has that id.
[[nodiscard]] const CommandMenu* command_menu_of(std::string_view id);

/// What the app knows when it enables its menu items.
struct CommandState {
    int elements = 0; ///< elements selected
    int lines = 0; ///< lines selected
    bool element_at_cursor = false; ///< the text cursor is on an element's name
    int views = 1; ///< views in the model
};

/// Whether `when` holds in `state`.
[[nodiscard]] bool command_enabled(CommandWhen when, const CommandState& state);

/// The number of the function key `key` names, F1 to F12 written without a leading 0 (`F2` is 2),
/// or nothing for any other key.
[[nodiscard]] std::optional<int> function_key(std::string_view key);

/// `label` in sentence case, as the web app shows it: each word after the first that is in Title
/// Case (a capital, then no other) starts with a small letter instead. Words with no capital
/// (`draw.io`) or more than one (`DiaDraw`, `SVG`) stay; a one-capital name such as `Mermaid`
/// would not, so labels avoid them.
[[nodiscard]] std::string sentence_case(std::string_view label);

} // namespace dd::host
