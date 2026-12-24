// What a line says about its ends: `source "role" multiplicity "1" composite qualifier "k"` and
// `target …`, a UML association end's facts. How they lower, print, patch and draw, the kinds that
// preset them (`uml:composes`), and the error for the old `multiplicity "src" "tgt"`.

#include <gtest/gtest.h>

#include <algorithm>

#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/json.hpp"
#include "helpers.hpp"

namespace ends_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    const char* const kSource = R"dd(use "uml@^1"

model {
  order = uml:class "Order"
  line = uml:class "OrderLine"
  holds = order -[uml:associates]-> line "holds"
    source "order" multiplicity "1" composite qualifier "id: UUID"  // the whole
    target "lines" multiplicity "1..*" navigable
}

view main {
  include *
}
)dd";

    using test::errors;
    using test::warnings;

    std::string first_error(const std::string& source)
    {
        auto e = errors(parse(source));
        return e.empty() ? std::string() : e[0];
    }

    /// The first warning that holds `text`, or nothing.
    std::string warning_with(const std::string& source, std::string_view text)
    {
        for (const auto& w : warnings(parse(source))) {
            if (w.find(text) != std::string::npos) {
                return w;
            }
        }
        return { };
    }

    SourceUpdate patched(const std::string& source, const Operation& op)
    {
        ParseResult parsed = parse(source);
        auto r = test::ok(update_source(source, op, &parsed));
        for (const auto& d : r.result.diagnostics) {
            EXPECT_NE(d.severity, Severity::Error) << d.message;
        }
        EXPECT_EQ(print(r.result.model), print(r.model));
        EXPECT_TRUE(r.minimal) << r.source;
        return r;
    }

    const std::string kLine = "model {\n  a = class\n  b = class\n  a -> b";

} // namespace

TEST(Ends, LowerIntoTheModel)
{
    ParseResult r = parse(kSource);
    EXPECT_TRUE(errors(r).empty()) << errors(r)[0];
    EXPECT_TRUE(warnings(r).empty()) << warnings(r)[0];
    const Relationship& holds = *r.model.relationships.find("holds");
    EXPECT_EQ(holds.label, std::optional<std::string>("holds"));
    EXPECT_EQ(holds.source_end.role, std::optional<std::string>("order"));
    EXPECT_EQ(holds.source_end.multiplicity, std::optional<std::string>("1"));
    EXPECT_EQ(holds.source_end.aggregation, Aggregation::Composite);
    EXPECT_EQ(holds.source_end.qualifiers, std::vector<std::string> { "id: UUID" });
    EXPECT_FALSE(holds.source_end.navigable);
    EXPECT_EQ(holds.target_end.role, std::optional<std::string>("lines"));
    EXPECT_EQ(holds.target_end.multiplicity, std::optional<std::string>("1..*"));
    EXPECT_EQ(holds.target_end.navigable, std::optional<bool>(true));
    EXPECT_EQ(holds.target_end.aggregation, Aggregation::None);
    EXPECT_FALSE(holds.target_end.owned);
}

TEST(Ends, EveryFact)
{
    ParseResult r
        = parse(kLine + " source not navigable shared owned qualifier \"a\" qualifier \"b\"\n}\n");
    EXPECT_TRUE(errors(r).empty()) << errors(r)[0];
    const RelationshipEnd& end = r.model.relationships.begin()->source_end;
    EXPECT_EQ(end.navigable, std::optional<bool>(false));
    EXPECT_EQ(end.aggregation, Aggregation::Shared);
    EXPECT_TRUE(end.owned);
    EXPECT_EQ(end.qualifiers, (std::vector<std::string> { "a", "b" }));
    EXPECT_TRUE(r.model.relationships.begin()->target_end.empty());
}

TEST(Ends, PrintEachEndOnALineOfItsOwn)
{
    Model model = parse(kSource).model;
    const Relationship& holds = *model.relationships.find("holds");
    EXPECT_EQ(Printer().relationship(holds, "  "),
        "holds = order -[uml:associates]-> line \"holds\"\n"
        "    source \"order\" multiplicity \"1\" composite qualifier \"id: UUID\"\n"
        "    target \"lines\" multiplicity \"1..*\" navigable");
    // The printed document reads back as the same model.
    std::string printed = print(model);
    ParseResult again = parse(printed);
    EXPECT_TRUE(errors(again).empty()) << printed;
    EXPECT_EQ(print(again.model), printed);
    EXPECT_EQ(*again.model.relationships.find("holds"), holds);
}

TEST(Ends, PrintEveryFactInOneOrder)
{
    RelationshipEnd end;
    end.qualifiers = { "k" };
    end.owned = true;
    end.aggregation = Aggregation::Shared;
    end.navigable = false;
    end.multiplicity = "0..1";
    end.role = "r";
    EXPECT_EQ(print_end("target", end),
        std::optional<std::string>(
            "target \"r\" multiplicity \"0..1\" not navigable shared owned qualifier \"k\""));
    EXPECT_EQ(print_end("source", RelationshipEnd { }), std::nullopt);
}

TEST(Ends, TravelThroughJson)
{
    ParseResult r = parse(kLine + " source \"x\" owned not navigable shared qualifier \"q\"\n}\n");
    const Relationship& line = *r.model.relationships.begin();
    Json j = to_json(line);
    ASSERT_TRUE(j.get("sourceEnd"));
    EXPECT_FALSE(j.get("targetEnd"));
    EXPECT_EQ(j.get("sourceEnd")->get("aggregation")->as_string(), "shared");
    EXPECT_EQ(test::ok(relationship_from_json(j)), line);
    EXPECT_FALSE(
        relationship_end_from_json(Json(Json::Object { { "aggregation", Json("both") } })));
}

