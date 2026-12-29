// References anchored at the top level (`.db`): a name with a `.` before it is an element's full id
// read from the top level, wherever it is written, so an element a nearer one hides can always be
// named. What reads them (the parser and the lowering), what writes them (the printer and the
// patcher, where no shorter name reaches the element), and the editor features.

#include <gtest/gtest.h>

#include <algorithm>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "diadraw/complete/complete.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/lsp/features.hpp"
#include "diadraw/model/model.hpp"
#include "helpers.hpp"

namespace root_anchored_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    std::vector<std::string> messages(const ParseResult& r, Severity severity)
    {
        std::vector<std::string> out;
        for (const auto& d : r.diagnostics) {
            if (d.severity == severity) {
                out.push_back(d.message);
            }
        }
        return out;
    }

    std::vector<std::string> errors(const ParseResult& r)
    {
        std::vector<std::string> out;
        for (const auto& d : r.diagnostics) {
            if (d.severity == Severity::Error) {
                out.push_back(d.message);
            }
        }
        return out;
    }

    /// A top-level `db` that `shop.db` hides everywhere inside `shop`.
    const char* const kHidden = R"(model {
  db = database "Top"
  g = group "G"
  shop = system "Shop" {
    db = database "Shop's"
    web = container "Web" in g .db
    n = process "n" on .db
    web -> .db "reads"
    .db -> db "copies"
    buy = scenario "Buy" {
      web -> .db "query"
      .db -> web "rows"
      activate .db
    }
  }
}

view v of shop {
  include * .db
  pin web below .db
  route web -> .db via 10, 20
  note "top" below .db
}
)";

} // namespace

TEST(RootAnchored, NamesTheTopLevelElementFromAnyScope)
{
    const ParseResult r = parse(kHidden);
    ASSERT_TRUE(errors(r).empty()) << errors(r)[0];
    const Model& m = r.model;
    EXPECT_TRUE(m.relationships.contains("shop.web->db"));
    EXPECT_TRUE(m.relationships.contains("db->shop.db"));
    EXPECT_EQ(m.elements.find("shop.web")->member_of, (std::vector<ElementId> { "g", "db" }));
    EXPECT_EQ(m.elements.find("shop.n")->on, std::optional<ElementId>("db"));
    const View& v = *m.views.find("v");
    EXPECT_EQ(v.include, (std::vector<Selector> { "*", "db" }));
    ASSERT_EQ(v.hints.size(), 2U);
    EXPECT_EQ(std::get<PinHint>(v.hints[0]).reference, "db");
    EXPECT_EQ(std::get<RouteHint>(v.hints[1]).relationship, "shop.web->db");
    ASSERT_EQ(v.decorations.size(), 1U);
    EXPECT_EQ(v.decorations[0].reference, std::optional<std::string>("db"));
}

TEST(RootAnchored, IsReadOnlyBeforeAName)
{
    // `.shop.db` is the whole id; a nested element is not found by its short name from the top.
    const ParseResult whole = parse("model {\n  shop = system {\n    db = database\n    web = "
                                    "container\n    web -> .shop.db\n  }\n}\n");
    ASSERT_TRUE(errors(whole).empty()) << errors(whole)[0];
    EXPECT_TRUE(whole.model.relationships.contains("shop.web->shop.db"));
    const ParseResult unknown = parse(
        "model {\n  shop = system {\n    db = database\n    web = container\n    web -> .db\n  "
        "}\n}\n");
    ASSERT_EQ(errors(unknown).size(), 1U);
    EXPECT_NE(errors(unknown)[0].find("\".db\""), std::string::npos) << errors(unknown)[0];
    // `g.db` is one name; `g .db` two.
    const ParseResult two = parse("model {\n  g = group\n  db = database\n  shop = system {\n    "
                                  "web = container in g .db\n  }\n}\n");
    ASSERT_TRUE(errors(two).empty()) << errors(two)[0];
    EXPECT_EQ(
        two.model.elements.find("shop.web")->member_of, (std::vector<ElementId> { "g", "db" }));
}

