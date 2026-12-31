// OrderedMap: its order, its renames (one key, and several at once where one takes the key another
// gives up), its erase_if, for_each_entry, and copies that share a table until one changes.

#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <random>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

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

TEST(OrderedMap, ForEachEntryVisitsKeysAndValuesInOrder)
{
    std::string seen;
    numbers().for_each_entry(
        [&](std::string_view k, int v) { seen += std::string(k) + std::to_string(v); });
    EXPECT_EQ(seen, "a1b2c3");
}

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

TEST(OrderedMap, SettingAgainKeepsThePositionAndErasingGivesItUp)
{
    OrderedMap<int> m = numbers();
    m.set("a", 10);
    EXPECT_EQ(m.keys(), (std::vector<std::string> { "a", "b", "c" }));
    EXPECT_TRUE(m.erase("a"));
    EXPECT_FALSE(m.erase("a"));
    m.set("a", 100);
    EXPECT_EQ(m.keys(), (std::vector<std::string> { "b", "c", "a" }));
    EXPECT_EQ(*m.find("a"), 100);
}

TEST(OrderedMap, AnEmptyMapHoldsNothing)
{
    OrderedMap<int> m;
    EXPECT_TRUE(m.empty());
    EXPECT_TRUE(m.begin() == m.end());
    EXPECT_EQ(m.find("a"), nullptr);
    EXPECT_FALSE(m.erase("a"));
    EXPECT_FALSE(m.rename("a", "b"));
    m.rename_all({ { "a", "b" } });
    EXPECT_EQ(m.erase_if([](const std::string&, int) { return true; }), 0u);
    EXPECT_EQ(m, OrderedMap<int>());
    OrderedMap<int> emptied = numbers();
    EXPECT_EQ(emptied.erase_if([](const std::string&, int) { return true; }), 3u);
    EXPECT_EQ(emptied, m);
    emptied.set("a", 1);
    EXPECT_EQ(*emptied.find("a"), 1);
    const OrderedMap<int> taken = std::move(emptied);
    EXPECT_EQ(taken.size(), 1u);
}

TEST(OrderedMap, AChangeToACopyLeavesTheOthersAlone)
{
    const OrderedMap<int> original = numbers();
    const std::vector<std::string> abc { "a", "b", "c" };
    const auto change = [&](auto&& how) {
        OrderedMap<int> copy = original;
        how(copy);
        EXPECT_EQ(original.keys(), abc);
        for (int i = 0; i < 3; ++i) {
            const int* v = original.find(abc[static_cast<std::size_t>(i)]);
            ASSERT_NE(v, nullptr);
            EXPECT_EQ(*v, i + 1);
        }
        EXPECT_FALSE(copy == original);
    };
    change([](OrderedMap<int>& m) { m.set("b", 20); });
    change([](OrderedMap<int>& m) { m.set("d", 4); });
    change([](OrderedMap<int>& m) { m.erase("a"); });
    change([](OrderedMap<int>& m) { m.rename("a", "x"); });
    change([](OrderedMap<int>& m) { m.rename_all({ { "a", "b" }, { "b", "x" } }); });
    change([](OrderedMap<int>& m) {
        m.erase_if([](const std::string& key, int) { return key == "b"; });
    });
}

TEST(OrderedMap, AValueStaysWhereItIsWhileItsMapChanges)
{
    OrderedMap<int> m = numbers();
    const int* b = m.find("b");
    {
        const OrderedMap<int> before = m;
        m.set("c", 30); // a table of its own from here on
    }
    for (int i = 0; i < 100; ++i) {
        m.set("n" + std::to_string(i), i);
    }
    m.erase("a");
    EXPECT_EQ(m.find("b"), b);
    EXPECT_EQ(*b, 2);
}

TEST(OrderedMap, CopiesAreUsedFromSeveralThreads)
{
    // Each thread changes its own copy while the others read and let go of the table they share.
    OrderedMap<int> shared = numbers();
    std::vector<std::thread> threads;
    std::vector<int> sums(8);
    for (std::size_t t = 0; t < sums.size(); ++t) {
        threads.emplace_back([copy = shared, &sum = sums[t], t]() mutable {
            for (int round = 0; round < 200; ++round) {
                OrderedMap<int> own = copy;
                own.set("t", static_cast<int>(t));
                own.erase("a");
                sum = *own.find("t") + *copy.find("a") + static_cast<int>(own.size());
            }
        });
    }
    shared.set("a", 1000);
    for (std::thread& t : threads) {
        t.join();
    }
    for (std::size_t t = 0; t < sums.size(); ++t) {
        EXPECT_EQ(sums[t], static_cast<int>(t) + 4);
    }
}

