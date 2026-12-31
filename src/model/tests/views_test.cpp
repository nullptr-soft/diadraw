// Port of packages/core/src/views.test.ts.

#include "diadraw/model/views.hpp"

#include "helpers.hpp"

namespace views_test {

using namespace dd;

namespace {

    Model shop_model()
    {
        Model m;
        m.elements.set("customer", make_element("customer", "person"));
        m.elements.set("shop", make_element("shop", "system"));
        m.elements.set("shop.web", make_element("shop.web", "container", { }, "shop"));
        m.elements.set("shop.db", make_element("shop.db", "database", { }, "shop"));
        m.relationships.set("r1", make_relationship("r1", { "customer" }, { "shop.web" }));
        m.relationships.set("r2", make_relationship("r2", { "shop.web" }, { "shop.db" }));
        m.views.set("all", make_view("all"));
        m.views.set("checkout", make_view("checkout", "shop"));
        View no_db = make_view("noDb");
        no_db.exclude = { "shop.db" };
        m.views.set("noDb", no_db);
        return m;
    }

    using dd::test::element_ids;

    std::vector<std::string> relationship_ids(const ResolvedView& r)
    {
        std::vector<std::string> out;
        for (const auto& rel : r.relationships) {
            out.push_back(rel.id);
        }
        return out;
    }

    ResolvedView resolve(const Model& m, const std::string& id)
    {
        return dd::test::ok(resolve_view(m, id));
    }

