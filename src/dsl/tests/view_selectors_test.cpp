// SetSelectors: a view's `include` and `exclude` lines edited where they stand.

#include <algorithm>
#include <string>
#include <vector>

#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "helpers.hpp"

namespace view_selectors_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    const std::string kModel = R"(model {
  shop = system "Shop" {
    db = database "Orders"
    web = container "Web"
  }
  db = database "Stock"
  mail = system "Mail" tag "old"
  user = person "User"
}

)";

    /// The view's text after its lists are set to these, which must take no reprint, move no other
    /// line and read back as they were asked for.
    std::string set(const std::string& view, const std::vector<Selector>& include,
        const std::vector<Selector>& exclude)
    {
        const std::string source = kModel + view;
        const Model before = parse(source).model;
        const ViewId id = before.views.begin()->id;
        auto r = update_source(source, op::SetSelectors { id, include, exclude });
        if (!r.ok()) {
            return "refused: " + r.error().message;
        }
        EXPECT_TRUE(r->minimal) << r->source;
        for (const auto& d : r->result.diagnostics) {
            EXPECT_NE(d.severity, Severity::Error) << d.message;
        }
        const View& after = *r->result.model.views.find(id);
        EXPECT_EQ(after.include, include);
        EXPECT_EQ(after.exclude, exclude);
        EXPECT_EQ(apply_edits(source, r->edits), r->source);
        // An editor's transaction takes them only when no two touch the same place.
        for (std::size_t i = 1; i < r->edits.size(); ++i) {
            EXPECT_GE(r->edits[i].from, r->edits[i - 1].to) << view;
            EXPECT_GT(r->edits[i].from, r->edits[i - 1].from) << view;
        }
        // Undo in an editor takes the edits back; the operation's inverse gives the same lists.
        auto inverse
            = dd::test::ok(apply_operation(before, op::SetSelectors { id, include, exclude }));
        auto back = dd::test::ok(update_source(r->source, inverse.inverse));
        EXPECT_EQ(back.result.model.views, before.views);
        EXPECT_EQ(r->source.substr(0, kModel.size()), kModel);
        return r->source.substr(std::min(kModel.size(), r->source.size()));
    }

} // namespace

TEST(ViewSelectors, AddsAnExcludeBelowTheInclude)
{
    EXPECT_EQ(set(R"(view all {
  // what everybody sees
  include *   // all of it

  layout layered direction right
  pin mail below shop
}
)",
                  { "*" }, { "user", "mail" }),
        R"(view all {
  // what everybody sees
  include *   // all of it
  exclude user mail

  layout layered direction right
  pin mail below shop
}
)");
}

TEST(ViewSelectors, AddsAndTakesNamesWhereTheListsStand)
{
    const std::string view = R"(view some {
  include shop   user mail   // the main parts
  include person // everybody
  exclude shop.db shop.web // inside
}
)";
    // A new name goes on after the last one.
    EXPECT_EQ(set(view, { "shop", "user", "mail", "kind:person", "db" }, { "shop.db", "shop.web" }),
        R"(view some {
  include shop   user mail   // the main parts
  include person db // everybody
  exclude shop.db shop.web // inside
}
)");
    // One that goes takes the blanks before it.
    EXPECT_EQ(set(view, { "shop", "mail", "kind:person" }, { "shop.db" }),
        R"(view some {
  include shop mail   // the main parts
  include person // everybody
  exclude shop.db // inside
}
)");
    EXPECT_EQ(set(view, { "user", "mail", "kind:person" }, { "shop.web" }),
        R"(view some {
  include   user mail   // the main parts
  include person // everybody
  exclude shop.web // inside
}
)");
    // A statement with nothing left goes with its line; a new name takes the place of one that
    // goes.
    EXPECT_EQ(set(view, { "shop", "db" }, { }), R"(view some {
  include shop   db   // the main parts
}
)");
    EXPECT_EQ(set(view, { "db", "mail" }, { "shop.db", "user" }), R"(view some {
  include db mail // everybody
  exclude shop.db user // inside
}
)");
}

