#pragma once

#include <string_view>

namespace dd::dsl {

/// What ends the lines of `src`, by its first one: `\r\n` or `\n`.
[[nodiscard]] inline std::string_view line_break(std::string_view src)
{
    const auto i = src.find('\n');
    return i != std::string_view::npos && i > 0 && src[i - 1] == '\r' ? "\r\n" : "\n";
}

} // namespace dd::dsl
