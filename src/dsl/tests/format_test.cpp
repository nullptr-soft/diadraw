// Formatting source text (format_source): indentation, spacing and blank lines change, the tokens
// and the lines they are on do not.

#include "diadraw/dsl/format.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/dsl/syntax.hpp"

namespace format_test {

namespace {

    using dd::dsl::format_source;
    using dd::dsl::FormatOptions;

    std::string fmt(std::string_view text, int indent = 2)
    {
        return format_source(text, FormatOptions { indent });
    }

    /// The text of every token and comment, in order: what formatting must not change.
    std::vector<std::string> tokens(const std::string& text)
    {
        std::vector<std::string> out;
        // The lexer's tokens: parse errors can span several tokens and the whitespace between them.
        auto tree = dd::dsl::lex_source(text);
        for (const auto& t : tree.tokens) {
            out.push_back(text.substr(t.from, t.to - t.from));
        }
        // Formatting drops the spaces at the end of a line, line comments' too.
        for (const auto& c : tree.comments) {
            std::string comment = text.substr(c.from, c.to - c.from);
            if (!c.block) {
                comment.erase(comment.find_last_not_of(" \t\r") + 1);
            }
            out.push_back(std::move(comment));
        }
        return out;
    }

    TEST(Format, IndentsByBraceDepth)
    {
        EXPECT_EQ(fmt("model {\nshop = system \"Shop\" {\n      web = container \"Web\"\n}\n}\n"),
            "model {\n  shop = system \"Shop\" {\n    web = container \"Web\"\n  }\n}\n");
    }

    TEST(Format, IndentSizeIsTheOption)
    {
        const std::string text = "model {\n a = process\n b = system {\n c = container\n }\n}\n";
        EXPECT_EQ(fmt(text, 4),
            "model {\n    a = process\n    b = system {\n        c = container\n    }\n}\n");
        EXPECT_EQ(fmt(text, 1), "model {\n a = process\n b = system {\n  c = container\n }\n}\n");
        // Out of range sizes are clamped.
        EXPECT_EQ(fmt("model {\na = process\n}\n", 0), "model {\n a = process\n}\n");
        EXPECT_EQ(fmt("model {\na = process\n}\n", 40), "model {\n        a = process\n}\n");
    }

    TEST(Format, SpacesTokens)
    {
        EXPECT_EQ(
            fmt("model{\n  a=process   \"A\"classifier\"T\"\n  a->b\"calls\"\n  x = a-->b\n}\n"),
            "model {\n  a = process \"A\" classifier \"T\"\n  a -> b \"calls\"\n  x = a --> "
            "b\n}\n");
        EXPECT_EQ(fmt("view v {\n  pin a at 10 ,20 size 30,40\n  route a -> b via 1,2 3 ,4\n}\n"),
            "view v {\n  pin a at 10, 20 size 30, 40\n  route a -> b via 1, 2 3, 4\n}\n");
        // `.` and `*` keep their spacing.
        EXPECT_EQ(fmt("model {\n  shop.web -> shop.db\n}\nview v of shop {\n  include  *\n}\n"),
            "model {\n  shop.web -> shop.db\n}\nview v of shop {\n  include *\n}\n");
    }

    TEST(Format, OneLineBlocks)
    {
        EXPECT_EQ(fmt("style container {fill \"#fff\"}\nmodel {}\nmodel { }\n"),
            "style container { fill \"#fff\" }\nmodel {}\nmodel { }\n");
    }

    TEST(Format, BlankLinesAndTrailingSpace)
    {
        EXPECT_EQ(fmt("\n\nmodel {   \n\n  a = process  \n\n\n\n  b = process\n\n}\n\n\n\nview v "
                      "{\n}\n\n"),
            "model {\n  a = process\n\n  b = process\n}\n\nview v {\n}\n");
    }

    TEST(Format, Comments)
    {
        EXPECT_EQ(fmt("model {\n// first\n  a = process     // trailing   \n /* block */ b = "
                      "process\n}\n"),
            "model {\n  // first\n  a = process // trailing\n  /* block */ b = process\n}\n");
        // A block comment's later lines move with its first.
        EXPECT_EQ(fmt("model {\n      /* one\n         two */\n}\n"),
            "model {\n  /* one\n     two */\n}\n");
    }

