// The JavaScript regex engine, against results V8 gives for the same patterns.

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/base/js_regex.hpp"
#include "helpers.hpp"

namespace js_regex_test {

using dd::js::Regex;

TEST(JsRegex, GroupsAndUndefined)
{
    Regex re("^(a)?(b+)(c)?$");
    auto m = re.exec("bb");
    ASSERT_TRUE(m);
    EXPECT_FALSE(m->has(1));
    EXPECT_EQ(m->str(2), "bb");
    EXPECT_FALSE(m->has(3));
}

TEST(JsRegex, LazyGreedyAndBacktracking)
{
    EXPECT_EQ(Regex("<(.+?)>").exec("<a><b>")->str(1), "a");
    EXPECT_EQ(Regex("<(.+)>").exec("<a><b>")->str(1), "a><b");
    EXPECT_EQ(Regex("^(\\w+)\\s*:\\s*(.*?)\\s*$").exec("key :  value  ")->str(2), "value");
    EXPECT_EQ(Regex("(x+x+)+y").exec("xxxxy")->str(0), "xxxxy");
}

TEST(JsRegex, RepeatedGroupCapturesReset)
{
    // /(?:(a)|b)+/.exec("ab") → [ 'ab', undefined ]
    auto m = Regex("(?:(a)|b)+").exec("ab");
    ASSERT_TRUE(m);
    EXPECT_FALSE(m->has(1));
}

TEST(JsRegex, MalformedUtf8IsOneByteEach)
{
    // A truncated sequence at the end: `.` takes one byte, and the match ends inside the input.
    const std::string truncated = "a\xE0\xBE";
    auto m = Regex("a.+").exec(truncated);
    ASSERT_TRUE(m);
    EXPECT_EQ(m->end(), truncated.size());
    EXPECT_FALSE(Regex(">").test(truncated)); // "\xE0\xBE" does not decode to '>'
    // A stray lead byte does not swallow the ASCII after it.
    const std::string stray = "\xF0"
                              "ab";
    m = Regex("b").exec(stray);
    ASSERT_TRUE(m);
    EXPECT_EQ(m->index(), 2u);
    m = Regex("(?<=a)b").exec(stray);
    ASSERT_TRUE(m);
    EXPECT_EQ(m->index(), 2u);
    // A stray continuation byte is a character of its own, for lookbehind too.
    m = Regex("(?<=.)b").exec("\x80"
                              "b");
    ASSERT_TRUE(m);
    EXPECT_EQ(m->index(), 1u);
    // An overlong encoding of 'A' is two bytes of U+FFFD, not an 'A'.
    EXPECT_FALSE(Regex("A").test("\xC1\x81"));
    EXPECT_TRUE(Regex("^.{2}$").test("\xC1\x81"));
    EXPECT_TRUE(Regex("\\bx").test("\xC1"
                                   "x"));
    EXPECT_TRUE(Regex("\\bx").test("a\x80"
                                   "x"));
    // F8..FF never start a sequence.
    EXPECT_TRUE(Regex("^.{4}$").test("\xF8\x90\x80\x80"));
    // A pattern reads malformed bytes as its input does.
    EXPECT_TRUE(Regex("caf\xE9").test("caf\xE9"));
}

TEST(JsRegex, RepeatedAlternativesOfRuns)
{
    // Each expectation is what V8 gives for the same pattern and input.
    struct Case {
        const char* pattern;
        const char* flags;
        const char* input;
        std::vector<std::optional<std::string>> groups; // empty: no match
        std::size_t index = 0;
    };
    const Case cases[] = {
        { R"(^"(?:[^"\\]|\\.)*"$)", "", R"("a\"b\\c")", { R"("a\"b\\c")" } },
        { R"(^"(?:[^"\\]|\\.)*"$)", "", R"("a\")", { } },
        { "(a|b)*c", "", "xababc", { "ababc", "b" }, 1 },
        { "(a|b)*", "", "abba", { "abba", "a" } },
        { "(a|b)*?b", "", "aab", { "aab", "a" } },
        { "(?:ab|a)*c", "", "aababc", { "aababc" } },
        { "^(?:ab|a)*abc$", "", "aababc", { "aababc" } },
        { "^(?:ab|a)*?abc$", "", "aababc", { "aababc" } },
        { "(?:ab){2,3}", "", "abababab", { "ababab" } },
        { "^(?:ab){2,3}$", "", "ab", { } },
        { "(x|y){0}z", "", "xz", { "z", std::nullopt }, 1 },
        { "^(?:a|b)+?$", "", "abab", { "abab" } },
        { "(a|bc)+(c)", "", "abcbcc", { "abcbcc", "bc", "c" } },
        { "^((?:a|b)*)(b)$", "", "aabb", { "aabb", "aab", "b" } },
        { "(?:\\s|,)+", "", "a ,, b", { " ,, " }, 1 },
        { "^(a|ab)*\\1c$", "", "abababc", { "abababc", "ab" } },
        { "^(?:(a|b)*x)*$", "", "abxx", { "abxx", std::nullopt } },
        { "(\xC3\xA9|\xD0\xB6)+", "i", "\xC3\x89\xD0\x96\xC3\xA9",
            { "\xC3\x89\xD0\x96\xC3\xA9", "\xC3\xA9" } },
    };
    for (const auto& c : cases) {
        SCOPED_TRACE(std::string("/") + c.pattern + "/" + c.flags + " on " + c.input);
        auto m = Regex(c.pattern, c.flags).exec(c.input);
        if (c.groups.empty()) {
            EXPECT_FALSE(m);
            continue;
        }
        ASSERT_TRUE(m);
        EXPECT_EQ(m->index(), c.index);
        ASSERT_EQ(m->size(), c.groups.size());
        for (std::size_t g = 0; g < c.groups.size(); ++g) {
            EXPECT_EQ(m->get(g), c.groups[g]) << "group " << g;
        }
    }
}

TEST(JsRegex, LongRepeatedGroupsDoNotOverflowTheStack)
{
    // Each iteration of a repeated group of runs must not take a stack frame of its own: a million
    // iterations would overflow an 8 MB stack.
    const std::string quoted = "\"" + std::string(1'000'000, 'a') + "\\\"\"";
    EXPECT_TRUE(Regex(R"(^"(?:[^"\\]|\\.)*"$)").test(quoted));
    const std::string ab(1'000'000, 'a');
    EXPECT_FALSE(Regex("^(a|b)*c$").test(ab));
    auto m = Regex("^(a|b)+").exec(ab);
    ASSERT_TRUE(m);
    EXPECT_EQ(m->end(), ab.size());
    EXPECT_EQ(m->str(1), "a");
}

TEST(JsRegex, SkipsStartsAndInputsThatCannotMatch)
{
    // exec skips the positions a match cannot start at and the inputs that lack text every match
    // holds; the results must be what trying every position gives (V8's, for these).
    EXPECT_EQ(Regex("(UP|DOWN)", "i").exec("go down")->index(), 3u);
    EXPECT_EQ(Regex("\\s+order\\s+-?\\d+$", "i").exec("A ORDER 2")->index(), 1u);
    EXPECT_FALSE(Regex("\\s+order\\s+-?\\d+$", "i").test("A ORDR 2"));
    EXPECT_TRUE(Regex("ok", "iu").test("o\xE2\x84\xAA")); // KELVIN SIGN folds to k
    EXPECT_FALSE(Regex("ok", "i").test("o\xE2\x84\xAA")); // but not without u
    EXPECT_EQ(Regex("(?<=ab)cd").exec("xabcd")->index(), 3u);
    EXPECT_EQ(Regex("a*").exec("bbb")->index(), 0u); // an empty match can start anywhere
    EXPECT_EQ(Regex("(?:)").exec("")->index(), 0u);
    EXPECT_EQ(Regex("^b", "m").exec("a\nb")->index(), 2u);
    EXPECT_EQ(Regex("\\bx").exec("a x")->index(), 2u);
    EXPECT_EQ(Regex("\\xE9t\\xE9").exec("\xC3\xA9t\xC3\xA9")->index(), 0u);
    EXPECT_EQ(Regex("[^a]b")
                  .exec("ab\xC3\xA9"
                        "b")
                  ->index(),
        2u);
    EXPECT_TRUE(Regex("ab").match_at(std::string_view("xab"), 1));
    EXPECT_FALSE(Regex("ab").match_at(std::string_view("xab"), 0));
    EXPECT_EQ(Regex("x(a)\\1").exec("--xaa")->index(), 2u);
    // From a later position: the required text before it does not count, a lookbehind still sees
    // it.
    EXPECT_FALSE(Regex("ab").exec("ab-x", 1));
    auto m = Regex("(?<=ab)cd").exec("abcd", 2);
    ASSERT_TRUE(m);
    EXPECT_EQ(m->index(), 2u);
    m = Regex("[^a]").exec("\x80"); // a malformed byte starts a match too
    ASSERT_TRUE(m);
    EXPECT_EQ(m->index(), 0u);
    // A first character under `i` and `iu`: only `iu` folds the KELVIN SIGN to k.
    EXPECT_TRUE(Regex("k", "iu").test("\xE2\x84\xAA"));
    EXPECT_FALSE(Regex("k", "i").test("\xE2\x84\xAA"));
    EXPECT_TRUE(Regex("\\u212A", "iu").test("K"));
    EXPECT_TRUE(Regex("K", "i").test("k"));
    EXPECT_FALSE(Regex("^b").test("ab"));
    EXPECT_EQ(Regex("\\s+AND\\s+", "i").split("MIT and Apache"),
        (std::vector<std::string> { "MIT", "Apache" }));
    EXPECT_EQ(Regex("ab").split("aaa"), (std::vector<std::string> { "aaa" }));
}

TEST(JsRegex, SkipsAlternativesAndLooksUpAscii)
{
    // An alternative is skipped when it cannot start with the next byte, a one-character node looks
    // ASCII up in a table, and a greedy repeat of one character keeps no list of positions while
    // every character it takes is one byte. Each expectation is what V8 gives.
    auto found = [](const char* pattern, const char* flags, std::string_view input) {
        auto m = Regex(pattern, flags).exec(input);
        return m ? m->str() : std::string("<none>");
    };
    EXPECT_EQ(found("(?:ab|ac|[x-z]q|)c", "i", "ACC"), "ACC");
    EXPECT_EQ(found("^(?:foo|bar|(?=b)ba)r", "", "bar"), "bar");
    EXPECT_EQ(found("(?:\\d+|[a-f]+)x", "", "12fx"), "fx");
    EXPECT_EQ(found("(?:\xC3\xA9|e)t", "", "\xC3\xA9t\xC3\xA9"), "\xC3\xA9t");
    EXPECT_EQ(found("(?:\xC3\xA9|e)t", "i", "\xC3\x89T"), "\xC3\x89T");
    EXPECT_EQ(found("(k|s)$", "iu", "\xE2\x84\xAA"), "\xE2\x84\xAA"); // KELVIN SIGN
    EXPECT_EQ(found("(?:a|b)?c", "", "c"), "c");
    EXPECT_EQ(found("(?:x|)(?:y|z)", "", "az"), "z");
    EXPECT_EQ(found("[a-c_]+", "i", "xxABc_d"), "ABc_");
    EXPECT_EQ(found("[^a-z]+", "i", "abcD12"), "12");
    EXPECT_EQ(found("[\\W\\d]+", "", "ab-12x"), "-12");
    EXPECT_EQ(found("[\\u017F]", "i", "s"), "<none>");
    EXPECT_EQ(found("\\w+\\s", "", "\xC3\xA9t\xC3\xA9 bon "), "bon ");
    EXPECT_EQ(found("\xC3\xA9+", "", "x\xC3\xA9\xC3\xA9\xC3\xA9!"), "\xC3\xA9\xC3\xA9\xC3\xA9");
    auto m = Regex("(.*)\xC3\xA9")
                 .exec("a\xC3\xA9"
                       "b\xC3\xA9"
                       "cd");
    ASSERT_TRUE(m);
    EXPECT_EQ(m->str(1),
        "a\xC3\xA9"
        "b");
    EXPECT_EQ(found("[^x]{2,3}y", "",
                  "\xC3\xA9"
                  "aby"),
        "\xC3\xA9"
        "aby");
    m = Regex("(\\S+?)c")
            .exec("\xC3\xA9"
                  "bbc");
    ASSERT_TRUE(m);
    EXPECT_EQ(m->str(1),
        "\xC3\xA9"
        "bb");
    // Malformed bytes are one character each, U+FFFD, for the skip and the repeat alike.
    EXPECT_EQ(found("(?:a|\\uFFFD)b", "",
                  "x\x80"
                  "b"),
        "\x80"
        "b");
    EXPECT_EQ(found("(?:a|[^a])+b", "",
                  "\xC3"
                  "x\xFF"
                  "b"),
        "\xC3"
        "x\xFF"
        "b");
    EXPECT_EQ(found(".+b", "",
                  "\xC3"
                  "a\x80"
                  "b"),
        "\xC3"
        "a\x80"
        "b");
    // The negated named classes, whose ASCII tables are built apart from the others.
    EXPECT_EQ(found("[\\D][\\P{L}][\\P{N}]", "iu", "1a!a"), "a!a");
    // A non-ASCII character that folds to ASCII under `iu`.
    EXPECT_EQ(found("(?:\\u017F|x)", "iu", "S"), "S");
    EXPECT_EQ(found("(?:\\u212A|x)$", "iu", "k"), "k");
    // A run of wide characters after narrow ones gives them back one at a time.
    m = Regex("^(.*)\xD0\xB1(.*)$")
            .exec("ab\xD0\xB0\xD0\xB1\xD0\xB2\xD0\xB1"
                  "c");
    ASSERT_TRUE(m);
    EXPECT_EQ(m->str(1), "ab\xD0\xB0\xD0\xB1\xD0\xB2");
    EXPECT_EQ(m->str(2), "c");
    EXPECT_EQ(found("[a-z]+", "",
                  "ab\xC3\xA9"
                  "c"),
        "ab"); // a wide character that does not match
    EXPECT_EQ(found("[^x]{1,3}", "", "a\xC3\xA9\xC3\xA9\xC3\xA9"), "a\xC3\xA9\xC3\xA9");
}

// Splitting tries a match at every position that can start one, and searches for the text every
// match holds once for the whole input, so its work grows linearly with the input.
TEST(Cost, RegexSplitRunsInLinearTime)
{
    const Regex re("\\s+AND\\s+", "i");
    auto seconds = [&](std::size_t n) {
        std::string text;
        while (text.size() < n) {
            text += "x "; // a start byte at every other position, the text at the end
        }
        text += "AND";
        return dd::test::fastest_seconds([&] { (void)re.split(text); }, 3);
    };
    const double small = seconds(20'000), large = seconds(80'000);
    EXPECT_LT(large, 9 * small + 0.01) << small << " s for 20k, " << large << " s for 80k";
}

TEST(JsRegex, UnicodeClassesAndWhitespace)
{
    Regex name("^[\\p{L}\\p{N}_.]+$", "u");
    EXPECT_TRUE(name.test("Пример_1.x"));
    EXPECT_TRUE(name.test("名前"));
    EXPECT_FALSE(name.test("a→b"));
    EXPECT_TRUE(Regex("^\\s+$").test("\xC2\xA0\t\xE3\x80\x80")); // NBSP, tab, ideographic space
    EXPECT_FALSE(Regex("^.$").test("\n"));
    EXPECT_TRUE(Regex("^.$", "s").test("\n"));
}

TEST(JsRegex, CaseInsensitiveAndBoundaries)
{
    EXPECT_TRUE(Regex("^skinparam\\b", "i").test("SkinParam x"));
    EXPECT_FALSE(Regex("^skinparam\\b", "i").test("skinparams"));
    EXPECT_TRUE(Regex("[a-z]+", "i").test("ABC"));
}

TEST(JsRegex, Lookaround)
{
    Regex re("(?<![\\w$])FOO(?![\\w])");
    EXPECT_EQ(re.replace("FOO $FOO aFOO FOO_ (FOO)", "X", true), "X $FOO aFOO FOO_ (X)");
    EXPECT_EQ(Regex("a(?=b)").exec("acab")->index(), 2u);
}

TEST(JsRegex, ReplaceAndSplit)
{
    EXPECT_EQ(Regex("(\\w+)@(\\w+)").replace("me@host", "$2 at $1 ($&) $$", false),
        "host at me (me@host) $");
    EXPECT_EQ(Regex("a*").replace("baaac", "-", true), "-b--c-");
    auto parts = Regex("\\r?\\n").split("a\r\nb\nc");
    EXPECT_EQ(parts, (std::vector<std::string> { "a", "b", "c" }));
    auto with = Regex("(-)|,").split_with_groups("a-b,c");
    ASSERT_EQ(with.size(), 5u);
    EXPECT_EQ(with[1], std::optional<std::string>("-"));
    EXPECT_FALSE(with[3].has_value());
    EXPECT_EQ(Regex("").split("abc"), (std::vector<std::string> { "a", "b", "c" }));
}

TEST(JsRegex, MatchAllAdvancesPastEmptyMatches)
{
    auto all = Regex("\\d*").match_all("1a22");
    ASSERT_EQ(all.size(), 4u); // "1", "", "22", ""
    EXPECT_EQ(all[2].str(), "22");
}

} // namespace js_regex_test
