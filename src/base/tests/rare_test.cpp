// Rare, the optional that takes a pointer while it is unset: it reads, copies and compares as a
// std::optional does.

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <type_traits>
#include <utility>

#include "diadraw/base/rare.hpp"

namespace rare_test {

using dd::Rare;
using Name = std::optional<std::string>;

static_assert(sizeof(Rare<std::string>) == sizeof(void*));
static_assert(std::is_nothrow_move_constructible_v<Rare<std::string>>);
static_assert(std::is_nothrow_move_assignable_v<Rare<std::string>>);
static_assert(std::is_convertible_v<const Rare<std::string>&, const Name&>);
static_assert(!std::is_convertible_v<Rare<std::string>, const Name&>);

namespace {

    /// Reads one as the model's functions do.
    std::string read(const Name& name) { return name ? *name : "none"; }

} // namespace

TEST(Rare, HoldsNothingUntilItIsGivenAValue)
{
    Rare<std::string> name;
    EXPECT_FALSE(name);
    EXPECT_FALSE(name.has_value());
    EXPECT_EQ(name, std::nullopt);
    EXPECT_EQ(name.value_or("other"), "other");
    name = "a literal";
    ASSERT_TRUE(name);
    EXPECT_EQ(*name, "a literal");
    EXPECT_EQ(name->size(), 9u);
    EXPECT_EQ(name.value_or("other"), "a literal");
    *name += "!";
    EXPECT_EQ(name, "a literal!");
    name.reset();
    EXPECT_FALSE(name);
    EXPECT_EQ(name.emplace(3, 'x'), "xxx");
    name = std::nullopt;
    EXPECT_FALSE(name);
}

TEST(Rare, ACopyHasAValueOfItsOwn)
{
    Rare<std::string> a = "one";
    Rare<std::string> b = a;
    *b = "two";
    EXPECT_EQ(a, "one");
    a = b;
    *b = "three";
    EXPECT_EQ(a, "two");
    const Rare<std::string>& self = a;
    a = self;
    EXPECT_EQ(a, "two");
    a = static_cast<const Name&>(a); // its own optional
    EXPECT_EQ(a, "two");
    a = *a; // its own value
    EXPECT_EQ(a, "two");
    a = { };
    EXPECT_FALSE(a);
}

TEST(Rare, AnotherValueTakesTheRoomOfTheOneBefore)
{
    Rare<std::string> a = "one";
    const std::string* held = &*a;
    a = std::string("two");
    EXPECT_EQ(&*a, held);
    EXPECT_EQ(a, "two");
}

TEST(Rare, MovingLeavesNothingBehind)
{
    Rare<std::string> a = "one";
    const std::string* held = &*a;
    const Rare<std::string> b = std::move(a);
    EXPECT_EQ(&*b, held); // not copied
    EXPECT_FALSE(a); // NOLINT(bugprone-use-after-move): what this test is about
}

TEST(Rare, IsReadAsAnOptionalWithoutACopy)
{
    const Rare<std::string> none;
    const Rare<std::string> one = "one";
    EXPECT_EQ(read(none), "none");
    EXPECT_EQ(read(one), "one");
    const Name& same = one;
    EXPECT_EQ(&*same, &*one);
    // NOLINTNEXTLINE(performance-unnecessary-copy-initialization): what this test is about
    const Name copy = one;
    EXPECT_EQ(copy, "one");
    // Of a Rare and an optional, whichever is meant.
    const Name other = "other";
    EXPECT_EQ(read(one ? one : other), "one");
    EXPECT_EQ(read(none ? none : other), "other");
}

TEST(Rare, TakesAndGivesUpAnOptional)
{
    Name name = "one";
    Rare<std::string> a;
    a = name;
    EXPECT_EQ(a, name);
    EXPECT_TRUE(name);
    a = Name();
    EXPECT_FALSE(a);
    EXPECT_NE(a, name);
    EXPECT_FALSE(Rare<std::string>(Name()));
    a = "two";
    name = a.take();
    EXPECT_EQ(name, "two");
    EXPECT_FALSE(a);
    EXPECT_FALSE(a.take());
}

TEST(Rare, ComparesAsAnOptionalDoes)
{
    const Rare<std::string> none;
    const Rare<std::string> one = "one";
    const Rare<std::string> empty = "";
    EXPECT_EQ(none, Rare<std::string>());
    EXPECT_EQ(one, Rare<std::string>("one"));
    EXPECT_NE(one, none);
    EXPECT_NE(none, empty);
    EXPECT_NE(none, "");
    EXPECT_EQ(empty, "");
    EXPECT_NE(one, std::string("two"));
    EXPECT_EQ(none, Name());
    EXPECT_NE(empty, Name());
    // The optional first: the compiler has the standard's operator== to choose from too.
    EXPECT_TRUE(Name() == none);
    EXPECT_FALSE(Name() != none);
    EXPECT_FALSE(Name() == one);
    EXPECT_TRUE(Name("one") == one);
    EXPECT_FALSE(Name("one") == none);
    EXPECT_TRUE(std::string("one") == one);
    EXPECT_FALSE(std::string() == none);
    EXPECT_TRUE(std::nullopt == none);
}

} // namespace rare_test
