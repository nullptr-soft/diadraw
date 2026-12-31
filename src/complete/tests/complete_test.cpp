// The completion engine: what fits where the cursor is (`|` in each case), what an item replaces,
// and in which order.

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iterator>

#include "diadraw/base/text.hpp"
#include "diadraw/complete/complete.hpp"
#include "diadraw/dsl/keywords.hpp"
#include "diadraw/dsl/syntax.hpp"
#include "diadraw/library/builtin.hpp"
#include "helpers.hpp"

namespace complete_test {

using namespace dd;

namespace {

    struct Marked {
        std::string text;
        std::size_t cursor = 0;
    };

    /// The text with its `|` taken out, and where it was.
    Marked mark(std::string_view marked)
    {
        const auto at = marked.find('|');
        EXPECT_NE(at, std::string_view::npos) << marked;
        return { std::string(marked.substr(0, at)) + std::string(marked.substr(at + 1)), at };
    }

    /// The document's built-in libraries, as an editor resolves them.
    complete::Libraries libraries_of(const std::string& text)
    {
        const auto parsed = dsl::parse(text);
        return complete::Libraries(
            library::resolve_uses(parsed.model.libraries.value_or(std::vector<LibraryUse> { }),
                { library::builtin_source() })
                .set);
    }

    complete::Result run(std::string_view marked, bool with_libraries = false)
    {
        const Marked m = mark(marked);
        if (!with_libraries) {
            return complete::complete(m.text, m.cursor);
        }
        const auto libs = libraries_of(m.text);
        return complete::complete(m.text, m.cursor, &libs);
    }

    std::vector<std::string> labels(std::string_view marked, bool with_libraries = false)
    {
        std::vector<std::string> out;
        for (const auto& item : run(marked, with_libraries).items) {
            out.push_back(item.label);
        }
        return out;
    }

    bool has(const std::vector<std::string>& labels, std::string_view label)
    {
        return std::ranges::find(labels, label) != labels.end();
    }

    std::string replaced(std::string_view marked, bool with_libraries = false)
    {
        const Marked m = mark(marked);
        const auto r = run(marked, with_libraries);
        return m.text.substr(r.replace.from, r.replace.to - r.replace.from);
    }

