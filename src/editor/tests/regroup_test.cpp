// Moving an element into a `group` block, out of one and between two: the text it writes, the ids
// that follow, the groups that are left empty and the hints of the views.

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/model/json.hpp"
#include "helpers.hpp"

namespace regroup_test {

using namespace dd;
using dd::editor::Session;

namespace {

    /// The move of `id` into `group`, or out of its groups; nothing when it is there.
    std::optional<Operation> move_of(const std::string& source, const ElementId& id,
        const std::optional<GroupId>& group, ElementId* moved = nullptr)
    {
        const dsl::ParseResult parsed = dsl::parse(source);
        return test::ok(editor::IdRename(parsed).regroup_element(id, group, moved));
    }

    /// `source` with `id` moved into `group`, or out of its groups: the text reads back as the
    /// model the operation makes, with every id, and only the lines it is about change.
    std::string moved(const std::string& source, const ElementId& id,
        const std::optional<GroupId>& group, ElementId* now = nullptr)
    {
        const auto op = move_of(source, id, group, now);
        if (!op) {
            test::stop("nothing to move");
        }
        const dsl::ParseResult parsed = dsl::parse(source);
        const auto update = test::ok(dsl::update_source(source, *op, &parsed));
        EXPECT_TRUE(update.minimal) << update.source;
        EXPECT_EQ(dsl::apply_edits(source, update.edits), update.source);
        // The operation keeps the groups in their order; the text has them where they stand.
        Model made = update.model;
        OrderedMap<Group> groups;
        for (const Group& g : update.result.model.groups) {
            EXPECT_TRUE(made.groups.contains(g.id)) << g.id;
            groups.set(g.id, made.groups.get(g.id));
        }
        EXPECT_EQ(groups.size(), made.groups.size());
        made.groups = groups;
        EXPECT_EQ(to_json(update.result.model).dump(), to_json(made).dump()) << update.source;
        EXPECT_EQ(test::ok(operation_from_json(to_json(*op))), *op);
        return update.source;
    }

    /// Why moving `id` into `group` is refused.
    std::string refused(
        const std::string& source, const ElementId& id, const std::optional<GroupId>& group)
    {
        const dsl::ParseResult parsed = dsl::parse(source);
        const auto op = editor::IdRename(parsed).regroup_element(id, group);
        return op ? "nothing" : op.error().message;
    }

    /// A session with `view` drawn, and the text before each change of it.
    struct Watched {
        Session session;
        std::vector<std::string> before;
        explicit Watched(const std::string& source, std::string_view view = "v")
            : session(source)
        {
            test::ok(session.render(view));
            session.set_listener(
                [this](const editor::SessionEvent& e) { before.emplace_back(e.before); });
        }
    };

    const Box kThere { 500, 400, 100, 60 };

} // namespace

TEST(Regroup, GoesLastInTheGroupWithItsComments)
{
    EXPECT_EQ(moved(R"(model {
  // What people see.
  web = container "Web" { // the site
    page = component "Page"
    /* two
       lines */
  } // ours

  group "Backend" {
    api = container "API"

    db = database "Orders"
  } // behind the wall
  web.page -> api "asks"
}
)",
                  "web", "Backend"),
        R"(model {
  group "Backend" {
    api = container "API"

    db = database "Orders"
    // What people see.
    web = container "Web" { // the site
      page = component "Page"
      /* two
         lines */
    } // ours
  } // behind the wall
  web.page -> api "asks"
}
)");
}

TEST(Regroup, ComesOutRightAfterTheBlock)
{
    const std::string source = R"(model {
  group "Company" {
    hr = process "HR"
    group "Lab" { // upstairs
      x = process "X" // first
      y = process "Y"
    } // closed
    boss = person
  }

  user = person
  user -> x
}
)";
    const std::string outer = moved(source, "x", "Company");
    EXPECT_EQ(outer, R"(model {
  group "Company" {
    hr = process "HR"
    group "Lab" { // upstairs
      y = process "Y"
    } // closed
    x = process "X" // first
    boss = person
  }

  user = person
  user -> x
}
)");
    const std::string out = moved(source, "x", std::nullopt);
    EXPECT_EQ(out, R"(model {
  group "Company" {
    hr = process "HR"
    group "Lab" { // upstairs
      y = process "Y"
    } // closed
    boss = person
  }
  x = process "X" // first

  user = person
  user -> x
}
)");
    // Another group's block is not left: it goes last in that.
    EXPECT_EQ(moved(outer, "x", "Company/Lab"), R"(model {
  group "Company" {
    hr = process "HR"
    group "Lab" { // upstairs
      y = process "Y"
      x = process "X" // first
    } // closed
    boss = person
  }

  user = person
  user -> x
}
)");
}

