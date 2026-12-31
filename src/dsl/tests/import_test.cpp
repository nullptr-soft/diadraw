// `import "people.draw"` brings in another file's model
// (docs/decisions/an-import-brings-in-another-files-model.md).

#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "diadraw/dsl/json.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "helpers.hpp"

namespace import_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    using test::errors;
    using test::warnings;

    /// Files by path, as a host's disk.
    struct Disk {
        std::map<std::string, std::string, std::less<>> files;
        mutable std::vector<std::string> reads;

        [[nodiscard]] ImportReader reader() const
        {
            return [this](const std::string& path) -> std::optional<std::string> {
                reads.push_back(path);
                auto it = files.find(path);
                if (it == files.end()) {
                    return std::nullopt;
                }
                return it->second;
            };
        }
        [[nodiscard]] ParseOptions options(std::string file = "/work/main.draw") const
        {
            ParseOptions o;
            o.file = std::move(file);
            o.imports = reader();
            return o;
        }
    };

    constexpr const char* kPeople = R"(import "c4"
kind customer_kind = person { fill "#ffeecc" }
style tag "vip" { bold true }
model {
  customer = customer_kind "Customer" tag "vip"
  bank = system "Bank" {
    api = container "API"
  }
  customer -> bank.api "pays"
  checkout = scenario "Checkout" {
    customer -> bank.api "pay"
  }
}
view people { include * }
theme dark
)";

    Disk people_disk()
    {
        Disk d;
        d.files["/work/people.draw"] = kPeople;
        return d;
    }

    TEST(ImportStatement, PathsAreJoinedAndResolvedFromTheFilesFolder)
    {
        EXPECT_EQ(import_path("/work/main.draw", "people.draw"), "/work/people.draw");
        EXPECT_EQ(import_path("/work/a/main.draw", "../shared/./p.draw"), "/work/shared/p.draw");
        EXPECT_EQ(import_path("C:\\Users\\me\\main.draw", "sub/p.draw"), "C:/Users/me/sub/p.draw");
        EXPECT_EQ(import_path("/main.draw", "../../p.draw"), "/p.draw");
        EXPECT_EQ(import_path("main.draw", "../p.draw"), "../p.draw");
        EXPECT_EQ(import_path("", "/work/./main.draw"), "/work/main.draw");
        EXPECT_EQ(import_path("/C:/Users/me/main.draw", "p.draw"), "C:/Users/me/p.draw");
        EXPECT_EQ(import_path("//server/share/main.draw", "../../p.draw"), "//server/share/p.draw");
        EXPECT_EQ(
            import_path("\\\\server\\share\\a\\main.draw", "p.draw"), "//server/share/a/p.draw");
        EXPECT_EQ(relative_import_path("//server/share/main.draw", "//other/share/p.draw"),
            "//other/share/p.draw");
        EXPECT_EQ(relative_import_path("/work/main.draw", "/work/people.draw"), "people.draw");
        EXPECT_EQ(
            relative_import_path("/work/a/main.draw", "/work/shared/p.draw"), "../shared/p.draw");
    }

    TEST(ImportStatement, BringsTheModelKindsStylesAndLibrariesButNotViewsOrTheTheme)
    {
        const Disk disk = people_disk();
        auto r = parse(R"(import "people.draw"
model {
  shop = system "Shop"
  customer -> shop "buys from"
}
view all { include * }
)",
            disk.options());
        EXPECT_TRUE(errors(r).empty()) << ::testing::PrintToString(errors(r));
        EXPECT_TRUE(warnings(r).empty()) << ::testing::PrintToString(warnings(r));
        ASSERT_TRUE(r.model.elements.contains("customer"));
        ASSERT_TRUE(r.model.elements.contains("bank.api"));
        EXPECT_EQ(r.model.elements.find("customer")->imported_from, "/work/people.draw");
        EXPECT_FALSE(r.model.elements.find("shop")->imported_from);
        EXPECT_TRUE(r.model.relationships.contains("customer->bank.api"));
        EXPECT_TRUE(r.model.relationships.contains("customer->shop"));
        EXPECT_TRUE(r.model.scenarios.contains("checkout"));
        ASSERT_EQ(r.model.kinds.size(), 1u);
        EXPECT_EQ(r.model.kinds[0].imported_from, "/work/people.draw");
        ASSERT_EQ(r.model.styles.size(), 1u);
        ASSERT_TRUE(r.model.libraries);
        EXPECT_EQ(r.model.libraries->front().alias, "c4");
        EXPECT_FALSE(r.model.views.contains("people"));
        EXPECT_FALSE(r.model.theme);
        EXPECT_EQ(r.model.imports, std::vector<std::string> { "people.draw" });
        EXPECT_EQ(r.imported_files, std::vector<std::string> { "/work/people.draw" });
    }

    TEST(ImportStatement, AnImportedStyleBlockKeepsItsPlaceInTheSourceMapsJsonWithEmptySpans)
    {
        const Disk disk = people_disk();
        const std::string text = "import \"people.draw\"\nstyle person { fill teal }\n"
                                 "model { shop = system \"Shop\" }\n";
        auto r = parse(text, disk.options());
        EXPECT_TRUE(errors(r).empty()) << ::testing::PrintToString(errors(r));
        ASSERT_EQ(r.model.styles.size(), 2u);
        const Json map = source_map_json(r.source_map, text);
        ASSERT_TRUE(map.get("styles"));
        const auto& styles = map.get("styles")->as_array();
        // The rules of the model and the entries of the map pair by index, so the imported rule
        // has an entry too: it is written in another file, and its spans cover nothing here.
        ASSERT_EQ(styles.size(), 2u);
        // The text a span of the JSON covers: this text is ASCII, so an offset is a byte.
        auto covered = [&](const Json* span) { return test::span_text(text, span); };
        // Whether a span of the JSON is the empty one, from 0 to 0.
        auto empty = [](const Json* span) {
            return span && span->get("from") && span->get("to")
                && span->get("from")->as_number() == 0 && span->get("to")->as_number() == 0;
        };
        for (std::size_t i = 0; i < styles.size(); ++i) {
            if (r.model.styles[i].imported_from.has_value()) {
                EXPECT_TRUE(empty(styles[i].get("decl"))) << i;
                EXPECT_TRUE(empty(styles[i].get("selector"))) << i;
                EXPECT_TRUE(empty(styles[i].get("body"))) << i;
            } else {
                EXPECT_EQ(covered(styles[i].get("decl")), "style person { fill teal }") << i;
                EXPECT_EQ(covered(styles[i].get("selector")), "person") << i;
                EXPECT_EQ(covered(styles[i].get("body")), "{ fill teal }") << i;
            }
        }
        EXPECT_EQ(std::ranges::count_if(r.model.styles,
                      [](const StyleRule& rule) { return rule.imported_from.has_value(); }),
            1);
    }

    TEST(ImportStatement, ThePrinterWritesTheImportNotWhatItBrings)
    {
        const Disk disk = people_disk();
        const std::string text = "import \"people.draw\"\n\nmodel {\n  shop = system \"Shop\"\n\n  "
                                 "customer -> shop \"buys from\"\n}\n";
        auto r = parse(text, disk.options());
        ASSERT_TRUE(errors(r).empty()) << ::testing::PrintToString(errors(r));
        EXPECT_EQ(print(r.model), text);
    }

    TEST(ImportStatement, AnImportedFilesOwnImportsComeAlongAndADiamondIsReadOnce)
    {
        Disk disk;
        disk.files["/work/base.draw"] = "model {\n  db = database \"DB\"\n}\n";
        disk.files["/work/a.draw"]
            = "import \"base.draw\"\nmodel {\n  a = component \"A\"\n  a -> db\n}\n";
        disk.files["/work/b.draw"]
            = "import \"base.draw\"\nmodel {\n  b = component \"B\"\n  b -> db\n}\n";
        auto r
            = parse("import \"a.draw\"\nimport \"b.draw\"\nmodel {\n  a -> b\n}\n", disk.options());
        EXPECT_TRUE(errors(r).empty()) << ::testing::PrintToString(errors(r));
        EXPECT_EQ(r.model.elements.find("db")->imported_from, "/work/base.draw");
        EXPECT_EQ(r.model.elements.find("a")->imported_from, "/work/a.draw");
        EXPECT_EQ(std::count(disk.reads.begin(), disk.reads.end(), "/work/base.draw"), 1);
        EXPECT_EQ(r.imported_files.size(), 3u);
    }

    TEST(ImportStatement, ProblemsAreSaidAtTheImport)
    {
        Disk disk;
        disk.files["/work/self.draw"] = "import \"main.draw\"\nmodel {\n  x = component\n}\n";
        disk.files["/work/main.draw"] = "import \"self.draw\"\n";
        disk.files["/work/broken.draw"] = "model {\n  a -> nowhere\n}\n";
        disk.files["/work/twice.draw"] = "model {\n  shop = system\n}\n";

        auto cycle = parse("import \"self.draw\"\n", disk.options());
        ASSERT_FALSE(errors(cycle).empty());
        EXPECT_NE(errors(cycle).front().find(
                      "comes back to the file that imports it: main.draw → self.draw → main.draw"),
            std::string::npos)
            << errors(cycle).front();

        auto missing = parse("import \"gone.draw\"\n", disk.options());
        ASSERT_EQ(errors(missing).size(), 1u);
        EXPECT_EQ(errors(missing).front(), "Cannot read \"gone.draw\" (/work/gone.draw)");

        auto broken = parse("import \"broken.draw\"\n", disk.options());
        ASSERT_FALSE(errors(broken).empty());
        EXPECT_EQ(errors(broken).front().rfind("broken.draw:2:3: ", 0), 0u)
            << errors(broken).front();
        EXPECT_EQ(broken.diagnostics.front().span.from, 7u); // at the path

        auto clash = parse("import \"twice.draw\"\nmodel {\n  shop = system\n}\n", disk.options());
        EXPECT_EQ(errors(clash),
            std::vector<std::string> {
                "Element \"shop\" is declared in twice.draw already; give this one another name" });

        auto again = parse("import \"twice.draw\"\nimport \"./twice.draw\"\n", disk.options());
        EXPECT_EQ(warnings(again),
            std::vector<std::string> {
                "\"./twice.draw\" is imported above already; remove this one" });

        EXPECT_FALSE(errors(parse("import \"/abs/p.draw\"\n", disk.options())).empty());
        EXPECT_EQ(errors(parse("import \"a\\\\b.draw\"\n", disk.options())),
            std::vector<std::string> { "Write / between the folders of an import, as in "
                                       "\"a/b.draw\", so the file opens everywhere" });
        EXPECT_EQ(errors(parse("import \"twice.draw\"\n", disk.options(""))),
            std::vector<std::string> {
                "Save this file first: an import is read from the folder the file is in" });
        EXPECT_EQ(errors(parse("import \"twice.draw\"\n")),
            std::vector<std::string> { "Imports cannot be read here" });
    }

    TEST(ImportStatement, TwoFilesMayNotGiveOneAliasToTwoLibraries)
    {
        Disk disk;
        disk.files["/work/u.draw"] = "import \"uml\" as x\n";
        auto r = parse("import \"c4\" as x\nimport \"u.draw\"\n", disk.options());
        EXPECT_EQ(errors(r),
            std::vector<std::string> {
                "u.draw uses \"x\" for the library \"uml\", and this file for \"c4\": "
                "give one of them another alias" });
    }

    TEST(ImportStatement, ANameMayNotBeAKindInAnotherFile)
    {
        Disk disk;
        disk.files["/work/kinds.draw"] = "kind vip = person {}\n";
        disk.files["/work/named.draw"] = "model {\n  gold = system\n}\n";
        auto here = parse("import \"kinds.draw\"\nmodel {\n  vip = system\n}\n", disk.options());
        ASSERT_EQ(errors(here).size(), 1u) << ::testing::PrintToString(errors(here));
        EXPECT_NE(errors(here).front().find("is a kind kinds.draw declares"), std::string::npos)
            << errors(here).front();

        auto there = parse("kind gold = person {}\nimport \"named.draw\"\n", disk.options());
        ASSERT_EQ(errors(there).size(), 1u) << ::testing::PrintToString(errors(there));
        EXPECT_NE(errors(there).front().find("\"gold\" in named.draw is a kind this file declares"),
            std::string::npos)
            << errors(there).front();
        EXPECT_EQ(there.diagnostics.front().span.from,
            std::string("kind gold = person {}\nimport ").size()); // at the import
    }

    TEST(ImportStatement, NamesDeclaredInTwoFilesAreErrors)
    {
        Disk disk;
        disk.files["/work/a.draw"] = "kind k = person {}\ntheme t { }\nmodel {\n  x = system\n  y "
                                     "= system\n  l = x -> y\n  s = scenario { x -> y }\n}\n";
        disk.files["/work/b.draw"]
            = "kind k = person {}\ntheme t { }\nmodel {\n  s = scenario { }\n}\n";
        auto both = parse("import \"a.draw\"\nimport \"b.draw\"\n", disk.options());
        EXPECT_EQ(errors(both),
            (std::vector<std::string> {
                "Kind \"k\" is declared in both a.draw and b.draw; give one of them another name",
                "Theme \"t\" is declared in both a.draw and b.draw; give one of them another name",
                "Scenario \"s\" is declared in both a.draw and b.draw; give one of them another "
                "name" }));

        auto here = parse(
            "import \"a.draw\"\nmodel {\n  l = x -> y\n  s = scenario { }\n}\n", disk.options());
        EXPECT_EQ(errors(here),
            (std::vector<std::string> {
                "Line \"l\" is declared in a.draw already; give this one another name",
                "Scenario \"s\" is declared in a.draw already; give this one another name" }));
    }

    TEST(ImportStatement, OneLibraryInTwoRangesWarns)
    {
        Disk disk;
        disk.files["/work/u.draw"] = "import \"c4@^2\"\n";
        auto r = parse("import \"c4@^1\"\nimport \"u.draw\"\n", disk.options());
        EXPECT_EQ(warnings(r),
            std::vector<std::string> {
                "u.draw imports \"c4@^2\", and this file \"c4@^1\", which is "
                "the one read; write one range in both" });
    }

    TEST(ImportStatement, AStringEndingInDotDrawIsAFileAndAnyOtherALibrary)
    {
        EXPECT_TRUE(names_file("people.draw"));
        EXPECT_TRUE(names_file("../shared/People.DRAW"));
        EXPECT_FALSE(names_file("uml"));
        EXPECT_FALSE(names_file("team-shapes@^0.1"));
        EXPECT_FALSE(names_file("@acme/cloud-shapes"));
        EXPECT_FALSE(names_file(".draw.io"));

        const Disk disk = people_disk();
        auto r = parse("import \"uml\"\nimport \"flowchart@^1\" as fc\nimport \"people.draw\"\n",
            disk.options());
        EXPECT_TRUE(errors(r).empty()) << ::testing::PrintToString(errors(r));
        ASSERT_TRUE(r.model.libraries);
        std::vector<std::string> libraries;
        for (const auto& use : *r.model.libraries) {
            libraries.push_back(use.spec() + " as " + use.alias);
        }
        // The file's library comes after this file's own.
        EXPECT_EQ(libraries,
            (std::vector<std::string> { "uml as uml", "flowchart@^1 as fc", "c4 as c4" }));
        EXPECT_EQ(r.model.imports, std::vector<std::string> { "people.draw" });
        EXPECT_TRUE(print(r.model).starts_with(
            "import \"uml\"\nimport \"flowchart@^1\" as fc\n\nimport \"people.draw\"\n"))
            << print(r.model);
    }

    TEST(ImportStatement, UseIsAnErrorThatShowsTheImportToWrite)
    {
        auto r = parse("use \"uml@^1\" as u\nmodel {\n  a = u:class \"A\"\n}\n");
        ASSERT_EQ(r.diagnostics.size(), 1u) << ::testing::PrintToString(errors(r));
        EXPECT_EQ(
            r.diagnostics[0].message, "Libraries are imported now: write import \"uml\" as u");
        EXPECT_EQ(r.diagnostics[0].span.from, 0u);
        EXPECT_EQ(r.diagnostics[0].span.to, 3u);
        // Still read, so the kinds it names report nothing more.
        ASSERT_TRUE(r.model.libraries);
        EXPECT_EQ(r.model.libraries->front().alias, "u");
        EXPECT_EQ(errors(parse("use \"c4\"\n")),
            std::vector<std::string> { "Libraries are imported now: write import \"c4\"" });
        // A library on disk keeps its range; a file is imported.
        EXPECT_EQ(errors(parse("use \"team-shapes@^0.1\" as team\n")),
            std::vector<std::string> {
                "Libraries are imported now: write import \"team-shapes@^0.1\" as team" });
        EXPECT_EQ(errors(parse("use \"people.draw\"\n")),
            std::vector<std::string> { "A file is imported: write import \"people.draw\"" });
    }

    TEST(ImportStatement, AnEmptyStringNamesNeitherALibraryNorAFile)
    {
        EXPECT_EQ(errors(parse("import \"\"\n")),
            std::vector<std::string> {
                "An import names a library or a file, such as \"uml\" or \"people.draw\"" });
        EXPECT_EQ(errors(parse("use \"\"\n")),
            std::vector<std::string> {
                "Libraries are imported now: write import and the library's name" });
    }

    TEST(ImportStatement, ARangeAndNoRangeOfOneLibraryWarnAsTheyAreWritten)
    {
        Disk disk;
        disk.files["/work/u.draw"] = "import \"c4@^2\"\n";
        auto r = parse("import \"c4\"\nimport \"u.draw\"\n", disk.options());
        EXPECT_EQ(warnings(r),
            std::vector<std::string> { "u.draw imports \"c4@^2\", and this file \"c4\", which is "
                                       "the one read; write one range in both" });
    }

    TEST(ImportStatement, AnAliasNoImportDeclaresShowsTheLineForABuiltInLibrary)
    {
        EXPECT_EQ(warnings(parse("model {\n  a = uml:class\n}\n")),
            std::vector<std::string> { "No library is imported as \"uml\"; write import \"uml\"" });
        EXPECT_EQ(warnings(parse("model {\n  a = fc:merge\n}\n")),
            std::vector<std::string> {
                "No library is imported as \"fc\"; write import \"flowchart\" as fc" });
        EXPECT_EQ(warnings(parse("model {\n  a = flowchart:merge\n}\n")),
            std::vector<std::string> {
                "No library is imported as \"flowchart\"; write import \"flowchart\"" });
        EXPECT_EQ(warnings(parse("model {\n  a = team:box\n}\n")),
            std::vector<std::string> {
                "No library is imported as \"team\"; write import \"…\" as team" });
    }

    TEST(ImportStatement, ALibraryNameOrAFilesPathElseAnError)
    {
        EXPECT_EQ(errors(parse("import \"shared/people\"\n")),
            std::vector<std::string> { "\"shared/people\" is not a library name; a file's path "
                                       "ends in .draw, such as \"people.draw\"" });
        const Disk disk = people_disk();
        auto r = parse("import \"people.draw\" as p\n", disk.options());
        EXPECT_EQ(errors(r),
            std::vector<std::string> {
                "A file's names are used as they are written there: remove as p" });
        // The file is still read.
        EXPECT_TRUE(r.model.elements.contains("customer"));
    }

    TEST(ImportStatement, WhatAnImportMayNotBe)
    {
        const Disk disk = people_disk();
        for (const char* text : { "import \"\"\n", "import \"https://example.com/p.draw\"\n",
                 "import \"C:/p.draw\"\n", "import \"people.draw\" as p\n", "import people.draw\n",
                 "import \"people.draw\n", "model {\n  import \"people.draw\"\n}\n" }) {
            EXPECT_FALSE(errors(parse(text, disk.options())).empty()) << text;
        }
    }

    TEST(ImportStatement, AGroupInEachFileIsABoundaryOfItsOwn)
    {
        Disk disk;
        disk.files["/work/a.draw"]
            = "model {\n  group \"Backend\" {\n    api = component\n  }\n}\n";
        disk.files["/work/b.draw"]
            = "model {\n  group \"Backend\" {\n    web = component\n  }\n}\n";
        auto r = parse("import \"a.draw\"\nimport \"b.draw\"\nmodel {\n  group \"Backend\" {\n    "
                       "db = database\n  }\n}\n",
            disk.options());
        EXPECT_TRUE(errors(r).empty()) << ::testing::PrintToString(errors(r));
        EXPECT_EQ(r.model.groups.size(), 3u);
        EXPECT_EQ(r.model.elements.find("api")->group, "Backend");
        EXPECT_EQ(r.model.elements.find("web")->group, "Backend#2");
        EXPECT_EQ(r.model.elements.find("db")->group, "Backend#3");
    }

    TEST(ImportStatement, ElementsScenariosAndNamedLinesShareOneNameSpaceAcrossFiles)
    {
        Disk disk;
        disk.files["/work/e.draw"] = "model {\n  q = system\n  x = system\n  y = system\n}\n";
        disk.files["/work/s.draw"] = "model {\n  q = scenario { }\n}\n";
        disk.files["/work/l.draw"] = "import \"e.draw\"\nmodel {\n  p = x -> y\n}\n";
        disk.files["/work/p.draw"] = "model {\n  p = system\n}\n";
        const std::string both = "\"q\" is a scenario in s.draw and an element in e.draw; give one "
                                 "of them another name";
        EXPECT_EQ(errors(parse("import \"s.draw\"\nimport \"e.draw\"\n", disk.options())),
            std::vector<std::string> { both });
        EXPECT_EQ(errors(parse("import \"e.draw\"\nimport \"s.draw\"\n", disk.options())),
            std::vector<std::string> { "\"q\" is an element in e.draw and a scenario in s.draw; "
                                       "give one of them another name" });
        EXPECT_EQ(errors(parse("import \"p.draw\"\nimport \"l.draw\"\n", disk.options())),
            std::vector<std::string> { "\"p\" is an element in p.draw and a line in l.draw; give "
                                       "one of them another name" });
        EXPECT_EQ(errors(parse("import \"l.draw\"\nimport \"p.draw\"\n", disk.options())),
            std::vector<std::string> { "\"p\" is a line in l.draw and an element in p.draw; give "
                                       "one of them another name" });

        EXPECT_EQ(
            errors(parse("import \"e.draw\"\nmodel {\n  x2 = scenario { }\n  q = scenario { }\n}\n",
                disk.options())),
            std::vector<std::string> { "Scenario \"q\" has the name of an element in e.draw; give "
                                       "this one another name" });
        EXPECT_EQ(errors(parse("import \"s.draw\"\nmodel {\n  q = system\n}\n", disk.options())),
            std::vector<std::string> {
                "Element \"q\" has the name of a scenario in s.draw; give this one another name" });
        EXPECT_EQ(errors(parse("import \"l.draw\"\nmodel {\n  p = system\n}\n", disk.options())),
            std::vector<std::string> {
                "Element \"p\" has the name of a line in l.draw; give this one another name" });
        EXPECT_EQ(errors(parse("import \"e.draw\"\nmodel {\n  q = x -> y\n}\n", disk.options())),
            std::vector<std::string> {
                "Line \"q\" has the name of an element in e.draw; give this one another name" });
    }

    TEST(ImportStatement, AKindAnImportsOwnImportDeclaresIsReportedOnce)
    {
        Disk disk;
        disk.files["/work/k.draw"] = "kind vip = person {}\n";
        disk.files["/work/a.draw"] = "import \"k.draw\"\nmodel {\n  vip = system\n}\n";
        auto r = parse("import \"a.draw\"\n", disk.options());
        EXPECT_EQ(errors(r).size(), 1u) << ::testing::PrintToString(errors(r));
    }

    TEST(ImportStatement, NothingIsPutIntoAnImportedGroup)
    {
        Disk disk;
        disk.files["/work/a.draw"]
            = "model {\n  group \"Backend\" {\n    api = component\n  }\n}\n";
        const std::string text = "import \"a.draw\"\nmodel {\n  web = component\n}\n";
        auto parsed = parse(text, disk.options());
        ASSERT_TRUE(errors(parsed).empty()) << ::testing::PrintToString(errors(parsed));
        op::MoveElement move;
        move.id = "web";
        move.group = "Backend";
        auto moved = update_source(text, move, &parsed);
        ASSERT_FALSE(moved);
        EXPECT_EQ(moved.error().message,
            "Group \"Backend\" is declared in a.draw: open that file to change it");
        Element added;
        added.id = "db";
        added.kind = "database";
        added.name = "db";
        added.group = "Backend";
        EXPECT_FALSE(update_source(text, op::AddElement { added }, &parsed));
        EXPECT_FALSE(update_source(
            text, op::AddGroup { Group { "Backend/Data", "Data", "Backend" } }, &parsed));
    }

    TEST(ImportStatement, AGroupNumberedInItsFileIsNumberedFromItsLabel)
    {
        Disk disk;
        disk.files["/work/a.draw"] = "model {\n  group \"Backend\" {\n    group \"Api\" {\n      "
                                     "api = component\n    }\n  }\n}\n";
        auto r = parse("import \"a.draw\"\nmodel {\n  group \"Backend\" {\n    group \"Api\" {\n   "
                       "   web = component\n    }\n  }\n}\n",
            disk.options());
        ASSERT_TRUE(errors(r).empty()) << ::testing::PrintToString(errors(r));
        EXPECT_EQ(r.model.elements.find("api")->group, "Backend/Api");
        EXPECT_EQ(r.model.elements.find("web")->group, "Backend#2/Api");
    }

    TEST(ImportStatement, UnnamedLinesInTwoFilesAreNumberedAsInOne)
    {
        Disk disk;
        disk.files["/work/people.draw"] = "model {\n  customer = person\n  shop = system\n}\n";
        disk.files["/work/a.draw"] = "import \"people.draw\"\nmodel {\n  customer -> shop\n}\n";
        disk.files["/work/b.draw"] = "import \"people.draw\"\nmodel {\n  customer -> shop\n}\n";
        auto r = parse("import \"a.draw\"\nimport \"b.draw\"\n", disk.options());
        EXPECT_TRUE(errors(r).empty()) << ::testing::PrintToString(errors(r));
        EXPECT_TRUE(r.model.relationships.contains("customer->shop"));
        EXPECT_TRUE(r.model.relationships.contains("customer->shop#2"));
    }

    TEST(ImportStatement, AKindImportedDirectlyAndThroughAnotherIsReportedOnce)
    {
        Disk disk;
        disk.files["/work/k.draw"] = "kind vip = person {}\n";
        disk.files["/work/a.draw"] = "import \"k.draw\"\nmodel {\n  vip = system\n}\n";
        auto r = parse("import \"k.draw\"\nimport \"a.draw\"\n", disk.options());
        EXPECT_EQ(errors(r).size(), 1u) << ::testing::PrintToString(errors(r));
    }

    TEST(ImportStatement, ImportIsNotACompartmentName)
    {
        auto r = parse("model {\n  a = component {\n    import { \"x\" }\n  }\n}\n");
        EXPECT_FALSE(errors(r).empty());
    }

    TEST(ImportStatement, RemovingAnElementLeavesAnImportedBlockThatNamesIt)
    {
        Disk disk;
        disk.files["/work/styles.draw"] = "style shop { fill \"#eee\" }\n";
        const std::string text = "// shop\nimport \"styles.draw\"\nmodel {\n  shop = system "
                                 "\"Shop\"\n  other = system\n}\n";
        auto parsed = parse(text, disk.options());
        ASSERT_TRUE(errors(parsed).empty()) << ::testing::PrintToString(errors(parsed));
        auto removed = update_source(text, op::RemoveElement { "shop" }, &parsed);
        ASSERT_TRUE(removed) << removed.error().message;
        EXPECT_EQ(removed->source.rfind("// shop\nimport \"styles.draw\"\n", 0), 0u)
            << removed->source;
        EXPECT_EQ(removed->source.find("shop = system"), std::string::npos) << removed->source;

        auto renamed = update_source(text, op::RenameElement { "shop", "store" }, &parsed);
        ASSERT_TRUE(renamed) << renamed.error().message;
        EXPECT_EQ(renamed->source.rfind("// shop\nimport \"styles.draw\"\n", 0), 0u)
            << renamed->source;

        Model model = parsed.model;
        ASSERT_TRUE(apply_in_place(model, op::RemoveElement { "shop" }));
        EXPECT_EQ(model.styles.size(), 1u);
    }

    TEST(ImportStatement, CanvasEditsPlaceImportedItemsButDoNotChangeThem)
    {
        const Disk disk = people_disk();
        const std::string text = "import \"people.draw\"\nmodel {\n  shop = system "
                                 "\"Shop\"\n}\nview v { include * }\n";
        auto parsed = parse(text, disk.options());
        ASSERT_TRUE(errors(parsed).empty()) << ::testing::PrintToString(errors(parsed));

        // Pinned in this file's view.
        auto pin = update_source(text,
            op::AddHint { "v", PinHint { "customer", Placement::Below, "shop" }, std::nullopt },
            &parsed);
        ASSERT_TRUE(pin) << pin.error().message;
        EXPECT_NE(pin->source.find("pin customer below shop"), std::string::npos) << pin->source;
        EXPECT_TRUE(pin->minimal);

        // A new line to it is written here.
        Relationship line;
        line.id = "shop->customer";
        line.source = { "shop" };
        line.target = { "customer" };
        auto connect = update_source(text, op::AddRelationship { line }, &parsed);
        ASSERT_TRUE(connect) << connect.error().message;
        EXPECT_NE(connect->source.find("shop -> customer"), std::string::npos) << connect->source;
        EXPECT_EQ(connect->source.find("Customer"), std::string::npos) << connect->source;

        // Renaming, removing or adding a child to it is refused, naming the file.
        auto rename = update_source(text, op::RenameElement { "customer", "Client" }, &parsed);
        ASSERT_FALSE(rename);
        EXPECT_EQ(rename.error().message,
            "Element \"customer\" is declared in people.draw: open that file to change it");
        EXPECT_FALSE(update_source(text, op::RemoveElement { "bank.api" }, &parsed));
        Element child;
        child.id = "bank.web";
        child.kind = "container";
        child.name = "Web";
        child.parent = "bank";
        EXPECT_FALSE(update_source(text, op::AddElement { child }, &parsed));
        EXPECT_FALSE(update_source(text, op::RemoveStyleRule { 0 }, &parsed));
    }

    TEST(ImportStatement, AnImportedThemeIsRenamedAndRemovedInItsFile)
    {
        Disk disk;
        disk.files["/work/a.draw"] = "theme house {}\ntheme night extends house {}\nmodel {\n}\n";
        const std::string text = "import \"a.draw\"\ntheme ours extends night {} // here\n\n"
                                 "theme ours\n\nmodel {\n  a = person\n}\n";
        auto parsed = parse(text, disk.options());
        ASSERT_TRUE(errors(parsed).empty()) << ::testing::PrintToString(errors(parsed));
        for (const Operation& op : std::vector<Operation> {
                 op::RenameTheme { "house", "home" }, op::RemoveTheme { "house" } }) {
            auto refused = update_source(text, op, &parsed, disk.options());
            ASSERT_FALSE(refused);
            EXPECT_EQ(refused.error().message,
                "Theme \"house\" is declared in a.draw: open that file to change it");
        }
        // The file's own gives way to the imported one it extends.
        auto removed = update_source(text, op::RemoveTheme { "ours" }, &parsed, disk.options());
        ASSERT_TRUE(removed) << removed.error().message;
        EXPECT_TRUE(removed->minimal);
        EXPECT_EQ(
            removed->source, "import \"a.draw\"\n\ntheme night\n\nmodel {\n  a = person\n}\n");
    }

    TEST(ImportStatement, AnImportedKindIsChangedInItsFile)
    {
        Disk disk;
        disk.files["/work/a.draw"] = "kind phase = process {}\nmodel {\n}\n";
        const std::string text = "import \"a.draw\"\nkind late = phase { dashed true } // here\n\n"
                                 "model {\n  a = late\n}\n";
        auto parsed = parse(text, disk.options());
        ASSERT_TRUE(errors(parsed).empty()) << ::testing::PrintToString(errors(parsed));
        KindDef phase;
        phase.name = "phase";
        phase.base = "system";
        for (const Operation& op : std::vector<Operation> { op::RenameKind { "phase", "stage" },
                 op::RemoveKind { "phase" }, op::UpdateKind { phase } }) {
            auto refused = update_source(text, op, &parsed, disk.options());
            ASSERT_FALSE(refused);
            EXPECT_EQ(refused.error().message,
                "Kind \"phase\" is declared in a.draw: open that file to change it");
        }
        // The file's own gives way to the imported one it is built on.
        auto removed = update_source(text, op::RemoveKind { "late" }, &parsed, disk.options());
        ASSERT_TRUE(removed) << removed.error().message;
        EXPECT_TRUE(removed->minimal);
        EXPECT_EQ(removed->source, "import \"a.draw\"\n\nmodel {\n  a = phase\n}\n");
    }

    TEST(ImportStatement, ANewStyleBlockGoesAmongTheFilesOwn)
    {
        const Disk disk = people_disk();
        const std::string text = "import \"people.draw\"\n\nstyle shop { fill \"#eee\" }\n\nmodel "
                                 "{\n  shop = system \"Shop\"\n}\n";
        auto parsed = parse(text, disk.options());
        ASSERT_TRUE(errors(parsed).empty()) << ::testing::PrintToString(errors(parsed));
        StyleRule rule;
        rule.kind = "customer";
        rule.style.set("stroke", "#f00");
        auto added = update_source(text, op::AddStyleRule { rule, std::nullopt }, &parsed);
        ASSERT_TRUE(added) << added.error().message;
        EXPECT_TRUE(added->minimal);
        EXPECT_EQ(added->source,
            "import \"people.draw\"\n\nstyle shop { fill \"#eee\" }\n\nstyle customer {\n  stroke "
            "\"#f00\"\n}\n\nmodel "
            "{\n  shop = system \"Shop\"\n}\n");
    }

    TEST(ImportStatement, ANewStatementGoesAfterTheImports)
    {
        const Disk disk = people_disk();
        const std::string text = "import \"people.draw\"\n\nmodel {\n  shop = system \"Shop\"\n}\n";
        auto parsed = parse(text, disk.options());
        ASSERT_TRUE(errors(parsed).empty()) << ::testing::PrintToString(errors(parsed));
        StyleRule rule;
        rule.kind = "shop";
        rule.style.set("stroke", "#f00");
        auto added = update_source(text, op::AddStyleRule { rule, std::nullopt }, &parsed);
        ASSERT_TRUE(added) << added.error().message;
        EXPECT_TRUE(added->minimal);
        EXPECT_EQ(added->source.rfind("import \"people.draw\"\n\nstyle shop {", 0), 0u)
            << added->source;
    }

    TEST(ImportStatement, ASessionReadsImportsThroughItsHostAndAgainWhenAsked)
    {
        Disk disk = people_disk();
        editor::Session session(
            "import \"people.draw\"\nmodel {\n  shop = system\n  customer -> shop\n}\n");
        EXPECT_FALSE(errors(session.parsed()).empty()); // no reader yet
        session.set_imports("/work/main.draw", disk.reader());
        EXPECT_TRUE(errors(session.parsed()).empty())
            << ::testing::PrintToString(errors(session.parsed()));
        auto svg = session.export_svg("default");
        ASSERT_TRUE(svg) << svg.error().message;
        EXPECT_NE(svg->find("Customer"), std::string::npos);

        // An edit reads them from where they were kept, not from the disk.
        const std::size_t reads = disk.reads.size();
        ASSERT_TRUE(session.apply(op::RenameElement { "shop", "Shop2" }));
        EXPECT_EQ(disk.reads.size(), reads);

        disk.files["/work/people.draw"] = "model {\n  customer = person \"Client\"\n}\n";
        session.reload_imports();
        EXPECT_GT(disk.reads.size(), reads);
        EXPECT_EQ(session.model().elements.find("customer")->name, "Client");
        // An edit keeps reading them.
        auto moved = session.apply(op::RenameElement { "shop", "Store" });
        ASSERT_TRUE(moved) << moved.error().message;
        EXPECT_TRUE(errors(session.parsed()).empty())
            << ::testing::PrintToString(errors(session.parsed()));
    }

    TEST(ImportStatement, ALineDrawnToAnImportedLineIsRefusedAndTheTextStays)
    {
        Disk disk = people_disk();
        std::string& people = disk.files["/work/people.draw"];
        people.insert(people.find("  customer -> bank.api"), "  asks = customer -> bank\n");
        const std::string text
            = "import \"people.draw\"\nmodel {\n  shop = system\n  shop -> bank\n}\n";
        editor::Session session(text);
        session.set_imports("/work/main.draw", disk.reader());
        // With a name or without: the text names only this file's lines at an end.
        for (const auto& [line, shown] :
            { std::pair { "asks", "\"asks\"" }, { "customer->bank.api", "\"pays\"" } }) {
            const Endpoint to { { }, line };
            for (const std::string& why :
                { session.connect(Endpoint { "shop" }, to).error().message,
                    session.reconnect("shop->bank", editor::End::Target, to).error().message }) {
                EXPECT_TRUE(test::contains(why, "A line ends only on a line of its own file"))
                    << why;
                EXPECT_TRUE(test::contains(why, shown)) << why;
                EXPECT_TRUE(test::contains(why, "is declared in people.draw")) << why;
            }
        }
        EXPECT_EQ(session.source(), text);
    }

    TEST(ImportStatement, AnImportedLineThatAViewWouldMisreadIsNotRouted)
    {
        Disk disk;
        disk.files["/work/calls.draw"] = R"(model {
  a = container {
    enrol = process
    x = process
  }
  b = container
  enrol = a -> b
  a.x -> enrol "says"
}
)";
        // In a view of `a` the name `enrol` is the element's, and an import's line takes no name.
        const std::string text = "import \"calls.draw\"\nview v of a {\n  include *\n  include b\n"
                                 "  layout fixed\n}\n";
        editor::Session session(text);
        session.set_imports("/work/main.draw", disk.reader());
        ASSERT_TRUE(errors(session.parsed()).empty())
            << ::testing::PrintToString(errors(session.parsed()));
        for (const auto& result : { session.reroute("v", "a.x->enrol", { { 300, 200 } }),
                 session.set_connector("v", "a.x->enrol", "K") }) {
            ASSERT_FALSE(result.ok());
            EXPECT_EQ(result.error().message,
                "This line needs a name to be routed or connected in view \"v\", where \"enrol\", "
                "which it ends on, is the element \"a.enrol\"; the line is declared in calls.draw: "
                "open that file to change it");
        }
        EXPECT_EQ(session.source(), text);
    }

    TEST(ImportStatement, TypingReadsImportsOnceAndAgainWhenTheyMayHaveChanged)
    {
        Disk disk;
        disk.files["/work/p.draw"] = "import \"uml\"\nmodel {\n  c = system \"Old\"\n}\n";
        disk.files["/work/a.draw"] = "import \"gone.draw\"\nmodel {\n  a = system\n}\n";
        editor::Session session("import \"p.draw\"\nmodel {\n  s = system\n}\n");
        int asked = 0;
        session.set_parse_options([&](const Model&) -> std::optional<ParseOptions> {
            ++asked;
            return std::nullopt;
        });
        session.set_imports("/work/main.draw", disk.reader());
        const std::size_t reads = disk.reads.size();
        const int asks = asked;
        for (int i = 0; i < 10; ++i) {
            session.set_source(
                "import \"p.draw\"\nmodel {\n  s = system \"S" + std::to_string(i) + "\"\n}\n");
        }
        EXPECT_EQ(disk.reads.size(), reads);
        EXPECT_EQ(asked, asks); // the import's own library imports too
        ASSERT_TRUE(session.apply(op::RenameElement { "s", "Shop" }));
        EXPECT_EQ(disk.reads.size(), reads);
        EXPECT_EQ(asked, asks);

        // Taken out, changed on disk, put back: read again.
        session.set_source("model {\n  s = system\n}\n");
        disk.files["/work/p.draw"] = "import \"uml\"\nmodel {\n  c = system \"New\"\n}\n";
        session.set_source("import \"p.draw\"\nmodel {\n  s = system\n}\n");
        EXPECT_EQ(session.model().elements.find("c")->name, "New");

        // A file whose own import could not be read is read again: it may be there now.
        session.set_source("import \"a.draw\"\n");
        EXPECT_FALSE(errors(session.parsed()).empty());
        disk.files["/work/gone.draw"] = "model {\n  g = system\n}\n";
        session.set_source("import \"a.draw\"\n\n");
        EXPECT_TRUE(errors(session.parsed()).empty())
            << ::testing::PrintToString(errors(session.parsed()));

        // Also when the file is reached a second time, through another import.
        disk.files["/work/b.draw"] = "import \"c.draw\"\n";
        disk.files["/work/c.draw"] = "import \"d.draw\"\n";
        session.set_source("import \"c.draw\"\nimport \"b.draw\"\n");
        EXPECT_FALSE(errors(session.parsed()).empty());
        disk.files["/work/d.draw"] = "model {\n  d = system\n}\n";
        session.set_source("import \"c.draw\"\nimport \"b.draw\"\n\n");
        EXPECT_TRUE(errors(session.parsed()).empty())
            << ::testing::PrintToString(errors(session.parsed()));
    }

} // namespace
} // namespace import_test
