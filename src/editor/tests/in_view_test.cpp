// What a view shows, edited from the canvas: an added element joins a view that lists its
// elements, and Remove from This View leaves elements out of one view.

#include <gtest/gtest.h>

#include <algorithm>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "diadraw/editor/editor.hpp"
#include "helpers.hpp"

namespace in_view_test {

using namespace dd;
using namespace dd::editor;

namespace {

    const std::string kModel = R"(model {
  shop = system "Shop" {
    web = container "Web" {
      cart = component "Cart"
    }
    db = database "Orders"
  }
  user = person "User"
  mail = system "Mail"
  user -> shop.web
  shop.web -> mail
}

)";
    /// Another view, which no edit of `v` may touch.
    const std::string kOther = "view other { include user mail }\n\n";

    Selection elements(std::vector<ElementId> ids) { return { std::move(ids), { } }; }

    /// View `v`'s text once `edit` ran on a document of kModel, kOther and `view`; the rest of the
    /// text must stay as it was.
    std::string after(const std::string& view, const std::function<void(Session&)>& edit)
    {
        Session session(kModel + kOther + view);
        edit(session);
        for (const auto& d : session.parsed().diagnostics) {
            EXPECT_NE(d.severity, dsl::Severity::Error) << d.message;
        }
        const std::string& now = session.source();
        const auto at = now.find("view v");
        EXPECT_NE(at, std::string::npos) << now;
        if (at == std::string::npos) {
            return now;
        }
        EXPECT_EQ(now.substr(at - kOther.size(), kOther.size()), kOther);
        return now.substr(at);
    }

    std::string removed(const std::string& view, const Selection& selection)
    {
        return after(view, [&](Session& session) {
            auto update = dd::test::ok(session.remove_from_view("v", selection));
            ASSERT_TRUE(update.has_value());
            EXPECT_TRUE(update->minimal);
            EXPECT_EQ(session.source().substr(0, kModel.size()), kModel);
            // None of the selection is drawn any more.
            auto drawn = dd::test::ok(session.render("v"));
            for (const auto& id : selection.elements) {
                EXPECT_FALSE(std::ranges::any_of(drawn.view.elements, [&](const Element& e) {
                    return e.id == id;
                })) << id;
            }
        });
    }

    std::string created(const std::string& view, const std::string& kind,
        const std::optional<ElementId>& parent = { })
    {
        return after(view, [&](Session& session) {
            auto made = dd::test::ok(session.create(kind, parent, { }, { }, "v"));
            EXPECT_TRUE(made.second.minimal);
        });
    }

} // namespace

TEST(ShowInView, AnAddedElementJoinsAViewThatListsItsElements)
{
    EXPECT_EQ(
        created("view v {\n  include user shop // the main parts\n  layout direction right\n}\n",
            "system"),
        "view v {\n  include user shop system1 // the main parts\n  layout direction right\n}\n");
    // Picked by a kind, or by none of the kinds listed.
    EXPECT_EQ(
        created("view v {\n  include system\n}\n", "system"), "view v {\n  include system\n}\n");
    EXPECT_EQ(created("view v {\n  include system\n}\n", "process"),
        "view v {\n  include system process1\n}\n");
    // Inside the view's scope.
    EXPECT_EQ(created("view v of shop {\n  include web\n}\n", "container", "shop"),
        "view v of shop {\n  include web shop.container1\n}\n");
}

TEST(ShowInView, AViewThatDrawsItAlreadyKeepsItsText)
{
    for (const std::string view :
        { "view v {\n  include *\n}\n", "view v {\n  exclude mail\n}\n" }) {
        EXPECT_EQ(created(view, "system"), view);
    }
    const std::string scoped = "view v of shop {\n  include **\n}\n";
    EXPECT_EQ(created(scoped, "container", "shop"), scoped);
    // A port is drawn with its owner.
    const std::string listed = "view v {\n  include user mail\n}\n";
    EXPECT_EQ(created(listed, "port", "mail"), listed);
}