TEST(ViewSelectors, WritesTheListsOfAViewWithout)
{
    // Without an `include` the view has `*`, which is written once something joins it.
    EXPECT_EQ(set("view all {\n  layout direction right\n}\n", { "*" }, { "mail" }),
        "view all {\n  layout direction right\n  exclude mail\n}\n");
    EXPECT_EQ(set("view all {\n  exclude mail\n}\n", { "shop", "db" }, { "mail" }),
        "view all {\n  exclude mail\n  include shop db\n}\n");
    EXPECT_EQ(set("view all { }\n", { "shop" }, { "db" }),
        "view all {\n  include shop\n  exclude db\n}\n");
    // A one-line body takes a second statement on a line of its own.
    EXPECT_EQ(set("view all { include * }\n", { "*" }, { "mail" }),
        "view all {\n  include *\n  exclude mail\n}\n");
    EXPECT_EQ(set("view all { include shop mail }\n", { "shop", "user" }, { }),
        "view all { include shop user }\n");
    EXPECT_EQ(set("view all {\n  include *\n  exclude mail // noisy\n}\n", { "*" }, { }),
        "view all {\n  include *\n}\n");
}

TEST(ViewSelectors, NamesAnElementForTheView)
{
    // In a view of `shop`, `db` is `shop.db`.
    EXPECT_EQ(
        set("view inside of shop {\n  include web\n}\n", { "shop.web", "db", "shop.db" }, { }),
        "view inside of shop {\n  include web .db shop.db\n}\n");
}

TEST(ViewSelectors, WritesATagOfItsOwnApartFromANameBeforeIt)
{
    // `mail tag "old"` would read as the kind `mail` with that tag.
    EXPECT_EQ(set("view v {\n  include mail // it\n  exclude user\n}\n",
                  { "mail", "tag:old", "tag:new", "kind:person" }, { "user", "tag:x" }),
        "view v {\n  include mail // it\n  include tag \"old\" tag \"new\" person\n  exclude "
        "user\n  exclude tag \"x\"\n}\n");
    EXPECT_EQ(set("view v {\n  include mail\n}\n", { "mail", "tag:old" }, { "user", "tag:x" }),
        "view v {\n  include mail\n  include tag \"old\"\n  exclude user\n  exclude tag "
        "\"x\"\n}\n");
    EXPECT_EQ(set("view v {\n  include tag \"old\"\n}\n",
                  { "tag:old", "tag:new", "mail", "kind:person tag:x", "tag:y" }, { }),
        "view v {\n  include tag \"old\" tag \"new\" mail person tag \"x\" tag \"y\"\n}\n");
    // Nor may it end up after one because what stood between them goes.
    EXPECT_EQ(set("view v {\n  include mail user tag \"old\" shop // it\n}\n",
                  { "mail", "tag:old", "shop" }, { }),
        "view v {\n  include mail // it\n  include tag \"old\" shop\n}\n");
    EXPECT_EQ(set("view v {\n  include * user tag \"old\" // it\n}\n", { "*", "tag:old" }, { }),
        "view v {\n  include * tag \"old\" // it\n}\n");
    // The new line goes where a statement that goes stood.
    EXPECT_EQ(set("view v {\n  include mail\n  include user\n}\n", { "mail", "tag:x" }, { }),
        "view v {\n  include mail\n  include tag \"x\"\n}\n");
    // The printer has the same rule: what two statements say stays what it was.
    const std::string source
        = kModel + "view v {\n  include mail\n  include tag \"old\"\n  exclude user\n}\n";
    const Model model = parse(source).model;
    EXPECT_EQ(parse(print(model)).model, model);
}

TEST(ViewSelectors, KeepsANameThatIsAnError)
{
    const std::string source = kModel + "view v {\n  include *\n  exclude ghost mail\n}\n";
    auto r = dd::test::ok(update_source(source, op::SetSelectors { "v", { "*" }, { } }));
    EXPECT_TRUE(r.minimal);
    EXPECT_EQ(r.source, kModel + "view v {\n  include *\n  exclude ghost\n}\n");
}

TEST(ViewSelectors, AScenariosViewGoesBackToItsParticipants)
{
    const std::string source = R"(model {
  a = service "A"
  b = service "B"
  s = scenario "S" { a -> b "hi" }
}

view v of s {
  include a b // both
  layout sequence
}
)";
    auto r = dd::test::ok(update_source(source, op::SetSelectors { "v", { }, { } }));
    EXPECT_TRUE(r.minimal);
    EXPECT_TRUE(r.result.model.views.find("v")->include.empty());
    EXPECT_EQ(r.source.substr(r.source.find("view")), "view v of s {\n  layout sequence\n}\n");
}

} // namespace view_selectors_test
