#pragma once

// A parsed draw.io style, shared by the importer's translation units and the export.

#include <algorithm>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/text.hpp"

namespace dd::io::drawio {

/// A parsed draw.io style's key=value pairs, in the order written.
using Values = std::vector<std::pair<std::string, std::string>>;

/// Parses draw.io's style text: bare names (`rhombus`, once each) and key=value pairs (a key
/// written twice keeps its last value, where it was first written).
void parse_style(const std::string& style, std::vector<std::string>& names, Values& values);

/// The value of `key` in a parsed style, or null.
[[nodiscard]] inline const std::string* value_of(const Values& values, std::string_view key)
{
    for (const auto& [k, v] : values) {
        if (k == key) {
            return &v;
        }
    }
    return nullptr;
}

/// Whether a parsed edge style is draw.io's double line (`shape=link`), which draws no arrowheads
/// whatever its style names.
[[nodiscard]] inline bool is_double_line(const Values& style)
{
    const std::string* shape = value_of(style, "shape");
    return shape && *shape == "link";
}

/// A double line's style as draw.io draws it: no arrowhead at either end, whatever it names.
[[nodiscard]] inline Values without_arrowheads(const Values& style)
{
    Values out;
    std::ranges::copy_if(style, std::back_inserter(out), [](const auto& kv) {
        return kv.first != "startArrow" && kv.first != "endArrow" && kv.first != "startFill"
            && kv.first != "endFill";
    });
    out.emplace_back("startArrow", "none");
    out.emplace_back("endArrow", "none");
    return out;
}

/// A fontStyle's bits (bold 1, italic 2, underline 4, dotted underline 16), read as draw.io
/// reads a number.
[[nodiscard]] inline int font_bits(std::string_view text)
{
    return js_to_int32(js_to_number(text));
}

/// The bits of a parsed style's fontStyle, none when it has none.
[[nodiscard]] inline int font_bits(const Values& style)
{
    const std::string* v = value_of(style, "fontStyle");
    return v ? font_bits(*v) : 0;
}

} // namespace dd::io::drawio
