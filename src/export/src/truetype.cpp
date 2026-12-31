#include "truetype.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace dd::exporting {

namespace {

    // Big-endian reads; 0 past the end, so an offset from a malformed file is harmless.

    /// Two bytes at `at` as a number, the high one first, or 0 past the end.
    std::uint16_t u16(std::string_view bytes, std::size_t at)
    {
        if (at >= bytes.size() || bytes.size() - at < 2) {
            return 0;
        }
        return static_cast<std::uint16_t>((static_cast<unsigned char>(bytes[at]) << 8)
            | static_cast<unsigned char>(bytes[at + 1]));
    }

    /// The same as a signed number.
    std::int16_t i16(std::string_view bytes, std::size_t at)
    {
        return static_cast<std::int16_t>(u16(bytes, at));
    }

    /// Four bytes as a number, the high one first.
    std::uint32_t u32(std::string_view bytes, std::size_t at)
    {
        return (static_cast<std::uint32_t>(u16(bytes, at)) << 16) | u16(bytes, at + 2);
    }

    /// A part of the bytes, or nothing when it does not fit in them.
    std::string_view slice(std::string_view bytes, std::size_t at, std::size_t size)
    {
        return at > bytes.size() || size > bytes.size() - at ? std::string_view()
                                                             : bytes.substr(at, size);
    }

    /// Adds the low 16 bits of a number, the high byte first.
    void put16(std::string& out, std::uint32_t v)
    {
        out.push_back(static_cast<char>((v >> 8) & 0xFFU));
        out.push_back(static_cast<char>(v & 0xFFU));
    }

    /// Adds a number as four bytes, the high one first.
    void put32(std::string& out, std::uint32_t v)
    {
        put16(out, v >> 16);
        put16(out, v);
    }

    /// The sum of the bytes taken four at a time, as TrueType checks its tables.
    std::uint32_t checksum(std::string_view bytes)
    {
        std::uint32_t sum = 0;
        for (std::size_t i = 0; i < bytes.size(); ++i) {
            sum += static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[i]))
                << (24 - 8 * (i % 4));
        }
        return sum;
    }

    /// Calls `f` with each glyph a composite outline is made from.
    template <class F> void for_each_component(std::string_view outline, F&& f)
    {
        if (i16(outline, 0) >= 0) {
            return; // a simple outline, or none
        }
        enum : unsigned { Words = 0x1, Scale = 0x8, More = 0x20, XyScale = 0x40, TwoByTwo = 0x80 };
        std::size_t at = 10;
        unsigned flags = More;
        while ((flags & More) != 0 && at + 4 <= outline.size()) {
            flags = u16(outline, at);
            f(u16(outline, at + 2));
            at += 4 + ((flags & Words) != 0 ? 4 : 2);
            at += (flags & Scale) != 0    ? 2
                : (flags & XyScale) != 0  ? 4
                : (flags & TwoByTwo) != 0 ? 8
                                          : 0;
        }
    }

} // namespace

/// The bytes of a table by its tag, or nothing when the face has none.
std::string_view TrueTypeFace::table(std::string_view tag) const
{
    const std::size_t count = u16(file_, directory_ + 4);
    for (std::size_t i = 0; i < count; ++i) {
        const std::size_t record = directory_ + 12 + 16 * i;
        if (slice(file_, record, 4) == tag) {
            return slice(file_, u32(file_, record + 8), u32(file_, record + 12));
        }
    }
    return { };
}

/// Reads which glyph each character has.
bool TrueTypeFace::read_mappings()
{
    // The subtable that covers all of Unicode (format 12); every face DiaDraw ships has one.
    const std::string_view cmap = table("cmap");
    const std::size_t count = u16(cmap, 2);
    for (std::size_t i = 0; i < count; ++i) {
        const std::size_t offset = u32(cmap, 4 + 8 * i + 4);
        if (offset >= cmap.size() || u16(cmap, offset) != 12) {
            continue;
        }
        const std::string_view groups = cmap.substr(offset);
        const std::size_t group_count = std::min<std::size_t>(u32(groups, 12), groups.size() / 12);
        mappings_.reserve(group_count);
        for (std::size_t g = 0; g < group_count; ++g) {
            const std::size_t at = 16 + 12 * g;
            const Mapping m { u32(groups, at), u32(groups, at + 4), u32(groups, at + 8) };
            if (m.first <= m.last && (mappings_.empty() || m.first > mappings_.back().last)) {
                mappings_.push_back(m);
            }
        }
        return !mappings_.empty();
    }
    return false;
}

