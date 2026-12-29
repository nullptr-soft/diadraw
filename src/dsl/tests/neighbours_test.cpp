// `include **`: a scoped view's children, the scope as an outline round them,
// and the elements outside it that have a line to or from anything inside it,
// each inside an outline of its parent.

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/model/json.hpp"
#include "diadraw/model/views.hpp"
#include "helpers.hpp"

namespace neighbours_test {

using namespace dd;

namespace {

    constexpr const char* kShop = R"(model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
    api = container "API" {
      orders = component "Orders"
    }
  }
  bank = system "Bank" tag "partner" {
    gateway = container "Gateway"
    ledger = container "Ledger"
  }
  mail = system "Mail"
  audit = system "Audit"

  customer -> shop.web "uses"
  shop.api.orders -> bank.gateway "charges"
  bank.ledger -> mail "notifies"
  shop.web -> shop.api "calls"
  bank.gateway -> bank.ledger "posts"
  audit -> bank "reads"
}
)";

    dsl::ParseResult parsed(const std::string& views)
    {
        return dsl::parse(std::string(kShop) + views);
    }

    ResolvedView resolved(const std::string& views, const std::string& id = "v")
    {
        auto r = parsed(views);
        for (const auto& d : r.diagnostics) {
            ADD_FAILURE() << d.line << ": " << d.message;
        }
        return test::ok(resolve_view(r.model, id));
    }

    std::vector<std::string> ids(const ResolvedView& v)
    {
        std::vector<std::string> out;
        for (const auto& e : v.elements) {
            out.push_back(e.id);
        }
        std::sort(out.begin(), out.end());
        return out;
    }

    std::vector<std::pair<std::string, std::string>> lines(const ResolvedView& v)
    {
        std::vector<std::pair<std::string, std::string>> out;
        for (const auto& r : v.relationships) {
            out.emplace_back(r.source.element, r.target.element);
        }
        std::sort(out.begin(), out.end());
        return out;
    }

    /// Every diagnostic's message, errors too.
    std::vector<std::string> messages(const dsl::ParseResult& r)
    {
        std::vector<std::string> out;
        for (const auto& d : r.diagnostics) {
            out.push_back(d.message);
        }
        return out;
    }

} // namespace

TEST(Neighbours, OneStarShowsTheScopesChildrenOnly)
{
    auto v = resolved("view v of shop {\n  include *\n}\n");
    EXPECT_EQ(ids(v), (std::vector<std::string> { "shop.api", "shop.web" }));
}

TEST(Neighbours, TwoStarsAddTheScopeAndItsNeighboursAtAnyDepthInEitherDirection)
{
    auto v = resolved("view v of shop {\n  include **\n}\n");
    // customer reaches in to the web app; the orders component, two levels in,
    // reaches out to the gateway, which comes inside an outline of the bank. mail
    // and audit touch only the bank.
    EXPECT_EQ(ids(v),
        (std::vector<std::string> {
            "bank", "bank.gateway", "customer", "shop", "shop.api", "shop.web" }));
    EXPECT_EQ(lines(v),
        (std::vector<std::pair<std::string, std::string>> { { "customer", "shop.web" },
            { "shop.api", "bank.gateway" }, { "shop.web", "shop.api" } }));
}

TEST(Neighbours, ANeighboursParentIsOnlyAnOutline)
{
    // audit -> bank would reach the bank's outline: it is not drawn, and audit is
    // no neighbour.
    auto v = resolved("view v of shop {\n  include **\n}\n");
    for (const auto& r : v.relationships) {
        EXPECT_NE(r.target.element, "bank");
    }
    auto r = parsed("view v of shop {\n  include **\n}\n");
    auto members = ViewResolver(r.model, *r.model.views.find("v")).members();
    EXPECT_TRUE(members.outlines.contains("bank"));
    EXPECT_FALSE(members.outlines.contains("shop"));
}

TEST(Neighbours, ATopLevelNeighbourIsAPlainBox)
{
    auto v = resolved("view v of bank {\n  include **\n}\n");
    // mail and audit are top level, so plain boxes. The orders component comes
    // inside an outline of its parent, the API, and no further up: the shop is
    // left out.
    EXPECT_EQ(ids(v),
        (std::vector<std::string> { "audit", "bank", "bank.gateway", "bank.ledger", "mail",
            "shop.api", "shop.api.orders" }));
}