    const char* const kShop = R"(model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
    api = container "API"
    web -> api
  }
  customer -> shop.web
}
)";

    TEST(Complete, ReplacesTheWholeWordTheCursorIsIn)
    {
        EXPECT_EQ(replaced("import \"uml\"\nmodel {\n  a = uml:cl|ass\n}\n"), "uml:class");
        EXPECT_EQ(replaced("model {\n  a = process\n  b = process\n  a -> b|\n}\n"), "b");
        EXPECT_EQ(replaced(std::string(kShop) + "view v {\n  include shop.w|\n}\n"), "shop.w");
        EXPECT_EQ(replaced("model {\n  a = |\n}\n"), "");
    }

    TEST(Complete, FiltersByWhatIsTypedBeforeTheCursor)
    {
        const auto items = labels("model {\n  a = cont|\n}\n");
        ASSERT_FALSE(items.empty());
        EXPECT_EQ(items.front(), "container");
        EXPECT_FALSE(has(items, "person"));
    }

    TEST(Complete, RanksAPrefixBeforeAPartAndAPartBeforeLettersInOrder)
    {
        // `map` has the letters but not at the start of a part: no match.
        const auto r = run("model {\n  map = process\n  a_p = process\n  shop_api = process\n  api "
                           "= process\n  x -> ap|\n}\n");
        std::vector<std::string> got;
        for (const auto& i : r.items) {
            got.push_back(i.label);
        }
        EXPECT_EQ(got, (std::vector<std::string> { "api", "shop_api", "a_p" }));
        // The matched characters, for drawing them in bold.
        ASSERT_EQ(r.items[1].matched.size(), 1u);
        EXPECT_EQ(r.items[1].matched[0], (dsl::Span { 5, 7 }));
        EXPECT_EQ(r.items[2].matched, (std::vector<dsl::Span> { { 0, 1 }, { 2, 3 } }));
    }

    TEST(Complete, MatchesAPartOfACamelCaseKey)
    {
        const auto r = run("style relationship {\n  Ar|\n}\n");
        std::vector<std::string> got;
        for (const auto& i : r.items) {
            got.push_back(i.label);
        }
        EXPECT_EQ(got, (std::vector<std::string> { "endArrow", "startArrow" }));
    }

    TEST(Complete, OffersTheLanguagesStatementsFromTheParsersOwnLists)
    {
        const auto top = labels("|");
        for (auto k : dsl::kTopLevelKeywords) {
            EXPECT_TRUE(has(top, k)) << k;
        }
        for (auto k : dsl::kOldTopLevelKeywords) {
            EXPECT_FALSE(has(top, k)) << k;
        }
        const auto view = labels(std::string(kShop) + "view v {\n  |\n}\n");
        for (auto k : dsl::kViewKeywords) {
            EXPECT_EQ(has(view, k), k != "autonumber") << k;
        }
        // `autonumber` numbers a scenario's messages: its view only.
        const auto sequence = labels("model {\n  a = person\n  buy = scenario {\n    a -> a\n  "
                                     "}\n}\nview v of buy {\n  |\n}\n");
        EXPECT_TRUE(has(sequence, "autonumber"));
        const auto steps = labels("model {\n  a = person\n  buy = scenario {\n    |\n  }\n}\n");
        for (auto k : dsl::kStepKeywords) {
            EXPECT_TRUE(has(steps, k)) << k;
        }
        for (auto k : kFrameKindNames) {
            EXPECT_TRUE(has(steps, k)) << k;
        }
        EXPECT_TRUE(has(steps, "a"));
    }

    /// The first node of `type` in `n`, depth first.
    const dsl::Node* find_node(const dsl::Node& n, dsl::NodeType type)
    {
        if (n.type == type) {
            return &n;
        }
        for (const auto& c : n.children) {
            if (const auto* found = find_node(c, type)) {
                return found;
            }
        }
        return nullptr;
    }

    TEST(Complete, TheParserReadsEveryStepKeywordAsItsStep)
    {
        // The step words completion offers are the ones the parser picks a step by: each starts a
        // step that is no message, even with a name after it.
        for (auto k : dsl::kStepKeywords) {
            const std::string text
                = "model {\n  a = person\n  s = scenario {\n    " + std::string(k) + " a\n  }\n}\n";
            const auto tree = dsl::parse_syntax(text);
            const auto* steps = find_node(tree.root, dsl::NodeType::SeqBody);
            ASSERT_NE(steps, nullptr) << k;
            const dsl::Node* step = nullptr;
            for (const auto& c : steps->children) {
                if (c.type != dsl::NodeType::Punct) {
                    step = step ? step : &c;
                }
            }
            ASSERT_NE(step, nullptr) << k;
            EXPECT_NE(step->type, dsl::NodeType::Message) << k;
        }
    }

    TEST(Complete, NeverOffersALookOnADeclaration)
    {
        const auto clauses = labels("model {\n  a = container \"A\" |\n}\n");
        EXPECT_TRUE(has(clauses, "classifier"));
        EXPECT_TRUE(has(clauses, "tag"));
        EXPECT_FALSE(has(clauses, "shape"));
        EXPECT_FALSE(has(clauses, "style"));
        const auto line = labels("model {\n  a = process\n  b = process\n  a -> b \"x\" |\n}\n");
        EXPECT_TRUE(has(line, "source"));
        EXPECT_FALSE(has(line, "style"));
        EXPECT_FALSE(has(line, "on"));
    }

    TEST(Complete, NamesElementsAsTheCursorsScopeReadsThem)
    {
        // Inside shop, its children by their own names.
        const std::string inside = R"(model {
  customer = person
  shop = system {
    web = container
    api = container
    web -> |
  }
}
)";
        const auto in_shop = labels(inside);
        EXPECT_TRUE(has(in_shop, "api"));
        EXPECT_TRUE(has(in_shop, "customer"));
        EXPECT_FALSE(has(in_shop, "shop.api"));
        // Nearer names first.
        EXPECT_LT(std::ranges::find(in_shop, "api") - in_shop.begin(),
            std::ranges::find(in_shop, "shop") - in_shop.begin());
        // Outside, by their paths.
        const auto outside = labels(std::string(kShop) + "view v {\n  include |\n}\n");
        EXPECT_TRUE(has(outside, "shop.api"));
        EXPECT_FALSE(has(outside, "api"));
        // In a view of shop, as the view's selectors resolve.
        const auto scoped = labels(std::string(kShop) + "view v of shop {\n  include |\n}\n");
        EXPECT_TRUE(has(scoped, "api"));
        // After a path's dot, that element's children, written with the path.
        const auto children = labels(std::string(kShop) + "view v {\n  include shop.|\n}\n");
        EXPECT_EQ(children, (std::vector<std::string> { "shop.web", "shop.api" }));
    }

    TEST(Complete, CompletesLibraryNamesInTheColonSpelling)
    {
        const std::string head = "import \"uml\"\nmodel {\n  a = ";
        const auto all = labels(head + "|\n}\n", true);
        EXPECT_TRUE(has(all, "uml:class"));
        EXPECT_TRUE(has(all, "container"));
        // After the alias and its colon, that library's kinds only.
        const auto uml = labels(head + "uml:|\n}\n", true);
        ASSERT_FALSE(uml.empty());
        EXPECT_TRUE(
            std::ranges::all_of(uml, [](const std::string& l) { return l.starts_with("uml:"); }));
        // The member's name alone finds it.
        EXPECT_TRUE(has(labels(head + "clas|\n}\n", true), "uml:class"));
        // The old dotted spelling is read as the colon, and the item replaces it.
        const auto old = run(head + "uml.clas|\n}\n", true);
        ASSERT_FALSE(old.items.empty());
        EXPECT_EQ(old.items.front().label, "uml:class");
        EXPECT_EQ(replaced(head + "uml.clas|\n}\n", true), "uml.clas");
        // A relationship's kind, a theme and a notation likewise.
        const std::string lines
            = "import \"uml\"\nmodel {\n  a = uml:class\n  b = uml:class\n  a -[uml:|\n}\n";
        EXPECT_TRUE(has(labels(lines, true), "uml:inherits"));
        EXPECT_TRUE(has(
            labels("import \"er\"\nmodel {\n}\nview v {\n  notation er:|\n}\n", true), "er:chen"));
    }

    TEST(Complete, WorksInTextThatDoesNotParse)
    {
        // An unreadable line above, a block left open, and the rest of the file after the cursor.
        const auto algorithms
            = labels(std::string(kShop) + "view v {\n  includ shop\n  layout |\n  pin x\n");
        EXPECT_TRUE(has(algorithms, "layered"));
        const auto directions
            = labels(std::string(kShop) + "view v {\n  layout layered direction |\n}\n");
        EXPECT_EQ(directions, (std::vector<std::string> { "down", "left", "right", "up" }));
        // A kind whose `=` comes before anything else on its line.
        EXPECT_TRUE(has(labels("model {\n  a = |"), "person"));
    }

    TEST(Complete, CompletesAContainersLayout)
    {
        const std::string view = std::string(kShop) + "view v {\n  ";
        EXPECT_TRUE(has(labels(view + "layout |\n}\n"), "of"));
        EXPECT_TRUE(has(labels(view + "layout of |\n}\n"), "shop"));
        EXPECT_EQ(
            labels(view + "layout of shop |\n}\n"), (std::vector<std::string> { "direction" }));
        EXPECT_EQ(labels(view + "layout of shop direction |\n}\n"),
            (std::vector<std::string> { "down", "left", "right", "up" }));
        // A view's layout without an algorithm: the view's default.
        EXPECT_TRUE(has(labels(view + "layout |\n}\n"), "direction"));
        EXPECT_TRUE(has(labels(view + "layout |\n}\n"), "spacing"));
        EXPECT_EQ(labels(view + "layout direction |\n}\n"),
            (std::vector<std::string> { "down", "left", "right", "up" }));
        EXPECT_TRUE(has(labels(view + "layout direction right |\n}\n"), "spacing"));
        EXPECT_FALSE(has(labels(view + "layout sequence |\n}\n"), "direction"));
    }

    TEST(Complete, CompletesAViewsHints)
    {
        const std::string view = std::string(kShop) + "view v {\n  ";
        // After the first element, a placement, or more elements and then `first` or `last`.
        EXPECT_EQ(labels(view + "pin shop.web |\n}\n"),
            (std::vector<std::string> { "customer", "shop", "shop.web", "shop.api", "above", "at",
                "below", "left of", "right of", "person", "system", "container", "first",
                "last" }));
        const auto listed = labels(view + "pin shop.web shop.api |\n}\n");
        EXPECT_TRUE(has(listed, "first") && has(listed, "last") && has(listed, "customer"));
        EXPECT_FALSE(has(listed, "below"));
        // A selector: `tag`, then only the end of the flow; in an `align`, the axis after one.
        EXPECT_TRUE(has(labels(view + "pin |\n}\n"), "tag"));
        const auto tagged = labels(view + "pin tag \"x\" |\n}\n");
        EXPECT_TRUE(has(tagged, "first") && has(tagged, "last"));
        EXPECT_FALSE(has(tagged, "below"));
        EXPECT_TRUE(has(labels(view + "align |\n}\n"), "tag"));
        EXPECT_TRUE(has(labels(view + "align tag \"x\" |\n}\n"), "vertically"));
        EXPECT_FALSE(has(labels(view + "order |\n}\n"), "tag"));
        // The kinds the elements have, and `tag` after one; not after an element's name, which
        // would read as a kind.
        EXPECT_TRUE(has(labels(view + "align |\n}\n"), "container"));
        EXPECT_TRUE(has(labels(view + "align container |\n}\n"), "tag"));
        EXPECT_FALSE(has(labels(view + "align shop.web |\n}\n"), "tag"));
        EXPECT_EQ(labels(view + "pin container |\n}\n"), (std::vector<std::string> { "tag" }));
        EXPECT_EQ(
            labels(view + "align shop.web container |\n}\n"), (std::vector<std::string> { "tag" }));
        EXPECT_TRUE(labels(view + "pin shop.web last |\n}\n").empty());
        EXPECT_TRUE(has(labels(view + "pin shop.web below |\n}\n"), "shop.api"));
        EXPECT_TRUE(has(labels(view + "align shop.web shop.api |\n}\n"), "horizontally"));
        EXPECT_FALSE(has(labels(view + "align shop.web |\n}\n"), "horizontally"));
        EXPECT_TRUE(has(labels(view + "note \"n\" left |\n}\n"), "of"));
        // A size, after any place of a note and without one.
        for (const char* line : { "note \"n\" |", "note \"n\" below shop.web |",
                 "text \"t\" at 1, 2 |", "legend |", "legend key |", "box \"b\" at 1, 2 |" }) {
            EXPECT_TRUE(has(labels(view + line + "\n}\n"), "size")) << line;
        }
        for (const char* line :
            { "note |", "box \"b\" |", "box \"b\" around shop.web |", "legend size |" }) {
            EXPECT_FALSE(has(labels(view + line + "\n}\n"), "size")) << line;
        }
    }

    TEST(Complete, CompletesStyleKeysTheirValuesAndShapes)
    {
        EXPECT_TRUE(has(labels("style container {\n  shape |\n}\n"), "cylinder"));
        EXPECT_TRUE(has(labels("style relationship {\n  endArrow |\n}\n"), "diamond"));
        EXPECT_TRUE(has(labels("kind db = container {\n  shape |\n}\n"), "cylinder"));
        const auto keys = labels("style container {\n  |\n}\n");
        EXPECT_TRUE(has(keys, "shape"));
        EXPECT_TRUE(has(keys, "fill"));
        // A theme's rule colours what the document draws: no shape there.
        const auto theme = labels("theme brand {\n  style container {\n    |\n  }\n}\n");
        EXPECT_TRUE(has(theme, "fill"));
        EXPECT_FALSE(has(theme, "shape"));
        EXPECT_TRUE(has(labels("theme |\n"), "dark"));
    }

    TEST(Complete, CompletesTheWebsColourNamesForAColourKey)
    {
        const auto fills = run("style container {\n  fill fores|\n}\n").items;
        const auto forest = std::ranges::find(fills, "forestgreen", &complete::Item::label);
        ASSERT_NE(forest, fills.end());
        EXPECT_EQ(forest->detail, "#228b22");
        EXPECT_EQ(forest->kind, complete::ItemKind::Value);
        EXPECT_TRUE(has(labels("style relationship {\n  stroke |\n}\n"), "aliceblue"));
        EXPECT_TRUE(has(labels("style container {\n  fontColor |\n}\n"), "none"));
        EXPECT_TRUE(has(labels("theme brand {\n  background |\n}\n"), "midnightblue"));
        EXPECT_FALSE(has(labels("style container {\n  fontSize |\n}\n"), "aliceblue"));
    }

    TEST(Complete, CompletesInAStringOnlyWhereItsWordsAreKnown)
    {
        const complete::Libraries libs(
            library::LibrarySet { }, { { "uml", "1.2.0", std::string("UML") } });
        const Marked use = mark("import \"u|\"\n");
        const auto r = complete::complete(use.text, use.cursor, &libs);
        ASSERT_EQ(r.items.size(), 1u);
        EXPECT_EQ(r.items[0].insert, "uml\""); // over the closing quote
        EXPECT_EQ(use.text.substr(r.replace.from, r.replace.to - r.replace.from), "u\"");
        // A tag: the tags the document uses, then the predefined styles of its theme.
        const auto tags
            = labels("model {\n  a = process tag \"billing\"\n  b = process tag \"|\n}\n");
        EXPECT_EQ(tags,
            (std::vector<std::string> { "billing", "grey", "red", "orange", "yellow", "green",
                "teal", "blue", "purple", "pink" }));
        // Where a tag picks items, only the tags they have; on a line, only looks for lines.
        EXPECT_EQ(
            labels("model {\n  a = process tag \"billing\"\n}\nview v {\n  include tag \"|\n}\n"),
            (std::vector<std::string> { "billing" }));
        const std::string themed = "theme brand extends default {\n  style tag \"critical\" { "
                                   "strokeWidth 3 }\n}\ntheme brand\nmodel {\n"
                                   "  a = process\n  b = process\n";
        EXPECT_TRUE(has(labels(themed + "  c = process tag \"|\n}\n"), "critical"));
        const auto on_line = labels(themed + "  a -> b tag \"|\n}\n");
        // An element may be named as a statement is.
        EXPECT_TRUE(has(labels(themed + "  pin = process tag \"|\n}\n"), "critical"));
        EXPECT_TRUE(has(labels(themed + "  include = process tag \"|\n}\n"), "critical"));
        EXPECT_EQ(labels(themed + "  align -> b tag \"|\n}\n"), on_line);
        EXPECT_FALSE(has(on_line, "critical"));
        EXPECT_TRUE(has(on_line, "blue"));
        EXPECT_FALSE(has(labels(themed + "}\nstyle relationship uses tag \"|\"\n"), "critical"));
        EXPECT_TRUE(has(labels(themed + "}\nstyle tag \"|\"\n"), "critical"));
        EXPECT_FALSE(has(labels(themed + "}\nview v {\n  include container tag \"|\n}\n"), "blue"));
        EXPECT_FALSE(has(labels(themed + "}\nview v { include tag \"|\" }\n"), "blue"));
        const std::string one_line
            = "theme brand extends default {\n  style tag \"critical\" { strokeWidth 3 }\n}\n"
              "theme brand\ntheme other { style relationship tag \"|\" }\n";
        EXPECT_FALSE(has(labels(one_line), "critical"));
        EXPECT_TRUE(has(labels(one_line), "blue"));
        // A label: nothing.
        EXPECT_TRUE(labels("model {\n  a = process \"Bil|\"\n}\n").empty());
    }

    TEST(Complete, WritesALibraryOnDiskWithItsMajorVersion)
    {
        const complete::Libraries libs(library::LibrarySet { },
            { { "team-shapes", "2.1.3", std::nullopt }, { "loose", "", std::nullopt } });
        auto inserts = [&](std::string_view marked) {
            const Marked m = mark(marked);
            std::vector<std::string> out;
            for (const auto& item : complete::complete(m.text, m.cursor, &libs).items) {
                out.push_back(item.insert);
            }
            return out;
        };
        EXPECT_TRUE(has(inserts("import \"team|\"\n"), "team-shapes@^2\""));
        // No version known: no range.
        EXPECT_TRUE(has(inserts("import \"loo|\"\n"), "loose\""));
    }

    TEST(Complete, OffersAsAfterALibrarysImportAndNotAfterAFiles)
    {
        EXPECT_TRUE(has(labels("import \"uml\" |\n"), "as"));
        EXPECT_FALSE(has(labels("import \"people.draw\" |\n"), "as"));
    }

    TEST(Complete, OffersNothingRightAfterAStringsClosingQuote)
    {
        // The language reads a clause written against the quote, but nobody writes one there. A
        // line often ends at the quote, and a list there would take the Enter that ends it.
        EXPECT_TRUE(labels("model {\n  a = system \"A\"|\n}\n").empty());
        EXPECT_TRUE(has(labels("model {\n  a = system \"A\" |\n}\n"), "description"));
        EXPECT_TRUE(
            labels("model {\n  a = system \"A\" description \"Sells books\"|\n}\n").empty());
        // Nor a word written against the quote, nor after a block string's.
        EXPECT_TRUE(labels("model {\n  a = system \"A\"de|\n}\n").empty());
        EXPECT_TRUE(
            labels("model {\n  a = system \"A\" description \"\"\"\n    Sells\n    \"\"\"|\n}\n")
                .empty());
        EXPECT_TRUE(labels("import \"uml\"|\n").empty());
        EXPECT_TRUE(labels("model {\n  a = process tag \"billing\"|\n}\n").empty());
        // An opening quote still opens its list, also with its closing quote after the cursor.
        EXPECT_TRUE(
            has(labels("model {\n  a = process tag \"billing\"\n  b = process tag \"|\"\n}\n"),
                "billing"));
    }

    TEST(Complete, LeavesOutTheTagBeingWritten)
    {
        // An editor that closes the quote makes `tag ""` of the first one, and the model then holds
        // the tag between the quotes, empty or half typed: not one the document uses.
        EXPECT_EQ(labels("model {\n  a = process tag \"billing\"\n  b = process tag \"|\"\n}\n"),
            (std::vector<std::string> { "billing", "grey", "red", "orange", "yellow", "green",
                "teal", "blue", "purple", "pink" }));
        const auto half
            = labels("model {\n  a = process tag \"billing\"\n  b = process tag \"b|\"\n}\n");
        EXPECT_TRUE(has(half, "billing"));
        EXPECT_FALSE(has(half, "b"));
        EXPECT_FALSE(has(labels("model {\n  a = process\n  a -> a tag \"b|\"\n}\n"), "b"));
        // A tag another item has too is one the document uses: another element, another line, the
        // container of the element at the cursor.
        EXPECT_TRUE(
            has(labels("model {\n  a = process tag \"b\"\n  c = process tag \"b|\"\n}\n"), "b"));
        EXPECT_TRUE(has(labels("model {\n  a = process\n  c = process\n  a -> c tag \"b\"\n"
                               "  c -> a tag \"b|\"\n}\n"),
            "b"));
        EXPECT_TRUE(
            has(labels("model {\n  a = system tag \"b\" {\n    c = container tag \"b|\"\n  }\n}\n"),
                "b"));
        // And where the model does not hold the line at the cursor (its end is unknown), every use
        // is another item's.
        EXPECT_TRUE(
            has(labels("model {\n  a = process tag \"b\"\n  a -> nowhere tag \"b|\"\n}\n"), "b"));
        // What the item has already is not offered again, as a tag or as a predefined style,
        // whoever else has it.
        EXPECT_FALSE(
            has(labels("model {\n  a = process tag \"billing\" tag \"b|\"\n}\n"), "billing"));
        EXPECT_FALSE(has(labels("model {\n  c = process tag \"billing\"\n"
                                "  a = process tag \"billing\" tag \"b|\"\n}\n"),
            "billing"));
        EXPECT_FALSE(has(labels("model {\n  a = process tag \"blue\" tag \"b|\"\n}\n"), "blue"));
        // A string with no closing quote is no clause yet, so the model holds no item for it:
        // every use counts, the item's own too.
        EXPECT_TRUE(has(labels("model {\n  a = process tag \"billing\" tag \"b|\n}\n"), "billing"));
        // In a selector (`include tag`, `style tag`) no item's tag is being written: every tag in
        // use is offered.
        EXPECT_TRUE(
            has(labels("model {\n  a = process tag \"b\"\n}\nview v {\n  include tag \"b|\"\n}\n"),
                "b"));
        EXPECT_TRUE(
            has(labels("model {\n  a = process tag \"b\"\n}\nstyle tag \"b|\" { }\n"), "b"));
    }

    TEST(Complete, LeavesOutAnOlderSpellingOfTheTagBeingWritten)
    {
        // With the parse of an older text, the item's tag in the model is what the string read
        // then (here before a Backspace): the item's own, so not offered either.
        const std::string old
            = "model {\n  a = process tag \"bill\"\n  c = process tag \"billing\"\n}\n";
        const auto parsed = dsl::parse(old);
        const std::size_t caret = old.find("bill\"") + 3;
        std::string text = old;
        text.erase(caret, 1); // `tag "bil"`
        const auto result = complete::complete_reading(text, caret, parsed, old);
        ASSERT_TRUE(result.has_value()); // read from the older parse, not parsed again
        const auto offered = [&](std::string_view label) {
            return std::ranges::any_of(
                result->items, [&](const auto& i) { return i.label == label; });
        };
        EXPECT_TRUE(offered("billing"));
        EXPECT_FALSE(offered("bill"));
    }

    TEST(Complete, WritesTheAliasTheAppsGiveALibrary)
    {
        const complete::Libraries libs(library::LibrarySet { },
            { { "flowchart", "1.0.0", std::nullopt }, { "uml", "1.2.0", std::nullopt } });
        auto inserts = [&](std::string_view marked) {
            const Marked m = mark(marked);
            std::vector<std::string> out;
            for (const auto& item : complete::complete(m.text, m.cursor, &libs).items) {
                out.push_back(item.insert);
            }
            return out;
        };
        // `flowchart` takes `fc`, as the docs and the apps' Add write it; `uml` its own name.
        EXPECT_TRUE(has(inserts("import \"f|\n"), "flowchart\" as fc"));
        EXPECT_TRUE(has(inserts("import \"u|\"\n"), "uml\""));
        // An `as` written already stays.
        EXPECT_TRUE(has(inserts("import \"f|\" as flow\n"), "flowchart\""));
        // A name the document has is not taken: the next alias is.
        EXPECT_TRUE(
            has(inserts("model {\n  fc = process\n}\nimport \"f|\n"), "flowchart\" as fc2"));
        // The `import` being written takes nothing from itself: no `as uml2` for the first one.
        EXPECT_TRUE(has(inserts("import \"uml|\"\n"), "uml\""));
        EXPECT_TRUE(has(inserts("import \"flowchart|\"\n"), "flowchart\" as fc"));
        // Kinds written under the library's own name keep it: no alias that would make them
        // unknown.
        EXPECT_TRUE(has(inserts("import \"flowchart|\"\nmodel {\n  a = flowchart:process\n}\n"),
            "flowchart\""));
        EXPECT_TRUE(has(
            inserts("import \"flowchart|\"\nkind step = flowchart:process {\n}\n"), "flowchart\""));
        EXPECT_TRUE(
            has(inserts("import \"flowchart|\"\nstyle flowchart:process {\n  fill \"red\"\n}\n"),
                "flowchart\""));
    }

    TEST(Complete, OffersSideOnlyWherePortsAreStyled)
    {
        const std::string doc = "model {\n  s = system {\n    p = port\n  }\n}\n";
        EXPECT_TRUE(has(labels(doc + "style port {\n  |\n}\n"), "side"));
        EXPECT_TRUE(has(labels(doc + "style s.p {\n  |\n}\n"), "side"));
        EXPECT_TRUE(has(labels(doc + "style * {\n  |\n}\n"), "side"));
        EXPECT_FALSE(has(labels(doc + "style system {\n  |\n}\n"), "side"));
        EXPECT_FALSE(has(labels(doc + "style s {\n  |\n}\n"), "side"));
        EXPECT_TRUE(has(labels("kind plug = port {\n  |\n}\n"), "side"));
        EXPECT_FALSE(has(labels("kind db = container {\n  |\n}\n"), "side"));
    }

    TEST(Complete, OffersLabelAtWithTheWordsOfWhatTheBlockStyles)
    {
        const std::string doc = "model {\n  s = system {\n    p = port\n  }\n  t = system\n  "
                                "calls = s -> t\n}\n";
        EXPECT_TRUE(has(labels(doc + "style s.p {\n  |\n}\n"), "labelAt"));
        EXPECT_TRUE(has(labels(doc + "style calls {\n  |\n}\n"), "labelAt"));
        EXPECT_TRUE(has(labels(doc + "style relationship {\n  |\n}\n"), "labelAt"));
        EXPECT_FALSE(has(labels(doc + "style system {\n  |\n}\n"), "labelAt"));
        EXPECT_TRUE(has(labels("kind plug = port {\n  |\n}\n"), "labelAt"));
        EXPECT_FALSE(has(labels("kind db = container {\n  |\n}\n"), "labelAt"));
        EXPECT_FALSE(has(labels("kind calls = relationship {\n  |\n}\n"), "labelAt"));
        // A theme does not place labels.
        EXPECT_FALSE(has(labels("theme t {\n  style port {\n    |\n  }\n}\n"), "labelAt"));
        EXPECT_FALSE(has(labels("theme t {\n  style relationship {\n    |\n  }\n}\n"), "labelAt"));
        EXPECT_EQ(labels(doc + "style calls {\n  labelAt |\n}\n"),
            (std::vector<std::string> { "start", "middle", "end" }));
        EXPECT_EQ(labels(doc + "style s.p {\n  labelAt |\n}\n"),
            (std::vector<std::string> { "inside", "outside" }));
        // A number is typed after a comma.
        EXPECT_TRUE(labels(doc + "style calls {\n  labelOffset 0, |\n}\n").empty());
    }

    TEST(Complete, NamesTheParticipantsAStepTakes)
    {
        const std::string doc = "model {\n  user = person\n  web = system\n  s = scenario {\n";
        for (const char* step : { "activate |", "deactivate |", "destroy |", "user -> new |",
                 "note \"n\" over |", "note \"n\" over user |", "note \"n\" left of |",
                 "ref \"r\" over user |", "continuation \"c\" over |", "invariant \"i\" over |" }) {
            EXPECT_TRUE(has(labels(doc + "    " + step + "\n  }\n}\n"), "web")) << step;
        }
        const auto target = labels(doc + "    user -> |\n  }\n}\n");
        EXPECT_TRUE(has(target, "web"));
        EXPECT_TRUE(has(target, "lost"));
        EXPECT_TRUE(has(target, "new"));
        EXPECT_TRUE(has(labels(doc + "    |\n  }\n}\n"), "found"));
        // A message has a participant at one end at least.
        EXPECT_FALSE(has(labels(doc + "    found -> |\n  }\n}\n"), "lost"));
        // `new` creates neither the sender nor a participant that took part above.
        const std::string three
            = "model {\n  user = person\n  web = system\n  db = system\n  s = scenario {\n";
        const auto created = labels(three + "    user -> web\n    web -> new |\n  }\n}\n");
        EXPECT_EQ(created, (std::vector<std::string> { "db" }));
        // Steps above the few the engine parses again count too.
        EXPECT_EQ(labels(three
                      + "    user -> web\n    web -> user\n    user -> web\n    web -> user\n    "
                        "web -> new |\n  }\n}\n"),
            (std::vector<std::string> { "db" }));
        EXPECT_EQ(labels(three
                      + "    user -> web\n    web -> user\n    user -> web\n    alt \"ok\" {\n     "
                        " web -> new |\n    }\n  }\n}\n"),
            (std::vector<std::string> { "db" }));
        // Inside a frame or its other branch, the steps around it count too.
        EXPECT_EQ(labels(three
                      + "    user -> web\n    alt \"ok\" {\n      web -> new |\n    }\n  }\n}\n"),
            (std::vector<std::string> { "db" }));
        EXPECT_EQ(labels(three
                      + "    alt \"ok\" {\n      user -> web\n    } else \"no\" {\n      web -> "
                        "new |\n    }\n  }\n}\n"),
            (std::vector<std::string> { "db" }));
    }

    TEST(Complete, OffersANamedLineAsAStyleSelector)
    {
        const auto selectors = labels(
            "model {\n  a = process\n  b = process\n  calls = a -> b \"calls\"\n}\nstyle |\n");
        EXPECT_TRUE(has(selectors, "calls"));
        EXPECT_TRUE(has(selectors, "a"));
        // Its rule takes a line's keys.
        const auto keys = labels(
            "model {\n  a = process\n  b = process\n  calls = a -> b\n}\nstyle calls {\n  |\n}\n");
        EXPECT_TRUE(has(keys, "endArrow"));
        EXPECT_FALSE(has(keys, "shape"));
        EXPECT_FALSE(has(keys, "fill"));
    }

    TEST(Complete, DescribesARouteLineByItsEndsWithoutANumber)
    {
        // Lines are named, not numbered: the second of two named lines between the same ends is
        // described by its ends alone, as a route would write them.
        const auto items = run("model {\n  a = process\n  b = process\n  pay = a -> b \"pay\"\n  "
                               "refund = a -> b \"refund\"\n}\n"
                               "view v {\n  route |\n}\n")
                               .items;
        const auto refund = std::ranges::find(items, std::string("refund"), &complete::Item::label);
        ASSERT_NE(refund, items.end());
        EXPECT_EQ(refund->detail, "line a -> b");
    }

    TEST(Complete, ExpandsASnippetForAnEditorWithout)
    {
        const complete::Expanded e
            = complete::expand_snippet("box \"${1:Title}\" {\n  ${2:body}\n}$0");
        EXPECT_EQ(e.text, "box \"Title\" {\n  body\n}");
        EXPECT_EQ(e.text.substr(e.first.from, e.first.to - e.first.from), "Title");
        EXPECT_EQ(complete::expand_snippet("a \\$1 b").text, "a $1 b");
        const complete::Expanded none = complete::expand_snippet("plain");
        EXPECT_EQ(none.first, (dsl::Span { 5, 5 }));
        const complete::Expanded tab = complete::expand_snippet("x$1 y${2}");
        EXPECT_EQ(tab.text, "x y");
        EXPECT_EQ(tab.first, (dsl::Span { 1, 1 }));
    }

    TEST(Complete, ExpandsTheSnippetsItDoesNotWriteItselfToo)
    {
        // Unclosed: its text, and the caret at the end.
        const complete::Expanded unclosed = complete::expand_snippet("a ${1:b");
        EXPECT_EQ(unclosed.text, "a b");
        EXPECT_EQ(unclosed.first, (dsl::Span { 3, 3 }));
        // Nested: the outer field holds the inner one.
        const complete::Expanded nested = complete::expand_snippet("${1:a ${2:b}} c");
        EXPECT_EQ(nested.text, "a b c");
        EXPECT_EQ(nested.first, (dsl::Span { 0, 3 }));
        // A choice: its first option.
        const complete::Expanded choice = complete::expand_snippet("x ${1|one,two|} y");
        EXPECT_EQ(choice.text, "x one y");
        EXPECT_EQ(choice.first, (dsl::Span { 2, 5 }));
        // A number past int's range ranks after every other field.
        const complete::Expanded huge
            = complete::expand_snippet("${99999999999999999999:a} ${2:b}");
        EXPECT_EQ(huge.text, "a b");
        EXPECT_EQ(huge.first, (dsl::Span { 2, 3 }));
        EXPECT_EQ(complete::expand_snippet("a \\ \\} \\").text, "a \\ } \\");
    }

    TEST(Complete, IndentsASnippetOfSeveralLinesAsTheWordsLine)
    {
        const Marked m = mark("import \"c4\"\nmodel {\n  c|\n}\n");
        const auto libs = libraries_of(m.text);
        const auto result = complete::complete(m.text, m.cursor, &libs);
        const auto found
            = std::ranges::find(result.items, std::string("c4:containers"), &complete::Item::label);
        ASSERT_NE(found, result.items.end());
        ASSERT_TRUE(found->snippet);
        const std::string text = complete::expand_snippet(found->insert).text;
        EXPECT_NE(text.find("\n    web = "), std::string::npos) << text;
        EXPECT_NE(text.find("\n  }\n  app.web -> "), std::string::npos) << text;
    }

    TEST(Complete, OffersNothingInAComment)
    {
        EXPECT_TRUE(labels("model {\n  // a = |\n}\n").empty());
        EXPECT_TRUE(labels("model {\n  /* a = | */\n}\n").empty());
        EXPECT_FALSE(labels("model {\n  /* a note */ a = |\n}\n").empty());
    }

    TEST(Complete, OffersTheModelsDescriptionInItsHead)
    {
        EXPECT_TRUE(has(labels("model \"Shop\" |"), "description"));
        EXPECT_TRUE(has(labels("model |"), "description"));
        EXPECT_FALSE(has(labels("model \"Shop\" description \"About\" |"), "description"));
    }

    TEST(Complete, OffersNothingForANameBeingDeclared)
    {
        EXPECT_TRUE(labels("view |").empty());
        EXPECT_TRUE(labels("kind |").empty());
    }

    TEST(Complete, NamesItsKinds)
    {
        EXPECT_EQ(complete::kind_name(complete::ItemKind::RelationshipKind), "relationship-kind");
        EXPECT_EQ(complete::kind_name(complete::ItemKind::Snippet), "snippet");
    }

    TEST(Complete, OffersPortsAsAKindNotAClause)
    {
        // `port http north` was replaced by a child of kind port.
        const auto body = labels(
            std::string(kShop).replace(std::string(kShop).find("    web ="), 0, "    |\n"));
        EXPECT_FALSE(has(body, "port"));
        EXPECT_TRUE(has(labels("model {\n  s = system {\n    http = |\n  }\n}\n"), "port"));
        EXPECT_TRUE(labels("model {\n  s = system {\n    port http |\n  }\n}\n").empty());
        // A port sits on an element's edge, so not at the model's top level, nor a kind built on
        // it.
        EXPECT_FALSE(has(labels("model {\n  a = |\n}\n"), "port"));
        EXPECT_FALSE(has(labels("kind http = port {\n}\nmodel {\n  a = |\n}\n"), "http"));
    }

    TEST(Complete, OffersOnlyPortsInAnElementThatCannotContainOthers)
    {
        const auto kinds
            = labels("kind socket = port { }\nmodel {\n  a = person {\n    x = |\n  }\n}\n");
        EXPECT_TRUE(has(kinds, "port"));
        EXPECT_TRUE(has(kinds, "socket"));
        EXPECT_FALSE(has(kinds, "component"));
        const std::string open = "model {\n  b = system\n  a = ";
        EXPECT_FALSE(has(labels(open + "person {\n    |\n  }\n}\n"), "group"));
        EXPECT_TRUE(has(labels(open + "person {\n    |\n  }\n}\n"), "b")); // a line may start
        EXPECT_TRUE(has(labels(open + "system {\n    |\n  }\n}\n"), "group"));
        // Nor is it offered as an element's group; a line may be in it.
        const std::string two = "model {\n  who = person\n  box = system\n";
        const auto groups = labels(two + "  x = process in |\n}\n");
        EXPECT_FALSE(has(groups, "who"));
        EXPECT_TRUE(has(groups, "box"));
        EXPECT_TRUE(
            labels(open + "system {\n    p = port {\n      x = |\n    }\n  }\n}\n").empty());
        // A library on disk says it too.
        auto manifest = Json::parse(R"({"name":"acme","version":"1.0.0","license":"MIT","kinds":{
            "robot":{"base":"rect","canContain":false},"pin":{"kind":"port"}}})");
        ASSERT_TRUE(manifest);
        const complete::Libraries libs(library::LibrarySet { { { { "acme", "^1", "acme" },
                                           std::make_shared<const Json>(std::move(*manifest)) } } },
            { });
        const Marked in = mark("import \"acme\"\nmodel {\n  r = acme:robot {\n    x = |\n  }\n}\n");
        const auto offered = complete::complete(in.text, in.cursor, &libs);
        auto offers = [&](std::string_view label) {
            return std::ranges::any_of(
                offered.items, [&](const auto& i) { return i.label == label; });
        };
        EXPECT_TRUE(offers("acme:pin"));
        EXPECT_FALSE(offers("process"));
    }

    TEST(Complete, OffersNoteWhereABaseOrARuleMayNameIt)
    {
        // No element is a note: a note is the view's.
        EXPECT_FALSE(has(labels("model {\n  a = |\n}\n"), "note"));
        // A kind may be built on it, and a theme's rule colours every note.
        EXPECT_TRUE(has(labels("kind remark = |\n"), "note"));
        EXPECT_TRUE(has(labels("theme brand {\n  style |\n}\n"), "note"));
        // A document's rule styles only the kinds it declares on note, so it is offered when one
        // is used.
        EXPECT_FALSE(has(labels("model {\n  a = process\n}\nstyle |\n"), "note"));
        EXPECT_TRUE(
            has(labels("kind remark = note { }\nmodel {\n  r = remark\n}\nstyle |\n"), "note"));
    }

    TEST(Complete, OffersElementsAsAnElementsGroups)
    {
        const std::string doc
            = "model {\n  group \"Billing\" {\n    x = process\n  }\n  lane = partition\n"
              "  other = partition\n  box = system {\n    inner = container\n    p = port\n  }\n";
        const auto first = labels(doc + "  a = process \"A\" in |\n}\n");
        EXPECT_TRUE(has(first, "lane"));
        EXPECT_TRUE(has(first, "other"));
        EXPECT_FALSE(has(first, "Billing")); // a block of declarations, no element
        EXPECT_FALSE(has(first, "box.p")); // a port
        EXPECT_FALSE(has(first, "a")); // itself
        const auto later = labels(doc + "  a = process \"A\" in lane |\n}\n");
        EXPECT_TRUE(has(later, "other"));
        EXPECT_TRUE(has(later, "description"));
        EXPECT_FALSE(has(later, "in")); // written already
        EXPECT_FALSE(has(later, "lane")); // named already
        // Inside an element: not what contains it.
        const auto inside = labels(doc + "  c = system {\n    d = container in |\n  }\n}\n");
        EXPECT_FALSE(has(inside, "c"));
        EXPECT_TRUE(has(inside, "lane"));
        // A port is in no group: its owner is.
        EXPECT_FALSE(has(labels(doc + "  c = system {\n    q = port |\n  }\n}\n"), "in"));
        EXPECT_TRUE(labels(doc + "  c = system {\n    q = port in |\n  }\n}\n").empty());
    }

    TEST(Complete, OffersOnlyWhatTheLanguageAcceptsQuietly)
    {
        const std::string kinds = "kind weak = relationship {\n}\n";
        // A relationship kind goes in an arrow, not after `=`.
        EXPECT_FALSE(has(labels(kinds + "model {\n  a = |\n}\n"), "weak"));
        EXPECT_TRUE(has(labels(kinds + "model {\n  a -[|\n}\n"), "weak"));
        // A relationship kind's look is a line's.
        const auto line = labels("kind weak = relationship {\n  |\n}\n");
        EXPECT_TRUE(has(line, "endArrow"));
        EXPECT_FALSE(has(line, "shape"));
        EXPECT_FALSE(has(line, "compartment"));
        const auto element = labels("kind db = container {\n  |\n}\n");
        EXPECT_TRUE(has(element, "shape"));
        EXPECT_TRUE(has(labels("kind weak = rel|\n"), "relationship"));
        // An element is on neither itself nor what it contains.
        const auto on
            = labels("model {\n  s = system {\n    w = container\n  }\n  n = process on |\n}\n");
        EXPECT_TRUE(has(on, "s"));
        EXPECT_FALSE(has(on, "n"));
        // A clause written once is not offered again.
        const auto again = labels("model {\n  a = container \"A\" description \"d\" |\n}\n");
        EXPECT_FALSE(has(again, "description"));
        EXPECT_TRUE(has(again, "tag"));
        // `include` names kinds some element has.
        const auto include = labels(std::string(kShop) + "view v {\n  include |\n}\n");
        EXPECT_TRUE(has(include, "container"));
        EXPECT_FALSE(has(include, "database"));
        // or are built on: a selector for a kind picks the kinds built on it.
        const auto base = labels(
            "kind phase = process {\n}\nmodel {\n  a = phase\n}\nview v {\n  include |\n}\n");
        EXPECT_TRUE(has(base, "phase"));
        EXPECT_TRUE(has(base, "process"));
        // A line's clause written once is not offered on its end lines either.
        EXPECT_FALSE(has(labels("model {\n  a = process\n  b = process\n  g = partition\n  a -> b "
                                "in g\n    source \"x\" |\n}\n"),
            "in"));
    }

    TEST(Complete, CompletesADottedNameAtTheTopLevel)
    {
        EXPECT_EQ(labels(std::string(kShop) + "view v of shop.|\n"),
            (std::vector<std::string> { "shop.web", "shop.api" }));
        EXPECT_EQ(labels(std::string(kShop) + "style shop.w|\n"),
            (std::vector<std::string> { "shop.web" }));
    }

    TEST(Complete, SaysWhatAnOldSpellingMatches)
    {
        const Marked m = mark("import \"uml\"\nmodel {\n  a = uml.cla|\n}\n");
        const auto libs = libraries_of(m.text);
        const auto r = complete::complete(m.text, m.cursor, &libs);
        ASSERT_FALSE(r.items.empty());
        EXPECT_EQ(r.items[0].label, "uml:class");
        EXPECT_EQ(r.items[0].filter, "uml.class");
        // Typed in the colon spelling: the label is what it matches.
        const Marked colon = mark("import \"uml\"\nmodel {\n  a = uml:cla|\n}\n");
        const auto c = complete::complete(colon.text, colon.cursor, &libs);
        ASSERT_FALSE(c.items.empty());
        EXPECT_TRUE(c.items[0].filter.empty());
    }

    TEST(Complete, TakesAnyInput)
    {
        // Past the end, a stray byte, a cut UTF-8 sequence and CRLF lines.
        const std::string text = std::string(kShop) + "view v {\n  include |\n}\n";
        const auto r = complete::complete(text, text.size() + 10);
        EXPECT_LE(r.replace.to, text.size());
        for (const std::string bad : { "\xff", "\xe2\x82", "\x80" }) {
            const std::string broken = std::string(kShop) + "view v {\n  include " + bad + "sh";
            (void)complete::complete(broken, broken.size());
        }
        std::string crlf;
        for (char c : std::string(kShop) + "view v {\n  include |\n}\n") {
            if (c == '\n') {
                crlf += '\r';
            }
            crlf += c;
        }
        EXPECT_TRUE(has(labels(crlf), "customer"));
        EXPECT_TRUE(has(labels("model {\r\n  a = container\r\n  b = |\r\n}\r\n"), "container"));
    }

    TEST(Complete, LeavingFinishedStatementsOutOfTheParseChangesNothing)
    {
        // The engine blanks the statements before the word that it does not read; with no tree to
        // say where they are it reads the whole text. Both must give the same items everywhere.
        for (const char* name : { "c4-02-banking.draw", "uml-02-sequence-checkout.draw",
                 "uml-01-class-library.draw" }) {
            std::ifstream in(std::string(DIADRAW_CORPUS_DIR) + "/" + name);
            ASSERT_TRUE(in) << name;
            const std::string text(
                (std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            const auto parsed = dsl::parse(text);
            auto whole = parsed;
            whole.tree = dsl::Tree { };
            whole.tree.root.to = static_cast<std::uint32_t>(
                text.size() + 1); // not this text's: nothing is left out
            const auto libs = libraries_of(text);
            for (std::size_t at = 0; at <= text.size(); ++at) {
                // Where a word starts or ends, for speed: inside one, only what is typed of it
                // changes.
                const auto word
                    = [&](std::size_t i) { return i < text.size() && is_ascii_word(text[i]); };
                if (at > 0 && word(at - 1) && word(at)) {
                    continue;
                }
                const auto a = complete::complete(text, at, parsed, &libs);
                const auto b = complete::complete(text, at, whole, &libs);
                std::vector<std::string> la, lb;
                for (const auto& i : a.items) {
                    la.push_back(i.label);
                }
                for (const auto& i : b.items) {
                    lb.push_back(i.label);
                }
                ASSERT_EQ(la, lb) << name << " at " << at << ": "
                                  << text.substr(at > 40 ? at - 40 : 0, 40) << "|";
            }
        }
    }

    TEST(Complete, ReadsTheParseOfAnOlderTextUpToItsFirstChange)
    {
        // An editor parses after a pause in typing, so while the person types the parse it has is
        // of a text a few keys behind. Its tree is read only before the first change: the items are
        // those of the new text's own parse.
        for (const char* name : { "c4-02-banking.draw", "uml-02-sequence-checkout.draw" }) {
            std::ifstream in(std::string(DIADRAW_CORPUS_DIR) + "/" + name);
            ASSERT_TRUE(in) << name;
            const std::string old(
                (std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            const auto parsed = dsl::parse(old);
            const auto libs = libraries_of(old);
            for (const std::size_t typed_at :
                { old.size() / 3, old.size() / 2, 2 * old.size() / 3 }) {
                // Two blanks typed at a line's end, which change nothing, or at the next line's
                // start, which may indent that line under the one above and make it go on with
                // that statement (then the text is parsed again).
                const std::size_t line_end = old.find('\n', typed_at);
                ASSERT_NE(line_end, std::string::npos) << name;
                for (const std::size_t typed : { line_end, line_end + 1 }) {
                    std::string text = old;
                    text.insert(typed, "  ");
                    for (std::size_t at = 0; at <= text.size(); ++at) {
                        const auto word = [&](std::size_t i) {
                            return i < text.size() && is_ascii_word(text[i]);
                        };
                        if (at > 0 && word(at - 1) && word(at)) {
                            continue;
                        }
                        const auto a = complete::complete(text, at, parsed, old, &libs);
                        const auto b = complete::complete(text, at, &libs);
                        std::vector<std::string> la, lb;
                        for (const auto& i : a.items) {
                            la.push_back(i.label);
                        }
                        for (const auto& i : b.items) {
                            lb.push_back(i.label);
                        }
                        ASSERT_EQ(la, lb) << " at " << at << ": "
                                          << text.substr(at > 40 ? at - 40 : 0, 40) << "|";
                    }
                }
            }
        }
    }

    TEST(Complete, ParsesAgainWhenALinesIndentationChanged)
    {
        // A line indented under the one above goes on with its statement: `b` is then no name.
        const std::string old = "model {\n  a = container\n  b = container\n}\n";
        const auto parsed = dsl::parse(old);
        std::string text = old;
        text.insert(old.find("b ="), "  ");
        EXPECT_FALSE(complete::complete_reading(text, text.size(), parsed, old));
        const auto result = complete::complete(text, text.size(), parsed, old);
        EXPECT_TRUE(
            std::ranges::none_of(result.items, [](const auto& i) { return i.label == "b"; }));
        // A change after the line's first word's start reads the parse.
        text = old;
        text.insert(old.find("container\n  b"), "x");
        EXPECT_TRUE(complete::complete_reading(text, text.size(), parsed, old));
    }

    TEST(Complete, KnowsANameDeclaredOnALineTheParseHasNotSeen)
    {
        // A line break since the parse may be a new declaration: the text is parsed again for it.
        const std::string old = "model {\n  web = container\n}\n";
        const auto parsed = dsl::parse(old);
        std::string text = old;
        text.insert(old.rfind('}'), "  cart = container\n  web -> c");
        const auto result = complete::complete(text, old.rfind('}') + 29, parsed, old);
        EXPECT_TRUE(
            std::ranges::any_of(result.items, [](const auto& i) { return i.label == "cart"; }));
    }

    /// A model of `systems` systems, five lines each, and a view of all of them.
    std::string large_document(int systems)
    {
        std::string s = "model {\n";
        for (int i = 0; i < systems; ++i) {
            const std::string id = "s" + std::to_string(i);
            s += "  " + id + " = system \"System " + std::to_string(i)
                + "\" {\n    web = container\n    api = container\n"
                  "    web -> api\n  }\n";
            if (i > 0) {
                s += "  " + id + ".web -> s" + std::to_string(i - 1) + ".api\n";
            }
        }
        return s + "}\nview all {\n  include *\n}\n";
    }

    double completion_seconds(const std::string& text, std::size_t offset)
    {
        const auto parsed = dsl::parse(text); // an editor has it already
        return test::fastest_seconds(
            [&] { EXPECT_FALSE(complete::complete(text, offset, parsed).items.empty()); }, 5);
    }

    // A completion reads the text before the word and every element once: four times the document
    // should take about four times as long, wherever the cursor is; sixteen would be quadratic. The
    // bound leaves room for sanitizers and a loaded CI machine.
    TEST(Cost, CompletionTakesTimeInTheDocumentsLength)
    {
        for (const std::string at : { "include *", "    web -> " }) {
            const std::string small = large_document(250), large = large_document(1000);
            const auto where = [&](const std::string& text) {
                return at == "include *" ? text.rfind(at) + at.size() - 1
                                         : text.rfind(at) + at.size();
            };
            const double a = completion_seconds(small, where(small)),
                         b = completion_seconds(large, where(large));
            EXPECT_LT(b, 9 * a + 0.002)
                << a << " s for 250 systems, " << b << " s for 1000, at " << at;
        }
    }

    // The engine leaves the statements it does not read out of its parse: a completion at the end
    // of a large document takes a fraction of parsing the text before it.
    TEST(Cost, CompletionParsesLittleOfTheTextBeforeTheWord)
    {
        const std::string text = large_document(1000);
        const std::size_t at = text.rfind("    web -> ") + 11;
        const auto parsed = dsl::parse(text);
        auto whole = parsed; // a tree of no text of this length: nothing is left out
        whole.tree.root.to = static_cast<std::uint32_t>(text.size() + 1);
        const double reduced
            = test::fastest_seconds([&] { (void)complete::complete(text, at, parsed); });
        const double full
            = test::fastest_seconds([&] { (void)complete::complete(text, at, whole); });
        EXPECT_LT(reduced, full / 2)
            << reduced << " s with statements left out, " << full << " s without";
    }

    // An editor's text is a key or two ahead of its parse while the person types: the completion
    // reads the older parse rather than parsing the text again.
    TEST(Cost, CompletionAKeyAheadOfTheParseParsesNoMore)
    {
        const std::string old = large_document(1000);
        const std::size_t at = old.rfind("    web -> ") + 11;
        const std::string text = old.substr(0, at) + "a" + old.substr(at);
        const auto parsed = dsl::parse(old);
        const double ahead
            = test::fastest_seconds([&] { (void)complete::complete(text, at + 1, parsed, old); });
        const double fresh = test::fastest_seconds([&] { (void)complete::complete(text, at + 1); });
        EXPECT_LT(ahead, fresh / 2)
            << ahead << " s with the older parse, " << fresh << " s parsing the text";
    }

} // namespace
// A line indented under a statement goes on with it (docs/dsl/syntax.md, "Lines and statements"):
// there, a declaration's next clause; a line at its indentation starts a statement of its own.
TEST(Complete, ALineIndentedUnderAStatementGoesOnWithIt)
{
    // A class's compartment words, on the line under it only.
    auto under = labels("import \"uml\"\nmodel {\n  a = uml:class \"A\"\n    |\n}\n", true);
    EXPECT_TRUE(has(under, "attribute"));
    EXPECT_TRUE(has(under, "method"));
    EXPECT_FALSE(has(under, "group"));
    // A component's lists of interfaces.
    auto lists = labels("import \"uml\"\nmodel {\n  a = uml:component \"A\"\n    |\n}\n", true);
    EXPECT_TRUE(has(lists, "provided"));
    EXPECT_TRUE(has(lists, "required"));
    EXPECT_FALSE(has(lists, "attribute"));
    auto own = labels("import \"uml\"\nmodel {\n  a = uml:class \"A\"\n  |\n}\n", true);
    EXPECT_FALSE(has(own, "attribute"));
    EXPECT_TRUE(has(own, "group"));
    // An arrow's kind goes on across the line.
    EXPECT_TRUE(has(labels("model {\n  a = process\n  b = process\n  a -[\n    |\n}\n"), "async"));
    EXPECT_TRUE(labels("model {\n  a = process\n  b = process\n  a -[async\n    |\n}\n").empty());
    // Under any other statement, nothing that would start a statement.
    EXPECT_TRUE(
        labels("model {\n  a = process\n}\nview v {\n  layout layered\n    |\n}\n").empty());
    EXPECT_TRUE(labels("model {\n  a = process\n}\nview v {\n  include a\n    |\n}\n").empty());
    EXPECT_TRUE(labels("import \"uml\"\n  |").empty());
    EXPECT_TRUE(labels("model {\n  s = system {\n    a = process\n  }\n    |\n}\n").empty());
}

} // namespace complete_test