TEST(Regroup, KeepsItsPlaceWhenItWasAloneInTheGroup)
{
    const std::string source = "model {\n  a = process\n  group \"G\" {\n    b = process\n  }\n"
                               "  c = process\n}\n";
    // The operation leaves the block: Session::regroup dissolves it.
    EXPECT_EQ(moved(source, "b", std::nullopt),
        "model {\n  a = process\n  group \"G\" {\n  }\n  b = process\n  c = process\n}\n");
}

TEST(Regroup, TakesCommentsBesideItAndSaysTheSameInItsStrings)
{
    // Tabs in the group, two spaces round it; a line of the text less deep than its statement.
    const std::string source = "model {\n"
                               "  group \"G\" {\n"
                               "  \t\ta = process\n"
                               "  \t\t/* why */ b = process description \"\"\"\n"
                               "  \t\t  one\n"
                               "\n"
                               " two\n"
                               "  \t\t\"\"\" /* b */ // and more\n"
                               "  } /* ends\n"
                               "       here */\n"
                               "  c = process\n"
                               "}\n";
    const std::string out = moved(source, "b", std::nullopt);
    EXPECT_NE(out.find("  } /* ends\n       here */\n  /* why */ b = process"), std::string::npos)
        << out;
    EXPECT_NE(out.find("\"\"\" /* b */ // and more\n  c = process\n"), std::string::npos) << out;
    const std::string back = moved(out, "b", "G");
    EXPECT_NE(back.find("  \t\ta = process\n  \t\t/* why */ b = process"), std::string::npos)
        << back;
}

TEST(Regroup, GoesAfterTheGroupsInItsGroup)
{
    const std::string source = "model {\n  a = process\n  group \"G\" {\n    b = process\n"
                               "    group \"H\" {\n      c = process\n    }\n  }\n}\n";
    EXPECT_EQ(moved(source, "a", "G"),
        "model {\n  group \"G\" {\n    b = process\n    group \"H\" {\n      c = process\n    }\n"
        "    a = process\n  }\n}\n");
}

TEST(Regroup, KeepsAwayFromACommentThatEndsTheBlock)
{
    // The comment is not about `a`, so a blank line keeps them apart, and it stays.
    const std::string source
        = "model {\n  group \"G\" {\n    b = process\n    // Next year: search.\n"
          "  }\n  a = process\n}\n";
    const std::string in = moved(source, "a", "G");
    EXPECT_EQ(in,
        "model {\n  group \"G\" {\n    b = process\n    // Next year: search.\n\n    a = process\n"
        "  }\n}\n");
    EXPECT_EQ(moved(in, "a", std::nullopt), source);
}

TEST(Regroup, StandsAsDeepAsTheStatementsOfItsNewBody)
{
    // The line of the block says nothing about that: the `{` round it is on it too.
    EXPECT_EQ(moved("model { group \"G\" {\n    a = process\n    b = process\n  }\n"
                    "  c = process\n}\n",
                  "a", std::nullopt),
        "model { group \"G\" {\n    b = process\n  }\n  a = process\n  c = process\n}\n");
    // Not so a comment from the line above.
    EXPECT_EQ(moved("model\n{\n    /* one\n    two */ group \"G\" {\n      a = process\n      b = "
                    "process }\n}\n",
                  "a", std::nullopt),
        "model\n{\n    /* one\n    two */ group \"G\" {\n      b = process }\n    a = "
        "process\n}\n");
    // With no other there, the `}` of the block does.
    EXPECT_EQ(moved("model { group \"G\" {\n    a = process\n    b = process\n  }\n}\n", "a",
                  std::nullopt),
        "model { group \"G\" {\n    b = process\n  }\n  a = process\n}\n");
    EXPECT_EQ(
        moved("model { group \"G\" {\n    a = process\n    b = process }\n}\n", "a", std::nullopt),
        "model { group \"G\" {\n    b = process }\n  a = process\n}\n");
    EXPECT_EQ(
        moved("model { group \"G\" {\n    a = process\n    b = process\n}\n    c = process\n}\n",
            "a", std::nullopt),
        "model { group \"G\" {\n    b = process\n}\n    a = process\n    c = process\n}\n");
}

