#pragma once

// The ids that reading a text derives, worked out for an edit that changes them: those of its
// `group` blocks and of the lines without a name. Private to the editor's sources.

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/model/model.hpp"

namespace dd::editor::detail {

/// The groups of a text in the order it declares them. The text gives a group the id of the group
/// it is in and its own name (`Backend/Data`), or the path of the element it is declared in and its
/// name (`shop/web/Edge`), and numbers one that is taken (`Backend#2`), so a change to one group
/// can change the ids of others.
class GroupIds {
public:
    /// The groups of `model`, which a text was read as.
    explicit GroupIds(const Model& model);

    struct Item {
        GroupId id; ///< before the change; for a new group any other
        std::string name;
        std::optional<GroupId> parent; ///< by its id before the change
        /// Where a group in no other is declared: `shop/web/`, or empty in a `model` block. For one
        /// in another, where the outermost of them is.
        std::string path;

        /// The element in whose body it is declared, or nothing in a `model` block.
        [[nodiscard]] std::optional<ElementId> container() const;
    };
    /// Changed by the caller: names, parents, places in the order. A group comes after the one it
    /// is in.
    std::vector<Item> items;

    /// Every group's id after the change, by the one before.
    [[nodiscard]] std::map<GroupId, GroupId> after() const;
    /// Those that change, old id → new.
    [[nodiscard]] std::map<GroupId, GroupId> renames() const;
};

/// The ids that change of the lines without a name, old → new, when `lines` are the text's lines
/// in their order after an edit and `end_of` gives an end as the edit leaves it.
[[nodiscard]] std::map<RelationshipId, RelationshipId> renamed_lines(const dsl::SourceMap& map,
    const std::vector<const Relationship*>& lines,
    const std::function<Endpoint(const Endpoint&)>& end_of);

} // namespace dd::editor::detail
