#pragma once

// Operations → minimal text patches, a port of packages/dsl/src/patch.ts.
//
// A canvas edit becomes the smallest change to the source that produces the same model, keeping
// every comment and all formatting outside the touched statements. When an operation cannot be
// expressed as a local patch, the file is reprinted instead.

#include <string>
#include <vector>

#include "diadraw/base/result.hpp"
#include "diadraw/dsl/parse.hpp"

namespace dd::dsl {

/// A replacement of `from..to` (byte offsets in the text before the edit) with `insert`.
struct TextEdit {
    std::uint32_t from = 0;
    std::uint32_t to = 0;
    std::string insert;
    bool operator==(const TextEdit&) const = default;
};

struct SourceUpdate {
    std::string source;
    /// Non-overlapping edits against the old source, ready for an editor transaction.
    std::vector<TextEdit> edits;
    /// Parse of the new source.
    ParseResult result;
    /// The model the operation produces; the new source parses to the same thing. After
    /// op::SetViewOf, its view can have more than the operation gives it: a name in its text that
    /// found nothing finds an element from there, or its `autonumber` starts to count.
    Model model;
    /// False when the operation could not be patched in place and the file was reprinted.
    bool minimal = true;
    /// Lines that took a name so that a route, a connector or another line's end could refer to
    /// them, and the derived ids that moved with it (LineNamer): old id → new, all at once. What
    /// holds a line by its id (a selection, a layout) follows these; the operation's own ids are
    /// those before.
    std::vector<op::RenameRelationships::Rename> renamed_lines;
};

/// `source` with `edits`, which do not overlap, in any order. Of two at one place, the one listed
/// last is written first.
std::string apply_edits(std::string_view source, const std::vector<TextEdit>& edits);

/// The first error about what stands in `span` of `source`, which `parsed` is the parse of, or
/// null. The model does not say all of that then, so it cannot be printed anew. An error about a
/// statement cut short (`a ->`) starts where the text goes on, after it, and is not about that.
[[nodiscard]] const Diagnostic* error_in(
    std::string_view source, const ParseResult& parsed, Span span);

/// One edit covering everything that differs between two texts (never splitting a character).
std::vector<TextEdit> diff_edit(std::string_view before, std::string_view after);

/// Applies an operation to source text. Fails when the operation is invalid for the source's
/// model, or when no text says the model it gives: an element can hide a name that is written with
/// no other spelling. `parsed` may pass in an existing parse of `source` to save reparsing it;
/// `options` are what the source is parsed with (and `parsed` was).
Result<SourceUpdate> update_source(std::string_view source, const Operation& op,
    const ParseResult* parsed = nullptr, const ParseOptions& options = { });

} // namespace dd::dsl
