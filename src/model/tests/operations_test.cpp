// Port of packages/core/src/operations.test.ts.

#include "diadraw/model/operations.hpp"

#include "helpers.hpp"

#include "diadraw/model/history.hpp"

namespace operations_test {

using namespace dd;
using namespace dd::test;

namespace {

    Element shop_el() { return make_element("shop", "system", "Shop"); }
    Element web_el() { return make_element("shop.web", "container", "Web app", "shop"); }
    Element db_el() { return make_element("shop.db", "container", "Orders DB", "shop"); }
    Element sql_el() { return make_element("shop.db.sql", "port", "sql", "shop.db"); }
    Element customer_el() { return make_element("customer", "person", "Customer"); }
    Relationship writes()
    {
        return make_relationship("r1", { "shop.web" }, { "shop.db.sql" }, "writes");
    }
    Relationship places() { return make_relationship("r2", { "customer" }, { "shop.web" }); }

    Model base_model()
    {
        return build(
            { op::AddElement { shop_el() }, op::AddElement { web_el() }, op::AddElement { db_el() },
                op::AddElement { sql_el() }, op::AddRelationship { writes() } });
    }

} // namespace

TEST(ApplyOperation, AddsAnElement)
{
    auto model = apply_ok(Model { }, op::AddElement { shop_el() });
    EXPECT_TRUE(*model.elements.find("shop") == shop_el());
}

TEST(ApplyOperation, DoesNotMutateTheInputModel)
{
    Model before;
    (void)apply_ok(before, op::AddElement { shop_el() });
    EXPECT_TRUE(before.elements.empty());
}

TEST(ApplyOperation, LeavesTheStylesAndThemesOfTheInputModelAsTheyWere)
{
    // A copy of a model shares them until an operation changes one.
    Model model = base_model();
    StyleRule web;
    web.kind = "shop.web";
    web.style.set("fill", "#ff0000");
    model.styles.push_back(web);
    ThemeDef theme;
    theme.name = "night";
    model.themes.push_back(theme);
    const Model before = model;
    ASSERT_TRUE(before.styles.shares_with(model.styles));

    StyleRule blue = web;
    blue.style.set("fill", "#0000ff");
    ThemeDef dark = theme;
    dark.base = "dark";
    for (const Operation& op : std::vector<Operation> { op::AddStyleRule { blue, 0 },
             op::UpdateStyleRule { 0, blue }, op::RemoveStyleRule { 0 },
             op::ChangeElementId { "shop.web", "shop.site", { }, { }, { } },
             op::RemoveElement { "shop.web" }, op::UpdateTheme { dark },
             op::RemoveTheme { "night" } }) {
        const Model after = apply_ok(model, op);
        EXPECT_FALSE(after.styles == before.styles && after.themes == before.themes) << op.index();
        EXPECT_EQ(model.styles.get(), std::vector<StyleRule> { web }) << op.index();
        EXPECT_EQ(model.themes.get(), std::vector<ThemeDef> { theme }) << op.index();
        History history(model);
        ASSERT_TRUE(history.apply(op)) << op.index();
        EXPECT_EQ(history.undo(), before) << op.index();
    }
}

TEST(ApplyOperation, WhatNamesAThemeFollowsItsNewNameOrTakesItsBase)
{
    Model model = base_model();
    ThemeDef brand, night, theirs;
    brand.name = "brand";
    brand.base = "night";
    night.name = "night";
    night.base = "brand";
    theirs.name = "theirs";
    theirs.base = "brand";
    theirs.imported_from = "house.draw";
    for (const ThemeDef& t : { brand, night, theirs }) {
        model.themes.push_back(t);
    }
    View v;
    v.id = "themed";
    v.theme = "brand";
    model.views.set(v.id, v);
    model.theme = "brand";

    const Model renamed = apply_ok(model, op::RenameTheme { "brand", "house" });
    EXPECT_EQ(renamed.theme, "house");
    EXPECT_EQ(renamed.themes[0].name, "house");
    EXPECT_EQ(renamed.themes[1].base, "house");
    EXPECT_EQ(renamed.themes[2].base, "brand"); // another file says so
    EXPECT_EQ(renamed.views.find("themed")->theme, "house");
    EXPECT_EQ(apply_ok(model, op::RenameTheme { "brand", "brand" }), model);
    EXPECT_TRUE(contains(apply_error(model, op::RenameTheme { "nope", "x" }), "not found"));
    EXPECT_TRUE(contains(apply_error(model, op::RenameTheme { "brand", "a b" }), "is not a name"));
    EXPECT_TRUE(
        contains(apply_error(model, op::RenameTheme { "brand", "night" }), "already declared"));

    const Model removed = apply_ok(model, op::RemoveTheme { "brand" });
    EXPECT_EQ(removed.theme, "night");
    EXPECT_EQ(removed.themes[0].name, "night");
    EXPECT_FALSE(removed.themes[0].base); // not itself
    EXPECT_EQ(removed.views.find("themed")->theme, "night");
    const Model last = apply_ok(removed, op::RemoveTheme { "night" });
    EXPECT_FALSE(last.theme);
    EXPECT_FALSE(last.views.find("themed")->theme);
}

TEST(ApplyOperation, WhatNamesAKindFollowsItsNewNameOrTakesItsBase)
{
    Model model = build({ op::AddElement { shop_el() } });
    KindDef phase, late, theirs, weak;
    phase.name = "phase";
    phase.base = "system";
    late.name = "late";
    late.base = "phase";
    theirs = late;
    theirs.name = "theirs";
    theirs.imported_from = "house.draw";
    weak.name = "weak";
    weak.base = "relationship";
    for (const KindDef& k : { phase, late, theirs, weak }) {
        model.kinds.push_back(k);
    }
    Element shop = *model.elements.find("shop");
    shop.kind = "phase";
    model.elements.set("shop", shop);
    StyleRule rule;
    rule.kind = "phase";
    rule.style.set("fill", "#ffffff");
    model.styles.push_back(rule);

    const Model renamed = apply_ok(model, op::RenameKind { "phase", "stage" });
    EXPECT_EQ(renamed.kinds[0].name, "stage");
    EXPECT_EQ(renamed.kinds[1].base, "stage");
    EXPECT_EQ(renamed.kinds[2].base, "phase"); // another file says so
    EXPECT_EQ(renamed.elements.find("shop")->kind, "stage");
    EXPECT_EQ(renamed.styles[0].kind, "stage");
    EXPECT_EQ(model.styles[0].kind, "phase"); // the input stays as it was
    EXPECT_EQ(apply_ok(model, op::RenameKind { "phase", "phase" }), model);
    EXPECT_TRUE(contains(apply_error(model, op::RenameKind { "nope", "x" }), "not found"));
    EXPECT_TRUE(contains(apply_error(model, op::RenameKind { "phase", "a b" }), "is not a name"));
    EXPECT_TRUE(contains(apply_error(model, op::RenameKind { "phase", "late" }), "already"));
    EXPECT_TRUE(contains(apply_error(model, op::RenameKind { "phase", "shop" }), "is an element"));

    const Model removed = apply_ok(model, op::RemoveKind { "phase" });
    EXPECT_EQ(removed.kinds[0].name, "late");
    EXPECT_EQ(removed.kinds[0].base, "system");
    EXPECT_EQ(removed.elements.find("shop")->kind, "system");
    EXPECT_TRUE(removed.styles.empty());

    KindDef changed = phase;
    changed.base = "late";
    EXPECT_TRUE(contains(apply_error(model, op::UpdateKind { changed }), "built on it"));
    changed.base = "weak";
    EXPECT_TRUE(contains(apply_error(model, op::UpdateKind { changed }), "one for relationships"));
    changed.base = "nothing";
    EXPECT_TRUE(contains(apply_error(model, op::UpdateKind { changed }), "There is no kind"));
    // What is refused leaves the model it was applied to as it was.
    for (const char* base : { "late", "weak", "nothing" }) {
        Model same = model;
        changed.base = base;
        EXPECT_FALSE(apply_in_place(same, op::UpdateKind { changed }));
        EXPECT_EQ(same, model) << base;
    }
    changed = phase;
    changed.imported_from = "house.draw";
    EXPECT_TRUE(contains(apply_error(model, op::UpdateKind { changed }), "is imported"));
    changed.name = "mine";
    EXPECT_TRUE(contains(apply_error(model, op::AddKind { changed, { } }), "is imported"));
    ThemeDef theme;
    theme.name = "brand";
    theme.imported_from = "house.draw";
    EXPECT_TRUE(contains(apply_error(model, op::AddTheme { theme, { } }), "is imported"));
}

TEST(ApplyOperation, RejectsDuplicateIdsAndMissingParents)
{
    auto model = build({ op::AddElement { shop_el() } });
    EXPECT_TRUE((contains(apply_error(model, op::AddElement { shop_el() }), "already exists")));
    // An id without a last part has no name to write, and none to move it by.
    for (const std::string id : { "", ".", "shop." }) {
        EXPECT_EQ(apply_error(model, op::AddElement { make_element(id, "system") }),
            "\"" + id + "\" is not an element name");
    }
    EXPECT_TRUE((contains(apply_error(Model { }, op::AddElement { web_el() }), "Parent \"shop\"")));
}

TEST(ApplyOperation, KeepsAPortOnAnOwnersEdgeAndEmpty)
{
    auto model = base_model();
    EXPECT_TRUE((contains(
        apply_error(model, op::AddElement { make_element("loose", "port") }), "needs a parent")));
    auto inside = make_element("shop.db.sql.x", "process", "X", "shop.db.sql");
    EXPECT_TRUE((contains(apply_error(model, op::AddElement { inside }), "holds nothing")));
    auto db = db_el();
    db.kind = "port";
    EXPECT_TRUE((contains(apply_error(model, op::UpdateElement { db }), "holds nothing")));
    auto web = web_el();
    web.kind = "port";
    EXPECT_TRUE(
        apply_ok(model, op::UpdateElement { web }).elements.find("shop.web")->kind == "port");
}

TEST(ApplyOperation, MovesAnElementAfterAnotherAndWhatIsInIt)
{
    const auto model
        = build({ op::AddElement { make_element("alice", "person") }, op::AddElement { shop_el() },
            op::AddElement { web_el() }, op::AddElement { make_element("bob", "person") } });
    auto after
        = [](const ElementId& id, const std::optional<ElementId>& parent, const ElementId& other) {
              op::MoveElement move { id, parent, { }, { }, { }, { } };
              move.after = other;
              return move;
          };
    const auto order
        = [&](const op::MoveElement& move) { return apply_ok(model, move).elements.keys(); };
    using Ids = std::vector<ElementId>;
    EXPECT_EQ(order(after("alice", { }, "shop")), (Ids { "shop", "shop.web", "alice", "bob" }));
    EXPECT_EQ(order(after("shop", { }, "bob")), (Ids { "alice", "bob", "shop", "shop.web" }));
    // Out of the one it is in, whose id it then loses.
    EXPECT_EQ(order(after("shop.web", { }, "shop")), (Ids { "alice", "shop", "web", "bob" }));
    for (const char* wrong : { "shop", "shop.web", "nobody" }) {
        EXPECT_TRUE(contains(apply_error(model, after("shop", { }, wrong)), "is not one to move"))
            << wrong;
    }
}

TEST(ApplyOperation, KeepsElementsOutOfAKindThatCannotContainThem)
{
    auto model = build({ op::AddElement { shop_el() }, op::AddElement { web_el() },
        op::AddElement { make_element("alice", "person") } });
    // A child, but for a port, which sits on the edge, and a library's kind, which may be one.
    EXPECT_TRUE((contains(
        apply_error(model, op::AddElement { make_element("alice.x", "process", "X", "alice") }),
        "\"alice\" (person) can't contain other elements")));
    apply_ok(model, op::AddElement { make_element("alice.p", "port", "P", "alice") });
    apply_ok(model, op::AddElement { make_element("alice.p", "uml:inputpin", "P", "alice") });
    // A move into it.
    EXPECT_TRUE(
        (contains(apply_error(model, op::MoveElement { "shop.web", "alice", { }, { }, { }, { } }),
            "can't contain other elements")));
    // An element whose id has no last part, from a model read from JSON, has no name to move by.
    Model nameless = model;
    nameless.elements.set("shop.", make_element("shop.", "container", "Web", "shop"));
    EXPECT_TRUE(
        (contains(apply_error(nameless, op::MoveElement { "shop.", { }, { }, { }, { }, { } }),
            "is not named by its place in the model")));
    // A container that becomes one with something in it.
    auto shop = shop_el();
    shop.kind = "decision";
    EXPECT_TRUE(
        (contains(apply_error(model, op::UpdateElement { shop }), "\"shop.web\" can't be in it")));
    // `in` it, too: joining one, and becoming one with a member.
    auto member = make_element("x", "process");
    member.member_of = { "alice" };
    EXPECT_TRUE((contains(
        apply_error(model, op::AddElement { member }), "\"alice\" (person) can't contain")));
    member.member_of = { "box" };
    auto joined
        = build({ op::AddElement { make_element("box", "system") }, op::AddElement { member } });
    EXPECT_TRUE((contains(apply_error(joined, op::UpdateElement { make_element("box", "person") }),
        "\"x\" can't be in it")));
}

TEST(ApplyOperation, RenamesAnElement)
{
    auto model = build({ op::AddElement { shop_el() } });
    auto renamed = apply_ok(model, op::RenameElement { "shop", "Store" });
    EXPECT_TRUE(renamed.elements.find("shop")->name == "Store");
}

TEST(ApplyOperation, AddsARelationshipOnlyBetweenExistingElementsAndPorts)
{
    auto model = build({ op::AddElement { shop_el() }, op::AddElement { web_el() },
        op::AddElement { db_el() }, op::AddElement { sql_el() } });
    EXPECT_TRUE(
        (*apply_ok(model, op::AddRelationship { writes() }).relationships.find("r1") == writes()));
    EXPECT_TRUE(
        (contains(apply_error(model, op::AddRelationship { places() }), "Endpoint \"customer\"")));
    auto bad_port = make_relationship("r3", { "shop.web.nope" }, { "shop.db" });
    EXPECT_TRUE((contains(
        apply_error(model, op::AddRelationship { bad_port }), "Endpoint \"shop.web.nope\"")));
}

TEST(ApplyOperation, RemovesARelationship)
{
    auto model = base_model();
    auto removed = apply_ok(model, op::RemoveRelationship { "r1" });
    EXPECT_TRUE(removed.relationships.empty());
}

TEST(ApplyOperation, CascadesElementRemovalToDescendantsAndRelationships)
{
    auto model = build({ op::AddElement { customer_el() }, op::AddElement { shop_el() },
        op::AddElement { web_el() }, op::AddElement { db_el() }, op::AddElement { sql_el() },
        op::AddRelationship { writes() }, op::AddRelationship { places() } });
    auto removed = apply_ok(model, op::RemoveElement { "shop" });
    EXPECT_TRUE((removed.elements.keys() == std::vector<std::string> { "customer" }));
    EXPECT_TRUE(removed.relationships.empty());
}

TEST(ApplyOperation, AppliesBatchesAtomically)
{
    Operation bad = op::Batch { { op::AddElement { shop_el() }, op::AddElement { shop_el() } } };
    EXPECT_TRUE((contains(apply_error(Model { }, bad), "already exists")));

    Operation ok = op::Batch { { op::AddElement { shop_el() }, op::AddElement { web_el() } } };
    auto model = apply_ok(Model { }, ok);
    EXPECT_TRUE((model.elements.keys() == std::vector<std::string> { "shop", "shop.web" }));
}

TEST(ApplyOperation, ABatchRewritesTheHintsOfAViewInOrder)
{
    auto pin = [](double x) { return PinAtHint { "shop", x, 0, std::nullopt, std::nullopt }; };
    Model m;
    for (const std::string id : { "v", "w" }) {
        View view;
        view.id = id;
        view.hints = { pin(1), pin(2) };
        m.views.set(id, std::move(view));
    }
    const Operation batch
        = op::Batch { { op::ReplaceHint { "v", 0, pin(3) }, op::ReplaceHint { "v", 1, pin(4) },
            op::ReplaceHint { "v", 0, pin(5) }, op::ReplaceHint { "w", 1, pin(6) },
            op::RemoveHint { "v", 1 }, op::ReplaceHint { "v", 0, pin(7) } } };
    const auto done = apply_operation(m, batch);
    ASSERT_TRUE(done);
    EXPECT_EQ(done->views.find("v")->hints, (std::vector<LayoutHint> { pin(7) }));
    EXPECT_EQ(done->views.find("w")->hints, (std::vector<LayoutHint> { pin(1), pin(6) }));
    // One that is out of range fails the batch, and changes nothing.
    Model kept = m;
    EXPECT_FALSE(apply_operation(kept,
        op::Batch { { op::ReplaceHint { "v", 0, pin(3) }, op::ReplaceHint { "v", 2, pin(4) } } }));
    EXPECT_EQ(kept.views, m.views);
}

TEST(ApplyOperation, AFailedBatchLeavesAnInPlaceModelExactlyAsItWasOrderIncluded)
{
    auto model = build({ op::AddElement { customer_el() }, op::AddElement { shop_el() } });
    Model in_place = model;
    auto r = apply_in_place(
        in_place, op::Batch { { op::RemoveElement { "customer" }, op::AddElement { shop_el() } } });
    EXPECT_FALSE(r.ok());
    EXPECT_TRUE(in_place.elements.keys() == model.elements.keys());
}

TEST(GroupViewAndHintOperations, AddsAndRemovesGroupsRefusingToRemoveAGroupInUse)
{
    auto model = apply_ok(base_model(), op::AddGroup { { "g", "G", { } } });
    auto x = make_element("x", "process");
    x.group = "g";
    auto in_group = apply_ok(model, op::AddElement { x });
    EXPECT_TRUE((contains(apply_error(in_group, op::RemoveGroup { "g" }), "not empty")));
    auto removed = apply_ok(model, op::RemoveGroup { "g" });
    EXPECT_TRUE(removed.groups.empty());
}

TEST(GroupViewAndHintOperations, SetsAndClearsRelationshipLabels)
{
    auto base = base_model();
    auto model = apply_ok(base, op::SetRelationshipLabel { "r1", std::nullopt });
    EXPECT_FALSE(model.relationships.find("r1")->label.has_value());
}

TEST(GroupViewAndHintOperations, AddsViewsEditsLayoutAndHints)
{
    std::vector<Operation> steps {
        op::AddView { make_view("v", "shop") },
        op::SetLayout { "v", { "layered", Direction::Right, { } } },
        op::SetSelectors { "v", { "shop.web", "kind:database" }, { "tag:old", "*" } },
        op::SetSelectors { "v", { }, { } },
        op::AddHint { "v", PinHint { "shop.db", Placement::Below, "shop.web" }, { } },
        op::AddHint { "v", OrderHint { { "shop.web" } }, 0 },
        op::ReplaceHint { "v", 0, PinAtHint { "shop.web", 10, 20, 120, 60 } },
        op::RemoveHint { "v", 1 },
    };
    Model model = base_model();
    for (const auto& step : steps) {
        model = apply_ok(model, step);
    }
    EXPECT_TRUE((model.views.find("v")->hints
        == std::vector<LayoutHint> { PinAtHint { "shop.web", 10, 20, 120, 60 } }));
}

TEST(GroupViewAndHintOperations, SetsWhatAViewIsOf)
{
    Model model = base_model();
    model.scenarios.set("login", Scenario { "login", "Log in" });
    View view = make_view("v");
    view.layout = { "layered", Direction::Right, 40 };
    model.views.set("v", view);
    auto set = [&](const Model& from, std::optional<ElementId> scope,
                   std::optional<ElementId> scenario) {
        auto after = apply_ok(from, op::SetViewOf { "v", std::move(scope), std::move(scenario) });
        return after;
    };
    const Model of_shop = set(model, "shop", std::nullopt);
    view.scope = "shop";
    EXPECT_EQ(*of_shop.views.find("v"), view);
    // The usual layout and `include *` become those of a sequence, and back.
    Model of_login = set(of_shop, std::nullopt, "login");
    View drawn = make_view("v");
    drawn.scenario = "login";
    drawn.include.clear();
    drawn.layout = { "sequence" };
    EXPECT_EQ(*of_login.views.find("v"), drawn);
    of_login = apply_ok(of_login, op::SetAutonumber { "v", true });
    EXPECT_EQ(of_login.views.find("v")->autonumber, true);
    EXPECT_EQ(*set(of_login, std::nullopt, std::nullopt).views.find("v"), make_view("v"));
    // What is said on purpose stays.
    view.include = { "*", "shop.db" };
    view.layout.algorithm = "grid";
    model.views.set("v", view);
    view.scope.reset();
    view.scenario = "login";
    EXPECT_EQ(*set(model, std::nullopt, "login").views.find("v"), view);
}

TEST(GroupViewAndHintOperations, RefusesSelectorsThatNameNothing)
{
    const Model model = apply_ok(base_model(), op::AddView { make_view("v", "shop") });
    auto refusal = [&](op::SetSelectors op) {
        auto result = apply_operation(model, std::move(op));
        return result ? std::string("accepted") : result.error().message;
    };
    EXPECT_EQ(refusal({ "w", { "*" }, { } }), "View \"w\" not found");
    EXPECT_EQ(refusal({ "v", { "shop.web", "ghost" }, { } }),
        "View \"v\" cannot include \"ghost\": there is no such element");
    EXPECT_EQ(refusal({ "v", { "*" }, { "ghost" } }),
        "View \"v\" cannot exclude \"ghost\": there is no such element");
    EXPECT_EQ(refusal({ "v", { "**" }, { "**" } }),
        "View \"v\" cannot exclude `**`: write `*`, which is all it shows");
    EXPECT_EQ(refusal({ "v", { "**", "tag:x" }, { "*", "kind:c4:container tag:x" } }), "accepted");
    EXPECT_EQ(refusal({ "v", { "tag:" }, { "tag:}\nview w { \"" } }), "accepted");
    // On its own an element's name reads as the element; before a tag it is a kind, as in the text.
    EXPECT_NE(refusal({ "v", { "kind:shop" }, { } }), "accepted");
    EXPECT_NE(refusal({ "v", { "kind:shop.web" }, { } }), "accepted");
    EXPECT_EQ(refusal({ "v", { "kind:shop.web tag:x" }, { "kind:shop tag:x" } }), "accepted");
    // A kind is written as it is, so it may hold nothing but a name.
    EXPECT_EQ(refusal({ "v", { "kind:" }, { } }),
        "View \"v\" cannot include \"kind:\": that is not a kind's name");
    for (const std::string kind :
        { "", "x\n}\nview\tw\t{", "x}", "tag", "a-b", "c4:", ":x", "c4:x:y", "9a" }) {
        EXPECT_NE(refusal({ "v", { "kind:" + kind }, { } }), "accepted") << kind;
        EXPECT_NE(refusal({ "v", { "*" }, { "kind:" + kind + " tag:x" } }), "accepted") << kind;
    }
}

TEST(GroupViewAndHintOperations, AddsMovesAndRemovesDecorations)
{
    Decoration note { DecorationKind::Note, "memo", "Cached", Placement::Below, "shop.web" };
    Decoration pinned = note;
    pinned.placement.reset();
    pinned.reference.reset();
    pinned.at = Point { 40, -10 };
    const std::vector<Operation> steps {
        op::AddView { make_view("v") },
        op::AddDecoration { "v", note, { } },
        op::AddDecoration { "v", Decoration { DecorationKind::Legend }, 0 },
        op::ReplaceDecoration { "v", 1, pinned },
        op::RemoveDecoration { "v", 0 },
    };
    Model model = base_model();
    std::vector<Model> history;
    for (const auto& step : steps) {
        history.push_back(model);
        model = apply_ok(model, step);
    }
    EXPECT_TRUE((model.views.find("v")->decorations == std::vector<Decoration> { pinned }));
    EXPECT_TRUE(
        (contains(apply_error(history[1], op::RemoveDecoration { "v", 0 }), "out of range")));
    EXPECT_TRUE((
        contains(apply_error(history[1], op::ReplaceDecoration { "v", 0, note }), "out of range")));
    EXPECT_TRUE(
        (contains(apply_error(history[1], op::AddDecoration { "v", note, 1 }), "out of range")));
    EXPECT_TRUE(
        (contains(apply_error(history[1], op::AddDecoration { "nope", note, { } }), "not found")));
}

TEST(GroupViewAndHintOperations, RefusesADecorationTheTextCouldNotWrite)
{
    const Model model = apply_ok(base_model(), op::AddView { make_view("v") });
    auto refused = [&](const Decoration& d, const std::string& why) {
        EXPECT_TRUE(contains(apply_error(model, op::AddDecoration { "v", d, { } }), why)) << why;
    };
    Decoration both { DecorationKind::Note, { }, "x", Placement::Below, "shop.web" };
    both.at = Point { 0, 0 };
    refused(both, "placed one way");
    refused(Decoration { DecorationKind::Note, { }, "x", Placement::Below },
        "both a side and an element");
    Decoration around { DecorationKind::Note, { }, "x" };
    around.around = { "shop.web" };
    refused(around, "Only a box");
    Decoration sized { DecorationKind::Note, { }, "x" };
    sized.width = 10;
    refused(sized, "needs both a width and a height");
    sized.height = 0;
    refused(sized, "wider and taller than 0");
    sized.height = 10;
    (void)apply_ok(model, op::AddDecoration { "v", sized, { } });
    Decoration framed { DecorationKind::Box };
    framed.around = { "shop.web" };
    framed.width = 10;
    framed.height = 10;
    refused(framed, "as large as they need");
    refused(Decoration { DecorationKind::Box, { }, "x" }, "around elements, or at a point");
    refused(Decoration { DecorationKind::Legend, { }, "x" }, "no text");
    refused(Decoration { DecorationKind::Text }, "needs its text");
    refused(Decoration { DecorationKind::Note, { }, "x", Placement::Below, "nope" }, "not found");
    // Names are unique in the view, but a decoration keeps its own when it is replaced.
    const Model named = apply_ok(
        model, op::AddDecoration { "v", Decoration { DecorationKind::Note, "n", "x" }, { } });
    EXPECT_TRUE(
        contains(apply_error(named,
                     op::AddDecoration { "v", Decoration { DecorationKind::Text, "n", "y" }, { } }),
            "already has a decoration named"));
    (void)apply_ok(
        named, op::ReplaceDecoration { "v", 0, Decoration { DecorationKind::Note, "n", "z" } });
    // An empty text is written `note ""` and reads back, so it is kept.
    const auto empty = apply_ok(
        model, op::AddDecoration { "v", Decoration { DecorationKind::Note, { }, "" }, { } });
    EXPECT_EQ(empty.views.find("v")->decorations.at(0).text, "");
}

TEST(GroupViewAndHintOperations, ValidatesViewScopeAndHintIndexes)
{
    auto base = base_model();
    EXPECT_TRUE((contains(apply_error(base, op::AddView { make_view("v", "nope") }), "Scope")));
    auto with_view = apply_ok(base, op::AddView { make_view("v") });
    EXPECT_TRUE((contains(apply_error(with_view, op::RemoveHint { "v", 0 }), "out of range")));
    EXPECT_TRUE((contains(apply_error(with_view, op::ReplaceHint { "v", 0, OrderHint { { "a" } } }),
        "out of range")));
}

TEST(GroupViewAndHintOperations, RenamesAViewWhereItStands)
{
    auto model = apply_ok(base_model(),
        op::Batch { { op::AddView { make_view("a") }, op::AddView { make_view("b", "shop") },
            op::AddView { make_view("c") } } });
    auto renamed = apply_ok(model, op::RenameView { "b", "inside" });
    EXPECT_TRUE((renamed.views.keys() == std::vector<std::string> { "a", "inside", "c" }));
    ASSERT_TRUE(renamed.views.find("inside"));
    EXPECT_TRUE(renamed.views.find("inside")->id == "inside");
    EXPECT_TRUE(renamed.views.find("inside")->scope == std::optional<std::string>("shop"));
    EXPECT_TRUE((contains(apply_error(model, op::RenameView { "b", "c" }), "already exists")));
    EXPECT_TRUE((contains(apply_error(model, op::RenameView { "nope", "d" }), "not found")));
    for (const char* bad : { "", "9z", "a b", "x{", "shop.web" }) {
        EXPECT_TRUE(
            (contains(apply_error(model, op::RenameView { "b", bad }), "is not a view name")))
            << bad;
    }
}

TEST(GroupViewAndHintOperations, MovesAViewPastAnother)
{
    const auto model = apply_ok(base_model(),
        op::Batch { { op::AddView { make_view("a") }, op::AddView { make_view("b", "shop") },
            op::AddView { make_view("c") }, op::AddView { make_view("d") } } });
    // The order of the views once `id` has moved past `past`.
    auto order = [&](const char* id, const char* past) {
        return apply_ok(model, op::MoveView { id, past }).views.keys();
    };
    EXPECT_EQ(order("a", "b"), (std::vector<std::string> { "b", "a", "c", "d" }));
    EXPECT_EQ(order("b", "a"), (std::vector<std::string> { "b", "a", "c", "d" }));
    EXPECT_EQ(order("a", "d"), (std::vector<std::string> { "b", "c", "d", "a" }));
    EXPECT_EQ(order("d", "b"), (std::vector<std::string> { "a", "d", "b", "c" }));
    EXPECT_EQ(apply_ok(model, op::MoveView { "b", "c" }).views.find("b")->scope, "shop");
    EXPECT_TRUE(contains(apply_error(model, op::MoveView { "a", "nope" }), "not found"));
    EXPECT_TRUE(contains(apply_error(model, op::MoveView { "nope", "a" }), "not found"));
    EXPECT_TRUE(contains(apply_error(model, op::MoveView { "a", "a" }), "past itself"));
}

TEST(GroupViewAndHintOperations, LibrariesUseRefuseATakenAliasUnuseBackToNone)
{
    LibraryUse aws { "aws-icons", "^1", "aws" };
    auto model = apply_ok(Model { }, op::UseLibrary { aws, { } });
    ASSERT_TRUE(model.libraries.has_value());
    EXPECT_TRUE(model.libraries->size() == 1);
    EXPECT_TRUE((contains(apply_error(model, op::UseLibrary { aws, { } }), "already in use")));
    // A selector reads these words as keywords.
    EXPECT_TRUE(
        contains(apply_error(Model { }, op::UseLibrary { { "aws-icons", "^1", "tag" }, { } }),
            "keyword in a selector"));
    EXPECT_TRUE(contains(
        apply_error(Model { }, op::UseLibrary { { "aws-icons", "^1", "relationship" }, { } }),
        "keyword in a selector"));
    auto back = apply_ok(model, op::UnuseLibrary { "aws" });
    EXPECT_FALSE(back.libraries.has_value());
}

TEST(Operations, RemoveElementStripsViewReferencesAndDropsScopedViews)
{
    auto model = build({ op::AddElement { shop_el() }, op::AddElement { web_el() },
        op::AddElement { db_el() }, op::AddElement { customer_el() } });
    View ctx = make_view("ctx");
    ctx.include = { "customer", "shop.db" };
    ctx.hints = { PinHint { "shop.db", Placement::Below, "customer" },
        PinAtHint { "customer", 0, 0, { }, { } } };
    model = apply_ok(
        model, op::Batch { { op::AddView { make_view("inside", "shop") }, op::AddView { ctx } } });

    auto removed = apply_ok(model, op::RemoveElement { "shop" });
    EXPECT_TRUE(removed.views.find("inside") == nullptr);
    const View* stripped = removed.views.find("ctx");
    ASSERT_TRUE(stripped);
    EXPECT_TRUE((stripped->include == std::vector<std::string> { "customer" }));
    EXPECT_TRUE(
        (stripped->hints == std::vector<LayoutHint> { PinAtHint { "customer", 0, 0, { }, { } } }));
}

TEST(Operations, RouteHintsGoWithTheirRelationship)
{
    auto model = base_model();
    View v = make_view("v");
    v.layout = { "fixed", Direction::Down, { } };
    v.hints
        = { RouteHint { "r1", { { 1, 2 } }, { }, { } }, PinAtHint { "shop.web", 0, 0, 10, 10 } };
    model = apply_ok(model, op::AddView { v });

    auto kinds = [](const View& view) {
        std::vector<std::size_t> out;
        for (const auto& h : view.hints) {
            out.push_back(h.index());
        }
        return out;
    };
    const std::vector<std::size_t> only_pin_at { 1 }; // PinAtHint's index in the variant

    auto removed = apply_ok(model, op::RemoveRelationship { "r1" });
    EXPECT_TRUE(kinds(*removed.views.find("v")) == only_pin_at);
    auto gone = apply_ok(model, op::RemoveElement { "shop.db" });
    EXPECT_TRUE(kinds(*gone.views.find("v")) == only_pin_at);
}

TEST(Operations, RemovingAnElementStripsItFromScenarioStepsFramesIncluded)
{
    auto model = build({ op::AddElement { make_element("a", "person") },
        op::AddElement { make_element("b", "system") },
        op::AddElement { make_element("c", "system") } });
    Scenario s { "login", "Log in",
        {
            SequenceMessage { .from = "a", .to = "b", .label = "hi", .style = MessageStyle::Sync },
            SequenceFrame { FrameKind::Alt,
                { FrameSection { "ok",
                    { SequenceMessage { .from = "b", .to = "c", .style = MessageStyle::Async },
                        SequenceMessage {
                            .from = "a", .to = "b", .style = MessageStyle::Reply } } } } },
        } };
    model = apply_ok(model, op::AddScenario { s });
    auto removed = apply_ok(model, op::RemoveElement { "c" });
    const auto& seq = removed.scenarios.find("login")->steps;
    ASSERT_TRUE(seq.size() == 2);
    const auto& frame = std::get<SequenceFrame>(seq[1]);
    EXPECT_TRUE(frame.sections[0].items.size() == 1);
}

// A scenario is in the elements' namespace, steps name elements, and a view draws one.
TEST(Operations, AScenarioSharesTheElementsNames)
{
    auto model = build({ op::AddElement { make_element("a", "person") },
        op::AddElement { make_element("b", "system") } });
    EXPECT_TRUE(
        contains(apply_error(model, op::AddScenario { { "a", "A", { } } }), "is an element"));
    EXPECT_TRUE(contains(
        apply_error(model,
            op::AddScenario { { "s", "S", { SequenceMessage { .from = "a", .to = "x" } } } }),
        "\"x\""));
    model = apply_ok(
        model, op::AddScenario { { "s", "S", { SequenceMessage { .from = "a", .to = "b" } } } });
    EXPECT_TRUE(contains(
        apply_error(model, op::AddElement { make_element("s", "process") }), "is a scenario"));
    View v = make_view("v");
    v.scenario = "s";
    model = apply_ok(model, op::AddView { v });
    // Removing the scenario takes its views.
    auto removed = apply_ok(model, op::RemoveScenario { "s" });
    EXPECT_FALSE(removed.views.contains("v"));
}

// A scenario declared in an element moves with it, and its steps follow renamed elements.
TEST(Operations, ARenameCarriesScenariosAlong)
{
    auto model = build({ op::AddElement { make_element("shop", "system") },
        op::AddElement { make_element("shop.web", "container", "Web", "shop") },
        op::AddScenario { { "shop.buy", "Buy", { SequenceActivation { true, "shop.web" } } } } });
    View v = make_view("v");
    v.scenario = "shop.buy";
    model = apply_ok(model, op::AddView { v });
    auto renamed = apply_ok(model, op::ChangeElementId { "shop", "store", { }, { }, { } });
    const Scenario* s = renamed.scenarios.find("store.buy");
    ASSERT_TRUE(s != nullptr);
    EXPECT_EQ(std::get<SequenceActivation>(s->steps[0]).element, "store.web");
    EXPECT_EQ(renamed.views.find("v")->scenario, std::optional<std::string>("store.buy"));
}

// Removing an element takes the scenarios declared in it and their views.
TEST(Operations, RemovingAnElementTakesItsScenarios)
{
    auto model = build({ op::AddElement { make_element("shop", "system") },
        op::AddElement { make_element("shop.web", "container", "Web", "shop") },
        op::AddElement { make_element("u", "person") },
        op::AddScenario {
            { "shop.buy", "Buy", { SequenceMessage { .from = "u", .to = "shop.web" } } } },
        op::AddScenario { { "talk", "Talk",
            { SequenceMessage { .from = "u", .to = "shop.web" },
                SequenceActivation { true, "u" } } } } });
    View v = make_view("v");
    v.scenario = "shop.buy";
    model = apply_ok(model, op::AddView { v });
    auto removed = apply_ok(model, op::RemoveElement { "shop" });
    EXPECT_FALSE(removed.scenarios.contains("shop.buy"));
    EXPECT_FALSE(removed.views.contains("v"));
    ASSERT_TRUE(removed.scenarios.contains("talk"));
    EXPECT_EQ(removed.scenarios.find("talk")->steps.size(), 1u); // the message to shop.web is gone
}

// A rename that would give a scenario the id of an element or of another scenario is refused, and
// so is a scenario with a bad name or in no element.
TEST(Operations, ScenarioIdsStayUnique)
{
    auto model = build({ op::AddElement { make_element("shop", "system") },
        op::AddElement { make_element("store", "system") },
        op::AddElement { make_element("shop.buy", "container", "Buy", "shop") },
        op::AddScenario { { "store.buy", "Buy", { } } },
        op::AddScenario { { "pay", "Pay", { } } } });
    EXPECT_TRUE(contains(apply_error(model, op::ChangeElementId { "shop", "store", { }, { }, { } }),
        "already exists"));
    auto nested = build({ op::AddElement { make_element("a", "system") },
        op::AddElement { make_element("b", "system") },
        op::AddElement { make_element("b.x", "container", "X", "b") },
        op::AddScenario { { "a.x", "X", { } } } });
    EXPECT_TRUE(contains(
        apply_error(nested, op::ChangeElementId { "b", "a", { }, { }, { } }), "already exists"));
    EXPECT_FALSE(apply_operation(model, op::AddScenario { { "nope.s", "S", { } } }).ok());
    EXPECT_FALSE(apply_operation(model, op::AddScenario { { "2nd", "S", { } } }).ok());
    View both = make_view("w", std::string("shop"));
    both.scenario = "pay";
    EXPECT_TRUE(
        contains(apply_error(model, op::AddView { both }), "of a scenario and of an element"));
    model = apply_ok(model, op::AddView { make_view("w") });
    View missing = make_view("w");
    missing.scenario = "nope";
    EXPECT_TRUE(contains(apply_error(model, op::ReplaceView { missing }), "not found"));
    EXPECT_TRUE(
        contains(apply_error(model, op::ReplaceView { both }), "of a scenario and of an element"));
}

namespace {

