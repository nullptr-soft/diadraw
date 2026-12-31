// The language is line-oriented (docs/dsl/syntax.md, "Lines and statements"): a statement ends
// with its line, a line indented deeper than the statement's first line continues it, a block's
// lines are statements of their own, and a line holds one statement, except a look's `key value`
// entries.

#include <gtest/gtest.h>

#include "diadraw/dsl/format.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/dsl/syntax.hpp"
#include "helpers.hpp"

namespace lines_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    using Ids = std::vector<std::string>;
    using test::errors;
    using test::summary;

    /// A model of `levels` elements, each but the last in the braces of the one before: `e0`,
    /// `e0.e1`… The last is empty of braces, so it is at brace depth `levels`.
    std::string nested_elements(std::size_t levels)
    {
        std::string out = "model {\n";
        for (std::size_t i = 0; i < levels; ++i) {
            out += "e" + std::to_string(i) + " = system" + (i + 1 < levels ? " {\n" : "\n");
        }
        for (std::size_t i = 1; i < levels; ++i) {
            out += "}\n";
        }
        return out + "after = system\n}\n";
    }

    const std::string kTooDeep
        = "Blocks can be nested at most 500 levels deep; what is in these braces "
          "is left out: write it in a block nested less deeply";

} // namespace

TEST(Lines, AStatementEndsWithItsLine)
{
    // The case that needed contextual keywords: the next line is a statement whatever its word.
    auto r = parse("model {\n  api = container\n  layered = container\n}\nview v {\n  include "
                   "api\n  layout layered\n}\n");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    EXPECT_EQ(r.model.views.find("v")->include, (Ids { "api" }));
    EXPECT_EQ(r.model.views.find("v")->layout.algorithm, "layered");
    // On one line every word of a list is a name.
    r = parse("model {\n  api = container\n  layout = container\n  layered = container\n}\n"
              "view v {\n  include api layout layered\n}\n");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    EXPECT_EQ(r.model.views.find("v")->include, (Ids { "api", "layout", "layered" }));
    // A declaration cut short does not take the next line.
    EXPECT_EQ(summary(parse("model {\n  b =\n  c = process\n}\n")),
        (Ids { "3:3 error Expected an element kind after =, such as container, found \"c\"" }));
}

TEST(Lines, ALineIndentedUnderAStatementContinuesIt)
{
    auto r = parse(R"(import "uml"
model {
  a = process
  b = process
  r = a -> b "r"
    // a comment between the lines
    source "from" multiplicity "1"

    target "to"
	c = uml:class "C"
		attribute "tabbed: Int"
}
)");
    EXPECT_TRUE(errors(r).empty()) << testing::PrintToString(summary(r));
    const Relationship* rel = r.model.relationships.find("r");
    ASSERT_TRUE(rel);
    EXPECT_EQ(rel->source_end.role, "from");
    EXPECT_EQ(rel->source_end.multiplicity, "1");
    EXPECT_EQ(rel->target_end.role, "to");
    ASSERT_EQ(r.model.elements.find("c")->compartments.size(), 1u);
}

TEST(Lines, ClauseWordsOnALineOfTheirOwnStartAStatement)
{
    // Not indented, `source` and `on` are names, with no lookahead to tell them from clauses.
    auto r = parse(
        "model {\n  a = process\n  source = queue \"In\"\n  on = process\n  a -> source\n}\n");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    EXPECT_TRUE(r.model.elements.contains("source"));
    EXPECT_TRUE(r.model.elements.contains("on"));
    // Indented under a line, `source` is its clause, so `=` there is a mistake.
    EXPECT_FALSE(
        errors(parse("model {\n  a = process\n  a -> a\n    source = queue\n}\n")).empty());
}

TEST(Lines, AClauseNotIndentedSaysWhereItGoes)
{
    EXPECT_EQ(summary(parse("model {\n  a = process\n  a -> a\n  source multiplicity \"1\"\n}\n")),
        (Ids { "4:10 error Expected ->, ->>, <-> or -[kind]-> after \"source\", found "
               "\"multiplicity\"; "
               "a clause goes on a line indented under its statement" }));
    // A name and a kind on a line of their own are a declaration missing its `=`, a library's kind
    // too.
    EXPECT_EQ(errors(parse("model {\n  a = process\n  d person\n}\n")),
        (Ids { "A declaration starts with its name: d = person \"…\"" }));
    EXPECT_EQ(errors(parse("import \"uml\"\nmodel {\n  a = process\n  d uml:class\n}\n")),
        (Ids { "A declaration starts with its name: d = uml:class \"…\"" }));
    // At the end of the text too.
    EXPECT_EQ(errors(parse("model {\n  d person")).front(),
        "A declaration starts with its name: d = person \"…\"");
}

