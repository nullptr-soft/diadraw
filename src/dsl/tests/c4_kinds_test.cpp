// The c4 library's kinds: browser and mobile apps built on container, the deployment kinds with
// their facts, an instance drawn as what it is an instance of, a node's instance count, C4's type
// line on its kinds, and the shape-kinds it had as errors that show what to write.

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/lsp/features.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace c4_kinds_test {

using namespace dd;

namespace {

    library::LibrarySet c4_set(const std::string& alias = "c4")
    {
        return test::builtin_set("c4", alias);
    }

    std::vector<std::string> messages_in(const std::string& source, const std::string& alias = "c4")
    {
        return test::unknown_reference_lines(dsl::parse(source).model, c4_set(alias));
    }

    constexpr const char* kDeployment = R"(import "c4"

model {
  bank = system "Internet banking" {
    web = container "Web app" classifier "Java" description "Serves the pages" tag "web"
    db = database "Database" classifier "Oracle"
  }
  live = c4:environment "Live" {
    host = c4:node "bigbank-web" classifier "Ubuntu" instances "4" {
      web = c4:instance of bank.web tag "blue"
      named = c4:instance "Web, the second" of bank.web classifier "Java 21"
    }
    lb = c4:infrastructure "Load balancer" classifier "F5"
  }
}

view live {
  include live live.host live.host.web live.host.named live.lb
}
)";

} // namespace

TEST(C4Kinds, TheLibraryHasItsKindsWithTheirFacts)
{
    const auto set = c4_set();
    for (const char* kind : { "c4:browserapp", "c4:mobileapp", "c4:environment", "c4:node",
             "c4:infrastructure", "c4:instance" }) {
        EXPECT_TRUE(set.has_kind(kind)) << kind;
    }
    // The browser and mobile apps are containers: a container's style and selector reach them.
    auto web = dsl::parse(
        "import \"c4\"\nmodel {\n  spa = c4:browserapp \"SPA\"\n  api = container \"API\"\n}\n"
        "view v {\n  include container\n}\n");
    ASSERT_TRUE(web.diagnostics.empty()) << web.diagnostics[0].message;
    auto view
        = test::ok(resolve_view(web.model, "v", library::builtin_kind_bases(web.model.libraries)));
    EXPECT_EQ(view.elements.size(), 2U);
    // A node's instances and an instance's `of` are its facts.
    auto facts = set.kind_facts("c4:node");
    ASSERT_EQ(facts.size(), 1U);
    EXPECT_EQ(facts[0].name, "instances");
    EXPECT_EQ(facts[0].type, FactType::Text);
    facts = set.kind_facts("c4:instance");
    ASSERT_EQ(facts.size(), 1U);
    EXPECT_EQ(facts[0].name, "of");
    EXPECT_EQ(facts[0].type, FactType::Element);
}

TEST(C4Kinds, AnInstanceIsDrawnAsWhatItIsAnInstanceOf)
{
    auto r = dsl::parse(kDeployment);
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    EXPECT_TRUE(messages_in(kDeployment).empty())
        << testing::PrintToString(messages_in(kDeployment));
    // The model keeps what was written; the view draws the container.
    EXPECT_EQ(r.model.elements.find("live.host.web")->kind, "c4:instance");
    auto view
        = test::ok(resolve_view(r.model, "live", library::builtin_kind_bases(r.model.libraries)));
    auto drawn = [&](const std::string& id) {
        auto it = std::find_if(view.elements.begin(), view.elements.end(),
            [&](const Element& e) { return e.id == id; });
        return it == view.elements.end() ? Element { } : *it;
    };
    const Element web = drawn("live.host.web");
    ASSERT_EQ(web.id, "live.host.web");
    EXPECT_EQ(web.kind, "container");
    EXPECT_EQ(web.name, "Web app");
    EXPECT_EQ(web.classifiers, (std::vector<std::string> { "Java" }));
    EXPECT_EQ(web.description, "Serves the pages");
    EXPECT_EQ(web.tags, (std::vector<std::string> { "web", "blue" }));
    // What it says itself wins.
    const Element named = drawn("live.host.named");
    ASSERT_EQ(named.id, "live.host.named");
    EXPECT_EQ(named.kind, "container");
    EXPECT_EQ(named.name, "Web, the second");
    EXPECT_EQ(named.classifiers, (std::vector<std::string> { "Java 21" }));

    const std::string svg = test::render_with_libraries(r.model, "live");
    EXPECT_TRUE(test::contains(
        test::item_svg(svg, "dd-node", "live.host.web"), ">[Container: Java]</text>"))
        << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "live.host.web"), ">Web app</text>"))
        << svg;
}