TEST(Ends, TheOldMultiplicityIsAnErrorThatShowsTheEnds)
{
    ParseResult r = parse(kLine + " multiplicity \"1\" \"0..*\"\n}\n");
    ASSERT_EQ(errors(r).size(), 1u);
    EXPECT_EQ(errors(r)[0],
        "Each end says its own multiplicity now: write source multiplicity \"1\" target "
        "multiplicity \"0..*\"");
    // Still read, so the drawing stays while the file is fixed.
    const Relationship& line = *r.model.relationships.begin();
    EXPECT_EQ(line.source_end.multiplicity, std::optional<std::string>("1"));
    EXPECT_EQ(line.target_end.multiplicity, std::optional<std::string>("0..*"));
    EXPECT_EQ(first_error(kLine + " multiplicity \"\" \"*\"\n}\n"),
        "Each end says its own multiplicity now: write target multiplicity \"*\"");
    EXPECT_NE(first_error("model {\n  a = class multiplicity \"1\" \"2\"\n}\n")
                  .find("source multiplicity"),
        std::string::npos);
}

TEST(Ends, MessagesForWhatDrawsNothingOrContradicts)
{
    EXPECT_EQ(warning_with(kLine + " source\n}\n", "says nothing"),
        "`source` says nothing about the end: give it a role (`source \"owner\"`) or a fact, such "
        "as "
        "multiplicity \"1\", or remove it");
    EXPECT_EQ(warning_with(kLine + " source owned owned\n}\n", "already"),
        "`owned` is already said for this end");
    EXPECT_NE(
        warning_with(kLine + " source \"a\"\n    source \"b\"\n}\n", "write each end once"), "");
    EXPECT_EQ(first_error(kLine + " target composite shared\n}\n"),
        "An end is composite or shared, not both; the last one wins");
    EXPECT_EQ(first_error(kLine + " target navigable not navigable\n}\n"),
        "An end is navigable or not navigable, not both; the last one wins");
    EXPECT_NE(first_error("model {\n  a = class source \"x\"\n}\n").find("an element has none"),
        std::string::npos);
}

TEST(Ends, MessagesShowWhatToWrite)
{
    // A fact cut short, misspelt or written without its end; a role after the facts.
    EXPECT_EQ(first_error(kLine + " source multiplicity\n}\n"),
        "`multiplicity` takes its text in quotes: `multiplicity \"1..*\"`");
    EXPECT_EQ(first_error(kLine + " source qualifier\n}\n"),
        "`qualifier` takes its text in quotes: `qualifier \"id: UUID\"`");
    EXPECT_EQ(
        first_error(kLine + " source not\n}\n"), "`not` takes `navigable`: write `not navigable`");
    ParseResult not_owned = parse(kLine + " source not owned\n}\n");
    EXPECT_EQ(errors(not_owned).size(), 1u);
    EXPECT_TRUE(not_owned.model.relationships.begin()->source_end.owned);
    EXPECT_EQ(first_error(kLine + " source \"a\" multiplicty \"1\"\n}\n"),
        "An end says no `multiplicty`; did you mean `multiplicity`?");
    EXPECT_EQ(errors(parse(kLine + " source \"a\" multiplicty \"1\"\n}\n")).size(), 1u);
    // A compartment's word reads the same after the facts as on the line, whichever it names.
    for (const char* word : { "attribute", "method", "literal", "behavior" }) {
        EXPECT_EQ(first_error(kLine + " source \"a\" " + word + " \"x\"\n}\n"),
            std::string("A line has no compartments: \"") + word
                + "\" adds a line to an element's compartment")
            << word;
    }
    EXPECT_EQ(first_error(kLine + " source multiplicity \"1\" \"order\"\n}\n"),
        "An end's role goes right after `source`: write `source \"order\" …`");
    EXPECT_EQ(first_error(kLine + " source \"a\" \"b\"\n}\n"),
        "An end has one role, right after `source`");
    EXPECT_EQ(first_error(kLine + " composite\n}\n"),
        "`composite` says what a line says about one of its ends, on that end's line: write "
        "`source … composite` "
        "or `target … composite`");
    // A fact on the line under its end, where the printed form puts the next clause.
    EXPECT_EQ(first_error(kLine + "\n    source \"x\"\n    navigable\n}\n"),
        "`navigable` says what a line says about one of its ends, on that end's line: write "
        "`source … navigable` "
        "or `target … navigable`");
    EXPECT_EQ(errors(parse(kLine + "\n    source \"x\"\n    not navigable\n}\n")).size(), 1u);
    EXPECT_EQ(first_error(kLine + " source multiplicity \"1\" \"*\"\n}\n"),
        "An end has one multiplicity; the other end's goes in `target multiplicity \"*\"`");
    EXPECT_EQ(first_error(kLine + " source multiplicity \"1\" \"0..m\"\n}\n"),
        "An end has one multiplicity; the other end's goes in `target multiplicity \"0..m\"`");
    EXPECT_EQ(first_error(kLine + " source multiplicity \"1\" \"0..M\"\n}\n"),
        "An end has one multiplicity; the other end's goes in `target multiplicity \"0..M\"`");
    EXPECT_EQ(first_error(kLine + " multiplicity \"1\"\n}\n"),
        "Each end says its own multiplicity: write `source multiplicity \"1\"` or `target "
        "multiplicity \"1\"`");
    EXPECT_EQ(first_error(kLine + " multiplicity \"\" \"\"\n}\n"),
        "Each end says its own multiplicity now, and this clause says none: remove it");
    EXPECT_NE(first_error("model {\n  a = class composite\n}\n").find("an element has none"),
        std::string::npos);
    // An empty text says nothing, and says so.
    ParseResult empty = parse(kLine + " source \"\" multiplicity \"\" qualifier \"\"\n}\n");
    auto said = warnings(empty);
    EXPECT_EQ(std::ranges::count_if(said,
                  [](const std::string& w) { return w.find("is empty") != std::string::npos; }),
        3);
    EXPECT_TRUE(empty.model.relationships.begin()->source_end.empty());
    EXPECT_EQ(warning_with(kLine + " source multiplicity \"\"\n}\n", "empty"),
        "`multiplicity \"\"` is empty and says nothing; remove it");
}