TEST(ShowInView, LeavesAFilterThatTakesItAlone)
{
    // `exclude` always wins, and a scenario's view draws its participants.
    const std::string view = "view v {\n  include user shop\n  exclude process\n}\n";
    EXPECT_EQ(created(view, "process"), view);
    Session session(R"(model {
  a = service "A"
  b = service "B"
  s = scenario "S" {
    a -> b "hi"
  }
}

view v of s { layout sequence }
)");
    (void)dd::test::ok(session.create("service", { }, { }, { }, "v"));
    EXPECT_NE(session.source().find("view v of s { layout sequence }\n"), std::string::npos)
        << session.source();
}

TEST(ShowInView, WithoutAViewOnlyTheElementIsAdded)
{
    const std::string view = "view v {\n  include user\n}\n";
    for (const std::string_view id : { "", "ghost" }) {
        EXPECT_EQ(
            after(view,
                [&](Session& s) { (void)dd::test::ok(s.create("system", { }, { }, { }, id)); }),
            view);
    }
}

TEST(ShowInView, AnAddedInterfaceAndABatchAreOneChange)
{
    EXPECT_EQ(after("view v {\n  include shop\n}\n",
                  [](Session& session) {
                      const auto made = dd::test::ok(session.add_interface("shop", true, "v"));
                      EXPECT_EQ(made.first, "interface1");
                  }),
        "view v {\n  include shop interface1\n}\n");
    EXPECT_EQ(after("view v {\n  include shop\n}\n",
                  [](Session& session) {
                      int changes = 0;
                      session.set_listener([&](const SessionEvent&) { ++changes; });
                      const op::Batch two { { op::AddElement { make_element("a", "system") },
                          op::AddElement { make_element("b", "system") } } };
                      // An id the model lacks, and one the view draws, are not listed.
                      (void)dd::test::ok(
                          session.apply_shown(two, "v", { "b", "a", "b", "ghost", "shop" }));
                      EXPECT_EQ(changes, 1);
                  }),
        "view v {\n  include shop b a\n}\n");
}

TEST(RemoveFromView, TakesANameFromTheListOrExcludesIt)
{
    EXPECT_EQ(removed("view v {\n  include user shop mail // three\n}\n", elements({ "shop" })),
        "view v {\n  include user mail // three\n}\n");
    EXPECT_EQ(removed("view v {\n  include * // all\n  layout direction right\n}\n",
                  elements({ "mail", "user" })),
        "view v {\n  include * // all\n  exclude user mail\n  layout direction right\n}\n");
    // A kind picks it, and it is named as well.
    EXPECT_EQ(removed("view v {\n  include system mail\n  exclude user\n}\n", elements({ "mail" })),
        "view v {\n  include system\n  exclude user mail\n}\n");
}

TEST(RemoveFromView, AViewLeftWithNothingListedDoesNotShowEverything)
{
    EXPECT_EQ(removed("view v {\n  include user mail\n}\n", elements({ "user", "mail" })),
        "view v {\n  include user mail\n  exclude user mail\n}\n");
}

TEST(RemoveFromView, WhatIsInsideGoesToo)
{
    EXPECT_EQ(removed("view v {\n  include *\n}\n", elements({ "shop" })),
        "view v {\n  include *\n  exclude shop\n}\n");
    EXPECT_EQ(removed("view v {\n  include shop shop.web user\n}\n", elements({ "shop" })),
        "view v {\n  include user\n}\n");
    EXPECT_EQ(removed("view v of shop {\n  include *\n}\n", elements({ "shop.db" })),
        "view v of shop {\n  include *\n  exclude shop.db\n}\n");
    // Listed together with a part, which its name covers.
    EXPECT_EQ(removed("view v {\n  include *\n}\n", elements({ "shop.db", "mail", "shop" })),
        "view v {\n  include *\n  exclude shop mail\n}\n");
}

TEST(RemoveFromView, AViewsOwnElementIsNamedWithWhatItHolds)
{
    // `exclude shop` alone takes only its outline here, and what is inside is what was drawn in it.
    EXPECT_EQ(removed("view v of shop {\n  include **\n}\n", elements({ "shop" })),
        "view v of shop {\n  include **\n  exclude shop shop.web shop.db\n}\n");
}

