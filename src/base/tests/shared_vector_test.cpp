// SharedVector and SharedItems: what is shared, and that no change reaches the others.

#include <gtest/gtest.h>

#include <algorithm>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include "diadraw/base/ordered_map.hpp"
#include "diadraw/base/shared_items.hpp"
#include "diadraw/base/shared_vector.hpp"

namespace shared_vector_test {

using dd::SharedItems;
using dd::SharedVector;
using Strings = std::vector<std::string>;

TEST(SharedVector, CopiesShareTheItemsUntilOneChanges)
{
    SharedVector<std::string> a { "x", "y" };
    SharedVector<std::string> b = a;
    EXPECT_TRUE(b.shares_with(a));
    EXPECT_EQ(&a[0], &b[0]);

    b.edit()[0] = "z";
    EXPECT_FALSE(b.shares_with(a));
    EXPECT_EQ(a.get(), Strings({ "x", "y" }));
    EXPECT_EQ(b.get(), Strings({ "z", "y" }));

    // One nobody shares changes in place.
    const std::string* at = &b[0];
    b.edit()[1] = "w";
    EXPECT_EQ(&b[0], at);
}

TEST(SharedVector, TakesOneOfItsOwnItems)
{
    SharedVector<std::string> a { "a long enough name to be on the heap" };
    for (int i = 0; i < 20; ++i) {
        a.push_back(a.front());
    }
    EXPECT_EQ(a.size(), 21u);
    EXPECT_EQ(std::ranges::count(a, a.front()), 21);
}

TEST(SharedVector, OfNoneReadsAsAnEmptyVector)
{
    SharedVector<std::string> a;
    EXPECT_TRUE(a.empty());
    EXPECT_EQ(a.begin(), a.end());
    EXPECT_TRUE(a.get().empty());
    EXPECT_THROW((void)a.at(0), std::out_of_range);
    EXPECT_EQ(a, SharedVector<std::string>(Strings { }));
    a.push_back("x");
    const SharedVector<std::string> b = a;
    a.clear();
    EXPECT_TRUE(a.empty());
    EXPECT_EQ(b.get(), Strings({ "x" }));
}

TEST(SharedVector, ComparesByContent)
{
    const SharedVector<std::string> a { "x" }, b { "x" }, c { "y" };
    EXPECT_FALSE(a.shares_with(b));
    EXPECT_EQ(a, b);
    EXPECT_NE(a, c);
}

// A vector of a temporary would dangle.
static_assert(!std::is_convertible_v<SharedVector<int>, const std::vector<int>&>);
static_assert(std::is_convertible_v<const SharedVector<int>&, const std::vector<int>&>);
static_assert(std::random_access_iterator<SharedItems<int>::const_iterator>);

TEST(SharedItems, SharesTheItemsOfAMap)
{
    dd::OrderedMap<std::string> map;
    map.set("a", "one");
    map.set("b", "two");
    SharedItems<std::string> items;
    items.push_back(map.get("a"));
    items.push_back(map.get("b"));
    items.push_back("three");
    EXPECT_EQ(&items[0], map.find("a"));

    SharedItems<std::string> copy = items;
    copy.update(0, [](std::string& s) { s += "!"; });
    copy.set(1, items.shared(2));
    EXPECT_EQ(Strings(copy.begin(), copy.end()), Strings({ "one!", "three", "three" }));
    EXPECT_EQ(Strings(items.begin(), items.end()), Strings({ "one", "two", "three" }));
    EXPECT_EQ(*map.find("a"), "one");

    // An item outlives the map it came from.
    map.erase("b");
    EXPECT_EQ(items[1], "two");
}

TEST(SharedItems, TakesItemsOut)
{
    SharedItems<std::string> items { "a", "b", "c", "d" };
    items.erase(std::ranges::find(items, "b"));
    EXPECT_EQ(Strings(items.begin(), items.end()), Strings({ "a", "c", "d" }));
    EXPECT_EQ(items.erase_if([](const std::string& s) { return s != "c"; }), 2u);
    EXPECT_EQ(items.size(), 1u);
    EXPECT_EQ(items.front(), "c");
    EXPECT_THROW((void)items.at(1), std::out_of_range);
}

TEST(SharedItems, ReadsInOrderAndComparesByContent)
{
    const SharedItems<std::string> items { "a", "b", "c" };
    const auto first = items.begin();
    EXPECT_EQ(items.end() - first, 3);
    EXPECT_EQ(first[2], "c");
    EXPECT_EQ(*(first + 1), "b");
    EXPECT_EQ(*(items.end() - 1), items.back());
    EXPECT_LT(first, items.end());
    EXPECT_EQ((first + 1)->size(), 1u);
    EXPECT_EQ(items, (SharedItems<std::string> { "a", "b", "c" }));
    EXPECT_FALSE(items == (SharedItems<std::string> { "a", "b" }));
    EXPECT_FALSE(items == (SharedItems<std::string> { "a", "b", "d" }));
}

} // namespace shared_vector_test