TEST(C4Kinds, AnInstanceOfSomethingCanNotDeployIsAWarning)
{
    const auto found = messages_in(R"(import "c4"
model {
  user = person "User"
  live = c4:environment "Live" {
    who = c4:instance of user
    what = c4:instance "What"
  }
}
)");
    EXPECT_EQ(found,
        (std::vector<std::string> {
            "W live.who: \"user\" is a person: an instance is of a system, a container, a database "
            "or a queue",
            "W live.what: An instance says what it is an instance of: write `of` and a system or a "
            "container",
        }));
}

TEST(C4Kinds, ANodeDrawsItsInstancesInItsCorner)
{
    auto r = dsl::parse(kDeployment);
    const std::string svg = test::render_with_libraries(r.model, "live");
    const std::string host = test::item_svg(svg, "dd-node", "live.host");
    EXPECT_TRUE(test::contains(host, "class=\"dd-c4-instances\"")) << host;
    EXPECT_TRUE(test::contains(host, ">x4</text>")) << host;
    // A node without the fact, and other kinds, draw none.
    EXPECT_FALSE(test::contains(test::item_svg(svg, "dd-node", "live.lb"), "dd-c4-instances"))
        << svg;
}

TEST(C4Kinds, C4KindsWriteTheirTypeWithTheirTechnology)
{
    auto r = dsl::parse(kDeployment);
    const std::string svg = test::render_with_libraries(r.model, "live");
    EXPECT_TRUE(test::contains(
        test::item_svg(svg, "dd-node", "live.lb"), ">[Infrastructure Node: F5]</text>"))
        << svg;
    EXPECT_TRUE(test::contains(
        test::item_svg(svg, "dd-node", "live.host"), "bigbank-web [Deployment Node: Ubuntu]"))
        << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "live"), "Live [Environment]"))
        << svg;
    // A kind that is not C4's keeps its classifiers alone.
    auto plain = dsl::parse("model {\n  a = process \"A\" classifier \"Go\"\n  b = system "
                            "\"B\"\n}\nview v { include * }\n");
    const std::string other = test::render_with_libraries(plain.model, "v");
    EXPECT_TRUE(test::contains(test::item_svg(other, "dd-node", "a"), ">[Go]</text>")) << other;
    EXPECT_TRUE(test::contains(test::item_svg(other, "dd-node", "b"), ">[Software System]</text>"))
        << other;
}

TEST(C4Kinds, TheOldShapeKindsAreErrorsThatShowWhatToWrite)
{
    const auto found = messages_in(R"(import "c4" as arch
model {
  a = arch:person_ext "A"
  b = arch:database "B"
  c = arch:web_browser "C"
  d = database "D"
}
style d { shape arch:database }
style arch:container_ext { fill "#ff0000" }
)",
        "arch");
    EXPECT_EQ(found,
        (std::vector<std::string> {
            "E a: \"arch:person_ext\" was renamed: write person … tag \"external\"",
            "E b: \"arch:database\" was renamed: write database",
            "E c: \"arch:web_browser\" was renamed: write arch:browserapp",
            "E arch:container_ext: \"arch:container_ext\" was renamed: write container tag "
            "\"external\"",
        }));
    // A view selector says the kind and the tag.
    auto r = dsl::parse("import \"c4\"\nmodel {\n  q = queue \"Q\" tag \"external\"\n}\nview v {\n"
                        "  include c4:queue_ext\n}\n");
    ASSERT_EQ(r.diagnostics.size(), 1U);
    EXPECT_EQ(
        r.diagnostics[0].message, "\"c4:queue_ext\" was renamed: write queue tag \"external\"");
}

