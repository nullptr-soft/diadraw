// The er library in the editor, as the web app reaches it through the WebAssembly session
// (editor::Session): where Add puts an attribute (row_parent), and the line kind a line drawn
// between two ER elements takes (the library's `connects`).

#include <gtest/gtest.h>

#include <optional>
#include <string>

#include "diadraw/editor/editor.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/model/operations.hpp"
#include "session_helpers.hpp"

namespace er_rows_test {

using namespace dd;
using dd::host::test::applied;
using dd::host::test::first_view;
using dd::host::test::session_for;

namespace {

    /// A document that uses the er library, with an entity holding one attribute and a process.
    constexpr const char* kEntities = R"(import "er"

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

    /// Where Add puts a new `kind` in `session`'s first view while `selected` is selected.
    std::optional<std::string> row_parent(const editor::Session& session, const std::string& kind,
        const std::optional<std::string>& selected)
    {
        return session.row_parent(first_view(session), kind, selected);
    }

} // namespace

TEST(ErRows, AnAttributeGoesIntoTheSelectedEntityAndBesideTheSelectedAttribute)
{
    const editor::Session session = session_for(kEntities);
    EXPECT_EQ(row_parent(session, "er:attribute", "customer"), "customer");
    // Add, Add: the new attribute is selected, and the next one goes beside it, not into it.
    EXPECT_EQ(row_parent(session, "er:attribute", "customer.id"), "customer");
    // Into a relationship, which is a table of its attributes too.
    EXPECT_EQ(row_parent(session, "er:attribute", "enrolment"), "enrolment");
    // Not into what is not drawn as a table, and not when none (or two) is selected.
    EXPECT_EQ(row_parent(session, "er:attribute", "step"), std::nullopt);
    EXPECT_EQ(row_parent(session, "er:attribute", std::nullopt), std::nullopt);
    // Another kind is not a row: an entity added with an entity selected goes beside it.
    EXPECT_EQ(row_parent(session, "er:entity", "customer"), std::nullopt);
}

TEST(AddParent, APortGoesOnTheSelectedElementAndBesideTheSelectedPort)
{
    editor::Session session
        = session_for("import \"uml\"\n\nmodel {\n  ship = uml:action \"Ship\" {\n"
                      "    order = uml:inputpin \"order\"\n  }\n}\n");
    EXPECT_EQ(row_parent(session, "uml:outputpin", "ship"), "ship");
    EXPECT_EQ(row_parent(session, "uml:outputpin", "ship.order"), "ship");
    EXPECT_EQ(row_parent(session, "uml:outputpin", std::nullopt), std::nullopt);
    // On no element there is no edge for it.
    const auto alone = session.create("uml:outputpin", std::nullopt, std::nullopt, std::nullopt);
    ASSERT_FALSE(alone);
    EXPECT_EQ(
        alone.error().message, "A port sits on an element's edge: select the element to add it to");
}

TEST(ErRows, AnAttributeGoesIntoAKindBuiltOnAnEntity)
{
    const editor::Session session
        = session_for("import \"er\"\n\nkind tbl = er:entity\n\nmodel {\n  t = tbl \"T\"\n}\n");
    EXPECT_EQ(row_parent(session, "er:attribute", "t"), "t");
}

TEST(ErRows, WhatTheViewDrawsAsATableTakesTheAttribute)
{
    const auto into = [](const std::string& source) {
        return row_parent(session_for(source), "er:attribute", "t");
    };
    // A style rule or a declared kind's shape makes a table; a style rule's shape unmakes one.
    EXPECT_EQ(
        into("import \"er\"\n\nmodel {\n  t = container \"T\"\n}\n\nstyle t {\n  shape table\n}\n"),
        "t");
    EXPECT_EQ(
        into("import \"er\"\n\nkind tbl {\n  shape table\n}\n\nmodel {\n  t = tbl \"T\"\n}\n"),
        "t");
    EXPECT_EQ(
        into("import \"er\"\n\nmodel {\n  t = er:entity \"T\"\n}\n\nstyle t {\n  shape rect\n}\n"),
        std::nullopt);
}

TEST(ErRows, TheFirstErAttributeGoesIntoTheTableOnceItsUseIsWritten)
{
    // As the web app's Add does it: the library import first, then the attribute, which the
    // session's libraries now draw as a row.
    const std::string source = "model {\n  t = container \"T\"\n}\n\nstyle t {\n  shape table\n}\n";
    editor::Session session = session_for(source);
    EXPECT_EQ(row_parent(session, "er:attribute", "t"), std::nullopt) << "no er library yet";
    ASSERT_TRUE(session.apply(
        op::UseLibrary { library::new_library_use(session.model(), "er"), std::nullopt }));
    EXPECT_EQ(row_parent(session, "er:attribute", "t"), "t") << session.source();
}

TEST(ErRows, ALineBetweenEntitiesRelatesThemAndOneToARelationshipTakesPart)
{
    editor::Session doc = session_for(kEntities);
    std::string text = applied(kEntities, doc, doc.connect("customer", "order"));
    EXPECT_NE(text.find("customer -[er:relates]-> order"), std::string::npos) << text;
    // Drawn from the relationship, it runs from the entity that takes part.
    text = applied(text, doc, doc.connect("enrolment", "order"));
    EXPECT_NE(text.find("order -[er:participates]-> enrolment"), std::string::npos) << text;
    // An entity and an associative entity: it takes part, from either end.
    text = applied(text, doc, doc.connect("customer", "line"));
    EXPECT_NE(text.find("customer -[er:participates]-> line"), std::string::npos) << text;
    text = applied(text, doc, doc.connect("line", "order"));
    EXPECT_NE(text.find("order -[er:participates]-> line"), std::string::npos) << text;
    // Row to row: a foreign key.
    auto created = doc.create("er:attribute", std::string("order"));
    ASSERT_TRUE(created) << created.error().message;
    text = dsl::apply_edits(text, created->second.edits);
    text = applied(text, doc, doc.connect(created->first, "customer.id"));
    EXPECT_NE(text.find(created->first + " -[er:relates]-> customer.id"), std::string::npos)
        << text;
    // Between an ER element and anything else, or an attribute and an entity, a plain line.
    text = applied(text, doc, doc.connect("customer", "step"));
    EXPECT_NE(text.find("customer -> step"), std::string::npos) << text;
    text = applied(text, doc, doc.connect("customer.id", "order"));
    EXPECT_NE(text.find("customer.id -> order"), std::string::npos) << text;
}

} // namespace er_rows_test