TEST(Ends, ALineThatContradictsItsKindsPresetIsWarned)
{
    const std::string source = "use \"uml@^1\"\nmodel {\n  a = uml:class\n  b = uml:class\n  a "
                               "-[uml:composes]-> b source shared\n}\n";
    EXPECT_EQ(warning_with(source, "makes its"),
        "`uml:composes` makes its source end composite; this line says otherwise there, and the "
        "line's own fact wins");
}

TEST(Ends, ThePresetWarningPointsAtTheClauseThatSaysIt)
{
    const std::string source
        = "use \"uml@^1\"\nmodel {\n  a = uml:class\n  b = uml:class\n  a -[uml:composes]-> b\n"
          "    source shared\n    source \"whole\" navigable\n}\n";
    bool found = false;
    for (const auto& d : parse(source).diagnostics) {
        if (d.message.find("makes its") != std::string::npos) {
            found = true;
            EXPECT_EQ(d.line, 6);
            EXPECT_EQ(d.column, 5);
        }
    }
    EXPECT_TRUE(found);
}

TEST(Ends, ALinesOwnStyleOverAnEndIsWarned)
{
    // A draw.io import keeps an arrowhead no end read in the line's style; an end edited later to
    // say its navigability would not be drawn, so it is warned.
    const std::string source = kLine
        + " style \"endArrow=classic;\" prop \"drawio.id\" \"e\"\n    target navigable\n}\n";
    EXPECT_EQ(warning_with(source, "own style"),
        "This line's own style sets `endArrow` at its target end, which hides what the end says; "
        "take it "
        "out of the style to draw the end");
    EXPECT_TRUE(warning_with(
        kLine + " style \"endArrow=classic;\" prop \"drawio.id\" \"e\"\n    target \"x\"\n}\n",
        "own style")
            .empty());
    // The source side, and a fill alone: it tells composite from shared.
    EXPECT_EQ(warning_with(kLine
                      + " style \"startArrow=classic;\" prop \"drawio.id\" \"e\"\n    source "
                        "composite\n}\n",
                  "own style"),
        "This line's own style sets `startArrow` at its source end, which hides what the end says; "
        "take "
        "it out of the style to draw the end");
    EXPECT_EQ(warning_with(kLine
                      + " style \"endFill=0;\" prop \"drawio.id\" \"e\"\n    target composite\n}\n",
                  "own style"),
        "This line's own style sets `endFill` at its target end, which hides what the end says; "
        "take it out of "
        "the style to draw the end");
    EXPECT_EQ(warning_with(kLine
                      + " style \"endArrow=classic;endFill=0;\" prop \"drawio.id\" \"e\"\n    "
                        "target composite\n}\n",
                  "own style"),
        "This line's own style sets `endArrow` and `endFill` at its target end, which hides what "
        "the end says; "
        "take them out of the style to draw the end");
    // A fill means nothing to an arrowhead, and a style that draws what the end says hides nothing.
    EXPECT_TRUE(warning_with(
        kLine + " style \"endFill=0;\" prop \"drawio.id\" \"e\"\n    target navigable\n}\n",
        "own style")
            .empty());
    EXPECT_TRUE(warning_with(
        kLine + " style \"endArrow=open;\" prop \"drawio.id\" \"e\"\n    target navigable\n}\n",
        "own style")
            .empty());
}

TEST(Ends, AFactWordStartsAStatementUnlessAFactFollows)
{
    const std::string stray = "says what a line says about one of its ends";
    // A fact word followed by an arrow or punctuation is a name: the statement's own error, if any.
    EXPECT_EQ(first_error(kLine + "\n  owned <- a\n}\n").find(stray), std::string::npos);
    EXPECT_EQ(first_error(kLine + "\n  shared <-[k]-> a\n}\n").find(stray), std::string::npos);
    // Alone on its line, before more facts or a text, or before `}`, it is a fact without its end.
    EXPECT_NE(first_error(kLine + "\n    qualifier \"x\"\n}\n").find(stray), std::string::npos);
    EXPECT_NE(
        first_error(kLine + "\n    composite }\n").find("`composite` " + stray), std::string::npos);
    EXPECT_NE(first_error(kLine + "\n    owned\n}\n").find("`owned` " + stray), std::string::npos);
}

