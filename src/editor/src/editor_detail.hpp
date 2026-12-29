#pragma once

// What the editor's sources share beyond diadraw/editor/editor.hpp. Private to them.

#include <cstddef>
#include <string_view>
#include <vector>

#include "diadraw/editor/editor.hpp"
#include "diadraw/model/model.hpp"
#include "diadraw/model/operations.hpp"

namespace dd::editor::detail {

/// The views to write into the text before `id` can change, when `id` is drawn but not written:
/// the implied `default` view of a document without views, or the view of a scenario no view
/// draws. Writing a view into a document without any also writes `default`, so it stays drawn.
[[nodiscard]] std::vector<Operation> write_out(
    const Model& declared, const Model& drawn, std::string_view id);

/// What a selection holds besides its lines and decorations.
struct SelectedElements {
    /// The selected elements, then those of the selected groups, in the model's order; one that is
    /// both is there twice, and a selected id the model lacks stays.
    std::vector<ElementId> elements;
    /// The selected groups with every group inside them, in the model's order.
    std::vector<GroupId> groups;
};
[[nodiscard]] SelectedElements selected_elements(const Model& model, const Selection& selection);

/// The removals of `going`, some of `view`'s decorations (decorations_going), each run the last one
/// first, so that each index still names its decoration. The arrows go before what they end at, so
/// that a batch's inverse adds each end back before the arrows that name it.
[[nodiscard]] std::vector<Operation> remove_decorations(
    const View& view, const std::vector<std::size_t>& going);

} // namespace dd::editor::detail
