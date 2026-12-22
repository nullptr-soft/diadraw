#pragma once

// The text of data/commands.txt, which CMake writes into commands_data.cpp (from
// commands_data.cpp.in). Not part of the host's interface.

#include <string_view>

namespace dd::host::detail {
extern const std::string_view commands_text;
}  // namespace dd::host::detail