TEST(RootAnchored, ThePrinterWritesItOnlyWhereNothingShorterReachesTheElement)
{
    const ParseResult r = parse(kHidden);
    ASSERT_TRUE(errors(r).empty());
    const std::string printed = print(r.model);
    // In the scenario, nested in shop, and in the view of shop, `db` is shop.db.
    EXPECT_NE(printed.find("web -> .db \"query\""), std::string::npos) << printed;
    EXPECT_NE(printed.find("activate .db"), std::string::npos) << printed;
    EXPECT_NE(printed.find("include * .db"), std::string::npos) << printed;
    EXPECT_NE(printed.find("pin shop.web below .db"), std::string::npos) << printed;
    EXPECT_NE(printed.find("note \"top\" below .db"), std::string::npos) << printed;
    EXPECT_NE(printed.find("in g .db"), std::string::npos) << printed;
    EXPECT_NE(printed.find("on .db"), std::string::npos) << printed;
    // At the top level the id is enough.
    EXPECT_NE(printed.find("shop.web -> db \"reads\""), std::string::npos) << printed;
    const ParseResult back = parse(printed);
    ASSERT_TRUE(errors(back).empty()) << printed;
    EXPECT_TRUE(back.model == r.model) << printed;

    const Model& m = r.model;
    EXPECT_EQ(m.name_in_scope(scope_prefixes("shop"), "db", NameUse::Reference), ".db");
    EXPECT_EQ(m.name_in_scope(scope_prefixes("shop"), "shop.db", NameUse::Reference), "db");
    EXPECT_EQ(m.name_in_scope(scope_prefixes(""), "db", NameUse::Reference), "db");
    EXPECT_EQ(m.resolve_in_scope(scope_prefixes("shop"), ".db"), std::optional<ElementId>("db"));
    EXPECT_EQ(m.resolve_in_scope(scope_prefixes("shop"), ".nothing"), std::nullopt);
}

TEST(RootAnchored, RenamingAWrittenElementKeepsItsAnchor)
{
    ParseResult parsed = parse(kHidden);
    auto r = update_source(kHidden, op::ChangeElementId { "db", "store", { }, { }, { } }, &parsed);
    ASSERT_TRUE(r.ok()) << r.error().message;
    EXPECT_TRUE(r->minimal) << r->source;
    EXPECT_NE(r->source.find("web -> .store \"reads\""), std::string::npos) << r->source;
    EXPECT_NE(r->source.find("include * .store"), std::string::npos) << r->source;
    EXPECT_NE(r->source.find("in g .store"), std::string::npos) << r->source;
    EXPECT_EQ(r->source.find(".db"), std::string::npos) << r->source;
}

TEST(RootAnchored, MovingTheNamedElementRewritesTheWholeReference)
{
    // The moved element's anchored references are written again from where they stand.
    const std::string src = R"(model {
  db = database
  shop = system {
    db = database
    web = container
    web -> .db
  }
  vault = system
}
)";
    ParseResult parsed = parse(src);
    auto r = update_source(src,
        op::MoveElement { "db", "vault", std::nullopt, std::nullopt,
            { { "shop.web->db", "shop.web->vault.db" } }, { } },
        &parsed);
    ASSERT_TRUE(r.ok()) << r.error().message;
    EXPECT_TRUE(r->minimal) << r->source;
    EXPECT_NE(r->source.find("    web -> vault.db\n"), std::string::npos) << r->source;
}

TEST(RootAnchored, CompletionOffersTheTopLevelAfterADot)
{
    const std::string text = "model {\n  db = database\n  shop = system {\n    db = database\n    "
                             "web = container\n    web -> .\n  }\n}\n";
    const auto cursor = text.find("-> .") + 4;
    std::vector<std::string> labels;
    for (const auto& item : complete::complete(text, cursor).items) {
        labels.push_back(item.label);
    }
    EXPECT_NE(std::ranges::find(labels, ".db"), labels.end());
    EXPECT_NE(std::ranges::find(labels, ".shop"), labels.end());
    EXPECT_EQ(std::ranges::find(labels, ".shop.db"), labels.end());
}

TEST(RootAnchored, GoToDefinitionFindsTheTopLevelElement)
{
    const ParseResult parsed = parse(kHidden);
    const std::string text = kHidden;
    const auto at = text.find("web -> .db \"reads\"") + 9;
    auto def = lsp::definition(text, at, parsed);
    ASSERT_TRUE(def.has_value());
    EXPECT_EQ(def->from, text.find("db = database \"Top\""));
    auto hover = lsp::hover(text, at, parsed);
    ASSERT_TRUE(hover.has_value());
    EXPECT_NE(hover->markdown.find("Top"), std::string::npos) << hover->markdown;
}

