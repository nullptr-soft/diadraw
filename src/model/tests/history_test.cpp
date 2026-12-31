#include "diadraw/model/history.hpp"

#include "helpers.hpp"

namespace history_test {

using namespace dd;
using namespace dd::test;

namespace {

    Element a() { return make_element("a", "process", "A"); }
    Element b() { return make_element("b", "process", "B"); }
    Relationship ab() { return make_relationship("ab", { "a" }, { "b" }); }

    void apply(History& log, const Operation& op)
    {
        auto r = log.apply(op);
        ASSERT_TRUE(r.ok()) << (r.ok() ? "" : r.error().message);
    }

} // namespace

TEST(History, UndoesAndRedoesASequenceOfOperations)
{
    History log;
    apply(log, op::AddElement { a() });
    apply(log, op::AddElement { b() });
    apply(log, op::AddRelationship { ab() });
    apply(log, op::RenameElement { "a", "Start" });
    Model final_model = log.model();

    log.undo();
    EXPECT_TRUE(log.model().elements.find("a")->name == "A");
    log.undo();
    EXPECT_TRUE(log.model().relationships.empty());
    log.undo();
    log.undo();
    EXPECT_TRUE((log.model() == Model { }));
    EXPECT_FALSE(log.can_undo());

    while (log.can_redo()) {
        log.redo();
    }
    EXPECT_TRUE(log.model() == final_model);
}

TEST(History, UndoesACascadingRemoveInOneStep)
{
    History log;
    apply(log, op::AddElement { a() });
    apply(log, op::AddElement { b() });
    apply(log, op::AddRelationship { ab() });
    Model before = log.model();
    apply(log, op::RemoveElement { "b" });
    EXPECT_TRUE(log.model().relationships.empty());
    log.undo();
    EXPECT_TRUE(log.model() == before);
}

TEST(History, UndoPutsEverythingBackInItsPlace)
{
    // The operations that change the most: everything in an element, the ids it gives, its place.
    Model model = build({ op::AddElement { make_element("shop", "system") },
        op::AddElement { make_element("shop.web", "container", "Web", "shop") },
        op::AddElement { make_element("shop.db", "container", "DB", "shop") },
        op::AddElement { a() }, op::AddElement { b() },
        op::AddRelationship { make_relationship("in", { "a" }, { "shop.web" }) },
        op::AddRelationship { ab() },
        op::AddRelationship { make_relationship("on", { "shop.web" }, { "shop.db" }) },
        op::AddScenario {
            { "shop.buy", "Buy", { SequenceMessage { .from = "a", .to = "shop.web" } } } } });
    StyleRule rule;
    rule.kind = "shop.web";
    rule.style.set("fill", "#ff0000");
    View view = make_view("inside", "shop");
    View all = make_view("all");
    all.hints
        = { PinHint { "shop.web", Placement::Below, "a" }, PinAtHint { "b", 1, 2, { }, { } } };
    model = apply_ok(model,
        op::Batch {
            { op::AddStyleRule { rule, { } }, op::AddView { view }, op::AddView { all } } });

    History log(model);
    std::vector<Model> after;
    for (const Operation& op :
        { Operation { op::MoveElement { "shop.db", { }, "a", { }, { }, { } } },
            Operation { op::ChangeElementId { "shop.web", "shop.site", { }, { }, { } } },
            Operation { op::Batch { { op::RenameElement { "a", "Start" },
                op::ReplaceHint { "all", 1, PinAtHint { "b", 3, 4, { }, { } } } } } },
            Operation { op::RemoveElement { "shop" } } }) {
        apply(log, op);
        after.push_back(log.model());
    }
    auto same = [](const Model& got, const Model& wanted) {
        EXPECT_EQ(got, wanted);
        EXPECT_EQ(got.elements.keys(), wanted.elements.keys());
        EXPECT_EQ(got.relationships.keys(), wanted.relationships.keys());
        EXPECT_EQ(got.views.keys(), wanted.views.keys());
        EXPECT_EQ(got.groups.keys(), wanted.groups.keys());
        EXPECT_EQ(got.scenarios.keys(), wanted.scenarios.keys());
    };
    for (int round = 0; round < 2; ++round) {
        for (std::size_t i = after.size(); i-- > 0;) {
            same(log.undo(), i == 0 ? model : after[i - 1]);
        }
        EXPECT_FALSE(log.can_undo());
        for (const Model& step : after) {
            same(log.redo(), step);
        }
        EXPECT_FALSE(log.can_redo());
    }
}

TEST(History, ClearsTheRedoStackWhenANewOperationIsApplied)
{
    History log;
    apply(log, op::AddElement { a() });
    log.undo();
    EXPECT_TRUE(log.can_redo());
    apply(log, op::AddElement { b() });
    EXPECT_FALSE(log.can_redo());
    EXPECT_TRUE(log.operations().size() == 1);
}

TEST(History, IsANoOpToUndoOrRedoWithAnEmptyStack)
{
    History log;
    EXPECT_TRUE(&log.undo() == &log.model());
    EXPECT_TRUE(&log.redo() == &log.model());
    EXPECT_TRUE((log.model() == Model { }));
}

TEST(History, LeavesEverythingAsItWasWhenAnOperationFails)
{
    History log;
    apply(log, op::AddElement { a() });
    apply(log, op::AddElement { b() });
    log.undo();
    const Model before = log.model();
    int calls = 0;
    log.subscribe([&](const Model&) { ++calls; });
    EXPECT_FALSE((log.apply(op::AddElement { a() }).ok()));
    EXPECT_EQ(log.operations().size(), 1u);
    EXPECT_EQ(log.model(), before);
    EXPECT_EQ(calls, 0);
    ASSERT_TRUE(log.can_redo());
    EXPECT_TRUE(log.redo().elements.contains("b"));
}

// The history keeps a model once in some steps, and applies the others again.
TEST(History, UndoesAndRedoesThroughManySteps)
{
    History log;
    std::vector<Model> states { log.model() };
    auto step = [&](const Operation& op) {
        apply(log, op);
        states.push_back(log.model());
    };
    for (int i = 0; i < 100; ++i) {
        const std::string id = "e" + std::to_string(i);
        step(op::AddElement { make_element(id, "process", id) });
        if (i % 7 == 6) {
            step(op::RemoveElement { "e" + std::to_string(i - 3) });
        }
    }
    auto expect_at = [&](std::size_t at) {
        EXPECT_EQ(log.model(), states[at]) << at;
        EXPECT_EQ(log.model().elements.keys(), states[at].elements.keys()) << at;
    };
    for (std::size_t at = states.size() - 1; at-- > 0;) {
        log.undo();
        expect_at(at);
    }
    EXPECT_FALSE(log.can_undo());
    for (std::size_t at = 1; at < states.size(); ++at) {
        log.redo();
        expect_at(at);
    }
    EXPECT_FALSE(log.can_redo());
    // Other steps after an undo that went past a kept model.
    states.resize(states.size() - 50);
    for (int i = 0; i < 50; ++i) {
        log.undo();
    }
    expect_at(states.size() - 1);
    for (int i = 0; i < 50; ++i) {
        step(op::RenameElement { "e0", "again " + std::to_string(i) });
    }
    for (std::size_t at = states.size() - 1; at-- > 0;) {
        log.undo();
        expect_at(at);
    }
    EXPECT_FALSE(log.can_undo());
}

TEST(History, NotifiesSubscribersOnApplyUndoAndRedo)
{
    History log;
    std::vector<std::size_t> sizes; // of the model each call gets
    auto id = log.subscribe([&](const Model& m) { sizes.push_back(m.elements.size()); });
    apply(log, op::AddElement { a() });
    log.undo();
    log.redo();
    EXPECT_EQ(sizes, (std::vector<std::size_t> { 1, 0, 1 }));
    log.unsubscribe(id);
    log.undo();
    EXPECT_EQ(sizes.size(), 3u);
}

} // namespace history_test