TEST(Lines, ALineHoldsOneStatement)
{
    EXPECT_EQ(summary(parse("model {\n  a = process b = process\n}\n")),
        (Ids { "2:15 error Unexpected \"b\"; a line holds one statement: start the next one on a "
               "line of its "
               "own" }));
    // A list takes the words of a second statement as names, and says so once.
    EXPECT_EQ(
        summary(parse("model {\n  a = process\n}\nview v {\n  include * layout layered\n}\n")),
        (Ids { "5:13 error Unknown element \"layout\"; a line holds one statement: start layout on "
               "a line of its "
               "own" }));
    auto r = parse(
        "model {\n  a = process\n}\nview v {\n  include *\n  pin a at 0, 0 pin a at 1, 1\n}\n");
    ASSERT_EQ(errors(r).size(), 1u) << testing::PrintToString(summary(r));
    EXPECT_NE(
        errors(r)[0].find("a line holds one statement: start the next one on a line of its own"),
        std::string::npos);
    // At the top level too.
    EXPECT_NE(errors(parse("model { a = process } view v { include * }\n"))[0].find(
                  "a line holds one statement"),
        std::string::npos);
}

TEST(Lines, ALineIndentedUnderAStatementThatDoesNotGoOnWithItIsAnError)
{
    EXPECT_EQ(summary(parse("model {\n  a = process\n    b = process\n}\n")),
        (Ids { "3:5 error Unexpected \"b\"; a line indented under a statement goes on with it: "
               "write this line "
               "at the statement's indentation to start a statement of its own" }));
    // Indented with a tab under a line indented with spaces, which an editor draws wider.
    EXPECT_EQ(errors(parse("model {\n\ta = process\n  b = process\n}\n")),
        (Ids { "Unexpected \"b\"; a line indented under a statement goes on with it: write this "
               "line at the "
               "statement's indentation to start a statement of its own (a tab counts as one "
               "column, as a space "
               "does)" }));
    EXPECT_EQ(errors(parse("import \"uml\"\nmodel {\n    a = uml:class\n\tattribute \"x\"\n}\n")),
        (Ids { "Expected ->, ->>, <-> or -[kind]-> after \"attribute\", found text "
               "\"x\"; a clause goes "
               "on a line indented under its statement (a tab counts as one column, as a space "
               "does)" }));
    // A no-break space is a blank, as the lexer reads it.
    EXPECT_EQ(errors(parse("model {\n  a = process\n  \xC2\xA0"
                           "b = process\n}\n")),
        (Ids { "Unexpected \"b\"; a line indented under a statement goes on with it: write this "
               "line at the "
               "statement's indentation to start a statement of its own" }));
}

TEST(Lines, ALooksEntriesShareALine)
{
    auto r
        = parse("style * { fill \"#ffffff\" stroke \"#000000\"\n  dashed true rounded true }\n"
                "kind k = process { shape hexagon fill \"#eeeeee\" }\nmodel {\n  a = k\n}\n"
                "view v {\n  include *\n  note \"n\" below a { fill \"#ff0000\" bold true }\n}\n");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    ASSERT_EQ(r.model.styles.size(), 1u);
    EXPECT_EQ(r.model.styles[0].style.size(), 4u);
}

TEST(Lines, ABlocksLinesAreStatementsOfTheirOwn)
{
    // Whatever their indentation against the block's, and a `{` on a line that continues its
    // declaration opens its body.
    auto r = parse("model {\n  s = system \"S\"\n    tag \"x\"\n    {\n  a = process\n  b = "
                   "process\n  }\n}\n");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    EXPECT_TRUE(r.model.elements.contains("s.a"));
    EXPECT_TRUE(r.model.elements.contains("s.b"));
    // A statement after a `{` on its line ends with that line: the next line is not its clause.
    r = parse("model { a = process\n      tag \"x\"\n}\n");
    EXPECT_FALSE(errors(r).empty());
    EXPECT_TRUE(r.model.elements.find("a")->tags.empty());
    // A line that starts with a block's `{` goes on with its statement at any indentation, as the
    // canvas writes it when a comment ends the line above.
    r = parse("model\n{\n  s = system // the system\n  {\n    a = process\n  }\n}\n");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    EXPECT_TRUE(r.model.elements.contains("s.a"));
}