    TEST(Format, ContinuedStatementsIndentOneMore)
    {
        EXPECT_EQ(fmt("model {\n  a = container \"A\"\n   classifier \"T\"\n      tag \"x\"\n  b = "
                      "process\n}\n"),
            "model {\n  a = container \"A\"\n    classifier \"T\"\n    tag \"x\"\n  b = "
            "process\n}\n");
        // Read from the indentation as written, as the parser reads it: a line indented under a
        // statement stays under it, mistake or not, and one that is not stays a statement of its
        // own.
        EXPECT_EQ(fmt("model {\n    a = container \"A\"\n     b = process\n  tag \"x\"\n}\n"),
            "model {\n  a = container \"A\"\n    b = process\n  tag \"x\"\n}\n");
        // The lines after a block's `{` start statements afresh, whatever the line of the `{`.
        EXPECT_EQ(fmt("model { a = process\n      b = process\n}\n"),
            "model { a = process\n  b = process\n}\n");
        // A `{` that starts a line goes on with its declaration, at any indentation, and sits at
        // the declaration's.
        EXPECT_EQ(fmt("model {\n  a = system\n      {\n    b = process\n  }\n}\n"),
            "model {\n  a = system\n  {\n    b = process\n  }\n}\n");
    }

    TEST(Format, BlockStringsMoveWithTheirLine)
    {
        const std::string text = "model {\n"
                                 "        db = container \"DB\" description \"\"\"\n"
                                 "          Orders and their lines.\n"
                                 "\n"
                                 "            Archived after two years.\n"
                                 "        \"\"\"\n"
                                 "}\n";
        const std::string formatted = fmt(text);
        EXPECT_EQ(formatted,
            "model {\n"
            "  db = container \"DB\" description \"\"\"\n"
            "    Orders and their lines.\n"
            "\n"
            "      Archived after two years.\n"
            "  \"\"\"\n"
            "}\n");
        auto before = dd::dsl::parse(text), after = dd::dsl::parse(formatted);
        ASSERT_NE(before.model.elements.find("db"), nullptr);
        ASSERT_NE(after.model.elements.find("db"), nullptr);
        EXPECT_EQ(after.model.elements.find("db")->description,
            before.model.elements.find("db")->description);
        EXPECT_EQ(before.model.elements.find("db")->description,
            "Orders and their lines.\n\n  Archived after two years.");
    }

    TEST(Format, BlockStringsThatCannotMoveStay)
    {
        // Text on the opening line counts towards the shared indentation, so the lines stay.
        const std::string text
            = "model {\n    a = process description \"\"\"first\n      second\"\"\"\n}\n";
        EXPECT_EQ(
            fmt(text), "model {\n  a = process description \"\"\"first\n      second\"\"\"\n}\n");
        // A line with too little indentation to move left: nothing moves.
        const std::string shallow
            = "model {\n        a = process description \"\"\"\n  x\n        \"\"\"\n}\n";
        EXPECT_EQ(
            fmt(shallow), "model {\n  a = process description \"\"\"\n  x\n        \"\"\"\n}\n");
    }

    TEST(Format, UnclosedTextIsKept)
    {
        EXPECT_EQ(fmt("model {\n      a = process description \"\"\"\n   never closed  \n"),
            "model {\n  a = process description \"\"\"\n   never closed  \n");
        EXPECT_EQ(fmt("model {\n   /* open\n"), "model {\n  /* open\n");
        // An unclosed string runs to the end of its line, spaces included.
        EXPECT_EQ(fmt("model {\n      a = process \"unclosed   \n}\n"),
            "model {\n  a = process \"unclosed   \n}\n");
    }

    TEST(Format, TextThatDoesNotParse)
    {
        EXPECT_EQ(fmt("model {\n      a = = \n   }}}\nview v {\n include *\n}\n"),
            "model {\n  a = =\n}}}\nview v {\n  include *\n}\n");
    }

    /// Formats `text` and checks what must hold for any input: the same model and diagnostics, the
    /// same tokens, and nothing more to change the second time.
    void expect_safe(const std::string& text)
    {
        const std::string formatted = fmt(text);
        auto before = dd::dsl::parse(text), after = dd::dsl::parse(formatted);
        EXPECT_EQ(dd::dsl::print(after.model), dd::dsl::print(before.model)) << text;
        EXPECT_EQ(after.diagnostics.size(), before.diagnostics.size()) << text;
        EXPECT_EQ(tokens(formatted), tokens(text)) << text;
        EXPECT_EQ(fmt(formatted), formatted) << text;
    }

