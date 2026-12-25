#include "host/commands.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <optional>
#include <set>
#include <utility>

#include "ascii.hpp"
#include "commands_data.hpp"
#include "diadraw/base/text.hpp"

namespace dd::host {

using detail::take;
using detail::trim_ascii;

namespace {

    constexpr std::array<std::pair<std::string_view, CommandKind>, 4> kKinds = { {
        { "do", CommandKind::run },
        { "switch", CommandKind::toggle },
        { "menu", CommandKind::submenu },
        { "items", CommandKind::inline_list },
    } };

    constexpr std::array<std::pair<std::string_view, CommandWhen>, 5> kWhens = { {
        { "always", CommandWhen::always },
        { "one-element", CommandWhen::one_element },
        { "elements", CommandWhen::elements },
        { "one-line", CommandWhen::one_line },
        { "views", CommandWhen::views },
    } };

    constexpr std::array<std::pair<std::string_view, App>, 4> kApps = { {
        { "mac", App::mac },
        { "gtk", App::gtk },
        { "windows", App::windows },
        { "web", App::web },
    } };

    template <typename T, std::size_t N>
    std::optional<T> lookup(
        const std::array<std::pair<std::string_view, T>, N>& table, std::string_view name)
    {
        for (const auto& [key, value] : table) {
            if (key == name) {
                return value;
            }
        }
        return std::nullopt;
    }

    std::optional<AppSet> parse_apps(std::string_view field)
    {
        if (field == "all") {
            return kAllApps;
        }
        AppSet apps = 0;
        while (!field.empty()) {
            auto app = lookup(kApps, trim_ascii(take(field, ',')));
            if (!app) {
                return std::nullopt;
            }
            apps |= static_cast<AppSet>(*app);
        }
        return apps == 0 ? std::nullopt : std::optional<AppSet>(apps);
    }

    constexpr std::array<std::string_view, 4> kModifiers = { "Primary", "Shift", "Alt", "Ctrl" };
    constexpr std::array<std::string_view, 5> kNamedKeys = { "=", "'", "Plus", "Minus", "?" };

    bool valid_key(std::string_view key)
    {
        if (key.size() == 1
            && ((key[0] >= 'A' && key[0] <= 'Z') || (key[0] >= '0' && key[0] <= '9'))) {
            return true;
        }
        if (std::ranges::find(kNamedKeys, key) != kNamedKeys.end()) {
            return true;
        }
        return function_key(key).has_value();
    }

    /// Whether `shortcut` is `-` (none) or modifiers and one key joined by `+`. `Plus` names the
    /// key, so a `+` never stands for itself.
    bool valid_shortcut(std::string_view shortcut)
    {
        if (shortcut == "-") {
            return true;
        }
        if (shortcut.empty()) {
            return false;
        }
        while (true) {
            std::string_view part = take(shortcut, '+');
            if (shortcut.empty()) {
                return valid_key(part);
            }
            if (std::ranges::find(kModifiers, part) == kModifiers.end()) {
                return false;
            }
        }
    }

    /// The shortcut field's parts: the shortcut (empty for none), and the Mac's and Windows's
    /// (empty when the same, `-` for none there).
    struct Shortcuts {
        std::string all, mac, windows;
    };

    /// The shortcut field: the shortcut, then ` | mac <keys>` and ` | windows <keys>` for the apps
    /// whose own differs, each at most once; `-` there leaves that app without one.
    std::optional<Shortcuts> parse_shortcut(std::string_view field)
    {
        constexpr std::string_view kSeparator = " | ";
        Shortcuts out;
        auto bar = field.find(kSeparator);
        std::string_view first = trim_ascii(field.substr(0, bar));
        if (!valid_shortcut(first)) {
            return std::nullopt;
        }
        out.all = first == "-" ? "" : first;
        while (bar != std::string_view::npos) {
            field = field.substr(bar + kSeparator.size());
            bar = field.find(kSeparator);
            std::string_view part = trim_ascii(field.substr(0, bar));
            std::string_view app = take(part, ' ');
            part = trim_ascii(part);
            std::string* own = app == "mac" ? &out.mac : app == "windows" ? &out.windows : nullptr;
            // A known app, once, with keys of its own: `-` (none there) only where the others have
            // one.
            if (!own || !own->empty() || !valid_shortcut(part)
                || (part == "-" && out.all.empty())) {
                return std::nullopt;
            }
            *own = part;
        }
        return out;
    }