TEST(Neighbours, ExcludeTakesFromEverythingTheViewHolds)
{
    auto v = resolved("view v of shop {\n  include **\n  exclude person\n}\n");
    EXPECT_EQ(ids(v),
        (std::vector<std::string> { "bank", "bank.gateway", "shop", "shop.api", "shop.web" }));
}

TEST(Neighbours, AnExcludedParentTakesTheNeighboursInsideIt)
{
    const std::vector<std::string> rest { "customer", "shop", "shop.api", "shop.web" };
    EXPECT_EQ(ids(resolved("view v of shop {\n  include **\n  exclude bank\n}\n")), rest);
    // The tag is only on the bank, which the view draws as the gateway's outline.
    EXPECT_EQ(
        ids(resolved("view v of shop {\n  include **\n  exclude tag \"partner\"\n}\n")), rest);
}

TEST(Neighbours, AViewsOwnElementAndWhatItIsInAreExcludedAlone)
{
    // The view is of what they hold, so only their outlines go.
    EXPECT_EQ(ids(resolved("view v of shop {\n  include **\n  exclude shop\n}\n")),
        (std::vector<std::string> { "bank", "bank.gateway", "customer", "shop.api", "shop.web" }));
    const std::string api = "view v of shop.api {\n  include **\n";
    EXPECT_EQ(ids(resolved(api + "}\n")),
        (std::vector<std::string> {
            "bank", "bank.gateway", "shop", "shop.api", "shop.api.orders", "shop.web" }));
    EXPECT_EQ(ids(resolved(api + "  exclude shop\n}\n")),
        (std::vector<std::string> {
            "bank", "bank.gateway", "shop.api", "shop.api.orders", "shop.web" }));
    // A kind picks the shop as well as the bank, whose gateway goes with it.
    EXPECT_EQ(ids(resolved(api + "  exclude system\n}\n")),
        (std::vector<std::string> { "shop.api", "shop.api.orders", "shop.web" }));
}

TEST(Neighbours, AnExcludedNeighbourTakesItsParentWithIt)
{
    auto v = resolved("view v of shop {\n  include **\n  exclude bank.gateway\n}\n");
    EXPECT_EQ(ids(v), (std::vector<std::string> { "customer", "shop", "shop.api", "shop.web" }));
}

TEST(Neighbours, WithoutAScopeTwoStarsAreOne)
{
    auto one = resolved("view v {\n  include *\n}\n");
    auto two = resolved("view v {\n  include **\n}\n");
    EXPECT_EQ(ids(one), ids(two));
    EXPECT_EQ(lines(one), lines(two));
}

TEST(Neighbours, TheFormatterKeepsTwoStars)
{
    auto r = parsed("view v of shop {\n  include **\n}\n");
    ASSERT_TRUE(r.diagnostics.empty());
    EXPECT_NE(dsl::print(r.model).find("include **\n"), std::string::npos);
}

TEST(Neighbours, AScopeWithoutChildrenStillShowsItsNeighbours)
{
    auto r = parsed("view v of mail {\n  include **\n}\n");
    EXPECT_TRUE(messages(r).empty());
    auto v = test::ok(resolve_view(r.model, "v"));
    EXPECT_EQ(ids(v), (std::vector<std::string> { "bank", "bank.ledger", "mail" }));
}

TEST(Neighbours, ExcludeTwoStarsIsAWarning)
{
    auto r = parsed("view v of shop {\n  include **\n  exclude **\n}\n");
    auto w = messages(r);
    ASSERT_EQ(w.size(), 1u);
    EXPECT_NE(w[0].find("`exclude **` is `exclude *`"), std::string::npos);
}

TEST(IdleSelectors, AKindThatPicksNothingInTheViewIsAWarning)
{
    auto r = parsed("view v of shop {\n  include * database\n  exclude person\n}\n");
    auto w = messages(r);
    ASSERT_EQ(w.size(), 2u);
    EXPECT_EQ(w[0], "No element in view \"v\" is a database, so this adds nothing");
    EXPECT_EQ(w[1], "No element in view \"v\" is a person, so this removes nothing");
}

