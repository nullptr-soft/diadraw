// A library's name takes a colon after its alias (`uml:class`), and a dot joins an element's id
// (`shop.web`), so the two read apart (docs/decisions/a-librarys-name-takes-a-colon.md).

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/lsp/features.hpp"
#include "helpers.hpp"

namespace library_names_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    using test::errors;
    using test::warnings;

    constexpr const char* kOld
        = " now: a colon follows a library's alias, and a dot joins an element's id";

    std::string old(const std::string& was, const std::string& now)
    {
        return "\"" + was + "\" is written " + now + kOld;
    }

    TEST(LibraryNames, TheColonSpellingReadsCleanEverywhere)
    {
        auto r = parse(R"(import "uml"
import "c4"
import "er"
theme c4:c4
model {
  a = uml:class "A"
  b = uml:class "B"
  d = container "D"
  a -[uml:inherits]-> b
}
kind thing = uml:class { }
style uml:class { shape c4:database }
view v {
  include *
  notation er:chen
}
)");
        EXPECT_TRUE(errors(r).empty()) << ::testing::PrintToString(errors(r));
        EXPECT_EQ(r.model.elements.find("a")->kind, "uml:class");
        EXPECT_EQ(r.model.relationships.begin()->kind, "uml:inherits");
    }

    TEST(LibraryNames, TheDottedSpellingIsAnErrorThatNamesTheColon)
    {
        auto kind = parse("import \"uml\"\nmodel {\n  a = uml.class \"A\"\n}\n");
        EXPECT_EQ(errors(kind), (std::vector<std::string> { old("uml.class", "uml:class") }));
        // Read as the colon, so one mistake makes one error.
        EXPECT_EQ(kind.model.elements.find("a")->kind, "uml:class");

        auto arrow = parse(
            "model {\n  a = container \"A\"\n  b = container \"B\"\n  a -[nolib.calls]-> b\n}\n");
        EXPECT_EQ(errors(arrow), (std::vector<std::string> { old("nolib.calls", "nolib:calls") }));

        auto shape = parse(
            "import \"c4\"\nmodel {\n  a = container \"A\"\n}\nstyle a { shape c4.database }\n");
        EXPECT_EQ(errors(shape), (std::vector<std::string> { old("c4.database", "c4:database") }));

        auto theme = parse("theme acme.corporate\nmodel {\n}\n");
        EXPECT_EQ(
            errors(theme), (std::vector<std::string> { old("acme.corporate", "acme:corporate") }));

        auto notation
            = parse("import \"er\"\nmodel {\n}\nview v {\n  include *\n  notation er.chen\n}\n");
        EXPECT_EQ(errors(notation), (std::vector<std::string> { old("er.chen", "er:chen") }));

        auto selector = parse("import \"uml\"\nmodel {\n  a = uml:class \"A\"\n}\nstyle uml.class "
                              "{ fill \"#fff\" }\n");
        EXPECT_EQ(errors(selector), (std::vector<std::string> { old("uml.class", "uml:class") }));
    }

    TEST(LibraryNames, AnElementsDottedIdIsNotALibrarysName)
    {
        auto r = parse(R"(model {
  shop = system "Shop" {
    web = container "Web"
  }
  x = container "X"
  x -> shop.web
}
style x { fontFamily Helvetica.Neue }
view v { include shop.web }
)");
        EXPECT_TRUE(errors(r).empty()) << ::testing::PrintToString(errors(r));
    }

    TEST(LibraryNames, AColonNeverJoinsAnElementsId)
    {
        auto r = parse(R"(model {
  shop = system "Shop" {
    web = container "Web"
  }
  x = container "X"
  x -> shop:web
}
view v { include shop:web }
)");
        const std::string message
            = "\"shop:web\" is not an element's id: a dot joins an element's id, as in shop.web, "
              "and a colon follows a library's alias";
        EXPECT_EQ(errors(r), (std::vector<std::string> { message, message }));

        // The old spelling there is one error.
        auto dotted
            = parse("import \"uml\"\nmodel {\n  x = container \"X\"\n  x -> uml.class\n}\n");
        EXPECT_EQ(errors(dotted), (std::vector<std::string> { old("uml.class", "uml:class") }));

        // Nor a scenario's.
        auto scenario = parse(R"(model {
  shop = system "Shop" {
    a = container "A"
    b = container "B"
    login = scenario "Login" {
      a -> b "hi"
    }
  }
}
view v of shop:login {
}
)");
        EXPECT_FALSE(errors(scenario).empty());

        // In `include`, a library's name is a kind, as in a style block.
        auto include = parse("model {\n  x = container \"X\"\n}\nview v { include nolib:thing }\n");
        EXPECT_TRUE(errors(include).empty()) << ::testing::PrintToString(errors(include));
        EXPECT_EQ(warnings(include),
            (std::vector<std::string> {
                "No library is imported as \"nolib\"; write import \"…\" as nolib" }));

        auto kind = parse("import \"uml\"\nmodel {\n  x = container \"X\"\n  x -> uml:class\n}\n");
        EXPECT_EQ(errors(kind),
            (std::vector<std::string> { "\"uml:class\" is a library's name, not an element" }));
    }

    TEST(LibraryNames, AColonWrittenApartIsShownTogether)
    {
        auto r = parse("import \"uml\"\nmodel {\n  a = uml : class \"A\"\n}\n");
        bool hinted = false;
        for (const auto& e : errors(r)) {
            hinted |= test::contains(
                e, "a library's name is written alias:name, with no space: uml:class");
        }
        EXPECT_TRUE(hinted) << ::testing::PrintToString(errors(r));
        // A colon after a word that is no library's alias keeps its own hint.
        for (const char* text :
            { "model {\n  a = container \"A\"\n  b = container \"B\"\n  a -> b: calls\n}\n",
                "model {\n  a = container \"A\"\n}\nstyle a { fill: red }\n" }) {
            for (const auto& e : errors(parse(text))) {
                EXPECT_FALSE(test::contains(e, "with no space")) << e;
            }
        }
        // A label's colon keeps its own hint.
        auto label = parse(
            "model {\n  a = container \"A\"\n  b = container \"B\"\n  a -> b: \"calls\"\n}\n");
        bool label_hint = false;
        for (const auto& e : errors(label)) {
            label_hint |= test::contains(e, "a label needs no colon");
        }
        EXPECT_TRUE(label_hint) << ::testing::PrintToString(errors(label));
    }

    TEST(LibraryNames, AReferenceUnderTheCursorIsNotHalfALibrarysName)
    {
        const std::string text = "model {\n  class = container \"K\"\n  a = uml:class \"A\"\n}\n";
        const auto at = text.find("uml:class") + 5; // in `class`
        EXPECT_FALSE(lsp::reference_at(text, at));
        auto plain = lsp::reference_at(text, text.find("class =") + 1);
        ASSERT_TRUE(plain);
        EXPECT_EQ(plain->ref, "class");
    }

} // namespace

} // namespace library_names_test
