// Edits of `import` lines, as written in the text: libraries, their aliases and versions, and
// files.

#include <gtest/gtest.h>

#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <utility>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/model/operations.hpp"

namespace library_update_test {

using namespace dd;
using namespace dd::dsl;

namespace {

/// Files by path, as a host reads them.
using Files = std::map<std::string, std::string>;

/// The options of a text at `/main.draw` beside `files`.
ParseOptions beside(const Files& files)
{
    ParseOptions options;
    options.file = "/main.draw";
    options.imports = [files](const std::string& path) -> std::optional<std::string> {
        const auto at = files.find(path);
        return at == files.end() ? std::nullopt : std::optional(at->second);
    };
    return options;
}

/// The text after `op`, which must change only lines it is about and give the model it reads as.
std::string edited(const std::string& source, const Operation& op, const Files& files = { })
{
    const ParseOptions options = beside(files);
    const auto update = update_source(source, op, nullptr, options);
    if (!update) {
        return "refused: " + update.error().message;
    }
    EXPECT_TRUE(update->minimal) << update->source;
    EXPECT_EQ(apply_edits(source, update->edits), update->source);
    EXPECT_EQ(print(parse(update->source, options).model), print(update->model));
    return update->source;
}

/// Every place that names something of a library.
const std::string kNames = R"(// Shop.
import "uml" // classes

kind entity = uml:class {
  shape uml:actor // drawn as one
}
style uml:class tag "x" { shape "uml:actor" }
theme mine extends uml:brand {
  style uml:class { fill "#ffffff" }
}
theme uml:dark

model {
  a = uml:class "uml:class" // uml:class
  b = entity
  a -[uml:associates]-> b "uml: x"
}

view main {
  theme uml:light
  notation uml:plain
  include a uml:class
  exclude uml:actor tag "x"
}
)";

} // namespace

TEST(LibraryUpdate, ANewLibraryGoesAfterTheLastOne)
{
    EXPECT_EQ(
        edited("import \"uml\" // classes\nimport \"people.draw\"\n\nmodel {\n}\n",
            op::UseLibrary { { "er", "*", "er" }, { } }, { { "/people.draw", "model {\n}\n" } }),
        "import \"uml\" // classes\nimport \"er\"\nimport \"people.draw\"\n\nmodel {\n}\n");
    EXPECT_EQ(edited("import \"uml\" /* one\ntwo */\nmodel {\n}\n",
                  op::UseLibrary { { "er", "^1.2", "e" }, { } }),
        "import \"uml\" /* one\ntwo */\nimport \"er@^1.2\" as e\nmodel {\n}\n");
}