    std::optional<Command> parse_line(std::string_view line)
    {
        if (std::count(line.begin(), line.end(), '\t') != 6) {
            return std::nullopt;
        }
        std::array<std::string_view, 7> fields;
        for (auto& field : fields) {
            field = trim_ascii(take(line, '\t'));
        }
        const auto& [id, kind, label, shortcut, when, apps, tip] = fields;
        // The line was trimmed, so the first and last fields are never empty; the label can be.
        if (label.empty()) {
            return std::nullopt;
        }
        auto k = lookup(kKinds, kind);
        auto w = lookup(kWhens, when);
        auto a = parse_apps(apps);
        auto s = parse_shortcut(shortcut);
        if (!k || !w || !a || !s) {
            return std::nullopt;
        }
        return Command { std::string(id), *k, std::string(label), std::move(s->all),
            std::move(s->mac), std::move(s->windows), *w, *a,
            tip == "-" ? std::string() : std::string(tip) };
    }

    void drop_empty(std::vector<CommandMenu>& menus)
    {
        for (auto& menu : menus) {
            std::erase_if(menu.groups, [](const CommandGroup& g) { return g.commands.empty(); });
        }
        std::erase_if(menus, [](const CommandMenu& m) { return m.groups.empty(); });
    }

} // namespace

std::vector<CommandMenu> parse_commands(std::string_view text)
{
    std::vector<CommandMenu> menus;
    std::set<std::string, std::less<>> ids;
    while (!text.empty()) {
        std::string_view line = trim_ascii(take(text, '\n'));
        if (line.empty() || line.starts_with("//")) {
            continue;
        }
        if (line.starts_with('#')) {
            std::string_view title = trim_ascii(line.substr(1));
            if (!title.empty()) {
                menus.push_back({ std::string(title), { CommandGroup { } } });
            }
            continue;
        }
        if (menus.empty()) {
            continue;
        }
        if (line == "---") {
            menus.back().groups.emplace_back();
            continue;
        }
        auto command = parse_line(line);
        if (!command || !ids.insert(command->id).second) {
            continue;
        }
        menus.back().groups.back().commands.push_back(std::move(*command));
    }
    drop_empty(menus);
    return menus;
}

const std::vector<CommandMenu>& command_menus()
{
    static const std::vector<CommandMenu> menus = parse_commands(detail::commands_text);
    return menus;
}

std::optional<int> function_key(std::string_view key)
{
    // F1 to F12, without a leading 0 (GTK would not read `F01`).
    if (key.size() < 2 || key.size() > 3 || key[0] != 'F' || key[1] == '0') {
        return std::nullopt;
    }
    int n = 0;
    for (char c : key.substr(1)) {
        if (c < '0' || c > '9') {
            return std::nullopt;
        }
        n = n * 10 + (c - '0');
    }
    if (n < 1 || n > 12) {
        return std::nullopt;
    }
    return n;
}

namespace {

    /// Where the command `id` is in the menus: its menu, group and itself, all null when it is
    /// nowhere.
    struct CommandPlace {
        const CommandMenu* menu = nullptr;
        const CommandGroup* group = nullptr;
        const Command* command = nullptr;
    };