    TEST(Format, BrokenTextKeepsItsMeaning)
    {
        // A `\` ending an unclosed string escapes the line break: nothing may move it next to one.
        expect_safe("model {\n  a = process \"abc\\ \n  b = process \"B\"\n}\n");
        expect_safe("model {\n  a = process \"abc\\\t\n  b = process \"B\"\n}\n");
        expect_safe("model {\n  a = process \"x\\");
        EXPECT_EQ(fmt("model {\n  a = process \"x\\"), "model {\n  a = process \"x\\");
        // The same with `\r\n` line endings, and mixed ones.
        expect_safe("model {\r\n  a = process \"unclosed  \r\n  b = process\r\n}\r\n");
        expect_safe("model {\r\n  a = process \"abc\\\r\n  b = process \"B\"\r\n}\r\n");
        expect_safe("model {\n  a = process \"unclosed  \r\n  b = process\r\n}\r\n");
        expect_safe("model {\n  a = process \"abc\\\r\n  b = process \"B\"\r\n}\r\n");
        EXPECT_EQ(fmt("model {\r\n  a = process \"unclosed  \r\n  b = process\r\n}\r\n"),
            "model {\r\n  a = process \"unclosed  \r\n  b = process\r\n}\r\n");
        // Line endings come from the first line the output keeps, not from a dropped blank line.
        expect_safe("\n/* a\r\n b */\r\nmodel {\r\n}\r\n");
        expect_safe("\nmodel { a = process \"u\\\r\n  b = process \"B\"\r\n}\r\n");
        expect_safe("\n  a = process \"u\r\n  b = process\r\n");
        // Cut or stray UTF-8.
        expect_safe("model {\n  a = process\n}\n\xF0");
        expect_safe("model {\n  a = process \xF0\n  b = process\n}\n");
        expect_safe("model {\n  a = process \x80 \"B\"\n}\n");
        // A lone `\r` in a block string's line is no blank line to lowering.
        expect_safe("model {\n        a = process description \"\"\"\n          one\n\r   \n       "
                    " \"\"\"\n}\n");
        // An unclosed block comment or block string runs to the end.
        expect_safe("model {\n      /* open\n  a = process\n");
    }

    TEST(Format, NoBlankLineAfterABraceAndAComment)
    {
        EXPECT_EQ(fmt("model { // the model\n\n  a = process\n}\n"),
            "model { // the model\n  a = process\n}\n");
        EXPECT_EQ(fmt("model { /* the model */\n\n  a = process\n}\n"),
            "model { /* the model */\n  a = process\n}\n");
    }

    TEST(Format, LineEndingsAndByteOrderMark)
    {
        EXPECT_EQ(fmt("model {\r\n a = process\r\n}\r\n"), "model {\r\n  a = process\r\n}\r\n");
        EXPECT_EQ(
            fmt("\xEF\xBB\xBFmodel {\n a = process\n}"), "\xEF\xBB\xBFmodel {\n  a = process\n}\n");
        EXPECT_EQ(fmt(""), "");
        EXPECT_EQ(fmt("  \n\n "), "");
    }

    TEST(Format, ScenarioFrames)
    {
        EXPECT_EQ(fmt("model {\ns = scenario \"S\" {\nalt \"ok\" {\na -> b \"x\"\n} else \"no\" "
                      "{\nb -> a \"y\"\n}\n}\n}\n"),
            "model {\n  s = scenario \"S\" {\n    alt \"ok\" {\n      a -> b \"x\"\n    } else "
            "\"no\" {\n      b -> a \"y\"\n    }\n  }\n}\n");
    }

    TEST(Format, TheGuidesExample)
    {
        // docs/guide/formatting.md shows this before and after.
        EXPECT_EQ(fmt("model {\n    customer=person \"Customer\"\n  shop = system \"Shop\" {\n  "
                      "web = container \"Web app\"   "
                      "classifier \"React\"\n      }\ncustomer->shop.web \"places order\"   // the "
                      "main flow\n}\n"),
            "model {\n  customer = person \"Customer\"\n  shop = system \"Shop\" {\n    web = "
            "container \"Web app\" "
            "classifier \"React\"\n  }\n  customer -> shop.web \"places order\" // the main "
            "flow\n}\n");
    }