TEST(RootAnchored, StartsALineAfterAnyStatement)
{
    // After a kind with no label, and as a clause on a line of its own.
    const ParseResult r = parse(R"(model {
  db = database
  g = group
  shop = system {
    db = database
    .db -> db
    m = process
      on .db
    k = container
      in .g
  }
}
)");
    ASSERT_TRUE(errors(r).empty()) << errors(r)[0];
    EXPECT_TRUE(r.model.relationships.contains("db->shop.db"));
    EXPECT_EQ(r.model.elements.find("shop.m")->on, std::optional<ElementId>("db"));
    EXPECT_EQ(r.model.elements.find("shop.k")->member_of, (std::vector<ElementId> { "g" }));
}

TEST(RootAnchored, AFactsElementReadsBackWhenPrinted)
{
    const ParseResult r = parse(R"(import "c4"
model {
  web = container "Web"
  live = c4:environment "Live" {
    web = c4:node "web01" {
      i = c4:instance of .web
    }
  }
}
)");
    ASSERT_TRUE(errors(r).empty()) << errors(r)[0];
    const std::string printed = print(r.model);
    EXPECT_NE(printed.find("of .web"), std::string::npos) << printed;
    const ParseResult back = parse(printed);
    EXPECT_TRUE(messages(back, Severity::Warning).empty()) << printed;
    EXPECT_TRUE(back.model == r.model) << printed;
}

TEST(RootAnchored, RenamingAGroupNamedFromTheTopLevelToAClausesWord)
{
    const std::string src = R"(model {
  // keep me
  g = group "G"
  x = group "X"
  shop = system {
    x = group "Inner"
    web = container in g .x
  }
}
)";
    editor::Session session(src);
    auto r = test::ok(session.rename_element("x", "source"));
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(r->update.minimal) << session.source();
    EXPECT_NE(session.source().find("web = container in g .source\n"), std::string::npos)
        << session.source();
}

TEST(RootAnchored, RenamingALaterGroupToAPlainWordWritesItAlone)
{
    const std::string src = R"(model {
  // keep me
  g = group "G"
  x = group "X"
  web = container in g x
}
)";
    editor::Session session(src);
    auto r = test::ok(session.rename_element("x", "k"));
    ASSERT_TRUE(r.has_value());
    EXPECT_TRUE(r->update.minimal) << session.source();
    EXPECT_NE(session.source().find("web = container in g k\n"), std::string::npos)
        << session.source();
}

TEST(RootAnchored, AViewOfAScenarioTakesTheDotToo)
{
    const ParseResult r
        = parse("model {\n  shop = system {\n    a = container\n    buy = "
                "scenario {\n      a -> a\n    }\n  }\n}\nview s of .shop.buy {\n}\n");
    ASSERT_TRUE(errors(r).empty()) << errors(r)[0];
    EXPECT_EQ(r.model.views.find("s")->scenario, std::optional<ElementId>("shop.buy"));
}

TEST(RootAnchored, WhereNoElementIsNamedTheDotIsAnErrorThatSaysSo)
{
    for (const char* src :
        { "model {\n  a = system\n}\nview v {\n  include *\n  notation .uml\n}\n",
            "model {\n  a = system\n}\nview v {\n  include *\n  theme .dark\n}\n",
            "theme t extends .dark {\n}\nmodel {\n  a = system\n}\n",
            "model {\n  a = system\n  b = system\n  a -[.async]-> b\n}\n" }) {
        const auto errs = errors(parse(src));
        ASSERT_FALSE(errs.empty()) << src;
        EXPECT_NE(errs[0].find("a theme, a notation, a shape or a line's kind takes none"),
            std::string::npos)
            << errs[0];
    }
    const auto style
        = errors(parse("model {\n  db = database\n}\nstyle .db {\n  fill \"#fff\"\n}\n"));
    ASSERT_FALSE(style.empty());
    EXPECT_NE(style[0].find("whole id, with no . before it"), std::string::npos) << style[0];
    const auto declared = errors(parse("model {\n  shop = system {\n    .db = database\n  }\n}\n"));
    ASSERT_FALSE(declared.empty());
    EXPECT_NE(declared[0].find("declared by its name alone"), std::string::npos) << declared[0];
    const auto spaced = errors(parse("model {\n  db = database\n  a = system\n  a -> . db\n}\n"));
    ASSERT_FALSE(spaced.empty());
    EXPECT_NE(spaced[0].find("touches the name"), std::string::npos) << spaced[0];
}