    StyleRule rule_for(std::string kind, std::string shape = "")
    {
        StyleRule rule;
        rule.kind = std::move(kind);
        if (!shape.empty()) {
            rule.style.set("shape", std::move(shape));
        }
        rule.style.set("fill", "#ff0000");
        return rule;
    }

} // namespace

TEST(ApplyOperation, ARenameTakesAStyleBlockThatNamesTheElementAlong)
{
    Model model = build({ op::AddElement { shop_el() }, op::AddElement { web_el() },
        op::AddStyleRule { rule_for("shop.web"), { } } });
    auto renamed = apply_ok(model, op::ChangeElementId { "shop.web", "shop.site", { }, { }, { } });
    EXPECT_EQ(renamed.styles[0].kind, std::optional<std::string>("shop.site"));
    auto back = apply_ok(renamed, op::ChangeElementId { "shop.site", "shop.web", { }, { }, { } });
    EXPECT_TRUE(back.styles == model.styles);
}

// A block whose name is an element and a kind in use styles both; the rename leaves it with the
// kind, and so does the rename back.
TEST(ApplyOperation, ARenameLeavesAStyleBlockWithAKindInUse)
{
    Model model = build({ op::AddElement { make_element("process", "component", "P") },
        op::AddElement { make_element("b", "process", "B") },
        op::AddStyleRule { rule_for("process"), { } } });
    auto renamed = apply_ok(model, op::ChangeElementId { "process", "p2", { }, { }, { } });
    EXPECT_EQ(renamed.styles[0].kind, std::optional<std::string>("process"));
    auto back = apply_ok(renamed, op::ChangeElementId { "p2", "process", { }, { }, { } });
    EXPECT_TRUE(back.styles == model.styles);
}

// Renaming an element to the name of a block no element uses as a kind would make the block
// name the element, and renaming it back would take the block along. With an element of that
// kind, the block stays the kind's both ways.
TEST(ApplyOperation, ARenameDoesNotTakeTheNameOfAStyleBlock)
{
    Model model = build({ op::AddElement { make_element("a", "component", "A") },
        op::AddStyleRule { rule_for("container"), { } } });
    EXPECT_TRUE(
        contains(apply_error(model, op::ChangeElementId { "a", "container", { }, { }, { } }),
            "style block"));
    model = build({ op::AddElement { make_element("a", "component", "A") },
        op::AddElement { make_element("b", "container", "B") },
        op::AddStyleRule { rule_for("container"), { } } });
    auto renamed = apply_ok(model, op::ChangeElementId { "a", "container", { }, { }, { } });
    EXPECT_EQ(renamed.styles[0].kind, std::optional<std::string>("container"));
    auto back = apply_ok(renamed, op::ChangeElementId { "container", "a", { }, { }, { } });
    EXPECT_TRUE(back.styles == model.styles);
}

// Taking the block onto a kind in use would style every element of that kind, and a rename
// back could not tell the block apart from one written for the kind.
TEST(ApplyOperation, ARenameOntoAKindInUseIsRefusedWhileABlockNamesTheElement)
{
    Model model = build({ op::AddElement { make_element("x", "component", "X") },
        op::AddElement { make_element("b", "process", "B") },
        op::AddStyleRule { rule_for("x"), { } } });
    EXPECT_TRUE(contains(
        apply_error(model, op::ChangeElementId { "x", "process", { }, { }, { } }), "kind in use"));
}

TEST(ApplyOperation, AStyleBlockShapeIsAName)
{
    EXPECT_TRUE(contains(
        apply_error(Model { }, op::AddStyleRule { rule_for("container", "two words"), { } }),
        "Shape"));
    (void)apply_ok(Model { }, op::AddStyleRule { rule_for("container", "acme:queue"), { } });
}

// The element's id beats its kind, and an id with a tag beats the id alone, whatever the order.
TEST(RuleShape, TheMostSpecificRuleGivesTheShape)
{
    Element e = make_element("shop.db", "container", "DB", "shop");
    e.tags = { "legacy" };
    StyleRule tagged = rule_for("shop.db", "hexagon");
    tagged.tag = "legacy";
    std::vector<StyleRule> rules { tagged, rule_for("shop.db", "cylinder"),
        rule_for("container", "ellipse") };
    Element drawn = e;
    apply_rule_shape(rules, drawn);
    EXPECT_EQ(drawn.shape, std::optional<std::string>("hexagon"));
    rules.erase(rules.begin());
    drawn = e;
    apply_rule_shape(rules, drawn);
    EXPECT_EQ(drawn.shape, std::optional<std::string>("cylinder"));
    e.shape = "rect"; // the element's own shape wins
    apply_rule_shape(rules, e);
    EXPECT_EQ(e.shape, std::optional<std::string>("rect"));
}

} // namespace operations_test