TEST(LibraryUpdate, TheFirstImportGoesAboveTheFirstStatementAndItsComments)
{
    const Operation use = op::UseLibrary { { "er", "*", "er" }, { } };
    EXPECT_EQ(edited("// Shop, by the team.\n\n// Its parts.\nmodel {\n}\n", use),
        "// Shop, by the team.\n\nimport \"er\"\n\n// Its parts.\nmodel {\n}\n");
    EXPECT_EQ(edited("\xEF\xBB\xBFmodel {\n}\n", use), "\xEF\xBB\xBFimport \"er\"\n\nmodel {\n}\n");
    EXPECT_EQ(edited("/* a\nb */ model {\n}\n", use), "import \"er\"\n\n/* a\nb */ model {\n}\n");
    EXPECT_EQ(edited("import \"people.draw\"\n", use, { { "/people.draw", "model {\n}\n" } }),
        "import \"people.draw\"\nimport \"er\"\n");
    // The comment above the file stays with it.
    EXPECT_EQ(edited("// The people.\r\nimport \"people.draw\"\r\n", use,
                  { { "/people.draw", "model {\n}\n" } }),
        "// The people.\r\nimport \"people.draw\"\r\nimport \"er\"\r\n");
    EXPECT_EQ(edited("import \"uml\"\r\nimport \"c4\"", use),
        "import \"uml\"\r\nimport \"c4\"\r\nimport \"er\"");
    EXPECT_EQ(edited("// Notation.\nimport \"uml\"\n", op::UseLibrary { { "er", "*", "er" }, 0 }),
        "import \"er\"\n// Notation.\nimport \"uml\"\n");
    EXPECT_EQ(edited("/* a\n*/ /* b\n*/ model {\n}\n", use),
        "import \"er\"\n\n/* a\n*/ /* b\n*/ model {\n}\n");
    EXPECT_EQ(edited("import \"uml\"\n/* a\n*/ /* b\n*/ import \"c4\"\n",
                  op::UseLibrary { { "er", "*", "er" }, 1 }),
        "import \"uml\"\nimport \"er\"\n/* a\n*/ /* b\n*/ import \"c4\"\n");
    EXPECT_EQ(edited("\xEF\xBB\xBFimport \"uml\"\n", op::UseLibrary { { "er", "*", "er" }, 0 }),
        "\xEF\xBB\xBFimport \"er\"\nimport \"uml\"\n");
    EXPECT_EQ(edited("import \"uml\"\n/* x\n*/ import \"c4\"\n",
                  op::UseLibrary { { "er", "*", "er" }, 1 }),
        "import \"uml\"\nimport \"er\"\n/* x\n*/ import \"c4\"\n");
    EXPECT_EQ(edited("import \"uml\"\r\n", op::UseLibrary { { "er", "*", "er" }, 0 }),
        "import \"er\"\r\nimport \"uml\"\r\n");
    EXPECT_EQ(edited("model {\r\n}\r\n", use), "import \"er\"\r\n\r\nmodel {\r\n}\r\n");
    EXPECT_EQ(edited("import \"uml\"\r\nmodel {\r\n}\r\n", use),
        "import \"uml\"\r\nimport \"er\"\r\nmodel {\r\n}\r\n");
}

TEST(LibraryUpdate, AnImportThatGoesLeavesTheTextAsItWas)
{
    const std::string source = "// Shop.\n\nmodel {\n}\n";
    const std::string with = edited(source, op::UseLibrary { { "er", "*", "er" }, { } });
    EXPECT_EQ(edited(with, op::UnuseLibrary { "er" }), source);
    const Files files { { "/people.draw", "model {\n  ann = person\n}\n" } };
    const std::string imports = edited(source, op::AddImport { "people.draw" }, files);
    EXPECT_EQ(imports, "// Shop.\n\nimport \"people.draw\"\n\nmodel {\n}\n");
    EXPECT_EQ(edited(imports, op::RemoveImport { "people.draw" }, files), source);
}

TEST(LibraryUpdate, ALibraryThatTheTextNeedsStays)
{
    EXPECT_EQ(edited("import \"uml\"\nmodel {\n  a = uml:class\n}\n", op::UnuseLibrary { "uml" }),
        "refused: Line 3 needs this library for uml:class: change what names it first");
    EXPECT_EQ(edited("import \"uml\"\nstyle * { shape \"uml:actor\" }\nmodel {\n}\n",
                  op::UnuseLibrary { "uml" }),
        "refused: Line 2 needs this library for uml:actor: change what names it first");
    EXPECT_EQ(edited("import \"uml\"\nstyle * { shape \"u\\ml:actor\" }\nmodel {\n}\n",
                  op::UnuseLibrary { "uml" }),
        "refused: Line 2 needs this library for uml:actor: change what names it first");
    EXPECT_EQ(edited("import \"uml\"\nmodel {\n  a = uml:class\n}\n",
                  op::Batch { { op::RenameLibrary { "uml", "u" }, op::UnuseLibrary { "u" } } }),
        "refused: A library gets another alias by an edit of its own");
    // Another library under the alias does not have its items.
    const std::string swapped = "import \"uml\"\nstyle * { shape \"uml:actor\" }\n";
    EXPECT_EQ(edited(swapped,
                  op::Batch { { op::UnuseLibrary { "uml" },
                      op::UseLibrary { { "er", "*", "uml" }, { } } } }),
        "refused: Line 3 needs this library for uml:actor: change what names it first");
    // Nothing names it once the element goes in the same edit.
    EXPECT_EQ(edited("import \"uml\"\nmodel {\n  a = uml:class\n}\n",
                  op::Batch { { op::RemoveElement { "a" }, op::UnuseLibrary { "uml" } } }),
        "model {\n}\n");
    // An imported file imports it too.
    EXPECT_EQ(edited("import \"uml\"\nimport \"p.draw\"\nmodel {\n  a = uml:class\n}\n",
                  op::UnuseLibrary { "uml" }, { { "/p.draw", "import \"uml\"\nmodel {\n}\n" } }),
        "import \"p.draw\"\nmodel {\n  a = uml:class\n}\n");
}