TEST(Ends, AnEndEndsWithItsLine)
{
    // A fact on the next line is not the end's: it is an error, and the end keeps only its role.
    ParseResult next = parse(kLine + "\n    source \"x\"\n    composite\n}\n");
    EXPECT_FALSE(errors(next).empty());
    EXPECT_EQ(next.model.relationships.begin()->source_end.aggregation, Aggregation::None);
    // A name on a line of its own still starts a statement.
    EXPECT_TRUE(
        errors(parse("model {\n  a = class\n  shared = class\n  a -> shared\n  shared -> a\n}\n"))
            .empty());
    // The next end clause on its own line is fine.
    ParseResult r = parse(kLine + "\n    source \"x\"\n    target \"y\"\n}\n");
    EXPECT_TRUE(errors(r).empty());
    EXPECT_EQ(r.model.relationships.begin()->target_end.role, std::optional<std::string>("y"));
}

TEST(Ends, TheWordsStayNamesWhereANameIsWritten)
{
    ParseResult r = parse(
        "model {\n  source = class\n  target = class\n  source -> target\n  target -> source\n}\n");
    EXPECT_TRUE(errors(r).empty()) << errors(r)[0];
    EXPECT_EQ(r.model.elements.size(), 2u);
    EXPECT_EQ(r.model.relationships.size(), 2u);
    EXPECT_TRUE(r.model.relationships.begin()->source_end.empty());
}

TEST(Ends, AnInspectorEditChangesOnlyItsEnd)
{
    Relationship holds = *parse(kSource).model.relationships.find("holds");
    holds.target_end.role = "items";
    auto r = patched(kSource, op::UpdateRelationship { holds });
    EXPECT_NE(r.source.find("    source \"order\" multiplicity \"1\" composite qualifier \"id: "
                            "UUID\"  // the whole\n"
                            "    target \"items\" multiplicity \"1..*\" navigable\n"),
        std::string::npos)
        << r.source;
    // An end that says nothing any more goes, with its line.
    holds.target_end = { };
    r = patched(kSource, op::UpdateRelationship { holds });
    EXPECT_EQ(r.source.find("target"), std::string::npos) << r.source;
}

TEST(Ends, ANewEndGoesOnALineOfItsOwn)
{
    const std::string source = "model {\n  a = class\n  b = class\n  a -> b \"x\" tag \"t\"\n}\n";
    Relationship line = *parse(source).model.relationships.begin();
    line.target_end.multiplicity = "*";
    line.source_end.role = "owner";
    auto r = patched(source, op::UpdateRelationship { line });
    EXPECT_EQ(r.source,
        "model {\n  a = class\n  b = class\n  a -> b \"x\" tag \"t\"\n    source \"owner\"\n"
        "    target multiplicity \"*\"\n}\n");
}

TEST(Ends, ANewSourceGoesBeforeAWrittenTarget)
{
    const std::string source = "model {\n  a = class\n  b = class\n  a -> b\n    target \"x\"\n}\n";
    Relationship line = *parse(source).model.relationships.begin();
    line.source_end.role = "owner";
    line.target_end.role = "y";
    auto r = patched(source, op::UpdateRelationship { line });
    EXPECT_EQ(r.source,
        "model {\n  a = class\n  b = class\n  a -> b\n    source \"owner\"\n    target \"y\"\n}\n");
}

TEST(Ends, ANewClauseStaysOffAnEndsLine)
{
    // An end's facts run to the end of its line, so a new classifier goes on the head, not after
    // it.
    const std::string source = kLine + "\n    target multiplicity \"*\"\n}\n";
    Relationship line = *parse(source).model.relationships.begin();
    line.classifiers = { "HTTPS" };
    line.source_end.role = "owner";
    auto r = patched(source, op::UpdateRelationship { line });
    EXPECT_EQ(r.source,
        kLine + " classifier \"HTTPS\"\n    source \"owner\"\n    target multiplicity \"*\"\n}\n");
}

TEST(Ends, ANewEndKeepsTheCommentThatEndsTheLine)
{
    const std::string source = kLine + "  // note\n}\n";
    Relationship line = *parse(source).model.relationships.begin();
    line.target_end.role = "x";
    auto r = patched(source, op::UpdateRelationship { line });
    EXPECT_EQ(r.source, kLine + "  // note\n    target \"x\"\n}\n");
}

TEST(Ends, ChangingAnEndRewritesTheOldMultiplicity)
{
    // The old clause goes, and both ends say what it said, in place: the rest of the file stays.
    const std::string source = "// keep me\nmodel {\n  a = class  // A\n  b = class\n  a -> b "
                               "multiplicity \"1\" \"*\"\n}\n";
    ParseResult parsed = parse(source);
    Relationship line = *parsed.model.relationships.begin();
    line.source_end.role = "owner";
    auto r = test::ok(update_source(source, op::UpdateRelationship { line }, &parsed));
    EXPECT_TRUE(r.minimal) << r.source;
    EXPECT_EQ(r.source,
        "// keep me\nmodel {\n  a = class  // A\n  b = class\n  a -> b\n"
        "    source \"owner\" multiplicity \"1\"\n    target multiplicity \"*\"\n}\n");
    EXPECT_TRUE(errors(r.result).empty());
}