std::optional<TrueTypeFace> TrueTypeFace::read(std::string_view file, std::size_t index)
{
    TrueTypeFace face;
    face.file_ = file;
    if (slice(file, 0, 4) == "ttcf") {
        if (index >= u32(file, 8)) {
            return std::nullopt;
        }
        face.directory_ = u32(file, 12 + 4 * index);
    } else if (index > 0) {
        return std::nullopt;
    }
    const std::string_view head = face.table("head"), hhea = face.table("hhea");
    const double units = u16(head, 18);
    face.glyph_count_ = u16(face.table("maxp"), 4);
    face.metric_count_ = u16(hhea, 34);
    face.glyf_ = face.table("glyf");
    face.loca_ = face.table("loca");
    face.hmtx_ = face.table("hmtx");
    if (units <= 0 || face.glyph_count_ == 0 || face.metric_count_ == 0 || face.glyf_.empty()
        || face.loca_.empty() || face.hmtx_.size() < std::size_t { 4 } * face.metric_count_
        || !face.read_mappings()) {
        return std::nullopt;
    }
    face.long_offsets_ = u16(head, 50) != 0;
    face.scale_ = 1000 / units;
    face.ascent_ = i16(hhea, 4) * face.scale_;
    face.descent_ = i16(hhea, 6) * face.scale_;
    for (std::size_t i = 0; i < 4; ++i) {
        face.bounds_[i] = i16(head, 36 + 2 * i) * face.scale_;
    }
    return face;
}

std::uint16_t TrueTypeFace::glyph(std::uint32_t code_point) const
{
    auto it = std::upper_bound(mappings_.begin(), mappings_.end(), code_point,
        [](std::uint32_t cp, const Mapping& m) { return cp < m.first; });
    if (it == mappings_.begin() || code_point > (--it)->last) {
        return 0;
    }
    const std::uint64_t glyph = std::uint64_t { it->glyph } + (code_point - it->first);
    return glyph < glyph_count_ ? static_cast<std::uint16_t>(glyph) : std::uint16_t { 0 };
}

double TrueTypeFace::advance(std::uint16_t glyph) const
{
    const std::size_t record = std::min<std::size_t>(glyph, metric_count_ - 1U);
    return u16(hmtx_, 4 * record) * scale_;
}

/// The outline of a glyph, as the file keeps it. Empty for one that draws nothing.
std::string_view TrueTypeFace::outline(std::uint16_t glyph) const
{
    if (glyph >= glyph_count_) {
        return { };
    }
    const std::size_t i = glyph;
    const std::size_t from = long_offsets_ ? u32(loca_, 4 * i) : 2U * u16(loca_, 2 * i);
    const std::size_t to = long_offsets_ ? u32(loca_, 4 * i + 4) : 2U * u16(loca_, 2 * i + 2);
    return to > from ? slice(glyf_, from, to - from) : std::string_view();
}

std::string TrueTypeFace::subset(const std::set<std::uint16_t>& glyphs) const
{
    std::set<std::uint16_t> kept { 0 }; // .notdef, which every font has
    std::vector<std::uint16_t> to_read(glyphs.begin(), glyphs.end());
    kept.insert(glyphs.begin(), glyphs.end());
    while (!to_read.empty()) {
        const std::uint16_t glyph = to_read.back();
        to_read.pop_back();
        for_each_component(outline(glyph), [&](std::uint16_t part) {
            if (part < glyph_count_ && kept.insert(part).second) {
                to_read.push_back(part);
            }
        });
    }

    std::string glyf, loca;
    auto next = kept.begin();
    for (std::uint32_t glyph = 0; glyph < glyph_count_; ++glyph) {
        put32(loca, static_cast<std::uint32_t>(glyf.size()));
        if (next != kept.end() && *next == glyph) {
            glyf += outline(*next++);
            glyf.resize((glyf.size() + 3) / 4 * 4, '\0');
        }
    }
    put32(loca, static_cast<std::uint32_t>(glyf.size()));
    std::string head(table("head"));
    head.resize(std::max<std::size_t>(head.size(), 54), '\0');
    head.replace(8, 4, 4, '\0'); // checkSumAdjustment, set below
    head.replace(50, 2, std::string("\0\1", 2)); // loca holds 32-bit offsets

    // In the order of their tags, as the directory must be. The hinting programs (cvt, fpgm, prep)
    // go along because the outlines' own instructions call them.
    const std::array<std::pair<std::string_view, std::string_view>, 9> tables { {
        { "cvt ", table("cvt ") },
        { "fpgm", table("fpgm") },
        { "glyf", glyf },
        { "head", head },
        { "hhea", table("hhea") },
        { "hmtx", hmtx_ },
        { "loca", loca },
        { "maxp", table("maxp") },
        { "prep", table("prep") },
    } };
    std::string out;
    put32(out, 0x00010000);
    put16(out, static_cast<std::uint32_t>(tables.size()));
    // How a reader halves the directory to search it: the largest power of two in it is 8.
    put16(out, 8 * 16);
    put16(out, 3);
    put16(out, static_cast<std::uint32_t>((tables.size() - 8) * 16));
    std::size_t at = 12 + 16 * tables.size(), head_at = 0;
    for (const auto& [tag, bytes] : tables) {
        if (tag == "head") {
            head_at = at;
        }
        out += tag;
        put32(out, checksum(bytes));
        put32(out, static_cast<std::uint32_t>(at));
        put32(out, static_cast<std::uint32_t>(bytes.size()));
        at += (bytes.size() + 3) / 4 * 4;
    }
    for (const auto& [tag, bytes] : tables) {
        out += bytes;
        out.resize((out.size() + 3) / 4 * 4, '\0');
    }
    std::string adjustment;
    put32(adjustment, 0xB1B0AFBAU - checksum(out));
    out.replace(head_at + 8, 4, adjustment);
    return out;
}

} // namespace dd::exporting
