// The inspector's Facts field: an item's facts as `name value` lines, read back into the item, a
// hint of what the kind declares, and the problems an edit would have.

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

#include "helpers.hpp"
#include "host/diagram.hpp"
#include "host/document.hpp"

#if !defined(_WIN32)
#include <unistd.h>
#endif

namespace facts_fields_test {

using namespace dd;
using namespace dd::host;

namespace {

    using Lines = std::vector<std::string>;

    Lines messages(const std::vector<editor::FieldProblem>& problems)
    {
        Lines out;
        for (const auto& p : problems) {
            out.push_back(p.field + ": " + p.message);
        }
        return out;
    }

} // namespace

TEST(FactsFields, OneClauseALineAndBack)
{
    Element e;
    e.id = "shop.deal";
    e.kind = "x.choreo";
    e.facts = { Fact { "participant", { "shop.buyer", "shop.seller" }, FactValueKind::Element },
        Fact { "note", { "say \"hi\"" }, FactValueKind::Text }, Fact { "loop", { "standard" } } };
    ElementFields f = fields_of(e);
    EXPECT_EQ(f.facts,
        "participant shop.buyer\nparticipant shop.seller\nnote \"say \\\"hi\\\"\"\nloop standard");
    // As shown, nothing changes.
    EXPECT_EQ(apply_fields(e, f).facts, e.facts);
    // An element fact keeps being one; a quoted value is a text; a new word a word; lines of one
    // name add values; a line without a value is left out.
    f.facts = "participant shop.buyer\n  loop  none \nnote \"bye\"\nwhen \"now\"\ncount "
              "3\nparticipant shop.x\nempty";
    EXPECT_EQ(apply_fields(e, f).facts,
        (Facts { Fact { "participant", { "shop.buyer", "shop.x" }, FactValueKind::Element },
            Fact { "loop", { "none" } }, Fact { "note", { "bye" }, FactValueKind::Text },
            Fact { "when", { "now" }, FactValueKind::Text }, Fact { "count", { "3" } } }));
    f.facts = "";
    EXPECT_TRUE(apply_fields(e, f).facts.empty());

    Relationship r;
    r.id = "a->b";
    r.facts = { Fact { "condition", { "paid" }, FactValueKind::Text } };
    RelationshipFields rf = fields_of(r);
    EXPECT_EQ(rf.facts, "condition \"paid\"");
    rf.facts = "condition \"paid\"\ndefault true";
    EXPECT_EQ(apply_fields(r, rf).facts,
        (Facts { Fact { "condition", { "paid" }, FactValueKind::Text },
            Fact { "default", { "true" } } }));
}

TEST(FactsFields, AnEditWritesOnlyTheFactsClauses)
{
    Document doc("model {\n  a = person \"A\" tag \"x\"\n}\n", "test.draw");
    doc.refresh();
    ASSERT_TRUE(doc.fields("a"));
    ElementFields f = *doc.fields("a");
    EXPECT_EQ(f.facts, "");
    EXPECT_EQ(f.facts_hint, ""); // a built-in kind declares none
    f.facts = "level high";
    // The kind declares no facts: the field says so before the edit...
    EXPECT_EQ(messages(doc.problems(f)),
        (Lines { "facts: Kind person has no fact \"level\": it declares none" }));
    f.facts = "level";
    EXPECT_EQ(messages(doc.problems(f)), (Lines { "facts: Give \"level\" a value: level value" }));
    // A look is no fact: it goes in a style rule.
    f.facts = "fill \"red\"";
    EXPECT_EQ(messages(doc.problems(f)),
        (Lines { "facts: An element's look goes in a style rule that names it: write style a { "
                 "fill \"red\" }" }));
    // A look is reported whatever library the kind is from, known or not.
    Document unknown("use \"nope@^1\"\nmodel {\n  n = nope:task\n}\n", "test.draw");
    unknown.refresh();
    ASSERT_TRUE(unknown.fields("n"));
    ElementFields nf = *unknown.fields("n");
    nf.facts = "fill \"red\"";
    EXPECT_EQ(messages(unknown.problems(nf)),
        (Lines { "facts: An element's look goes in a style rule that names it: write style n { "
                 "fill \"red\" }" }));
    // ...and the edit writes it all the same: a new clause at the end of the declaration.
    f.facts = "level high";
    ASSERT_TRUE(doc.update(f));
    EXPECT_EQ(doc.text(), "model {\n  a = person \"A\" tag \"x\" level high\n}\n");
}

#if !defined(_WIN32)
TEST(FactsFields, AHintAndProblemsFromALibraryOnDisk)
{
    const std::filesystem::path cache = std::filesystem::temp_directory_path()
        / ("diadraw-facts-fields-test-cache-" + std::to_string(::getpid()));
    std::filesystem::create_directories(cache / "flowy");
    std::ofstream(cache / "flowy" / "1.0.0.json")
        << R"({"format":"diadraw-library","formatVersion":1,"name":"flowy","version":"1.0.0","license":"MIT",)"
        << R"("kinds":{"event":{"base":"ellipse","facts":{"trigger":{"values":["none","message","timer"]},)"
        << R"("interrupting":{"type":"bool"},"note":{"type":"text"},"by":{"type":"element"}}},)"
        << R"("step":{"base":"rect","facts":{"stage":{"values":["start","end"]}}}},)"
        << R"("plainRelationship":{"facts":{"condition":{"type":"text"}}}})";
    const dd::test::RemoveDirectory remove(cache);
    dd::test::ScopedEnv env("DIADRAW_CACHE", cache.string());
    Document doc(
        "use \"flowy@^1\"\nmodel {\n  e = flowy:event trigger timer\n  u = person\n  e -> u\n}\n",
        (cache / "x.draw").string());
    doc.refresh();
    ASSERT_TRUE(doc.fields("e"));
    ASSERT_TRUE(doc.relationship_fields("e->u"));
    ElementFields f = *doc.fields("e");
    RelationshipFields line = *doc.relationship_fields("e->u");
    auto problems = [&](std::string facts) {
        f.facts = std::move(facts);
        return messages(doc.problems(f));
    };
    Lines unknown = problems("trigger timer\ntrigerr none");
    Lines value = problems("trigger signal");
    Lines text = problems("note plain");
    Lines element = problems("by nobody");
    Lines good = problems("trigger message\nnote \"n\"\nby u\ninterrupting false");
    line.facts = "condition paid";
    Lines line_problems = messages(doc.problems(line));

    EXPECT_EQ(f.facts_hint,
        "trigger: none, message or timer; interrupting: true or false; note: a text in quotes; by: "
        "an element");
    EXPECT_EQ(line.facts_hint, "condition: a text in quotes");
    EXPECT_EQ(unknown,
        (Lines {
            "facts: Kind flowy:event has no fact \"trigerr\"; did you mean trigger?; its facts are "
            "trigger, interrupting, note or by" }));
    EXPECT_EQ(value, (Lines { "facts: \"trigger\" is none, message or timer, not signal" }));
    EXPECT_EQ(text, (Lines { "facts: \"note\" is a text in quotes: note \"plain\"" }));
    EXPECT_EQ(element, (Lines { "facts: No element \"nobody\" for \"by\"" }));
    EXPECT_EQ(good, Lines { });
    EXPECT_EQ(
        line_problems, (Lines { "facts: \"condition\" is a text in quotes: condition \"paid\"" }));

    // A declared fact on a line of its own is one, whatever its value; an undeclared one whose
    // value is a kind is a declaration missing its `=`.
    const Analysis analysis
        = analyze("use \"flowy@^1\"\nmodel {\n  s = flowy:step \"S\"\n    stage end\n"
                  "  t = flowy:event \"T\"\n    other person\n}\n",
            (cache / "y.draw").string());
    Lines diagnostics;
    for (const auto& d : analysis.parse.diagnostics) {
        diagnostics.push_back(d.message);
    }
    EXPECT_EQ(diagnostics, (Lines { "A declaration starts with its name: other = person \"…\"" }));
    EXPECT_EQ(analysis.parse.diagnostics.at(0).severity, dsl::Severity::Error);
    // A fact of one value written twice: a warning, and the last value its kind takes counts.
    const Analysis twice
        = analyze("use \"flowy@^1\"\nmodel {\n  e = flowy:event trigger timer trigger message "
                  "trigger timr\n}\n",
            (cache / "z.draw").string());
    Lines repeated;
    for (const auto& d : twice.parse.diagnostics) {
        repeated.push_back(d.message);
    }
    EXPECT_EQ(repeated,
        (Lines { "\"trigger\" is written more than once: the last one it takes counts",
            "\"trigger\" is none, message or timer, not timr; did you mean timer?",
            "\"trigger\" is written more than once: the last one it takes counts" }));
    EXPECT_EQ(twice.parse.model.elements.find("e")->facts.front().values, Lines { "message" });
}

TEST(FactsFields, ATextFactOfALibraryOnDiskIsReadAsAFact)
{
    // `note "n"` reads as a compartment's line to the parser: the host parses with the library on
    // disk, so lowering knows it is a fact of the kind, of an element and of a plain line alike.
    const std::filesystem::path cache = std::filesystem::temp_directory_path()
        / ("diadraw-text-facts-test-cache-" + std::to_string(::getpid()));
    std::filesystem::create_directories(cache / "flowy");
    std::ofstream(cache / "flowy" / "1.0.0.json")
        << R"({"format":"diadraw-library","formatVersion":1,"name":"flowy","version":"1.0.0","license":"MIT",)"
        << R"("kinds":{"event":{"base":"ellipse","facts":{"trigger":{"values":["none","timer"]},)"
        << R"("note":{"type":"text"}},"compartments":["detail"]},"card":{"base":"rect","compartments":["detail"]},)"
        << R"("alarm":{"kind":"event","compartments":["when"]}},"shapes":{"tev":{"base":"ellipse","kind":"event"}},)"
        << R"("plainRelationship":{"facts":{"condition":{"type":"text"}}}})";
    const dd::test::RemoveDirectory remove(cache);
    dd::test::ScopedEnv env("DIADRAW_CACHE", cache.string());
    const std::string file = (cache / "x.draw").string();
    const auto diagnostics = [&](const std::string& body) {
        const Analysis a
            = analyze("use \"flowy@^1\"\nmodel {\n  u = person\n" + body + "}\n", file);
        Lines out;
        for (const auto& d : a.parse.diagnostics) {
            out.push_back(d.message);
        }
        return out;
    };

    const Analysis analysis = analyze(
        "use \"flowy@^1\"\nmodel {\n  e = flowy:event \"E\" note \"n\"\n"
        "  c = flowy:card \"C\" detail \"d\"\n  u = person\n  e -> u condition \"paid\"\n}\n",
        file);
    EXPECT_TRUE(analysis.parse.diagnostics.empty()) << analysis.parse.diagnostics[0].message;
    const Element& e = *analysis.parse.model.elements.find("e");
    EXPECT_EQ(e.facts, (Facts { { "note", { "n" }, FactValueKind::Text } }));
    EXPECT_TRUE(e.compartments.empty());
    // A compartment the library's kind declares stays a compartment's line.
    const Element& c = *analysis.parse.model.elements.find("c");
    EXPECT_TRUE(c.facts.empty());
    EXPECT_EQ(dd::test::compartment_lines_of(c, "detail"), Lines { "d" });
    EXPECT_EQ(analysis.parse.model.relationships.find("e->u")->facts,
        (Facts { { "condition", { "paid" }, FactValueKind::Text } }));

    // A kind with facts and compartments, its own and its base's: each clause is what the kind
    // makes it, and the lines are drawn.
    const Analysis both
        = analyze("use \"flowy@^1\"\nmodel {\n  e = flowy:event \"E\" note \"n\" detail \"d\"\n"
                  "  a = flowy:alarm \"A\" note \"m\" detail \"x\" when \"y\"\n}\n",
            file);
    EXPECT_TRUE(both.parse.diagnostics.empty()) << both.parse.diagnostics[0].message;
    for (const char* id : { "e", "a" }) {
        const Element& el = *both.parse.model.elements.find(id);
        ASSERT_EQ(el.facts.size(), 1U) << id;
        EXPECT_EQ(el.facts[0].name, "note");
        EXPECT_EQ(dd::test::compartment_lines_of(el, "detail").size(), 1U) << id;
    }
    EXPECT_EQ(dd::test::compartment_lines_of(*both.parse.model.elements.find("a"), "when"),
        Lines { "y" });
    // A shape that draws the kind has its compartments, for lowering and for the host's check.
    const Analysis shape = analyze(
        "use \"flowy@^1\"\nmodel {\n  t = flowy:tev \"T\" note \"n\" detail \"d\"\n}\n", file);
    EXPECT_TRUE(shape.parse.diagnostics.empty()) << shape.parse.diagnostics[0].message;
    EXPECT_TRUE(shape.library_warnings.empty()) << shape.library_warnings[0];
    EXPECT_EQ(dd::test::compartment_lines_of(*shape.parse.model.elements.find("t"), "detail"),
        Lines { "d" });
    EXPECT_EQ(shape.parse.model.elements.find("t")->facts.size(), 1U);
    // On a line, a compartment's word says it belongs on an element.
    EXPECT_EQ(diagnostics("  e = flowy:event\n  e -> u detail \"x\"\n"),
        (Lines {
            "A line has no compartments: \"detail\" adds a line to an element's compartment" }));

    // What is not a fact of the kind says what is, or what it is close to.
    EXPECT_EQ(diagnostics("  e = flowy:event owner \"x\"\n"),
        (Lines { "Kind flowy:event has no fact \"owner\"; its facts are trigger or note; its "
                 "compartments are "
                 "detail" }));
    EXPECT_EQ(diagnostics("  e = flowy:event \"E\" notr \"x\"\n"),
        (Lines { "Kind flowy:event has no fact \"notr\"; did you mean note?; its facts are trigger "
                 "or note; its "
                 "compartments are detail" }));
    EXPECT_EQ(diagnostics("  e = flowy:event \"E\" detial \"x\"\n"),
        (Lines { "Kind flowy:event has no fact \"detial\"; its facts are trigger or note; its "
                 "compartments are "
                 "detail" }));
    EXPECT_EQ(diagnostics("  e = flowy:event\n  e -> u conditon \"x\"\n"),
        (Lines { "A plain line from flowy:event has no fact \"conditon\"; did you mean condition?; "
                 "its facts are "
                 "condition; a plain line takes the facts of its source's library" }));

    // An edit in the inspector writes the text fact, which reads back as the fact it is.
    Document doc(
        "use \"flowy@^1\"\nmodel {\n  e = flowy:event \"E\"\n  u = person\n  e -> u\n}\n", file);
    doc.refresh();
    ElementFields f = *doc.fields("e");
    f.facts = "note \"n\"";
    ASSERT_TRUE(doc.update(f));
    RelationshipFields line = *doc.relationship_fields("e->u");
    line.facts = "condition \"paid\"";
    ASSERT_TRUE(doc.update(line));
    EXPECT_NE(doc.text().find("e = flowy:event \"E\" note \"n\""), std::string::npos) << doc.text();
    EXPECT_NE(doc.text().find("e -> u condition \"paid\""), std::string::npos) << doc.text();
    Document again(doc.text(), file);
    again.refresh();
    EXPECT_EQ(again.fields("e")->facts, "note \"n\"");
    EXPECT_EQ(again.relationship_fields("e->u")->facts, "condition \"paid\"");
    EXPECT_TRUE(again.fields("e")->compartments.empty());
}
#endif

} // namespace facts_fields_test
