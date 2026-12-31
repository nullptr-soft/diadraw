// Kind facts: the facts a library kind declares (`"facts"` in its manifest) and an element or a
// line states with a clause (`trigger timer`, `condition "approved"`, `initiator buyer`). How the
// manifest is checked, how clauses lower, are checked, print and patch, and how element-valued
// facts follow renames and removals.

#include <gtest/gtest.h>

#include <algorithm>
#include <memory>

#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/lsp/features.hpp"
#include "diadraw/model/json.hpp"
#include "helpers.hpp"

namespace facts_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    // `timer_event` is a shape that draws the `event` kind, so it has the event's facts too.
    const char* const kBundle
        = R"({"format":"diadraw-library","formatVersion":1,"name":"flowy","version":"1.0.0",
  "license":"MIT",
  "shapes":{"timer_event":{"base":"ellipse","kind":"event"}},
  "kinds":{
    "event":{"base":"ellipse","facts":{
      "trigger":{"values":["none","message","timer"],"default":"none","description":"What starts it"},
      "interrupting":{"type":"bool","default":true}}},
    "task":{"base":"rounded","facts":{"loop":{"values":["none","standard"],"default":"none"}}},
    "choreo":{"base":"rect","facts":{"party":{"type":"elements"},"initiator":{"type":"element"}}},
    "plain":{"base":"rect"}},
  "relationships":{"msg":{"label":"Message","facts":{"message":{"type":"element"}}}},
  "plainRelationship":{"facts":{"condition":{"type":"text"},"default":{"type":"bool","default":false}}}})";

    std::shared_ptr<const Json> flowy()
    {
        auto bundle = library::parse_bundle(kBundle);
        if (!bundle) {
            test::stop("the test library is not valid");
        }
        return std::make_shared<const Json>(std::move(*bundle));
    }

    library::LibrarySet flowy_set()
    {
        return library::LibrarySet({ { { "flowy", "^1", "flowy" }, flowy() } });
    }

    /// The flowy library known to lowering, as the built-in libraries are.
    const ParseOptions& flowy_options()
    {
        static const auto set = flowy_set();
        static const ParseOptions options { set.lookup(), set.kind_bases(), { }, { }, { }, { } };
        return options;
    }

    ParseResult parse_flowy(std::string_view source) { return parse(source, flowy_options()); }

    const char* const kSource = R"dd(import "flowy@^1"

model {
  shop = system "Shop" {
    buyer = person "Buyer"
    seller = person "Seller"
    begin = flowy:event "Order" trigger message
    late = flowy:timer_event "2 days" trigger timer interrupting false
    review = flowy:task "Review"
      loop standard
    deal = flowy:choreo "Deal" party buyer party seller initiator buyer
    review -> begin "back" condition "rework"
    begin -> review default true
    seller -[flowy:msg]-> buyer message deal
  }
}
)dd";

    using test::errors;
    using test::warnings;

    SourceUpdate patched(const std::string& source, const Operation& op)
    {
        ParseResult parsed = parse_flowy(source);
        auto r = test::ok(update_source(source, op, &parsed, flowy_options()));
        for (const auto& d : r.result.diagnostics) {
            EXPECT_NE(d.severity, Severity::Error) << d.message;
        }
        EXPECT_TRUE(r.minimal) << r.source;
        for (std::size_t i = 1; i < r.edits.size(); ++i) {
            EXPECT_LE(r.edits[i - 1].to, r.edits[i].from) << r.source;
        }
        return r;
    }

    const Relationship& line_from(const Model& model, std::string_view source)
    {
        for (const auto& r : model.relationships) {
            if (r.source.element == source) {
                return r;
            }
        }
        test::stop("no line from " + std::string(source));
    }

} // namespace

TEST(Facts, LowerIntoTheModel)
{
    ParseResult r = parse_flowy(kSource);
    EXPECT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    const Element& late = *r.model.elements.find("shop.late");
    EXPECT_EQ(late.facts,
        (Facts { { "trigger", { "timer" }, FactValueKind::Word },
            { "interrupting", { "false" }, FactValueKind::Word } }));
    // A clause on a line under the head is the element's too.
    EXPECT_EQ(r.model.elements.find("shop.review")->facts,
        (Facts { { "loop", { "standard" }, FactValueKind::Word } }));
    // Element facts hold full ids; a fact written twice holds both values.
    const Element& deal = *r.model.elements.find("shop.deal");
    EXPECT_EQ(deal.facts,
        (Facts { { "party", { "shop.buyer", "shop.seller" }, FactValueKind::Element },
            { "initiator", { "shop.buyer" }, FactValueKind::Element } }));
    // A plain line takes its source library's plain-line facts; a kind's line its kind's.
    EXPECT_EQ(line_from(r.model, "shop.review").facts,
        (Facts { { "condition", { "rework" }, FactValueKind::Text } }));
    EXPECT_EQ(line_from(r.model, "shop.begin").facts,
        (Facts { { "default", { "true" }, FactValueKind::Word } }));
    EXPECT_EQ(line_from(r.model, "shop.seller").facts,
        (Facts { { "message", { "shop.deal" }, FactValueKind::Element } }));
}

TEST(Facts, AFactTheKindDoesNotDeclareWarnsWithTheOnesItHas)
{
    const std::string head = "import \"flowy@^1\"\nmodel {\n  a = person\n  ";
    auto w = [&](const std::string& line) { return warnings(parse_flowy(head + line + "\n}\n")); };
    EXPECT_EQ(w("e = flowy:event triger timer"),
        (std::vector<std::string> { "Kind flowy:event has no fact \"triger\"; did you mean "
                                    "trigger?; its facts are trigger or interrupting" }));
    EXPECT_EQ(w("e = flowy:event trigger signal"),
        (std::vector<std::string> { "\"trigger\" is none, message or timer, not signal" }));
    EXPECT_EQ(w("e = flowy:event trigger timr"),
        (std::vector<std::string> {
            "\"trigger\" is none, message or timer, not timr; did you mean timer?" }));
    EXPECT_EQ(w("e = flowy:event trigger \"timer\""),
        (std::vector<std::string> { "\"trigger\" is none, message or timer, not \"timer\"" }));
    EXPECT_EQ(w("e = flowy:event interrupting yes"),
        (std::vector<std::string> { "\"interrupting\" is true or false, not yes" }));
    EXPECT_EQ(w("e = flowy:event trigger timer trigger message"),
        (std::vector<std::string> {
            "\"trigger\" is written more than once: the last one counts" }));
    EXPECT_EQ(w("e = flowy:plain trigger timer"),
        (std::vector<std::string> {
            "Kind flowy:plain has no fact \"trigger\": it declares none" }));
    EXPECT_EQ(w("a -> a condition approved"),
        (std::vector<std::string> {
            "A plain line from person has no fact \"condition\": it declares none; a "
            "plain line takes the facts of its source's library" }));
    EXPECT_EQ(w("e = flowy:task\n  e -> a condition approved"),
        (std::vector<std::string> { "\"condition\" is a text in quotes: condition \"approved\"" }));
    EXPECT_EQ(w("c = flowy:choreo initiator \"a\""),
        (std::vector<std::string> { "\"initiator\" names an element, not a text: initiator a" }));
    EXPECT_EQ(w("a ->> a level high"),
        (std::vector<std::string> {
            "An async line (->>) has no fact \"level\": it declares none" }));
    // A built-in kind declares no facts.
    EXPECT_EQ(w("b = container trigger timer"),
        (std::vector<std::string> { "Kind container has no fact \"trigger\": it declares none" }));
    // An element that is not there is an error.
    EXPECT_EQ(errors(parse_flowy(head + "c = flowy:choreo initiator nobody\n}\n")),
        (std::vector<std::string> { "No element \"nobody\" for \"initiator\"" }));
}

TEST(Facts, TheWarningIsAtTheClause)
{
    ParseResult r = parse_flowy(
        "import \"flowy@^1\"\nmodel {\n  e = flowy:event trigger timer trigger mesage\n}\n");
    ASSERT_EQ(r.diagnostics.size(), 2u);
    // The second value's clause, for both: written twice, and not a value.
    for (const auto& d : r.diagnostics) {
        EXPECT_EQ(d.line, 3);
        EXPECT_EQ(d.column, 33) << d.message;
    }
}