TEST(OrderedMap, DoesWhatAPlainListDoes)
{
    using Plain = std::vector<std::pair<std::string, int>>;
    std::mt19937 random(7);
    const auto below = [&](std::size_t n) { return static_cast<std::size_t>(random() % n); };
    const auto name = [&] { return "k" + std::to_string(below(60)); };
    const auto at = [](Plain& plain, const std::string& key) {
        return std::find_if(
            plain.begin(), plain.end(), [&](const auto& e) { return e.first == key; });
    };
    OrderedMap<int> m;
    Plain plain;
    std::vector<std::pair<OrderedMap<int>, Plain>> kept; // copies, which must stay as they were
    const auto expect_same = [&](const OrderedMap<int>& map, Plain& list) {
        ASSERT_EQ(map.size(), list.size());
        auto it = map.begin();
        const std::vector<std::string> keys = map.keys();
        for (std::size_t i = 0; i < list.size(); ++i, ++it) {
            ASSERT_EQ(keys[i], list[i].first);
            ASSERT_EQ(*it, list[i].second);
            ASSERT_EQ(map.find(keys[i]), &*it);
        }
        for (int i = 0; i < 60; ++i) {
            const std::string key = "k" + std::to_string(i);
            ASSERT_EQ(map.contains(key), at(list, key) != list.end()) << key;
        }
    };
    for (int step = 0; step < 4000; ++step) {
        const std::string key = name();
        const auto found = at(plain, key);
        switch (below(8)) {
        case 0:
        case 1:
        case 2:
        case 3:
            m.set(key, step);
            if (found != plain.end()) {
                found->second = step;
            } else {
                plain.emplace_back(key, step);
            }
            break;
        case 4:
            ASSERT_EQ(m.erase(key), found != plain.end());
            if (found != plain.end()) {
                plain.erase(found);
            }
            break;
        case 5: {
            const std::string to = name();
            const bool can = found != plain.end() && (to == key || at(plain, to) == plain.end());
            ASSERT_EQ(m.rename(key, to), can);
            if (can) {
                found->first = to;
            }
            break;
        }
        case 6: {
            const int part = static_cast<int>(below(12));
            const auto gone = [&](int value) { return value % 12 == part; };
            const std::size_t erased
                = m.erase_if([&](const std::string&, int value) { return gone(value); });
            ASSERT_EQ(erased, std::erase_if(plain, [&](const auto& e) { return gone(e.second); }));
            break;
        }
        default: {
            std::vector<std::pair<std::string, std::string>> renames;
            for (std::size_t i = below(6); i > 0; --i) {
                renames.emplace_back(name(), name());
            }
            m.rename_all(renames);
            // All the old keys are given up first; then each takes its new one, if it is free.
            std::vector<std::pair<std::size_t, std::string>> moving;
            for (const auto& [from, to] : renames) {
                if (const auto e = at(plain, from); e != plain.end()) {
                    moving.emplace_back(static_cast<std::size_t>(e - plain.begin()), to);
                    e->first.clear();
                }
            }
            for (const auto& [i, to] : moving) {
                if (at(plain, to) == plain.end()) {
                    plain[i].first = to;
                }
            }
            std::erase_if(plain, [](const auto& e) { return e.first.empty(); });
            break;
        }
        }
        ASSERT_NO_FATAL_FAILURE(expect_same(m, plain)) << "step " << step;
        if (below(3) == 0) {
            kept.resize(std::min<std::size_t>(kept.size(), 3));
            kept.emplace(kept.begin(), m, plain);
        }
        for (auto& [map, list] : kept) {
            ASSERT_NO_FATAL_FAILURE(expect_same(map, list)) << "a copy, step " << step;
            ASSERT_EQ(map == m,
                list.size() == plain.size()
                    && std::all_of(list.begin(), list.end(), [&](const auto& e) {
                           const auto now = at(plain, e.first);
                           return now != plain.end() && now->second == e.second;
                       }));
        }
    }
}

} // namespace ordered_map_test