TEST(Regroup, TakesTheLinesDeclaredInItAndTheirNumbers)
{
    // `a -> b` stands three times: the one inside `s` moves past another, or before one.
    const std::string source = R"(model {
  s = system {
    x = container
    a -> b "in s"
  }
  a = process
  b = process
  a -> b "between"
  group "G" {
    c = process
  }
  a -> b "last"
}

view v {
  include *
}
)";
    const auto op = move_of(source, "s", "G");
    ASSERT_TRUE(op);
    const auto& move = std::get<op::MoveElement>(*op);
    EXPECT_EQ(move.lines, std::vector<RelationshipId> { "a->b" });
    EXPECT_EQ(move.after_line, "a->b#2");
    EXPECT_EQ(move.relationships,
        (std::map<RelationshipId, RelationshipId> { { "a->b", "a->b#2" }, { "a->b#2", "a->b" } }));
    const std::string in = moved(source, "s", "G");
    moved(in, "s", std::nullopt);
}

TEST(Regroup, GoesIntoTheContainerOfTheGroup)
{
    const std::string source = R"(model {
  web = container "Web" {
    group "Pages" {
      home = component
    }
  }
  shop = system "Shop" {
    group "Data" {
      db = database
    }
  }
  user = person
  user -> web.home
  web -> shop.db
}

view v {
  include web shop
  route web -> shop.db via 10, 20
}
)";
    ElementId now;
    const std::string in = moved(source, "web", "shop/Data", &now);
    EXPECT_EQ(now, "shop.web");
    EXPECT_EQ(in, R"(model {
  shop = system "Shop" {
    group "Data" {
      db = database
      web = container "Web" {
        group "Pages" {
          home = component
        }
      }
    }
  }
  user = person
  user -> shop.web.home
  shop.web -> shop.db
}

view v {
  include shop.web shop
  route shop.web -> shop.db via 10, 20
}
)");
    // Out of the group it stays in the container.
    EXPECT_NE(moved(in, "shop.web", std::nullopt, &now).find("    }\n    web = container"),
        std::string::npos);
    EXPECT_EQ(now, "shop.web");
}

TEST(Regroup, ReadsABlockOnOneLine)
{
    const std::string source
        = "model {\n  a = process\n  group \"G\" { b = process }\n  c = process\n}\n";
    EXPECT_EQ(moved(source, "a", "G"),
        "model {\n  group \"G\" {\n    b = process\n    a = process\n  }\n  c = process\n}\n");
    EXPECT_EQ(moved("model { group \"G\" { a = process } }\n", "a", std::nullopt),
        "model {\n  group \"G\" { }\n  a = process\n}\n");
}

TEST(Regroup, FindsTheGroupByItsIdInTheText)
{
    // Of two groups of one name, the second gets the number.
    const std::string source = "model {\n  group \"G\" {\n    a = process\n  }\n  group \"G\" {\n"
                               "    b = process\n  }\n  c = process\n}\n";
    EXPECT_NE(
        moved(source, "c", "G#2").find("    b = process\n    c = process\n"), std::string::npos);
}

TEST(Regroup, DoesNothingWhereItIsAndSaysWhatCannotMove)
{
    const std::string source = R"(model {
  a = process
  s = system {
    a = process
    group "G" {
      c = process
    }
  }
}
)";
    EXPECT_FALSE(move_of(source, "s.c", "s/G"));
    EXPECT_FALSE(move_of(source, "a", std::nullopt));
    EXPECT_EQ(refused(source, "s", "s/G"), "\"s\" cannot go into itself");
    EXPECT_EQ(refused(source, "s.c", "G"), "Group \"G\" not found");
    EXPECT_EQ(refused(source, "nobody", "s/G"), "Element \"nobody\" not found");
    EXPECT_NE(refused(source, "a", "s/G").find("There is already an element \"a\" in \"s\""),
        std::string::npos);
}

TEST(RegroupSession, IsOneChangeAndDissolvesWhatItLeavesEmpty)
{
    const std::string source = R"(model {
  group "G" {
    // Kept.
    a = process
  }
  group "G" {
    group "Inner" {
      b = process // beside
    }
  }
  s = system {
    c = process
  }
  group "G" {
    d = process
  }
}

