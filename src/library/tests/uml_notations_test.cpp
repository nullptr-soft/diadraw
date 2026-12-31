// The uml library's notation (`notation uml:interfacelists` in a view): the interfaces a component
// provides and requires drawn as rows in its box (draw_in_notation's `listed` and `row`), and when
// an interface keeps its ball or socket.

#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/editor/editor.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace uml_notations_test {

using namespace dd;

namespace {

    using Lines = std::vector<std::string>;

    const std::string kView = "view v {\n  include *\n  notation uml:interfacelists\n}\n";

    /// A component `shop` that provides `orders` and what `body` adds, drawn as lists.
    std::string document(const std::string& body, const std::string& after = kView)
    {
        return "import \"uml\"\n\nkind service = uml:component {\n}\n\n"
               "kind uses = uml:requires {\n}\n\nmodel {\n  shop = uml:component \"Shop\"\n"
               "  orders = uml:interface \"IOrders\"\n  shop -[uml:provides]-> orders\n"
            + body + "}\n\n" + after;
    }

    /// View `v` as its notation draws it.
    ResolvedView drawn(const std::string& source)
    {
        const Model model = test::parsed_model(source);
        const LibraryArt art = test::builtin_art(model);
        auto view = resolve_view(model, "v", kind_bases(art.kinds));
        EXPECT_TRUE(view.ok());
        draw_in_notation(*view, notation_art(art, view->view.notation));
        return std::move(*view);
    }

    const Element* find(const ResolvedView& view, std::string_view id)
    {
        const auto it = std::ranges::find(view.elements, id, &Element::id);
        return it == view.elements.end() ? nullptr : &*it;
    }

    Lines rows(const ResolvedView& view, std::string_view id, std::string_view compartment)
    {
        const Element* e = find(view, id);
        EXPECT_TRUE(e) << id;
        const Lines* lines = e ? e->compartment_lines(compartment) : nullptr;
        return lines ? *lines : Lines { };
    }

    editor::Session session_of(const std::string& source)
    {
        return editor::Session(source, [](const Model& m) { return test::builtin_art(m); });
    }

} // namespace

TEST(UmlNotations, InterfaceListsDrawsTheLinesAsRows)
{
    const std::string source
        = document("  pay = uml:interface \"IPayment\"\n"
                   "  log = uml:interface \"I\\nLog\"\n"
                   "  crm = service \"CRM\" {\n    inner = uml:class \"X\"\n  }\n"
                   "  shop -[uml:requires]-> pay\n"
                   "  shop -[uses]-> log\n"
                   "  crm -[uml:provides]-> pay\n");
    const ResolvedView view = drawn(source);
    // Two components that share an interface both name it, and it is drawn nowhere else.
    EXPECT_EQ(rows(view, "shop", "provided"), (Lines { "IOrders" }));
    EXPECT_EQ(rows(view, "shop", "required"), (Lines { "IPayment", "I Log" }));
    EXPECT_EQ(rows(view, "crm", "provided"), (Lines { "IPayment" }));
    EXPECT_TRUE(view.relationships.empty());
    EXPECT_EQ(test::element_ids(view), (Lines { "shop", "crm", "crm.inner" }));
    EXPECT_EQ(Lines(view.listed.begin(), view.listed.end()), (Lines { "log", "orders", "pay" }));

    const Model model = test::parsed_model(source);
    const std::string svg = test::render_with_art(model, "v", test::builtin_art(model));
    for (const char* text : { "provided interfaces", "required interfaces", ">IPayment<" }) {
        EXPECT_TRUE(test::contains(svg, text)) << text;
    }
    // The model and its other views are as they were.
    const ResolvedView own = drawn(document("", "view v {\n  include *\n}\n"));
    EXPECT_TRUE(find(own, "orders"));
    EXPECT_TRUE(rows(own, "shop", "provided").empty());
    EXPECT_TRUE(own.listed.empty());
}

TEST(UmlNotations, RowsWrittenInTheTextComeFirstAndANameOnce)
{
    const ResolvedView view = drawn("import \"uml\"\n\nmodel {\n  shop = uml:component \"Shop\"\n"
                                    "    provided \"ILog\"\n    provided \"IOrders\"\n"
                                    "  carts = uml:interface \"ICarts\"\n"
                                    "  orders = uml:interface \"IOrders\"\n"
                                    "  same = uml:interface \"ICarts\"\n"
                                    "  shop -[uml:provides]-> orders\n"
                                    "  shop -[uml:provides]-> carts\n"
                                    "  shop -[uml:provides]-> same\n}\n\n"
        + kView);
    EXPECT_EQ(rows(view, "shop", "provided"), (Lines { "ILog", "IOrders", "ICarts" }));
    EXPECT_EQ(test::element_ids(view), (Lines { "shop" }));
}

