// The walks from a kind to the kinds it is built on, and KindTable.

#include <gtest/gtest.h>

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/model/model.hpp"

namespace kinds_test {

using namespace dd;
using Names = std::vector<std::string>;

namespace {

    /// A kind `name` built on `base`, if any.
    KindDef kind(std::string name, std::optional<std::string> base = std::nullopt,
        std::optional<std::string> shape = std::nullopt)
    {
        KindDef out;
        out.name = std::move(name);
        out.base = std::move(base);
        out.shape = std::move(shape);
        return out;
    }

    /// A library with a port on a port, a closed kind that takes nothing in, and a loop of bases.
    /// Counts what it is asked in `asked`.
    KindBaseResolver library(int* asked = nullptr)
    {
        return { [asked](const std::string& k) -> std::optional<std::string> {
                    if (asked) {
                        ++*asked;
                    }
                    if (k == "lib:socket") {
                        return "port";
                    }
                    if (k == "lib:box") {
                        return "container";
                    }
                    if (k == "lib:x") {
                        return "lib:y";
                    }
                    return k == "lib:y" ? std::optional<std::string>("lib:x") : std::nullopt;
                },
            [](const std::string& k) { return k == "lib:box"; },
            [](const std::string& k) {
                return k == "lib:box" ? std::optional(false) : std::nullopt;
            } };
    }