// One rule for every clause that holds one value: a warning at each repeat, and the last value
// the kind takes counts, which is the one value the model keeps.
TEST(Facts, AFactWrittenTwiceKeepsTheLastValueTheKindTakes)
{
    const std::string head = "import \"flowy@^1\"\nmodel {\n  a = person\n  ";
    auto element = [&](const std::string& line) {
        ParseResult r = parse_flowy(head + line + "\n}\n");
        return std::pair { warnings(r), r.model.elements.find("e")->facts.front().values };
    };
    using Values = std::vector<std::string>;
    auto [w, v] = element("e = flowy:event trigger timer trigger message");
    EXPECT_EQ(v, Values { "message" });
    // A value the kind does not take does not replace the one above it.
    std::tie(w, v) = element("e = flowy:event trigger timer trigger timr");
    EXPECT_EQ(w,
        (Values { "\"trigger\" is none, message or timer, not timr; did you mean timer?",
            "\"trigger\" is written more than once: the last one it takes counts" }));
    EXPECT_EQ(v, Values { "timer" });
    // With no value it takes, the last one stays, as it would alone.
    std::tie(w, v) = element("e = flowy:event trigger tmer trigger timr");
    EXPECT_EQ(v, Values { "timr" });
    // A repeat each time, all but the first.
    std::tie(w, v)
        = element("e = flowy:event interrupting true interrupting false interrupting true");
    EXPECT_EQ(w,
        (Values { "\"interrupting\" is written more than once: the last one counts",
            "\"interrupting\" is written more than once: the last one counts" }));
    EXPECT_EQ(v, Values { "true" });
    // An element fact and a line's fact, by the same rule; an `elements` fact repeats.
    ParseResult r = parse_flowy(head
        + "b = person\n  c = flowy:choreo initiator a initiator b party a party b\n"
          "  t = flowy:task\n  t -> a condition \"x\" condition \"y\"\n}\n");
    EXPECT_EQ(warnings(r),
        (Values { "\"initiator\" is written more than once: the last one counts",
            "\"condition\" is written more than once: the last one counts" }));
    const Facts& choreo = r.model.elements.find("c")->facts;
    EXPECT_EQ(find_fact(choreo, "initiator")->values, Values { "b" });
    EXPECT_EQ(find_fact(choreo, "party")->values, (Values { "a", "b" }));
    EXPECT_EQ(r.model.relationships.find("t->a")->facts.front().values, Values { "y" });
}

// Each value is checked as it is written, not as the fact's first clause is.
TEST(Facts, AFactWrittenTwiceChecksEachValueAsItIsQuoted)
{
    const std::string head = "import \"flowy@^1\"\nmodel {\n  a = person\n  ";
    using Values = std::vector<std::string>;
    ParseResult r = parse_flowy(head
        + "e = flowy:event trigger \"timer\" trigger message trigger zzz\n"
          "  f = flowy:event trigger message trigger \"timer\"\n}\n");
    EXPECT_EQ(test::summary(r),
        (Values {
            "4:19 warning \"trigger\" is a word, not a text: trigger timer",
            "4:35 warning \"trigger\" is written more than once: the last one it takes counts",
            "4:51 warning \"trigger\" is none, message or timer, not zzz",
            "4:51 warning \"trigger\" is written more than once: the last one it takes counts",
            "5:35 warning \"trigger\" is a word, not a text: trigger timer",
            "5:35 warning \"trigger\" is written more than once: the last one it takes counts",
        }));
    const Fact& e = r.model.elements.find("e")->facts.front();
    EXPECT_EQ(e.values, Values { "message" });
    EXPECT_EQ(e.value_kind, FactValueKind::Word);
    EXPECT_EQ(r.model.elements.find("f")->facts.front().values, Values { "message" });
    // With no value the kind takes, the last one is kept as it was written, as it would be alone.
    ParseResult none = parse_flowy(head + "g = flowy:event trigger zzz trigger \"timer\"\n}\n");
    EXPECT_EQ(none.model.elements.find("g")->facts.front(),
        (Fact { "trigger", { "timer" }, FactValueKind::Text }));
    // A misquoted value the kind does not take either is told the values it takes.
    EXPECT_EQ(warnings(parse_flowy(head + "g = flowy:event trigger \"zzz\" trigger timer\n}\n")),
        (Values { "\"trigger\" is none, message or timer, not \"zzz\"",
            "\"trigger\" is written more than once: the last one counts" }));
    // An element fact, by the same rule.
    ParseResult element
        = parse_flowy(head + "b = person\n  c = flowy:choreo initiator \"a\" initiator b\n}\n");
    EXPECT_EQ(warnings(element),
        (Values { "\"initiator\" names an element, not a text: initiator a",
            "\"initiator\" is written more than once: the last one counts" }));
    EXPECT_EQ(
        find_fact(element.model.elements.find("c")->facts, "initiator")->values, Values { "b" });
    // A text fact, by the same rule.
    ParseResult t = parse_flowy(head + "t = flowy:task\n  t -> a condition \"x\" condition y\n}\n");
    EXPECT_EQ(warnings(t),
        (Values { "\"condition\" is a text in quotes: condition \"y\"",
            "\"condition\" is written more than once: the last one it takes counts" }));
    EXPECT_EQ(t.model.relationships.find("t->a")->facts.front().values, Values { "x" });
}

TEST(Facts, AFactWrittenTwiceIsEditedAsTheOneValueThatCounts)
{
    const std::string source
        = "import \"flowy@^1\"\nmodel {\n  e = flowy:event trigger timer trigger message\n}\n";
    Element edited = *parse_flowy(source).model.elements.find("e");
    ASSERT_EQ(edited.facts.front().values, std::vector<std::string> { "message" });
    edited.facts.front().values = { "none" };
    EXPECT_EQ(patched(source, op::UpdateElement { edited }).source,
        "import \"flowy@^1\"\nmodel {\n  e = flowy:event trigger none\n}\n");
}

TEST(Facts, ALookOrAMisspeltClauseIsReportedAsWhatItIs)
{
    EXPECT_EQ(errors(parse("model {\n  a = container \"A\" fill \"#f00\"\n}\n")),
        (std::vector<std::string> { "An element's look goes in a style rule that names it: write "
                                    "style a { fill \"#f00\" }" }));
    EXPECT_EQ(errors(parse("model {\n  a = container\n  b = container\n  a -> b dashed true\n}\n")),
        (std::vector<std::string> {
            "A line's look goes in a style rule: name the line (`name = a -> b`) and write "
            "style name { dashed true }" }));
    EXPECT_EQ(errors(parse("model {\n  a = container \"A\" clasifier \"Go\"\n}\n")),
        (std::vector<std::string> { "Unknown clause \"clasifier\"; did you mean classifier?" }));
    ParseResult r = parse("model {\n  a = container \"A\" fill \"#f00\"\n}\n");
    EXPECT_TRUE(warnings(r).empty()) << warnings(r)[0];
}

TEST(Facts, WhereAClauseEndsAStatementStarts)
{
    // A name with its value on the next line, `port`, `group` and a declaration start statements.
    ParseResult r = parse("model {\n  a = container {\n    port p\n  }\n  b = container trigger\n  "
                          "timer = container\n  group \"g\" {\n  }\n}\n");
    // `trigger` alone is a clause cut short; the next line is a declaration of its own. (`port p`
    // is the old spelling of a port, which says to write the child.)
    EXPECT_EQ(errors(r),
        (std::vector<std::string> { "A port is a child of kind port: write `p = port`",
            "\"trigger\" is no clause of this declaration: a label is a text in "
            "quotes (\"trigger\"), and a clause has a value on its line" }));
    EXPECT_TRUE(r.model.elements.contains("timer"));
    EXPECT_TRUE(r.model.elements.find("b")->facts.empty());
}