    using Ids = std::vector<std::string>;

} // namespace

TEST(ResolveView, IncludesEverythingForAnUnscopedInclude)
{
    auto r = resolve(shop_model(), "all");
    EXPECT_TRUE((element_ids(r) == Ids { "customer", "shop", "shop.web", "shop.db" }));
    EXPECT_TRUE(r.relationships.size() == 2);
}

TEST(ResolveView, LimitsToTheChildrenOfTheScope)
{
    auto r = resolve(shop_model(), "checkout");
    EXPECT_TRUE((element_ids(r) == Ids { "shop.web", "shop.db" }));
    EXPECT_TRUE((relationship_ids(r) == Ids { "r2" }));
}

TEST(ResolveView, DropsExcludedElementsAndTheirRelationships)
{
    auto r = resolve(shop_model(), "noDb");
    EXPECT_TRUE((element_ids(r) == Ids { "customer", "shop", "shop.web" }));
    EXPECT_TRUE((relationship_ids(r) == Ids { "r1" }));
}

TEST(ResolveView, AnExcludedContainerTakesWhatIsInsideIt)
{
    Model m = shop_model();
    m.elements.set("shop.web.ui", make_element("shop.web.ui", "component", { }, "shop.web"));
    m.relationships.set("r3", make_relationship("r3", { "customer" }, { "shop.web.ui" }));
    auto without = [&](std::vector<Selector> include, std::vector<Selector> exclude) {
        View v = make_view("v");
        v.include = std::move(include);
        v.exclude = std::move(exclude);
        m.views.set("v", v);
        return resolve(m, "v");
    };
    EXPECT_EQ(element_ids(without({ "*" }, { "shop" })), (Ids { "customer" }));
    // Picked by its kind, too, and at any depth: the line of the part inside goes to the shop.
    auto r = without({ "*" }, { "kind:container" });
    EXPECT_EQ(element_ids(r), (Ids { "customer", "shop", "shop.db" }));
    ASSERT_EQ(relationship_ids(r), (Ids { "r1" }));
    EXPECT_EQ(r.relationships[0].target.element, "shop");
    // `exclude` wins over a part `include` names, whether or not the view would draw the container.
    EXPECT_EQ(
        element_ids(without({ "customer", "shop.web.ui" }, { "shop" })), (Ids { "customer" }));
    EXPECT_EQ(
        element_ids(without({ "customer", "shop.db" }, { "kind:system" })), (Ids { "customer" }));
    // Only the part.
    EXPECT_EQ(element_ids(without({ "*" }, { "shop.web.ui" })),
        (Ids { "customer", "shop", "shop.web", "shop.db" }));
}

TEST(ResolveView, AnExcludedContainerTakesNothingBesideItByName)
{
    // An imported model sets parents without dotted ids, so what is inside is told by the parent.
    Model m;
    m.elements.set("box", make_element("box", "container"));
    m.elements.set("inner", make_element("inner", "component", { }, "box"));
    m.elements.set("box.like", make_element("box.like", "component"));
    View v = make_view("v");
    v.exclude = { "box" };
    m.views.set("v", v);
    EXPECT_EQ(element_ids(resolve(m, "v")), (Ids { "box.like" }));
}

// Many elements whose parents form cycles, as only a model read from JSON has: each is walked once.
TEST(Cost, ExcludingInAModelOfParentCyclesTakesLinearTime)
{
    auto seconds = [](int n) {
        Model m;
        m.elements.set("z", make_element("z", "container"));
        for (int i = 0; i < n; ++i) {
            const std::string a = "a" + std::to_string(i), b = "b" + std::to_string(i);
            m.elements.set(a, make_element(a, "container", { }, b));
            m.elements.set(b, make_element(b, "container", { }, a));
        }
        // Something is inside `z`, so the view looks round every element.
        m.elements.set("in", make_element("in", "component", { }, "z"));
        View v = make_view("v");
        v.exclude = { "z" };
        m.views.set("v", v);
        return dd::test::fastest_seconds(
            [&] { EXPECT_EQ(resolve(m, "v").elements.size(), 2u * static_cast<unsigned>(n)); });
    };
    const double small = seconds(250), large = seconds(2000);
    // Eight times the elements: linear is about 8 times, quadratic about 64.
    EXPECT_LT(large, 24 * small + 0.01) << small << " s for 250, " << large << " s for 2000";
}

TEST(ResolveView, AnExcludeInAModelWhoseParentsFormACycleEnds)
{
    Model m;
    m.elements.set("a", make_element("a", "container", { }, "b"));
    m.elements.set("b", make_element("b", "container", { }, "a"));
    m.elements.set("c", make_element("c", "container"));
    View v = make_view("v");
    v.exclude = { "a" };
    m.views.set("v", v);
    View scoped = make_view("scoped", "a");
    scoped.include = { "**" };
    scoped.exclude = { "c" };
    m.views.set("scoped", scoped);
    EXPECT_EQ(element_ids(resolve(m, "v")), (Ids { "c" }));
    // What hangs from a cycle goes with any element of it, whichever is looked at first: a view's
    // elements are looked at in the order of a hash set, hence several lists.
    Model ring;
    ring.elements.set("b", make_element("b", "container", { }, "c"));
    ring.elements.set("c", make_element("c", "container", { }, "d"));
    ring.elements.set("d", make_element("d", "container", { }, "b"));
    ring.elements.set("inB", make_element("inB", "component", { }, "b"));
    ring.elements.set("inD", make_element("inD", "component", { }, "d"));
    for (const auto& include : { Ids { "inB" }, Ids { "inD" }, Ids { "inB", "inD" },
             Ids { "inD", "inB" }, Ids { "b", "inD", "d", "inB" } }) {
        View all = make_view("v");
        all.include = include;
        all.exclude = { "c" };
        ring.views.set("v", all);
        EXPECT_EQ(element_ids(resolve(ring, "v")), Ids { });
    }
    // Naming what is inside one that goes, in a cycle or below a parent the model lacks.
    m.elements.set("lost", make_element("lost", "container", { }, "gone"));
    v.include = { "a", "b", "c", "lost" };
    const auto covered = ViewResolver(m, v).covered_includes();
    ASSERT_EQ(covered.size(), 1u);
    EXPECT_EQ(covered.at("b")->id, "a");
    m.elements.erase("lost");
    EXPECT_EQ(element_ids(resolve(m, "scoped")), (Ids { "a", "b" }));
}

TEST(ResolveView, ReportsAnUnknownView)
{
    auto r = resolve_view(shop_model(), "missing");
    ASSERT_FALSE(r.ok());
    EXPECT_TRUE(dd::test::contains(r.error().message, "not found"));
}

TEST(ResolveView, DrawsAPortWhereverItsOwnerIsDrawn)
{
    Model m = shop_model();
    m.elements.set("shop.web.http", make_element("shop.web.http", "port", { }, "shop.web"));
    m.relationships.set("r3", make_relationship("r3", { "customer" }, { "shop.web.http" }));
    View no_port = make_view("noPort", "shop");
    no_port.exclude = { "shop.web.http" };
    m.views.set("noPort", no_port);
    // A scoped view lists the scope's children only, and still draws the port on its owner.
    auto checkout = resolve(m, "checkout");
    EXPECT_TRUE((element_ids(checkout) == Ids { "shop.web", "shop.db", "shop.web.http" }));
    EXPECT_TRUE(checkout.is_port("shop.web.http"));
    EXPECT_FALSE(checkout.is_port("shop.web"));
    auto all = resolve(m, "all");
    EXPECT_TRUE(all.is_port("shop.web.http"));
    EXPECT_TRUE((relationship_ids(all) == Ids { "r1", "r2", "r3" }));
    // Left out, a line to it goes to its owner.
    auto without = resolve(m, "noPort");
    EXPECT_FALSE(without.is_port("shop.web.http"));
    EXPECT_TRUE((element_ids(without) == Ids { "shop.web", "shop.db" }));
    // A port of an element the view does not draw is not drawn either.
    m.views.set("customers", [] {
        View v = make_view("customers");
        v.include = { "customer" };
        return v;
    }());
    EXPECT_TRUE((element_ids(resolve(m, "customers")) == Ids { "customer" }));
}

TEST(ResolveView, AKindBuiltOnPortMakesPortsToo)
{
    Model m = shop_model();
    m.kinds.push_back(KindDef { "socket", std::string("port"), { }, { } });
    m.elements.set("shop.web.s", make_element("shop.web.s", "socket", { }, "shop.web"));
    EXPECT_TRUE(resolve(m, "all").is_port("shop.web.s"));
    EXPECT_TRUE(is_port_kind(m.kinds, "socket"));
    EXPECT_FALSE(is_port_kind(m.kinds, "container"));
}

TEST(ImpliedRelationships, LiftsRelationshipsOfHiddenChildrenToTheirVisibleAncestor)
{
    Model m = shop_model();
    View ctx = make_view("context");
    ctx.include = { "customer", "shop" };
    m.views = { };
    m.views.set("context", ctx);
    auto r = resolve(m, "context");
    ASSERT_TRUE(r.relationships.size() == 1);
    EXPECT_TRUE(r.relationships[0].id == "r1");
    EXPECT_TRUE(r.relationships[0].source.element == "customer");
    EXPECT_TRUE(r.relationships[0].target.element == "shop");
    EXPECT_TRUE(r.relationships[0].implied);
}

TEST(ImpliedRelationships, DrawsDirectLinesFirstAndOneLiftedLineForEachPairOfBoxes)
{
    Model m;
    for (const char* id : { "a", "b", "c" }) {
        m.elements.set(id, make_element(id, "container"));
        const std::string inner = std::string(id) + ".x";
        m.elements.set(inner, make_element(inner, "component", { }, id));
    }
    m.relationships.set("lifted1", make_relationship("lifted1", { "a.x" }, { "c.x" }));
    m.relationships.set("lifted2", make_relationship("lifted2", { "a" }, { "c.x" }));
    m.relationships.set("behind-direct", make_relationship("behind-direct", { "a.x" }, { "b" }));
    m.relationships.set("own-box", make_relationship("own-box", { "a.x" }, { "a" }));
    m.relationships.set("direct1", make_relationship("direct1", { "a" }, { "b" }));
    m.relationships.set("direct2", make_relationship("direct2", { "a" }, { "b" }));
    View v = make_view("v");
    v.include = { "a", "b", "c" };
    m.views.set("v", v);
    auto r = resolve(m, "v");
    Ids ids;
    for (const auto& line : r.relationships) {
        ids.push_back(line.id + (line.implied ? " lifted " : " ") + line.source.element + "->"
            + line.target.element);
    }
    EXPECT_EQ(ids, (Ids { "direct1 a->b", "direct2 a->b", "lifted1 lifted a->c" }));
}

TEST(ImpliedRelationships, DropsRelationshipsThatCollapseIntoOneElement)
{
    Model m = shop_model();
    View s = make_view("s");
    s.include = { "shop" };
    m.views = { };
    m.views.set("s", s);
    EXPECT_TRUE(resolve(m, "s").relationships.empty());
}

TEST(Views, ScopedViewsShowDirectChildrenOnlyAndLiftDeeperRelationships)
{
    Model m;
    m.elements.set("sys", make_element("sys", "system"));
    m.elements.set("sys.api", make_element("sys.api", "container", { }, "sys"));
    m.elements.set("sys.api.c", make_element("sys.api.c", "component", { }, "sys.api"));
    m.elements.set("sys.db", make_element("sys.db", "container", { }, "sys"));
    m.relationships.set("r", make_relationship("r", { "sys.api.c" }, { "sys.db" }));
    m.views.set("v", make_view("v", "sys"));
    auto r = resolve(m, "v");
    EXPECT_TRUE((element_ids(r) == Ids { "sys.api", "sys.db" }));
    ASSERT_TRUE(r.relationships.size() == 1);
    EXPECT_TRUE(r.relationships[0].source.element == "sys.api");
    EXPECT_TRUE(r.relationships[0].implied);
}

TEST(Views, GroupsAreListedOutermostFirstOnlyWhenUsed)
{
    Model m;
    m.groups.set("inner", Group { "inner", "Inner", "outer" });
    m.groups.set("outer", Group { "outer", "Outer", { } });
    m.groups.set("unused", Group { "unused", "Unused", { } });
    auto e = make_element("a", "process");
    e.group = "inner";
    m.elements.set("a", e);
    m.views.set("v", make_view("v"));
    auto r = resolve(m, "v");
    ASSERT_TRUE(r.groups.size() == 2);
    EXPECT_TRUE(r.groups[0].id == "outer");
    EXPECT_TRUE(r.groups[1].id == "inner");
}

TEST(Views, WithDefaultViewAddsAViewOfEverythingOnlyWhenThereIsNone)
{
    Model m;
    m.elements.set("a", make_element("a", "process"));
    auto with = with_default_view(m);
    EXPECT_TRUE(with.views.contains("default"));
    EXPECT_TRUE(with_default_view(with).views.size() == 1);
}

TEST(Views, WithDefaultViewOfAModelGivenUpKeepsItsViewsAndAddsOneOnlyWhenThereIsNone)
{
    Model m;
    m.elements.set("a", make_element("a", "process"));
    Model with = with_default_view(Model(m));
    EXPECT_TRUE(with.views.keys() == Ids { "default" });
    Model own = with;
    own.views.set("mine", make_view("mine"));
    Model kept = with_default_view(std::move(own));
    EXPECT_TRUE((kept.views.keys() == Ids { "default", "mine" }));
    EXPECT_TRUE(kept.elements.contains("a"));
}

namespace {

