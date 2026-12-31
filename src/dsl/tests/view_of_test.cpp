// SetViewOf and SetAutonumber: what a view is of and whether it numbers its messages, edited where
// they are written.

#include <algorithm>
#include <chrono>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "helpers.hpp"

namespace view_of_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    const std::string kModel = R"(model {
  shop = system "Shop" {
    db = database "Orders"
    web = container "Web" {
      api = component "API"
    }
    web -> db "reads"
  }
  db = database "Stock"
  mail = system "Mail" {
    queue1 = queue "Out"
  }
  user = person "User"
  user -> shop.web "browses"
  login = scenario "Log in" {
    user -> shop.web "name"
    shop.web -> shop.db "find"
  }
  logout = scenario "Log out" {
    user -> shop.web "bye"
  }
}

)";

    /// The view's text after `op`, which must take no reprint, change nothing outside the view,
    /// give no new error and come back whole.
    std::string edited(const std::string& view, const Operation& op)
    {
        const std::string source = kModel + view;
        const auto before = parse(source);
        auto r = update_source(source, op);
        if (!r.ok()) {
            return "refused: " + r.error().message;
        }
        EXPECT_TRUE(r->minimal) << r->source;
        for (const auto& d : r->result.diagnostics) {
            EXPECT_NE(d.severity, Severity::Error) << d.message;
        }
        const auto applied = dd::test::ok(apply_operation(before.model, op));
        EXPECT_EQ(r->result.model.views, applied.views) << r->source;
        EXPECT_EQ(apply_edits(source, r->edits), r->source);
        for (std::size_t i = 1; i < r->edits.size(); ++i) {
            EXPECT_GE(r->edits[i].from, r->edits[i - 1].to) << view;
        }
        // The view as it was, put back into the new text.
        EXPECT_EQ(before.model.views.size(), 1u);
        const auto back = dd::test::ok(
            update_source(r->source, op::ReplaceView { *before.model.views.begin() }));
        EXPECT_EQ(back.result.model.views, before.model.views) << back.source;
        EXPECT_EQ(r->source.substr(0, kModel.size()), kModel);
        return r->source.substr(std::min(kModel.size(), r->source.size()));
    }

    std::string of(const std::string& view, std::optional<ElementId> scope,
        std::optional<ElementId> scenario = std::nullopt)
    {
        return edited(view, op::SetViewOf { "v", std::move(scope), std::move(scenario) });
    }

    std::string numbered(const std::string& view, bool on)
    {
        return edited(view, op::SetAutonumber { "v", on });
    }

} // namespace

TEST(ViewOf, WritesTheElementAfterTheName)
{
    EXPECT_EQ(of(R"(// the main picture
view v { // all of it
  include **   // and its neighbours
  layout tree direction right
}
)",
                  "shop"),
        R"(// the main picture
view v of shop { // all of it
  include **   // and its neighbours
  layout tree direction right
}
)");
    EXPECT_EQ(of("view v of shop {\n  include *\n}\n", "shop.web"),
        "view v of shop.web {\n  include *\n}\n");
    EXPECT_EQ(of("view v of .shop { }\n", "mail"), "view v of mail { }\n");
    EXPECT_EQ(of("view v of shop { // c\n}\n", std::nullopt), "view v { // c\n}\n");
    EXPECT_EQ(of("view v of  shop{ }\n", std::nullopt), "view v{ }\n");
    EXPECT_EQ(of("view v of shop { }\n", "shop"), "view v of shop { }\n");
}

TEST(ViewOf, KeepsNamingTheSameElements)
{
    // `web` and `db` read from the shop; `mail` and `.db` read the same from anywhere.
    const std::string view = R"(view v of shop {
  include web db mail .db tag "x"   // db is the orders
  exclude user
  pin db below web                  // under it
  order web db
  route user -> web via 10, 20
  note "Slow" below web
  box "Core" around web db
  route web -> db via 5, 5
}
)";
    EXPECT_EQ(of(view, std::nullopt), R"(view v {
  include shop.web shop.db mail .db tag "x"   // db is the orders
  exclude user
  pin shop.db below shop.web                  // under it
  order shop.web shop.db
  route user -> shop.web via 10, 20
  note "Slow" below shop.web
  box "Core" around shop.web shop.db
  route shop.web -> shop.db via 5, 5
}
)");
    // From inside the web container the shop's own names still read; back out they need not change.
    EXPECT_EQ(of("view v of shop {\n  include web db\n}\n", "shop.web"),
        "view v of shop.web {\n  include web db\n}\n");
    // A name that would find another element from the new place is anchored.
    EXPECT_EQ(of("view v {\n  include db shop.db\n}\n", "shop"),
        "view v of shop {\n  include .db shop.db\n}\n");
}