    // ── Wrapping properties ──────────────────────────────────────────────────────────────────────

    using dd::dsl::Wrap;

    std::string wrap(
        std::string_view text, Wrap mode, int width = dd::dsl::kDefaultMaxWidth, int indent = 2)
    {
        return format_source(text, FormatOptions { indent, mode, width });
    }

    TEST(FormatWrap, AlwaysPutsEachPropertyOnItsOwnLine)
    {
        // The example the option was asked with: the properties line up under the kind.
        EXPECT_EQ(wrap("model {\nn1_0 = process \"1.0\" shape ellipse tag \"blue ellipse\" prop "
                       "\"drawio.id\" \"4\"\n}\n",
                      Wrap::Always),
            "model {\n"
            "  n1_0 = process \"1.0\"\n"
            "         shape ellipse\n"
            "         tag \"blue ellipse\"\n"
            "         prop \"drawio.id\" \"4\"\n"
            "}\n");
        // One property stays on the head's line, and a wrapped one comes back to it.
        EXPECT_EQ(wrap("model {\n  a = process \"A\"\n    tag \"x\"\n}\n", Wrap::Always),
            "model {\n  a = process \"A\" tag \"x\"\n}\n");
    }

    TEST(FormatWrap, RelationshipsIndentOneLevel)
    {
        EXPECT_EQ(
            wrap("model {\na -> b \"calls\" tag \"x\" prop \"k\" \"v\"\n}\n", Wrap::Always, 100, 4),
            "model {\n    a -> b \"calls\"\n        tag \"x\"\n        prop \"k\" \"v\"\n}\n");
        // A relationship with an id lines up after its `=`.
        EXPECT_EQ(wrap("model {\nr = a -> b tag \"x\" tag \"y\"\n}\n", Wrap::Always),
            "model {\n  r = a -> b\n      tag \"x\"\n      tag \"y\"\n}\n");
    }

    TEST(FormatWrap, LongWrapsOnlyPastTheWidth)
    {
        const std::string text = "model {\n  a = process \"A\" tag \"x\" tag \"y\"\n}\n"; // 33 wide
        EXPECT_EQ(wrap(text, Wrap::Long, 33), text);
        EXPECT_EQ(wrap(text, Wrap::Long, 32),
            "model {\n  a = process \"A\"\n      tag \"x\"\n      tag \"y\"\n}\n");
        // Short enough again: back on one line.
        EXPECT_EQ(wrap(wrap(text, Wrap::Long, 32), Wrap::Long, 33), text);
        // A body's ` {` counts towards the width and stays on the last line.
        const std::string body
            = "model {\n  s = system \"S\" tag \"x\" tag \"y\" {\n    w = container\n  }\n}\n";
        EXPECT_EQ(wrap(body, Wrap::Long, 34), body); // 34 wide with its ` {`
        EXPECT_EQ(wrap(body, Wrap::Long, 33),
            "model {\n  s = system \"S\"\n      tag \"x\"\n      tag \"y\" {\n    w = container\n  "
            "}\n}\n");
        // Width counts characters, not bytes.
        const std::string wide
            = "model {\n  a = process \"\u00e9\u00e9\" tag \"x\"\n}\n"; // 26 wide, 28 bytes
        EXPECT_EQ(wrap(wide, Wrap::Long, 26), wide);
    }

    TEST(FormatWrap, NeverKeepsTheLines)
    {
        const std::string text = "model {\n  a = process \"A\" tag \"x\" tag \"y\"\n}\n";
        EXPECT_EQ(wrap(text, Wrap::Never, 20), text);
    }

    TEST(FormatWrap, StatementsThatKeepTheirLines)
    {
        // A comment or a block string among the properties.
        for (const std::string text : {
                 "model {\n  a = process \"A\" // note\n    tag \"x\" tag \"y\"\n}\n",
                 "model {\n  a = process \"A\" tag \"x\" description \"\"\"\n    text\n  \"\"\" "
                 "tag \"y\"\n}\n",
             }) {
            EXPECT_EQ(wrap(text, Wrap::Always), fmt(text)) << text;
        }
        // A comment after the last property moves with it.
        EXPECT_EQ(wrap("model {\n  a = process tag \"x\" tag \"y\" // note\n}\n", Wrap::Always),
            "model {\n  a = process\n      tag \"x\"\n      tag \"y\" // note\n}\n");
    }