view v {
  include **
}
)";
    Watched w(source);
    // Both groups round it go; the third takes the number of the second.
    const auto done = test::ok(w.session.regroup("v", "b", "G", kThere));
    ASSERT_TRUE(done);
    EXPECT_EQ(done->id, "b");
    EXPECT_EQ(w.session.source(), R"(model {
  group "G" {
    // Kept.
    a = process
    b = process // beside
  }
  s = system {
    c = process
  }
  group "G" {
    d = process
  }
}

view v {
  include **
}
)");
    EXPECT_EQ(w.before, std::vector { source });
    const auto drawn = test::ok(w.session.render("v"));
    EXPECT_TRUE(drawn.geometry.nodes.contains(group_node_id("G#2")));
    EXPECT_FALSE(drawn.geometry.nodes.contains(group_node_id("G#3")));
    EXPECT_FALSE(drawn.geometry.nodes.contains(group_node_id("G#2/Inner")));

    // The same into a container, and out of the group into none.
    EXPECT_EQ(test::ok(w.session.reparent("v", "d", "s", kThere))->id, "s.d");
    EXPECT_EQ(w.session.parsed().model.groups.keys(), std::vector<GroupId> { "G" });
    test::ok(w.session.regroup("v", "a", std::nullopt, kThere));
    test::ok(w.session.regroup("v", "b", std::nullopt, kThere));
    EXPECT_EQ(w.session.source(), R"(model {
  b = process // beside
  // Kept.
  a = process
  s = system {
    c = process
    d = process
  }
}

view v {
  include **
}
)");
}

TEST(RegroupSession, KeepsAGroupWithAnythingInIt)
{
    Watched w(R"(model {
  group "G" {
    a = process
    group "H" {
      b = process
    }
  }
}

view v {
  include *
  exclude b
}
)");
    // What the view leaves out counts.
    test::ok(w.session.regroup("v", "a", std::nullopt, kThere));
    EXPECT_EQ(w.session.parsed().model.groups.keys(), (std::vector<GroupId> { "G", "G/H" }));
}

TEST(RegroupSession, KeepsAGroupWithAMistakeInIt)
{
    // The model has no `db`, but the block does.
    const std::string source
        = "model {\n  group \"G\" {\n    group \"H\" {\n      a = process\n    }\n"
          "    db = \"Orders\"\n  }\n  s = system {\n    c = process\n  }\n}\n"
          "\nview v {\n  include **\n}\n";
    Watched w(source);
    ASSERT_FALSE(w.session.parsed().diagnostics.empty());
    test::ok(w.session.reparent("v", "a", "s", kThere));
    EXPECT_EQ(w.session.source(),
        "model {\n  group \"G\" {\n    db = \"Orders\"\n  }\n  s = system {\n    c = process\n"
        "    a = process\n  }\n}\n\nview v {\n  include **\n}\n");
}

TEST(RegroupSession, WhatADissolvedBlockLeavesStaysApartFromTheNext)
{
    // Its comments are about the group, not about `b`, and would go with `b` next time.
    const auto emptied = [](const std::string& block) {
        Watched w("model {\n  s = system\n" + block + "  // Paid by the month.\n  b = process\n}\n"
            + "\nview v {\n  include **\n}\n");
        test::ok(w.session.reparent("v", "a", "s", kThere));
        const std::string& now = w.session.source();
        const std::size_t from = now.find("  }\n") + 4;
        return now.substr(from, now.find("  // Paid") - from);
    };
    EXPECT_EQ(emptied("  // Ours.\n  group \"G\" {\n    a = process\n  }\n"), "  // Ours.\n\n");
    EXPECT_EQ(emptied("  // Ours.\n  group \"G\" { a = process }\n"), "  // Ours.\n\n");
    EXPECT_EQ(emptied("  group \"G\" { // Ours.\n    a = process\n  } // Closed.\n"),
        "  // Ours.\n  // Closed.\n\n");
    EXPECT_EQ(emptied("  group \"G\" { a = process } // Ours.\n"), "  // Ours.\n\n");
    EXPECT_EQ(emptied("  group \"G\" {\n    a = process\n\n    // Ours.\n  }\n"), "  // Ours.\n\n");
    EXPECT_EQ(emptied("  /* Ours. */ group \"G\" {\n    a = process\n  }\n"), "  /* Ours. */\n\n");
    EXPECT_EQ(emptied("  group \"G\" /* Ours. */ { a = process }\n"), "  /* Ours. */\n\n");
    // With a line declared in it, and with a group that goes too.
    EXPECT_EQ(emptied("  group \"G\" {\n    a = process\n    s -> b\n    // Ours.\n  }\n"),
        "  s -> b\n  // Ours.\n\n");
    EXPECT_EQ(emptied("  group \"G\" {\n    a = process\n    s -> b\n  } // Closed.\n"),
        "  s -> b\n  // Closed.\n\n");
    EXPECT_EQ(
        emptied(
            "  group \"G\" {\n    group \"H\" {\n      a = process\n    }\n    // Ours.\n  }\n"),
        "  // Ours.\n\n");
    // Above a line that stays, the comment stays as it was.
    EXPECT_EQ(emptied("  // Ours.\n  group \"G\" {\n    a = process\n    s -> b\n  }\n"),
        "  // Ours.\n  s -> b\n");
    // A blank line that is there does, and none comes where there is no comment.
    EXPECT_EQ(emptied("  // Ours.\n  group \"G\" {\n    a = process\n  }\n\n"), "  // Ours.\n\n");
    EXPECT_EQ(emptied("  group \"G\" {\n    a = process\n  }\n"), "");
    EXPECT_EQ(emptied("  group \"G\" {\n    a = process\n    s -> b\n  }\n"), "  s -> b\n");
}

