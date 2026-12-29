#pragma once

// Colours as a style writes them: hex (`#dae8fc`) or one of the web's named colours (`aliceblue`).
// The one list of names that checking, completion, the PDF writer and the hosts read.

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace dd {

/// One of the 148 named colours of CSS Color 4 (the web palette): its name in lower case and its
/// value as 0xrrggbb.
struct NamedColor {
    std::string_view name;
    std::uint32_t rgb;
};

/// Every named colour, sorted by name.
[[nodiscard]] std::span<const NamedColor> named_colors();

/// The colour `name` names, letter case ignored (`AliceBlue`, as CSS reads it), or nothing.
[[nodiscard]] std::optional<std::uint32_t> named_color(std::string_view name);

/// The value of `#rgb`, `#rgba`, `#rrggbb` or `#rrggbbaa` (its alpha left out) or of a named
/// colour, as 0xrrggbb; spaces around it are ignored. Nothing for anything else (`none`, `rgb(…)`).
[[nodiscard]] std::optional<std::uint32_t> color_rgb(std::string_view text);

/// A colour as a document writes it, from a tool that spells names its own way: a web colour name
/// in lower case, without the `#` PlantUML writes before one (`#LightGray` → `lightgray`), and
/// anything else as it is.
[[nodiscard]] std::string written_color(std::string_view value);

/// Whether `value` may be the paint of an SVG written into a page. False for what could make the
/// browser fetch something: any CSS function but those that name a colour (`url(…)`,
/// `image-set(…)`), at any depth, and a CSS escape, which could spell one.
[[nodiscard]] bool is_plain_paint(std::string_view value);

/// `#rrggbb`, lower case, for 0xrrggbb.
[[nodiscard]] std::string hex_color(std::uint32_t rgb);

} // namespace dd
