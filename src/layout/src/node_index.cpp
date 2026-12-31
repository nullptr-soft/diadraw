// The nodes of a layout graph by number, and what is in what.

#include "diadraw/layout/node_index.hpp"

namespace dd {

namespace {

    /// Takes one node of each cycle of parents out of its parent.
    void cut_cycles(std::vector<int>& parent)
    {
        enum : char { Unseen, OnPath, Done };
        std::vector<char> state(parent.size(), Unseen);
        std::vector<std::size_t> path;
        for (std::size_t v = 0; v < parent.size(); ++v) {
            path.clear();
            int at = static_cast<int>(v);
            for (; at >= 0 && state[static_cast<std::size_t>(at)] == Unseen;
                at = parent[static_cast<std::size_t>(at)]) {
                state[static_cast<std::size_t>(at)] = OnPath;
                path.push_back(static_cast<std::size_t>(at));
            }
            if (at >= 0 && state[static_cast<std::size_t>(at)] == OnPath) {
                parent[static_cast<std::size_t>(at)] = -1;
            }
            for (const std::size_t seen : path) {
                state[seen] = Done;
            }
        }
    }

} // namespace

/// Links the nodes to their parents and children, without the groups when `groups` leaves them out.
/// A parent that is not a node, or that would close a cycle, does not count; of two nodes with one
/// id, `find` gives the first.
NodeIndex::NodeIndex(const std::vector<LayoutNode>& nodes, Groups groups)
    : parent_(nodes.size(), -1)
    , children_(nodes.size())
    , place_(nodes.size(), -1)
    , depth_(nodes.size(), 0)
{
    by_id_.reserve(nodes.size());
    for (std::size_t v = 0; v < nodes.size(); ++v) {
        by_id_.emplace(nodes[v].id, static_cast<int>(v));
    }
    auto in_tree = [&](std::size_t v) {
        return groups == Groups::InTree || nodes[v].grouping == Grouping::None;
    };
    for (std::size_t v = 0; v < nodes.size(); ++v) {
        if (nodes[v].parent && in_tree(v)) {
            parent_[v] = find(*nodes[v].parent);
        }
    }
    cut_cycles(parent_);
    for (std::size_t v = 0; v < nodes.size(); ++v) {
        if (in_tree(v)) {
            auto& siblings
                = parent_[v] < 0 ? roots_ : children_[static_cast<std::size_t>(parent_[v])];
            place_[v] = static_cast<int>(siblings.size());
            siblings.push_back(static_cast<int>(v));
        }
    }
    // Every tree from its root: also one under a group left out.
    std::vector<int> open;
    for (std::size_t root = 0; root < nodes.size(); ++root) {
        if (parent_[root] >= 0) {
            continue;
        }
        open.push_back(static_cast<int>(root));
        while (!open.empty()) {
            const int up = open.back();
            open.pop_back();
            for (const int v : children(up)) {
                depth_[static_cast<std::size_t>(v)] = depth(up) + 1;
                open.push_back(v);
            }
        }
    }
}

bool NodeIndex::inside(int v, int container) const
{
    for (int up = parent(v); up >= 0; up = parent(up)) {
        if (up == container) {
            return true;
        }
    }
    return false;
}

int NodeIndex::child_holding(int container, int v) const
{
    for (int at = v; at >= 0; at = parent(at)) {
        if (parent(at) == container) {
            return place(at) < 0 ? -1 : at; // a group left out is no child, nor is what it holds
        }
    }
    return -1;
}

} // namespace dd