TEST(LibraryUpdate, ANewAliasIsWrittenWhereverTheLibraryIsNamed)
{
    std::string wanted = kNames;
    const auto put = [&](std::string_view from, std::string_view to) {
        for (std::size_t at = 0; (at = wanted.find(from, at)) != std::string::npos;) {
            wanted.replace(at, from.size(), to);
            at += to.size();
        }
    };
    put("uml:", "u:");
    put("\"u:class\" // u:class", "\"uml:class\" // uml:class");
    put("\"u: x\"", "\"uml: x\"");
    put("import \"uml\"", "import \"uml\" as u");
    const std::string renamed = edited(kNames, op::RenameLibrary { "uml", "u" });
    EXPECT_EQ(renamed, wanted);
    EXPECT_EQ(edited(renamed, op::RenameLibrary { "u", "uml" }), kNames);
    EXPECT_EQ(edited("import \"uml@^1\" as u // x\n", op::RenameLibrary { "u", "v" }),
        "import \"uml@^1\" as v // x\n");
}

TEST(LibraryUpdate, ANewAliasIsWrittenInAShapeWithAnEscape)
{
    EXPECT_EQ(edited("import \"uml\"\n// Look.\nstyle * { shape \"u\\ml:actor\" } // keep\n",
                  op::RenameLibrary { "uml", "u" }),
        "import \"uml\" as u\n// Look.\nstyle * { shape \"u:actor\" } // keep\n");
}