TEST(RootAnchored, ASpaceBeforeTheDotSaysToJoinTheName)
{
    // `g .db` is two names: where a line's end takes one, the error shows the joined one.
    const auto errs = errors(parse("model {\n  g = system {\n    db = database\n  }\n  web = "
                                   "container\n  web -> g .db\n}\n"));
    ASSERT_FALSE(errs.empty());
    EXPECT_NE(errs[0].find("write g.db for one name"), std::string::npos) << errs[0];
    // A line goes on after it: `.db -> x` does not start a statement mid-line.
    const auto chained = errors(parse("model {\n  g = system {\n    db = database\n  }\n  web = "
                                      "container\n  x = container\n  web -> g .db -> x\n}\n"));
    ASSERT_FALSE(chained.empty());
    EXPECT_NE(chained[0].find("write g.db for one name"), std::string::npos) << chained[0];
    // A word that names no element is not offered to be joined.
    const auto kind = errors(parse("model {\n  db = database\n  web = container .db\n}\n"));
    ASSERT_FALSE(kind.empty());
    EXPECT_EQ(kind[0].find("container.db"), std::string::npos) << kind[0];
    // A second statement on the line, as one that starts with a name would be.
    EXPECT_NE(kind[0].find("a line holds one statement"), std::string::npos) << kind[0];
    // Nor a join that names nothing: `h` holds no `db`.
    const auto none = errors(parse("model {\n  g = system {\n    db = database\n  }\n  h = "
                                   "system\n  web = container\n  web -> h .db\n}\n"));
    ASSERT_FALSE(none.empty());
    EXPECT_EQ(none[0].find("h.db"), std::string::npos) << none[0];
    // A style value: a number starts with a digit, and a shape takes no dot.
    const auto value = errors(parse("model {\n  db = database\n}\nstyle db {\n  shape .box\n}\n"));
    ASSERT_FALSE(value.empty());
    EXPECT_NE(value[0].find("a shape takes no . before it"), std::string::npos) << value[0];
}

TEST(RootAnchored, ARouteGivenItsEndsIsWrittenForItsView)
{
    // Unnaming a routed line writes the route by its ends, as the view of shop reads them.
    const std::string src = R"(model {
  db = database
  shop = system {
    db = database
    web = container
    pay = web -> .db
  }
}

view v of shop {
  include *
  route pay via 10, 20
}
)";
    ParseResult parsed = parse(src);
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    auto r = update_source(src, op::RenameRelationships { { { "pay", "shop.web->db" } } }, &parsed);
    ASSERT_TRUE(r.ok()) << r.error().message;
    EXPECT_TRUE(r->minimal) << r->source;
    EXPECT_NE(r->source.find("route shop.web -> .db via 10, 20"), std::string::npos) << r->source;
    EXPECT_TRUE(r->result.model.relationships.contains("shop.web->db"));
}

TEST(RootAnchored, GoToDefinitionFollowsAnAnchoredScenarioAndTheDotItself)
{
    const std::string text = "model {\n  shop = system {\n    a = container\n    buy = scenario "
                             "{\n      a -> a\n    }\n  }\n}\nview s of .shop.buy {\n}\n";
    const ParseResult parsed = parse(text);
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    auto on_buy = lsp::definition(text, text.find("buy {\n}") + 1, parsed);
    ASSERT_TRUE(on_buy.has_value());
    EXPECT_EQ(on_buy->from, text.find("buy = scenario"));
    // On the anchor's `.`, the first name.
    auto on_dot = lsp::definition(text, text.find(".shop.buy"), parsed);
    ASSERT_TRUE(on_dot.has_value());
    EXPECT_EQ(on_dot->from, text.find("shop = system"));
}

TEST(RootAnchored, CompletionAfterADotLeavesOutWhatTheSlotCannotTake)
{
    // An element is not on itself.
    const std::string text = "model {\n  a = system\n  n = process \"x\" on .\n}\n";
    std::vector<std::string> labels;
    for (const auto& item : complete::complete(text, text.find("on .") + 4).items) {
        labels.push_back(item.label);
    }
    EXPECT_NE(std::ranges::find(labels, ".a"), labels.end());
    EXPECT_EQ(std::ranges::find(labels, ".n"), labels.end());
}

TEST(RootAnchored, AStatementStartsWithADotRightAfterABodysBrace)
{
    const ParseResult model = parse("model {\n  db = database\n  web = container\n  g = system { "
                                    ".db -> web }\n}\n");
    ASSERT_TRUE(errors(model).empty()) << errors(model)[0];
    const ParseResult steps
        = parse("model {\n  db = database\n  web = container\n  s = scenario \"S\" { .db -> web "
                "\"b\" }\n}\n");
    ASSERT_TRUE(errors(steps).empty()) << errors(steps)[0];
}

} // namespace root_anchored_test
