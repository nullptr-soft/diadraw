// Moving an element into another one (op::MoveElement, the canvas's reparent): the model
// operation and the move back, the ids that follow it, and the text it writes. The declaration is
// cut where it stands and written again in its new parent's body; every reference is written as it
// resolves from where it stands now, and comments and formatting elsewhere stay.

#include <algorithm>
#include <cstddef>
#include <limits>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/model/json.hpp"
#include "helpers.hpp"

namespace reparent_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    /// The move that takes `there`, a move of an element of `before`, back: in front of `next`, or
    /// last in its body.
    op::MoveElement move_back(
        const Operation& there, const Model& before, std::optional<ElementId> next = std::nullopt)
    {
        const auto& move = std::get<op::MoveElement>(there);
        const Element& element = *before.elements.find(move.id);
        op::MoveElement back { (move.parent ? *move.parent + "." : "")
                + move.id.substr(move.id.rfind('.') + 1),
            element.parent, std::move(next), element.group, { }, { } };
        for (const auto& [from, to] : move.relationships) {
            back.relationships[to] = from;
        }
        for (const auto& [from, to] : move.groups) {
            back.groups[to] = from;
        }
        auto renamed = [&](const RelationshipId& id) {
            auto it = move.relationships.find(id);
            return it == move.relationships.end() ? id : it->second;
        };
        for (const auto& line : move.lines) {
            back.lines.push_back(renamed(line));
        }
        if (!move.lines.empty()) {
            for (const auto& line : before.relationships) {
                if (std::ranges::find(move.lines, line.id) != move.lines.end()) {
                    break;
                }
                back.after_line = renamed(line.id);
            }
        }
        return back;
    }

    /// The move the canvas would send, applied to `source`; checks the text reads back as the model
    /// the operation produces, and that the patch was minimal.
    SourceUpdate moved_into(const std::string& source, const ElementId& id,
        const std::optional<ElementId>& parent, ElementId* moved = nullptr, bool minimal = true)
    {
        ParseResult parsed = parse(source);
        auto op = test::ok(editor::IdRename(parsed).move_element(id, parent, moved));
        if (!op) {
            test::stop("nothing to move");
        }
        auto r = test::ok(update_source(source, *op, &parsed));
        for (const auto& d : r.result.diagnostics) {
            EXPECT_NE(d.severity, Severity::Error) << d.message;
        }
        EXPECT_EQ(print(r.result.model), print(r.model));
        EXPECT_EQ(r.result.model.elements.keys(), r.model.elements.keys());
        EXPECT_EQ(r.result.model.relationships.keys(), r.model.relationships.keys());
        EXPECT_EQ(r.minimal, minimal) << r.source;
        return r;
    }

    /// `source` after element `id` is renamed `to`.
    std::string renamed_text(const std::string& source, const ElementId& id, std::string_view to)
    {
        ParseResult parsed = parse(source);
        auto op = test::ok(editor::IdRename(parsed).change_element_id(id, to));
        if (!op) {
            test::stop("nothing to rename");
        }
        return test::ok(update_source(source, *op, &parsed)).source;
    }

    const char* const kShop = R"(// the shop
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"  // the storefront
    db  = database "Orders DB"
    web -> db "writes"
  }
  edge = system "Edge" {
    cdn = container "CDN"
  }
  customer -> shop.web "places order"
}