TEST(IdleSelectors, ATagThatPicksNothingIsAWarning)
{
    auto r = parsed("view v of shop {\n  include * tag \"legacy\"\n  exclude "
                    "container tag \"x\"\n}\n");
    auto w = messages(r);
    ASSERT_EQ(w.size(), 2u);
    EXPECT_EQ(w[0], "No element in view \"v\" has the tag \"legacy\", so this adds nothing");
    EXPECT_EQ(w[1], "No container in view \"v\" has the tag \"x\", so this removes nothing");
}

TEST(IdleSelectors, ExcludePicksAKindAmongTheNeighbours)
{
    auto r = parsed("view v of shop {\n  include **\n  exclude person\n}\n");
    EXPECT_TRUE(messages(r).empty());
}

TEST(IdleSelectors, AnExcludeThatTakesOnlyWhatIsInsideDoesSomething)
{
    // No system is drawn, but `shop.web` is in one, so `system` takes something.
    auto r = parsed("view v {\n  include person shop.web\n  exclude system\n}\n");
    EXPECT_EQ(messages(r),
        (std::vector<std::string> {
            "\"shop.web\" is inside \"shop\", which this view excludes, so it is not drawn" }));
    EXPECT_EQ(ids(test::ok(resolve_view(r.model, "v"))), (std::vector<std::string> { "customer" }));
    // The shop is the view's own element, which takes nothing with it, and is not drawn.
    EXPECT_EQ(messages(parsed("view v of shop {\n  include *\n  exclude system\n}\n")),
        (std::vector<std::string> {
            "No element in view \"v\" is a system, so this removes nothing" }));
}

TEST(Neighbours, AnExcludeByKindDoesNotDependOnWhatElseIsDrawn)
{
    // The bank is drawn only as an outline round the gateway, so `system` must not need it to take
    // a neighbour deeper in the bank.
    auto view_of = [](const std::string& lines) {
        auto r = dsl::parse("model {\n  shop = system {\n    api = container\n  }\n"
                            "  bank = system {\n    gate = container\n    core = container {\n"
                            "      ledger = component\n    }\n  }\n  shop.api -> bank.core.ledger\n"
            + lines + "}\nview v of shop.api {\n  include **\n  exclude system\n}\n");
        EXPECT_TRUE(messages(r).empty());
        return ids(test::ok(resolve_view(r.model, "v")));
    };
    EXPECT_EQ(view_of(""), (std::vector<std::string> { "shop.api" }));
    EXPECT_EQ(view_of("  shop.api -> bank.gate\n"), (std::vector<std::string> { "shop.api" }));
}

TEST(CoveredIncludes, ANameInsideAnExcludedContainerIsAWarning)
{
    using Messages = std::vector<std::string>;
    auto r = parsed("view v {\n  include customer shop.web\n  include shop.api.orders mail\n"
                    "  exclude shop\n}\n");
    EXPECT_EQ(messages(r),
        (Messages { "\"shop.web\" is inside \"shop\", which this view excludes, so it is not drawn",
            "\"shop.api.orders\" is inside \"shop\", which this view excludes, so it is not "
            "drawn" }));
    EXPECT_EQ(r.diagnostics[1].line, 25); // where the name is
    // Picked by a kind, which names the nearest one it takes.
    EXPECT_EQ(messages(parsed("view v {\n  include * shop.api.orders\n  exclude container\n}\n")),
        (Messages {
            "\"shop.api.orders\" is inside \"shop.api\", which this view excludes, so it is "
            "not drawn" }));
    // Not the element `exclude` names itself, nor what is inside the view's own element.
    EXPECT_TRUE(messages(parsed("view v {\n  include customer mail\n  exclude mail\n}\n")).empty());
    EXPECT_TRUE(
        messages(parsed("view v of shop {\n  include ** shop.web\n  exclude shop\n}\n")).empty());
}

