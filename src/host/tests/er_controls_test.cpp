// The editor controls for the er library, as every native shell uses them: the ER kinds in Add
// (with the `use` line they need), an attribute added into the selected entity, the line kind a
// line drawn between two ER elements takes (the library's `connects`), and the multiplicities an
// end of an ER line offers in the inspector.

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "document_helpers.hpp"
#include "host/document.hpp"
#include "host/field_editors.hpp"

namespace er_controls_test {

using namespace dd;
using namespace dd::host;
using dd::host::test::add_group;
using dd::host::test::add_values;
using dd::host::test::applied;

namespace {

    /// A document that uses the er library, with an entity holding one attribute and a process.
    constexpr const char* kEntities = R"(use "er@^1"

model {
  customer = er:entity "Customer" {
    id = er:attribute "id"
  }
  order = er:entity "Order"
  line = er:associative "Order line"
  enrolment = er:relationship "Enrolment"
  step = process "Step"
}
)";

} // namespace

TEST(ErControls, AddOffersTheErKindsByCategoryAfterTheUml)
{
    auto er = add_group("ER");
    ASSERT_FALSE(er.entries.empty());
    EXPECT_TRUE(er.together);
    EXPECT_EQ(er.previous, "UML");
    EXPECT_EQ(add_values(er),
        (std::vector<std::string> { "er:entity", "er:relationship", "er:associative",
            "er:attribute", "er:category", "er:arc" }));
    // Each category once: the library lists a category's kinds together.
    EXPECT_EQ(er.sections,
        (std::vector<std::string> { "Entities and relationships", "Attributes", "Subtypes" }));
    EXPECT_EQ(*er.entries.front(),
        (AddChoice { "er:entity", "Entity", "ER", "Entities and relationships" }));
}

TEST(ErControls, AddingAnEntityAddsTheUseLineInTheSameChange)
{
    const std::string source = "model {\n  a = process \"A\"\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string created;
    std::string text = applied(doc, source, doc.add("er:entity", &created));
    EXPECT_EQ(created, "entity1");
    EXPECT_NE(text.find("use \"er@^1\"\n"), std::string::npos) << text;
    EXPECT_EQ(doc.session().model().elements.find("entity1")->kind, "er:entity");
    // An attribute with nothing selected goes where Add puts anything: the view's scope.
    text = applied(doc, text, doc.add("er:attribute", &created));
    EXPECT_EQ(created, "attribute1");
    EXPECT_FALSE(doc.session().model().elements.find("attribute1")->parent);
}

TEST(ErControls, AnAttributeGoesIntoTheSelectedEntityAndBesideTheSelectedAttribute)
{
    Document doc(kEntities, "test.draw");
    doc.refresh();
    std::string created;
    std::string text
        = applied(doc, kEntities, doc.add("er:attribute", &created, { { "customer" }, { } }));
    EXPECT_EQ(created, "customer.attribute1");
    // Add, Add: the new attribute is selected, and the next one goes beside it, not into it.
    text
        = applied(doc, text, doc.add("er:attribute", &created, { { "customer.attribute1" }, { } }));
    EXPECT_EQ(created, "customer.attribute2");
    // Into a relationship, which is a table of its attributes too.
    text = applied(doc, text, doc.add("er:attribute", &created, { { "enrolment" }, { } }));
    EXPECT_EQ(created, "enrolment.attribute1");
    // Not into what is not drawn as a table, and not when two are selected.
    text = applied(doc, text, doc.add("er:attribute", &created, { { "step" }, { } }));
    EXPECT_EQ(created, "attribute1");
    text = applied(doc, text, doc.add("er:attribute", &created, { { "customer", "order" }, { } }));
    EXPECT_EQ(created, "attribute2");
    // Another kind is not a row: an entity added with an entity selected goes beside it.
    text = applied(doc, text, doc.add("er:entity", &created, { { "customer" }, { } }));
    EXPECT_EQ(created, "entity1");
    EXPECT_EQ(doc.session().model().elements.find("customer.attribute2")->kind, "er:attribute");
}

TEST(ErControls, AnAttributeGoesIntoAKindBuiltOnAnEntity)
{
    const std::string source
        = "use \"er@^1\"\n\nkind tbl = er:entity\n\nmodel {\n  t = tbl \"T\"\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string created;
    applied(doc, source, doc.add("er:attribute", &created, { { "t" }, { } }));
    EXPECT_EQ(created, "t.attribute1");
}