view all {
  include *
  pin shop.web below customer
}
)";

    // A `;` at the end of its line is an error, and goes with the line; the comment moves with the
    // declaration.
    TEST(Reparent, KeepsWhatIsOnItsLineAfterIt)
    {
        // The stray `;` too, an error of that line alone.
        const std::string source = "model {\n  a = system\n  b = system;  // note; on b\n"
                                   "  c = system {\n    d = container\n  }\n}\n";
        const auto parsed = parse(source);
        const auto op = test::ok(editor::IdRename(parsed).move_element("b", "c", nullptr));
        ASSERT_TRUE(op);
        const auto r = test::ok(update_source(source, *op, &parsed));
        EXPECT_TRUE(r.minimal);
        EXPECT_EQ(r.source,
            "model {\n  a = system\n  c = system {\n    d = container\n"
            "    b = system;  // note; on b\n  }\n}\n");
    }

    TEST(Reparent, KeepsAwayFromACommentThatEndsTheBody)
    {
        const std::string source = "model {\n  s = system {\n    c = process\n    // later\n  }\n"
                                   "  a = process\n\n  /* the end */\n}\n";
        const std::string in = moved_into(source, "a", "s").source;
        EXPECT_EQ(in,
            "model {\n  s = system {\n    c = process\n    // later\n\n    a = process\n  }\n\n"
            "  /* the end */\n}\n");
        EXPECT_EQ(moved_into(in, "s.a", std::nullopt).source,
            "model {\n  s = system {\n    c = process\n    // later\n  }\n\n  /* the end */\n\n"
            "  a = process\n}\n");
    }

    TEST(Reparent, MovesTheDeclarationIntoTheOtherBody)
    {
        ElementId moved;
        auto r = moved_into(kShop, "shop.web", "edge", &moved);
        EXPECT_EQ(moved, "edge.web");
        EXPECT_EQ(r.source, R"(// the shop
model {
  customer = person "Customer"
  shop = system "Shop" {
    db  = database "Orders DB"
    edge.web -> db "writes"
  }
  edge = system "Edge" {
    cdn = container "CDN"
    web = container "Web app"  // the storefront
  }
  customer -> edge.web "places order"
}

view all {
  include *
  pin edge.web below customer
}
)");
        const Element* web = r.model.elements.find("edge.web");
        ASSERT_NE(web, nullptr);
        EXPECT_EQ(web->parent, std::optional<ElementId>("edge"));
        EXPECT_FALSE(r.model.elements.contains("shop.web"));
        EXPECT_TRUE(r.model.relationships.contains("edge.web->shop.db"));
    }

    TEST(Reparent, MovesToTheTopLevel)
    {
        auto r = moved_into(kShop, "shop.db", std::nullopt);
        EXPECT_TRUE(r.model.elements.contains("db"));
        EXPECT_EQ(r.model.elements.find("db")->parent, std::nullopt);
        EXPECT_EQ(r.source, R"(// the shop
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"  // the storefront
    web -> db "writes"
  }
  edge = system "Edge" {
    cdn = container "CDN"
  }
  customer -> shop.web "places order"
  db  = database "Orders DB"
}

