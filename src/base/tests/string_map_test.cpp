// StringMap keeps the order keys were first set in, compares as a set of pairs, and erases.

#include <gtest/gtest.h>

#include <string>
#include <utility>
#include <vector>

#include "diadraw/base/string_map.hpp"

namespace string_map_test {

using dd::StringMap;

namespace {

    std::vector<std::pair<std::string, std::string>> pairs(const StringMap& m)
    {
        return { m.begin(), m.end() };
    }

} // namespace

TEST(StringMap, KeepsTheOrderKeysWereFirstSetIn)
{
    StringMap m { { "fill", "red" }, { "stroke", "blue" } };
    m.set("dashed", "true");
    m.set("fill", "green"); // replaced where it stands
    EXPECT_EQ(pairs(m),
        (std::vector<std::pair<std::string, std::string>> {
            { "fill", "green" }, { "stroke", "blue" }, { "dashed", "true" } }));
    ASSERT_NE(m.find("stroke"), nullptr);
    EXPECT_EQ(*m.find("stroke"), "blue");
    EXPECT_EQ(m.find("shape"), nullptr);
}

TEST(StringMap, ComparesThePairsInAnyOrder)
{
    const StringMap a { { "fill", "red" }, { "stroke", "blue" } };
    const StringMap b { { "stroke", "blue" }, { "fill", "red" } };
    EXPECT_EQ(a, b);
    EXPECT_NE(a, (StringMap { { "fill", "red" } }));
    EXPECT_NE(a, (StringMap { { "fill", "red" }, { "stroke", "green" } }));
}

TEST(StringMap, ALaterValueForAKeyWinsWhereTheKeyFirstStood)
{
    const StringMap m { { "fill", "red" }, { "stroke", "blue" }, { "fill", "green" } };
    EXPECT_EQ(pairs(m),
        (std::vector<std::pair<std::string, std::string>> {
            { "fill", "green" }, { "stroke", "blue" } }));
}

TEST(StringMap, ErasesAKeyAndSaysWhetherItWasThere)
{
    StringMap m { { "fill", "red" }, { "stroke", "blue" }, { "dashed", "true" } };
    EXPECT_TRUE(m.erase("stroke"));
    EXPECT_FALSE(m.erase("stroke"));
    EXPECT_EQ(pairs(m),
        (std::vector<std::pair<std::string, std::string>> {
            { "fill", "red" }, { "dashed", "true" } }));
    EXPECT_TRUE(m.erase("fill"));
    EXPECT_TRUE(m.erase("dashed"));
    EXPECT_TRUE(m.empty());
}

} // namespace string_map_test