TEST(RegroupSession, OnlyAGroupThatAMoveEmptiedGetsABlankLine)
{
    // Dissolving a group by its command leaves what it held next to what follows.
    const std::string source = "model {\n  group \"G\" {\n  } // Ours.\n  b = process\n}\n";
    const dsl::ParseResult parsed = dsl::parse(source);
    const auto dissolved = [&](bool emptied) {
        const Operation op { op::Ungroup { { "G" }, { }, { }, emptied } };
        EXPECT_EQ(test::ok(operation_from_json(to_json(op))), op);
        const auto update = test::ok(dsl::update_source(source, op, &parsed));
        EXPECT_TRUE(update.minimal);
        return update.source;
    };
    EXPECT_EQ(dissolved(false), "model {\n  // Ours.\n  b = process\n}\n");
    EXPECT_EQ(dissolved(true), "model {\n  // Ours.\n\n  b = process\n}\n");
    // Nor does one whose comment ends up beside the brace it shared its line with.
    const std::string beside = "model { group \"G\" { } // Ours.\n  b = process\n}\n";
    const dsl::ParseResult read = dsl::parse(beside);
    const Operation op { op::Ungroup { { "G" }, { }, { }, true } };
    EXPECT_EQ(test::ok(dsl::update_source(beside, op, &read)).source,
        "model { // Ours.\n  b = process\n}\n");
}

TEST(RegroupSession, KeepsAGroupThatIsNeverClosed)
{
    Watched w(
        "view v {\n  include **\n}\nmodel {\n  s = system\n  group \"G\" {\n    a = process\n");
    EXPECT_EQ(test::ok(w.session.reparent("v", "a", "s", kThere))->id, "s.a");
    EXPECT_EQ(w.session.source(),
        "view v {\n  include **\n}\nmodel {\n  s = system {\n    a = process\n  }\n  group \"G\" "
        "{\n");
}

TEST(RegroupSession, TheLayoutPlacesItInTheViewOfTheDrop)
{
    const std::string source = R"(model {
  group "G" {
    a = process
    b = process
  }
  c = process
  d = process
  c -> d
}

view v {
  include *
  pin c at 300, 200
  order b c d
  pin d right of c
}

view w {
  include *
  pin c at 300, 200
}

view fixed {
  include *
  layout fixed
  pin c at 300, 200
}
)";
    Watched w(source);
    test::ok(w.session.regroup("v", "c", "G", kThere));
    const auto hints
        = [&](const char* view) { return w.session.parsed().model.views.find(view)->hints; };
    EXPECT_EQ(hints("v"), (std::vector<LayoutHint> { OrderHint { { "b", "d" } } }));
    // The others draw it in the same container as before.
    const std::vector<LayoutHint> pinned { PinAtHint { "c", 300, 200, { }, { } } };
    EXPECT_EQ(hints("w"), pinned);
    EXPECT_EQ(hints("fixed"), pinned);
    EXPECT_TRUE(test::ok(w.session.render("v")).geometry.ignored_hints.empty());
}

TEST(RegroupSession, AFixedViewPinsItWhereItIsLetGo)
{
    const std::string source = R"(model {
  group "G" {
    a = process
    b = process
  }
  s = system {
    c = process {
      x = process
      y = process
      x -> y
    }
    d = process
  }
}

