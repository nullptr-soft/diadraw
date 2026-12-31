#include "diadraw/base/text_metrics.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string_view>

#include "diadraw/base/text.hpp"

namespace dd {

namespace {

#include "helvetica_metrics.inc"
#include "inter_metrics.inc"

    static_assert(std::size(kInterRegular) == std::size(kInterSemiBold));
    // Printable ASCII is the first run, so inter_ems indexes it directly.
    static_assert(kInterRuns[0][0] == 0x20 && kInterRuns[0][1] == 0x7E && kInterRuns[0][2] == 0);

    constexpr double kInterUnitsPerEm = 2048;
    constexpr double kHelveticaUnitsPerEm = 1000;
    /// A code point no face has, drawn in a fallback font.
    constexpr double kFallbackEms = 0.6;
    constexpr double kWideEms = 1.0;

    /// What a fallback font draws a full em wide: the East Asian Wide and Fullwidth code points of
    /// UAX #11 and the emoji with emoji presentation, coarsely (whole blocks where most of a block
    /// is wide, single code points among the symbols). Sorted.
    constexpr std::array<std::array<std::uint32_t, 2>, 60> kWide { {
        { 0x1100, 0x115F },
        { 0x231A, 0x231B },
        { 0x2329, 0x232A },
        { 0x23E9, 0x23EC },
        { 0x23F0, 0x23F0 },
        { 0x23F3, 0x23F3 },
        { 0x25FD, 0x25FE },
        { 0x2614, 0x2615 },
        { 0x2648, 0x2653 },
        { 0x267F, 0x267F },
        { 0x2693, 0x2693 },
        { 0x26A1, 0x26A1 },
        { 0x26AA, 0x26AB },
        { 0x26BD, 0x26BE },
        { 0x26C4, 0x26C5 },
        { 0x26CE, 0x26CE },
        { 0x26D4, 0x26D4 },
        { 0x26EA, 0x26EA },
        { 0x26F2, 0x26F3 },
        { 0x26F5, 0x26F5 },
        { 0x26FA, 0x26FA },
        { 0x26FD, 0x26FD },
        { 0x2705, 0x2705 },
        { 0x270A, 0x270B },
        { 0x2728, 0x2728 },
        { 0x274C, 0x274C },
        { 0x274E, 0x274E },
        { 0x2753, 0x2755 },
        { 0x2757, 0x2757 },
        { 0x2795, 0x2797 },
        { 0x27B0, 0x27B0 },
        { 0x27BF, 0x27BF },
        { 0x2B1B, 0x2B1C },
        { 0x2B50, 0x2B50 },
        { 0x2B55, 0x2B55 },
        { 0x2E80, 0x303E },
        { 0x3041, 0x33FF },
        { 0x3400, 0x4DBF },
        { 0x4E00, 0x9FFF },
        { 0xA000, 0xA4CF },
        { 0xA960, 0xA97F },
        { 0xAC00, 0xD7A3 },
        { 0xF900, 0xFAFF },
        { 0xFE10, 0xFE19 },
        { 0xFE30, 0xFE6F },
        { 0xFF00, 0xFF60 },
        { 0xFFE0, 0xFFE6 },
        { 0x16FE0, 0x18CFF },
        { 0x1B000, 0x1B2FF },
        { 0x1F004, 0x1F004 },
        { 0x1F0CF, 0x1F0CF },
        { 0x1F18E, 0x1F18E },
        { 0x1F191, 0x1F19A },
        { 0x1F200, 0x1F2FF },
        { 0x1F300, 0x1F64F },
        { 0x1F680, 0x1F6FF },
        { 0x1F7E0, 0x1F7EB },
        { 0x1F90C, 0x1F9FF },
        { 0x1FA70, 0x1FAFF },
        { 0x20000, 0x3FFFD },
    } };

    // is_wide's search needs the ranges sorted and apart.
    static_assert(std::ranges::adjacent_find(kWide, [](const auto& a, const auto& b) {
        return a[1] >= b[0];
    }) == kWide.end());

    /// Whether `cp` takes the width of two letters, as Chinese, Japanese and Korean characters do.
    bool is_wide(std::uint32_t cp)
    {
        // The first range that ends at or after cp.
        const auto it = std::lower_bound(kWide.begin(), kWide.end(), cp,
            [](const auto& r, std::uint32_t c) { return r[1] < c; });
        return it != kWide.end() && cp >= (*it)[0];
    }

    /// Characters drawn with no width: controls, joiners and directional marks, the soft hyphen,
    /// variation selectors (an emoji's U+FE0F) and the BOM.
    bool is_zero_width(std::uint32_t cp)
    {
        return cp < 0x20 || (cp >= 0x7F && cp < 0xA0) || cp == 0xAD
            || (cp >= 0x200B && cp <= 0x200F) || (cp >= 0x2028 && cp <= 0x202E)
            || (cp >= 0x2060 && cp <= 0x2064) || (cp >= 0xFE00 && cp <= 0xFE0F) || cp == 0xFEFF
            || (cp >= 0xE0100 && cp <= 0xE01EF);
    }