TEST(Lines, ABlockStringsLinesAreNotLines)
{
    auto r
        = parse("model {\n  a = process description \"\"\"\nb = process\n  \"\"\" tag \"x\"\n}\n");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    EXPECT_EQ(r.model.elements.find("a")->tags, (Ids { "x" }));
    EXPECT_FALSE(r.model.elements.contains("b"));
}

TEST(Lines, FormatNeverMovesALineToAnotherStatement)
{
    for (const std::string text : {
             "model {\n  a = process\n      tag \"x\"\n  b = process\n}\n",
             "model {\n      a = process\n  tag \"x\"\n}\n",
             "model {\n  a = process\n     b = process\n}\n",
             "model {\n  a -> b\n  source multiplicity \"1\"\n}\n",
             "model { a = process\n      tag \"x\"\n}\n",
             // A block comment's last line moves with its first, and the token after it with it.
             "model {\n    a = process \"A\"\n/* c\n   */ b = process\n}\n",
         }) {
        const std::string formatted = format_source(text);
        EXPECT_EQ(errors(parse(formatted)), errors(parse(text))) << text << "\n" << formatted;
        EXPECT_EQ(format_source(formatted), formatted) << text;
    }
}

TEST(Lines, FormatKeepsTheIndentationWhereReindentingWouldChangeTheText)
{
    // `a`'s body is not closed where its indentation says, so the parser pairs its `{` with the
    // model's `}`: indented by its braces, `b` would read as a clause of `x`. Every line keeps its
    // indentation, and the rest is still tidied.
    const std::string text
        = "model {\n  a = person \"A\" {\n    x = container\n  b =  system \"B\"  \n}\nview v {\n"
          "  include *\n}\n";
    const std::string formatted = format_source(text);
    EXPECT_EQ(formatted,
        "model {\n  a = person \"A\" {\n    x = container\n  b = system \"B\"\n}\nview v {\n"
        "  include *\n}\n");
    EXPECT_EQ(format_source(formatted), formatted);
    EXPECT_EQ(summary(parse(formatted)), summary(parse(text)));
}

TEST(Lines, DeletingADeclarationDeletesTheLinesThatContinueIt)
{
    // Otherwise its clauses would go on with the statement above.
    auto r = update_source("import \"uml\"\nmodel {\n  a = uml:class \"A\"\n  b = uml:class \"B\"\n"
                           "    attribute \"x\"\n    method \"m()\"\n  c = uml:class \"C\"\n}\n",
        op::RemoveElement { "b" });
    ASSERT_TRUE(r);
    EXPECT_EQ(
        r->source, "import \"uml\"\nmodel {\n  a = uml:class \"A\"\n  c = uml:class \"C\"\n}\n");
}

TEST(Lines, AThemesStyleRulesGoOnLinesOfTheirOwn)
{
    // Its entries share a line, as a look's do.
    EXPECT_TRUE(
        parse("theme t extends dark {\n  background \"#101418\" fontFamily \"Inter\"\n}\ntheme t\n")
            .diagnostics.empty());
    // A rule does not, and the rule's block goes whole, so the theme's `}` still closes the theme.
    EXPECT_EQ(errors(parse("theme t extends dark {\n  style * { fill \"#1e293b\" } style person { "
                           "fill \"#08427b\" }\n}\n"
                           "theme t\n")),
        (Ids { "Unexpected \"style\"; a style rule goes on a line of its own" }));
    EXPECT_EQ(
        errors(parse(
            "theme t extends dark {\n  background \"#101418\" style * { fill \"#1e293b\" }\n}\n"
            "theme t\n")),
        (Ids { "Unexpected \"style\"; a style rule goes on a line of its own" }));
    EXPECT_EQ(
        errors(parse(
            "theme t extends dark {\n  style * { fill \"#1e293b\" } background \"#101418\"\n}\n"
            "theme t\n")),
        (Ids { "Unexpected \"background\"; a line holds one statement: start the next one on a "
               "line of its own" }));
}

