// OrderedMap's renames (one key, and several at once where one takes the key another gives up)
// and its erase_if.

#include <gtest/gtest.h>

#include "diadraw/base/ordered_map.hpp"

namespace ordered_map_test {

using dd::OrderedMap;

namespace {

    OrderedMap<int> numbers()
    {
        OrderedMap<int> m;
        m.set("a", 1);
        m.set("b", 2);
        m.set("c", 3);
        return m;
    }

} // namespace

TEST(OrderedMap, RenameKeepsThePositionAndRefusesATakenKey)
{
    auto m = numbers();
    EXPECT_TRUE(m.rename("b", "x"));
    EXPECT_EQ(m.keys(), (std::vector<std::string> { "a", "x", "c" }));
    EXPECT_FALSE(m.rename("a", "c"));
    EXPECT_FALSE(m.rename("nope", "y"));
}

TEST(OrderedMap, RenameAllFollowsAChain)
{
    auto m = numbers();
    // `a` takes `b`'s key while `b` takes `c`'s and `c` a new one: one after another, each would
    // meet a key still taken.
    m.rename_all({ { "a", "b" }, { "b", "c" }, { "c", "d" }, { "missing", "e" } });
    EXPECT_EQ(m.keys(), (std::vector<std::string> { "b", "c", "d" }));
    EXPECT_EQ(*m.find("b"), 1);
    EXPECT_EQ(*m.find("c"), 2);
    EXPECT_EQ(*m.find("d"), 3);
}

TEST(OrderedMap, RenameAllDropsAValueWhoseKeyStaysTaken)
{
    auto m = numbers();
    m.rename_all({ { "a", "c" }, { "b", "x" } });
    EXPECT_EQ(m.keys(), (std::vector<std::string> { "x", "c" }));
    EXPECT_EQ(*m.find("c"), 3);
    EXPECT_EQ(*m.find("x"), 2);
    // Two renames to one key: the first keeps it.
    auto two = numbers();
    two.rename_all({ { "a", "x" }, { "b", "x" } });
    EXPECT_EQ(two.keys(), (std::vector<std::string> { "x", "c" }));
    EXPECT_EQ(*two.find("x"), 1);
}

TEST(OrderedMap, EraseIfKeepsTheRestInOrderAndFindable)
{
    OrderedMap<int> m = numbers();
    m.set("d", 4);
    EXPECT_EQ(
        m.erase_if([](const std::string& key, int value) { return key == "a" || value == 3; }), 2u);
    EXPECT_EQ(m.keys(), (std::vector<std::string> { "b", "d" }));
    EXPECT_FALSE(m.contains("a"));
    EXPECT_FALSE(m.contains("c"));
    ASSERT_NE(m.find("b"), nullptr);
    EXPECT_EQ(*m.find("b"), 2);
    ASSERT_NE(m.find("d"), nullptr);
    EXPECT_EQ(*m.find("d"), 4);
    EXPECT_EQ(m.erase_if([](const std::string&, int) { return false; }), 0u);
    m.set("e", 5); // added after the rest, as ever
    EXPECT_EQ(m.keys(), (std::vector<std::string> { "b", "d", "e" }));
}

TEST(OrderedMap, EraseIfInTheMiddleKeepsTheIndexBeforeAndAfter)
{
    OrderedMap<int> m = numbers();
    m.set("d", 4);
    EXPECT_EQ(m.erase_if([](const std::string& key, int) { return key == "c"; }), 1u);
    EXPECT_EQ(m.keys(), (std::vector<std::string> { "a", "b", "d" }));
    ASSERT_NE(m.find("a"), nullptr); // before the erased entry
    EXPECT_EQ(*m.find("a"), 1);
    ASSERT_NE(m.find("d"), nullptr); // moved down into its place
    EXPECT_EQ(*m.find("d"), 4);
    EXPECT_FALSE(m.contains("c"));
    m.set("b", 20); // replaced where it is
    m.set("d", 40);
    EXPECT_EQ(m.keys(), (std::vector<std::string> { "a", "b", "d" }));
    EXPECT_EQ(*m.find("b"), 20);
    EXPECT_EQ(*m.find("d"), 40);
}

} // namespace ordered_map_test