TEST(Facts, AClauseCutShortOrAPropSaysWhatToWrite)
{
    const std::string head = "import \"flowy@^1\"\nmodel {\n  a = person\n  ";
    auto errs = [&](const std::string& decl) { return errors(parse_flowy(head + decl + "\n}\n")); };
    EXPECT_EQ(errs("e = flowy:task \"R\" loop"),
        (std::vector<std::string> { "\"loop\" needs a value: none or standard" }));
    EXPECT_EQ(errs("e = flowy:event\n  e -> a condition"),
        (std::vector<std::string> { "\"condition\" needs a text in quotes: condition \"…\"" }));
    EXPECT_EQ(errs("c = flowy:choreo initiator"),
        (std::vector<std::string> { "\"initiator\" needs an element: initiator name" }));
    // The same on a line indented under the head, which goes on with it.
    EXPECT_EQ(errs("e = flowy:task \"R\"\n    loop"),
        (std::vector<std::string> { "\"loop\" needs a value: none or standard" }));
    EXPECT_EQ(errs("e = flowy:event\n  e -> a\n    condition"),
        (std::vector<std::string> { "\"condition\" needs a text in quotes: condition \"…\"" }));
    // A declaration indented by mistake still says where it goes.
    EXPECT_EQ(errs("e = flowy:task \"R\"\n    b = person"),
        (std::vector<std::string> {
            "Unexpected \"b\"; a line indented under a statement goes on with it: write this "
            "line at the statement's indentation to start a statement of its own" }));
    // `prop` is no second spelling of a fact.
    EXPECT_EQ(warnings(parse_flowy(head + "e = flowy:event prop \"trigger\" \"timer\"\n}\n")),
        (std::vector<std::string> {
            "\"trigger\" is a fact of its kind: write it as a clause, trigger timer" }));
    // Nor is a look, written without its value, nor any style key, whichever item it styles.
    EXPECT_EQ(errs("e = flowy:task \"T\" fill"),
        (std::vector<std::string> { "An element's look goes in a style rule that names it: write "
                                    "style e { fill value }" }));
    EXPECT_EQ(errs("a -> a dashed"),
        (std::vector<std::string> { "A line's look goes in a style rule: name the line "
                                    "(`name = a -> b`) and write style name { dashed value }" }));
    EXPECT_EQ(errs("e = flowy:task \"T\" endArrow open"),
        (std::vector<std::string> {
            "\"endArrow\" is a line's look, not a clause: it goes in a style rule for a line" }));
    EXPECT_EQ(errs("a -> a fill \"red\""),
        (std::vector<std::string> {
            "\"fill\" is an element's look, not a clause: it goes in a style rule for an "
            "element" }));
    // A word after a line that has its label is no label.
    EXPECT_EQ(errors(parse(head + "a -> a \"x\" zz\n}\n")),
        (std::vector<std::string> {
            "\"zz\" is no clause of this line: a clause has a value on its line" }));
    // A look is never a fact, whatever library the kind is from.
    EXPECT_EQ(
        errors(parse(
            "import \"elsewhere@^1\"\nmodel {\n  t = elsewhere:task \"T\" stroke \"#f00\"\n}\n")),
        (std::vector<std::string> { "An element's look goes in a style rule that names it: write "
                                    "style t { stroke \"#f00\" }" }));
}

TEST(Facts, ALineOfItsOwnIsAFactOnlyWhenItIsTheClauseAlone)
{
    const std::string head = "import \"flowy@^1\"\nmodel {\n  review = flowy:task \"R\"\n";
    // `b person "B"` is a declaration missing its `=`, not a fact.
    ParseResult missing = parse_flowy(head + "  b person \"B\"\n}\n");
    EXPECT_FALSE(errors(missing).empty());
    EXPECT_TRUE(missing.model.elements.find("review")->facts.empty());
    // A lone `name value` the kind does not declare, indented under the declaration, says it may
    // be a statement.
    EXPECT_EQ(warnings(parse_flowy(head + "    owner standard\n}\n")),
        (std::vector<std::string> {
            "Kind flowy:task has no fact \"owner\"; its facts are loop; this line is indented "
            "under the declaration, so it is its clause: a statement of its own starts "
            "with its name, at the declaration's indentation: name = kind \"…\"" }));
    // With a text too: the kind declares facts and no compartment `owner`, so it is a fact.
    ParseResult line = parse_flowy(head + "    owner \"x\"\n}\n");
    EXPECT_EQ(warnings(line),
        (std::vector<std::string> {
            "Kind flowy:task has no fact \"owner\"; its facts are loop; this line is indented "
            "under the declaration, so it is its clause: a statement of its own starts "
            "with its name, at the declaration's indentation: name = kind \"…\"" }));
    EXPECT_TRUE(line.model.elements.find("review")->compartments.empty());
    // Not indented, the line is a statement of its own, which says where its clause goes.
    EXPECT_EQ(errors(parse_flowy(head + "  owner standard\n}\n")),
        (std::vector<std::string> {
            "Expected ->, ->>, <-> or -[kind]-> after \"owner\", found "
            "\"standard\"; a clause goes on a line indented under its statement" }));
}

TEST(Facts, ALineOfItsOwnHoldsAnyClauses)
{
    const std::string head = "import \"flowy@^1\"\nmodel {\n  a = person\n  b = person\n";
    ParseResult r = parse_flowy(head
        + "  c = flowy:choreo \"C\"\n    party a party b\n    initiator a tag \"x\"\n"
          "  e = flowy:event \"E\"\n    trigger timer interrupting false\n}\n");
    EXPECT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    EXPECT_EQ(r.model.elements.find("c")->facts,
        (Facts { { "party", { "a", "b" }, FactValueKind::Element },
            { "initiator", { "a" }, FactValueKind::Element } }));
    EXPECT_EQ(r.model.elements.find("c")->tags, (std::vector<std::string> { "x" }));
    EXPECT_EQ(r.model.elements.find("e")->facts.size(), 2u);
    // A name and a kind on a line of their own are a declaration missing its `=`.
    EXPECT_EQ(errors(parse_flowy(head + "  c = flowy:task \"C\"\n  d person\n}\n")),
        (std::vector<std::string> { "A declaration starts with its name: d = person \"…\"" }));
    EXPECT_EQ(errors(parse_flowy(head + "  c = flowy:task \"C\"\n  d flowy:task\n}\n")),
        (std::vector<std::string> { "A declaration starts with its name: d = flowy:task \"…\"" }));
    // After a line too, or with a clause after it.
    EXPECT_EQ(errors(parse_flowy(head + "  a -> b\n  d person\n}\n")),
        (std::vector<std::string> { "A declaration starts with its name: d = person \"…\"" }));
    EXPECT_EQ(errors(parse_flowy(head + "  a -[flowy:msg]-> b\n  d person tag \"x\"\n}\n")),
        (std::vector<std::string> { "A declaration starts with its name: d = person \"…\"" }));
    // Under a library nobody resolves, the kind's facts are not known: the clause stays a fact, and
    // the library's absence is what the check reports.
    ParseResult unresolved
        = parse("import \"nope@^1\"\nmodel {\n  a = nope:task\n    d person\n}\n");
    EXPECT_TRUE(errors(unresolved).empty()) << errors(unresolved)[0];
    EXPECT_EQ(unresolved.model.elements.find("a")->facts,
        (Facts { { "d", { "person" }, FactValueKind::Word } }));
    // A name close to a fact is a misspelt fact, not a statement.
    EXPECT_EQ(warnings(parse_flowy(head + "  c = flowy:task \"C\"\n    lop standard\n}\n")),
        (std::vector<std::string> {
            "Kind flowy:task has no fact \"lop\"; did you mean loop?; its facts are loop" }));
}

TEST(Facts, AClauseAddedAfterAFactOnALineOfItsOwnKeepsTheText)
{
    const std::string source
        = "import \"flowy@^1\"\n\n// keep me\nmodel {\n  a = person   // and me\n\n"
          "  r = flowy:task \"R\"\n    loop standard\n}\n";
    Element r = *parse_flowy(source).model.elements.find("r");
    r.tags.push_back("x");
    auto tagged = patched(source, op::UpdateElement { r });
    EXPECT_NE(tagged.source.find("// keep me\n"), std::string::npos) << tagged.source;
    EXPECT_NE(tagged.source.find("    loop standard tag \"x\"\n"), std::string::npos)
        << tagged.source;
    r = *parse_flowy(source).model.elements.find("r");
    r.facts.push_back({ "owner", { "a" }, FactValueKind::Word });
    auto owned = patched(source, op::UpdateElement { r });
    EXPECT_NE(owned.source.find("  a = person   // and me\n"), std::string::npos) << owned.source;
    EXPECT_NE(owned.source.find("    loop standard owner a\n"), std::string::npos) << owned.source;
}

TEST(Facts, PrintAndReadBack)
{
    Model model = parse_flowy(kSource).model;
    const std::string printed = print(model);
    EXPECT_NE(printed.find("late = flowy:timer_event \"2 days\" trigger timer interrupting false"),
        std::string::npos)
        << printed;
    EXPECT_NE(printed.find("deal = flowy:choreo \"Deal\" party buyer party seller initiator buyer"),
        std::string::npos)
        << printed;
    EXPECT_NE(
        printed.find("shop.review -> shop.begin \"back\" condition \"rework\""), std::string::npos)
        << printed;
    ParseResult again = parse_flowy(printed);
    EXPECT_TRUE(again.diagnostics.empty()) << again.diagnostics[0].message;
    EXPECT_EQ(
        again.model.elements.find("shop.deal")->facts, model.elements.find("shop.deal")->facts);
    EXPECT_EQ(print(again.model), printed);
}

