#pragma once

#include <cstddef>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "diadraw/layout/types.hpp"

namespace dd {

/// The nodes of a layout graph by number: the number is a node's place in LayoutGraph::nodes, and
/// -1 stands for none, or for the view's top level where a container is meant. Holds views of the
/// nodes' ids, so the nodes must outlive it and stay where they are.
///
/// The parents make a tree. A graph read from a hand-written model may have parents in a cycle; one
/// node of each cycle is then taken to be at the top level, so every walk up or down ends. So is a
/// node whose parent is not in the graph.
class NodeIndex {
public:
    /// Whether a node that groups others (Grouping) has a place in the tree. An engine that places
    /// a group round its members afterwards leaves it out: it is then no child, and no root.
    enum class Groups { InTree, LeftOut };

    explicit NodeIndex(const std::vector<LayoutNode>& nodes, Groups groups = Groups::InTree);
    explicit NodeIndex(const std::vector<LayoutNode>&&, Groups = Groups::InTree)
        = delete; // would dangle

    /// How many nodes there are.
    [[nodiscard]] int size() const { return static_cast<int>(parent_.size()); }
    /// The number of the node `id`, the first one if a hand-written model has more, or -1.
    [[nodiscard]] int find(std::string_view id) const
    {
        const auto it = by_id_.find(id);
        return it == by_id_.end() ? -1 : it->second;
    }
    /// The numbers of a line's two ends, source first; -1 for an end that is not in the graph.
    [[nodiscard]] std::pair<int, int> ends(const LayoutEdge& e) const
    {
        return { find(e.source), find(e.target) };
    }
    /// The node that contains `v`, or -1 at the top level and for -1.
    [[nodiscard]] int parent(int v) const
    {
        return v < 0 ? -1 : parent_[static_cast<std::size_t>(v)];
    }
    /// The nodes in `v`, in the graph's order; those at the top level for -1.
    [[nodiscard]] const std::vector<int>& children(int v) const
    {
        return v < 0 ? roots_ : children_[static_cast<std::size_t>(v)];
    }
    /// The place of `v` among the children of its parent, counted from 0; -1 for a group left out
    /// and for -1.
    [[nodiscard]] int place(int v) const
    {
        return v < 0 ? -1 : place_[static_cast<std::size_t>(v)];
    }
    /// Whether nothing is in `v`.
    [[nodiscard]] bool is_leaf(int v) const { return children(v).empty(); }
    /// Whether `v` is inside the node `container`, at any depth; not inside itself.
    [[nodiscard]] bool inside(int v, int container) const;
    /// The child of `container` that is `v` or holds it, or -1 when `v` is not inside it, or
    /// that child is a group left out. For `container` -1, the node at the top level that is `v` or
    /// holds it.
    [[nodiscard]] int child_holding(int container, int v) const;
    /// How many nodes `v` is inside.
    [[nodiscard]] std::size_t depth(int v) const
    {
        return v < 0 ? 0 : depth_[static_cast<std::size_t>(v)];
    }

private:
    std::unordered_map<std::string_view, int> by_id_;
    std::vector<int> parent_;
    std::vector<std::vector<int>> children_;
    std::vector<int> roots_;
    std::vector<int> place_;
    std::vector<std::size_t> depth_;
};

} // namespace dd
