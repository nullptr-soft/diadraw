#pragma once

// Taking the properties an importer wrote for its own format (`drawio.*`, `structurizr.style`:
// is_import_property) out of DiaDraw text that will not go back to that format.

#include <cstddef>
#include <string_view>
#include <vector>

#include "diadraw/dsl/patch.hpp"

namespace dd::dsl {

/// The edits that take the import properties out of a text, for apply_edits.
struct ImportPropertyRemoval {
    /// Deletions that do not overlap, in source order.
    std::vector<TextEdit> edits;
    /// How many `prop` clauses they take out.
    std::size_t removed = 0;
};

/// Finds every `prop` of an element or a line in `source` whose key is_import_property, and gives
/// the edits that take them out. All other text stays as it is written, its comments included. It
/// reads the syntax alone: the text may have mistakes, and the files it imports are not touched.
[[nodiscard]] ImportPropertyRemoval remove_import_properties(std::string_view source);

} // namespace dd::dsl