TEST(Facts, TravelThroughJson)
{
    Model model = parse_flowy(kSource).model;
    Model back = test::ok(model_from_json(to_json(model)));
    EXPECT_EQ(back, model);
    const Json j = to_json(*model.elements.find("shop.deal"));
    const Json* kind = j.get("facts")->as_array()[0].get("valueKind");
    ASSERT_TRUE(kind);
    EXPECT_EQ(kind->as_string(), "element");
    EXPECT_FALSE(
        to_json(*model.elements.find("shop.late")).get("facts")->as_array()[0].get("valueKind"));
    // A fact the parser would read as another clause, or one listed twice, is refused.
    auto element = [](const std::string& facts) {
        return element_from_json(
            *Json::parse(R"({"id":"a","kind":"person","name":"A","tags":[],"ports":[],)"
                         R"("properties":{},"facts":)"
                + facts + "}"));
    };
    EXPECT_TRUE(element(R"([{"name":"loop","values":["standard"]}])"));
    EXPECT_FALSE(element(R"([{"name":"tag","values":["x"]}])"));
    EXPECT_FALSE(element(R"([{"name":"loop","values":["a"]},{"name":"loop","values":["b"]}])"));
    EXPECT_FALSE(element(R"([{"name":"two words","values":["x"]}])"));
}

TEST(Facts, AValueThatIsNoWordIsPrintedAsAText)
{
    // As the checks report it, rather than a clause that does not read back.
    EXPECT_EQ(Printer().fact({ "loop", { "-", "1.2.3", "x y", "standard" }, FactValueKind::Word }),
        " loop \"-\" loop \"1.2.3\" loop \"x y\" loop standard");
    Model model = parse_flowy(kSource).model;
    EXPECT_EQ(
        Printer(model).fact({ "party", { "x y", "shop.buyer" }, FactValueKind::Element }, "shop"),
        " party \"x y\" party buyer");
}

TEST(Facts, TheOperationsCheckTheirShape)
{
    Model model = parse_flowy(kSource).model;
    Element late = *model.elements.find("shop.late");
    late.facts.push_back({ "trigger", { "none" }, FactValueKind::Word });
    EXPECT_TRUE(test::contains(
        test::apply_error(model, op::UpdateElement { late }), "the fact \"trigger\" twice"));
    late.facts = { { "trigger", { }, FactValueKind::Word } };
    EXPECT_TRUE(
        test::contains(test::apply_error(model, op::UpdateElement { late }), "without a value"));
    late.facts = { { "no such", { "x" }, FactValueKind::Word } };
    EXPECT_TRUE(test::contains(test::apply_error(model, op::UpdateElement { late }), "not a name"));
}

TEST(Facts, AnInspectorEditChangesOnlyItsClause)
{
    Element late = *parse_flowy(kSource).model.elements.find("shop.late");
    late.facts[0].values = { "message" };
    auto r = patched(kSource, op::UpdateElement { late });
    EXPECT_NE(
        r.source.find("late = flowy:timer_event \"2 days\" trigger message interrupting false\n"),
        std::string::npos)
        << r.source;
    // Removing a fact takes its clause; a new one goes at the end of the head.
    late.facts = { { "interrupting", { "false" }, FactValueKind::Word } };
    r = patched(kSource, op::UpdateElement { late });
    EXPECT_NE(r.source.find("late = flowy:timer_event \"2 days\" interrupting false\n"),
        std::string::npos)
        << r.source;
    Element review = *parse_flowy(kSource).model.elements.find("shop.review");
    review.facts.clear();
    r = patched(kSource, op::UpdateElement { review });
    EXPECT_NE(r.source.find("    review = flowy:task \"Review\"\n    deal"), std::string::npos)
        << r.source;
    Element begin = *parse_flowy(kSource).model.elements.find("shop.begin");
    begin.facts.push_back({ "interrupting", { "false" }, FactValueKind::Word });
    r = patched(kSource, op::UpdateElement { begin });
    EXPECT_NE(r.source.find("begin = flowy:event \"Order\" trigger message interrupting false\n"),
        std::string::npos)
        << r.source;
}

TEST(Facts, AnInspectorEditOfALinesFacts)
{
    Relationship back = line_from(parse_flowy(kSource).model, "shop.review");
    back.facts[0].values = { "needs \"rework\"" };
    back.facts.push_back({ "default", { "false" }, FactValueKind::Word });
    auto r = patched(kSource, op::UpdateRelationship { back });
    EXPECT_NE(r.source.find(
                  "review -> begin \"back\" condition \"needs \\\"rework\\\"\" default false\n"),
        std::string::npos)
        << r.source;
}

TEST(Facts, AnElementFactGainsAndLosesValues)
{
    Element deal = *parse_flowy(kSource).model.elements.find("shop.deal");
    deal.facts[0].values.pop_back();
    auto r = patched(kSource, op::UpdateElement { deal });
    EXPECT_NE(r.source.find("deal = flowy:choreo \"Deal\" party buyer initiator buyer\n"),
        std::string::npos)
        << r.source;
    deal.facts[0].values = { "shop.buyer", "shop.seller", "shop.review" };
    r = patched(kSource, op::UpdateElement { deal });
    EXPECT_NE(
        r.source.find("party buyer party seller initiator buyer party review\n"), std::string::npos)
        << r.source;
}

TEST(Facts, RenamingAnElementRewritesTheFactsThatNameIt)
{
    ParseResult parsed = parse_flowy(kSource);
    auto op = test::ok(editor::IdRename(parsed).change_element_id("shop.buyer", "customer"));
    ASSERT_TRUE(op);
    Model after = test::apply_ok(parsed.model, *op);
    EXPECT_EQ(after.elements.find("shop.deal")->facts,
        (Facts { { "party", { "shop.customer", "shop.seller" }, FactValueKind::Element },
            { "initiator", { "shop.customer" }, FactValueKind::Element } }));
    EXPECT_EQ(line_from(after, "shop.seller").facts,
        (Facts { { "message", { "shop.deal" }, FactValueKind::Element } }));
    // And in the text, through the references lowering recorded.
    auto r = test::ok(update_source(kSource, *op, &parsed, flowy_options()));
    EXPECT_NE(r.source.find("party customer party seller initiator customer"), std::string::npos)
        << r.source;
}

TEST(Facts, RemovingAnElementDropsTheFactValuesThatNameIt)
{
    Model model = parse_flowy(kSource).model;
    auto removed = test::apply_ok(model, op::RemoveElement { "shop.buyer" });
    EXPECT_EQ(removed.elements.find("shop.deal")->facts,
        (Facts { { "party", { "shop.seller" }, FactValueKind::Element } }));
    // A line's fact that names a removed element goes too.
    auto gone = test::apply_ok(model, op::RemoveElement { "shop.deal" });
    EXPECT_TRUE(line_from(gone, "shop.seller").facts.empty());
}

namespace {

    const char* const kGrouped = R"dd(import "flowy@^1"

model {
  g = container "G"
  h = container "H"
  buyer = person "Buyer"
  seller = person "Seller"
  r = flowy:task "R" in g
  deal = flowy:choreo "Deal" party g initiator buyer in g
  deliver = seller -[flowy:msg]-> buyer message g in g
  buyer -> seller condition "paid" in g
  note1 = process "n" on deliver
  t = flowy:task "T" loop standard on deliver
}
)dd";

} // namespace

TEST(Facts, ANewFactGoesBeforeAnIn)
{
    // `in` takes the names after it: a fact added goes before it, and the `in` stays as written.
    Element r = *parse_flowy(kGrouped).model.elements.find("r");
    r.facts.push_back({ "loop", { "standard" }, FactValueKind::Word });
    auto added = patched(kGrouped, op::UpdateElement { r });
    EXPECT_NE(added.source.find("  r = flowy:task \"R\" loop standard in g\n"), std::string::npos)
        << added.source;
    EXPECT_EQ(added.result.model.elements.find("r")->facts, r.facts);
    // With a new `in` too, in the same edit.
    r.member_of = { "h" };
    auto moved = patched(kGrouped, op::UpdateElement { r });
    EXPECT_NE(moved.source.find("  r = flowy:task \"R\" loop standard in h\n"), std::string::npos)
        << moved.source;
    // A line's fact the same.
    Relationship line = line_from(parse_flowy(kGrouped).model, "buyer");
    line.facts.push_back({ "default", { "true" }, FactValueKind::Word });
    auto more = patched(kGrouped, op::UpdateRelationship { line });
    EXPECT_NE(more.source.find("  buyer -> seller condition \"paid\" default true in g\n"),
        std::string::npos)
        << more.source;
}

