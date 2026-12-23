#pragma once

// What the editor's sources share beyond diadraw/editor/editor.hpp. Private to them.

#include <string_view>
#include <vector>

#include "diadraw/model/model.hpp"
#include "diadraw/model/operations.hpp"

namespace dd::editor::detail {

/// Whether a new element or scenario may not take `id`: an element, a scenario or a line has it,
/// it names a kind or a style block (whose block would start naming the new one too), or a
/// message of a scenario has its last name (a constraint naming the message would read as it).
[[nodiscard]] bool id_taken(const Model& model, std::string_view id);

/// The views to write into the text before `id` can change, when `id` is drawn but not written:
/// the implied `default` view of a document without views, or the view of a scenario no view
/// draws. Writing a view into a document without any also writes `default`, so it stays drawn.
[[nodiscard]] std::vector<Operation> write_out(
    const Model& declared, const Model& drawn, std::string_view id);

} // namespace dd::editor::detail