TEST(C4Kinds, AnInstanceIsPickedAsWrittenAndStyledAsItsOwnOverWhatItIsDrawnAs)
{
    // A selector picks an instance by what was written, its kind and its own tags, so a container
    // view does not draw the deployed copies of its containers.
    auto r = dsl::parse(R"(import "c4" as dep
kind vm = dep:instance {
  stroke "#000000"
}
model {
  shop = system "Shop" {
    api = container "API" tag "core"
  }
  n = dep:node "Host" {
    a = dep:instance of shop.api tag "mine"
    b = vm of shop.api
  }
}
style container { fill "#ff0000" }
style dep:instance { fill "#00ff00" }
view by_kind {
  include container
}
view by_tag {
  include tag "core"
}
view by_instance {
  include dep:instance
}
view by_own_tag {
  include tag "mine"
}
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    EXPECT_TRUE(messages_in(dsl::print(r.model), "dep").empty());
    auto ids = [&](const std::string& v) {
        std::vector<std::string> out;
        for (const auto& e :
            test::ok(resolve_view(r.model, v, library::builtin_kind_bases(r.model.libraries)))
                .elements) {
            out.push_back(e.id);
        }
        return out;
    };
    EXPECT_EQ(ids("by_kind"), (std::vector<std::string> { "shop.api" }));
    EXPECT_EQ(ids("by_tag"), (std::vector<std::string> { "shop.api" }));
    EXPECT_EQ(ids("by_instance"), (std::vector<std::string> { "n.a", "n.b" }));
    EXPECT_EQ(ids("by_own_tag"), (std::vector<std::string> { "n.a" }));
    // Drawn as a container, an instance takes a container's look, and the blocks for the kinds it
    // was written with over it, with a declared kind's own look beneath.
    const std::string svg = test::render_with_libraries(r.model, "by_instance");
    const std::string a = test::item_svg(svg, "dd-node", "n.a");
    EXPECT_TRUE(test::contains(a, "fill=\"#00ff00\"")) << a;
    EXPECT_TRUE(test::contains(a, ">[Container]</text>")) << a;
    const std::string b = test::item_svg(svg, "dd-node", "n.b");
    EXPECT_TRUE(test::contains(b, "fill=\"#00ff00\"")) << b;
    EXPECT_TRUE(test::contains(b, "stroke=\"#000000\"")) << b;
}

TEST(C4Kinds, AnInstanceIsStyledAsItsElementWithItsOwnBlocksOverIt)
{
    auto r = dsl::parse(R"(import "c4"
kind vm = c4:instance {
  fill "#000001"
}
model {
  shop = system "Shop" {
    api = container "API" tag "core"
  }
  n = c4:node "Host" {
    a = c4:instance of shop.api tag "mine"
    b = vm of shop.api
    c = c4:instance of shop.api
    d = c4:instance of shop.api
  }
}
style * { shape "hexagon" fill "#000002" }
style container { shape "cylinder" fill "#000003" }
style tag "core" { strokeWidth 3 }
style shop.api { stroke "#0000dd" }
style tag "mine" { fill "#0000aa" }
style n.c { fill "#0000cc" }
style vm { fill "#0000bb" }
style c4:instance { fill "#00ff00" }
view deployed {
  include c4:instance
}
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    // Its `*` blocks are what it is an instance of's: a container's block shape wins over them.
    const auto view = test::ok(
        resolve_view(r.model, "deployed", library::builtin_kind_bases(r.model.libraries)));
    for (const auto& e : view.elements) {
        EXPECT_EQ(e.shape, std::optional<std::string>("cylinder")) << e.id;
    }
    const std::string svg = test::render_with_libraries(r.model, "deployed");
    auto fill = [&](const std::string& id) {
        const std::string item = test::item_svg(svg, "dd-node", id);
        // Every one has the block for the element it is an instance of (by its id and by its tag).
        EXPECT_TRUE(test::contains(item, "stroke=\"#0000dd\"")) << item;
        EXPECT_TRUE(test::contains(item, "stroke-width=\"3\"")) << item;
        for (const char* f :
            { "#000001", "#000002", "#000003", "#0000aa", "#0000bb", "#0000cc", "#00ff00" }) {
            if (test::contains(item, std::string("fill=\"") + f + "\"")) {
                return std::string(f);
            }
        }
        return std::string();
    };
    EXPECT_EQ(fill("n.a"), "#0000aa"); // its own tag's block over its kind's
    EXPECT_EQ(fill("n.b"), "#0000bb"); // the nearer kind's block, wherever it is written
    EXPECT_EQ(fill("n.c"), "#0000cc"); // the block that names it, over a later kind block
    EXPECT_EQ(fill("n.d"), "#00ff00"); // its kind's block over what it is an instance of's
}

TEST(C4Kinds, AThemeStylesAnInstanceAsItsElementWithItsOwnBlocksOverIt)
{
    auto r = dsl::parse(R"(import "c4"
theme brand {
  style container { fill "#111111" strokeWidth 4 }
  style c4:instance tag "hot" { fill "#abcdef" }
}
theme brand
model {
  shop = system "Shop" {
    api = container "API"
  }
  n = c4:node "Host" {
    a = c4:instance of shop.api
    b = c4:instance of shop.api tag "hot"
  }
}
view v {
  include c4:instance
}
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    const std::string svg = test::render_with_libraries(r.model, "v");
    const std::string a = test::item_svg(svg, "dd-node", "n.a");
    EXPECT_TRUE(test::contains(a, "fill=\"#111111\"")) << a;
    EXPECT_TRUE(test::contains(a, "stroke-width=\"4\"")) << a;
    const std::string b = test::item_svg(svg, "dd-node", "n.b");
    EXPECT_TRUE(test::contains(b, "fill=\"#abcdef\"")) << b;
    EXPECT_TRUE(test::contains(b, "stroke-width=\"4\"")) << b;
}

TEST(C4Kinds, AnInstancesCompartmentsAreInItsOwnKindsOrder)
{
    auto r = dsl::parse(R"(import "c4"
kind vm = c4:instance {
  compartment beta
  compartment alpha
}
kind service = container {
  compartment ops
}
model {
  s = service "Orders" ops "list"
  n = c4:node "Host" {
    x = vm of s alpha "A1" beta "B1"
  }
}
view v {
  include vm
}
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    const auto view
        = test::ok(resolve_view(r.model, "v", library::builtin_kind_bases(r.model.libraries)));
    ASSERT_EQ(view.elements.size(), 1U);
    const auto& x = view.elements.front();
    EXPECT_EQ(x.kind, "container");
    ASSERT_EQ(x.compartments.size(), 2U);
    EXPECT_EQ(x.compartments[0].name, "beta");
    EXPECT_EQ(x.compartments[1].name, "alpha");
}

TEST(C4Kinds, AnInstanceThatCanNotBeDrawnAsAnotherIsLeftAsItIs)
{
    auto r = dsl::parse(R"(import "c4" as arch
kind vm = arch:instance {}
theme drawio
model {
  api = container "API" classifier "Go"
  first = vm "First" of api
  second = arch:instance "Second" of first
  third = arch:instance "Third" of nothing
  imported = arch:instance of api tag "look" prop "drawio.id" "x"
}
view v {
  include *
}
style tag "look" { rounded true }
)");
    auto view
        = test::ok(resolve_view(r.model, "v", library::builtin_kind_bases(r.model.libraries)));
    auto kind_of = [&](const std::string& id) {
        for (const auto& e : view.elements) {
            if (e.id == id) {
                return e.kind;
            }
        }
        return std::string("missing");
    };
    EXPECT_EQ(kind_of("first"), "container"); // a kind declared on the instance, under an alias
    EXPECT_EQ(kind_of("second"), "arch:instance"); // an instance of an instance
    EXPECT_EQ(kind_of("third"), "arch:instance"); // of no element
    // An imported item with a look of its own keeps the look it came with: no type line.
    const std::string svg = test::render_with_libraries(r.model, "v");
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "first"), ">[Container: Go]</text>"))
        << svg;
    EXPECT_FALSE(test::contains(test::item_svg(svg, "dd-node", "imported"), "[Container")) << svg;
}

TEST(C4Kinds, ABrowserAppIsAContainerAndABoxWithCompartmentsHasNoType)
{
    auto r = dsl::parse(R"(import "c4"
kind service = container {
  compartment ops
}
model {
  spa = c4:browserapp "SPA" classifier "React"
  s = service "Orders" classifier "Kotlin" ops "list"
}
view v {
  include *
}
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    const std::string svg = test::render_with_libraries(r.model, "v");
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "spa"), ">[Container: React]</text>"))
        << svg;
    const std::string s = test::item_svg(svg, "dd-node", "s");
    EXPECT_TRUE(test::contains(s, "Kotlin")) << s;
    EXPECT_FALSE(test::contains(s, "Container")) << s;
}

