#pragma once

// A generated table's strings as offsets into one pool of literals, which tools/gen/string_pool.mjs
// writes: a row of them holds no pointers, so the loader relocates nothing (a table of
// std::string_view costs a relocation per string in a position-independent binary), and each
// string is stored once.

#include <cstdint>
#include <string_view>

namespace dd {

/// The most bytes in one chunk of a pool: MSVC refuses a string literal over 65,535 bytes, even
/// one joined from adjacent literals. No string spans two chunks.
inline constexpr std::uint32_t kStringPoolChunk = 32768;

/// A string of the pool `Chunks`, an array of literals of kStringPoolChunk bytes at most, by its
/// offset (kStringPoolChunk for each chunk before its own, then the offset within that chunk) and
/// size.
template <const auto& Chunks> struct PoolStr {
    std::uint32_t offset : 24;
    std::uint32_t size : 8;
    /// The text, which lives as long as the program.
    [[nodiscard]] constexpr std::string_view view() const
    {
        return { Chunks[offset / kStringPoolChunk] + offset % kStringPoolChunk, size };
    }
    /// Whether the text is empty.
    [[nodiscard]] constexpr bool empty() const { return size == 0; }
};

} // namespace dd