TEST(ErControls, WhatTheViewDrawsAsATableTakesTheAttribute)
{
    std::string created;
    auto add_into = [&](const std::string& source) {
        Document doc(source, "test.draw");
        doc.refresh();
        applied(doc, source, doc.add("er:attribute", &created, { { "t" }, { } }));
        return created;
    };
    // A style rule or a declared kind's shape makes a table; a style rule's shape unmakes one.
    EXPECT_EQ(
        add_into(
            "use \"er@^1\"\n\nmodel {\n  t = container \"T\"\n}\n\nstyle t {\n  shape table\n}\n"),
        "t.attribute1");
    EXPECT_EQ(
        add_into("use \"er@^1\"\n\nkind tbl {\n  shape table\n}\n\nmodel {\n  t = tbl \"T\"\n}\n"),
        "t.attribute1");
    EXPECT_EQ(
        add_into(
            "use \"er@^1\"\n\nmodel {\n  t = er:entity \"T\"\n}\n\nstyle t {\n  shape rect\n}\n"),
        "attribute1");
    // The first ER kind, whose `use` comes in the same change, goes into the table too.
    EXPECT_EQ(add_into("model {\n  t = container \"T\"\n}\n\nstyle t {\n  shape table\n}\n"),
        "t.attribute1");
}

TEST(ErControls, ALineBetweenEntitiesRelatesThemAndOneToARelationshipTakesPart)
{
    Document doc(kEntities, "test.draw");
    doc.refresh();
    std::string text = applied(doc, kEntities, doc.connect("customer", "order"));
    EXPECT_NE(text.find("customer -[er:relates]-> order"), std::string::npos) << text;
    // Drawn from the relationship, it runs from the entity that takes part.
    text = applied(doc, text, doc.connect("enrolment", "order"));
    EXPECT_NE(text.find("order -[er:participates]-> enrolment"), std::string::npos) << text;
    // An entity and an associative entity: it takes part, from either end.
    text = applied(doc, text, doc.connect("customer", "line"));
    EXPECT_NE(text.find("customer -[er:participates]-> line"), std::string::npos) << text;
    text = applied(doc, text, doc.connect("line", "order"));
    EXPECT_NE(text.find("order -[er:participates]-> line"), std::string::npos) << text;
    // Row to row: a foreign key.
    text = applied(doc, text, doc.add("er:attribute", nullptr, { { "order" }, { } }));
    text = applied(doc, text, doc.connect("order.attribute1", "customer.id"));
    EXPECT_NE(text.find("order.attribute1 -[er:relates]-> customer.id"), std::string::npos) << text;
    // Between an ER element and anything else, or an attribute and an entity, a plain line.
    text = applied(doc, text, doc.connect("customer", "step"));
    EXPECT_NE(text.find("customer -> step"), std::string::npos) << text;
    text = applied(doc, text, doc.connect("customer.id", "order"));
    EXPECT_NE(text.find("customer.id -> order"), std::string::npos) << text;
}

TEST(ErControls, AnEndOfAnErLineOffersTheMultiplicitiesItDrawsAsCrowsFeet)
{
    const std::string source = "use \"er@^1\" as e\n\nkind fk = e:relates\n\nmodel {\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    const FieldChoices choices = doc.choices();
    const std::vector<std::string> feet { "1", "0..1", "1..*", "0..*", "*", "N", "M" };
    ASSERT_EQ(choice_values(multiplicity_choices(choices, "e:relates")), feet);
    EXPECT_EQ(choice_values(multiplicity_choices(choices, "e:participates")), feet);
    EXPECT_EQ(choice_values(multiplicity_choices(choices, "fk")), feet); // a kind standing for one
    EXPECT_EQ(multiplicity_choices(choices, "e:relates")[2],
        (Choice { "1..*", "1..*  one or more", "" }));
    EXPECT_TRUE(multiplicity_choices(choices, "e:subtype").empty());
    EXPECT_TRUE(multiplicity_choices(choices, "").empty());
    EXPECT_TRUE(multiplicity_choices(choices, "async").empty());
}

} // namespace er_controls_test
