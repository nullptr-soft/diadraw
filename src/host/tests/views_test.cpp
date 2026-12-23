// Adding, renaming and removing views through a Document, as the shells' view menus do: the
// text each writes, and the view the canvas moves to.

#include <gtest/gtest.h>

#include "document_helpers.hpp"
#include "host/document.hpp"

namespace views_test {

using namespace dd;
using namespace dd::host;
using dd::host::test::applied;

namespace {

    const std::string kSource = R"(model {
  shop = system "Shop" {
    web = container "Web app"
    db = database "Orders"
  }
  web -> db
}

view orders of shop {
  include *
  pin db below web   // dragged
}
)";

} // namespace

TEST(DocumentViews, AddShowsTheNewViewOfTheSameScope)
{
    Document doc(kSource, "test.draw");
    doc.refresh();
    EXPECT_EQ(doc.fresh_view(), "view1");
    std::string text = applied(doc, kSource, doc.add_view(doc.fresh_view()));
    EXPECT_NE(text.find("\n\nview view1 of shop {\n  include *\n}\n"), std::string::npos);
    EXPECT_EQ(doc.views(), (std::vector<std::string> { "orders", "view1" }));
    EXPECT_EQ(doc.view(), "view1");
    EXPECT_EQ(doc.fresh_view(), "view2");
}

TEST(DocumentViews, RenameKeepsTheViewWhereItIsAndShowsIt)
{
    Document doc(kSource, "test.draw");
    doc.refresh();
    std::string text = applied(doc, kSource, doc.add_view(" extra\t"));
    EXPECT_EQ(doc.view(), "extra");
    doc.choose_view("orders");
    text = applied(doc, text, doc.rename_view("checkout "));
    EXPECT_NE(text.find("view checkout of shop {\n  include *\n  pin db below web   // dragged\n}"),
        std::string::npos);
    EXPECT_EQ(doc.views(), (std::vector<std::string> { "checkout", "extra" }));
    EXPECT_EQ(doc.view(), "checkout");
    EXPECT_FALSE(doc.rename_view("extra").ok());
    EXPECT_FALSE(doc.rename_view("not a name").ok());
    auto same = doc.rename_view("checkout");
    ASSERT_TRUE(same.ok());
    EXPECT_FALSE(same->has_value());
}

TEST(DocumentViews, RemoveMovesToTheFirstViewLeftAndKeepsTheLastOne)
{
    Document doc(kSource, "test.draw");
    doc.refresh();
    std::string text = applied(doc, kSource, doc.add_view("extra"));
    doc.choose_view("orders");
    text = applied(doc, text, doc.remove_view());
    EXPECT_EQ(text.find("view orders"), std::string::npos);
    EXPECT_EQ(doc.views(), (std::vector<std::string> { "extra" }));
    EXPECT_EQ(doc.view(), "extra");
    EXPECT_FALSE(doc.remove_view().ok());
}

TEST(DocumentViews, ADocumentWithoutViewsKeepsTheOneItWasDrawnIn)
{
    const std::string source = "model {\n  a = process\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    EXPECT_EQ(doc.view(), "default");
    std::string text = applied(doc, source, doc.add_view("second"));
    EXPECT_NE(text.find("view default {\n  include *\n}\n\nview second {\n  include *\n}\n"),
        std::string::npos);
    EXPECT_EQ(doc.views(), (std::vector<std::string> { "default", "second" }));
    EXPECT_EQ(doc.view(), "second");
}

TEST(DocumentViews, NewSequenceDiagramAddsAScenarioBetweenTheViewsElementsAndShowsIt)
{
    Document doc(kSource, "test.draw");
    doc.refresh();
    EXPECT_EQ(doc.fresh_scenario(), "scenario1");
    std::string text = applied(doc, kSource, doc.add_scenario(" checkout "));
    EXPECT_NE(
        text.find(
            "  web -> db\n  checkout = scenario {\n    shop.web -> shop.db \"message\"\n  }\n}\n"),
        std::string::npos)
        << text;
    EXPECT_EQ(doc.views(), (std::vector<std::string> { "checkout", "orders" }));
    EXPECT_EQ(doc.view(), "checkout");
    auto shown = doc.refresh();
    ASSERT_TRUE(shown.render);
    ASSERT_TRUE(shown.render->view.sequence);
    EXPECT_EQ(shown.render->view.sequence->size(), 1u);
    EXPECT_EQ(doc.fresh_scenario(), "scenario1");
    // Taken names and bad ones are refused, and the text stays.
    EXPECT_FALSE(doc.add_scenario("checkout").ok());
    EXPECT_FALSE(doc.add_scenario("orders").ok());
    EXPECT_FALSE(doc.add_scenario("shop").ok());
    EXPECT_FALSE(doc.add_scenario("2fast").ok());
    // A kind's name, used here or not, would pick the kind.
    EXPECT_FALSE(doc.add_scenario("queue").ok());
    EXPECT_FALSE(doc.add_scenario("relationship").ok());
    EXPECT_EQ(doc.text(), text);
}