TEST(Facts, ANewLineFactGoesOnTheHeadWhenInIsOnAnEndsLine)
{
    // `in` written on an end's line ends that end's facts: a new fact goes on the head, and only
    // that clause is written (patched checks the edit is minimal).
    const std::string source
        = "import \"flowy@^1\"\nmodel {\n  g = container\n  a = flowy:task\n  b = flowy:task\n"
          "  a -> b \"go\"\n    source \"from\" in g\n}\n";
    Relationship line = line_from(parse_flowy(source).model, "a");
    ASSERT_EQ(line.member_of, std::vector<ElementId> { "g" });
    line.facts.push_back({ "condition", { "paid" }, FactValueKind::Text });
    auto r = patched(source, op::UpdateRelationship { line });
    EXPECT_NE(r.source.find("  a -> b \"go\" condition \"paid\"\n    source \"from\" in g\n"),
        std::string::npos)
        << r.source;
    EXPECT_EQ(line_from(r.result.model, "a").facts, line.facts);
}

TEST(Facts, RemovingAGroupTakesItFromInAndFromTheFacts)
{
    ParseResult parsed = parse_flowy(kGrouped);
    const op::RemoveElement remove { "g" };
    auto removed = test::apply_ok(parsed.model, remove);
    const Element& deal = *removed.elements.find("deal");
    EXPECT_TRUE(deal.member_of.empty());
    EXPECT_EQ(deal.facts, (Facts { { "initiator", { "buyer" }, FactValueKind::Element } }));
    const Relationship& line = line_from(removed, "seller");
    EXPECT_TRUE(line.member_of.empty());
    EXPECT_TRUE(line.facts.empty());
    EXPECT_TRUE(line_from(removed, "buyer").member_of.empty());
    auto r = test::ok(update_source(kGrouped, remove, &parsed, flowy_options()));
    EXPECT_TRUE(errors(r.result).empty()) << r.source;
    EXPECT_NE(r.source.find("  deal = flowy:choreo \"Deal\" initiator buyer\n"), std::string::npos)
        << r.source;
    EXPECT_NE(r.source.find("  deliver = seller -[flowy:msg]-> buyer\n"), std::string::npos)
        << r.source;
    EXPECT_NE(r.source.find("  buyer -> seller condition \"paid\"\n"), std::string::npos)
        << r.source;
}

TEST(Facts, ANewIdFollowsInTheFactsAndInAndOn)
{
    ParseResult parsed = parse_flowy(kGrouped);
    auto op = test::ok(editor::IdRename(parsed).change_element_id("g", "k"));
    ASSERT_TRUE(op);
    auto r = test::ok(update_source(kGrouped, *op, &parsed, flowy_options()));
    EXPECT_TRUE(errors(r.result).empty()) << r.source;
    EXPECT_NE(r.source.find("  deal = flowy:choreo \"Deal\" party k initiator buyer in k\n"),
        std::string::npos)
        << r.source;
    EXPECT_NE(r.source.find("  deliver = seller -[flowy:msg]-> buyer message k in k\n"),
        std::string::npos)
        << r.source;
    EXPECT_NE(r.source.find("  buyer -> seller condition \"paid\" in k\n"), std::string::npos)
        << r.source;
    // A note on the line keeps it, as the line's facts change.
    EXPECT_EQ(r.result.model.elements.find("note1")->on_relationship, "deliver");
    // Renaming an end of the line with a note on it and facts on it.
    auto seller = test::ok(editor::IdRename(parsed).change_element_id("seller", "vendor"));
    ASSERT_TRUE(seller);
    auto s = test::ok(update_source(kGrouped, *seller, &parsed, flowy_options()));
    EXPECT_TRUE(errors(s.result).empty()) << s.source;
    EXPECT_NE(s.source.find("  deliver = vendor -[flowy:msg]-> buyer message g in g\n"),
        std::string::npos)
        << s.source;
    EXPECT_NE(s.source.find("  buyer -> vendor condition \"paid\" in g\n"), std::string::npos)
        << s.source;
    const Relationship& line = line_from(s.result.model, "vendor");
    EXPECT_EQ(line.facts, (Facts { { "message", { "g" }, FactValueKind::Element } }));
    EXPECT_EQ(s.result.model.elements.find("note1")->on_relationship, "deliver");
    // Renaming what has facts and an `in`, or facts and an `on` a line, keeps them.
    for (const auto& [from, to] : { std::pair { "deal", "pact" }, std::pair { "t", "u" } }) {
        auto renamed = test::ok(editor::IdRename(parsed).change_element_id(from, to));
        ASSERT_TRUE(renamed);
        auto u = test::ok(update_source(kGrouped, *renamed, &parsed, flowy_options()));
        EXPECT_TRUE(errors(u.result).empty()) << u.source;
        const Element& was = *parsed.model.elements.find(from);
        const Element& now = *u.result.model.elements.find(to);
        EXPECT_EQ(now.facts, was.facts) << u.source;
        EXPECT_EQ(now.member_of, was.member_of) << u.source;
        EXPECT_EQ(now.on_relationship, was.on_relationship) << u.source;
    }
}

TEST(Facts, ATextFactPrintsAndReadsBackAsAFact)
{
    // `condition "x"` reads as a compartment's line to the parser; it is printed and read back as
    // the fact it is.
    const std::string source = "import \"flowy@^1\"\nmodel {\n  a = flowy:task \"A\"\n  b = "
                               "flowy:task\n  a -> b condition \"paid\"\n}\n";
    ParseResult first = parse_flowy(source);
    ASSERT_TRUE(first.diagnostics.empty()) << first.diagnostics[0].message;
    const std::string printed = print(first.model);
    ParseResult again = parse_flowy(printed);
    EXPECT_TRUE(again.diagnostics.empty()) << again.diagnostics[0].message;
    EXPECT_EQ(again.model, first.model);
    EXPECT_EQ(print(again.model), printed);
}

TEST(Facts, ACompartmentADocumentKindDeclaresStaysALine)
{
    // Over a kind with facts, the compartment a document's kind declares is a compartment's line,
    // and one named as a fact of the kind it is built on is warned about.
    const std::string source
        = "import \"flowy@^1\"\nkind card = flowy:task {\n  compartment risk\n}\n"
          "kind odd = flowy:task {\n  compartment loop\n}\nmodel {\n  c = "
          "card \"C\" risk \"high\"\n}\n";
    ParseResult r = parse_flowy(source);
    EXPECT_TRUE(errors(r).empty()) << errors(r)[0];
    const Element& c = *r.model.elements.find("c");
    EXPECT_TRUE(c.facts.empty());
    EXPECT_EQ(test::compartment_lines_of(c, "risk"), std::vector<std::string> { "high" });
    EXPECT_EQ(warnings(r),
        (std::vector<std::string> {
            "Compartment \"loop\" is a fact of \"flowy:task\": `loop \"…\"` "
            "states that fact, so name the compartment otherwise" }));
}

TEST(Facts, ASessionParsesOnceAnEditWithItsLibrariesOptions)
{
    // A library lowering does not know resolves `initiator buyer` to the element only when the
    // text is parsed with it: the session asks its host for the options of its library imports.
    const std::string without
        = "model {\n  buyer = person\n  deal = flowy:choreo \"D\" initiator buyer\n}\n";
    const std::string with = "import \"flowy@^1\"\n" + without;
    int asks = 0;
    auto provider = [&](const Model& m) -> std::optional<ParseOptions> {
        ++asks;
        if (m.libraries && !m.libraries->empty()) {
            return flowy_options();
        }
        return std::nullopt;
    };
    auto resolved = [](const editor::Session& s) {
        const Element* deal = s.parsed().model.elements.find("deal");
        return deal && !deal->facts.empty() && deal->facts[0].value_kind == FactValueKind::Element;
    };
    editor::Session s(with, nullptr);
    EXPECT_FALSE(resolved(s));
    s.set_parse_options(provider);
    EXPECT_EQ(asks, 1);
    EXPECT_TRUE(resolved(s));
    // An edit that keeps the library imports is parsed once, with the options it had.
    std::size_t parses = s.parse_count();
    s.set_source(with + "// more\n");
    EXPECT_EQ(s.parse_count(), parses + 1);
    EXPECT_EQ(asks, 1);
    EXPECT_TRUE(resolved(s));
    // One that drops them reads the text without, in one parse too: nothing to ask for.
    parses = s.parse_count();
    s.set_source(without);
    EXPECT_EQ(s.parse_count(), parses + 1);
    EXPECT_EQ(asks, 1);
    EXPECT_FALSE(resolved(s));
    EXPECT_FALSE(s.parsed().options.libraries);
    // An operation that adds a `use` asks again too, and its result is read with the library.
    LibraryUse use { "flowy", "^1", "flowy" };
    auto added = s.apply(op::UseLibrary { use, std::nullopt });
    ASSERT_TRUE(added) << added.error().message;
    EXPECT_EQ(asks, 2);
    EXPECT_TRUE(resolved(s));
    const Element* deal = added->result.model.elements.find("deal");
    ASSERT_TRUE(deal);
    EXPECT_EQ(deal->facts[0].value_kind, FactValueKind::Element);
    // Another library import is asked for while the text is parsed: still one parse.
    parses = s.parse_count();
    s.set_source("import \"other@^1\"\n" + s.source());
    EXPECT_EQ(s.parse_count(), parses + 1);
    EXPECT_EQ(asks, 3);
    EXPECT_TRUE(resolved(s));
    // The host has new libraries: asked again, and read with them.
    parses = s.parse_count();
    s.refresh_libraries();
    EXPECT_EQ(asks, 4);
    EXPECT_EQ(s.parse_count(), parses + 1);
    EXPECT_TRUE(resolved(s));
}

