#pragma once

// Formatting DiaDraw source as a text editor's "Format Document" does: the text stays the same
// statements, with its comments, and only the whitespace between tokens changes. The statements
// stay in the order written unless FormatOptions::group puts whole statements in groups.
// Unlike print(), which writes a model back in canonical form, nothing is merged or dropped, and
// text that does not parse is formatted too.

#include <cstdint>
#include <string>
#include <string_view>

namespace dd::dsl {

inline constexpr int kMinIndentSize = 1;
inline constexpr int kMaxIndentSize = 8;
/// The indentation print() writes, and every editor's setting until the person picks another.
inline constexpr int kDefaultIndentSize = 2;
/// The line width Wrap::Long breaks at until the person picks another.
inline constexpr int kDefaultMaxWidth = 100;
inline constexpr int kMinMaxWidth = 20;
inline constexpr int kMaxMaxWidth = 1000;

/// Whether formatting puts the properties of a model's element declarations and relationships
/// (`classifier`, `shape`, `tag`, `description`, `style`, `prop`, `in`, `on`, and the facts their
/// kinds declare, such as `trigger`) on lines of their own. A compartment's lines (`attribute …`)
/// and a relationship's ends (`source …`, `target …`) go on lines of their own whenever Wrap is
/// not Never, as print() writes them.
enum class Wrap : std::uint8_t {
    Never, ///< line breaks stay where they are written (the default)
    /// A statement with a line longer than `max_width` gets one property per line; a shorter one
    /// has them on its head's line.
    Long,
    /// A statement with two or more properties that can join its head gets one property per line;
    /// one with a single such property keeps it on its head's line.
    Always,
};

struct FormatOptions {
    /// Spaces per level of indentation, from kMinIndentSize to kMaxIndentSize; others are clamped.
    int indent_size = kDefaultIndentSize;
    Wrap wrap = Wrap::Never;
    /// Characters per line for Wrap::Long, from kMinMaxWidth to kMaxMaxWidth; others are clamped.
    int max_width = kDefaultMaxWidth;
    /// Puts the statements of each model block and element body in groups: element declarations
    /// (with `group` blocks) first, then relationships, then scenarios, one blank line
    /// between two groups; within a group they stay in the order written.
    bool group = false;
};

/// Formats DiaDraw source:
///
/// - each line is indented by `indent_size` spaces per open `{`, a line that starts with `}` one
///   level less, and a line that continues a statement from the line above one level more;
/// - tokens on a line are one space apart: none before `,`, one after it, one around `=`,
///   arrows and braces (`{}`, `{{` and `}}` stay as they are written), and one before a `//`
///   comment; around `.`, `*` and characters that are no token, the spacing is kept, one space
///   where there were several;
/// - trailing whitespace goes (an unclosed string keeps its own, to the end of its line), runs of
///   blank lines become one, and blank lines at the start, right
///   after a `{` and right before a `}` go; the text ends with one line break;
/// - the lines inside a block string (in triple quotes) or a block comment move with the line
///   they start on and are otherwise kept as they are, so a block string reads back the same text.
///
/// With `group`, the statements of a model body are put in group order first, with one blank line
/// between two groups. A statement moves with the comments between it and the statement before
/// it (or the `{`) and the comments after it on its last line; comments after a body's last
/// statement stay at its end. A body is left as it is when it holds text that does not parse, or
/// a statement or a `}` that does not start a line, and when a line or a scenario would move past
/// an element whose body holds lines or scenarios (the model lists lines in the order the text
/// writes them). The tokens stay the same, in another order, and the model they lower to does not
/// change.
///
/// With Wrap::Never, line breaks between tokens are never added or removed, so the text has the
/// same tokens, on the same lines, before and after. With Wrap::Long or Wrap::Always, an element
/// declaration or a relationship is laid out again: its head (`a = kind "Label"`, `a -> b "Label"`)
/// and its properties on one line, or the head on its line and each property on a line of its
/// own, lined up under the kind after `=` (one indentation level deeper when there is no `=`;
/// compartment lines and ends of a statement that is not split are one level deeper too):
///
///     n1 = process "1.0"
///          shape ellipse
///          tag "blue"
///
/// A statement keeps its line breaks when a comment, a string spanning lines or text that does
/// not parse sits among its properties, or when the formatted text, parsed again, reads
/// differently around it (in text with mistakes, that can be every statement near a mistake). The
/// tokens and their order still never change.
///
/// Line endings follow the first one after any leading blank lines (`\r\n` or `\n`), except
/// inside block strings, block comments and unclosed strings, which keep theirs; so in mixed text
/// an unclosed string can gain or keep a `\r` before its line break.
/// A byte order mark at the start is kept. Not to be confused with the C ABI's
/// dd_format_source and `diadraw format`, which reprint the model with print().
[[nodiscard]] std::string format_source(
    std::string_view source, const FormatOptions& options = { });

} // namespace dd::dsl