    CommandPlace locate(std::string_view id)
    {
        for (const auto& menu : command_menus()) {
            for (const auto& group : menu.groups) {
                for (const auto& command : group.commands) {
                    if (command.id == id) {
                        return { &menu, &group, &command };
                    }
                }
            }
        }
        return { };
    }

} // namespace

const Command* find_command(std::string_view id) { return locate(id).command; }

bool matches_add_shape(App app, const ShortcutKeys& pressed)
{
    static const auto* command = find_command("add-shape");
    if (!command || !command->available_in(app) || pressed.key.size() != 1) {
        return false;
    }
    static const auto mac = command->shortcut_keys(App::mac);
    static const auto windows = command->shortcut_keys(App::windows);
    const auto& keys = app == App::mac ? mac : windows;
    if (!keys || keys->key.size() != 1 || keys->shift != pressed.shift || keys->alt != pressed.alt
        || ascii_lower(keys->key[0]) != ascii_lower(pressed.key[0])) {
        return false;
    }
    if (app == App::mac) {
        return keys->primary == pressed.primary && keys->ctrl == pressed.ctrl;
    }
    return app == App::windows && !pressed.primary && (keys->primary || keys->ctrl) == pressed.ctrl;
}

const CommandGroup* command_group_of(std::string_view id) { return locate(id).group; }

const CommandMenu* command_menu_of(std::string_view id) { return locate(id).menu; }

bool command_enabled(CommandWhen when, const CommandState& state)
{
    switch (when) {
    case CommandWhen::always:
        return true;
    case CommandWhen::one_element:
        return (state.elements == 1 && state.lines == 0)
            || (state.elements == 0 && state.element_at_cursor);
    case CommandWhen::elements:
        return state.elements > 0;
    case CommandWhen::one_line:
        return state.lines == 1 && state.elements == 0;
    case CommandWhen::views:
        return state.views > 1;
    }
    return false;
}

std::optional<ShortcutKeys> Command::shortcut_keys(App app) const
{
    std::string_view written = shortcut;
    if (app == App::mac && !mac_shortcut.empty()) {
        written = mac_shortcut;
    }
    if (app == App::windows && !windows_shortcut.empty()) {
        written = windows_shortcut;
    }
    if (written.empty() || written == "-") {
        return std::nullopt;
    }
    ShortcutKeys keys;
    while (!written.empty()) {
        std::string_view part = take(written, '+');
        if (written.empty()) {
            keys.key = part;
        } else if (part == "Primary") {
            keys.primary = true;
        } else if (part == "Shift") {
            keys.shift = true;
        } else if (part == "Alt") {
            keys.alt = true;
        } else if (part == "Ctrl") {
            keys.ctrl = true;
        }
    }
    return keys;
}

std::string Command::shortcut_text(ShortcutStyle style) const
{
    const App app = style == ShortcutStyle::mac ? App::mac
        : style == ShortcutStyle::windows       ? App::windows
                                                : App::gtk;
    auto keys = shortcut_keys(app);
    if (!keys) {
        return { };
    }
    const auto& [primary, shift, alt, ctrl, key] = *keys;
    std::string out;
    switch (style) {
    case ShortcutStyle::mac: {
        // The order macOS's menus show: ⌃⌥⇧⌘.
        if (ctrl) {
            out += "⌃";
        }
        if (alt) {
            out += "⌥";
        }
        if (shift) {
            out += "⇧";
        }
        if (primary) {
            out += "⌘";
        }
        out += key == "Plus" ? "+" : key == "Minus" ? "−" : key;
        break;
    }
    case ShortcutStyle::windows: {
        if (primary || ctrl) {
            out += "Ctrl+";
        }
        if (shift) {
            out += "Shift+";
        }
        if (alt) {
            out += "Alt+";
        }
        out += key == "Plus" ? "+" : key == "Minus" ? "-" : key;
        break;
    }
    case ShortcutStyle::gtk: {
        if (primary) {
            out += "<Primary>";
        }
        if (ctrl) {
            out += "<Control>";
        }
        if (shift) {
            out += "<Shift>";
        }
        if (alt) {
            out += "<Alt>";
        }
        if (key == "=") {
            out += "equal";
        } else if (key == "'") {
            out += "apostrophe";
        } else if (key == "?") {
            out += "question";
        } else if (key == "Plus") {
            out += "plus";
        } else if (key == "Minus") {
            out += "minus";
        } else if (key.size() == 1) {
            out += ascii_lower(key[0]); // a letter or a digit
        } else {
            out += key;
        }
        break;
    }
    }
    return out;
}

std::string sentence_case(std::string_view label)
{
    std::string out;
    out.reserve(label.size());
    bool first = true;
    while (!label.empty()) {
        std::string_view word = take(label, ' ');
        if (!first) {
            out += ' ';
        }
        // A word in Title Case (a capital, then only small letters and punctuation) loses its
        // capital; a name with another capital (DiaDraw) or in capitals (SVG) keeps them.
        bool title = !first && !word.empty() && word[0] >= 'A' && word[0] <= 'Z'
            && std::none_of(
                word.begin() + 1, word.end(), [](char c) { return c >= 'A' && c <= 'Z'; });
        out += word;
        if (title) {
            out[out.size() - word.size()] = ascii_lower(word[0]);
        }
        first = false;
    }
    return out;
}

} // namespace dd::host