TEST(Facts, ASessionsProviderCanBeReplacedOrRemoved)
{
    const std::string source
        = "import \"flowy@^1\"\nmodel {\n  buyer = person\n  deal = flowy:choreo "
          "\"D\" initiator buyer\n}\n";
    editor::Session s(source, nullptr);
    // Built-in-only options: nothing to read again.
    std::size_t parses = s.parse_count();
    s.set_parse_options([](const Model&) -> std::optional<ParseOptions> { return std::nullopt; });
    EXPECT_EQ(s.parse_count(), parses);
    s.set_parse_options(
        [](const Model&) -> std::optional<ParseOptions> { return flowy_options(); });
    EXPECT_TRUE(s.parsed().options.libraries);
    // A provider that gives none reads the text without the options it had.
    s.set_parse_options([](const Model&) -> std::optional<ParseOptions> { return std::nullopt; });
    EXPECT_FALSE(s.parsed().options.libraries);
    // And no provider at all, too.
    s.set_parse_options(
        [](const Model&) -> std::optional<ParseOptions> { return flowy_options(); });
    EXPECT_TRUE(s.parsed().options.libraries);
    s.set_parse_options(nullptr);
    EXPECT_FALSE(s.parsed().options.libraries);
    s.set_source(source + "// more\n");
    EXPECT_FALSE(s.parsed().options.libraries);
}

TEST(Facts, AnUpdateIsParsedWithTheOptionsItsTextWas)
{
    // dsl::update_source given no options reads its patch with those of the parse it was given.
    const std::string source
        = "import \"flowy@^1\"\nmodel {\n  buyer = person\n  deal = flowy:choreo "
          "\"D\" initiator buyer\n}\n";
    ParseResult parsed = parse_flowy(source);
    Element deal = *parsed.model.elements.find("deal");
    deal.name = "Deal";
    auto r = test::ok(update_source(source, op::UpdateElement { deal }, &parsed));
    EXPECT_TRUE(r.result.options.libraries);
    EXPECT_EQ(r.result.model.elements.find("deal")->facts,
        (Facts { { "initiator", { "buyer" }, FactValueKind::Element } }));
}

// The text reads it as a part of the look. Written anew it would too, and lose its comments.
TEST(Facts, OneThatReadsAsAnErrorIsRefused)
{
    const std::string source = "import \"flowy@^1\"\n// Deals\nmodel {\n  buyer = person // who\n"
                               "  deal = flowy:choreo \"D\" initiator buyer // one\n"
                               "  l = deal -[flowy:msg]-> buyer // sent\n}\n";
    const ParseResult parsed = parse_flowy(source);
    ASSERT_TRUE(errors(parsed).empty());
    const Fact abstract { "abstract", { "true" }, FactValueKind::Word };
    Element deal = *parsed.model.elements.find("deal");
    deal.facts.push_back(abstract);
    Relationship line = *parsed.model.relationships.find("l");
    line.facts.push_back(abstract);
    for (const Operation& op : { Operation { op::UpdateElement { deal } },
             Operation { op::UpdateRelationship { line } } }) {
        const auto update = update_source(source, op, &parsed);
        ASSERT_FALSE(update.ok()) << update->source;
        EXPECT_TRUE(test::contains(update.error().message, "which would add an error to it: "))
            << update.error().message;
        EXPECT_TRUE(test::contains(update.error().message, "abstract")) << update.error().message;
    }
}

TEST(Facts, ManifestsAreChecked)
{
    auto m = Json::parse(R"({"name":"k","version":"1.0.0","license":"MIT",
    "kinds":{"a":{"base":"rect","facts":{
      "ok":{"values":["x","y"],"default":"x"},
      "on":{"type":"bool"},
      "fill":{"type":"text"},
      "participant":{"type":"elements"},
      "both":{"values":["x"],"type":"bool"},
      "neither":{},
      "odd":{"type":"number"},
      "bad":{"values":["x","x","9"],"default":"z"},
      "flag":{"type":"bool","default":"yes"},
      "who":{"type":"element","default":"a"},
      "extra":{"type":"text","colour":"red"}}}},
    "relationships":{"r":{"facts":"none"},"s":{"facts":{"bold":{"type":"bool"}}}},
    "plainRelationship":{"facts":{"9":{"type":"text"},"dashed":{"type":"bool"}}}})");
    std::vector<std::string> got;
    for (const auto& i : library::validate_manifest(*m)) {
        got.push_back((i.error ? "E " : "W ") + i.path.value_or("") + ": " + i.message);
    }
    EXPECT_EQ(got,
        (std::vector<std::string> {
            "E kinds.a.facts.on: \"on\" is a clause of every declaration and cannot be a fact",
            "E kinds.a.facts.fill: \"fill\" is a style key, a look written in a style rule, and "
            "cannot be "
            "a fact",
            "E kinds.a.facts.participant: \"participant\" is a style key, a look written in a "
            "style rule, "
            "and cannot be a fact",
            "E kinds.a.facts.both: A fact has either values or a type",
            "E kinds.a.facts.neither: A fact has either values or a type",
            "E kinds.a.facts.odd.type: A fact's type is bool, text, element or elements",
            "E kinds.a.facts.bad.values: Value \"x\" is listed twice",
            "E kinds.a.facts.bad.values: A fact's value is a word",
            "E kinds.a.facts.bad.default: Default \"z\" is not one of the fact's values",
            "E kinds.a.facts.flag.default: A bool fact's default is true or false",
            "E kinds.a.facts.who.default: An element fact has no default",
            "W kinds.a.facts.extra.colour: Unknown fact key \"colour\"",
            "E relationships.r.facts: facts is an object of fact names",
            "E relationships.s.facts.bold: \"bold\" is a style key, a look written in a style "
            "rule, and "
            "cannot be a fact",
            "E plainRelationship.facts.9: Fact name \"9\" is not an identifier",
            "E plainRelationship.facts.dashed: \"dashed\" is a style key, a look written in a "
            "style rule, "
            "and cannot be a fact",
        }));
}

// A shape that draws a kind declares facts as a kind does (element_fact_specs reads them), so the
// same faults are reported for it.
TEST(Facts, AShapesFactsAreCheckedAsAKindsAre)
{
    auto m = Json::parse(R"({"name":"k","version":"1.0.0","license":"MIT",
    "shapes":{
      "clock":{"base":"ellipse","kind":"event","facts":{
        "zone":{"values":["utc","local"],"default":"utc"},
        "fill":{"type":"text"},
        "odd":{"type":"number"},
        "notes":{"type":"text"},
        "steps":{"type":"text"}}},
      "plain":{"base":"rect","facts":{"flag":{"type":"bool"}}},
      "listed":{"base":"rect","kind":"event","facts":"none"},
      "bare":{"base":"rect","kind":"event"},
      "builtin":{"base":"rect","kind":"component","facts":{"notes":{"type":"text"}}},
      "node":{"base":"rect","kind":"event","facts":{"steps":{"type":"text"}}},
      "empty":{"base":"rect","facts":{}},
      "array":[{"facts":{"fill":{"type":"text"}}}]},
    "kinds":{
      "node":{"base":"rect","compartments":["steps"]},
      "event":{"base":"ellipse","kind":"node","compartments":["notes"]}}})");
    std::vector<std::string> got;
    for (const auto& i : library::validate_manifest(*m)) {
        got.push_back((i.error ? "E " : "W ") + i.path.value_or("") + ": " + i.message);
    }
    EXPECT_EQ(got,
        (std::vector<std::string> {
            "E shapes.clock.facts.fill: \"fill\" is a style key, a look written in a style "
            "rule, and cannot be a fact",
            "E shapes.clock.facts.odd.type: A fact's type is bool, text, element or elements",
            "E shapes.clock.facts.notes: \"notes\" is a compartment of the kind it draws, so it "
            "cannot name a fact too",
            "E shapes.clock.facts.steps: \"steps\" is a compartment of the kind it draws, so it "
            "cannot name a fact too",
            "W shapes.plain.facts: A shape with facts needs a kind: without one no element is "
            "declared with the shape",
            "E shapes.listed.facts: facts is an object of fact names",
            // `k:node` is the kind, so nothing reads this shape's facts, nor sets its `steps`
            // against the kind's compartment.
            "W shapes.node.facts: A kind has this shape's name, and the name means the kind, "
            "so the shape's facts are not read: declare them on the kind",
            "W shapes.array: Shape has neither svg nor base; it draws as a box",
        }));
}