TEST(UmlNotations, ARowGoesInTheCornerTheKindsGiveIt)
{
    const std::string kind
        = "kind service = uml:component {\n  compartment provided \"\" { placement corner }\n}\n\n";
    const auto view = [&](const std::string& inside) {
        return drawn("import \"uml\"\n\n" + kind + "model {\n  shop = service \"Shop\"" + inside
            + "\n  orders = uml:interface \"IOrders\"\n  shop -[uml:provides]-> orders\n}\n\n"
            + kView);
    };
    for (const char* inside : { "", " {\n    inner = uml:class \"Inner\"\n  }" }) {
        const ResolvedView v = view(inside);
        EXPECT_FALSE(find(v, "orders")) << inside;
        EXPECT_EQ(rows(v, "shop", "provided"), (Lines { "IOrders" })) << inside;
    }
}

TEST(UmlNotations, AnInterfaceThatSaysMoreKeepsItsLines)
{
    struct Case {
        const char* what;
        std::string body;
        std::string view = kView;
        std::string styles = "";
    };
    // Each is about `pay`, which `shop` requires; `orders` is listed whatever becomes of it.
    const std::string pay = "  pay = uml:interface \"IPayment\"\n";
    const std::string line = "  shop -[uml:requires]-> pay\n";
    const std::vector<Case> cases {
        { "operations", "  pay = uml:interface \"IPayment\"\n    method \"pay()\"\n" + line },
        { "a classifier", "  pay = uml:interface \"IPayment\" classifier \"REST\"\n" + line },
        { "a tag of its own", "  pay = uml:interface \"IPayment\" tag \"old\"\n" + line },
        { "a style block naming it", pay + line, kView, "style pay {\n  fill \"#ff0000\"\n}\n\n" },
        { "a port's line",
            pay + line
                + "  web = uml:component \"Web\" {\n    http = port \"http\"\n  }\n"
                  "  web.http -[uml:provides]-> pay\n" },
        { "a class's line",
            pay + line + "  helper = uml:class \"Helper\"\n  helper -[uml:provides]-> pay\n" },
        { "another sort of line", pay + line + "  web = uml:component \"Web\"\n  web -> pay\n" },
        { "a line from it", pay + line + "  web = uml:component \"Web\"\n  pay -> web\n" },
        { "a label", pay + "  shop -[uml:requires]-> pay \"sync\"\n" },
        { "a tag", pay + "  shop -[uml:requires]-> pay tag \"hot\"\n" },
        { "a multiplicity", pay + "  shop -[uml:requires]-> pay\n    target multiplicity \"1\"\n" },
        { "a style block", pay + "  needs = shop -[uml:requires]-> pay\n", kView,
            "style needs {\n  stroke \"#ff0000\"\n}\n\n" },
        { "a note on its line",
            pay + "  needs = shop -[uml:requires]-> pay\n  why = uml:comment \"why\" on needs\n" },
        { "a note beside it", pay + line,
            "view v {\n  include *\n  notation uml:interfacelists\n"
            "  note \"why\" right of pay\n}\n" },
        { "a box around it", pay + line,
            "view v {\n  include *\n  notation uml:interfacelists\n"
            "  box \"zone\" around shop pay\n}\n" },
        { "an off-page connector", pay + "  needs = shop -[uml:requires]-> pay\n",
            "view v {\n  include *\n  notation uml:interfacelists\n  connector \"A\" needs\n}\n" },
    };
    for (const Case& c : cases) {
        SCOPED_TRACE(c.what);
        const ResolvedView view = drawn(document(c.body, c.styles + c.view));
        EXPECT_TRUE(find(view, "pay"));
        EXPECT_TRUE(rows(view, "shop", "required").empty());
        EXPECT_EQ(rows(view, "shop", "provided"), (Lines { "IOrders" }));
        EXPECT_FALSE(find(view, "orders"));
    }
    // No line ends at it: there is no list to be in.
    EXPECT_TRUE(find(drawn(document(pay)), "pay"));
    // Its component is not in the view.
    EXPECT_TRUE(find(
        drawn(document(pay + line, "view v {\n  include pay\n  notation uml:interfacelists\n}\n")),
        "pay"));
}