TEST(RemoveFromView, NamesLeftInTheListAreNotReported)
{
    // The list keeps its last names, but not one that the new `exclude` covers: it would be
    // reported as a name that does nothing.
    auto quiet = [](const std::string& view, const std::string& id) {
        Session session(kModel + view);
        (void)dd::test::ok(session.remove_from_view("v", elements({ id })));
        EXPECT_TRUE(session.parsed().diagnostics.empty()) << session.source();
        return session.source().substr(session.source().find("view v"));
    };
    EXPECT_EQ(quiet("view v {\n  include shop.web shop shop.db\n}\n", "shop"),
        "view v {\n  include shop\n  exclude shop\n}\n");
    // A port brings its owner in without naming it.
    Session session(R"(model {
  a = component {
    p = port
  }
}

view v {
  include a.p
}
)");
    (void)dd::test::ok(session.remove_from_view("v", elements({ "a" })));
    EXPECT_TRUE(session.parsed().diagnostics.empty());
    EXPECT_EQ(session.source().substr(session.source().find("view v")),
        "view v {\n  include a\n  exclude a\n}\n");
}

// The view is of the innermost of many nested elements, each drawn as the outline of a neighbour:
// all of those go alone, and are found without working out the view once for each.
TEST(Cost, RemovingNestedOutlinesFromAViewWorksItOutOnce)
{
    auto seconds = [](int depth) {
        Model m;
        std::string parent;
        View v;
        for (int i = 0; i < depth; ++i) {
            const std::string k = std::to_string(i);
            const auto in = parent.empty() ? std::optional<ElementId> { } : parent;
            m.elements.set("a" + k, make_element("a" + k, "container", { }, in));
            m.elements.set("n" + k, make_element("n" + k, "component", { }, "a" + k));
            parent = "a" + k;
        }
        for (int i = 0; i < depth; ++i) {
            const std::string k = std::to_string(i);
            m.relationships.set("r" + k, make_relationship("r" + k, { parent }, { "n" + k }));
        }
        v.id = "v";
        v.scope = parent;
        v.include = { "**" };
        m.views.set("v", v);
        return dd::test::fastest_seconds([&] {
            const auto done = dd::test::ok(
                remove_from_view_operation(m, "v", elements({ "a0" }), KindBaseResolver { }));
            ASSERT_TRUE(done.has_value());
            const auto& set = std::get<op::SetSelectors>(*done);
            EXPECT_EQ(set.exclude.size(), 2u * static_cast<unsigned>(depth));
        });
    };
    const double small = seconds(50), large = seconds(400);
    // Eight times the depth. Working the view out walks up from each neighbour, eight times as far
    // too, so up to 64 times is as it should be; doing it for each level would be 512.
    EXPECT_LT(large, 150 * small + 0.02) << small << " s for 50, " << large << " s for 400";
}

TEST(RemoveFromView, WorksWhenParentsFormACycle)
{
    Model m;
    m.elements.set("a", make_element("a", "container", { }, "b"));
    m.elements.set("b", make_element("b", "container", { }, "a"));
    View v;
    v.id = "v";
    v.include = { "*" };
    m.views.set("v", v);
    const auto done
        = dd::test::ok(remove_from_view_operation(m, "v", elements({ "a" }), KindBaseResolver { }));
    ASSERT_TRUE(done.has_value());
    EXPECT_EQ(std::get<op::SetSelectors>(*done).exclude, (std::vector<Selector> { "a" }));
}

TEST(RemoveFromView, APortGoesWithItsOwner)
{
    Session session(R"(model {
  a = component {
    p = port
  }
  b = component
}

view v {
  include a.p b
}
)");
    auto update = dd::test::ok(session.remove_from_view("v", elements({ "a" })));
    ASSERT_TRUE(update.has_value());
    EXPECT_EQ(session.source().substr(session.source().find("view")), "view v {\n  include b\n}\n");
    session.set_source(
        session.source().substr(0, session.source().find("view")) + "view v {\n  include *\n}\n");
    update = dd::test::ok(session.remove_from_view("v", elements({ "a" })));
    ASSERT_TRUE(update.has_value());
    EXPECT_EQ(session.source().substr(session.source().find("view")),
        "view v {\n  include *\n  exclude a\n}\n");
    // A port alone.
    session.set_source(
        session.source().substr(0, session.source().find("view")) + "view v {\n  include *\n}\n");
    (void)dd::test::ok(session.remove_from_view("v", elements({ "a.p" })));
    EXPECT_EQ(session.source().substr(session.source().find("view")),
        "view v {\n  include *\n  exclude a.p\n}\n");
}