TEST(CoveredIncludes, AKindOrATagWhoseEveryElementGoesIsAWarning)
{
    using Messages = std::vector<std::string>;
    EXPECT_EQ(messages(parsed("view v {\n  include person container\n  exclude system\n}\n")),
        (Messages { "Every container in view \"v\" is excluded, or inside an element that is, "
                    "such as \"shop\", so this adds nothing" }));
    EXPECT_EQ(messages(dsl::parse(
                  "model {\n  u = person\n  a = system {\n    b = container tag \"x\"\n"
                  "  }\n}\nview v {\n  include u\n  include tag \"x\"\n  exclude a\n}\n")),
        (Messages { "Every element in view \"v\" with the tag \"x\" is excluded, or inside an "
                    "element that is, such as \"a\", so this adds nothing" }));
    // One of them stays, or each is excluded itself, as `include person` with `exclude person`.
    EXPECT_TRUE(
        messages(parsed("view v {\n  include person container\n  exclude shop\n}\n")).empty());
    EXPECT_TRUE(messages(parsed("view v {\n  include person mail\n  exclude person\n}\n")).empty());
}

// The lowering looks at the selectors of every view on every keystroke.
TEST(Cost, ExcludingByTagInManyViewsTakesLinearTime)
{
    auto document = [](int n) {
        std::string model = "model {\n", views;
        for (int i = 0; i < n; ++i) {
            const std::string s = "s" + std::to_string(i);
            model += "  " + s + " = system tag \"t" + std::to_string(i) + "\" {\n";
            for (int c = 0; c < 10; ++c) {
                model += "    c" + std::to_string(c) + " = container\n";
            }
            model += "  }\n";
            views += "view v" + std::to_string(i) + " of " + s + " {\n  include * " + s
                + ".c5\n  exclude tag \"a\" tag \"b\"\n}\n";
        }
        // One view with a selector for each system.
        views += "view all {\n  include s0.c0\n  exclude";
        for (int i = 1; i < n; ++i) {
            views += " tag \"t" + std::to_string(i) + "\"";
        }
        return model + "}\n" + views + "\n}\n";
    };
    auto seconds = [](const std::string& source) {
        return test::fastest_seconds([&] {
            const auto r = dsl::parse(source);
            EXPECT_EQ(test::ok(resolve_view(r.model, "all")).elements.size(), 1u);
        });
    };
    const double small = seconds(document(40)), large = seconds(document(320));
    // Eight times the document: linear is about 8 times, quadratic about 64.
    EXPECT_LT(large, 24 * small + 0.01) << small << " s for 40, " << large << " s for 320";
}

TEST(Cost, ManyWaysToOneOwnerOfPortsTakeLinearTime)
{
    // One element with n ports, reached n times: by a scenario's steps, by the ports' tag, by its
    // name, and as a neighbour. Nothing has the tag `exclude` names, so every way is walked to its
    // end.
    auto document = [](int n, int way) {
        std::string ports, steps, lines, names;
        for (int i = 0; i < n; ++i) {
            const std::string port = "a.p" + std::to_string(i);
            ports += "    p" + std::to_string(i) + " = port tag \"p\"\n";
            steps += "    b -> " + port + "\n";
            lines += "  " + port + " -> s.c\n";
            names += " a";
        }
        const std::string views[] = {
            "view v of calls {\n  layout layered\n",
            "view v {\n  include tag \"p\"\n",
            "view v {\n  include" + names + "\n",
            "view v of s {\n  include **\n",
        };
        return "model {\n  a = container {\n" + ports + "  }\n  b = person\n  s = system {\n"
            + "    c = container\n  }\n" + (way == 3 ? lines : "") + "  calls = scenario {\n"
            + (way == 0 ? steps : "    b -> a\n") + "  }\n}\n" + views[way]
            + "  exclude tag \"none\"\n}\n";
    };
    for (int way = 0; way < 4; ++way) {
        auto seconds = [&](int n) {
            const std::string source = document(n, way);
            return test::fastest_seconds([&] {
                const auto r = dsl::parse(source);
                ASSERT_EQ(r.diagnostics.size(), 1u) << source.substr(0, 200);
                EXPECT_NE(r.diagnostics[0].message.find("removes nothing"), std::string::npos);
            });
        };
        const double small = seconds(150), large = seconds(1200);
        // Eight times the ports: linear is about 8 times, quadratic about 64.
        EXPECT_LT(large, 24 * small + 0.01)
            << "way " << way << ": " << small << " s for 150, " << large << " s for 1200";
    }
}