TEST(UmlNotations, AnInterfaceIsNotTakenOutOfABoxNoRowIsIn)
{
    const auto listed = [](const std::string& body) {
        return drawn("import \"uml\"\n\nmodel {\n" + body + "}\n\n" + kView).listed.size();
    };
    const std::string shop = "shop = uml:component \"Shop\"\n";
    const std::string pay = "pay = uml:interface \"IPayment\"\n";
    // With its component in the package or the group, whatever is outside: a row is there.
    for (const std::string box : { "p = uml:package \"P\"", "group \"P\"" }) {
        SCOPED_TRACE(box);
        const std::string in = box.starts_with("p") ? "p." : "";
        const std::string line = "-[uml:requires]-> " + in + "pay\n";
        EXPECT_EQ(listed(shop + box + " {\n" + pay + "}\nshop " + line), 0U);
        EXPECT_EQ(listed(box + " {\n" + shop + pay + "}\n" + in + "shop " + line), 1U);
        EXPECT_EQ(listed("crm = uml:component \"CRM\"\n" + box + " {\n" + shop + pay + "}\ncrm "
                      + line + in + "shop " + line),
            1U);
    }
    // `in` a group says the same as braces.
    const std::string lane = "lane = group \"Lane\"\n";
    const std::string pay_in = "pay = uml:interface \"IPayment\" in lane\n";
    const std::string requires_it = "shop -[uml:requires]-> pay\n";
    EXPECT_EQ(listed(lane + shop + pay_in + requires_it), 0U);
    EXPECT_EQ(listed(lane + "shop = uml:component \"Shop\" in lane\n" + pay_in + requires_it), 1U);
    // However far in: in a group that is in the interface's.
    EXPECT_EQ(listed(lane + "inner = group \"Inner\" in lane\n"
                  + "shop = uml:component \"Shop\" in inner\n" + pay_in + requires_it),
        1U);
    // One inside its own component.
    EXPECT_EQ(
        listed("shop = uml:component \"Shop\" {\n" + pay + "}\nshop -[uml:provides]-> shop.pay\n"),
        1U);
}

TEST(UmlNotations, ABoxTheViewLeavesOutKeepsNothing)
{
    const ResolvedView view = drawn("import \"uml\"\n\nmodel {\n  shop = uml:component \"Shop\"\n"
                                    "  p = uml:package \"P\" {\n"
                                    "    pay = uml:interface \"IPayment\"\n  }\n"
                                    "  shop -[uml:requires]-> p.pay\n}\n\nview v {\n"
                                    "  include shop p.pay\n  notation uml:interfacelists\n}\n");
    EXPECT_EQ(rows(view, "shop", "required"), (Lines { "IPayment" }));
}

TEST(UmlNotations, GroupsInACycleEnd)
{
    // Only a model read from JSON can have them.
    Model model
        = test::parsed_model(document("  group \"A\" {\n    web = uml:component \"Web\"\n  }\n"
                                      "  group \"B\" {\n    x = uml:component \"X\"\n  }\n"
                                      "  group \"C\" {\n    pay = uml:interface \"P\"\n  }\n"
                                      "  web -[uml:requires]-> pay\n"));
    const auto named = [&](std::string_view name) {
        for (const Group& g : model.groups) {
            if (g.name == name) {
                return g.id;
            }
        }
        return GroupId { };
    };
    const GroupId a = named("A"), b = named("B");
    ASSERT_TRUE(model.groups.contains(a) && model.groups.contains(b));
    for (const auto& [id, parent] : { std::pair { a, b }, std::pair { b, a } }) {
        Group group = *model.groups.find(id);
        group.parent = parent;
        model.groups.set(id, group);
    }
    const LibraryArt art = test::builtin_art(model);
    auto view = resolve_view(model, "v", kind_bases(art.kinds));
    ASSERT_TRUE(view.ok());
    draw_in_notation(*view, notation_art(art, view->view.notation));
    EXPECT_TRUE(find(*view, "pay"));
}

TEST(UmlNotations, HintsThatNameAListedInterfaceStay)
{
    editor::Session session = session_of(document("  web = uml:component \"Web\"\n",
        "view v {\n  include *\n  notation uml:interfacelists\n  layout fixed\n"
        "  pin shop at 0, 0\n  pin orders at 200, 0\n  pin web at 0, 200\n}\n"));
    ASSERT_TRUE(session.render("v").ok());
    // A gesture on another box leaves the interface's pin for the view's own drawing.
    const auto moved = session.drop("v", "web", Box { 300, 200, 120, 52 }, false);
    ASSERT_TRUE(moved.ok());
    EXPECT_TRUE(*moved);
    EXPECT_TRUE(test::contains(session.source(), "pin orders at 200, 0")) << session.source();
}

