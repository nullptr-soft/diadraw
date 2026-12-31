// NodeIndex: the nodes of a layout graph by number, whatever their parents say.

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "diadraw/layout/node_index.hpp"

namespace node_index_test {

using namespace dd;

namespace {

    /// Nodes from (id, parent) pairs; an empty parent for none.
    std::vector<LayoutNode> nodes_of(
        const std::vector<std::pair<std::string, std::string>>& parents)
    {
        std::vector<LayoutNode> out;
        for (const auto& [id, parent] : parents) {
            LayoutNode& n = out.emplace_back();
            n.id = id;
            if (!parent.empty()) {
                n.parent = parent;
            }
        }
        return out;
    }

    using Ints = std::vector<int>;

} // namespace

TEST(NodeIndex, NumbersTheNodesInTheGraphsOrder)
{
    const auto nodes = nodes_of({ { "a", "" }, { "b", "a" }, { "c", "b" }, { "d", "a" } });
    const NodeIndex index(nodes);
    EXPECT_EQ(index.size(), 4);
    EXPECT_EQ(index.find("c"), 2);
    EXPECT_EQ(index.find("nobody"), -1);
    EXPECT_EQ(index.children(-1), Ints({ 0 }));
    EXPECT_EQ(index.children(0), Ints({ 1, 3 }));
    EXPECT_EQ(index.place(3), 1);
    EXPECT_TRUE(index.is_leaf(3));
    EXPECT_FALSE(index.is_leaf(1));
    EXPECT_EQ(index.depth(2), 2u);

    LayoutEdge e;
    e.source = "c";
    e.target = "nobody";
    EXPECT_EQ(index.ends(e), std::pair(2, -1));
}

TEST(NodeIndex, FindsWhatHoldsANodeAtAnyDepth)
{
    const auto nodes = nodes_of({ { "a", "" }, { "b", "a" }, { "c", "b" }, { "d", "" } });
    const NodeIndex index(nodes);
    EXPECT_TRUE(index.inside(2, 0));
    EXPECT_FALSE(index.inside(0, 0));
    EXPECT_FALSE(index.inside(3, 0));
    EXPECT_EQ(index.child_holding(0, 2), 1);
    EXPECT_EQ(index.child_holding(0, 1), 1);
    EXPECT_EQ(index.child_holding(0, 0), -1);
    EXPECT_EQ(index.child_holding(0, 3), -1);
    EXPECT_EQ(index.child_holding(-1, 2), 0);
}

TEST(NodeIndex, AnswersForNoNode)
{
    const auto nodes = nodes_of({ { "a", "" } });
    const NodeIndex index(nodes);
    EXPECT_EQ(index.parent(-1), -1);
    EXPECT_EQ(index.place(-1), -1);
    EXPECT_EQ(index.depth(-1), 0u);
    EXPECT_FALSE(index.inside(-1, 0));
    EXPECT_EQ(index.child_holding(-1, -1), -1);
    EXPECT_EQ(NodeIndex(std::as_const(nodes)).size(), 1);
}

TEST(NodeIndex, ANodeWhoseParentIsNotInTheGraphIsAtTheTopLevel)
{
    const auto nodes = nodes_of({ { "a", "nobody" }, { "b", "a" } });
    const NodeIndex index(nodes);
    EXPECT_EQ(index.parent(0), -1);
    EXPECT_EQ(index.children(-1), Ints({ 0 }));
}

TEST(NodeIndex, CutsEachCycleOfParentsOnce)
{
    // A node in itself, two in each other, and one that hangs from those.
    const auto nodes = nodes_of({ { "self", "self" }, { "x", "y" }, { "y", "x" }, { "z", "y" } });
    const NodeIndex index(nodes);
    EXPECT_EQ(index.parent(0), -1);
    EXPECT_TRUE(index.is_leaf(0));
    EXPECT_EQ(index.depth(3), index.depth(2) + 1);
    // One of the two is at the top level, and every node is in the tree once.
    EXPECT_EQ((index.parent(1) < 0) + (index.parent(2) < 0), 1);
    std::size_t reached = 0;
    std::vector<int> open = index.children(-1);
    while (!open.empty()) {
        const int v = open.back();
        open.pop_back();
        ++reached;
        ASSERT_LE(reached, nodes.size());
        open.insert(open.end(), index.children(v).begin(), index.children(v).end());
    }
    EXPECT_EQ(reached, nodes.size());
}

TEST(NodeIndex, LeavesGroupsOutWhenAsked)
{
    auto nodes = nodes_of({ { "a", "" }, { "g", "a" }, { "b", "a" }, { "c", "g" } });
    nodes[1].grouping = Grouping::Around;
    const NodeIndex all(nodes);
    EXPECT_EQ(all.children(0), Ints({ 1, 2 }));
    EXPECT_EQ(all.place(2), 1);

    const NodeIndex index(nodes, NodeIndex::Groups::LeftOut);
    EXPECT_EQ(index.find("g"), 1);
    EXPECT_EQ(index.children(-1), Ints({ 0 }));
    EXPECT_EQ(index.children(0), Ints({ 2 }));
    EXPECT_EQ(index.place(2), 0);
    EXPECT_EQ(index.place(1), -1);
    EXPECT_EQ(index.parent(1), -1);
    EXPECT_EQ(index.child_holding(-1, 1), -1);
    // What is in the group is still in it, and no more laid out than the group is.
    EXPECT_EQ(index.parent(3), 1);
    EXPECT_EQ(index.depth(3), 1u);
    EXPECT_EQ(index.child_holding(-1, 3), -1);
}

TEST(NodeIndex, FindsTheFirstOfNodesWithOneId)
{
    const auto nodes = nodes_of({ { "a", "" }, { "b", "a" }, { "a", "b" } });
    const NodeIndex index(nodes);
    EXPECT_EQ(index.find("a"), 0);
    EXPECT_EQ(index.parent(1), 0);
    EXPECT_EQ(index.parent(2), 1);
}

} // namespace node_index_test