TEST(ViewOf, BecomesAScenariosSequence)
{
    EXPECT_EQ(of(R"(view v {
  include *   // everything
  layout direction right spacing 40
  note "Hi" below user
}
)",
                  std::nullopt, "login"),
        R"(view v of login {
  note "Hi" below user
}
)");
    // What it lists by name, and a layout that is not the usual one, stay.
    EXPECT_EQ(of("view v of shop {\n  include web db\n  layout tree\n}\n", std::nullopt, "login"),
        "view v of login {\n  include shop.web shop.db\n  layout tree\n}\n");
    EXPECT_EQ(of("view v of shop {\n}\n", std::nullopt, "login"), "view v of login {\n}\n");
    EXPECT_EQ(
        of("view v of login {\n  autonumber\n  order user shop.web\n}\n", std::nullopt, "logout"),
        "view v of logout {\n  autonumber\n  order user shop.web\n}\n");
    // Of two layouts the one that did not count does not start to.
    EXPECT_EQ(of("view v {\n  layout tree\n  // why\n  layout layered direction right\n}\n",
                  std::nullopt, "login"),
        "view v of login {\n  // why\n}\n");
    EXPECT_EQ(
        of("view v {\n  layout direction right\n  layout ghostly\n}\n", std::nullopt, "login"),
        "view v of login {\n}\n");
}

TEST(ViewOf, KeepsCommentsInItsHead)
{
    EXPECT_EQ(of("view v /* a */ of /* b */ shop /* c */ {\n}\n", std::nullopt),
        "view v /* a */ /* b */ /* c */ {\n}\n");
    EXPECT_EQ(of("view v of // b\n  shop {\n}\n", std::nullopt), "view v // b\n {\n}\n");
    EXPECT_EQ(of("view v of // b\n  shop {\n}\n", "mail"), "view v of // b\n  mail {\n}\n");
    EXPECT_EQ(of("view v\r\n  of shop\r\n{\r\n  include *   // all\r\n}\r\n", std::nullopt),
        "view v\r\n{\r\n  include *   // all\r\n}\r\n");
}

TEST(ViewOf, StopsBeingAScenarios)
{
    EXPECT_EQ(of(R"(view v of login {
  autonumber   // 1, 2, 3
  exclude user
}
)",
                  std::nullopt),
        R"(view v {
  exclude user
}
)");
    EXPECT_EQ(of("view v of login {\n  layout sequence\n}\n", "shop"), "view v of shop {\n}\n");
    EXPECT_EQ(
        of("view v of login {\n  include user shop.web\n  layout layered direction right\n}\n",
            "shop"),
        "view v of shop {\n  include user shop.web\n  layout layered direction right\n}\n");
}

TEST(ViewOf, RefusesWhatIsNotThere)
{
    EXPECT_EQ(of("view v { }\n", "ghost"), "refused: Scope \"ghost\" of view \"v\" not found");
    EXPECT_EQ(of("view v { }\n", std::nullopt, "shop"),
        "refused: Scenario \"shop\" of view \"v\" not found");
    EXPECT_EQ(of("view v { }\n", "shop", "login"),
        "refused: View \"v\" is of a scenario and of an element");
    EXPECT_EQ(edited("view v { }\n", op::SetViewOf { "w", "shop", std::nullopt }),
        "refused: View \"w\" not found");
}

TEST(ViewOf, KeepsANameThatIsAnError)
{
    const std::string source = kModel + "view v of shop {\n  include * ghost web\n}\n";
    auto r = dd::test::ok(update_source(source, op::SetViewOf { "v", "mail", std::nullopt }));
    EXPECT_TRUE(r.minimal);
    EXPECT_EQ(r.source.substr(kModel.size()), "view v of mail {\n  include * ghost shop.web\n}\n");
}