TEST(Lines, EveryViewKeywordInAListSaysToStartItOnALineOfItsOwn)
{
    const std::string model = "model {\n  a = process\n}\nview v {\n";
    EXPECT_EQ(errors(parse(model + "  include a autonumber\n}\n")),
        (Ids { "Unknown element \"autonumber\"; a line holds one statement: start autonumber on a "
               "line of its own" }));
    // One error for the line, at the word that starts the second statement.
    EXPECT_EQ(summary(parse(model + "  include a text \"hi\" at 0, 0\n}\n")),
        (Ids { "5:13 error Unknown element \"text\"; a line holds one statement: start text on a "
               "line of its own" }));
}

TEST(Lines, AStatementAfterABraceOnItsLineTakesNoLinesUnderIt)
{
    // Its line ends it, so a line indented under it is a statement of its own, and the hints say
    // what holds for it.
    EXPECT_EQ(
        errors(parse("model {\n  a = process\n}\nview v { include a\n    pinn a below a\n}\n")),
        (Ids { "Unexpected \"pinn\"; expected a view statement, such as include, layout, pin or "
               "route" }));
    EXPECT_EQ(errors(parse("model { a = person \"A\"\n    description \"x\"\n}\n")),
        (Ids { "Expected ->, ->>, <-> or -[kind]-> after \"description\", found text "
               "\"x\"; a statement "
               "after a { on its line ends with that line: start it on a line of its own to give "
               "it clauses" }));
}

TEST(Lines, ACommentBeforeAStatementOnItsLineIsNoToken)
{
    // The statement still starts its line, so a line indented under it goes on with it, and the
    // hints and completions read it so too.
    EXPECT_EQ(
        errors(parse(
            "model {\n  a = process\n}\nview v {\n  /* c */ include a\n    pin a below a\n}\n")),
        (Ids { "Unexpected \"pin\"; a line indented under a statement goes on with it: write this "
               "line at the "
               "statement's indentation to start a statement of its own" }));
    EXPECT_EQ(
        errors(parse(
            "model {\n  a = person \"A\"\n  /* c */ b = person \"B\"\n  description \"x\"\n}\n")),
        (Ids { "Expected ->, ->>, <-> or -[kind]-> after \"description\", found text "
               "\"x\"; a clause "
               "goes on a line indented under its statement" }));
}

TEST(Lines, ALineBreakInACommentEndsALine)
{
    // The parser reads the token after a block comment over lines as starting its line, and so do
    // the hints: the line indented under it goes on with it.
    EXPECT_EQ(errors(parse("model {\n  a = process\n}\nview v {\n  include a /* c\n */ include a\n"
                           "    pin a below a\n}\n")),
        (Ids { "Unexpected \"pin\"; a line indented under a statement goes on with it: write this "
               "line at the "
               "statement's indentation to start a statement of its own" }));
    // A truncated character at the end of a line does not take the line break.
    EXPECT_EQ(summary(parse("model {\n  a = process \"A\" \xE0\n  b = process\n}\n")).size(), 1u);
    EXPECT_TRUE(parse("model {\n  a = process \"A\" \xE0\n  b = process\n}\n")
            .model.elements.contains("b"));
}

TEST(Lines, IndentationMessagesSayWhenTabsAndSpacesMix)
{
    EXPECT_EQ(errors(parse("import \"bpmn\"\nmodel {\n\tt = bpmn:task \"T\"\n  d person\n}\n")),
        (Ids { "A declaration starts with its name, at the indentation of the declaration above: d "
               "= person "
               "\"…\" (a tab counts as one column, as a space does)" }));
    // A fact the kind does not declare, on a line indented under it in spaces below one in a tab.
    auto r = parse("import \"bpmn\"\nmodel {\n\tt = bpmn:task \"T\"\n  owner standard\n}\n");
    ASSERT_EQ(r.diagnostics.size(), 1u);
    EXPECT_TRUE(r.diagnostics[0].message.ends_with("(a tab counts as one column, as a space does)"))
        << r.diagnostics[0].message;
    // Compared with the declaration's line, not with a comment between them.
    EXPECT_EQ(
        errors(parse("import \"bpmn\"\nmodel {\n\tt = bpmn:task \"T\"\n  // c\n  d person\n}\n")),
        (Ids { "A declaration starts with its name, at the indentation of the declaration above: d "
               "= person "
               "\"…\" (a tab counts as one column, as a space does)" }));
    // With spaces only, no note.
    r = parse("import \"bpmn\"\nmodel {\n  t = bpmn:task \"T\"\n    owner standard\n}\n");
    ASSERT_EQ(r.diagnostics.size(), 1u);
    EXPECT_EQ(r.diagnostics[0].message.find("a tab"), std::string::npos)
        << r.diagnostics[0].message;
}

