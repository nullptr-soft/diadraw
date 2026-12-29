// The facts of an element's kind as the web app's inspector reaches them through the WebAssembly
// session: the pickers for a fact that names an element (LibraryCheck::element_fact_choices), the
// facts an edit marks as naming elements (LibraryCheck::mark_element_facts), and the Facts field's
// hint and diagnostics for a library on disk.

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "diadraw/library/library.hpp"
#include "helpers.hpp"
#include "host/diagram.hpp"

#if !defined(_WIN32)
#include <unistd.h>
#endif

namespace element_facts_test {

using namespace dd;
using namespace dd::host;

namespace {

    using Lines = std::vector<std::string>;

    constexpr const char* kDeployment = R"(import "c4"

model {
  user = person "Customer"
  bank = system "Bank" {
    api = container "API"
    db = database "Accounts"
    web = c4:browserapp "Web app"
  }
  live = c4:environment "Live" {
    n = c4:node "Server" {
      i = c4:instance of bank.api
      j = c4:instance
    }
  }
}

view main {
  include *
}
)";

    /// The pickers `id`'s facts get in `source`.
    std::vector<library::ElementFactChoices> pickers(const std::string& source, const char* id)
    {
        const Analysis analysis = analyze(source, "test.draw");
        const Element* e = analysis.parse.model.elements.find(id);
        if (!e) {
            ADD_FAILURE() << "no element " << id;
            return { };
        }
        return library::LibraryCheck(analysis.parse.model, analysis.libraries.set)
            .element_fact_choices(*e);
    }

    /// What a picker offers, by id, with unsaid first as the web app's pop-up lists it.
    Lines values(const library::ElementFactChoices& picker)
    {
        Lines out { "" };
        for (const auto& option : picker.elements) {
            out.push_back(option.id);
        }
        return out;
    }

} // namespace

TEST(ElementFacts, AnInstanceOffersWhatC4DeploysByNameAndId)
{
    const auto found = pickers(kDeployment, "live.n.j");
    ASSERT_EQ(found.size(), 1u);
    const auto& of = found.front();
    EXPECT_EQ(of.fact, "of");
    EXPECT_FALSE(of.description.empty());
    // The system, its containers, its database and a kind built on container, and not the person,
    // the environment, the node or the instances.
    EXPECT_EQ(values(of), (Lines { "", "bank", "bank.api", "bank.db", "bank.web" }));
    EXPECT_EQ(of.elements[1].label, "API (bank.api)");
}

TEST(ElementFacts, AKindWithoutElementFactsHasNoPicker)
{
    EXPECT_TRUE(pickers(kDeployment, "bank.api").empty());
    EXPECT_TRUE(pickers(kDeployment, "live.n").empty()); // `instances` is a text
}

TEST(ElementFacts, WhatIsWrittenShowsEvenWhenNotOffered)
{
    // An instance of a person is warned about; its pop-up shows it rather than none.
    const auto found
        = pickers("import \"c4\"\n\nmodel {\n  user = person\n  api = container \"API\"\n"
                  "  i = c4:instance of user\n}\n\nview main {\n  include *\n}\n",
            "i");
    ASSERT_EQ(found.size(), 1u);
    // An element without a name of its own shows by its id.
    EXPECT_EQ(values(found[0]), (Lines { "", "api", "user" }));
    EXPECT_EQ(found[0].elements.back().label, "user");
    EXPECT_FALSE(found[0].elements.back().offered);
}

TEST(ElementFacts, AnotherLibrarysElementFactOffersEveryOtherElement)
{
    const auto found
        = pickers("import \"bpmn\" as b\n\nmodel {\n  buyer = b:pool \"Buyer\"\n  seller = b:pool\n"
                  "  order = b:choreographytask \"Order\" party buyer party seller\n}\n\n"
                  "view main {\n  include *\n}\n",
            "order");
    // `initiator` names one element; `party` names several and gets no picker.
    ASSERT_EQ(found.size(), 1u);
    EXPECT_EQ(found[0].fact, "initiator");
    EXPECT_EQ(values(found[0]), (Lines { "", "buyer", "seller" }));
    EXPECT_EQ(found[0].elements[0].label, "Buyer (buyer)");
    EXPECT_EQ(found[0].elements[1].label, "seller");
}