// What the text says already and nothing read: from another place it finds something. The line is
// the person's, and says now what it was written to say.
TEST(ViewOf, LetsANameThatFoundNothingFindItsElement)
{
    auto changed = [](const std::string& view, const op::SetViewOf& op) {
        const std::string source = kModel + view;
        auto r = dd::test::ok(update_source(source, op));
        EXPECT_TRUE(r.minimal) << r.source;
        EXPECT_EQ(r.model, r.result.model);
        EXPECT_EQ(apply_edits(source, r.edits), r.source);
        return std::pair(r.source.substr(kModel.size()), *r.result.model.views.find("v"));
    };
    {
        const auto [text, view] = changed(R"(view v {
  include user web   // the front
  exclude api
  pin user below web
  note "Slow" right of web
}
)",
            { "v", "shop", std::nullopt });
        EXPECT_EQ(text, R"(view v of shop {
  include user web   // the front
  exclude api
  pin user below web
  note "Slow" right of web
}
)");
        EXPECT_EQ(view.include, (std::vector<Selector> { "user", "shop.web" }));
        EXPECT_EQ(view.exclude, std::vector<Selector> { });
        EXPECT_EQ(view.hints.size(), 1U);
        EXPECT_EQ(view.decorations.size(), 1U);
    }
    {
        // Nothing it listed was found, so it showed everything.
        const auto [text, view]
            = changed("view v {\n  include web\n}\n", { "v", "shop", std::nullopt });
        EXPECT_EQ(text, "view v of shop {\n  include web\n}\n");
        EXPECT_EQ(view.include, std::vector<Selector> { "shop.web" });
    }
    {
        const auto [text, view]
            = changed("view v {\n  autonumber   // 1, 2\n}\n", { "v", std::nullopt, "login" });
        EXPECT_EQ(text, "view v of login {\n  autonumber   // 1, 2\n}\n");
        EXPECT_EQ(view.autonumber, std::optional(true));
    }
    // Between two views that number nothing, it says nothing in either.
    EXPECT_EQ(of("view v of shop {\n  autonumber   // later\n  include web\n}\n", "shop.web"),
        "view v of shop.web {\n  autonumber   // later\n  include web\n}\n");
}

// A line's name has no spelling that an element of its name nearer to the view does not hide.
TEST(ViewOf, RefusesToHideALinesName)
{
    const std::string source = R"(model {
  a = system "A"
  b = system "B"
  why = system "Why"
  go = a -> b
  why -> go "explains"
  shop = system "Shop" {
    go = container "Go"
  }
}
view v {
  route why -> go via 10, 20   // keep me
}
)";
    // Also when printing the text again would drop an error that has nothing to do with it.
    for (const std::string& also :
        { std::string(), std::string("view w {\n  include a ghost\n}\n") }) {
        const auto r = update_source(source + also, op::SetViewOf { "v", "shop", std::nullopt });
        ASSERT_FALSE(r);
        EXPECT_EQ(r.error().message,
            "The text could not keep this edit: in view \"v\", \"go\" would be the element shop.go "
            "and not the line of that name; give one of them another name first");
    }
}

// Another edit that would leave a name with nothing to say it by.
TEST(ViewOf, AnElementThatHidesALinesNameIsRefusedToo)
{
    const std::string source = R"(model {
  a = system "A"
  why = system "Why"
  go = a -> why
  why -> go "explains"
  shop = system "Shop" {
    x = container "X"
  }
}
view v of shop {
  route why -> go via 10, 20   // keep me
}
view w {
  include a ghost
}
)";
    Element go;
    go.id = "shop.go";
    go.name = "Go";
    go.kind = "container";
    go.parent = "shop";
    const auto r = update_source(source, op::AddElement { go });
    ASSERT_FALSE(r);
    EXPECT_EQ(r.error().message,
        "The text could not keep this edit: in view \"v\", \"go\" would be the element shop.go "
        "and not the line of that name; give one of them another name first");
}

// What is refused for a reason of its own names the line that would change.
TEST(ViewOf, ALineThatDoesNotReadBackIsNamed)
{
    // A place that is not finite is no number of the language.
    const std::string source = "model {\n  a = system\n}\nview v {\n  include *\n}\n";
    const op::AddHint add { "v",
        PinAtHint { "a", 0, std::numeric_limits<double>::infinity(), { }, { } }, { } };
    const auto alone = update_source(source, add);
    ASSERT_FALSE(alone);
    EXPECT_EQ(alone.error().message,
        "The text could not keep this edit, which would add an error to it: Expected a number, "
        "found \"null\"");
    // Nor does a view of elements have numbers, which gives a warning and no error.
    View numbered;
    numbered.id = "w";
    numbered.include = { "*" };
    numbered.autonumber = true;
    const auto r = update_source(source, op::AddView { numbered });
    ASSERT_FALSE(r);
    EXPECT_EQ(r.error().message,
        "The text could not keep this edit: \"autonumber\" would not read the same");
}

