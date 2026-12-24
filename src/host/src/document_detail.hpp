#pragma once

// What the Document's sources (document.cpp, fields.cpp, add_choices.cpp) share. Private to them.

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/model/model.hpp"

namespace dd::host::detail {

/// `s` without the ASCII blanks around it, as a string of its own.
[[nodiscard]] std::string trimmed(std::string_view s);

/// `s` trimmed, or nothing when that leaves it empty.
[[nodiscard]] std::optional<std::string> optional_text(std::string_view s);

/// Splits on `separator`, trimming each part and dropping empty ones.
[[nodiscard]] std::vector<std::string> split_trimmed(std::string_view s, char separator);

/// One `name value` clause per line, as Printer::fact writes it without a model: a text in quotes,
/// an element by its full id.
[[nodiscard]] std::string facts_text(const Facts& facts);

/// A built-in library whose kinds Add offers, under its group's name. A new `use` of it is
/// library::new_library_use's.
struct AddLibrary {
    std::string_view name;
    std::string_view group;
};

[[nodiscard]] const AddLibrary* add_library(std::string_view name);

} // namespace dd::host::detail
