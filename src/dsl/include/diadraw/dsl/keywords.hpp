#pragma once

// The words that start the language's statements, in one place: the parser reads statements by
// them, and completion offers them. A word added here is both parsed (once the parser has a
// production for it: Complete.TheParserReadsEveryStepKeywordAsItsStep checks the steps') and
// offered, so the two cannot drift apart.

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>

namespace dd::dsl {

/// The words that start a top-level statement.
inline constexpr std::array<std::string_view, 6> kTopLevelKeywords{"use", "model", "view", "theme", "style", "kind"};

/// The words that start a view's statements.
inline constexpr std::array<std::string_view, 17> kViewKeywords{
    "align", "autonumber", "box",   "connector", "exclude", "include", "layout", "legend", "notation",
    "note",  "order",      "pin",   "rotate",    "route",   "size",    "text",   "theme"};

/// The words that start a scenario's steps besides a message and a frame's operator
/// (kFrameKindNames, in the model).
inline constexpr std::array<std::string_view, 12> kStepKeywords{
    "activate", "continuation", "coregion", "deactivate", "delay", "destroy",
    "divider",  "duration",     "invariant", "note",      "ref",   "time"};

/// Whether `word` is one of `words`.
template <std::size_t N>
[[nodiscard]] constexpr bool is_one_of(const std::array<std::string_view, N>& words, std::string_view word) {
  return std::ranges::find(words, word) != words.end();
}

}  // namespace dd::dsl