TEST(Cost, ManyWildcardsOrNamesInAViewTakeLinearTime)
{
    auto document = [](int n) {
        std::string model = "model {\n", stars, names;
        for (int i = 0; i < n; ++i) {
            model += "  c" + std::to_string(i) + " = container tag \"x\"\n";
            stars += " *";
            names += " c" + std::to_string(i);
        }
        return model + "}\nview v {\n  include tag \"x\"\n  include" + stars + "\n  exclude" + stars
            + "\n}\nview named {\n  include" + names + "\n  exclude person\n}\n";
    };
    auto seconds = [](const std::string& source) {
        return test::fastest_seconds([&] {
            const auto r = dsl::parse(source);
            EXPECT_TRUE(test::ok(resolve_view(r.model, "v")).elements.empty());
        });
    };
    const double small = seconds(document(200)), large = seconds(document(1600));
    // Eight times the elements, the stars and the names: linear is about 8 times, quadratic
    // about 64.
    EXPECT_LT(large, 24 * small + 0.01) << small << " s for 200, " << large << " s for 1600";
}

TEST(IdleSelectors, AnUnknownKindIsReportedOnce)
{
    auto r = parsed("view v of shop {\n  include * contaner tag \"x\"\n}\n");
    auto w = messages(r);
    ASSERT_EQ(w.size(), 1u);
    EXPECT_NE(w[0].find("did you mean container?"), std::string::npos);
}

TEST(IdleSelectors, ALibraryKindTheLibraryLacksIsAWarning)
{
    auto r = dsl::parse("import \"uml\"\nmodel {\n  a = uml:class \"A\"\n}\nview v "
                        "{\n  include uml:nosuch\n}\n");
    auto w = messages(r);
    ASSERT_EQ(w.size(), 1u);
    EXPECT_EQ(w[0], "No element in view \"v\" is a uml:nosuch, so this adds nothing");
}

TEST(Neighbours, AScopeAncestorComesInAsANeighboursParent)
{
    // The web app is a neighbour of the API, and the shop, its parent, is the outline round it,
    // so it holds the API's outline too.
    auto r = parsed("view v of shop.api {\n  include **\n}\n");
    auto members = ViewResolver(r.model, *r.model.views.find("v")).members();
    EXPECT_TRUE(members.outlines.contains("shop"));
    auto v = test::ok(resolve_view(r.model, "v"));
    EXPECT_EQ(ids(v),
        (std::vector<std::string> {
            "bank", "bank.gateway", "shop", "shop.api", "shop.api.orders", "shop.web" }));
}

TEST(Neighbours, ExcludeByKindTakesAnElementNamedInInclude)
{
    // `exclude` removes from whatever the view holds, the elements `include` names too.
    auto v = resolved("view v of shop {\n  include * customer\n  exclude person\n}\n");
    EXPECT_EQ(ids(v), (std::vector<std::string> { "shop.api", "shop.web" }));
}

TEST(Neighbours, ExcludeByKindTakesAScenariosParticipant)
{
    auto r = dsl::parse(std::string(kShop).substr(0, std::string(kShop).rfind('}'))
        + "  buy = scenario {\n    customer -> shop.web \"buys\"\n  }\n}\n"
          "view v of buy {\n  exclude person\n}\n");
    auto v = test::ok(resolve_view(r.model, "v"));
    EXPECT_EQ(ids(v), (std::vector<std::string> { "shop.web" }));
    // The lowering warns that the excluded participant's steps are not drawn, and not that the
    // selector removes nothing.
    for (const auto& m : messages(r)) {
        EXPECT_EQ(m.find("removes nothing"), std::string::npos) << m;
    }
}