// A `;` is an error, and an edit that takes the statement before it takes it too: left alone, less
// indented than the next line, it would take that line in.
TEST(ViewOf, TakesAStraySemicolonWithItsLine)
{
    auto off = [](const std::string& view) {
        auto r = dd::test::ok(update_source(kModel + view, op::SetAutonumber { "v", false }));
        EXPECT_TRUE(r.minimal) << r.source;
        return r.source.substr(kModel.size());
    };
    EXPECT_EQ(off("view v of login {\n  autonumber;   // 1, 2\n  exclude user   // later\n}\n"),
        "view v of login {\n  exclude user   // later\n}\n");
    EXPECT_EQ(off("view v of login {\n  autonumber ;\n  exclude user\n}\n"),
        "view v of login {\n  exclude user\n}\n");
    // What follows it on the line did not count and does not start to.
    EXPECT_EQ(off("view v of login { autonumber; exclude user }\n"),
        "view v of login {; exclude user }\n");
    EXPECT_EQ(off("view v of login {\n  autonumber; exclude user\n  exclude mail\n}\n"),
        "view v of login {\n  ; exclude user\n  exclude mail\n}\n");
    // Another stray sign stays, where it was.
    EXPECT_EQ(off("view v of login {\n  autonumber,\n  exclude user   // later\n}\n"),
        "view v of login {\n  ,\n  exclude user   // later\n}\n");
    const auto all = dd::test::ok(update_source(
        kModel + "view v {\n  include *;\n  layout direction right;\n  exclude user\n}\n",
        op::SetViewOf { "v", std::nullopt, "login" }));
    EXPECT_EQ(all.source.substr(kModel.size()), "view v of login {\n  exclude user\n}\n");
    EXPECT_TRUE(all.minimal);
}

// The names a view writes again are looked up once each: `tag` is a word that ends a clause, which
// an edit elsewhere in the text looks for among all the elements.
TEST(Cost, SetsWhatAViewIsOfInLinearTime)
{
    auto document = [](int n) {
        std::string model = "model {\n  o = system {\n    a = container {\n      tag = component\n"
                            "      a = component {\n        tag = component\n      }\n    }\n";
        std::string view = "view v of o {\n";
        for (int i = 0; i < n; ++i) {
            const std::string k = std::to_string(i);
            model += "    e" + k + " = container\n";
            view += "  pin e" + k + " below a.tag\n  note \"N\" below a.tag\n";
        }
        return model + "  }\n}\n" + view + "}\n";
    };
    auto seconds = [](const std::string& source) {
        const auto r = parse(source);
        double best = 1e9;
        for (int run = 0; run < 3; ++run) {
            const auto start = std::chrono::steady_clock::now();
            const auto set = update_source(source, op::SetViewOf { "v", "o.a", std::nullopt }, &r);
            best = std::min(best,
                std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
            EXPECT_TRUE(set.ok() && set->minimal && set->edits.size() > 2);
        }
        return best;
    };
    // Eight times the names among eight times the elements.
    const double small = seconds(document(250)), large = seconds(document(2000));
    EXPECT_LT(large, 16 * small + 0.01) << small << " s for 250, " << large << " s for 2000";
}

TEST(ViewAutonumber, IsAStatementOfItsOwn)
{
    EXPECT_EQ(numbered("view v of login {\n  order user shop.web   // left to right\n}\n", true),
        "view v of login {\n  order user shop.web   // left to right\n  autonumber\n}\n");
    EXPECT_EQ(numbered("view v of login { }\n", true), "view v of login { autonumber }\n");
    EXPECT_EQ(
        numbered("view v of login {\n  autonumber   // 1, 2\n  // why\n  autonumber\n}\n", false),
        "view v of login {\n  // why\n}\n");
    EXPECT_EQ(numbered("view v of login {\n  autonumber\n}\n", true),
        "view v of login {\n  autonumber\n}\n");
    EXPECT_EQ(numbered("view v of login { }\n", false), "view v of login { }\n");
    EXPECT_EQ(numbered("view v { }\n", true),
        "refused: View \"v\" has no messages to number: it is not a scenario's view");
}

} // namespace view_of_test