// A reference names a kind before a shape, and a shape is a kind only when it says which kind it
// draws. So the facts of a shape that is no kind reach no element, as `lib build` warns.
TEST(Facts, OnlyAShapeThatIsAKindGivesItsFacts)
{
    auto bundle = library::parse_bundle(
        R"({"format":"diadraw-library","formatVersion":1,"name":"team","version":"1.0.0",
  "license":"MIT",
  "shapes":{
    "gateway":{"base":"ellipse","facts":{"mode":{"values":["and","or"]}}},
    "door":{"base":"rect","kind":"gateway","facts":{"locked":{"type":"bool"}}},
    "task":{"base":"rect","kind":"gateway","facts":{"loop":{"type":"bool"}}},
    "loose":{"base":"rect","facts":{"flag":{"type":"bool"}}}},
  "kinds":{
    "gateway":{"base":"ellipse","shape":"gateway","facts":{"way":{"values":["in","out"]}}},
    "task":{"base":"rounded"}}})");
    ASSERT_TRUE(bundle);
    const library::LibrarySet set(
        { { { "team", "^1", "team" }, std::make_shared<const Json>(std::move(*bundle)) } });
    auto names = [&](std::string_view kind) {
        std::vector<std::string> out;
        for (const auto& f : set.kind_facts(kind)) {
            out.push_back(f.name);
        }
        return out;
    };
    // The kind's own, without those of the shape of its name.
    EXPECT_EQ(names("team:gateway"), (std::vector<std::string> { "way" }));
    // A shape that is a kind: its own, then those of the kind it draws.
    EXPECT_EQ(names("team:door"), (std::vector<std::string> { "locked", "way" }));
    // `team:task` is the kind, whatever the shape of that name says it draws.
    EXPECT_TRUE(names("team:task").empty());
    EXPECT_TRUE(names("team:loose").empty());

    const ParseOptions options { set.lookup(), set.kind_bases(), { }, { }, { }, { } };
    const ParseResult r = parse("import \"team@^1\"\nmodel {\n  g = team:gateway \"G\" way in\n"
                                "  d = team:door \"D\" locked true way out\n}\n",
        options);
    EXPECT_TRUE(r.diagnostics.empty());
    const ParseResult shapes
        = parse("import \"team@^1\"\nmodel {\n  g = team:gateway \"G\" mode and\n}\n", options);
    ASSERT_EQ(shapes.diagnostics.size(), 1u);
    EXPECT_EQ(
        shapes.diagnostics[0].message, "Kind team:gateway has no fact \"mode\"; its facts are way");
}

// A built library whose shape has a faulty fact is refused, as one whose kind has, and
// bundle_fault names the fault for `lib add` to print.
TEST(Facts, ABundleWithAFaultyShapeFactIsRefusedAndSaysWhy)
{
    const std::string head
        = R"({"format":"diadraw-library","formatVersion":1,"name":"team","version":"1.0.0",)"
          R"("license":"MIT",)";
    const std::string faulty = head
        + R"("shapes":{"store":{"base":"rect","kind":"database","facts":{)"
          R"("engine":{"values":["pg","my"],"default":"never"}}}}})";
    EXPECT_FALSE(library::parse_bundle(faulty));
    EXPECT_EQ(library::bundle_fault(faulty),
        std::optional<std::string>("shapes.store.facts.engine.default: Default \"never\" is not "
                                   "one of the fact's values"));
    // A warning refuses nothing: facts on a shape that is no kind.
    const std::string warned
        = head + R"("shapes":{"store":{"base":"rect","facts":{"engine":{"type":"text"}}}}})";
    EXPECT_TRUE(library::parse_bundle(warned));
    EXPECT_EQ(library::bundle_fault(warned), std::nullopt);
    // Text that is no bundle has no fault to name.
    EXPECT_EQ(library::bundle_fault(R"({"name":"team"})"), std::nullopt);
    EXPECT_EQ(library::bundle_fault("not json"), std::nullopt);
}

// The kinds a shape draws may go round: the walk up them ends, and the shape's fact is checked
// against the compartments on the way.
TEST(Facts, AShapesFactsAreCheckedWhenItsKindsGoRound)
{
    auto m = Json::parse(R"({"name":"k","version":"1.0.0","license":"MIT",
    "shapes":{"s":{"base":"rect","kind":"a","facts":{"far":{"type":"text"},"own":{"type":"text"}}}},
    "kinds":{"a":{"base":"rect","kind":"b","compartments":["near"]},
             "b":{"base":"rect","kind":"a","compartments":["far"]}}})");
    std::vector<std::string> got;
    for (const auto& i : library::validate_manifest(*m)) {
        if (i.path.value_or("").starts_with("shapes.")) {
            got.push_back((i.error ? "E " : "W ") + *i.path + ": " + i.message);
        }
    }
    EXPECT_EQ(got,
        (std::vector<std::string> { "E shapes.s.facts.far: \"far\" is a compartment of the kind "
                                    "it draws, so it cannot name a fact too" }));
}

// A set of icons has many shapes that draw one kind. The compartments above that kind are worked
// out once for it, so the facts of its shapes cost the same at the bottom of a long line of kinds
// as at the top. Each kind has eight compartments, so that gathering them for every shape (1.3
// million names for the 2,000 shapes) would outweigh the rest of the check and fail the test, as
// it does with the cache taken out.
TEST(Cost, AShapesFactsCostTheSameUnderALongLineOfKinds)
{
    auto manifest = [](const std::string& drawn) {
        std::string s = R"({"name":"k","version":"1.0.0","license":"MIT","shapes":{)";
        for (int i = 0; i < 2000; ++i) {
            s += "\"s" + std::to_string(i) + R"(":{"base":"rect","kind":")" + drawn
                + R"(","facts":{"mode":{"type":"bool"}}},)";
        }
        s.back() = '}';
        s += R"(,"kinds":{)";
        for (int i = 0; i < 80; ++i) {
            s += "\"k" + std::to_string(i) + R"(":{"base":"rect","compartments":[)";
            for (int c = 0; c < 8; ++c) {
                s += (c ? ",\"c" : "\"c") + std::to_string(i) + "_" + std::to_string(c) + "\"";
            }
            s += "]";
            s += i + 1 < 80 ? ",\"kind\":\"k" + std::to_string(i + 1) + "\"}," : "}";
        }
        return *Json::parse(s + "}}");
    };
    const Json top = manifest("k79"), bottom = manifest("k0");
    EXPECT_TRUE(library::validate_manifest(bottom).empty());
    const double above = test::fastest_seconds([&] { (void)library::validate_manifest(top); });
    const double below = test::fastest_seconds([&] { (void)library::validate_manifest(bottom); });
    EXPECT_LT(below, 2 * above + 0.01)
        << above << " s with no kind above the shapes' kind, " << below << " s with 79";
}

TEST(Facts, AKindHasItsFactsAndThoseItIsBuiltOn)
{
    const auto set = flowy_set();
    const auto facts = set.kind_facts("flowy:timer_event");
    std::vector<std::string> names;
    for (const auto& f : facts) {
        names.push_back(f.name);
    }
    EXPECT_EQ(names, (std::vector<std::string> { "trigger", "interrupting" }));
    EXPECT_EQ(fact_value({ }, facts, "interrupting"), std::optional<std::string>("true"));
    EXPECT_EQ(
        fact_value({ { "interrupting", { "false" }, FactValueKind::Word } }, facts, "interrupting"),
        std::optional<std::string>("false"));
    EXPECT_EQ(fact_value({ }, facts, "nothing"), std::nullopt);
    EXPECT_TRUE(set.kind_facts("flowy:plain").empty());
}