TEST(Neighbours, ParentsInACycleEndTheWalks)
{
    // A model read from JSON is not checked for cycles: x and y are each other's parent.
    auto json = Json::parse(R"({
    "elements": {
      "s": {"id": "s", "kind": "system", "name": "S", "parent": "p"},
      "p": {"id": "p", "kind": "system", "name": "P", "parent": "q"},
      "q": {"id": "q", "kind": "system", "name": "Q", "parent": "p"},
      "s.a": {"id": "s.a", "kind": "container", "name": "A", "parent": "s"},
      "x": {"id": "x", "kind": "container", "name": "X", "parent": "y"},
      "y": {"id": "y", "kind": "container", "name": "Y", "parent": "x"}
    },
    "relationships": {
      "r1": {"id": "r1", "source": {"element": "s.a"}, "target": {"element": "x"}},
      "r2": {"id": "r2", "source": {"element": "y"}, "target": {"element": "q"}}
    },
    "views": {"v": {"id": "v", "scope": "s", "include": ["**"]}}
  })");
    ASSERT_TRUE(json.ok());
    auto model = model_from_json(*json);
    ASSERT_TRUE(model.ok());
    auto v = test::ok(resolve_view(*model, "v"));
    EXPECT_EQ(ids(v), (std::vector<std::string> { "s", "s.a", "x", "y" }));
}

TEST(IdleSelectors, EachRepeatOfASelectorIsReportedOnce)
{
    auto r = parsed("view v of shop {\n  include * database database\n}\n");
    EXPECT_EQ(messages(r).size(), 2u);
}

TEST(Cost, NeighboursAreFoundInLinearTime)
{
    // One system with a line out to a component of every container of every other system: as
    // many neighbours as parents, which a scan of the neighbours per parent shows first.
    auto document = [](int systems) {
        std::string model = "model {\n  hub = system {\n    core = container\n  }\n";
        for (int s = 0; s < systems; ++s) {
            std::string sys = "s" + std::to_string(s);
            model += "  " + sys + " = system {\n";
            for (int c = 0; c < 10; ++c) {
                model
                    += "    c" + std::to_string(c) + " = container {\n      k = component\n    }\n";
            }
            model += "  }\n";
            for (int c = 0; c < 10; ++c) {
                model += "  hub.core -> " + sys + ".c" + std::to_string(c) + ".k\n";
            }
        }
        return model + "}\nview v of hub {\n  include **\n  exclude person\n}\n";
    };
    auto seconds = [](const std::string& source) {
        double best = 1e9;
        for (int run = 0; run < 3; ++run) {
            // The parse checks the exclude selector against the neighbours too.
            auto start = std::chrono::steady_clock::now();
            auto r = dsl::parse(source);
            auto v = resolve_view(r.model, "v");
            std::chrono::duration<double> took = std::chrono::steady_clock::now() - start;
            best = std::min(best, took.count());
            EXPECT_TRUE(v.ok());
        }
        return best;
    };
    // Large enough that the small case is well above the timer's noise, in a Release build too.
    double small = seconds(document(50));
    double large = seconds(document(200));
    EXPECT_LT(large, 8 * small + 0.002)
        << small << " s for 500 neighbours, " << large << " s for 2000";
}

TEST(IdleSelectors, TheQuickCheckAgreesWithTheWholeView)
{
    for (const char* body :
        { "include * database\n  exclude person", "include **\n  exclude person component",
            "include * customer\n  exclude person tag \"x\"", "include container\n  exclude system",
            "include **\n  exclude tag \"external\" container", "include **\n  exclude system",
            "include **\n  exclude component database person",
            // Only the bank, the gateway's outline, has the tag.
            "include **\n  exclude tag \"partner\"", "include container\n  exclude tag \"partner\"",
            "include bank.ledger\n  exclude system", "include *\n  exclude system container" }) {
        auto r = parsed(std::string("view v of shop {\n  ") + body + "\n}\n");
        const View& view = *r.model.views.find("v");
        auto quick = ViewResolver(r.model, view).idle_selectors();
        auto whole = ViewResolver(r.model, view).members().idle;
        ASSERT_EQ(quick.size(), whole.size()) << body;
        for (std::size_t i = 0; i < quick.size(); ++i) {
            EXPECT_EQ(quick[i].include, whole[i].include) << body;
            EXPECT_EQ(quick[i].selector, whole[i].selector) << body;
        }
    }
}