TEST(ElementFacts, AnEditMarksOnlyFactsWhoseValuesAreElements)
{
    // `party` names several elements, `initiator` here none.
    const Analysis analysis = analyze(
        "import \"bpmn\" as b\n\nmodel {\n  c = b:pool {\n"
        "    buyer = b:pool \"Buyer\"\n    seller = b:pool\n"
        "    order = b:choreographytask \"Order\"\n  }\n}\n\nview main {\n  include *\n}\n",
        "test.draw");
    const Element* existing = analysis.parse.model.elements.find("c.order");
    ASSERT_TRUE(existing);
    Element updated = *existing;
    updated.facts = { { "party", { "c.buyer" }, FactValueKind::Word },
        { "initiator", { "nope" }, FactValueKind::Word } };
    library::LibraryCheck(analysis.parse.model, analysis.libraries.set)
        .mark_element_facts(*existing, updated);
    const Fact* party = find_fact(updated.facts, "party");
    ASSERT_TRUE(party);
    EXPECT_EQ(party->values, (Lines { "c.buyer" }));
    EXPECT_EQ(party->value_kind, FactValueKind::Element);
    const Fact* initiator = find_fact(updated.facts, "initiator");
    ASSERT_TRUE(initiator);
    EXPECT_EQ(initiator->value_kind, FactValueKind::Word);
    // Facts as they were are left alone.
    const Analysis written = analyze("import \"bpmn\" as b\n\nmodel {\n  buyer = b:pool\n"
                                     "  order = b:choreographytask \"Order\" initiator nope\n}\n",
        "test.draw");
    const Element* order = written.parse.model.elements.find("order");
    ASSERT_TRUE(order);
    ASSERT_FALSE(order->facts.empty());
    Element same = *order;
    library::LibraryCheck(written.parse.model, written.libraries.set)
        .mark_element_facts(*order, same);
    EXPECT_EQ(same.facts, order->facts);
}

#if !defined(_WIN32)
TEST(ElementFacts, AHintAndDiagnosticsFromALibraryOnDisk)
{
    const std::filesystem::path cache = std::filesystem::temp_directory_path()
        / ("diadraw-element-facts-test-cache-" + std::to_string(::getpid()));
    std::filesystem::create_directories(cache / "flowy");
    std::ofstream(cache / "flowy" / "1.0.0.json")
        << R"({"format":"diadraw-library","formatVersion":1,"name":"flowy","version":"1.0.0","license":"MIT",)"
        << R"("kinds":{"event":{"base":"ellipse","facts":{"trigger":{"values":["none","message","timer"]},)"
        << R"("interrupting":{"type":"bool"},"note":{"type":"text"},"by":{"type":"element"}}},)"
        << R"("step":{"base":"rect","facts":{"stage":{"values":["start","end"]}}}},)"
        << R"("plainRelationship":{"facts":{"condition":{"type":"text"}}}})";
    const dd::test::RemoveDirectory remove(cache);
    dd::test::ScopedEnv env("DIADRAW_CACHE", cache.string());
    const std::string file = (cache / "x.draw").string();
    const Analysis analysis
        = analyze("import \"flowy@^1\"\nmodel {\n  e = flowy:event trigger timer\n  u = person\n"
                  "  e -> u\n}\n",
            file);
    ASSERT_EQ(analysis.errors, 0);
    const Model& model = analysis.parse.model;
    const auto& set = analysis.libraries.set;
    const Element* e = model.elements.find("e");
    const Relationship* line = model.relationships.find("e->u");
    ASSERT_TRUE(e && line);
    EXPECT_EQ(library::facts_hint(library::element_fact_specs(
                  model.kinds, e->written_kind(), set.lookup(), set.kind_bases())),
        "trigger: none, message or timer; interrupting: true or false; note: a text in quotes; by: "
        "an element");
    EXPECT_EQ(library::facts_hint(
                  library::relationship_fact_specs(model, *line, set.lookup(), set.kind_bases())),
        "condition: a text in quotes");

    // A declared fact on a line of its own is one, whatever its value; an undeclared one whose
    // value is a kind is a declaration missing its `=`.
    const Analysis declared
        = analyze("import \"flowy@^1\"\nmodel {\n  s = flowy:step \"S\"\n    stage end\n"
                  "  t = flowy:event \"T\"\n    other person\n}\n",
            (cache / "y.draw").string());
    Lines diagnostics;
    for (const auto& d : declared.parse.diagnostics) {
        diagnostics.push_back(d.message);
    }
    EXPECT_EQ(diagnostics,
        (Lines { "A declaration starts with its name, at the indentation of the declaration above: "
                 "other = person \"…\"" }));
    EXPECT_EQ(declared.parse.diagnostics.at(0).severity, dsl::Severity::Error);
    // A fact of one value written twice: a warning, and the last value its kind takes counts.
    const Analysis twice
        = analyze("import \"flowy@^1\"\nmodel {\n  e = flowy:event trigger timer trigger message "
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

TEST(ElementFacts, ATextFactOfALibraryOnDiskIsReadAsAFact)
{
    // `note "n"` reads as a compartment's line to the parser: the host parses with the library on
    // disk, so lowering knows it is a fact of the kind, of an element and of a plain line alike.
    const std::filesystem::path cache = std::filesystem::temp_directory_path()
        / ("diadraw-text-facts-cache-" + std::to_string(::getpid()));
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
            = analyze("import \"flowy@^1\"\nmodel {\n  u = person\n" + body + "}\n", file);
        Lines out;
        for (const auto& d : a.parse.diagnostics) {
            out.push_back(d.message);
        }
        return out;
    };

    const Analysis analysis = analyze(
        "import \"flowy@^1\"\nmodel {\n  e = flowy:event \"E\" note \"n\"\n"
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
        = analyze("import \"flowy@^1\"\nmodel {\n  e = flowy:event \"E\" note \"n\" detail \"d\"\n"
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
        "import \"flowy@^1\"\nmodel {\n  t = flowy:tev \"T\" note \"n\" detail \"d\"\n}\n", file);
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
}
#endif

} // namespace element_facts_test