TEST(Cost, AShapeWithManyEscapesIsReadInLinearTime)
{
    const auto time = [](std::size_t n) {
        std::string source = "import \"uml\"\nimport \"er\"\nstyle * { shape \"";
        source.append(2 * n, 'a');
        for (std::size_t i = 0; i < n; ++i) {
            source += "\\a";
        }
        source += ":b\" }\n";
        const auto start = std::chrono::steady_clock::now();
        EXPECT_TRUE(update_source(source, op::UnuseLibrary { "er" }));
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    };
    time(1000);
    const double small = time(50'000);
    EXPECT_LT(time(200'000), 10 * small + 0.5);
}

TEST(LibraryUpdate, TheDocumentCanImportWhatAnImportedFileDoes)
{
    const Files files { { "/p.draw", "import \"uml\"\nmodel {\n}\n" } };
    const std::string source = "import \"p.draw\"\nmodel {\n  a = uml:class\n}\n";
    EXPECT_EQ(edited(source, op::UseLibrary { { "uml", "*", "uml" }, { } }, files),
        "import \"p.draw\"\nimport \"uml\"\nmodel {\n  a = uml:class\n}\n");
    EXPECT_EQ(edited(source, op::UseLibrary { { "er", "*", "uml" }, { } }, files),
        "refused: Library alias \"uml\" is already in use");
    EXPECT_EQ(edited("import \"p.draw\"\nimport \"uml\" as u\nmodel {\n  a = u:class\n}\n",
                  op::RenameLibrary { "u", "uml" }, files),
        "import \"p.draw\"\nimport \"uml\"\nmodel {\n  a = uml:class\n}\n");
}

TEST(LibraryUpdate, AnAliasThatIsTakenIsRefused)
{
    const std::string source = "import \"uml\"\nimport \"er\"\nkind phase = process\nmodel {\n"
                               "  a = system {\n    b = container\n  }\n  c = fc:start\n}\n";
    const auto rename
        = [&](const std::string& to) { return edited(source, op::RenameLibrary { "uml", to }); };
    EXPECT_EQ(rename("er"), "refused: Library alias \"er\" is already in use");
    EXPECT_EQ(rename("tag"), "refused: Library alias \"tag\" is a keyword in a selector");
    EXPECT_EQ(rename("x-y"), "refused: Library alias \"x-y\" is not a name");
    EXPECT_EQ(rename("phase"), "refused: \"phase\" is a kind: give the library another alias");
    EXPECT_EQ(rename("b"), "refused: \"a.b\" is an element: give the library another alias");
    EXPECT_EQ(rename("fc"),
        "refused: Line 8 names something of a library \"fc\" already, which is not imported: give "
        "this one another alias");
    EXPECT_EQ(rename("uml"), source);
}

TEST(LibraryUpdate, TheFilesNamesKeepTheirAlias)
{
    const Files files { { "/p.draw", "import \"uml\"\nmodel {\n  ann = uml:actor\n}\n" } };
    const std::string source
        = "import \"uml\"\nimport \"p.draw\"\nmodel {\n  a = uml:class\n  a -> ann\n}\n";
    const auto update
        = update_source(source, op::RenameLibrary { "uml", "u" }, nullptr, beside(files));
    ASSERT_TRUE(update) << update.error().message;
    EXPECT_EQ(update->source,
        "import \"uml\" as u\nimport \"p.draw\"\nmodel {\n  a = u:class\n  a -> ann\n}\n");
    EXPECT_EQ(update->model.elements.find("ann")->kind, "uml:actor");
    ASSERT_TRUE(update->model.libraries);
    EXPECT_EQ(update->model.libraries->size(), 2U);
    EXPECT_EQ(edited("import \"p.draw\"\n", op::RenameLibrary { "uml", "u" }, files),
        "refused: Library \"uml\" is imported in p.draw: open that file to change it");
}

TEST(LibraryUpdate, TheVersionsOfALibraryAreSet)
{
    const std::string source = "import \"team\" as t // ours\n";
    const std::string ranged = edited(source, op::SetLibraryRange { "t", "^1.2 || 3.x" });
    EXPECT_EQ(ranged, "import \"team@^1.2 || 3.x\" as t // ours\n");
    EXPECT_EQ(edited(ranged, op::SetLibraryRange { "t", "*" }), source);
    EXPECT_EQ(edited(source, op::SetLibraryRange { "t", "newest" }),
        "refused: \"newest\" is not a version range, such as ^1.2");
    EXPECT_EQ(edited("import \"@acme/team@^1\"\n", op::SetLibraryRange { "team", "^2" }),
        "import \"@acme/team@^2\"\n");
}

TEST(LibraryUpdate, ALibraryHasALibrarysName)
{
    EXPECT_EQ(edited("", op::UseLibrary { { "people.draw", "*", "people" }, { } }),
        "refused: \"people.draw\" is not a library's name");
    EXPECT_EQ(edited("", op::UseLibrary { { "My Shapes", "*", "shapes" }, { } }),
        "refused: \"My Shapes\" is not a library's name");
}

TEST(ImportUpdate, AFileGoesAfterTheLastImport)
{
    const Files files { { "/people.draw", "model {\n  ann = person\n}\n" },
        { "/shared/looks.draw", "style person { fill \"#ffffff\" }\n" } };
    const std::string source = "import \"uml\" // classes\n\nmodel {\n}\n";
    const auto update
        = update_source(source, op::AddImport { "people.draw" }, nullptr, beside(files));
    ASSERT_TRUE(update) << update.error().message;
    EXPECT_EQ(update->source, "import \"uml\" // classes\nimport \"people.draw\"\n\nmodel {\n}\n");
    EXPECT_TRUE(update->model.elements.contains("ann"));
    EXPECT_EQ(edited(update->source, op::AddImport { "shared/looks.draw" }, files),
        "import \"uml\" // classes\nimport \"people.draw\"\nimport \"shared/looks.draw\"\n\n"
        "model {\n}\n");
}

TEST(ImportUpdate, AFileThatCannotBeReadIsNotImported)
{
    const Files files { { "/people.draw", "model {\n  ann = person\n}\n" },
        { "/bad.draw", "model {\n  ann = \n}\n" }, { "/back.draw", "import \"main.draw\"\n" } };
    const std::string source = "import \"people.draw\"\nmodel {\n  bob = person\n}\n";
    const auto add
        = [&](const std::string& path) { return edited(source, op::AddImport { path }, files); };
    EXPECT_EQ(add("none.draw"), "refused: Cannot read \"none.draw\" (/none.draw)");
    EXPECT_EQ(add("people.draw"), "refused: \"people.draw\" is already imported");
    EXPECT_EQ(
        add("./people.draw"), "refused: \"./people.draw\" is already imported as \"people.draw\"");
    EXPECT_EQ(add("people"), "refused: \"people\" is not a file to import: its path ends in .draw");
    EXPECT_EQ(add("bad.draw").substr(0, 21), "refused: bad.draw:3:1");
    EXPECT_NE(add("back.draw").find("comes back to the file"), std::string::npos);
    const auto unsaved = update_source(source, op::AddImport { "people.draw" });
    EXPECT_FALSE(unsaved);
}

TEST(ImportUpdate, AFileWithANameOfTheTextIsNotImported)
{
    const std::string refused = edited("model {\n  ann = person\n}\n",
        op::AddImport { "people.draw" }, { { "/people.draw", "model {\n  ann = person\n}\n" } });
    EXPECT_EQ(refused.substr(0, 53), "refused: Line 2: Element \"ann\" is declared in people.");
}

TEST(ImportUpdate, AFileThatTheTextNeedsStays)
{
    const Files files { { "/p.draw",
        "kind phase = process\ntheme brand { background \"#ffffff\" }\nmodel {\n  ann = "
        "person\n}\n" } };
    const auto remove = [&](const std::string& rest) {
        return edited("import \"p.draw\"\n\n" + rest, op::RemoveImport { "p.draw" }, files);
    };
    EXPECT_EQ(remove("model {\n  a = system\n  a -> ann\n}\n").substr(0, 53),
        "refused: Line 5 needs \"p.draw\": Unknown element \"ann\"");
    EXPECT_EQ(remove("model {\n  a = phase\n}\n"),
        "refused: Line 4 needs \"p.draw\": Unknown element kind \"phase\"");
    EXPECT_EQ(remove("theme brand\n").substr(0, 53),
        "refused: Line 3 needs \"p.draw\": Unknown theme \"brand\"");
    const Files uml { { "/p.draw", "import \"uml\"\nimport \"c4\"\nmodel {\n}\n" } };
    EXPECT_EQ(
        edited("import \"p.draw\"\nstyle * { shape uml:actor }\nstyle * { shape c4:person }\n",
            op::RemoveImport { "p.draw" }, uml),
        "refused: Line 2 needs \"p.draw\" for uml:actor: change what names it first");
    EXPECT_EQ(edited("import \"p.draw\"\nimport \"uml\"\nstyle * { shape uml:actor }\n",
                  op::RemoveImport { "p.draw" }, uml),
        "import \"uml\"\nstyle * { shape uml:actor }\n");
    EXPECT_EQ(remove("model {\n  a = system\n}\n\nview v {\n  include **\n}\n"),
        "model {\n  a = system\n}\n\nview v {\n  include **\n}\n");
    EXPECT_EQ(remove(""), "");
}

TEST(ImportUpdate, AProblemTheTextHadIsNoReasonToKeepAnImport)
{
    const Files files { { "/p.draw", "model {\n  ann = person\n}\n" } };
    EXPECT_EQ(
        edited("import \"p.draw\"\nimport \"./p.draw\"\nmodel {\n  a = phase\n  a -> zoe\n}\n",
            op::RemoveImport { "./p.draw" }, files),
        "import \"p.draw\"\nmodel {\n  a = phase\n  a -> zoe\n}\n");
}

TEST(ImportUpdate, AnImportIsAnEditOfItsOwn)
{
    const auto update = update_source(
        "", op::Batch { { op::AddImport { "p.draw" } } }, nullptr, beside({ { "/p.draw", "" } }));
    EXPECT_FALSE(update);
}

} // namespace library_update_test