TEST(RemoveFromView, WhatTheViewSaysAboutThemAloneGoes)
{
    EXPECT_EQ(removed(R"(view v {
  include user shop mail
  layout fixed
  // where they are
  pin user at 0, 0
  pin mail at 200, 0 // far right
  size mail 100, 50
  align user shop mail
  align user mail
  route user -> shop.web via 10, 20
  route shop.web -> mail via 30, 40
  note "Sends it" right of mail
  note "Buys" left of user
  box "Both" around shop mail
  box "One" around mail
  text "Title"
}
)",
                  elements({ "mail" })),
        R"(view v {
  include user shop
  layout fixed
  // where they are
  pin user at 0, 0
  align user shop
  route user -> shop.web via 10, 20
  note "Buys" left of user
  box "Both" around shop mail
  text "Title"
}
)");
}

TEST(RemoveFromView, ARouteGoesWithTheContainerItsLineIsDrawnTo)
{
    // `web` is not drawn, so its lines end at `shop`.
    EXPECT_EQ(removed("view v {\n  include user shop\n  route user -> shop.web via 10, 20\n}\n",
                  elements({ "shop" })),
        "view v {\n  include user\n}\n");
}

TEST(RemoveFromView, AConnectorKeepsItsOtherEnd)
{
    const std::string view = "view v {\n  include *\n  connector \"A\" shop.web -> mail\n}\n";
    EXPECT_EQ(removed(view, elements({ "mail" })),
        "view v {\n  include *\n  exclude mail\n  connector \"A\" shop.web -> mail\n}\n");
    EXPECT_EQ(removed(view, elements({ "mail", "shop.web" })),
        "view v {\n  include *\n  exclude shop.web mail\n}\n");
}

TEST(RemoveFromView, SelectedGroupsAndNotesGo)
{
    Session session(R"(model {
  group "G" {
    a = process
    group "H" {
      b = process
    }
  }
  c = process
}

view v {
  include *
  note "On C" below c
  text "Title"
}
)");
    Selection selection;
    selection.groups = { session.model().groups.begin()->id };
    selection.decorations = { 1 };
    ASSERT_TRUE(dd::test::ok(session.remove_from_view("v", selection)).has_value());
    EXPECT_EQ(session.source().substr(session.source().find("view")),
        "view v {\n  include *\n  exclude a b\n  note \"On C\" below c\n}\n");
}

TEST(RemoveFromView, WritesOutAnImpliedView)
{
    Session session(kModel);
    ASSERT_TRUE(
        dd::test::ok(session.remove_from_view("default", elements({ "mail" }))).has_value());
    EXPECT_EQ(session.source(),
        kModel.substr(0, kModel.size() - 1) + "\nview default {\n  include *\n  exclude mail\n}\n");
}

TEST(RemoveFromView, ALifelineLeavesItsScenariosView)
{
    Session session(R"(model {
  a = service "A"
  b = service "B"
  s = scenario "S" {
    a -> b "hi"
  }
}

view v of s {
  layout sequence
}
)");
    ASSERT_TRUE(dd::test::ok(session.remove_from_view("v", elements({ "b" }))).has_value());
    EXPECT_EQ(session.source().substr(session.source().find("view")),
        "view v of s {\n  layout sequence\n  exclude b\n}\n");
}

TEST(RemoveFromView, NothingToRemove)
{
    Session session(kModel + "view v {\n  include user\n}\n");
    const std::string source = session.source();
    EXPECT_FALSE(dd::test::ok(session.remove_from_view("v", elements({ "mail" }))).has_value());
    EXPECT_FALSE(dd::test::ok(session.remove_from_view("v", { })).has_value());
    Selection line;
    line.relationships = { "shop.web->mail" };
    EXPECT_FALSE(dd::test::ok(session.remove_from_view("v", line)).has_value());
    EXPECT_EQ(session.remove_from_view("ghost", elements({ "user" })).error().message,
        "View \"ghost\" not found");
    EXPECT_EQ(session.remove_from_view("v", elements({ "ghost" })).error().message,
        "Element \"ghost\" not found");
    // A notation's box for a line (`:pay`).
    EXPECT_EQ(session.remove_from_view("v", elements({ ":pay" })).error().message,
        "This box is a line drawn by the view's notation, and a view cannot leave out a line");
    EXPECT_EQ(session.source(), source);
}

} // namespace in_view_test
