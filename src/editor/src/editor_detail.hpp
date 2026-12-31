#pragma once

// What the editor's sources share beyond diadraw/editor/editor.hpp. Private to them.

#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "diadraw/editor/editor.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/library/line_rows.hpp"
#include "diadraw/model/model.hpp"
#include "diadraw/model/operations.hpp"
#include "diadraw/model/views.hpp"

namespace dd::editor::detail {

/// The views to write into the text before `id` can change, when `id` is drawn but not written:
/// the implied `default` view of a document without views, or the view of a scenario no view
/// draws. Writing a view into a document without any also writes `default`, so it stays drawn.
[[nodiscard]] std::vector<Operation> write_out(
    const Model& declared, const Model& drawn, std::string_view id);

/// What the selectors of a view's hints pick. The model and the view must outlive it, unchanged.
struct Picks {
    ViewResolver resolver;
    ViewMembers members;
    HintNames names;
    Picks(const Model& model, const View& of, const KindBaseResolver& kinds)
        : resolver(model, of, kinds)
        , members(resolver.members())
        , names(model, resolver.kinds(), members, of.hints)
    {
    }
    Picks(const Picks&) = delete;
    Picks& operator=(const Picks&) = delete;
};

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
/// first, so that each index still names its decoration. The arrows go before what they end at:
/// a decoration that an arrow ends at cannot be removed.
[[nodiscard]] std::vector<Operation> remove_decorations(
    const View& view, const std::vector<std::size_t>& going);

/// Hint `hint` of a view without the elements `gone`: as it is, without them (an `align` or an
/// `order` with others left to line up), or nothing when it says something about them alone.
[[nodiscard]] std::optional<LayoutHint> hint_without(
    const Model& model, const LayoutHint& hint, const NameSet& gone);

/// The innermost of the boxes drawn round `a` and round `b`, either of them included when it holds
/// the other or is the other; null when only the page is round both.
[[nodiscard]] const std::string* innermost_round(
    const PinFrames& frames, const std::string& a, const std::string& b);

/// The box a line's end at `end` is on: the element's, or else the nearest one round it that is
/// drawn.
[[nodiscard]] const ElementId* drawn_end(
    const Model& model, const Geometry& geometry, const ElementId& end);

/// Finds the boxes lines turn with, as the layout does. Refers to the model, its lines and the
/// geometry.
class BoxesRound {
public:
    BoxesRound(const Model& model, const Geometry& geometry);
    /// The innermost box drawn round both ends of `line`, one of the model's, an end on a line
    /// being where that line is; null for the page and for a line that is not drawn.
    [[nodiscard]] const std::string* of(const Relationship& line);

private:
    [[nodiscard]] const std::string* round_ends(const Relationship& line) const;

    const Model& model_;
    const Geometry& geometry_;
    std::unordered_set<std::string_view> holders_; ///< the boxes that others are in
    std::unordered_map<std::string_view, const std::string*> round_; ///< by line; null: the page
};

/// The rewrites that keep the bends of the lines inside `id` where `was` draws them when `view` is
/// laid out as `now`, which resizes `id`. A bend is written as it is before any turn, which is
/// about the middle of a box, and that moves when the box or one round it grows.
[[nodiscard]] std::vector<Operation> keep_bends(const Model& model, const View& view,
    const Geometry& was, const Geometry& now, const ElementId& id);

/// The element that `line`, written in the body of element `scope` (empty for the top level), names
/// instead of the line of that name, as the language resolves names (resolve_reference in dsl's
/// patching.hpp). Nothing when the name reaches the line.
[[nodiscard]] std::optional<ElementId> named_instead(
    const Model& model, std::string_view scope, const RelationshipId& line);

/// The compartments the lines of `model`, parsed with `options`, name their targets in. The model
/// must outlive it.
[[nodiscard]] library::LineRows line_rows(const Model& model, const dsl::ParseOptions& options);
library::LineRows line_rows(Model&&, const dsl::ParseOptions&) = delete;

/// An element's name before and after an edit.
struct NameChange {
    ElementId id;
    std::string old, now;
};

/// The elements of `after` (the model once the edit is made) that write an old name in the
/// compartment a line of theirs to that element has it in (library::LineRows), each with the new
/// name there: a component's `provided "IOrders"` follows the interface its line provides. A name
/// that is there already is not written twice, and one that another element so joined still has
/// stays. An imported file's elements are left as they are. `only`: of these elements alone.
[[nodiscard]] std::vector<Element> with_names_followed(const Model& after,
    const dsl::ParseOptions& options, const std::vector<NameChange>& changes,
    const std::set<ElementId, std::less<>>* only = nullptr);

/// `op` with the updates that make written names follow the elements it gives another name
/// (with_names_followed); `op` as it is when there are none, or when it cannot be applied.
[[nodiscard]] Operation follow_names(
    const Model& model, const dsl::ParseOptions& options, Operation op);

/// A line that another ends on, and the element that its name finds first.
struct MisreadEnd {
    RelationshipId line;
    ElementId element;
};

/// The end of `line` that a hint of `view` could not say, so that it could not name `line` by its
/// ends: an end on a line whose name is an element's where the view's names resolve from.
[[nodiscard]] std::optional<MisreadEnd> misread_end(
    const Model& model, const View& view, const Relationship& line);

} // namespace dd::editor::detail