// Where statements end is found once per token: a look's entries on one long line, a file of
// statements that each break a line rule, and statements continued over many lines, each take
// about four times as long when four times as long.
TEST(Cost, LinesAreReadInLinearTime)
{
    auto one_line_look = [](int n) {
        std::string out = "style a {";
        for (int i = 0; i < n; ++i) {
            out += " fill \"#" + std::to_string(100000 + i % 900000) + "\"";
        }
        return out + " }\nmodel {\n  a = process\n}\n";
    };
    auto broken = [](int n) {
        std::string out = "model {\n  a = process\n}\n";
        for (int i = 0; i < n; ++i) {
            out += "view v" + std::to_string(i) + " {\n  include a b c\n    pin a\n} x y\n";
        }
        return out;
    };
    // Every line of a model holds a second statement: per error, the hint finds the statement
    // before it without a scan of the block.
    auto body_errors = [](int n) {
        std::string out = "model {\n";
        for (int i = 0; i < n; ++i) {
            out += "  a" + std::to_string(i) + " = process b" + std::to_string(i) + " = process\n";
        }
        return out + "}\n";
    };
    auto continued = [](int n) {
        std::string out = "model {\n  a = process \"A\"\n";
        for (int i = 0; i < n; ++i) {
            out += "    tag \"t" + std::to_string(i) + "\"\n";
        }
        return out + "}\n";
    };
    auto linear = [](const std::string& small_doc, const std::string& large_doc, auto read) {
        const double small = test::fastest_seconds([&] { (void)read(small_doc); });
        const double large = test::fastest_seconds([&] { (void)read(large_doc); });
        EXPECT_LT(large, 7 * small + 0.005)
            << small << " s, then " << large << " s for four times the text";
    };
    // The look sets one key many times, which lowering warns about once per entry: only the
    // parser's reading of its line is timed.
    linear(one_line_look(1000), one_line_look(4000),
        [](const std::string& doc) { return parse_syntax(doc); });
    bool clean = true;
    walk(parse_syntax(one_line_look(10)).root, [&](const Node& n) {
        clean = clean && n.type != NodeType::Error;
        return true;
    });
    EXPECT_TRUE(clean);
    auto lowered = [](const std::string& doc) { return parse(doc); };
    linear(broken(300), broken(1200), lowered);
    EXPECT_FALSE(parse(broken(1)).diagnostics.empty());
    linear(body_errors(4000), body_errors(16000), lowered);
    EXPECT_EQ(parse(body_errors(3)).diagnostics.size(), 3u);
    linear(continued(1000), continued(4000), lowered);
    EXPECT_TRUE(parse(continued(10)).diagnostics.empty());
}

// An insertion into a one-line body leaves the body's own text in place, so an edit inside it
// (a reference the new element would hide) does not overlap it, and the comments stay.
TEST(Lines, AnInsertionIntoAOneLineBodyKeepsTheBodysText)
{
    const std::string src = "// keep me\nmodel {\n  p = system {   // and me\n    x   =   system\n"
                            "    s = system { n = process \"hi\" on x }\n  }\n}\n";
    auto r = test::ok(
        update_source(src, op::AddElement { make_element("p.s.x", "system", "X", "p.s") }));
    EXPECT_TRUE(r.minimal);
    EXPECT_NE(r.source.find("// keep me"), std::string::npos) << r.source;
    EXPECT_NE(r.source.find("// and me"), std::string::npos) << r.source;
    EXPECT_NE(r.source.find("    s = system {\n      n = process \"hi\" on "), std::string::npos)
        << r.source;
}

// A new statement goes at the indentation of the body's statements, not one step in from the
// `}`, which would put it under the last one, as its line.
TEST(Lines, AnInsertionTakesTheIndentationOfTheBodysStatements)
{
    auto r = test::ok(update_source("// keep\nmodel {\n a = process\n b = process\n}\n",
        op::AddElement { make_element("c", "process", "C") }));
    EXPECT_TRUE(r.minimal);
    EXPECT_EQ(r.source, "// keep\nmodel {\n a = process\n b = process\n c = process \"C\"\n}\n");
}