TEST(UmlNotations, AnAddedInterfaceIsARowWithNoHint)
{
    editor::Session session = session_of(document("",
        "view v {\n  include *\n  notation uml:interfacelists\n  layout fixed\n"
        "  pin shop at 0, 0\n}\n"));
    ASSERT_TRUE(session.render("v").ok());
    const auto [added, update] = test::ok(session.add_interface("shop", false, "v"));
    const auto render = session.render("v");
    ASSERT_TRUE(render.ok());
    EXPECT_TRUE(render->view.listed.contains(added));
    EXPECT_EQ(rows(render->view, "shop", "required"), (Lines { "New interface" }));
    EXPECT_TRUE(render->geometry.ignored_hints.empty()) << session.source();
}

TEST(UmlNotations, DrawioWritesTheBallsAndSaysSo)
{
    const Model model = test::parsed_model(document(""));
    const LibraryArt art = test::builtin_art(model);
    EXPECT_TRUE(notation_redraws(art, "uml:interfacelists"));
    editor::Session session = session_of(document(""));
    auto render = session.render("v", false, false);
    ASSERT_TRUE(render.ok());
    io::DrawioPage page { "v", std::move(render->geometry.nodes),
        std::move(render->geometry.edges) };
    page.own_drawing = true;
    Lines notes;
    const std::string xml = io::export_drawio(model, { page }, art, &notes);
    EXPECT_TRUE(test::contains(xml, "shape=lollipop"));
    ASSERT_EQ(notes.size(), 1U);
    EXPECT_TRUE(test::contains(notes[0], "without `notation uml:interfacelists`")) << notes[0];
}

TEST(UmlNotations, RowAndListedAreCheckedInAManifest)
{
    const auto bundle = Json::parse(R"({"format":"diadraw-library","formatVersion":1,"name":"acme",
      "version":"1.0.0","license":"MIT",
      "kinds":{"box":{"base":"rect","compartments":["input",{"name":"output","title":"Out"}]},
               "api":{"base":"ellipse","listed":true}},
      "relationships":{"gives":{"row":"output"},"takes":{"row":"inside"},"has":{"row":3}},
      "notations":{
        "ok":{"kinds":{"api":{"listed":true}}},
        "bad":{"kinds":{"api":{"listed":"yes"}},"relationships":{"gives":{"row":"output"}}},
        "nested":{"kinds":{"api":{"listed":true}},"relationships":{"gives":{"nest":true}}}}})");
    ASSERT_TRUE(bundle);
    const std::string undeclared = "row names the compartment of its source that can name its "
                                   "target, which a kind of this library must declare";
    EXPECT_EQ(test::issue_lines(library::validate_manifest(*bundle)),
        (Lines { "E kinds.api.listed: `listed` is a notation's drawing: set it under "
                 "notations.<name>.kinds.api",
            "E relationships.takes.row: " + undeclared, "E relationships.has.row: " + undeclared,
            "E notations.bad.kinds.api.listed: listed must be true or false",
            "E notations.bad.relationships.gives.row: `row` belongs to the relationship kind, not "
            "a notation",
            "W notations.nested.relationships.gives.nest: A line is drawn one way: as a row, or by "
            "nest" }));

    const auto no_row = Json::parse(R"({"format":"diadraw-library","formatVersion":1,"name":"acme",
      "version":"1.0.0","license":"MIT","kinds":{"api":{"base":"ellipse"}},
      "relationships":{"gives":{}},"notations":{"n":{"kinds":{"api":{"listed":true}}}}})");
    ASSERT_TRUE(no_row);
    EXPECT_EQ(test::issue_lines(library::validate_manifest(*no_row)),
        (Lines { "W notations.n: A kind is listed, but no relationship kind has a row to list it "
                 "in" }));
}