view all {
  include *
  pin shop.web below customer
}
)");
    }

    TEST(Reparent, TakesItsChildrenAndRewritesWhatItsBodySays)
    {
        const std::string source = R"(model {
  a = system "A" {
    x = container "X" {
      y = component "Y"
      y -> z
    }
    z = component "Z"
  }
  b = system "B"
}
)";
        auto r = moved_into(source, "a.x", "b");
        EXPECT_EQ(r.source, R"(model {
  a = system "A" {
    z = component "Z"
  }
  b = system "B" {
    x = container "X" {
      y = component "Y"
      y -> a.z
    }
  }
}
)");
        EXPECT_TRUE(r.model.elements.contains("b.x.y"));
        EXPECT_TRUE(r.model.relationships.contains("b.x.y->a.z"));
    }

    TEST(Reparent, WritesAReferenceTheMovedNameHidesFromTheTopLevel)
    {
        // Inside `b`, `web` named the top-level web; once shop.web moves in, it would name b.web,
        // so the reference is written from the top level, `.web`, and the rest stays as written.
        const std::string source = R"(model {
  web = system "Site"
  shop = system "Shop" {
    web = container "Web app"
  }
  b = system "B" {
    api = container "API"
    api -> web
  }
}
)";
        auto r = moved_into(source, "shop.web", "b");
        EXPECT_NE(r.source.find("    api -> .web\n"), std::string::npos) << r.source;
        EXPECT_TRUE(r.model.relationships.contains("b.api->web"));
        EXPECT_TRUE(r.model.elements.contains("b.web"));
    }

    TEST(Reparent, TakesTheCommentsAboveItAlong)
    {
        auto r = moved_into(R"(model {
  shop = system "Shop" {
    // the web front end
    // (two lines)
    web = container "Web app"
    db = database "Orders"
  }
  edge = system "Edge" {
    cdn = container "CDN"
  }
}
)",
            "shop.web", "edge");
        EXPECT_EQ(r.source, R"(model {
  shop = system "Shop" {
    db = database "Orders"
  }
  edge = system "Edge" {
    cdn = container "CDN"
    // the web front end
    // (two lines)
    web = container "Web app"
  }
}
)");
    }

    TEST(Reparent, TakesACommentBesideItAlongToItsEnd)
    {
        auto r = moved_into(R"(model {
  a = process /* one
                 two */
  b = process {
    c = process
  }
}
)",
            "a", "b");
        EXPECT_EQ(r.source, R"(model {
  b = process {
    c = process
    a = process /* one
                   two */
  }
}
)");
    }

    TEST(Reparent, ItsLinesMoveInTheRelationshipsOrderToo)
    {
        // `y -> q` is declared inside `x`: once `x` is written in `b`, after `r -> s`, so is the
        // line.
        auto r = moved_into(R"(model {
  a = system "A" {
    x = container "X" {
      y = component "Y"
      y -> q
    }
    q = container "Q"
  }
  r = system "R"
  s = system "S"
  r -> s
  b = system "B"
}
)",
            "a.x", "b");
        EXPECT_EQ(
            r.model.relationships.keys(), (std::vector<std::string> { "r->s", "b.x.y->a.q" }));
    }

    TEST(Reparent, TheMoveBackWritesItWhereItWas)
    {
        const std::string source = R"(model {
  shop = system "Shop" {
    web = container "Web app"
    // the orders
    db = database "Orders"
  }
  edge = system "Edge" {
    cdn = container "CDN"
  }
}
)";
        ParseResult parsed = parse(source);
        auto op = test::ok(editor::IdRename(parsed).move_element("shop.web", "edge"));
        ASSERT_TRUE(op);
        auto there = test::ok(update_source(source, *op, &parsed));
        auto back = test::ok(
            update_source(there.source, move_back(*op, parsed.model, "shop.db"), &there.result));
        EXPECT_TRUE(back.minimal);
        EXPECT_EQ(back.source, source);
    }

    TEST(Reparent, TheMoveBackOfALastChildWritesItLast)
    {
        // The element after the last child is in another body: it goes back last.
        const std::string source = R"(// file header
model {
  shop = system "Shop" {
    web = container "Web app"
    /* the orders,
       kept for years */
    db = database "Orders" {
      t = component "Tables"
      t -> s
    }
  }
  s = system "S"
  edge = system "Edge" {
    cdn = container "CDN"
  }
  edge -> s
}
)";
        for (const auto& parent :
            { std::optional<ElementId> { "edge" }, std::optional<ElementId> { } }) {
            ParseResult parsed = parse(source);
            auto op = test::ok(editor::IdRename(parsed).move_element("shop.db", parent));
            ASSERT_TRUE(op);
            auto there = test::ok(update_source(source, *op, &parsed));
            EXPECT_TRUE(there.minimal) << there.source;
            // The block comment above it went with it.
            EXPECT_GT(there.source.find("/* the orders"), there.source.find("edge = system"))
                << there.source;
            const Operation again = move_back(*op, parsed.model);
            auto back = test::ok(update_source(there.source, again, &there.result));
            EXPECT_TRUE(back.minimal) << back.source;
            EXPECT_EQ(back.source, source);
            // The model's order comes back too, lines included.
            const Model model = test::apply_ok(test::apply_ok(parsed.model, *op), again);
            EXPECT_EQ(model.elements.keys(), parsed.model.elements.keys());
            EXPECT_EQ(model.relationships.keys(), parsed.model.relationships.keys());
        }
    }

    TEST(Reparent, TheMoveBackGoesInFrontOfItsSiblingPastAGroup)
    {
        const std::string source = R"(model {
  shop = system "Shop" {
    web = container "Web app"
    group "G" {
      db = database "Orders"
    }
    api = container "API"
  }
  edge = system "Edge" {
    cdn = container "CDN"
  }
}
)";
        ParseResult parsed = parse(source);
        auto op = test::ok(editor::IdRename(parsed).move_element("shop.web", "edge"));
        ASSERT_TRUE(op);
        auto there = test::ok(update_source(source, *op, &parsed));
        auto back = test::ok(
            update_source(there.source, move_back(*op, parsed.model, "shop.api"), &there.result));
        EXPECT_TRUE(back.minimal) << back.source;
        // An element names the place, not a group block: it goes back in front of `api`, its next
        // sibling outside the group, rather than last.
        EXPECT_NE(back.source.find("    }\n    web = container \"Web app\"\n    api = container"),
            std::string::npos)
            << back.source;
        EXPECT_EQ(back.model.elements.keys(),
            (std::vector<std::string> {
                "shop", "shop.db", "shop.web", "shop.api", "edge", "edge.cdn" }));
    }

    TEST(Reparent, TheLastOfAGroupGoesBackLastInItsBlock)
    {
        for (const std::string source : { R"(model {
  shop = system "Shop" {
    group "G" {
      db = database "Orders"
      web = container "Web app"
    }
    api = container "API"
  }
  edge = system "Edge" {
    cdn = container "CDN"
  }
}
)",
                 R"(model {
  group "G" {
    db = system "Orders"
    web = system "Web"
  }
  api = system "API"
  edge = system "Edge" {
    cdn = container "CDN"
  }
}
)" }) {
            ParseResult parsed = parse(source);
            const ElementId id = parsed.model.elements.contains("web") ? "web" : "shop.web";
            auto op = test::ok(editor::IdRename(parsed).move_element(id, "edge"));
            ASSERT_TRUE(op);
            auto there = test::ok(update_source(source, *op, &parsed));
            auto back = test::ok(
                update_source(there.source, move_back(*op, parsed.model), &there.result));
            EXPECT_TRUE(back.minimal) << back.source;
            EXPECT_EQ(back.source, source);
            // The model the operation makes is the order the text reads back in.
            EXPECT_EQ(back.model.elements.keys(), back.result.model.elements.keys());
            EXPECT_EQ(back.model.elements.keys(), parsed.model.elements.keys());
        }
    }

    TEST(Reparent, ACodeLineEndingInACommentCloserIsNoBlockComment)
    {
        // `// b */` ends a line of code, not the block `/* a */` above it: only `web` moves.
        auto r = moved_into(R"(/* a */
model {
  shop = system "Shop" {
    /* the api */
    api = container "API" // b */
    web = container "Web app"
  }
  edge = system "Edge" {
    cdn = container "CDN"
  }
}
)",
            "shop.web", "edge");
        EXPECT_NE(r.source.find("    /* the api */\n    api = container \"API\" // b */\n  }"),
            std::string::npos)
            << r.source;
        // A block comment from the file's second line goes with the element under it.
        auto top = moved_into(R"(model {
  /* the web */
  web = system "Web"
  edge = system "Edge" {
    cdn = container "CDN"
  }
}
)",
            "web", "edge");
        EXPECT_NE(top.source.find("    /* the web */\n    web = system"), std::string::npos)
            << top.source;
    }

    TEST(Reparent, RewritesAReferenceTheMovedNameWouldTakeOverLaterInItsPath)
    {
        // Inside `x`, `a.b` names `y.a.b`; once `c.b` is `y.x.a.b`, it would name that instead.
        auto r = moved_into(R"(model {
  y = system "Y" {
    a = container "YA" {
      b = component "YAB"
    }
    x = container "X" {
      a = component "XA"
      a.b -> a "uses"
    }
  }
  c = system "C" {
    b = container "CB"
  }
}
)",
            "c.b", "y.x.a");
        EXPECT_NE(r.source.find("y.a.b -> a \"uses\""), std::string::npos) << r.source;
    }

    TEST(Reparent, TheOperationRefusesWhatItCannotDo)
    {
        Model model = parse(R"(model {
  shop = system "Shop" {
    web = container "Web app"
  }
  a = system "A"
  b = system "B"
  a -> b
  b -> a
}
)")
                          .model;
        // Lines it names must exist, and the line they go after must be another.
        EXPECT_FALSE(apply_operation(
            model, op::MoveElement { "shop.web", "a", { }, { }, { }, { }, { "nope" } }));
        EXPECT_FALSE(apply_operation(
            model, op::MoveElement { "shop.web", "a", { }, { }, { }, { }, { "a->b" }, "a->b" }));
        // Its lines can get other numbers while its id stays: no line is lost.
        auto stays = apply_operation(model,
            op::MoveElement {
                "shop.web", "shop", { }, { }, { { "a->b", "zz" } }, { }, { "a->b" } });
        ASSERT_TRUE(stays);
        EXPECT_EQ(stays->relationships.keys(), (std::vector<std::string> { "zz", "b->a" }));
        auto kept = apply_operation(model,
            op::MoveElement {
                "shop.web", "shop", { }, { }, { { "b->a", "q" } }, { }, { "a->b" }, "b->a" });
        ASSERT_TRUE(kept);
        EXPECT_EQ(kept->relationships.keys(), (std::vector<std::string> { "q", "a->b" }));
        // Out of its group it goes after what else is in that, by the group's id before the move;
        // alone in it, it stays where it is.
        const Model grouped = parse(R"(model {
  group "G" {
    a = system
    b = system
    group "H" {
      c = system
    }
  }
  d = system
  group "I" {
    e = system
  }
  f = system
}
)")
                                  .model;
        const auto out_of = [&](const ElementId& id, const GroupId& group) {
            return op::MoveElement { id, std::nullopt, { }, { }, { }, { { "G", "K" } }, { }, { },
                group };
        };
        auto out = apply_operation(grouped, out_of("a", "G"));
        ASSERT_TRUE(out);
        EXPECT_EQ(
            out->elements.keys(), (std::vector<std::string> { "b", "c", "a", "d", "e", "f" }));
        EXPECT_EQ(out->elements.find("a")->group, std::nullopt);
        EXPECT_EQ(out->elements.find("b")->group, "K");
        auto alone = apply_operation(grouped, out_of("e", "I"));
        ASSERT_TRUE(alone);
        EXPECT_EQ(alone->elements.keys(), grouped.elements.keys());
        const auto unknown = apply_operation(grouped, out_of("a", "Z"));
        ASSERT_FALSE(unknown);
        EXPECT_EQ(unknown.error().message, "Group \"Z\" not found");
        // An id that is not its parent's and its own name cannot move: no move back could say
        // where.
        Model odd = model;
        Element e = *odd.elements.find("a");
        e.id = "x.y";
        odd.elements.set("x.y", e);
        EXPECT_FALSE(apply_operation(odd, op::MoveElement { "x.y", "b", { }, { }, { }, { } }));
    }

    TEST(Reparent, RefusesAndDoesNothingWhereItCannotGo)
    {
        ParseResult parsed = parse(kShop);
        const editor::IdRename ids(parsed);
        EXPECT_FALSE(ids.move_element("shop", "shop.web")); // into itself
        EXPECT_FALSE(ids.move_element("nope", "shop"));
        EXPECT_FALSE(ids.move_element("shop.web", "nope"));
        auto same = ids.move_element("shop.web", "shop");
        ASSERT_TRUE(same);
        EXPECT_FALSE(*same);
        // A taken name in the new parent.
        auto clash = parse(R"(model {
  a = system "A" { x = container "X" }
  b = system "B" { x = container "X" }
}
)");
        EXPECT_FALSE(editor::IdRename(clash).move_element("a.x", "b"));
    }

    TEST(Reparent, ATakenNameSaysHowToMakeTheMove)
    {
        const std::string source = R"(model {
  process1 = process "New process" {
    person1 = person "New person"
  }
  person1 = person "New person"
}
)";
        auto parsed = parse(source);
        auto into = editor::IdRename(parsed).move_element("person1", "process1");
        ASSERT_FALSE(into);
        EXPECT_EQ(into.error().message,
            "There is already an element \"person1\" in \"New process\". To move \"New "
            "person\" there, first change its id (for example to \"person2\"), then move it");
        auto out = editor::IdRename(parsed).move_element("process1.person1", std::nullopt);
        ASSERT_FALSE(out);
        EXPECT_EQ(out.error().message,
            "There is already an element \"person1\" at the top level. To move \"New person\" "
            "there, first change its id (for example to \"person2\"), then move it");
        // The suggestion works: renamed so, it moves in.
        moved_into(renamed_text(source, "person1", "person2"), "person2", "process1");
    }

    TEST(Reparent, ATakenLineOrScenarioNameSaysHowToMakeTheMove)
    {
        auto parsed = parse(R"(model {
  a = system "A"
  b = system "B" {
    x1 = container "X"
  }
  x1 = a -> b "uses"
  t = system "T" {
    x1 = scenario {
      a -> b "go"
    }
  }
}
)");
        auto line = editor::IdRename(parsed).move_element("b.x1", std::nullopt);
        ASSERT_FALSE(line);
        EXPECT_EQ(line.error().message,
            "A line is already named \"x1\" at the top level. To move \"X\" there, first change "
            "its id (for example to \"x2\"), then move it");
        auto scenario = editor::IdRename(parsed).move_element("b.x1", "t");
        ASSERT_FALSE(scenario);
        EXPECT_EQ(scenario.error().message,
            "A scenario is already named \"x1\" in \"T\". To move \"X\" there, first change "
            "its id (for example to \"x2\"), then move it");
    }

    TEST(Reparent, TheMoveBackPutsItInPlace)
    {
        ParseResult parsed = parse(kShop);
        auto op = test::ok(editor::IdRename(parsed).move_element("shop.web", "edge"));
        ASSERT_TRUE(op);
        const Model back = test::apply_ok(
            test::apply_ok(parsed.model, *op), move_back(*op, parsed.model, "shop.db"));
        EXPECT_EQ(back.elements.keys(), parsed.model.elements.keys());
        EXPECT_EQ(back.relationships.keys(), parsed.model.relationships.keys());
        EXPECT_EQ(print(back), print(parsed.model));
    }

    TEST(Reparent, RoundTripsAsJson)
    {
        Operation op = op::MoveElement { "shop.web", "edge", "edge.cdn", std::nullopt,
            { { "shop.web->shop.db", "edge.web->shop.db" } }, { } };
        auto json = to_json(op);
        auto back = test::ok(operation_from_json(json));
        EXPECT_EQ(back, op);
    }

    TEST(Reparent, SessionPinsItWhereItWasDroppedInAFixedView)
    {
        editor::Session session(R"(model {
  a = system "A" {
    x = container "X"
  }
  b = system "B" {
    y = container "Y"
  }
}

view v {
  include *
  layout fixed
  pin a at 0, 0 size 200, 120
  pin a.x at 20, 40
  pin b at 300, 0 size 200, 120
  pin b.y at 20, 40
}
)");
        auto r = test::ok(session.reparent("v", "a.x", ElementId("b"), Box { 340, 70, 120, 60 }));
        ASSERT_TRUE(r);
        EXPECT_EQ(r->id, "b.x");
        EXPECT_NE(session.source().find("pin b.x at 40, 70"), std::string::npos)
            << session.source();
        EXPECT_EQ(session.source().find("a.x"), std::string::npos) << session.source();
        // In a view laid out automatically the layout places it: no pin is written, and every
        // comment stays.
        editor::Session laid(R"(// header
model {
  shop = system "Shop" {
    web = container "Web"  // front
  }
  edge = system "Edge" {
    cdn = container "CDN"
  }
}

view v {
  include *
}
)");
        ASSERT_TRUE(test::ok(laid.render("v")).geometry.nodes.contains("shop.web"));
        auto plain
            = test::ok(laid.reparent("v", "shop.web", ElementId("edge"), Box { 300, 40, 120, 60 }));
        ASSERT_TRUE(plain);
        EXPECT_TRUE(plain->update.minimal) << laid.source();
        EXPECT_NE(laid.source().find("// header"), std::string::npos) << laid.source();
        EXPECT_NE(laid.source().find("web = container \"Web\"  // front"), std::string::npos)
            << laid.source();
        EXPECT_EQ(laid.source().find("pin"), std::string::npos) << laid.source();
        // A reference the moved name would hide is written from the top level, in place.
        editor::Session hidden(R"(model {
  web = system "Site"
  shop = system "Shop" {
    web = container "Web app"
  }
  b = system "B" {
    api = container "API"
    api -> web
  }
}
)");
        auto anchored = test::ok(hidden.reparent("default", "shop.web", ElementId("b")));
        ASSERT_TRUE(anchored);
        EXPECT_TRUE(anchored->update.minimal);
        EXPECT_NE(hidden.source().find("    api -> .web\n    web = container \"Web app\"\n"),
            std::string::npos)
            << hidden.source();
        // Ports stay on their elements.
        editor::Session ports(R"(model {
  a = system "A" {
    p = port
  }
  b = system "B"
}
)");
        EXPECT_FALSE(ports.reparent("default", "a.p", ElementId("b")));
        // An element that is not there is an error, not a silent drop.
        EXPECT_FALSE(ports.reparent("default", "nope", ElementId("b"), Box { 0, 0, 10, 10 }));
    }

    TEST(Reparent, ADropIntoAnEmptyElementPinsNothing)
    {
        for (const bool freeform : { true, false }) {
            editor::Session session(R"(model {
  process1 = process "New process"
  process2 = process "New process"
}

view default {
  include *
}
)");
            ASSERT_TRUE(session.render("default"));
            auto r = test::ok(session.reparent(
                "default", "process2", ElementId("process1"), Box { 72, 20, 120, 60 }, freeform));
            ASSERT_TRUE(r);
            EXPECT_EQ(r->id, "process1.process2");
            EXPECT_EQ(session.source(), R"(model {
  process1 = process "New process" {
    process2 = process "New process"
  }
}

view default {
  include *
}
)");
        }
    }

    TEST(Reparent, WhatPlacedItBeforeGoes)
    {
        const std::string source = R"(model {
  a = system "A" {
    x = container "X" {
      in = component "In"
      in2 = component "In 2"
    }
    y = container "Y"
    z = container "Z"
  }
  b = system "B" {
    c = container "C"
  }
}

