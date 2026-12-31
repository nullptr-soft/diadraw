#pragma once

// Text widths from the advance widths of real fonts, so that layout sizes boxes, wraps names and
// places labels for the text as it is drawn. The tables are compiled in (tools/gen), so the CLI,
// the apps and the WebAssembly build measure alike, with no font file or text engine at hand.

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace dd {

/// The faces text is measured in. Inter is DiaDraw's own font (the default theme's, drawn plain
/// and semibold); Helvetica is draw.io's, which an imported item's label is drawn in.
enum class Face : std::uint8_t { Inter, InterSemiBold, Helvetica, HelveticaBold };

/// The face of plain or bold text in Inter or in draw.io's Helvetica.
[[nodiscard]] constexpr Face face_of(bool bold, bool drawio = false)
{
    if (drawio) {
        return bold ? Face::HelveticaBold : Face::Helvetica;
    }
    return bold ? Face::InterSemiBold : Face::Inter;
}

/// Whether `face` is a bold one.
[[nodiscard]] constexpr bool is_bold(Face face)
{
    return face == Face::InterSemiBold || face == Face::HelveticaBold;
}

/// A code point's advance width in `face`, in ems. Kerning is left out, so a measured line is at
/// most a few per cent wider than the drawn one, never narrower; italics run as wide as upright.
/// A code point the face lacks (CJK, emoji, …) is drawn in a fallback font: a wide one (East
/// Asian Wide or Fullwidth, emoji included) counts 1 em and any other an average 0.6 em.
/// Zero-width characters, variation selectors and control characters take no room.
[[nodiscard]] double advance_ems(std::uint32_t code_point, Face face);

/// The width of a line of UTF-8 text in `face`, in ems: its code points' advances added in order.
[[nodiscard]] double text_ems(std::string_view text, Face face);

/// The lines of a text broken at '\n': the widest one's width in `face`, in ems, and how many
/// there are (an empty text is one empty line).
struct TextLines {
    double widest_ems = 0;
    std::size_t count = 0;
};
/// Measures each line of `text`.
[[nodiscard]] TextLines text_lines(std::string_view text, Face face);

/// Helvetica's advance width of a WinAnsi byte (0x20 to 0xFF), per 1000 em; 0 for one WinAnsi
/// leaves undefined and for a byte below 0x20. PDF export draws text in the standard Helvetica
/// faces with these widths.
[[nodiscard]] int helvetica_win_ansi_width(unsigned char byte, bool bold);

} // namespace dd