    /// Wrapping keeps the model, the diagnostics and the tokens, and a second run changes nothing.
    void expect_wrap_safe(const std::string& text, Wrap mode, int width)
    {
        const std::string formatted = wrap(text, mode, width);
        auto before = dd::dsl::parse(text), after = dd::dsl::parse(formatted);
        EXPECT_EQ(dd::dsl::print(after.model), dd::dsl::print(before.model)) << text;
        EXPECT_EQ(after.diagnostics.size(), before.diagnostics.size()) << text;
        EXPECT_EQ(tokens(formatted), tokens(text)) << text;
        EXPECT_EQ(wrap(formatted, mode, width), formatted) << text;
    }

    TEST(FormatWrap, LineSensitiveClausesKeepTheirMeaning)
    {
        // Ends take the facts on their line, and facts their value on theirs.
        for (Wrap mode : { Wrap::Long, Wrap::Always }) {
            expect_wrap_safe("model {\n  a -> b \"x\" source \"order\" multiplicity \"1\" "
                             "composite target \"line\" navigable\n}\n",
                mode, 20);
            expect_wrap_safe("model {\n  a -> b\n    source \"order\"\n    target navigable\n  "
                             "shared = process\n}\n",
                mode, 20);
            expect_wrap_safe("import \"bpmn\" as bpmn\nmodel {\n  t = bpmn:event \"T\" trigger "
                             "timer tag \"x\"\n}\n",
                mode, 20);
            expect_wrap_safe(
                "model {\n  a = process\n    tag \"x\"\n  b person \"B\" tag \"y\"\n}\n", mode, 20);
        }
    }

    TEST(FormatWrap, CompartmentLinesAndEndsStayOnTheirOwnLines)
    {
        // As print() writes them: one level in when the statement is not split, lined up when it
        // is.
        const std::string cls = "model {\n  a = uml:class \"Account\" tag \"x\"\n    attribute "
                                "\"id: int\"\n    method \"close()\"\n}\n";
        EXPECT_EQ(wrap(cls, Wrap::Long, 1000), cls);
        EXPECT_EQ(wrap(cls, Wrap::Long, 20),
            "model {\n  a = uml:class \"Account\"\n      tag \"x\"\n      attribute \"id: int\"\n"
            "      method \"close()\"\n}\n");
        EXPECT_EQ(wrap("model {\n  r = a -> b target navigable\n}\n", Wrap::Long, 1000),
            "model {\n  r = a -> b\n    target navigable\n}\n");
        // Always counts only the properties that can join the head: one stays on it.
        EXPECT_EQ(wrap(cls, Wrap::Always), cls);
        // Long measures every line, not only the head's: properties written after an end land on
        // its line.
        const std::string after_end = "model {\n  q = a -> b \"q\" target \"line\" tag \"x\" prop "
                                      "\"k\" \"a long value\"\n}\n";
        EXPECT_EQ(wrap(after_end, Wrap::Long, 40),
            "model {\n  q = a -> b \"q\"\n      target \"line\"\n      tag \"x\"\n      prop \"k\" "
            "\"a long value\"\n}\n");
        EXPECT_EQ(wrap(after_end, Wrap::Long, 60),
            "model {\n  q = a -> b \"q\"\n    target \"line\" tag \"x\" prop \"k\" \"a long "
            "value\"\n}\n");
    }