TEST(DocumentViews, NewSequenceDiagramRefusesWhatTheTextWouldNotReadAsItsName)
{
    const std::string source = R"(use "uml@^1"

model {
  a = process
  b = process
  scenario1 = scenario {
    scenario2 = a -> b "go"
  }
}
)";
    Document doc(source, "test.draw");
    doc.refresh();
    // scenario1 is a scenario, scenario2 a message's name: the name offered is free.
    EXPECT_EQ(doc.fresh_scenario(), "scenario3");
    EXPECT_FALSE(doc.add_scenario("uml").ok()); // a library's alias
    EXPECT_FALSE(doc.add_scenario("scenario2").ok()); // a message's name
    EXPECT_EQ(doc.text(), source);
}

TEST(DocumentViews, NewSequenceDiagramPutsLifelinesOnBoxesNotOnPortsOrStepWords)
{
    const std::string source = R"(model {
  lost = process "Lost"
  divider = process "Divider" {
    x = process "X"  // written divider.x, which would read as a divider
  }
  api = system "API" {
    http = port "HTTP"
  }
  web = container "Web"
}
)";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string text = applied(doc, source, doc.add_scenario("story"));
    EXPECT_NE(
        text.find("  story = scenario {\n    api -> web \"message\"\n  }\n"), std::string::npos)
        << text;
    EXPECT_FALSE(doc.refresh().error) << doc.refresh().status;
}

TEST(DocumentViews, NewSequenceDiagramPutsLifelinesOnBoxesNotOnRows)
{
    const std::string source = R"(use "er@^1"

model {
  divider = process "Divider"  // a step's word: a message from it would read as a divider
  customer = er:entity "Customer" {
    id = er:attribute "id"
    name = er:attribute "name"
  }
  order = er:entity "Order" {
    no = er:attribute "no"
  }
}
)";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string text = applied(doc, source, doc.add_scenario("story"));
    EXPECT_NE(text.find("  story = scenario {\n    customer -> order \"message\"\n  }\n"),
        std::string::npos)
        << text;
}

TEST(DocumentViews, NewSequenceDiagramInADocumentWithoutViewsKeepsItsView)
{
    const std::string source = "model {\n  a = process\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string text = applied(doc, source, doc.add_scenario(doc.fresh_scenario()));
    // One element: no message to draw yet, so no steps.
    EXPECT_EQ(text, "model {\n  a = process\n  scenario1 = scenario\n}\n");
    EXPECT_EQ(doc.view(), "scenario1");
    doc.refresh();
    EXPECT_EQ(doc.views(), (std::vector<std::string> { "scenario1", "default" }));
}

// The steps panel of a scenario's view, as every shell shows it.
TEST(DocumentSteps, EditsTheScenarioTheViewDraws)
{
    const std::string source = R"(model {
  user = person "User"
  web = container "Web"
  login = scenario "Log in" {
    user -> web "Log in"
  }
}

view login of login {
}
)";
    Document doc(source, "test.draw");
    doc.refresh();
    ASSERT_EQ(doc.scenario(), "login");
    ASSERT_EQ(doc.steps().size(), 1U);
    EXPECT_EQ(doc.steps()[0].text, "user -> web \"Log in\"");
    EXPECT_FALSE(doc.step_templates().empty());

    std::optional<std::size_t> selected;
    std::string text = applied(
        doc, source, doc.edit_steps(editor::StepEdit::Insert, 0, "web --> user \"ok\"", &selected));
    EXPECT_EQ(selected, 1U);
    EXPECT_NE(text.find("    user -> web \"Log in\"\n    web --> user \"ok\"\n"), std::string::npos)
        << text;
    text = applied(doc, text, doc.edit_steps(editor::StepEdit::MoveUp, 1, "", &selected));
    EXPECT_EQ(selected, 0U);
    EXPECT_EQ(doc.steps()[0].text, "web --> user \"ok\"");
    auto refused = doc.edit_steps(editor::StepEdit::Replace, 0, "web --> nobody", &selected);
    ASSERT_FALSE(refused.ok());
    EXPECT_EQ(refused.error().message, "Unknown element \"nobody\"");
    EXPECT_EQ(doc.text(), text);
}

TEST(DocumentSteps, AViewOfElementsHasNoSteps)
{
    Document doc(kSource, "test.draw");
    doc.refresh();
    EXPECT_EQ(doc.scenario(), "");
    EXPECT_TRUE(doc.steps().empty());
    EXPECT_TRUE(doc.step_templates().empty());
    EXPECT_FALSE(doc.edit_steps(editor::StepEdit::Insert, std::nullopt, "a -> b").ok());
}

} // namespace views_test