TEST(Ends, ANewLineIsWrittenWithItsEnds)
{
    const std::string source = "model {\n  a = class\n  b = class\n}\n";
    ParseResult parsed = parse(source);
    Relationship line;
    line.id = "a->b";
    line.source = { "a" };
    line.target = { "b" };
    line.target_end.multiplicity = "*";
    auto r = test::ok(update_source(source, op::AddRelationship { line }, &parsed));
    EXPECT_NE(r.source.find("  a -> b\n    target multiplicity \"*\"\n"), std::string::npos)
        << r.source;
}

TEST(Ends, AKindPresetsItsEnds)
{
    ParseResult r = parse(
        "use \"uml@^1\"\nkind owns = uml:composes {}\nmodel {\n  a = uml:class\n  b = uml:class\n"
        "  a -[uml:composes]-> b\n  a -[uml:aggregates]-> b target \"part\"\n"
        "  a -[owns]-> b source shared\n  a -[uml:associates]-> b\n}\n");
    EXPECT_TRUE(errors(r).empty()) << errors(r)[0];
    LibraryArt art = test::builtin_art(r.model);
    ASSERT_TRUE(art.relationship_ends);
    auto ends = [&](std::size_t i) {
        auto it = r.model.relationships.begin();
        std::advance(it, i);
        return effective_ends(r.model.kinds, *it, art.relationship_ends);
    };
    EXPECT_EQ(ends(0).first.aggregation, Aggregation::Composite);
    EXPECT_TRUE(ends(0).second.empty());
    EXPECT_EQ(ends(1).first.aggregation, Aggregation::Shared);
    EXPECT_EQ(ends(1).second.role, std::optional<std::string>("part"));
    // Through a declared kind, and what the line says wins.
    EXPECT_EQ(ends(2).first.aggregation, Aggregation::Shared);
    EXPECT_TRUE(ends(3).first.empty());
    // The model keeps only what is written, so the printer writes the short form back.
    EXPECT_TRUE(r.model.relationships.begin()->source_end.empty());
}

TEST(Ends, DrawTheirFacts)
{
    Model model = parse(kSource).model;
    const std::string svg = test::render_with_libraries(model, "main");
    const std::string line = test::item_svg(svg, "dd-edge", "holds");
    ASSERT_FALSE(line.empty()) << svg;
    // A filled diamond at the source and an open arrowhead at the target.
    EXPECT_TRUE(test::contains(line, "marker-start=\"url(#dd-m-diamond-f-")) << line;
    EXPECT_TRUE(test::contains(line, "marker-end=\"url(#dd-m-open-f-")) << line;
    // The roles, multiplicities and the qualifier's box.
    for (const char* text : { ">order<", ">1<", ">lines<", ">1..*<", ">id: UUID<" }) {
        EXPECT_TRUE(test::contains(line, text)) << text << "\n" << line;
    }
    EXPECT_TRUE(test::contains(line, "<rect")) << line;
}

TEST(Ends, AKindsPresetEndDrawsAsTheLongForm)
{
    auto marker = [](const std::string& kind) {
        Model model = parse("use \"uml@^1\"\nmodel {\n  a = uml:class\n  b = uml:class\n  l = a -["
            + kind + "]-> b\n}\nview v {\n  include *\n}\n")
                          .model;
        return test::item_svg(test::render_with_libraries(model, "v"), "dd-edge", "l");
    };
    EXPECT_TRUE(test::contains(marker("uml:composes"), "marker-start=\"url(#dd-m-diamond-f-"))
        << marker("uml:composes");
    EXPECT_TRUE(test::contains(marker("uml:aggregates"), "marker-start=\"url(#dd-m-diamond-o-"));
    EXPECT_FALSE(test::contains(marker("uml:associates"), "marker-"));
}

TEST(Ends, AStyleThatNamesTheLineWinsOverItsEnds)
{
    // An end's arrowhead is drawn as the kind's look is, under the style blocks.
    Model model
        = parse("use \"uml@^1\"\nmodel {\n  a = uml:class\n  b = uml:class\n"
                "  pay = a -[uml:composes]-> b\n  own = a -[uml:associates]-> b source composite "
                "target navigable\n"
                "  plain = a -[uml:composes]-> b\n}\n"
                "style pay { startArrow none }\nstyle own { startArrow oval endArrow block }\n"
                "view v {\n  include *\n}\n")
              .model;
    const std::string svg = test::render_with_libraries(model, "v");
    const std::string pay = test::item_svg(svg, "dd-edge", "pay");
    EXPECT_FALSE(test::contains(pay, "marker-start")) << pay;
    const std::string own = test::item_svg(svg, "dd-edge", "own");
    EXPECT_TRUE(test::contains(own, "marker-start=\"url(#dd-m-oval-")) << own;
    EXPECT_TRUE(test::contains(own, "marker-end=\"url(#dd-m-block-")) << own;
    // A line no style names still draws what its ends say.
    EXPECT_TRUE(test::contains(
        test::item_svg(svg, "dd-edge", "plain"), "marker-start=\"url(#dd-m-diamond-f-"));
}

TEST(Ends, OwnedAndNotNavigableDraw)
{
    Model model = parse(
        "model {\n  a = class\n  b = class\n  l = a -> b\n    source owned not navigable\n}\n"
        "view v {\n  include *\n}\n")
                      .model;
    const std::string line = test::item_svg(test::render(model, "v"), "dd-edge", "l");
    EXPECT_TRUE(test::contains(line, "marker-start=\"url(#dd-m-cross-")) << line;
    EXPECT_TRUE(test::contains(line, "<circle")) << line;
}