TEST(C4Kinds, AKindDeclarationOnAnOldTaggedKindSaysItTakesNoTag)
{
    EXPECT_EQ(messages_in("import \"c4\"\nkind ext = c4:person_ext {}\n"),
        (std::vector<std::string> {
            "E : \"c4:person_ext\" was renamed: write person; a kind declaration takes no tag: "
            "its elements are now written person … tag \"external\"" }));
}

TEST(C4Kinds, AnInstancePrintsAndParsesBack)
{
    auto r = dsl::parse(kDeployment);
    auto back = dsl::parse(dsl::print(r.model));
    ASSERT_TRUE(back.diagnostics.empty()) << back.diagnostics[0].message;
    for (const std::string id : { "live.host.web", "live.host" }) {
        const Element* printed = back.model.elements.find(id);
        ASSERT_NE(printed, nullptr) << id;
        EXPECT_EQ(printed->facts, r.model.elements.find(id)->facts) << id;
    }
    EXPECT_EQ(dsl::print(back.model), dsl::print(r.model));
}

TEST(C4Kinds, AnInstancesOfOffersWhatC4Deploys)
{
    // As the inspector's pop-up does (library::LibraryCheck::element_fact_choices): not a person, a
    // node or itself.
    const std::string doc = "import \"c4\"\nmodel {\n  user = person\n  shop = system \"Shop\" {\n "
                            "   api = container\n  }\n"
                            "  n = c4:node \"N\" {\n    a = c4:instance of ";
    const std::string text = doc + "s\n  }\n}\n";
    std::vector<std::string> out;
    const lsp::LibraryContext context { c4_set(), { } };
    for (const auto& c : lsp::completions(text, doc.size() + 1, dsl::parse(text), &context)) {
        out.push_back(c.label);
    }
    EXPECT_EQ(out, (std::vector<std::string> { "shop", "shop.api" }));
}