    TEST(FormatWrap, OneStatementKeepsItsLinesAndTheOthersStillWrap)
    {
        // `loop` at a line's start would read differently, so `t` keeps its lines: `z` and `y`
        // wrap.
        const std::string bad = "  t = bpmn:task \"T\" loop\n    tag \"x\"\n";
        const std::string text
            = "import \"bpmn\" as bpmn\nmodel {\n  z = process \"Z\" tag \"a\" tag \"b\"\n" + bad
            + "  y = process \"Y\" tag \"c\" tag \"d\"\n}\n";
        const std::string wrapped = wrap(text, Wrap::Always);
        EXPECT_NE(wrapped.find("  z = process \"Z\"\n      tag \"a\"\n"), std::string::npos)
            << wrapped;
        EXPECT_NE(wrapped.find("  y = process \"Y\"\n      tag \"c\"\n"), std::string::npos)
            << wrapped;
        expect_wrap_safe(text, Wrap::Always, 100);
        // Many such statements at once.
        std::string many = "import \"bpmn\" as bpmn\nmodel {\n";
        for (int i = 0; i < 12; ++i) {
            many += bad;
        }
        many += "  z = process \"Z\" tag \"a\" tag \"b\"\n}\n";
        EXPECT_NE(wrap(many, Wrap::Always).find("  z = process \"Z\"\n      tag \"a\"\n"),
            std::string::npos);
        expect_wrap_safe(many, Wrap::Always, 100);
    }

    TEST(FormatWrap, TextWithMistakes)
    {
        // With the broken `use`, a statement's lines are still its own, so `z` wraps; and `t`'s
        // fact cut short (`loop`) reads the same on a line indented under it, so `t` wraps too.
        const std::string text = "use bpmn\nmodel {\n  z = process \"Z\" tag \"a\" tag \"b\"\n  t "
                                 "= bpmn:task \"T\" loop\n"
                                 "    tag \"x\"\n}\n";
        expect_wrap_safe(text, Wrap::Always, 100);
        EXPECT_EQ(wrap(text, Wrap::Always),
            "use bpmn\nmodel {\n  z = process \"Z\"\n      tag \"a\"\n      tag \"b\"\n"
            "  t = bpmn:task \"T\"\n      loop\n      tag \"x\"\n}\n");
        // A parse error among the properties: the statement keeps its lines.
        const std::string error = "model {\n  a = process \"A\" tag = \"x\"\n    tag \"y\"\n  b = "
                                  "process tag \"c\" tag \"d\"\n}\n";
        expect_wrap_safe(error, Wrap::Always, 100);
        EXPECT_NE(
            wrap(error, Wrap::Always).find("  b = process\n      tag \"c\"\n"), std::string::npos)
            << wrap(error, Wrap::Always);
    }

    // ── Grouping ─────────────────────────────────────────────────────────────────────────────────

    std::string grouped(std::string_view text, Wrap mode = Wrap::Never)
    {
        FormatOptions options;
        options.wrap = mode;
        options.group = true;
        return format_source(text, options);
    }

    std::vector<std::string> sorted_tokens(const std::string& text)
    {
        std::vector<std::string> out = tokens(text);
        std::sort(out.begin(), out.end());
        return out;
    }

    /// Grouping keeps the tokens (in another order), the model and the diagnostics, and a second
    /// run changes nothing.
    void expect_group_safe(const std::string& text, Wrap mode = Wrap::Never)
    {
        const std::string formatted = grouped(text, mode);
        auto before = dd::dsl::parse(text), after = dd::dsl::parse(formatted);
        EXPECT_EQ(dd::dsl::print(after.model), dd::dsl::print(before.model)) << text << "\n---\n"
                                                                             << formatted;
        EXPECT_EQ(after.diagnostics.size(), before.diagnostics.size()) << text << "\n---\n"
                                                                       << formatted;
        EXPECT_EQ(sorted_tokens(formatted), sorted_tokens(text)) << text;
        EXPECT_EQ(grouped(formatted, mode), formatted) << "not idempotent:\n" << formatted;
    }

    // Statements at different indentations are indented first: moved as they were, under one
    // indented less, a statement would continue it.
    TEST(FormatGroup, StatementsAreIndentedBeforeTheyMove)
    {
        const std::string text = "model {\n    a -> b\n    b = process\n  a = process\n}\n";
        expect_group_safe(text);
        EXPECT_EQ(grouped(text), "model {\n  b = process\n  a = process\n\n  a -> b\n}\n");
    }

