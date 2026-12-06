// The editor controls for the uml library, as every native shell uses them: the uml kinds in Add,
// one section per category, with the `use` line they need.

#include <gtest/gtest.h>

#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "diadraw/editor/editor.hpp"
#include "diadraw/library/builtin.hpp"
#include "document_helpers.hpp"
#include "host/diagram.hpp"
#include "host/document.hpp"

using namespace dd;
using namespace dd::host;
using dd::host::test::applied;

TEST(UmlControls, AddOffersEveryUmlKindOnceByCategory) {
  const auto& all = add_choices();
  auto first = std::find_if(all.begin(), all.end(), [](const AddChoice& c) { return c.group == "UML"; });
  auto last = std::find_if(first, all.end(), [](const AddChoice& c) { return c.group != "UML"; });
  // The next library's kinds (er) come after them.
  EXPECT_TRUE(std::none_of(last, all.end(), [](const AddChoice& c) { return c.group == "UML"; }));
  std::set<std::string, std::less<>> offered;
  std::vector<std::string> sections;
  for (auto it = first; it != last; ++it) {
    ASSERT_TRUE(it->value.starts_with("uml:")) << it->value;
    EXPECT_FALSE(it->section.empty()) << it->value << " has no category";
    EXPECT_NE(it->label, it->value.substr(4)) << it->value << " has no label";
    offered.insert(it->value.substr(4));
    // A section once: its kinds are together even where the manifest writes them apart.
    if (sections.empty() || sections.back() != it->section) {
      EXPECT_EQ(std::ranges::find(sections, it->section), sections.end()) << it->section << " twice";
      sections.push_back(it->section);
    }
  }
  EXPECT_EQ(offered, library::builtin_kind_ids("uml"));
  EXPECT_EQ(sections, (std::vector<std::string>{"Classifiers", "Use cases", "States", "Control nodes", "Packages",
                                                "Annotation", "Deployment", "Activities"}));
  const auto it = std::find_if(first, last, [](const AddChoice& c) { return c.value == "uml:acceptevent"; });
  ASSERT_NE(it, last);
  EXPECT_EQ(it->section, "Activities");
}

TEST(UmlControls, AddingAUmlKindAddsTheUseLineInTheSameChange) {
  const std::string source = "model {\n  a = process \"A\"\n}\n";
  Document doc(source, "test.draw");
  doc.refresh();
  std::string created;
  std::string text = applied(doc, source, doc.add("uml:enumeration", &created));
  EXPECT_NE(text.find("use \"uml@^1\"\n"), std::string::npos) << text;
  EXPECT_NE(text.find(created + " = uml.enumeration"), std::string::npos) << text;
  EXPECT_EQ(doc.session().model().elements.find(created)->kind, "uml.enumeration");
  EXPECT_TRUE(doc.session().parsed().diagnostics.empty()) << text;
  // The next one reuses the `use`, and so does a document's own alias.
  applied(doc, text, doc.add("uml:device", &created));
  EXPECT_EQ(doc.session().model().libraries->size(), 1u);
  EXPECT_EQ(doc.session().model().elements.find(created)->kind, "uml.device");

  const std::string aliased = "use \"uml@^1\" as u\n\nmodel {\n}\n";
  Document other(aliased, "test.draw");
  other.refresh();
  applied(other, aliased, other.add("uml:acceptevent", &created));
  EXPECT_EQ(other.session().model().elements.find(created)->kind, "u.acceptevent");
}

TEST(UmlControls, EveryUmlKindAddsWithoutAProblem) {
  for (const auto& id : library::builtin_kind_ids("uml")) {
    const std::string source = "model {\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string created;
    std::string text = applied(doc, source, doc.add("uml:" + id, &created));
    EXPECT_FALSE(created.empty()) << id;
    EXPECT_TRUE(doc.session().parsed().diagnostics.empty()) << id << "\n" << text;
  }
}

TEST(UmlControls, AddNamesAnElementAfterItsKindOrNotAtAll) {
  const std::string source = "model {\n}\n";
  Document doc(source, "test.draw");
  doc.refresh();
  std::string created;
  // A kind whose elements draw no name (an initial node's dot) gets none, so it draws none.
  std::string text = applied(doc, source, doc.add("uml:initial", &created));
  EXPECT_NE(text.find("  initial1 = uml.initial\n"), std::string::npos) << text;
  // Another kind is named after its label, as a sentence writes it.
  text = applied(doc, text, doc.add("uml:acceptevent", &created));
  EXPECT_NE(text.find("  acceptevent1 = uml.acceptevent \"New accept event action\"\n"), std::string::npos) << text;
}

TEST(UmlControls, TheSessionNamesALibraryKindAsAddDoes) {
  editor::Session session("use \"uml@^1\" as u\n\nmodel {\n}\n",
                          [](const Model& model) { return resolve_for_model(model, "test.draw").set.renderer(); });
  auto fork = session.create("u.fork");
  ASSERT_TRUE(fork);
  EXPECT_NE(session.source().find("  fork1 = u.fork\n"), std::string::npos) << session.source();
  auto state = session.create("u.state");
  ASSERT_TRUE(state);
  EXPECT_NE(session.source().find("  state1 = u.state \"New state\"\n"), std::string::npos) << session.source();
  EXPECT_TRUE(session.parsed().diagnostics.empty());
}

TEST(UmlControls, AddReadsAKindsNameAsTheDocumentsLibrariesDo) {
  auto initial = library::builtin_kind_name("uml", "initial");
  ASSERT_TRUE(initial);
  EXPECT_TRUE(initial->hide_name);
  auto accept = library::builtin_kind_name("uml", "acceptevent");
  ASSERT_TRUE(accept);
  EXPECT_EQ(accept->label, "Accept event action");
  EXPECT_FALSE(accept->hide_name);
  EXPECT_FALSE(library::builtin_kind_name("uml", "nope"));
  EXPECT_FALSE(library::builtin_kind_name("nope", "class"));
}
