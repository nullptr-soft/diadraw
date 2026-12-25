#pragma once

// The person's preferences that belong to no document, for the GTK and Windows apps: a small
// `key=value` file per user. (The macOS app keeps the same keys in its user defaults, and the web
// app in the browser.)

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include "diadraw/dsl/format.hpp"

namespace dd::host {

/// `$XDG_CONFIG_HOME/diadraw/settings.ini`, else `~/.config/diadraw/settings.ini`; on Windows
/// `%APPDATA%\DiaDraw\settings.ini`. Empty when none of those variables is set.
[[nodiscard]] std::filesystem::path settings_file();

/// One setting from a settings file; nullopt when the file or the key is missing.
[[nodiscard]] std::optional<std::string> read_setting(
    const std::filesystem::path& file, std::string_view key);
/// Sets one setting, keeping the others, and creates the file and its folder when needed. False
/// when it cannot be written; the app keeps the value for this run.
bool write_setting(const std::filesystem::path& file, std::string_view key, std::string_view value);

/// Choosing a spacing shows the grid. Hiding it keeps the spacing for the next toggle.
inline constexpr int kGridSizes[] = { 5, 10, 20, 40 };
struct GridSettings {
    int size = 10;
    bool visible = false;
    double custom_step = 0; ///< Script-only spacing outside the menu, never persisted.
    [[nodiscard]] double step() const
    {
        return visible ? (custom_step > 0 ? custom_step : size) : 0;
    }

    /// Keep the last menu size when a script hides the grid or asks for a custom step.
    [[nodiscard]] GridSettings for_step(double spacing) const
    {
        for (int choice : kGridSizes) {
            if (spacing == choice) {
                return { choice, true };
            }
        }
        return { size, spacing > 0, spacing };
    }
};
[[nodiscard]] GridSettings read_grid(const std::filesystem::path& file = settings_file());
bool write_grid(GridSettings grid, const std::filesystem::path& file = settings_file());
[[nodiscard]] bool read_guides(const std::filesystem::path& file = settings_file());
bool write_guides(bool on, const std::filesystem::path& file = settings_file());

/// Format Document's indent size (`format.indent`), 1 to 8; dsl::kDefaultIndentSize when it is not
/// set or not valid.
[[nodiscard]] int read_indent_size(const std::filesystem::path& file = settings_file());
bool write_indent_size(int size, const std::filesystem::path& file = settings_file());

/// The sizes every native app's Indent Size menu offers (the web app's too).
inline constexpr int kIndentSizes[] = { 2, 3, 4, 8 };

/// One choice of Format Document's Wrap Properties menu: whether properties go on lines of their
/// own (dsl::Wrap). The web app offers the same ones (src/apps/web/src/format-settings.ts).
struct WrapChoice {
    std::string_view key; ///< what the settings file keeps (`format.wrap`)
    std::string_view label; ///< what the menu shows
    dsl::Wrap wrap = dsl::Wrap::Never;
    int max_width = dsl::kDefaultMaxWidth;
};
inline constexpr WrapChoice kWrapChoices[] = {
    { "never", "Never", dsl::Wrap::Never, dsl::kDefaultMaxWidth },
    { "80", "Longer Than 80", dsl::Wrap::Long, 80 },
    { "100", "Longer Than 100", dsl::Wrap::Long, 100 },
    { "120", "Longer Than 120", dsl::Wrap::Long, 120 },
    { "always", "Always", dsl::Wrap::Always, dsl::kDefaultMaxWidth },
};

/// The choice whose key is `key`, or nullptr.
[[nodiscard]] const WrapChoice* find_wrap(std::string_view key);
/// Format Document's Wrap Properties choice (`format.wrap`): one of kWrapChoices, the first
/// (Never) when it is not set or not valid.
[[nodiscard]] const WrapChoice& read_wrap(const std::filesystem::path& file = settings_file());
bool write_wrap(const WrapChoice& choice, const std::filesystem::path& file = settings_file());
/// Check Notation (`check.notation`): whether the text's diagnostics include the notation check's
/// warnings (editor::Session::set_check_notation). Off when it is not set or not `true`.
[[nodiscard]] bool read_check_notation(const std::filesystem::path& file = settings_file());
bool write_check_notation(bool on, const std::filesystem::path& file = settings_file());

/// Format Document's Group Statements switch (`format.group`, `true` or `false`): whether it puts
/// a model block's element declarations before its relationships (dsl::FormatOptions::group).
/// Off when it is not set or not valid.
[[nodiscard]] bool read_group(const std::filesystem::path& file = settings_file());
bool write_group(bool group, const std::filesystem::path& file = settings_file());
/// The options Format Document runs with.
[[nodiscard]] inline dsl::FormatOptions format_options(
    int indent_size, const WrapChoice& wrap, bool group = false)
{
    return dsl::FormatOptions { indent_size, wrap.wrap, wrap.max_width, group };
}

} // namespace dd::host
