// The pickers under the Facts field for a fact that names an element (a c4 instance's `of`):
// what each offers, and how a pick sets the fact's line in the field.

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "document_helpers.hpp"
#include "host/document.hpp"
#include "host/field_editors.hpp"

namespace fact_picker_test {

using namespace dd;
using namespace dd::host;
using dd::host::test::applied;

namespace {

    constexpr const char* kDeployment = R"(use "c4@^1"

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

    std::vector<std::string> values(const FactPicker& picker)
    {
        std::vector<std::string> out;
        for (const auto& c : picker.choices) {
            out.push_back(c.value);
        }
        return out;
    }

} // namespace

TEST(FactPicker, AnInstanceOffersWhatC4DeploysByNameAndId)
{
    Document doc(kDeployment, "test.draw");
    doc.refresh();
    auto fields = doc.fields("live.n.j");
    ASSERT_TRUE(fields);
    ASSERT_EQ(fields->fact_pickers.size(), 1u);
    const FactPicker& of = fields->fact_pickers.front();
    EXPECT_EQ(of.fact, "of");
    EXPECT_FALSE(of.description.empty());
    // Unsaid first; then the system, its containers, its database and a kind built on container,
    // and not the person, the environment, the node or the instances.
    EXPECT_EQ(
        values(of), (std::vector<std::string> { "", "bank", "bank.api", "bank.db", "bank.web" }));
    EXPECT_EQ(of.choices[0], (Choice { "", "(none)", "" }));
    EXPECT_EQ(of.choices[2], (Choice { "bank.api", "API (bank.api)", "" }));
    EXPECT_EQ(facts_field_value(fields->facts, "of"), "");
    EXPECT_EQ(facts_field_value(doc.fields("live.n.i")->facts, "of"), "bank.api");
}

TEST(FactPicker, AKindWithoutElementFactsHasNone)
{
    Document doc(kDeployment, "test.draw");
    doc.refresh();
    EXPECT_TRUE(doc.fields("bank.api")->fact_pickers.empty());
    EXPECT_TRUE(doc.fields("live.n")->fact_pickers.empty()); // `instances` is a text
}

TEST(FactPicker, APickSetsTheFactsLine)
{
    EXPECT_EQ(with_fact("", "of", "bank.api"), "of bank.api");
    EXPECT_EQ(with_fact("of bank.web", "of", "bank.api"), "of bank.api");
    EXPECT_EQ(with_fact("note \"x\"\n  of bank.web\nof bank.db\n\nother 1", "of", "bank.api"),
        "note \"x\"\nof bank.api\nother 1");
    EXPECT_EQ(with_fact("note \"x\"", "of", "bank.api"), "note \"x\"\nof bank.api");
    // Unsaid: its lines go.
    EXPECT_EQ(with_fact("of bank.web\nnote \"x\"\nof bank.db", "of", ""), "note \"x\"");
    // A fact whose name starts another's is not it.
    EXPECT_EQ(with_fact("offset 2", "of", "a"), "offset 2\nof a");
    EXPECT_EQ(facts_field_value("offset 2\n of  bank.api \n", "of"), "bank.api");
    EXPECT_EQ(facts_field_value("offset 2", "of"), "");
    // A fact written twice counts by its last line.
    EXPECT_EQ(facts_field_value("of bank.web\nof bank.api", "of"), "bank.api");
    // Text pasted with CRLF line ends reads the same.
    EXPECT_EQ(facts_field_value("of bank.api\r\nnote 1", "of"), "bank.api");
    EXPECT_EQ(with_fact("of\r\nnote 1\r", "of", "bank.api"), "of bank.api\nnote 1\r");
}

TEST(FactPicker, APickedElementIsWrittenAsTheFact)
{
    Document doc(kDeployment, "test.draw");
    doc.refresh();
    auto fields = doc.fields("live.n.j");
    ASSERT_TRUE(fields);
    fields->facts = with_fact(fields->facts, "of", "bank.db");
    std::string text = applied(doc, kDeployment, doc.update(*fields));
    EXPECT_NE(text.find("j = c4:instance of bank.db\n"), std::string::npos) << text;
    const Element* j = doc.session().model().elements.find("live.n.j");
    ASSERT_TRUE(j);
    const Fact* of = find_fact(j->facts, "of");
    ASSERT_TRUE(of);
    EXPECT_EQ(of->value_kind, FactValueKind::Element);
    // And unsaid again.
    fields = doc.fields("live.n.j");
    fields->facts = with_fact(fields->facts, "of", "");
    text = applied(doc, text, doc.update(*fields));
    EXPECT_NE(text.find("j = c4:instance\n"), std::string::npos) << text;
}

TEST(FactPicker, WhatIsWrittenShowsEvenWhenNotOffered)
{
    // An instance of a person is warned about; its pop-up shows it rather than none.
    const std::string source
        = "use \"c4@^1\"\n\nmodel {\n  user = person\n  api = container \"API\"\n"
          "  i = c4:instance of user\n}\n\nview main {\n  include *\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    auto fields = doc.fields("i");
    ASSERT_TRUE(fields);
    ASSERT_EQ(fields->fact_pickers.size(), 1u);
    // An element without a name of its own shows by its id.
    EXPECT_EQ(values(fields->fact_pickers[0]), (std::vector<std::string> { "", "api", "user" }));
    EXPECT_EQ(fields->fact_pickers[0].choices.back(), (Choice { "user", "user", "" }));
}

TEST(FactPicker, AnotherLibrarysElementFactOffersEveryOtherElement)
{
    const std::string source
        = "use \"bpmn@^1\" as b\n\nmodel {\n  buyer = b:pool \"Buyer\"\n  seller = b:pool\n"
          "  order = b:choreographytask \"Order\" party buyer party seller\n}\n\n"
          "view main {\n  include *\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    auto fields = doc.fields("order");
    ASSERT_TRUE(fields);
    // `initiator` names one element; `party` names several and gets no pop-up.
    ASSERT_EQ(fields->fact_pickers.size(), 1u);
    EXPECT_EQ(fields->fact_pickers[0].fact, "initiator");
    EXPECT_EQ(
        values(fields->fact_pickers[0]), (std::vector<std::string> { "", "buyer", "seller" }));
    EXPECT_EQ(fields->fact_pickers[0].choices[1].label, "Buyer (buyer)");
    EXPECT_EQ(fields->fact_pickers[0].choices[2].label, "seller");
}

TEST(FactPicker, APickIsWrittenAsTheShortestNameThatReachesIt)
{
    const std::string source
        = "use \"c4@^1\"\n\nmodel {\n  bank = system \"Bank\" {\n    api = container \"API\"\n"
          "    i = c4:instance\n  }\n}\n\nview main {\n  include *\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    auto fields = doc.fields("bank.i");
    ASSERT_TRUE(fields);
    fields->facts = with_fact(fields->facts, "of", "bank.api");
    std::string text = applied(doc, source, doc.update(*fields));
    EXPECT_NE(text.find("i = c4:instance of api\n"), std::string::npos) << text;
}

TEST(FactPicker, AnUpdateMarksOnlyFactsWhoseValuesAreElements)
{
    // library::LibraryCheck::mark_element_facts, through the inspector's update: `party` names
    // several elements, `initiator` here none. The pools are inside a lane, so a marked value is
    // written by its shortest name and a word by its full id.
    const std::string source
        = "use \"bpmn@^1\" as b\n\nmodel {\n  c = b:pool {\n"
          "    buyer = b:pool \"Buyer\"\n    seller = b:pool\n"
          "    order = b:choreographytask \"Order\"\n  }\n}\n\nview main {\n  include *\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    auto fields = doc.fields("c.order");
    ASSERT_TRUE(fields);
    fields->facts = "party c.buyer\ninitiator nope";
    std::string text = applied(doc, source, doc.update(*fields));
    EXPECT_NE(text.find("order = b:choreographytask \"Order\" party buyer"), std::string::npos)
        << text;
    const Element* order = doc.session().model().elements.find("c.order");
    ASSERT_TRUE(order);
    const Fact* party = find_fact(order->facts, "party");
    ASSERT_TRUE(party);
    EXPECT_EQ(party->values, (std::vector<std::string> { "c.buyer" }));
    EXPECT_EQ(party->value_kind, FactValueKind::Element);
    const Fact* initiator = find_fact(order->facts, "initiator");
    ASSERT_TRUE(initiator);
    EXPECT_EQ(initiator->value_kind, FactValueKind::Word);
}

} // namespace fact_picker_test