TEST(Ends, ALibraryChecksTheEndsItPresets)
{
    auto manifest = test::ok(Json::parse(R"({"format":"diadraw-library","formatVersion":1,
    "name":"x","version":"1.0.0","license":"MIT","relationships":{
      "a":{"ends":{"source":{"aggregation":"both"}}},
      "b":{"ends":{"middle":{}}},
      "c":{"ends":{"target":{"navigable":true,"colour":"red"}}}}})"));
    auto issues = library::validate_manifest(manifest);
    auto has = [&](std::string_view path, bool error) {
        return std::any_of(issues.begin(), issues.end(),
            [&](const library::ManifestIssue& i) { return i.path == path && i.error == error; });
    };
    EXPECT_TRUE(has("relationships.a.ends.source", true));
    EXPECT_TRUE(has("relationships.b.ends.middle", true));
    EXPECT_TRUE(has("relationships.c.ends.target.colour", false));
}

TEST(Ends, DrawioAssociationsComeInAndGoBack)
{
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="Order" style="rounded=0;" vertex="1" parent="1">
      <mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="Line" style="rounded=0;" vertex="1" parent="1">
      <mxGeometry x="300" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="e" value="" style="endArrow=open;startArrow=diamondThin;startFill=1;" edge="1" parent="1" source="a" target="b">
      <mxGeometry relative="1" as="geometry"/></mxCell>
    <mxCell id="m1" value="1" style="edgeLabel;align=left;" vertex="1" connectable="0" parent="e">
      <mxGeometry x="-1" relative="1" as="geometry"/></mxCell>
    <mxCell id="m2" value="lines&lt;br&gt;0..*" style="edgeLabel;html=1;align=right;" vertex="1" connectable="0" parent="e">
      <mxGeometry x="1" relative="1" as="geometry"/></mxCell>
    <mxCell id="f" value="go" style="endArrow=classic;" edge="1" parent="1" source="b" target="a">
      <mxGeometry relative="1" as="geometry"/></mxCell>
    <mxCell id="f1" value="yes" style="edgeLabel;" vertex="1" connectable="0" parent="f">
      <mxGeometry x="-1" relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    io::ImportResult r = io::import_drawio(xml);
    ASSERT_EQ(r.model.relationships.size(), 2u);
    const Relationship& e = *r.model.relationships.begin();
    EXPECT_EQ(e.kind, std::optional<std::string>("uml:associates"));
    EXPECT_EQ(e.source_end.aggregation, Aggregation::Composite);
    EXPECT_EQ(e.source_end.multiplicity, std::optional<std::string>("1"));
    EXPECT_EQ(e.target_end.role, std::optional<std::string>("lines"));
    EXPECT_EQ(e.target_end.multiplicity, std::optional<std::string>("0..*"));
    EXPECT_EQ(e.target_end.navigable, std::optional<bool>(true));
    EXPECT_FALSE(e.label);
    // A line that is no association keeps its end labels in its label, as before.
    const Relationship& f = *std::next(r.model.relationships.begin());
    EXPECT_FALSE(f.kind);
    EXPECT_TRUE(f.source_end.empty());
    EXPECT_EQ(f.label, std::optional<std::string>("go yes"));
    // The ends go back to draw.io as labels at the ends, and come in again.
    Geometry geometry = test::layout_with_libraries(r.model, "Main");
    const std::string drawio = io::export_drawio(r.model,
        { io::DrawioPage { "Main", geometry.nodes, geometry.edges } }, test::builtin_art(r.model));
    io::ImportResult again = io::import_drawio(drawio);
    ASSERT_EQ(again.model.relationships.size(), 2u);
    const Relationship& back = *again.model.relationships.begin();
    EXPECT_EQ(back.source_end, e.source_end) << drawio;
    EXPECT_EQ(back.target_end, e.target_end) << drawio;
}

TEST(Ends, DrawioNumbersOnAnArrowStayLabels)
{
    // A classic arrowhead (draw.io's default) with numbers at its ends is a flowchart, not UML.
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="Part" vertex="1" parent="1"><mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="Whole" vertex="1" parent="1"><mxGeometry x="300" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="e" value="" style="edgeStyle=orthogonalEdgeStyle;" edge="1" parent="1" source="a" target="b">
      <mxGeometry relative="1" as="geometry"/></mxCell>
    <mxCell id="m1" value="1" style="edgeLabel;" vertex="1" connectable="0" parent="e">
      <mxGeometry x="-1" relative="1" as="geometry"/></mxCell>
    <mxCell id="m2" value="2" style="edgeLabel;" vertex="1" connectable="0" parent="e">
      <mxGeometry x="1" relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    io::ImportResult r = io::import_drawio(xml);
    ASSERT_EQ(r.model.relationships.size(), 1u);
    const Relationship& e = *r.model.relationships.begin();
    EXPECT_FALSE(e.kind);
    EXPECT_TRUE(e.source_end.empty() && e.target_end.empty());
    EXPECT_EQ(e.label, std::optional<std::string>("1 2"));
}