TEST(C4Kinds, AfterAnInstancesOfTheElementsOtherClausesAreOffered)
{
    const std::string doc = "import \"c4\"\nmodel {\n  shop = system \"Shop\"\n  n = c4:node \"N\" "
                            "{\n    a = c4:instance of ";
    auto at = [&](const std::string& rest, const std::string& tail) {
        const std::string text = doc + rest + tail;
        std::vector<std::string> out;
        for (const auto& c : lsp::completions(text, doc.size() + rest.size(), dsl::parse(text))) {
            out.push_back(c.label);
        }
        return out;
    };
    auto has = [](const std::vector<std::string>& v, const std::string& x) {
        return std::ranges::find(v, x) != v.end();
    };
    const auto target = at("sh", "\n  }\n}\n");
    EXPECT_TRUE(has(target, "shop")) << testing::PrintToString(target);
    const auto after = at("shop ", "\n  }\n}\n");
    EXPECT_TRUE(has(after, "classifier")) << testing::PrintToString(after);
    EXPECT_FALSE(has(after, "shop")) << testing::PrintToString(after);
    // A view's `of` still offers the elements.
    const std::string view = "model {\n  shop = system \"Shop\"\n}\nview v of ";
    std::vector<std::string> scoped;
    for (const auto& c : lsp::completions(view, view.size(), dsl::parse(view))) {
        scoped.push_back(c.label);
    }
    EXPECT_TRUE(has(scoped, "shop")) << testing::PrintToString(scoped);
}

} // namespace c4_kinds_test