    TEST(FormatGroup, ElementsThenLinesThenScenarios)
    {
        const std::string text
            = "model {\n  a = process \"A\"\n  a -> b \"calls\"\n  b = process \"B\"\n"
              "  login = scenario \"Log in\" {\n    a -> b \"hi\"\n  }\n  c = process\n  b -> "
              "c\n}\n";
        EXPECT_EQ(grouped(text),
            "model {\n  a = process \"A\"\n  b = process \"B\"\n  c = process\n\n  a -> b "
            "\"calls\"\n  b -> c\n\n"
            "  login = scenario \"Log in\" {\n    a -> b \"hi\"\n  }\n}\n");
        expect_group_safe(text);
        // Off, nothing moves.
        EXPECT_EQ(fmt(text), text);
    }

    TEST(FormatGroup, GroupedTextKeepsItsBlankLines)
    {
        const std::string text = "model {\n  push = start\n\n  group \"Build\" {\n    install = "
                                 "process\n  }\n\n  done = end\n\n"
                                 "  push -> install\n  install -> done\n}\n";
        EXPECT_EQ(grouped(text), text);
        // A body already in order still gets the blank line between two groups.
        EXPECT_EQ(grouped("model {\n  a = process\n  a -> b\n}\n"),
            "model {\n  a = process\n\n  a -> b\n}\n");
        // Blank lines inside a group stay; one goes between two groups whatever the source had.
        EXPECT_EQ(grouped("model {\n  a = process\n\n  b = process\n  a -> b\n  c = process\n}\n"),
            "model {\n  a = process\n\n  b = process\n  c = process\n\n  a -> b\n}\n");
    }

    TEST(FormatGroup, CommentsMoveWithTheirStatement)
    {
        const std::string text
            = "model { // the shop\n  // who buys\n  a = person \"A\" // trailing\n\n  // the main "
              "flow\n"
              "  a -> b\n  /* the shop */\n  b = system \"B\"\n  // the end\n}\n";
        EXPECT_EQ(grouped(text),
            "model { // the shop\n  // who buys\n  a = person \"A\" // trailing\n  /* the shop */\n"
            "  b = system \"B\"\n\n  // the main flow\n  a -> b\n  // the end\n}\n");
        expect_group_safe(text);
    }

    TEST(FormatGroup, NestedBodies)
    {
        const std::string text = "model {\n  s = system {\n    w = container\n    w -> d\n    d = "
                                 "container\n  }\n  u = person\n  u -> s.w\n"
                                 "  x = system {\n    p = container\n  }\n}\n";
        EXPECT_EQ(grouped(text),
            "model {\n  s = system {\n    w = container\n    d = container\n\n    w -> d\n  }\n  u "
            "= person\n"
            "  x = system {\n    p = container\n  }\n\n  u -> s.w\n}\n");
        expect_group_safe(text);
    }

    TEST(FormatGroup, ALineStaysBeforeABodyWithLines)
    {
        // The model lists lines in the order written, nested ones too: `u -> s` cannot move past
        // `s`, whose body has a line, so that body stays in its order, and the nested one is
        // grouped.
        const std::string text = "model {\n  u = person\n  u -> s\n  s = system {\n    w -> d\n    "
                                 "w = container\n    d = container\n  }\n}\n";
        EXPECT_EQ(grouped(text),
            "model {\n  u = person\n  u -> s\n  s = system {\n    w = container\n    d = "
            "container\n\n"
            "    w -> d\n  }\n}\n");
        expect_group_safe(text);
        // An element whose body has no lines is passed.
        expect_group_safe("model {\n  u -> s\n  s = system {\n    w = container\n  }\n  t = system "
                          "{\n    v -> w\n  }\n}\n");
    }

    TEST(FormatGroup, BlockStringsAndCrLf)
    {
        const std::string text = "model {\r\n  a -> b\r\n  b = process \"B\" description "
                                 "\"\"\"\r\n      two\r\n        lines\r\n      \"\"\"\r\n}\r\n";
        EXPECT_EQ(grouped(text),
            "model {\r\n  b = process \"B\" description \"\"\"\r\n      two\r\n        lines\r\n"
            "      \"\"\"\r\n\r\n  a -> b\r\n}\r\n");
        expect_group_safe(text);
    }

    TEST(FormatGroup, WithWrap)
    {
        const std::string text
            = "model {\n  a -> b tag \"x\" tag \"y\"\n  b = process \"B\" tag \"x\" tag \"y\"\n}\n";
        EXPECT_EQ(grouped(text, Wrap::Always),
            "model {\n  b = process \"B\"\n      tag \"x\"\n      tag \"y\"\n\n  a -> b\n    tag "
            "\"x\"\n    tag \"y\"\n}\n");
        expect_group_safe(text, Wrap::Always);
    }