TEST(UmlNotations, AKindTheNotationLeavesOutListsNothing)
{
    const std::string manifest = R"({"format":"diadraw-library","formatVersion":1,"name":"acme",
      "version":"1.0.0","license":"MIT",
      "kinds":{"comp":{"base":"rect","compartments":["provided"]},"api":{"base":"ellipse"}},
      "relationships":{"gives":{"row":"provided"}},
      "notations":{"n":{"kinds":{"api":{"listed":true},"comp":{"hidden":true}}}}})";
    const auto bundle = library::parse_bundle(manifest);
    ASSERT_TRUE(bundle);
    const LibraryArt art = library::resolve_uses({ { "acme", "^1", "acme" } },
        { library::memory_source({ std::make_shared<const Json>(*bundle) }) })
                               .set.renderer();
    const Model model = test::parsed_model("import \"acme@^1\"\n\nmodel {\n  c = acme:comp \"C\"\n"
                                           "  a = acme:api \"A\"\n  c -[acme:gives]-> a\n}\n\n"
                                           "view v {\n  include *\n  notation acme:n\n}\n");
    auto view = resolve_view(model, "v", kind_bases(art.kinds));
    ASSERT_TRUE(view.ok());
    draw_in_notation(*view, notation_art(art, view->view.notation));
    EXPECT_EQ(test::element_ids(*view), (Lines { "c", "a" }));
    EXPECT_EQ(view->relationships.size(), 1U);
}

TEST(Cost, ManyLinesFromDeepComponentsListAnInterfaceInLinearTime)
{
    // `lines` lines from inside `depth` nested components to an interface in a group none is in.
    const auto list = [](int lines, int depth) {
        std::string open, close, path, joins;
        for (int i = 0; i < depth; ++i) {
            open += "c = uml:component \"C\" {\n";
            close += "}\n";
            path += "c.";
        }
        for (int i = 0; i < lines; ++i) {
            const std::string id = "s" + std::to_string(i);
            open += id + " = uml:component \"S\"\n";
            joins += path + id + " -[uml:requires]-> pay\n";
        }
        const Model model = test::parsed_model("import \"uml\"\n\nmodel {\ngroup \"G\" {\n"
                                               "pay = uml:interface \"P\"\n}\n"
            + open + close + joins + "}\n\n" + kView);
        const LibraryArt art = test::builtin_art(model);
        const auto view = resolve_view(model, "v", kind_bases(art.kinds));
        EXPECT_TRUE(view.ok());
        const LibraryArt drawn_with = notation_art(art, view->view.notation);
        return test::fastest_seconds([&] {
            ResolvedView copy = *view;
            draw_in_notation(copy, drawn_with);
        });
    };
    // Twelve times as deep is hardly more: what is round the sources is looked at once.
    EXPECT_LT(list(600, 240), 3 * list(600, 20) + 0.02);
}

TEST(Cost, ALibrarysRowsAreCheckedAgainstItsCompartmentsOnce)
{
    // One kind with many compartments, and `rows` lines drawn in the last.
    const auto check = [](int rows) {
        constexpr int kCompartments = 10000;
        std::string compartments, kinds;
        for (int i = 0; i < kCompartments; ++i) {
            compartments += (i ? ",\"c" : "\"c") + std::to_string(i) + "\"";
        }
        for (int i = 0; i < 20; ++i) {
            const std::string id = (i ? ",\"r" : "\"r") + std::to_string(i) + "\":";
            kinds += id
                + (i < rows ? "{\"row\":\"c" + std::to_string(kCompartments - 1) + "\"}" : "{}");
        }
        const auto bundle = Json::parse(
            R"({"name":"k","version":"1.0.0","license":"MIT","kinds":{"a":{"base":"rect",)"
            R"("compartments":[)"
            + compartments + R"(]}},"relationships":{)" + kinds
            + R"(},"notations":{"n":{"kinds":{"a":{"listed":true}}}}})");
        EXPECT_TRUE(bundle);
        return test::fastest_seconds([&] { (void)library::validate_manifest(*bundle); });
    };
    const double none = check(0);
    const double many = check(20);
    EXPECT_LT(many, 1.5 * none + 0.01) << none << " s without rows, " << many << " s with";
}

TEST(Cost, NotationsAreCheckedWithoutEveryRelationshipKindForEach)
{
    const auto check = [](int n) {
        std::string lines, notations;
        for (int i = 0; i < n; ++i) {
            const std::string at = (i ? "," : "") + std::string("\"x") + std::to_string(i) + "\":";
            lines += at + R"({"row":"c"})";
            notations += at + R"({"kinds":{"a":{"listed":true}}})";
        }
        const auto bundle = Json::parse(R"({"name":"k","version":"1.0.0","license":"MIT",)"
                                        R"("kinds":{"a":{"base":"rect","compartments":["c"]}},)"
                                        R"("relationships":{)"
            + lines + R"(},"notations":{)" + notations + "}}");
        EXPECT_TRUE(bundle);
        return test::fastest_seconds([&] { (void)library::validate_manifest(*bundle); });
    };
    EXPECT_LT(check(2000), 10 * check(500) + 0.02);
}

} // namespace uml_notations_test