    /// The index of `cp` in Inter's width tables, if Inter maps it.
    std::optional<std::size_t> inter_index(std::uint32_t cp)
    {
        // The first run that ends at or after cp.
        const auto* run = std::lower_bound(std::begin(kInterRuns), std::end(kInterRuns), cp,
            [](const auto& r, std::uint32_t c) { return r[1] < c; });
        if (run == std::end(kInterRuns) || cp < (*run)[0]) {
            return std::nullopt;
        }
        return (*run)[2] + (cp - (*run)[0]);
    }

    /// The WinAnsi byte of `cp`, if it has one.
    std::optional<unsigned char> win_ansi(std::uint32_t cp)
    {
        if ((cp >= 0x20 && cp < 0x7F) || (cp >= 0xA0 && cp <= 0xFF)) {
            return static_cast<unsigned char>(cp);
        }
        // 0x80 to 0x9F, sorted by code point.
        static constexpr std::array<std::array<std::uint32_t, 2>, 27> kHigh { {
            { 0x0152, 0x8C },
            { 0x0153, 0x9C },
            { 0x0160, 0x8A },
            { 0x0161, 0x9A },
            { 0x0178, 0x9F },
            { 0x017D, 0x8E },
            { 0x017E, 0x9E },
            { 0x0192, 0x83 },
            { 0x02C6, 0x88 },
            { 0x02DC, 0x98 },
            { 0x2013, 0x96 },
            { 0x2014, 0x97 },
            { 0x2018, 0x91 },
            { 0x2019, 0x92 },
            { 0x201A, 0x82 },
            { 0x201C, 0x93 },
            { 0x201D, 0x94 },
            { 0x201E, 0x84 },
            { 0x2020, 0x86 },
            { 0x2021, 0x87 },
            { 0x2022, 0x95 },
            { 0x2026, 0x85 },
            { 0x2030, 0x89 },
            { 0x2039, 0x8B },
            { 0x203A, 0x9B },
            { 0x20AC, 0x80 },
            { 0x2122, 0x99 },
        } };
        const auto it = std::lower_bound(kHigh.begin(), kHigh.end(), cp,
            [](const auto& e, std::uint32_t c) { return e[0] < c; });
        if (it != kHigh.end() && (*it)[0] == cp) {
            return static_cast<unsigned char>((*it)[1]);
        }
        return std::nullopt;
    }

    /// The width of `cp` in Inter, in ems: measured where the table has it, and estimated
    /// elsewhere.
    double inter_ems(std::uint32_t cp, bool bold)
    {
        const auto& widths = bold ? kInterSemiBold : kInterRegular;
        // Printable ASCII, the common case, without the search; it is never zero-width.
        if (cp >= 0x20 && cp <= 0x7E) {
            return widths[cp - 0x20] / kInterUnitsPerEm;
        }
        if (is_zero_width(cp)) {
            return 0;
        }
        if (auto i = inter_index(cp)) {
            return widths[*i] / kInterUnitsPerEm;
        }
        return is_wide(cp) ? kWideEms : kFallbackEms;
    }

} // namespace

int helvetica_win_ansi_width(unsigned char byte, bool bold)
{
    if (byte < 0x20) {
        return 0;
    }
    return (bold ? kHelveticaBold : kHelvetica)[byte - 0x20];
}

double advance_ems(std::uint32_t code_point, Face face)
{
    switch (face) {
    case Face::Inter:
    case Face::InterSemiBold:
        return inter_ems(code_point, face == Face::InterSemiBold); // takes printable ASCII first
    case Face::Helvetica:
    case Face::HelveticaBold:
        if (is_zero_width(code_point)) {
            return 0;
        }
        // Outside WinAnsi, a browser draws Helvetica's text in a fallback font; Inter's widths
        // stand for it, as they do for Inter's own fallback.
        if (auto byte = win_ansi(code_point)) {
            if (const int width = helvetica_win_ansi_width(*byte, face == Face::HelveticaBold);
                width > 0) {
                return width / kHelveticaUnitsPerEm;
            }
        }
        return inter_ems(code_point, face == Face::HelveticaBold);
    }
    return kFallbackEms;
}

double text_ems(std::string_view text, Face face)
{
    double ems = 0;
    for (std::size_t i = 0; i < text.size();) {
        ems += advance_ems(next_code_point(text, i), face);
    }
    return ems;
}

TextLines text_lines(std::string_view text, Face face)
{
    TextLines out;
    for (std::size_t start = 0; start <= text.size(); ++out.count) {
        const std::size_t nl = std::min(text.find('\n', start), text.size());
        out.widest_ems = std::max(out.widest_ems, text_ems(text.substr(start, nl - start), face));
        start = nl + 1;
    }
    return out;
}

} // namespace dd