    TEST(FormatGroup, BodiesItCannotReadStayInOrder)
    {
        // A statement after another on one line, text that does not parse, an unclosed body: that
        // body keeps its order, and the others are still grouped.
        for (const std::string body : { "  a -> b\n  b = process c = process\n",
                 "  a -> b\n  b = process = =\n", "  a -> b\n  b = process\n  ]\n" }) {
            const std::string text
                = "model {\n" + body + "}\nmodel {\n  x -> y\n  y = process\n}\n";
            const std::string out = grouped(text);
            EXPECT_EQ(out.substr(0, out.find("}\nmodel")),
                fmt(text).substr(0, fmt(text).find("}\nmodel")))
                << out;
            EXPECT_NE(out.find("model {\n  y = process\n\n  x -> y\n}\n"), std::string::npos)
                << out;
            EXPECT_EQ(sorted_tokens(out), sorted_tokens(text));
        }
        // A `}` on the last statement's line would follow another statement: the body stays.
        const std::string closed_on_line
            = "model {\n  a -> b /* spans\n  two */\n  b = process }\n";
        EXPECT_EQ(grouped(closed_on_line), fmt(closed_on_line));
        const std::string sorted_closed_on_line = "model {\n  b = process\n  a -> b }\n";
        EXPECT_EQ(grouped(sorted_closed_on_line), fmt(sorted_closed_on_line));
        const std::string unclosed = "model {\n  a -> b\n  b = process\n";
        EXPECT_EQ(grouped(unclosed), fmt(unclosed));
        // A view's statements are not grouped.
        const std::string view = "view v {\n  include *\n  layout layered\n  exclude a\n}\n";
        EXPECT_EQ(grouped(view), view);
    }

    // ── The sample documents ─────────────────────────────────────────────────────────────────────

    std::vector<std::string> corpus()
    {
        std::vector<std::filesystem::path> files;
        for (const auto& entry : std::filesystem::directory_iterator(DIADRAW_CORPUS_DIR)) {
            if (entry.path().extension() == ".draw") {
                files.push_back(entry.path());
            }
        }
        std::sort(files.begin(), files.end());
        std::vector<std::string> out;
        for (const auto& f : files) {
            std::ifstream in(f, std::ios::binary);
            std::ostringstream text;
            text << in.rdbuf();
            out.push_back(text.str());
        }
        return out;
    }

    TEST(Format, SampleDocumentsKeepTheirMeaning)
    {
        const auto files = corpus();
        ASSERT_FALSE(files.empty());
        for (const auto& text : files) {
            auto before = dd::dsl::parse(text);
            const std::string canonical = dd::dsl::print(before.model);
            for (int indent : { 1, 2, 4, 8 }) {
                const std::string formatted = fmt(text, indent);
                auto after = dd::dsl::parse(formatted);
                EXPECT_EQ(dd::dsl::print(after.model), canonical) << text;
                EXPECT_EQ(after.diagnostics.size(), before.diagnostics.size()) << text;
                EXPECT_EQ(tokens(formatted), tokens(text)) << text;
                EXPECT_EQ(fmt(formatted, indent), formatted)
                    << "not idempotent at indent " << indent;
                EXPECT_LE(std::count(formatted.begin(), formatted.end(), '\n'),
                    std::count(text.begin(), text.end(), '\n') + 1);
            }
            for (Wrap mode : { Wrap::Long, Wrap::Always }) {
                for (int width : { 40, 100 }) {
                    expect_wrap_safe(text, mode, width);
                }
            }
            // The canonical printer's text is already formatted at the default indentation, and
            // wrapped when no statement is too long.
            EXPECT_EQ(fmt(canonical), canonical);
            EXPECT_EQ(wrap(canonical, Wrap::Long, dd::dsl::kMaxMaxWidth), canonical);
            expect_group_safe(text);
            expect_group_safe(text, Wrap::Always);
            // print() writes a body's elements before its lines and scenarios.
            EXPECT_EQ(grouped(canonical), canonical);
        }
    }

} // namespace

} // namespace format_test
