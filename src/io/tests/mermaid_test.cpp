// The Mermaid flowchart importer.

#include <gtest/gtest.h>

#include <string>
#include <string_view>

#include "diadraw/dsl/print.hpp"
#include "diadraw/io/import.hpp"
#include "helpers.hpp"

namespace dd::io {

using test::contains;

TEST(Mermaid, ReadsShapesLabelsAndChainsOnOneLine) {
  ImportResult r = import_mermaid(
      "flowchart LR\n"
      "  A([Begin]):::c --> B{Ok?} -- yes --> C[(Store)] -.-> D\n"
      "  B -->|no| E & F\n");
  EXPECT_TRUE(r.report.dropped.empty());
  EXPECT_EQ(r.model.elements.size(), 6u);
  EXPECT_EQ(r.model.relationships.size(), 5u);
  const std::string text = dsl::print(r.model);
  EXPECT_TRUE(contains(text, "A = start \"Begin\"")) << text;
  EXPECT_TRUE(contains(text, "B = decision \"Ok?\"")) << text;
  EXPECT_TRUE(contains(text, "C = database \"Store\"")) << text;
  EXPECT_TRUE(contains(text, "\"yes\"")) << text;
  EXPECT_TRUE(contains(text, "\"no\"")) << text;
}

TEST(Mermaid, ReadsKeywordsOnlyAtTheStartOfALine) {
  // A keyword later in a line is text: a link label, a node or an unread rest, never a header,
  // a subgraph or styling.
  ImportResult r = import_mermaid(
      "flowchart LR\n"
      "  A -- click me --> B\n"
      "  C --> D subgraph X\n"
      "  E --> graph TD\n"
      "  F --> G junk --> H\n");  // a link starts where the last node ends
  ASSERT_EQ(r.report.dropped.size(), 3u);
  EXPECT_TRUE(contains(r.report.dropped[0].message, "rest of the line: subgraph X")) << r.report.dropped[0].message;
  EXPECT_TRUE(contains(r.report.dropped[1].message, "rest of the line: TD")) << r.report.dropped[1].message;
  EXPECT_TRUE(contains(r.report.dropped[2].message, "rest of the line: junk --> H")) << r.report.dropped[2].message;
  EXPECT_EQ(r.model.groups.size(), 0u);
  EXPECT_EQ(r.model.relationships.size(), 4u);
  const std::string text = dsl::print(r.model);
  EXPECT_TRUE(contains(text, "\"click me\"")) << text;
  EXPECT_TRUE(contains(text, "E -> graph")) << text;
}

// A chain of links on one line is read link by link. Each pattern is anchored where the last
// node ends; a search that tried every later position of the line made the work grow with the
// square of the line's length (16 times for four times the links), where it should grow 4 times.
TEST(Cost, MermaidChainOfLinksImportsInLinearTime) {
  auto chain = [](int n, std::string_view link) {
    std::string line = "flowchart LR\n  N0";
    for (int i = 1; i <= n; ++i) line += std::string(link) + "N" + std::to_string(i);
    return line + "\n";
  };
  for (std::string_view link : {" --> ", " -- step --> ", " -.-> "}) {
    ImportResult r = import_mermaid(chain(3, link));
    EXPECT_EQ(r.model.relationships.size(), 3u) << link;
    auto seconds = [&](int n) {
      const std::string source = chain(n, link);
      return test::fastest_seconds([&] { EXPECT_FALSE(import_mermaid(source).model.relationships.empty()); }, 5);
    };
    const double small = seconds(200), large = seconds(800);
    EXPECT_LT(large, 9 * small + 0.005) << "\"" << link << "\": " << small << " s for 200, " << large << " s for 800";
  }
}

}  // namespace dd::io