TEST(IdleSelectors, TheQuickCheckAgreesOnThePortsOfAScenariosView)
{
    // In a sequence a port the view names stands for its owner's lifeline, unless a step names it;
    // on the boxes each participant is drawn with its ports.
    const std::string model = R"(model {
  g = system {
    a = container {
      p = port
      q = port
    }
  }
  b = person
  s = scenario {
    g.a -> b "x"
    b -> g.a.q "y"
  }
}
)";
    using Selectors = std::vector<std::string>;
    const Selectors none, port { "kind:port" };
    const std::vector<std::pair<std::string, Selectors>> cases {
        { "include g.a.p b\n  exclude port", port },
        { "include g.a.p b\n  exclude system", none },
        { "include g.a.q b\n  exclude port", none },
        { "include g.a g.a.p b\n  exclude port", none },
        { "include g.a b\n  exclude port container", port },
        { "exclude port", none },
        { "exclude port\n  layout layered", none },
        { "include g.a b\n  exclude port\n  layout layered", none },
        { "include g.a.p b\n  exclude container\n  layout layered", none },
    };
    // Only a port takes part, which on the boxes brings its owner, with the owner's other ports.
    const std::string port_only = R"(model {
  g = system {
    a = container {
      p = port tag "x"
      q = port
    }
  }
  b = person
  s = scenario {
    b -> g.a.q "y"
  }
}
)";
    std::vector<std::pair<std::string, Selectors>> documents;
    for (const auto& [body, idle] : cases) {
        documents.emplace_back(model + "view v of s {\n  " + body + "\n}\n", idle);
    }
    documents.emplace_back(
        port_only + "view v of s {\n  exclude tag \"x\"\n  layout layered\n}\n", none);
    documents.emplace_back(
        port_only + "view v of s {\n  exclude tag \"x\"\n}\n", Selectors { "tag:x" });
    for (const auto& [body, idle] : documents) {
        const auto r = dsl::parse(body);
        const View* view = r.model.views.find("v");
        ASSERT_NE(view, nullptr) << body;
        auto selectors = [](const std::vector<ViewMembers::Idle>& found) {
            Selectors out;
            for (const auto& i : found) {
                out.push_back(i.selector);
            }
            return out;
        };
        EXPECT_EQ(selectors(ViewResolver(r.model, *view).members().idle), idle) << body;
        EXPECT_EQ(selectors(ViewResolver(r.model, *view).idle_selectors()), idle) << body;
    }
}

TEST(IdleSelectors, TheQuickCheckAgreesOnAScenariosView)
{
    std::string model = kShop;
    model = model.substr(0, model.rfind('}'))
        + "  buy = scenario {\n    customer -> shop.web \"buys\"\n  }\n}\n";
    for (const char* body :
        { "exclude person", "exclude system", "include shop.api\n  exclude person container",
            "exclude component\n  layout layered", "exclude system person\n  layout layered",
            "include shop.web\n  exclude system tag \"partner\"\n  layout layered" }) {
        auto r = dsl::parse(model + "view v of buy {\n  " + body + "\n}\n");
        const View& view = *r.model.views.find("v");
        auto quick = ViewResolver(r.model, view).idle_selectors();
        auto whole = ViewResolver(r.model, view).members().idle;
        ASSERT_EQ(quick.size(), whole.size()) << body;
        for (std::size_t i = 0; i < quick.size(); ++i) {
            EXPECT_EQ(quick[i].include, whole[i].include) << body;
            EXPECT_EQ(quick[i].selector, whole[i].selector) << body;
        }
    }
}

TEST(Neighbours, ANeighbourTheViewNamesKeepsItsParentsOutline)
{
    auto r = dsl::parse(std::string(kShop) + "view w of shop { include * ** bank.gateway }\n");
    auto members = ViewResolver(r.model, *r.model.views.find("w")).members();
    EXPECT_TRUE(members.outlines.contains("bank"));
}

} // namespace neighbours_test