// The least indented statement sets the column, and lines inside a block comment are not read.
TEST(Lines, AnInsertionGoesNoDeeperThanAnyStatementOfTheBody)
{
    const auto add = op::AddElement { make_element("c", "process", "C") };
    auto r = test::ok(update_source("// keep\nmodel {\n    a = process\n  b = process\n}\n", add));
    EXPECT_TRUE(r.minimal);
    EXPECT_EQ(
        r.source, "// keep\nmodel {\n    a = process\n  b = process\n  c = process \"C\"\n}\n");
    // A `/*` in a string is no comment.
    r = test::ok(
        update_source("// keep\nmodel {\n    a = process \"GET /api/*\"\n  b = process\n}\n", add));
    EXPECT_TRUE(r.minimal) << r.source;
    // A statement after a comment on its line starts the line.
    r = test::ok(
        update_source("// keep\nmodel {\n    a = process\n  /* x */ b = process\n}\n", add));
    EXPECT_TRUE(r.minimal) << r.source;
    r = test::ok(update_source("model {\n  /*\n   * About\n   */\n  a = process\n}\n", add));
    EXPECT_TRUE(r.minimal);
    EXPECT_EQ(
        r.source, "model {\n  /*\n   * About\n   */\n  a = process\n  c = process \"C\"\n}\n");
}

// A hint added before one that follows the view's `{` on its line moves that one to a line of
// its own: a line holds one statement.
TEST(Lines, AHintAddedBeforeOneAfterTheBraceGoesOnALineOfItsOwn)
{
    auto r = test::ok(
        update_source("model {\n  a = process\n  b = process\n}\nview v { pin a below b\n}\n",
            op::AddHint { "v", PinHint { "b", Placement::RightOf, "a" }, 0 }));
    EXPECT_TRUE(r.minimal);
    EXPECT_TRUE(r.result.diagnostics.empty()) << r.source;
    EXPECT_EQ(r.source,
        "model {\n  a = process\n  b = process\n}\nview v { pin b right of a\n  pin a below "
        "b\n}\n");
    // At the column of the body's other hints, so that none goes on with the moved one.
    r = test::ok(update_source("model {\n  a = process\n  b = process\n}\nview v { pin a below b\n "
                               "   pin b right of a\n}\n",
        op::AddHint { "v", PinHint { "a", Placement::Above, "b" }, 0 }));
    EXPECT_TRUE(r.minimal);
    EXPECT_TRUE(r.result.diagnostics.empty()) << r.source;
    EXPECT_EQ(r.source,
        "model {\n  a = process\n  b = process\n}\nview v { pin a above b\n    pin a below b\n"
        "    pin b right of a\n}\n");
    // Indented with no-break spaces, which the parser counts as columns.
    r = test::ok(update_source("model {\n  a = process\n  b = process\n}\nview v { pin a below b\n"
                               "\u00a0\u00a0pin b right of a\n}\n",
        op::AddHint { "v", PinHint { "a", Placement::Above, "b" }, 0 }));
    EXPECT_TRUE(r.minimal) << r.source;
}

// Main's newer statements follow the same line rules: a statement that starts with `.`, a view's
// arrow, the model's head and an import.
TEST(Lines, NewerStatementsFollowTheLineRules)
{
    // `.db -> a` indented under a statement goes on with it.
    EXPECT_EQ(errors(parse("model {\n  db = system\n  a = person in db\n    .db -> a\n}\n")),
        (Ids { "Unexpected \".\"; a line indented under a statement goes on with it: write this "
               "line at the statement's indentation to start a statement of its own" }));
    // A view's arrow may go on over a line indented under its name; not over one that is not.
    const std::string view = "model {\n  api = system\n}\nview v {\n  include *\n"
                             "  note memo \"m\" below api\n  memo\n";
    EXPECT_TRUE(errors(parse(view + "    -> api\n}\n")).empty());
    EXPECT_TRUE(errors(parse(view.substr(0, view.size() - 1) + " ->\n    api\n}\n")).empty());
    EXPECT_EQ(errors(parse(view + "  -> api\n}\n")).size(), 2u);
    // Second on a line, an arrow is a second statement.
    EXPECT_EQ(
        errors(parse(view.substr(0, view.size() - 7) + "  pin api below api memo -> api\n}\n")),
        (Ids { "Unexpected \"memo\"; a line holds one statement: start the next one on a line of "
               "its own" }));
    // The model's head goes on over lines indented under it, and its `{` may start a line.
    EXPECT_TRUE(
        errors(parse("model \"Shop\"\n  description \"About\"\n{\n  a = system\n}\n")).empty());
    EXPECT_EQ(errors(parse("model \"Shop\"\ndescription \"About\" {\n  a = system\n}\n")).front(),
        "Expected { to open the block, found \"description\"; a clause goes on a line indented "
        "under its statement");
    // In a look, entries share a line: a `.` there is a number's mistake, not a statement's.
    EXPECT_NE(errors(parse("style a { opacity 1 .5 }\nmodel {\n  a = process\n}\n"))
                  .front()
                  .find("a number starts with a digit"),
        std::string::npos);
    // An import is a statement, which a line holds alone.
    const auto imported = errors(parse("import \"x.draw\" model {\n}\n"));
    EXPECT_NE(std::ranges::find(imported,
                  "Unexpected \"model\"; a line holds one statement: start the next one on a line "
                  "of its own"),
        imported.end());
}