view v {
  include **
  layout fixed
  pin a at 0, 0 size 100, 60
  pin b at 200, 0 size 100, 60 // here
  pin s at 0, 300 size 400, 300
  pin s.c at 20, 40 size 200, 200
  route s.c.x -> s.c.y via 60, 400
}
)";
    Watched w(source);
    test::ok(w.session.regroup("v", "b", std::nullopt, Box { 700, 500, 100, 60 }));
    EXPECT_NE(
        w.session.source().find("  pin b at 700, 500 size 100, 60 // here\n"), std::string::npos)
        << w.session.source();
    // From a container, its place counts from the group's, and what is inside moves with it.
    const auto drawn = test::ok(w.session.render("v"));
    const Box was = *drawn.geometry.nodes.find("s.c");
    const auto done = test::ok(w.session.regroup(
        "v", "s.c", "G", Box { was.x + 100, was.y - 200, was.width, was.height }));
    EXPECT_EQ(done->id, "c");
    const auto after = test::ok(w.session.render("v"));
    EXPECT_EQ(
        *after.geometry.nodes.find("c"), (Box { was.x + 100, was.y - 200, was.width, was.height }));
    EXPECT_NE(w.session.source().find("route c.x -> c.y via 160, 200"), std::string::npos)
        << w.session.source();
    EXPECT_TRUE(after.geometry.ignored_hints.empty());
}

TEST(RegroupSession, DropsOrRefusesWhatStaysInItsPlace)
{
    const std::string source = R"(model {
  group "G" {
    a = process {
      p = port
    }
  }
  b = process
  t = person
}

view v {
  include **
  layout fixed
  pin a at 0, 0
  pin b at 300, 0
}
)";
    Watched w(source);
    // In the group already: a drop.
    test::ok(w.session.regroup("v", "a", "G", Box { 40, 50, 100, 60 }));
    EXPECT_NE(w.session.source().find("  pin a at 40, 50\n"), std::string::npos)
        << w.session.source();
    EXPECT_FALSE(test::ok(w.session.regroup("v", "a", "G")));
    const auto port = w.session.regroup("v", "a.p", std::nullopt, kThere);
    ASSERT_FALSE(port);
    EXPECT_EQ(port.error().message, "A port stays on its element: move the element instead");
    EXPECT_FALSE(w.session.regroup("v", "nobody", "G", kThere));
    EXPECT_FALSE(w.session.regroup("v", "b", "nobody", kThere));
}

TEST(RegroupSession, RefusesARowOfATableAndAGroupInWhatHoldsNothing)
{
    Watched w(R"(kind entity = group { shape table }
kind attribute = component { shape row }
model {
  orders = entity {
    id = attribute
    total = attribute
  }
  group "G" {
    a = process
  }
  alice = person {
    group "T" {
      b = process
    }
  }
}

view v {
  include **
}
)");
    const auto row = w.session.regroup("v", "orders.id", "G", kThere);
    ASSERT_FALSE(row);
    EXPECT_EQ(row.error().message, "A table keeps its rows: move the table instead");
    const auto inside = w.session.regroup("v", "a", "alice/T", kThere);
    ASSERT_FALSE(inside);
    EXPECT_EQ(inside.error().message, "\"alice\" (person) can't contain other elements");
}

// A comment after another on the line of the block's `}` is found without a look for the end of
// that line from each: four times as many take about four times as long.
TEST(Cost, LeavingAGroupTakesLinearTimeInTheCommentsAfterIt)
{
    const auto fastest = [](int comments) {
        std::string source = "model {\n  group \"G\" {\n    a = process\n    b = process\n  }";
        for (int i = 0; i < comments; ++i) {
            source += " /**/";
        }
        source += "\n  c = process\n}\n";
        const dsl::ParseResult parsed = dsl::parse(source);
        const auto op = test::ok(editor::IdRename(parsed).regroup_element("a", std::nullopt));
        return test::fastest_seconds([&] {
            const auto update = test::ok(dsl::update_source(source, *op, &parsed));
            EXPECT_TRUE(update.minimal);
        });
    };
    const double small = fastest(20'000);
    const double large = fastest(80'000);
    EXPECT_LT(large, 7 * small + 0.005)
        << small << " s, then " << large << " s for four times the comments";
}

} // namespace regroup_test