    /// Declared kinds: a chain down to the library, one onto a port, a loop, and a line's kind.
    const std::vector<KindDef>& declared()
    {
        static const std::vector<KindDef> kinds = [] {
            std::vector<KindDef> out { kind("vault", "crate"), kind("crate", "lib:box", "cylinder"),
                kind("plug", "lib:socket"), kind("a", "b"), kind("b", "a", "hexagon"),
                kind("weak", "relationship"), kind("alone") };
            out[0].compartments = { { "top", { }, { }, { } }, { "low", "Low", { }, { } } };
            out[1].compartments = { { "low", "Under", { }, { } } };
            return out;
        }();
        return kinds;
    }

} // namespace

TEST(Kinds, TheTableAnswersAsTheFunctionsDo)
{
    const KindTable table(declared(), library());
    for (const char* k :
        { "vault", "crate", "plug", "a", "b", "weak", "alone", "lib:box", "lib:socket", "lib:x",
            "container", "port", "person", "relationship", "unknown", "" }) {
        EXPECT_EQ(table.lineage(k), kind_lineage(declared(), k, library())) << k;
        EXPECT_EQ(table.is_port(k), is_port_kind(declared(), k, library())) << k;
        EXPECT_EQ(table.can_contain(k), can_contain(declared(), k, library())) << k;
        // What the lineage says, as each question walks the bases without keeping them.
        const Names& lineage = table.lineage(k);
        const auto has = [&](std::string_view name) {
            return std::ranges::find(lineage, name) != lineage.end();
        };
        EXPECT_EQ(table.is_port(k), has("port")) << k;
        EXPECT_EQ(table.is_closed(k), has("lib:box")) << k;
        EXPECT_EQ(table.can_contain(k), !has("port") && !has("lib:box") && !has("person")) << k;
        Element by_table, by_list;
        by_table.kind = by_list.kind = k;
        if (const DeclaredKind* from = table.declared(k)) {
            apply_declared_kind(*from, by_table);
        }
        apply_declared_kind(declared(), by_list);
        EXPECT_EQ(by_table, by_list) << k;
        EXPECT_EQ(table.declared(k) != nullptr, find_kind(declared(), k) != nullptr) << k;
    }
}

TEST(Kinds, WhatAKindTakesFromThoseItIsBuiltOn)
{
    const KindTable table(declared(), library());
    EXPECT_EQ(table.lineage("vault"), (Names { "vault", "crate", "lib:box", "container" }));
    EXPECT_TRUE(table.is_closed("vault"));
    EXPECT_FALSE(table.can_contain("vault"));
    EXPECT_TRUE(table.is_port("plug"));
    EXPECT_FALSE(table.can_contain("plug"));
    EXPECT_FALSE(table.is_closed("plug"));
    EXPECT_TRUE(table.can_contain("container"));
    const DeclaredKind* vault = table.declared("vault");
    ASSERT_TRUE(vault);
    EXPECT_EQ(vault->kinds, (Names { "vault", "crate" }));
    EXPECT_EQ(vault->kind, "lib:box");
    EXPECT_EQ(vault->shape, "cylinder");
    const auto compartments = table.compartments("vault");
    ASSERT_TRUE(compartments);
    EXPECT_EQ(compartments, table.compartments("vault")); // one set for all of the kind
    ASSERT_EQ(compartments->list.size(), 2u); // the base's first, with the nearest title
    EXPECT_EQ(compartments->list[0].name, "low");
    EXPECT_EQ(compartments->list[0].title, "Low");
    const DeclaredKind* alone = table.declared("alone");
    ASSERT_TRUE(alone);
    EXPECT_FALSE(alone->kind);
}

TEST(Kinds, ALoopOfBasesEnds)
{
    EXPECT_EQ(kind_lineage(declared(), "a"), (Names { "a", "b" }));
    EXPECT_EQ(kind_lineage({ }, "lib:x", library()), (Names { "lib:x", "lib:y" }));
    EXPECT_EQ(kind_root(declared(), "a"), "a");
    EXPECT_FALSE(is_relationship_kind(declared(), "a"));
    Element e;
    e.kind = "a";
    apply_declared_kind(declared(), e);
    EXPECT_EQ(e.kind, "a");
    EXPECT_EQ(e.declared_kinds, (Names { "a", "b" }));
    EXPECT_EQ(e.shape, "hexagon");
}

TEST(Kinds, ALongChainEndsAtItsRootAndALongLoopEnds)
{
    std::vector<KindDef> kinds;
    for (int i = 0; i < 100; ++i) {
        kinds.push_back(kind("k" + std::to_string(i), "k" + std::to_string(i + 1)));
    }
    EXPECT_EQ(kind_root(kinds, "k0"), "k100");
    EXPECT_EQ(kind_lineage(kinds, "k0").size(), 101u);
    kinds.back().base = "k50"; // a loop further on than the kind itself
    EXPECT_EQ(kind_root(kinds, "k0"), "k0");
    EXPECT_EQ(kind_lineage(kinds, "k0").size(), 100u);
}

TEST(Kinds, TheTableAsksTheLibraryOnceForEachQuestion)
{
    int asked = 0;
    const KindTable table(declared(), library(&asked));
    for (int i = 0; i < 3; ++i) {
        EXPECT_TRUE(table.is_port("lib:socket"));
        EXPECT_FALSE(table.can_contain("lib:socket"));
    }
    EXPECT_EQ(asked, 2); // once for each question
}

TEST(Kinds, RulesShareTheTableTheyAreGiven)
{
    int asked = 0;
    const KindTable table(declared(), library(&asked));
    StyleRule rule;
    rule.kind = "container";
    rule.style.set("shape", "cube");
    const std::vector<StyleRule> rules { rule };
    const RuleIndex shared(rules, table), own(rules, declared(), library());
    EXPECT_EQ(shared.lineage("vault"), own.lineage("vault"));
    EXPECT_EQ(&shared.lineage("vault"), &table.lineage("vault"));
    // NOLINTNEXTLINE(performance-unnecessary-copy-initialization): a copy asks its own table
    const RuleIndex copy = own;
    EXPECT_NE(&copy.lineage("vault"), &own.lineage("vault"));
    EXPECT_EQ(asked, 1);
    Element e;
    e.kind = "vault";
    apply_rule_shape(shared, e);
    EXPECT_EQ(e.shape, "cube");
}

} // namespace kinds_test