TEST(Ends, DrawioTemplatesPutTheSourceEndOnTheEdgeItself)
{
    // draw.io's UML aggregation: the source's label is the edge's own, at its start, and the
    // diamond says the end; the line stays one-way.
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="Whole" vertex="1" parent="1"><mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="Part" vertex="1" parent="1"><mxGeometry x="300" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="e" value="parent" style="endArrow=open;html=1;endSize=12;startArrow=diamondThin;startSize=14;startFill=0;edgeStyle=orthogonalEdgeStyle;align=left;verticalAlign=bottom;" edge="1" parent="1" source="a" target="b">
      <mxGeometry x="-1" y="3" relative="1" as="geometry"/></mxCell>
    <mxCell id="m2" value="child" style="edgeLabel;resizable=0;html=1;align=right;verticalAlign=bottom;" vertex="1" connectable="0" parent="e">
      <mxGeometry x="1" relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    io::ImportResult r = io::import_drawio(xml);
    ASSERT_EQ(r.model.relationships.size(), 1u);
    const Relationship& e = *r.model.relationships.begin();
    EXPECT_EQ(e.kind, std::optional<std::string>("uml:associates"));
    EXPECT_FALSE(e.bidirectional);
    EXPECT_FALSE(e.label);
    EXPECT_EQ(e.source_end.role, std::optional<std::string>("parent"));
    EXPECT_EQ(e.source_end.aggregation, Aggregation::Shared);
    EXPECT_EQ(e.target_end.role, std::optional<std::string>("child"));
    EXPECT_FALSE(e.style && e.style->find("labelAt"));
}

TEST(Ends, AnImportedAssociationDrawsAnEditToItsEnds)
{
    // The ends say the arrowheads; the imported style keeps none of its own that would hide an
    // edit.
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="Whole" vertex="1" parent="1"><mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="Part" vertex="1" parent="1"><mxGeometry x="300" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="e" value="" style="endArrow=open;startArrow=diamondThin;startFill=0;edgeStyle=orthogonalEdgeStyle;" edge="1" parent="1" source="a" target="b">
      <mxGeometry relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    io::ImportResult r = io::import_drawio(xml);
    ASSERT_EQ(r.model.relationships.size(), 1u);
    Relationship e = *r.model.relationships.begin();
    ASSERT_TRUE(e.style);
    for (const char* k : { "startArrow", "startFill", "endArrow", "endFill" }) {
        EXPECT_FALSE(e.style->find(k)) << k;
    }
    e.source_end.aggregation = Aggregation::Composite;
    e.target_end.navigable = false;
    Model model = r.model;
    model.relationships.set(e.id, e);
    const std::string svg = test::render_with_libraries(model, "Main"); // its one line
    EXPECT_TRUE(test::contains(svg, "marker-start=\"url(#dd-m-diamond-f-")) << svg;
    EXPECT_TRUE(test::contains(svg, "marker-end=\"url(#dd-m-cross-")) << svg;
}

TEST(Ends, MovingAnEndsRoleToTheOtherEndStaysInPlace)
{
    // A new source while the target goes: the source takes the target's place, and the file stays.
    const std::string source
        = "// keep\nmodel {\n  a = class  // A\n  b = class\n  a -> b\n    target \"x\"\n}\n";
    Relationship line = *parse(source).model.relationships.begin();
    line.source_end.role = "owner";
    line.target_end = { };
    auto r = patched(source, op::UpdateRelationship { line });
    EXPECT_EQ(r.source,
        "// keep\nmodel {\n  a = class  // A\n  b = class\n  a -> b\n    source \"owner\"\n}\n");
}

TEST(Ends, AnOldMultiplicityWithOneValueStays)
{
    // Its error asks which end it is; an edit to an end leaves it for the reader.
    const std::string source
        = "model {\n  a = class\n  b = class\n  a -> b multiplicity \"1\"\n}\n";
    ParseResult parsed = parse(source);
    Relationship line = *parsed.model.relationships.begin();
    line.target_end.role = "y";
    auto r = test::ok(update_source(source, op::UpdateRelationship { line }, &parsed));
    EXPECT_NE(r.source.find("multiplicity \"1\""), std::string::npos) << r.source;
    EXPECT_NE(r.source.find("target \"y\""), std::string::npos) << r.source;
}

TEST(Ends, AnEditedImportedEndGoesBackToDrawio)
{
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="Whole" vertex="1" parent="1"><mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="Part" vertex="1" parent="1"><mxGeometry x="300" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="e" value="" style="endArrow=open;startArrow=diamondThin;startFill=0;" edge="1" parent="1" source="a" target="b">
      <mxGeometry relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    io::ImportResult r = io::import_drawio(xml);
    ASSERT_EQ(r.model.relationships.size(), 1u);
    Relationship e = *r.model.relationships.begin();
    e.source_end.aggregation = Aggregation::Composite;
    Model model = r.model;
    model.relationships.set(e.id, e);
    Geometry geometry = test::layout_with_libraries(model, "Main");
    const std::string drawio = io::export_drawio(model,
        { io::DrawioPage { "Main", geometry.nodes, geometry.edges } }, test::builtin_art(model));
    io::ImportResult again = io::import_drawio(drawio);
    ASSERT_EQ(again.model.relationships.size(), 1u);
    EXPECT_EQ(again.model.relationships.begin()->source_end.aggregation, Aggregation::Composite)
        << drawio;
}

