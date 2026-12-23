#pragma once

// Text helpers shared by the host's sources (not part of its interface).

#include <string>
#include <string_view>
#include <utility>

namespace dd::host::detail {

/// `s` without ASCII blanks (space, tab, CR, LF) at either end. Unlike dd::trim it leaves other
/// white space, so the rules match the web app's (field-editors.ts, swatches.ts).
[[nodiscard]] inline std::string_view trim_ascii(std::string_view s)
{
    auto blank = [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
    while (!s.empty() && blank(s.front())) {
        s.remove_prefix(1);
    }
    while (!s.empty() && blank(s.back())) {
        s.remove_suffix(1);
    }
    return s;
}

/// The next field of `s` up to `sep` (the rest when there is none), taken off `s`.
[[nodiscard]] inline std::string_view take(std::string_view& s, char sep)
{
    auto end = s.find(sep);
    std::string_view field = s.substr(0, end);
    s = end == std::string_view::npos ? std::string_view() : s.substr(end + 1);
    return field;
}

/// A Facts field line (`trigger message`) as the fact it states and its value, both trimmed
/// (trim_ascii); the value is empty when the line has none, and both are for a blank line.
[[nodiscard]] inline std::pair<std::string_view, std::string_view> fact_line(std::string_view line)
{
    line = trim_ascii(line);
    const auto blank = line.find_first_of(" \t");
    if (blank == std::string_view::npos) {
        return { line, { } };
    }
    return { line.substr(0, blank), trim_ascii(line.substr(blank + 1)) };
}

/// A sentence as a list writes it after `owner: ` or `Rules, `: its first letter in lower case.
[[nodiscard]] inline std::string lower_first(std::string s)
{
    if (!s.empty() && s[0] >= 'A' && s[0] <= 'Z') {
        s[0] = static_cast<char>(s[0] - 'A' + 'a');
    }
    return s;
}

} // namespace dd::host::detail