view main {
  include *
  pin a.x at 10, 20
  size a.x 200, 100  // wide
  pin a.x.in at 30, 40
  pin a.x.in2 below a.x.in
  align a.x a.y a.z horizontally
  order a.x a.y
  pin a.z right of a.x
  pin a.y at 5, 6  // stays
  align a.x.in a.y vertically
  align a.x.in a.x.in2 vertically
}

view other {
  include *
  pin a.x below a.y
}

view inner of a {
  include *
  pin a.x at 7, 8
}

view alone {
  include a.x
  pin a.x at 7, 8
}

view hand {
  include *
  layout fixed
  pin a.x at 1, 2 size 90, 70
}
)";
        // Into another container, and out to the top level.
        for (const auto& [parent, id] :
            { std::pair { std::optional<ElementId>("b"), std::string("b.x") },
                std::pair { std::optional<ElementId>(), std::string("x") } }) {
            editor::Session session(source);
            ASSERT_TRUE(session.render("main"));
            auto r = test::ok(session.reparent("main", "a.x", parent, Box { 340, 70, 120, 60 }));
            ASSERT_TRUE(r);
            EXPECT_EQ(r->id, id);
            EXPECT_TRUE(r->update.minimal);
            const std::string text = session.source();
            const std::string views = text.substr(text.find("view main"));
            EXPECT_EQ(views,
                "view main {\n  include *\n  size " + id + " 200, 100  // wide\n  pin " + id
                    + ".in at 30, 40\n  pin " + id + ".in2 below " + id
                    + ".in\n  align a.y a.z horizontally\n"
                    + "  pin a.y at 5, 6  // stays\n  align " + id + ".in " + id
                    + ".in2 vertically\n}\n\nview other {\n  include *\n}\n\n"
                    + "view inner of a {\n  include *\n}\n\nview alone {\n  include " + id
                    + "\n  pin " + id + " at 7, 8\n}\n\nview hand {\n  include *\n"
                    + "  layout fixed\n  size " + id + " 90, 70\n}\n");
        }
    }

    // A fixed view pins the box where it was let go. At a point the text cannot say (one that is
    // not finite) it is not pinned, nor left where its old container had it.
    TEST(Reparent, MovesWithoutAPinTheTextCannotSay)
    {
        editor::Session session(R"(model {
  a = system "A" {
    x = container "X"
  }
  b = system "B"
}

view v {
  include *
  layout fixed
  pin a at 0, 0 size 200, 120
  pin a.x at 20, 40  // by hand
  pin b at 300, 0 size 200, 120
}
)");
        ASSERT_TRUE(session.render("v"));
        const double nowhere = std::numeric_limits<double>::infinity();
        auto r = test::ok(session.reparent("v", "a.x", "b", Box { nowhere, 0, 120, 60 }));
        ASSERT_TRUE(r);
        EXPECT_EQ(r->id, "b.x");
        EXPECT_TRUE(r->update.minimal);
        const std::string text = session.source();
        EXPECT_EQ(text.find("pin b.x"), std::string::npos) << text;
        EXPECT_EQ(text.find("pin a.x"), std::string::npos) << text;
    }

    TEST(Reparent, ASequenceKeepsItsLifelinesInOrder)
    {
        editor::Session session(R"(model {
  a = system "A" {
    x = container "X"
  }
  b = system "B"
  c = system "C"
  s = scenario {
    a.x -> c "asks"
  }
}

view v {
  include *
  order a.x b
}

view steps of s {
  include *
  layout sequence
  order c a.x
}
)");
        ASSERT_TRUE(test::ok(session.reparent("v", "a.x", ElementId("b"), std::nullopt, false)));
        EXPECT_EQ(session.source().find("order b.x b"), std::string::npos) << session.source();
        EXPECT_NE(session.source().find("order c b.x"), std::string::npos) << session.source();
    }

    // Each view's hints about the moved box are cleaned up against one parse of the text: a parse
    // for each view made a file of a few kilobytes take minutes.
    TEST(Cost, CleaningUpManyViewsAfterAMoveInLinearTime)
    {
        auto document = [](int n) {
            std::string out = "model {\n  a = system {\n    x = container\n    y = container\n  }\n"
                              "  b = system\n}\n";
            for (int i = 0; i < n; ++i) {
                out += "view v" + std::to_string(i)
                    + " {\n  include *\n  pin a.x at 1, 2\n  align a.x a.y b horizontally\n}\n";
            }
            return out;
        };
        auto seconds = [](const std::string& source) {
            std::vector<editor::Session> sessions(3, editor::Session(source));
            std::size_t run = 0;
            return test::fastest_seconds([&] {
                editor::Session& session = sessions[run++];
                auto r = session.reparent("v0", "a.x", ElementId("b"));
                EXPECT_TRUE(r.ok() && *r);
                EXPECT_EQ(session.source().find("pin"), std::string::npos);
            });
        };
        const double small = seconds(document(100)), large = seconds(document(400));
        EXPECT_LT(large, 8 * small + 0.01) << small << " s for 100, " << large << " s for 400";
    }

    TEST(Reparent, TheContainerItWentIntoCanBeMoved)
    {
        editor::Session session(R"(model {
  a = process "A"
  b = process "B"
}

view v {
  include *
  pin b at 40, 300
}
)");
        ASSERT_TRUE(session.render("v"));
        ASSERT_TRUE(test::ok(session.reparent("v", "b", ElementId("a"), Box { 20, 20, 120, 60 })));
        ASSERT_TRUE(session.render("v"));
        ASSERT_TRUE(test::ok(session.drop("v", "a", Box { 500, 400, 200, 120 }, true)));
        const auto drawn = test::ok(session.render("v"));
        const Box* outer = drawn.geometry.nodes.find("a");
        const Box* inner = drawn.geometry.nodes.find("a.b");
        ASSERT_TRUE(outer && inner);
        EXPECT_EQ(outer->x, 500);
        EXPECT_EQ(outer->y, 400);
        EXPECT_GE(inner->x, outer->x);
        EXPECT_GE(inner->y, outer->y);
        EXPECT_LE(inner->x + inner->width, outer->x + outer->width);
        EXPECT_LE(inner->y + inner->height, outer->y + outer->height);
    }

} // namespace

} // namespace reparent_test