TEST(Facts, HostsCheckTheFactsOfLibrariesOnDisk)
{
    // Lowering does not know a library on disk: the facts stay as written, unchecked...
    ParseResult r = parse("import \"flowy@^1\"\nmodel {\n  e = flowy:event trigger signal\n}\n");
    EXPECT_TRUE(r.diagnostics.empty());
    // ...and the host reports them with the libraries it resolved.
    auto problems = library::LibraryCheck(r.model, flowy_set()).fact_problems();
    ASSERT_EQ(problems.size(), 1u);
    EXPECT_EQ(problems[0].message, "\"trigger\" is none, message or timer, not signal");
    EXPECT_EQ(fact_clause_span(r, problems[0].owner, problems[0].relationship, problems[0].fact,
                  problems[0].value),
        r.source_map.elements.find("e")->second.clauses[0].span);
    // An item of no library is lowering's to report, so the host leaves it out.
    ParseResult plain = parse("model {\n  e = container trigger signal\n}\n");
    EXPECT_TRUE(library::LibraryCheck(plain.model, flowy_set()).fact_problems().empty());
}

TEST(Facts, CompletionsOfferTheKindsFactsAndTheirValues)
{
    lsp::LibraryContext context { flowy_set(), { } };
    // The text up to the cursor, with the model closed after it.
    auto labels = [&](const std::string& before) {
        std::vector<std::string> out;
        const std::string text = before + "\n}\n";
        auto r = parse(text);
        for (const auto& c : lsp::completions(text, before.size(), r, &context)) {
            out.push_back(c.label);
        }
        return out;
    };
    const std::string head
        = "import \"flowy@^1\"\nmodel {\n  a = person\n  e = flowy:timer_event \"E\" ";
    auto names = labels(head);
    EXPECT_NE(std::find(names.begin(), names.end(), "trigger"), names.end());
    EXPECT_NE(std::find(names.begin(), names.end(), "interrupting"), names.end());
    EXPECT_NE(std::find(names.begin(), names.end(), "classifier"), names.end());
    EXPECT_EQ(labels(head + "trigger "), (std::vector<std::string> { "none", "message", "timer" }));
    EXPECT_EQ(labels(head + "interrupting "), (std::vector<std::string> { "true", "false" }));
    EXPECT_EQ(labels(head + "interrupting f"),
        (std::vector<std::string> { "false" })); // what is typed narrows them
    // On a line under the head.
    EXPECT_EQ(
        labels(head + "\n    trigger "), (std::vector<std::string> { "none", "message", "timer" }));
    // Not on a line that is not indented under it: that line starts a statement of its own.
    auto own = labels(head + "\n  trigger ");
    EXPECT_EQ(std::find(own.begin(), own.end(), "timer"), own.end());
    // A word starting a line indented under the head: the head's clauses and facts, which go on
    // with it, and no element, which would start a statement.
    auto clause = labels(head + "\n    ");
    EXPECT_NE(std::find(clause.begin(), clause.end(), "trigger"), clause.end());
    EXPECT_NE(std::find(clause.begin(), clause.end(), "description"), clause.end());
    EXPECT_EQ(std::find(clause.begin(), clause.end(), "a"), clause.end());
    // A word starting a line at the head's indentation: no fact or clause, as that line is a
    // statement of its own.
    auto statement = labels(head + "\n  ");
    EXPECT_EQ(std::find(statement.begin(), statement.end(), "trigger"), statement.end());
    EXPECT_EQ(std::find(statement.begin(), statement.end(), "description"), statement.end());
    EXPECT_NE(std::find(statement.begin(), statement.end(), "a"), statement.end());
    // A declaration after a `{` on its line ends with that line: a line indented under it starts a
    // statement.
    auto after_brace = labels("import \"flowy@^1\"\nmodel { e = flowy:timer_event \"E\"\n    ");
    EXPECT_EQ(std::find(after_brace.begin(), after_brace.end(), "trigger"), after_brace.end());
    EXPECT_NE(std::find(after_brace.begin(), after_brace.end(), "e"), after_brace.end());
    // A comment before a declaration on its line is no token: the line under it goes on with it.
    auto after_comment
        = labels("import \"flowy@^1\"\nmodel {\n  /* c */ e = flowy:timer_event \"E\"\n    ");
    EXPECT_NE(
        std::find(after_comment.begin(), after_comment.end(), "trigger"), after_comment.end());
    auto after_lines = labels(
        "import \"flowy@^1\"\nmodel {\n  a = person /* c\n */ e = flowy:timer_event \"E\"\n    ");
    EXPECT_NE(std::find(after_lines.begin(), after_lines.end(), "trigger"), after_lines.end());
    // Under a relationship, its clauses.
    auto end = labels("import \"flowy@^1\"\nmodel {\n  e = flowy:event\n  e -> e\n    ");
    EXPECT_NE(std::find(end.begin(), end.end(), "source"), end.end());
    EXPECT_NE(std::find(end.begin(), end.end(), "condition"), end.end());
    EXPECT_EQ(std::find(end.begin(), end.end(), "description"), end.end());
    // An element fact offers elements; a plain line its library's line facts.
    auto who = labels("import \"flowy@^1\"\nmodel {\n  a = person\n  c = flowy:choreo initiator ");
    EXPECT_NE(std::find(who.begin(), who.end(), "a"), who.end());
    auto line = labels("import \"flowy@^1\"\nmodel {\n  e = flowy:event\n  e -> e ");
    EXPECT_NE(std::find(line.begin(), line.end(), "condition"), line.end());
}

// Facts are checked once per kind, and an inspector edit checks only the edited item: four times
// the items should take about four times as long to parse and check, and the edit's check should
// not grow with the document.
TEST(Cost, FactsAreCheckedInLinearTime)
{
    auto document = [](int n) {
        std::string out = "import \"flowy@^1\"\nmodel {\n";
        for (int i = 0; i < n; ++i) {
            const std::string id = "e" + std::to_string(i);
            out += "  " + id
                + " = flowy:event \"E\" trigger timer interrupting false prop \"x\" \"y\"\n";
            out += "  c" + id + " = flowy:choreo party " + id + " initiator " + id + "\n";
            if (i > 0) {
                out += "  e" + std::to_string(i - 1) + " -> " + id
                    + " condition \"c\" prop \"x\" \"y\"\n";
            }
        }
        return out + "}\n";
    };
    const auto set = flowy_set();
    auto parse_and_check = [&](const std::string& source) {
        return test::fastest_seconds([&] {
            ParseResult r = parse_flowy(source);
            EXPECT_TRUE(library::LibraryCheck(r.model, set).fact_problems().empty());
        });
    };
    const std::string small_doc = document(300), large_doc = document(1200);
    const double small = parse_and_check(small_doc);
    const double large = parse_and_check(large_doc);
    EXPECT_LT(large, 7 * small + 0.005) << small << " s for 300 items, " << large << " s for 1200";
    auto edit = [&](const std::string& source) {
        const Model model = parse_flowy(source).model;
        const Element& e = *model.elements.find("e0");
        return test::fastest_seconds([&] {
            for (int i = 0; i < 20; ++i) {
                EXPECT_TRUE(library::LibraryCheck(model, set).edited_fact_problems(e).empty());
            }
        });
    };
    // A document with an unknown fact on a line of its own under every item, a statement or not.
    auto broken = [](int n) {
        std::string out = "model {\n";
        for (int i = 0; i < n; ++i) {
            out += "  a" + std::to_string(i) + " = person \"A\"\n    zzz bar\n";
        }
        return out + "}\n";
    };
    const std::string broken_small = broken(1000), broken_large = broken(4000);
    auto parse_broken = [](const std::string& source) {
        return test::fastest_seconds([&] { EXPECT_FALSE(parse(source).diagnostics.empty()); });
    };
    const double bad_small = parse_broken(broken_small);
    const double bad_large = parse_broken(broken_large);
    EXPECT_LT(bad_large, 7 * bad_small + 0.005)
        << bad_small << " s for 1000 items, " << bad_large << " s for 4000";
    const double edit_small = edit(small_doc);
    const double edit_large = edit(large_doc);
    EXPECT_LT(edit_large, 2 * edit_small + 0.002)
        << edit_small << " s in 300 items, " << edit_large << " s in 1200";
}

} // namespace facts_test