TEST(Ends, ARemovedImportedEndFactLeavesDrawioToo)
{
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="Whole" vertex="1" parent="1"><mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="Part" vertex="1" parent="1"><mxGeometry x="300" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="e" value="" style="endArrow=open;startArrow=diamondThin;startFill=0;" edge="1" parent="1" source="a" target="b">
      <mxGeometry relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    io::ImportResult r = io::import_drawio(xml);
    ASSERT_EQ(r.model.relationships.size(), 1u);
    Relationship e = *r.model.relationships.begin();
    e.source_end = { };
    Model model = r.model;
    model.relationships.set(e.id, e);
    Geometry geometry = test::layout_with_libraries(model, "Main");
    const std::string drawio = io::export_drawio(model,
        { io::DrawioPage { "Main", geometry.nodes, geometry.edges } }, test::builtin_art(model));
    EXPECT_EQ(drawio.find("diamondThin"), std::string::npos) << drawio;
    io::ImportResult again = io::import_drawio(drawio);
    ASSERT_EQ(again.model.relationships.size(), 1u);
    EXPECT_EQ(again.model.relationships.begin()->source_end.aggregation, Aggregation::None)
        << drawio;
}

TEST(Ends, DrawiosDefaultEndArrowheadStaysOnAnImportedAssociation)
{
    // draw.io draws a classic arrowhead where the style names no endArrow; the association's look
    // draws none, so the import writes it out, and the export keeps it.
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="Whole" vertex="1" parent="1"><mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="Part" vertex="1" parent="1"><mxGeometry x="300" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="e" value="" style="startArrow=diamondThin;startFill=1;html=1;" edge="1" parent="1" source="a" target="b">
      <mxGeometry relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    io::ImportResult r = io::import_drawio(xml);
    ASSERT_EQ(r.model.relationships.size(), 1u);
    const Relationship& e = *r.model.relationships.begin();
    EXPECT_EQ(e.source_end.aggregation, Aggregation::Composite);
    const std::string svg = test::render_with_libraries(r.model, "Main");
    EXPECT_TRUE(test::contains(svg, "marker-end=\"url(#dd-m-classic-")) << svg;
    Geometry geometry = test::layout_with_libraries(r.model, "Main");
    const std::string drawio = io::export_drawio(r.model,
        { io::DrawioPage { "Main", geometry.nodes, geometry.edges } }, test::builtin_art(r.model));
    EXPECT_TRUE(test::contains(drawio, "endArrow=classic")) << drawio;
    EXPECT_FALSE(test::contains(drawio, "endArrow=none")) << drawio;
}

TEST(Ends, AnEndAddedToAPlainImportedLineGoesToDrawio)
{
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="Whole" vertex="1" parent="1"><mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="Part" vertex="1" parent="1"><mxGeometry x="300" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="e" value="" style="endArrow=classic;html=1;" edge="1" parent="1" source="a" target="b">
      <mxGeometry relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    io::ImportResult r = io::import_drawio(xml);
    ASSERT_EQ(r.model.relationships.size(), 1u);
    Relationship e = *r.model.relationships.begin();
    ASSERT_FALSE(e.kind);
    e.source_end.aggregation = Aggregation::Composite;
    Model model = r.model;
    model.relationships.set(e.id, e);
    Geometry geometry = test::layout_with_libraries(model, "Main");
    const std::string drawio = io::export_drawio(model,
        { io::DrawioPage { "Main", geometry.nodes, geometry.edges } }, test::builtin_art(model));
    EXPECT_TRUE(test::contains(drawio, "startArrow=diamondThin")) << drawio;
    EXPECT_TRUE(test::contains(drawio, "endArrow=classic")) << drawio;
    io::ImportResult again = io::import_drawio(drawio);
    ASSERT_EQ(again.model.relationships.size(), 1u);
    EXPECT_EQ(again.model.relationships.begin()->source_end.aggregation, Aggregation::Composite)
        << drawio;
}

TEST(Ends, AnArrowheadNoEndReadsStaysOnTheImportedLine)
{
    // A composition drawn with a classic arrowhead at the part: the end reads the diamond, and the
    // arrowhead stays in the line's style, so it is still drawn.
    const char* xml = R"(<mxfile><diagram name="Main"><mxGraphModel><root>
    <mxCell id="0"/><mxCell id="1" parent="0"/>
    <mxCell id="a" value="Whole" vertex="1" parent="1"><mxGeometry x="10" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="b" value="Part" vertex="1" parent="1"><mxGeometry x="300" y="20" width="80" height="40" as="geometry"/></mxCell>
    <mxCell id="e" value="" style="endArrow=classic;startArrow=diamondThin;startFill=1;" edge="1" parent="1" source="a" target="b">
      <mxGeometry relative="1" as="geometry"/></mxCell>
  </root></mxGraphModel></diagram></mxfile>)";
    io::ImportResult r = io::import_drawio(xml);
    ASSERT_EQ(r.model.relationships.size(), 1u);
    const Relationship& e = *r.model.relationships.begin();
    EXPECT_EQ(e.source_end.aggregation, Aggregation::Composite);
    ASSERT_TRUE(e.style);
    EXPECT_FALSE(e.style->find("startArrow"));
    ASSERT_TRUE(e.style->find("endArrow"));
    EXPECT_EQ(*e.style->find("endArrow"), "classic");
    const std::string svg = test::render_with_libraries(r.model, "Main");
    EXPECT_TRUE(test::contains(svg, "marker-end=\"url(#dd-m-classic-")) << svg;
    Geometry geometry = test::layout_with_libraries(r.model, "Main");
    const std::string drawio = io::export_drawio(r.model,
        { io::DrawioPage { "Main", geometry.nodes, geometry.edges } }, test::builtin_art(r.model));
    EXPECT_TRUE(test::contains(drawio, "endArrow=classic")) << drawio;
}

} // namespace ends_test
