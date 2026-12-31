// Taking an import's own properties out of the text (dsl::remove_import_properties): what goes,
// what the text around it looks like after, and that the model loses nothing else.

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "diadraw/dsl/import_properties.hpp"
#include "diadraw/dsl/json.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/io/import.hpp"

namespace import_properties_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    std::string strip(const std::string& source)
    {
        return apply_edits(source, remove_import_properties(source).edits);
    }

    std::string read(const std::filesystem::path& path)
    {
        std::ifstream in(path, std::ios::binary);
        return { std::istreambuf_iterator<char>(in), { } };
    }

} // namespace

TEST(ImportProperties, GoFromElementsAndLines)
{
    const std::string source = R"(// my notes
model {
  a = box "A" prop "drawio.id" "2" prop "drawio.style" "rounded=1;" prop "owner" "ops"
  b = box "B" prop "structurizr.style" "{}" { // inside
    c = box "C" prop "drawio.id" "4"
  }
  a -> b "calls" prop "drawio.id" "5" tag "x"
}
)";
    const auto removal = remove_import_properties(source);
    EXPECT_EQ(removal.removed, 5u);
    EXPECT_EQ(apply_edits(source, removal.edits), R"(// my notes
model {
  a = box "A" prop "owner" "ops"
  b = box "B" { // inside
    c = box "C"
  }
  a -> b "calls" tag "x"
}
)");
}

TEST(ImportProperties, OnLinesOfTheirOwnLeaveNoBlankLines)
{
    EXPECT_EQ(strip(R"(model {
  a = box "A"
      prop "drawio.id" "2"
      prop "drawio.label" """
        <b>A</b>
        """
      tag "x" // why
      prop "drawio.key" "k" prop "drawio.layer" "l"
  b = box "B"
      prop "drawio.id" "3" {
    c = box "C"
  }
  d = box "D" // a comment
      prop "drawio.id" "4" {
    e = box "E"
  }
  f = box "F"
      prop "drawio.id" "5" tag "y"
}
)"),
        R"(model {
  a = box "A"
      tag "x" // why
  b = box "B" {
    c = box "C"
  }
  d = box "D" // a comment
  {
    e = box "E"
  }
  f = box "F"
      tag "y"
}
)");
}

TEST(ImportProperties, KeepCommentsBetweenThem)
{
    EXPECT_EQ(strip("model {\n  a = box \"A\"\n    prop \"drawio.id\" \"2\" // one\n    // two\n"
                    "    prop \"drawio.style\" \"x\"\n}\n"),
        "model {\n  a = box \"A\"\n    // one\n    // two\n}\n");
}

TEST(ImportProperties, NextToABraceOrABlockComment)
{
    EXPECT_EQ(
        strip("model {\n  a = box \"A\" prop \"drawio.id\" \"2\"{\n    b = box \"B\" /* x */ prop "
              "\"drawio.id\" \"3\" /* y */\n  }\n}\n"),
        "model {\n  a = box \"A\"{\n    b = box \"B\" /* x */ /* y */\n  }\n}\n");
}

TEST(ImportProperties, WindowsLineEndsStay)
{
    EXPECT_EQ(strip("model {\r\n  a = box \"A\"\r\n    prop \"drawio.id\" \"2\"\r\n  b = box \"B\" "
                    "prop \"drawio.id\" \"3\"\r\n}\r\n"),
        "model {\r\n  a = box \"A\"\r\n  b = box \"B\"\r\n}\r\n");
}

TEST(ImportProperties, OthersStay)
{
    // C4-PlantUML's plain names, a key that only starts like one, and text that only looks like a
    // clause: in a string, in a comment and in a view.
    const std::string source = R"(model {
  a = box "prop \"drawio.id\" \"1\"" prop "sprite" "s" prop "type" "t" prop "order" "1"
  // prop "drawio.id" "2"
  a -> a prop "tags" "v" prop "drawio" "x" prop "structurizr.styles" "y" prop "bpmn.id" "z"
}
view v {
  include *
  prop "drawio.id" "3"
}
)";
    const auto removal = remove_import_properties(source);
    EXPECT_EQ(removal.removed, 0u);
    EXPECT_TRUE(removal.edits.empty());
}

TEST(ImportProperties, GoFromTextWithMistakes)
{
    EXPECT_EQ(strip("model {\n  a = box \"A\" prop \"drawio.id\" \"2\"\n  b = \n"
                    "  c = box \"C\" prop \"drawio.id\"\n}\n"),
        "model {\n  a = box \"A\"\n  b = \n  c = box \"C\" prop \"drawio.id\"\n}\n");
    EXPECT_EQ(strip(""), "");
}

TEST(ImportProperties, EditsCountUtf16UnitsInJson)
{
    const std::string source = "model { a = box \"\xF0\x9F\x98\x80\" prop \"drawio.id\" \"2\" }";
    const auto removal = remove_import_properties(source);
    ASSERT_EQ(removal.edits.size(), 1u);
    EXPECT_EQ(removal.edits[0].from, 22u);
    EXPECT_EQ(edits_json(removal.edits, source).dump(), R"([{"from":20,"to":41,"insert":""}])");
}

// Every smaller import of the corpus (the large ones take most of the time) gives, stripped as
// text, the model the import without draw.io properties gives, and the text the printer writes for
// it.
TEST(ImportProperties, StrippingAnImportIsImportingWithoutThem)
{
    const auto root = std::filesystem::path(DIADRAW_CORPUS_DIR);
    for (const char* dir : { "drawio/templates", "structurizr" }) {
        std::size_t stripped = 0;
        for (const auto& entry : std::filesystem::recursive_directory_iterator(root / dir)) {
            if (!entry.is_regular_file() || entry.file_size() > 6'000) {
                continue;
            }
            const std::string name = entry.path().filename().string();
            const std::string data = read(entry.path());
            const auto format = io::detect_format(name, data);
            if (!format) {
                continue;
            }
            const auto imported = io::import_diagram(data, *format, { });
            if (!imported) {
                continue;
            }
            const std::string text = print(imported->model);
            const auto removal = remove_import_properties(text);
            if (!removal.removed) {
                continue;
            }
            ++stripped;
            const Model before = parse(text).model;
            Model expected = before;
            io::drop_drawio_properties(expected);
            for (const Element& e : before.elements) {
                if (e.properties.find(kStructurizrStyleProperty)) {
                    Element bare = *expected.elements.find(e.id);
                    bare.properties.erase(std::string(kStructurizrStyleProperty));
                    expected.elements.set(e.id, std::move(bare));
                }
            }
            const std::string after = apply_edits(text, removal.edits);
            const ParseResult back = parse(after);
            EXPECT_EQ(back.model, expected) << entry.path();
            EXPECT_EQ(after, print(expected)) << entry.path();
        }
        EXPECT_GT(stripped, 5u) << dir;
    }
}

} // namespace import_properties_test
