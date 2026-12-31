#pragma once

// The HTML label code of the draw.io import (drawio_labels.cpp) that the import itself uses beyond
// what diadraw/io/drawio.hpp declares: the fontStyle bits of a label's text, line by line.

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/io/drawio.hpp"

namespace dd::io::drawio_labels {

/// A code point of a label in its fontStyle bits.
struct StyledChar {
    std::string text; // UTF-8
    int bits;
};

using StyledLine = std::vector<StyledChar>;

/// The position of the fontStyle bit a tag's element sets: 0 (bold, 1) for `<b>` and `<strong>`, 1
/// (italic, 2) for `<i>` and `<em>`, 2 (underline, 4) for `<u>`, 3 (strike-through, 8) for `<s>`,
/// `<strike>` and `<del>`; -1 for any other.
[[nodiscard]] int font_bit(std::string_view name);

/// Whether `text` holds `part`, ignoring ASCII case.
[[nodiscard]] bool contains_icase(std::string_view text, std::string_view part);

/// The lines of `html` as html_to_text lays them out (collapsed and trimmed, at most one blank line
/// in a row, none at either end), each code point with `base` and the bits of the font elements
/// open around it (and of their inline CSS). Empty when they cannot be matched up with `expected`,
/// what html_to_text gives.
[[nodiscard]] std::vector<StyledLine> styled_lines(
    std::string_view html, int base, std::string_view expected);

/// The bits all of a line's visible text has, or `base` when it has none.
[[nodiscard]] int line_bits(const StyledLine& line, int base);

/// Whether some line's visible text differs in style within the line.
[[nodiscard]] bool mixed_within_lines(const std::vector<StyledLine>& lines);

/// fontRuns for `lines`: `count:bits` for each run of code points in one style, a line break
/// counting as one code point in the style of the run before it.
[[nodiscard]] std::vector<FontRun> font_runs(const std::vector<StyledLine>& lines, int base);

/// `text` as the HTML of an `html=1` label, each code point in its fontStyle bits (`bits`, one per
/// code point) as `<b>`, `<i>`, `<u>` and `<s>`, and each line break a `<br>`: what styled_lines
/// reads back.
[[nodiscard]] std::string styled_html(std::string_view text, std::span<const int> bits);

} // namespace dd::io::drawio_labels