    /// A flowchart: a main flow calling `post`, a predefined process (a closed kind) whose children
    /// are its definition, and a loop (not closed) round two steps.
    Model flowchart_model()
    {
        Model m;
        m.elements.set("read", make_element("read", "process"));
        m.elements.set("each", make_element("each", "fc:loop"));
        m.elements.set("each.price", make_element("each.price", "process", { }, "each"));
        m.elements.set("each.post", make_element("each.post", "fc:predefined", { }, "each"));
        m.elements.set(
            "each.post.check", make_element("each.post.check", "decision", { }, "each.post"));
        m.elements.set(
            "each.post.write", make_element("each.post.write", "process", { }, "each.post"));
        m.relationships.set(
            "r1", make_relationship("r1", { "read", { } }, { "each.post.check", { } }));
        m.relationships.set(
            "r2", make_relationship("r2", { "each.post.check", { } }, { "each.post.write", { } }));
        m.views.set("main", make_view("main"));
        m.views.set("post", make_view("post", "each.post"));
        return m;
    }

    /// The flowchart library as the model sees it: `fc:predefined` is closed.
    KindBaseResolver flowchart_kinds()
    {
        return { [](const std::string&) { return std::optional<std::string>(); },
            [](const std::string& kind) { return kind == "fc:predefined"; } };
    }

} // namespace

TEST(ClosedKinds, AViewOfEverythingLeavesOutTheDefinitionOfAClosedElement)
{
    const Model m = flowchart_model();
    auto r = dd::test::ok(resolve_view(m, "main", flowchart_kinds()));
    EXPECT_EQ(element_ids(r), (Ids { "read", "each", "each.price", "each.post" }));
    // The line into the definition reaches the closed element.
    ASSERT_EQ(r.relationships.size(), 1U);
    EXPECT_EQ(r.relationships[0].target.element, "each.post");
}

TEST(ClosedKinds, AViewOfTheClosedElementShowsItsDefinition)
{
    auto r = dd::test::ok(resolve_view(flowchart_model(), "post", flowchart_kinds()));
    EXPECT_EQ(element_ids(r), (Ids { "each.post.check", "each.post.write" }));
    EXPECT_EQ(relationship_ids(r), (Ids { "r2" }));
}

TEST(ClosedKinds, WithoutTheLibraryEveryElementIsShown)
{
    auto r = dd::test::ok(resolve_view(flowchart_model(), "main"));
    EXPECT_EQ(r.elements.size(), 6U);
}

TEST(ClosedKinds, ANamedStepOfTheDefinitionIsShown)
{
    Model m = flowchart_model();
    View v = make_view("named");
    v.include = { "*", "each.post.write" };
    m.views.set("named", v);
    auto r = dd::test::ok(resolve_view(m, "named", flowchart_kinds()));
    EXPECT_EQ(
        element_ids(r), (Ids { "read", "each", "each.price", "each.post", "each.post.write" }));
}

TEST(ClosedKinds, AKindPicksNothingInsideAClosedElement)
{
    Model m = flowchart_model();
    View v = make_view("decisions");
    v.include = { "kind:decision" };
    m.views.set("decisions", v);
    const KindBaseResolver kinds = flowchart_kinds();
    auto r = dd::test::ok(resolve_view(m, "decisions", kinds));
    EXPECT_TRUE(r.elements.empty());
    const auto idle = ViewResolver(m, v, kinds).idle_selectors();
    ASSERT_EQ(idle.size(), 1U);
    EXPECT_EQ(idle[0].selector, "kind:decision");
    // And when the caller hands over the candidates, as ViewResolver::selector_candidates finds
    // them.
    const auto candidates = ViewResolver(m, v, kinds).selector_candidates();
    EXPECT_EQ(candidates.size(), m.elements.size() - 2); // without the definition's two steps
    EXPECT_EQ(ViewResolver(m, v, kinds).idle_selectors(&candidates).size(), 1U);
}

TEST(ClosedKinds, AKindBuiltOnAClosedKindIsClosed)
{
    Model m = flowchart_model();
    KindDef sub;
    sub.name = "sub";
    sub.base = "fc:predefined";
    m.kinds.push_back(sub);
    Element called = make_element("each.post", "sub", { }, "each");
    m.elements.set("each.post", called);
    auto r = dd::test::ok(resolve_view(m, "main", flowchart_kinds()));
    EXPECT_EQ(element_ids(r), (Ids { "read", "each", "each.price", "each.post" }));
}

TEST(ClosedKinds, AFunctionIsAResolverThatKnowsNoClosedKinds)
{
    const KindBaseResolver bases = [](const std::string& kind) -> std::optional<std::string> {
        return kind == "fc:predefined" ? std::optional<std::string>("process") : std::nullopt;
    };
    EXPECT_TRUE(bases);
    EXPECT_EQ(bases("fc:predefined"), "process");
    EXPECT_FALSE(bases.is_closed("fc:predefined"));
    EXPECT_FALSE(KindBaseResolver { });
}

TEST(ClosedKinds, AParentCycleEndsTheWalk)
{
    Model m = flowchart_model();
    // A model read from JSON may have parents in a cycle; many elements make a deep walk.
    for (int i = 0; i < 20000; ++i) {
        const std::string id = "x" + std::to_string(i);
        m.elements.set(id, make_element(id, "process"));
    }
    m.elements.set("a", make_element("a", "process", { }, "b"));
    m.elements.set("b", make_element("b", "process", { }, "a"));
    auto r = dd::test::ok(resolve_view(m, "main", flowchart_kinds()));
    EXPECT_EQ(r.elements.size(), 20006U);
}

// The rule index picks the same blocks as a walk over every rule, for the cases its tag buckets
// could get wrong: an empty tag, a tag written twice, a line's tag block, an element's tag block
// on a line (which must not apply) and a block that names the item with a tag.
TEST(RuleIndexParity, PicksWhatEveryRuleWouldForTags)
{
    auto rule
        = [](StyleTarget target, std::optional<std::string> kind, std::optional<std::string> tag,
              const std::string& key, const std::string& value) {
              StyleRule r;
              r.target = target;
              r.kind = std::move(kind);
              r.tag = std::move(tag);
              r.style.set(key, value);
              return r;
          };
    const std::vector<StyleRule> rules {
        rule(StyleTarget::Elements, std::nullopt, std::string(), "fill", "#ff0000"),
        rule(StyleTarget::Relationships, std::nullopt, std::string(), "stroke", "#00ff00"),
        rule(StyleTarget::Elements, std::nullopt, std::string("t"), "fontColor", "#0000ff"),
        rule(StyleTarget::Relationships, std::nullopt, std::string("t"), "strokeWidth", "2"),
        rule(StyleTarget::Elements, std::string("a"), std::string("t"), "opacity", "50"),
        rule(StyleTarget::Elements, std::nullopt, std::nullopt, "rounded", "1"),
    };
    const RuleIndex index(rules);
    Element a;
    a.id = "a";
    a.kind = "process";
    for (const auto& tags :
        std::vector<std::vector<std::string>> { { "" }, { "t", "t" }, { "t", "" }, { } }) {
        a.tags = tags;
        const auto& lineage = index.lineage(a.written_kind());
        EXPECT_EQ(rule_style(index, a, Style { }), rule_style(rules, a, lineage)) << tags.size();
        Relationship r;
        r.id = "a->b";
        r.tags = tags;
        EXPECT_EQ(rule_style(index, r, Style { }), rule_style(rules, r, Style { }, { }))
            << tags.size();
    }
    a.tags = { "" };
    EXPECT_NE(rule_style(index, a, Style { }).find("fill"), nullptr);
}

TEST(ResolveView, SharesWhatItDrawsAsWrittenWithTheModel)
{
    Model model = test::parsed_model(R"(kind gate = system { shape hexagon }
style system { fill "#ff0000" }
model {
  a = system "A"
  b = gate "B"
  outer = system "Outer" { inner = container "Inner" }
  a -> b
  a -> outer.inner
}
view v {
  include *
  exclude outer.inner
}
)");
    const ResolvedView view = test::ok(resolve_view(model, "v"));
    auto at = [](const auto& items, std::string_view id) {
        return std::ranges::find(items, id, [](const auto& item) { return item.id; });
    };
    EXPECT_EQ(&*at(view.elements, "a"), model.elements.find("a"));
    EXPECT_EQ(&*at(view.relationships, "a->b"), model.relationships.find("a->b"));
    EXPECT_TRUE(view.styles.shares_with(model.styles));
    EXPECT_TRUE(view.kinds.shares_with(model.kinds));
    // One of a declared kind, and a line lifted to what its end is in, are the view's own.
    EXPECT_NE(&*at(view.elements, "b"), model.elements.find("b"));
    EXPECT_EQ(at(view.elements, "b")->kind, "system");
    EXPECT_EQ(model.elements.find("b")->kind, "gate");
    const auto lifted = at(view.relationships, "a->outer.inner");
    ASSERT_NE(lifted, view.relationships.end());
    EXPECT_EQ(lifted->target.element, "outer");
    EXPECT_EQ(model.relationships.find("a->outer.inner")->target.element, "outer.inner");

    // The view keeps what it draws when the model changes or goes.
    model = Model { };
    EXPECT_EQ(at(view.elements, "a")->name, "A");
    EXPECT_EQ(view.styles.size(), 1u);
}

TEST(ResolveView, CopiesOnlyWhatADrawioDocumentRestyles)
{
    const Model model = test::parsed_model(R"(theme drawio
style tag "red" { fill "#ff0000" }
model {
  a = system "A" tag "red"
  b = system "B"
}
view v { include * }
)");
    const ResolvedView view = test::ok(resolve_view(model, "v"));
    ASSERT_EQ(view.elements.size(), 2u);
    EXPECT_NE(&view.elements[0], model.elements.find("a"));
    ASSERT_TRUE(view.elements[0].style);
    EXPECT_NE(view.elements[0].style->find("fill"), nullptr);
    EXPECT_FALSE(model.elements.find("a")->style);
    EXPECT_EQ(&view.elements[1], model.elements.find("b"));
}

} // namespace views_test
