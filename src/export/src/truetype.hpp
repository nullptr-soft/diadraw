#pragma once

// Reads the TrueType faces a PDF embeds: which glyph draws a character, how wide it is, and a copy
// of the face that holds only the glyphs a document uses. Private to the PDF writer.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace dd::exporting {

/// One face of a font file or collection (.ttf, .ttc) with TrueType outlines. It reads the bytes
/// it was given in place, so they must outlive it. A malformed file reads as zeros, never past its
/// end.
class TrueTypeFace {
public:
    /// The face at `index` of a collection (0 in a plain font file), or nothing when there is none
    /// or it lacks a table a PDF needs.
    [[nodiscard]] static std::optional<TrueTypeFace> read(std::string_view file, std::size_t index);

    /// The glyph that draws `code_point`; 0 when the face has none.
    [[nodiscard]] std::uint16_t glyph(std::uint32_t code_point) const;

    /// The metrics below are in thousandths of the font size, PDF's unit.
    [[nodiscard]] double advance(std::uint16_t glyph) const;
    /// How far the face reaches above the baseline.
    [[nodiscard]] double ascent() const { return ascent_; }
    /// Below the baseline, so negative.
    [[nodiscard]] double descent() const { return descent_; }
    /// The box around every glyph: left, bottom, right, top.
    [[nodiscard]] const double (&bounds() const)[4] { return bounds_; }

    /// A font file with the outlines of `glyphs`, and of what they are composed from. The glyphs
    /// keep their numbers, so text written with this face's numbers draws with it.
    [[nodiscard]] std::string subset(const std::set<std::uint16_t>& glyphs) const;

private:
    struct Mapping {
        std::uint32_t first, last, glyph;
    };

    [[nodiscard]] std::string_view table(std::string_view tag) const;
    [[nodiscard]] std::string_view outline(std::uint16_t glyph) const;
    bool read_mappings();

    std::string_view file_;
    std::size_t directory_ = 0; ///< where the face's table directory starts
    std::string_view glyf_, loca_, hmtx_;
    std::vector<Mapping> mappings_; ///< by code point
    std::uint16_t glyph_count_ = 0;
    std::uint16_t metric_count_ = 0; ///< hmtx's full records; later glyphs repeat the last advance
    bool long_offsets_ = false; ///< loca holds 32-bit offsets
    double scale_ = 1; ///< font units to thousandths
    double ascent_ = 0, descent_ = 0;
    double bounds_[4] = { 0, 0, 0, 0 };
};

} // namespace dd::exporting
