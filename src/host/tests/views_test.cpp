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

}  // namespace

TEST(DocumentViews, AddShowsTheNewViewOfTheSameScope) {
  Document doc(kSource, "test.draw");
  doc.refresh();
  EXPECT_EQ(doc.fresh_view(), "view1");
  std::string text = applied(doc, kSource, doc.add_view(doc.fresh_view()));
  EXPECT_NE(text.find("\n\nview view1 of shop {\n  include *\n}\n"), std::string::npos);
  EXPECT_EQ(doc.views(), (std::vector<std::string>{"orders", "view1"}));
  EXPECT_EQ(doc.view(), "view1");
  EXPECT_EQ(doc.fresh_view(), "view2");
}

TEST(DocumentViews, RenameKeepsTheViewWhereItIsAndShowsIt) {
  Document doc(kSource, "test.draw");
  doc.refresh();
  std::string text = applied(doc, kSource, doc.add_view(" extra\t"));
  EXPECT_EQ(doc.view(), "extra");
  doc.choose_view("orders");
  text = applied(doc, text, doc.rename_view("checkout "));
  EXPECT_NE(text.find("view checkout of shop {\n  include *\n  pin db below web   // dragged\n}"), std::string::npos);
  EXPECT_EQ(doc.views(), (std::vector<std::string>{"checkout", "extra"}));
  EXPECT_EQ(doc.view(), "checkout");
  EXPECT_FALSE(doc.rename_view("extra").ok());
  EXPECT_FALSE(doc.rename_view("not a name").ok());
  auto same = doc.rename_view("checkout");
  ASSERT_TRUE(same.ok());
  EXPECT_FALSE(same->has_value());
}

TEST(DocumentViews, RemoveMovesToTheFirstViewLeftAndKeepsTheLastOne) {
  Document doc(kSource, "test.draw");
  doc.refresh();
  std::string text = applied(doc, kSource, doc.add_view("extra"));
  doc.choose_view("orders");
  text = applied(doc, text, doc.remove_view());
  EXPECT_EQ(text.find("view orders"), std::string::npos);
  EXPECT_EQ(doc.views(), (std::vector<std::string>{"extra"}));
  EXPECT_EQ(doc.view(), "extra");
  EXPECT_FALSE(doc.remove_view().ok());
}

TEST(DocumentViews, ADocumentWithoutViewsKeepsTheOneItWasDrawnIn) {
  const std::string source = "model {\n  a = process\n}\n";
  Document doc(source, "test.draw");
  doc.refresh();
  EXPECT_EQ(doc.view(), "default");
  std::string text = applied(doc, source, doc.add_view("second"));
  EXPECT_NE(text.find("view default {\n  include *\n}\n\nview second {\n  include *\n}\n"), std::string::npos);
  EXPECT_EQ(doc.views(), (std::vector<std::string>{"default", "second"}));
  EXPECT_EQ(doc.view(), "second");
}

// The steps panel of a scenario's view, as every shell shows it.
TEST(DocumentSteps, EditsTheScenarioTheViewDraws) {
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
  std::string text = applied(doc, source, doc.edit_steps(editor::StepEdit::Insert, 0, "web --> user \"ok\"", &selected));
  EXPECT_EQ(selected, 1U);
  EXPECT_NE(text.find("    user -> web \"Log in\"\n    web --> user \"ok\"\n"), std::string::npos) << text;
  text = applied(doc, text, doc.edit_steps(editor::StepEdit::MoveUp, 1, "", &selected));
  EXPECT_EQ(selected, 0U);
  EXPECT_EQ(doc.steps()[0].text, "web --> user \"ok\"");
  auto refused = doc.edit_steps(editor::StepEdit::Replace, 0, "web --> nobody", &selected);
  ASSERT_FALSE(refused.ok());
  EXPECT_EQ(refused.error().message, "Unknown element \"nobody\"");
  EXPECT_EQ(doc.text(), text);
}

TEST(DocumentSteps, AViewOfElementsHasNoSteps) {
  Document doc(kSource, "test.draw");
  doc.refresh();
  EXPECT_EQ(doc.scenario(), "");
  EXPECT_TRUE(doc.steps().empty());
  EXPECT_TRUE(doc.step_templates().empty());
  EXPECT_FALSE(doc.edit_steps(editor::StepEdit::Insert, std::nullopt, "a -> b").ok());
}

}  // namespace views_test