TEST(Nesting, BlocksNestToALimit)
{
    auto r = parse(nested_elements(kMaxNesting));
    EXPECT_EQ(summary(r), Ids { });
    EXPECT_FALSE(r.tree.nested_too_deep);
    EXPECT_EQ(r.model.elements.size(), kMaxNesting + 1);
    // What is printed reads back.
    const std::string printed = print(r.model);
    EXPECT_EQ(summary(parse(printed)), Ids { });
    EXPECT_EQ(print(parse(printed).model), printed);

    // One more level: the error is at the brace, and what follows the block is read.
    r = parse(nested_elements(kMaxNesting + 1));
    EXPECT_EQ(summary(r), (Ids { "501:15 error " + kTooDeep }));
    EXPECT_TRUE(r.tree.nested_too_deep);
    EXPECT_EQ(r.model.elements.size(), kMaxNesting + 1);
    EXPECT_TRUE(r.model.elements.contains("after"));
}

TEST(Nesting, FarPastTheLimitIsOneErrorAndNoCrash)
{
    const std::string source = nested_elements(20'000);
    EXPECT_EQ(summary(parse(source)), (Ids { "501:15 error " + kTooDeep }));
    // Left open, too: the text ends inside every block.
    std::string open = "model {\n";
    for (int i = 0; i < 20'000; ++i) {
        open += "group \"G\" {\n";
    }
    EXPECT_TRUE(parse(open).tree.nested_too_deep);
}

TEST(Nesting, GroupsAndFramesCountAsElementsDo)
{
    auto wrapped = [](std::string_view head, std::size_t blocks, std::string_view inside) {
        std::string out;
        for (std::size_t i = 0; i < blocks; ++i) {
            out += head;
            out += " {\n";
        }
        out += inside;
        for (std::size_t i = 0; i < blocks; ++i) {
            out += "}\n";
        }
        return out;
    };
    auto groups = [&](std::size_t n) {
        return "model {\n" + wrapped("group \"G\"", n, "a = system\n") + "}\n";
    };
    EXPECT_EQ(summary(parse(groups(kMaxNesting - 1))), Ids { });
    EXPECT_EQ(summary(parse(groups(kMaxNesting))), (Ids { "501:11 error " + kTooDeep }));
    auto frames = [&](std::size_t n) {
        return "model {\na = system\ns = scenario {\n" + wrapped("loop", n, "a -> a \"x\"\n")
            + "}\n}\n";
    };
    EXPECT_EQ(summary(parse(frames(kMaxNesting - 2))), Ids { });
    EXPECT_EQ(summary(parse(frames(kMaxNesting - 1))), (Ids { "502:6 error " + kTooDeep }));
}

TEST(Nesting, BlocksLeftOpenOneAfterAnotherAreNotNested)
{
    // Each view misses its `}`. The parser looks past one for the next, that far at most, and does
    // not say that they are nested.
    for (std::size_t views : { kMaxNesting + 10, std::size_t { 20'000 } }) {
        std::string source = "model {\n  a = system\n}\n";
        for (std::size_t i = 0; i < views; ++i) {
            source += "view v" + std::to_string(i) + " {\n  include *\n";
        }
        const auto r = parse(source);
        EXPECT_FALSE(r.tree.nested_too_deep);
        EXPECT_FALSE(r.diagnostics.empty());
        for (const auto& d : r.diagnostics) {
            EXPECT_NE(d.message, kTooDeep);
        }
    }
}

TEST(Nesting, AnEditPastTheLimitIsRefused)
{
    const std::string source = nested_elements(kMaxNesting);
    const auto parsed = parse(source);
    std::string deepest;
    for (const std::string& id : parsed.model.elements.keys()) {
        if (id.size() > deepest.size()) {
            deepest = id;
        }
    }
    Element child;
    child.id = deepest + ".x";
    child.kind = "process";
    child.name = "X";
    child.parent = deepest;
    const auto refused = update_source(source, op::AddElement { child }, &parsed);
    ASSERT_FALSE(refused);
    EXPECT_EQ(refused.error().message,
        "The text could not keep this edit: blocks can be nested at most 500 levels deep");
    // Beside the deepest element there is room.
    child.parent = parsed.model.elements.find(deepest)->parent;
    child.id = *child.parent + ".x";
    const auto kept = update_source(source, op::AddElement { child }, &parsed);
    ASSERT_TRUE(kept);
    EXPECT_TRUE(kept->minimal);
}

TEST(Nesting, AnEditKeepsTheTextOfABlockTooDeep)
{
    // Moved out, the block is not too deep any more and is read, which the edit does not know of.
    std::string source = nested_elements(kMaxNesting + 1);
    const auto parsed = parse(source);
    ASSERT_TRUE(parsed.tree.nested_too_deep);
    op::MoveElement move;
    move.id = "e0.e1";
    const auto moved = update_source(source, move, &parsed);
    ASSERT_TRUE(moved) << moved.error().message;
    EXPECT_TRUE(moved->minimal);
    EXPECT_FALSE(moved->result.tree.nested_too_deep);
    EXPECT_GT(moved->model.elements.size(), parsed.model.elements.size());
    // So does one that leaves the block where it is, and one without a patch is refused.
    const auto grouped = update_source(source, op::AddGroup { { "G", "G", { } } }, &parsed);
    ASSERT_FALSE(grouped);
    EXPECT_TRUE(test::contains(grouped.error().message, " has an error: " + kTooDeep))
        << grouped.error().message;
    Element other;
    other.id = "other";
    other.kind = "system";
    other.name = "Other";
    const auto added = update_source(source, op::AddElement { other }, &parsed);
    ASSERT_TRUE(added);
    EXPECT_TRUE(added->minimal);
    const std::string deepest = "e" + std::to_string(kMaxNesting) + " = system";
    EXPECT_NE(added->source.find(deepest), std::string::npos);
}

TEST(Nesting, ReplacingAScenarioWithAFrameTooDeepIsRefused)
{
    std::string source = "model {\na = system\ns = scenario \"S\" {\n";
    for (std::size_t i = 1; i < kMaxNesting; ++i) {
        source += "loop {\n";
    }
    source += "a -> a \"Hidden\"\n";
    for (std::size_t i = 0; i <= kMaxNesting; ++i) {
        source += "}\n";
    }
    const auto parsed = parse(source);
    ASSERT_TRUE(parsed.tree.nested_too_deep);
    Scenario renamed = *parsed.model.scenarios.find("s");
    renamed.name = "Renamed";
    // The title alone leaves the steps too deep to read as they are written.
    const auto titled = update_source(source, op::ReplaceScenario { renamed }, &parsed);
    ASSERT_TRUE(titled);
    EXPECT_TRUE(titled->minimal);
    std::string expected = source;
    expected.replace(expected.find("\"S\""), 3, "\"Renamed\"");
    EXPECT_EQ(titled->source, expected);
    renamed.steps.emplace_back(SequenceMessage { .from = "a", .to = "a", .label = "New" });
    EXPECT_FALSE(update_source(source, op::ReplaceScenario { renamed }, &parsed));
}

TEST(Nesting, FormatKeepsTheTextOfABlockTooDeep)
{
    const std::string source = nested_elements(kMaxNesting + 5);
    const std::string formatted = format_source(source, { });
    auto words = [](std::string_view text) {
        std::string out;
        for (char c : text) {
            if (c != ' ' && c != '\n') {
                out += c;
            }
        }
        return out;
    };
    EXPECT_EQ(words(formatted), words(source));
    EXPECT_EQ(format_source(formatted, { }), formatted);
}

} // namespace lines_test
