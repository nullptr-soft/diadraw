// Named compartments: a kind declares the compartments its elements draw, and a line under an
// element's head adds to the compartment its word names (`attribute "…"`, `slot "…"`). How the
// kinds declare them (a library's manifest, a document's `kind`), how the lines lower, print,
// patch and travel through JSON, the messages for a word the kind lacks, and how they draw.

#include <gtest/gtest.h>

#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/json.hpp"
#include "diadraw/model/operations.hpp"
#include "helpers.hpp"

namespace compartments_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    using test::errors;
    using test::warnings;

    const char* const kUml = R"dd(import "uml"

model {
  order = uml:class "Order"
    parameter "T"
    attribute "- id: UUID"
    method "+ place()"
  first = uml:object "first: Order"
    slot "id = 42"
  paid = uml:state "Paid"
    behavior "entry / notify()"
    behavior "do / ship()"
  pay = uml:usecase "Pay"
    extension "voucher"
  billing = uml:interface "Billing"
    method "+ bill()"
  plug = uml:interface "Plug"
}
)dd";

    std::vector<std::string> lines(const Element& e, std::string_view name)
    {
        return test::compartment_lines_of(e, name);
    }

    std::vector<std::string> names_of(const KindDef& kind)
    {
        std::vector<std::string> out;
        for (const auto& c : kind.compartments) {
            out.push_back(c.name);
        }
        return out;
    }

} // namespace

TEST(Compartments, TheUmlKindsDeclareThem)
{
    EXPECT_EQ(library::builtin_kind_compartments("uml", "class"),
        (std::vector<std::string> { "parameter", "attribute", "method" }));
    EXPECT_EQ(
        library::builtin_kind_compartments("uml", "object"), (std::vector<std::string> { "slot" }));
    EXPECT_EQ(library::builtin_kind_compartments("uml", "state"),
        (std::vector<std::string> { "behavior" }));
    EXPECT_EQ(library::builtin_kind_compartments("uml", "usecase"),
        (std::vector<std::string> { "extension" }));
    EXPECT_EQ(library::builtin_kind_compartments("uml", "component"),
        (std::vector<std::string> { "provided", "required" }));
    // Titled lists hold no classifier's members, so an importer puts none there.
    EXPECT_FALSE(library::builtin_member_compartments("uml", "component"));
    EXPECT_FALSE(library::builtin_member_compartments("uml", "usecase"));
    EXPECT_TRUE(library::builtin_member_compartments("uml", "state"));
    EXPECT_TRUE(library::builtin_kind_compartments("uml", "actor").empty());
    EXPECT_TRUE(library::builtin_kind_compartments("nope", "class").empty());
}

TEST(Compartments, AComponentListsItsInterfaces)
{
    ParseResult r = parse(R"(import "uml"

model {
  shop = uml:component "Shop"
    required "IPayment"
    provided "IOrders"
}
)");
    EXPECT_TRUE(errors(r).empty() && warnings(r).empty());
    const Element& shop = *r.model.elements.find("shop");
    EXPECT_EQ(lines(shop, "provided"), (std::vector<std::string> { "IOrders" }));
    EXPECT_EQ(lines(shop, "required"), (std::vector<std::string> { "IPayment" }));
    EXPECT_EQ(parse(print(r.model)).model.elements.find("shop")->compartments, shop.compartments);
    // The word of the line kind, `uml:provides`, is the likeliest slip.
    const auto slip = errors(
        parse("import \"uml\"\nmodel {\n  a = uml:component \"A\" provides \"IOrders\"\n}\n"));
    ASSERT_EQ(slip.size(), 1U);
    EXPECT_NE(slip[0].find("provided"), std::string::npos) << slip[0];
}

TEST(Compartments, LinesLowerIntoTheirCompartments)
{
    ParseResult r = parse(kUml);
    EXPECT_TRUE(errors(r).empty()) << errors(r)[0];
    EXPECT_TRUE(warnings(r).empty()) << warnings(r)[0];
    const Element& order = *r.model.elements.find("order");
    EXPECT_EQ(order.compartments,
        (std::vector<Compartment> { { "parameter", { "T" } }, { "attribute", { "- id: UUID" } },
            { "method", { "+ place()" } } }));
    EXPECT_EQ(
        lines(*r.model.elements.find("first"), "slot"), (std::vector<std::string> { "id = 42" }));
    EXPECT_EQ(lines(*r.model.elements.find("paid"), "behavior"),
        (std::vector<std::string> { "entry / notify()", "do / ship()" }));
    // Each compartment once, in the order first written, its lines in theirs.
    ParseResult mixed = parse("import \"uml\"\nmodel {\n  a = uml:class method \"m()\" attribute "
                              "\"x\" method \"n()\"\n}\n");
    EXPECT_EQ(mixed.model.elements.find("a")->compartments,
        (std::vector<Compartment> { { "method", { "m()", "n()" } }, { "attribute", { "x" } } }));
}

TEST(Compartments, PrintOneLineEachUnderTheHead)
{
    const std::string printed = print(parse(kUml).model);
    EXPECT_NE(
        printed.find(
            "  order = uml:class \"Order\"\n    parameter \"T\"\n    attribute \"- id: UUID\"\n"
            "    method \"+ place()\"\n"),
        std::string::npos)
        << printed;
    EXPECT_NE(printed.find("  paid = uml:state \"Paid\"\n    behavior \"entry / notify()\"\n    "
                           "behavior \"do / ship()\"\n"),
        std::string::npos)
        << printed;
    EXPECT_EQ(print(parse(printed).model), printed);
}

TEST(Compartments, AWordTheKindLacksIsAnErrorThatSaysWhatItHas)
{
    auto first_error = [](const std::string& body) {
        auto e = errors(parse("import \"uml\"\nmodel {\n" + body + "\n}\n"));
        return e.empty() ? std::string() : e[0];
    };
    EXPECT_EQ(first_error("  a = uml:class attribte \"x\""),
        "\"uml:class\" has no compartment \"attribte\"; did you mean attribute?");
    EXPECT_EQ(first_error("  a = uml:state slot \"x\""),
        "\"uml:state\" has no compartment \"slot\"; its compartments are behavior");
    // The members any element once had say where they are now.
    EXPECT_EQ(first_error("  a = container attribute \"x\""),
        "Unknown clause \"attribute\": \"container\" has no compartments; a class of the uml "
        "library has attribute lines");
    EXPECT_EQ(first_error("  a = uml:actor method \"x\""),
        "Unknown clause \"method\": \"uml:actor\" has no compartments; a class of the uml library "
        "has method lines");
    EXPECT_EQ(first_error("  a = container risk \"x\""),
        "Unknown clause \"risk\": \"container\" has no compartments; a kind of your own can "
        "declare one: "
        "compartment risk");
    // A clause misnamed or misspelled says which clause it is.
    EXPECT_EQ(first_error("  a = container tech \"Go\""),
        "Unknown clause \"tech\"; did you mean classifier?");
    EXPECT_EQ(first_error("  a = container clasifier \"Go\""),
        "Unknown clause \"clasifier\"; did you mean classifier?");
    // The line is dropped, not drawn.
    ParseResult r = parse("import \"uml\"\nmodel {\n  a = uml:state slot \"x\"\n}\n");
    EXPECT_TRUE(r.model.elements.find("a")->compartments.empty());
    // A line has none.
    EXPECT_EQ(first_error("  a = container\n  b = container\n  a -> b attribute \"x\""),
        "A line has no compartments: \"attribute\" adds a line to an element's compartment");
}

TEST(Compartments, AKindTheCoreDoesNotKnowKeepsItsLines)
{
    // An unknown kind is warned about once, and its lines are kept: the host checks a library on
    // disk, and parses with it, which tells a text fact from a compartment's line.
    ParseResult r = parse(
        "import \"acme@^1\"\nmodel {\n  a = acme:box risk \"high\"\n  b = thing note \"x\"\n}\n");
    EXPECT_TRUE(errors(r).empty()) << errors(r)[0];
    EXPECT_EQ(lines(*r.model.elements.find("a"), "risk"), (std::vector<std::string> { "high" }));
    EXPECT_EQ(lines(*r.model.elements.find("b"), "note"), (std::vector<std::string> { "x" }));
}

TEST(Compartments, ABuiltInShapeThatDrawsAKindHasItsCompartments)
{
    // bpmn's kinds and c4's kinds built on a built-in one (`bpmn:annotation`, `c4:browserapp`) have
    // that kind's compartments, none: a line in one is the error, as for the kind.
    ParseResult r = parse(
        "import \"bpmn\"\nimport \"c4\"\nmodel {\n  a = bpmn:annotation \"A\" detail \"x\"\n"
        "  b = c4:browserapp \"B\" detail \"y\"\n}\n");
    ASSERT_EQ(errors(r).size(), 2U) << testing::PrintToString(errors(r));
    for (const auto& e : errors(r)) {
        EXPECT_NE(e.find("\"detail\""), std::string::npos) << e;
    }
    EXPECT_TRUE(r.model.elements.find("a")->compartments.empty());
    EXPECT_TRUE(r.model.elements.find("b")->compartments.empty());
}

TEST(Compartments, ADeclaredKindDeclaresItsOwnAndKeepsItsBases)
{
    const std::string source = R"dd(import "uml"

kind requirement = process {
  compartment risk
  compartment verify
  fill "#ffffff"
}

kind entity = uml:class {
  compartment key
}

kind table = entity {}

model {
  r = requirement "Login" risk "high" verify "by test"
  t = table "Orders"
    key "id"
    attribute "total"
  bad = requirement slot "x"
}
)dd";
    ParseResult r = parse(source);
    EXPECT_EQ(errors(r),
        (std::vector<std::string> {
            "\"requirement\" has no compartment \"slot\"; its compartments are risk, verify" }));
    EXPECT_EQ(names_of(r.model.kinds[0]), (std::vector<std::string> { "risk", "verify" }));
    EXPECT_EQ(declared_compartments(r.model.kinds, "table"), (std::vector<std::string> { "key" }));
    EXPECT_EQ(r.model.elements.find("t")->compartments,
        (std::vector<Compartment> { { "key", { "id" } }, { "attribute", { "total" } } }));
    const std::string printed = print(r.model);
    EXPECT_NE(printed.find("kind requirement = process {\n  compartment risk\n  compartment "
                           "verify\n  fill \"#ffffff\"\n}"),
        std::string::npos)
        << printed;
    EXPECT_EQ(print(parse(printed).model), printed);
}

TEST(Compartments, ACompartmentsNameIsNotAClause)
{
    ParseResult r = parse(
        "kind k = process {\n  compartment tag\n  compartment risk\n  compartment risk\n}\n");
    EXPECT_EQ(errors(r),
        (std::vector<std::string> { "\"tag\" is a word of the language, so it cannot name a "
                                    "compartment; give it another name" }));
    EXPECT_EQ(warnings(r),
        (std::vector<std::string> {
            "Compartment \"risk\" is already declared here; the last one wins" }));
    EXPECT_EQ(names_of(r.model.kinds[0]), (std::vector<std::string> { "risk" }));
    ParseResult line = parse("kind weak = relationship {\n  compartment risk\n}\n");
    EXPECT_EQ(warnings(line),
        (std::vector<std::string> {
            "A relationship kind has no compartments: a line draws none" }));
    EXPECT_FALSE(is_compartment_name("on"));
    EXPECT_FALSE(is_compartment_name("in"));
    EXPECT_FALSE(is_compartment_name("group"));
    EXPECT_FALSE(is_compartment_name("a.b"));
    EXPECT_TRUE(is_compartment_name("literal"));
}

TEST(Compartments, AGroupAfterAnElementIsStillAGroup)
{
    ParseResult r
        = parse("model {\n  a = container\n  group \"Build\" {\n    b = container\n  }\n}\n");
    EXPECT_TRUE(errors(r).empty()) << errors(r)[0];
    EXPECT_TRUE(r.model.elements.find("a")->compartments.empty());
    EXPECT_TRUE(r.model.elements.find("b")->group.has_value());
}

TEST(Compartments, APatchAddsALineToANewCompartmentUnderTheLast)
{
    const std::string source = std::string(kUml);
    ParseResult parsed = parse(source);
    Element first = *parsed.model.elements.find("first");
    first.add_compartment_line("slot", "total = 3");
    auto r = test::ok(update_source(source, op::UpdateElement { first }, &parsed));
    EXPECT_NE(r.source.find("    slot \"id = 42\"\n    slot \"total = 3\"\n"), std::string::npos)
        << r.source;
    EXPECT_TRUE(r.minimal);

    parsed = parse(source);
    Element order = *parsed.model.elements.find("order");
    order.set_compartment_lines("parameter", { });
    order.compartments[0].lines[0] = "- id: Long";
    r = test::ok(update_source(source, op::UpdateElement { order }, &parsed));
    EXPECT_NE(r.source.find("  order = uml:class \"Order\"\n    attribute \"- id: Long\"\n    "
                            "method \"+ place()\"\n"),
        std::string::npos)
        << r.source;
}

TEST(Compartments, TravelThroughJson)
{
    Model model = parse(kUml).model;
    const Element& order = *model.elements.find("order");
    EXPECT_EQ(test::ok(element_from_json(to_json(order))), order);
    Json bad = to_json(order);
    Json compartments = Json::array();
    Json c = Json::object();
    c.set("name", "on");
    c.set("lines", Json::array());
    compartments.push(std::move(c));
    bad.set("compartments", std::move(compartments));
    EXPECT_FALSE(element_from_json(bad).ok());
    KindDef k { "entity", "uml:class", std::nullopt, { }, { { "key" } } };
    EXPECT_EQ(test::ok(kind_from_json(to_json(k))), k);
}

TEST(Compartments, TheOperationsRefuseABadCompartment)
{
    Model model = parse(kUml).model;
    Element order = *model.elements.find("order");
    order.compartments.push_back({ "method", { "x" } });
    EXPECT_TRUE(test::contains(
        test::apply_error(model, op::UpdateElement { order }), "the compartment \"method\" twice"));
    order = *model.elements.find("order");
    order.compartments.push_back({ "tag", { "x" } });
    EXPECT_TRUE(test::contains(
        test::apply_error(model, op::UpdateElement { order }), "not a compartment's name"));
    order = *model.elements.find("order");
    order.compartments.push_back({ "extra", { } });
    EXPECT_TRUE(test::contains(
        test::apply_error(model, op::UpdateElement { order }), "an empty compartment"));
}

TEST(Compartments, TheKindsOrderDrawsThem)
{
    Model model = parse(std::string(kUml) + "view all { include * }\n").model;
    const std::string svg = test::render_with_libraries(model, "all");
    // The class: its parameters in a dashed box over the corner, then attributes, then methods.
    const std::string order = test::item_svg(svg, "dd-node", "order");
    ASSERT_FALSE(order.empty()) << svg;
    EXPECT_TRUE(test::contains(order, "stroke-dasharray=\"4 3\"")) << order;
    EXPECT_LT(order.find("- id: UUID"), order.find("+ place()"));
    // A state keeps its rounded corners and draws its behaviour.
    const std::string paid = test::item_svg(svg, "dd-node", "paid");
    EXPECT_TRUE(test::contains(paid, "rx=\"10\"")) << paid;
    EXPECT_TRUE(test::contains(paid, "entry / notify()")) << paid;
    // A use case's compartment has a heading.
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "pay"), "extension points"));
    // An interface with operations is a box; one without stays a lollipop, its own size.
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "billing"), "+ bill()"));
    Geometry g = test::layout_with_libraries(model, "all");
    EXPECT_EQ(g.nodes.find("plug")->width, 24);
    EXPECT_GT(g.nodes.find("billing")->width, 24);
    // An object with no slots still shows its empty compartment; a state without lines draws none.
    EXPECT_GT(g.nodes.find("first")->height, 40);
}

TEST(Compartments, ALibraryManifestIsChecked)
{
    auto issues = [](const std::string& compartments) {
        auto manifest = Json::parse(
            R"({"name":"acme","version":"1.0.0","license":"MIT","kinds":{"box":{"base":"rect",)"
            R"("compartments":)"
            + compartments + "}}}");
        std::vector<std::string> out;
        for (const auto& i : library::validate_manifest(*manifest)) {
            if (i.path && i.path->find("compartments") != std::string::npos) {
                out.push_back(i.message);
            }
        }
        return out;
    };
    EXPECT_TRUE(issues(
        R"(["risk", {"name":"notes","title":"notes","keepEmpty":true}, {"name":"p","placement":"corner"}])")
            .empty());
    EXPECT_EQ(issues(R"("risk")"), (std::vector<std::string> { "compartments must be a list" }));
    EXPECT_EQ(issues(R"(["risk", "risk"])"),
        (std::vector<std::string> { "Compartment \"risk\" is listed twice" }));
    EXPECT_EQ(issues(R"([3])"),
        (std::vector<std::string> { "A compartment is a name or an object with a name" }));
    EXPECT_EQ(issues(R"(["on"])"),
        (std::vector<std::string> { "\"on\" cannot name a compartment: it is not an identifier, or "
                                    "it is a word of the language" }));
    EXPECT_EQ(issues(R"([{"name":"x","keepEmpty":"yes","placement":"left"}])"),
        (std::vector<std::string> { "keepEmpty must be true or false",
            "placement must be \"corner\", or left out for a compartment under the name" }));
}

TEST(Compartments, AKindsCompartmentsAsTheHostKnowsThem)
{
    Model model
        = parse("import \"uml\"\nkind entity = uml:class {\n  compartment key\n}\nmodel {\n}\n")
              .model;
    KindResolver kinds = test::builtin_art(model).kinds;
    EXPECT_EQ(library::kind_compartments(model.kinds, "entity", kinds),
        (std::optional<std::vector<std::string>> {
            { "parameter", "attribute", "method", "key" } }));
    EXPECT_EQ(library::kind_compartments(model.kinds, "container", kinds),
        (std::optional<std::vector<std::string>>(std::vector<std::string> { })));
    EXPECT_EQ(library::kind_compartments(model.kinds, "thing", kinds), std::nullopt);
    EXPECT_EQ(library::kind_compartments(model.kinds, "uml:nothing", kinds), std::nullopt);
}

TEST(Compartments, NoCompartmentIsNamedAfterAStyleKey)
{
    ParseResult r = parse("kind req = process {\n  compartment fill\n  fill \"#ffeeee\"\n}\nmodel "
                          "{\n  x = req \"X\" fill \"#ff0000\"\n}\n");
    EXPECT_EQ(errors(r),
        (std::vector<std::string> {
            "\"fill\" is a style key, so it cannot name a compartment; give it another name",
            "An element's look goes in a style rule that names it: write style x { fill "
            "\"#ff0000\" }" }));
    EXPECT_TRUE(r.model.kinds[0].compartments.empty());
    EXPECT_TRUE(r.model.elements.find("x")->compartments.empty());
    auto manifest = Json::parse(
        R"({"name":"acme","version":"1.0.0","license":"MIT","kinds":{"box":{"base":"rect",)"
        R"("compartments":["fill",{"name":"a","placement":"corner"},{"name":"b","placement":"corner"}]}}})");
    std::vector<std::string> issues;
    for (const auto& i : library::validate_manifest(*manifest)) {
        if (i.path && i.path->find("compartments") != std::string::npos) {
            issues.push_back(i.message);
        }
    }
    EXPECT_EQ(issues,
        (std::vector<std::string> { "\"fill\" is a style key, so it cannot name a compartment",
            "Only one compartment goes in the corner" }));
}

TEST(Compartments, AKindBodyNamesACompartmentByAWord)
{
    ParseResult r
        = parse("import \"uml\"\nkind k = process {\n  compartment \"risk\"\n}\n"
                "kind entity = uml:class {\n  compartment attribute\n  compartment key\n}\n");
    EXPECT_EQ(errors(r),
        (std::vector<std::string> { "A compartment is named by a word: write compartment risk" }));
    EXPECT_EQ(warnings(r),
        (std::vector<std::string> {
            "Compartment \"attribute\" is already declared by \"uml:class\"; remove it here" }));
}

TEST(Compartments, AStatementAfterABlockLeftOpenIsAStatement)
{
    ParseResult r = parse("model {\n  a = process \"A\"\nimport \"uml\"\n");
    ASSERT_TRUE(r.model.libraries.has_value());
    EXPECT_EQ(r.model.libraries->size(), 1u);
    EXPECT_TRUE(r.model.elements.find("a")->compartments.empty());
}

TEST(Compartments, ADeclaredKindsOrderDrawsThem)
{
    Model model
        = parse("kind en = process {\n  compartment literal\n  compartment slot\n}\n"
                "model {\n  e = en \"E\" slot \"S1\" literal \"L1\"\n}\nview all { include * }\n")
              .model;
    const std::string e = test::item_svg(test::render_with_libraries(model, "all"), "dd-node", "e");
    ASSERT_FALSE(e.empty());
    EXPECT_LT(e.find("L1"), e.find("S1")) << e;
}

TEST(Compartments, TheCornerBoxStaysInsideTheNode)
{
    Model model = parse(std::string(kUml) + "view all { include * }\n").model;
    const std::string order
        = test::item_svg(test::render_with_libraries(model, "all"), "dd-node", "order");
    const Box box = *test::layout_with_libraries(model, "all").nodes.find("order");
    const auto dashed = order.find("stroke-dasharray=\"4 3\"");
    ASSERT_NE(dashed, std::string::npos) << order;
    const auto rect = order.rfind("<rect x=\"", dashed);
    const double x = std::stod(order.substr(rect + 9));
    const double y = std::stod(order.substr(order.find("y=\"", rect) + 3));
    const double width = std::stod(order.substr(order.find("width=\"", rect) + 7));
    EXPECT_GE(y, box.y);
    EXPECT_GE(x, box.x);
    EXPECT_LE(x + width, box.x + box.width + 0.01);
}

TEST(Compartments, AShapeOfItsOwnKeepsTheBoxItIsMeasuredAs)
{
    Model plain
        = parse("import \"uml\"\nmodel {\n  a = uml:class \"A\"\n}\nview all { include * }\n")
              .model;
    Model shaped = parse("import \"uml\"\nstyle a { shape cylinder }\nmodel {\n  a = uml:class "
                         "\"A\"\n}\nview all { include * }\n")
                       .model;
    const Box p = *test::layout_with_libraries(plain, "all").nodes.find("a");
    const Box s = *test::layout_with_libraries(shaped, "all").nodes.find("a");
    EXPECT_EQ(p.width, s.width);
    EXPECT_EQ(p.height, s.height);
}

TEST(Compartments, AShapeOfItsOwnTakesNoKindSizeOrHiddenName)
{
    const std::string name = "A rather long actor name here";
    Model model = parse("import \"uml\"\nstyle a { shape rect }\nmodel {\n  a = uml:actor \"" + name
        + "\"\n}\nview all { include * }\n")
                      .model;
    const Box box = *test::layout_with_libraries(model, "all").nodes.find("a");
    EXPECT_GT(box.width, 48);
    // uml:initial hides a name that only repeats the id; with a shape of its own the name is drawn,
    // so it is measured.
    Model initial = parse("import \"uml\"\nstyle a_long_initial_node_id { shape rect }\nmodel {\n"
                          "  a_long_initial_node_id = uml:initial\n}\nview all { include * }\n")
                        .model;
    EXPECT_GT(
        test::layout_with_libraries(initial, "all").nodes.find("a_long_initial_node_id")->width,
        120);
}

TEST(Compartments, AWordThatStartsAStatementNamesNoCompartment)
{
    for (const char* word : { "use", "model", "view", "theme", "kind", "compartment" }) {
        EXPECT_FALSE(is_compartment_name(word)) << word;
        ParseResult r = parse(std::string("kind k = process {\n  compartment ") + word + "\n}\n");
        EXPECT_FALSE(errors(r).empty()) << word;
    }
    // An end's words read as an end on a line of their own, and `side` is a style key.
    for (const char* word : { "source", "target", "navigable", "not", "composite", "shared",
             "owned", "qualifier", "side" }) {
        EXPECT_FALSE(is_compartment_name(word)) << word;
        ParseResult r = parse(std::string("kind k = process {\n  compartment ") + word + "\n}\n");
        EXPECT_FALSE(errors(r).empty()) << word;
    }
    EXPECT_FALSE(is_compartment_name("fill"));
    EXPECT_EQ(errors(parse("kind k = process {\n  compartment \"notes\"\n}\n")),
        (std::vector<std::string> { "A compartment is named by a word: write compartment notes" }));
    EXPECT_EQ(errors(parse("kind k = process {\n  compartment \"fill\"\n}\n")),
        (std::vector<std::string> { "A compartment is named by a word: write compartment risk" }));
    // What the printer writes reads back the same.
    const std::string source = "kind screen = process {\n  compartment pane\n}\nmodel {\n  s = "
                               "screen \"S\" pane \"inline\"\n}\n";
    const std::string printed = print(parse(source).model);
    ParseResult again = parse(printed);
    EXPECT_TRUE(errors(again).empty()) << printed;
    EXPECT_EQ(print(again.model), printed);
}

TEST(Compartments, AKindReadFromJsonHasNamesTheTextCanWrite)
{
    auto read = [](const std::string& list) {
        return kind_from_json(*Json::parse(R"({"name":"k","compartments":)" + list + "}"));
    };
    auto ok = read(R"(["risk","risk","verify"])");
    ASSERT_TRUE(ok.ok());
    EXPECT_EQ(names_of(*ok), (std::vector<std::string> { "risk", "verify" }));
    EXPECT_FALSE(read(R"(["fill"])").ok());
    EXPECT_FALSE(read(R"(["a b"])").ok());
}

namespace {

    const char* const kOptions = R"dd(import "uml"

kind requirement = process {
  compartment risk "risks"
  compartment verify "verified by"
}

kind record = process {
  compartment field { keepEmpty true }
}

kind template = process {
  compartment input { placement corner }
  compartment step
}

kind entity = uml:class {
  compartment attribute "columns"
  compartment note "notes" { keepEmpty true }
}

kind bare = entity {
  compartment attribute "" { keepEmpty false }
}

model {
  login = requirement "Log in"
    risk "stolen password"
    verify "login test"
  order = record "Order"
  deploy = template "Deploy"
    input "service: Name"
    step "build"
  table = entity "Table"
  plain = bare "Plain"
    attribute "id"
}

view all {
  include *
}
)dd";

    std::vector<std::string> kind_messages(const std::string& body, const std::string& base = "")
    {
        ParseResult r = parse("import \"uml\"\nkind k" + (base.empty() ? "" : " = " + base) + " {\n"
            + body + "\n}\n");
        std::vector<std::string> out = errors(r);
        for (auto& w : warnings(r)) {
            out.push_back(std::move(w));
        }
        return out;
    }

    using Messages = std::vector<std::string>;

} // namespace

TEST(CompartmentOptions, LowerPrintAndTravelThroughJson)
{
    ParseResult r = parse(kOptions);
    EXPECT_TRUE(errors(r).empty()) << errors(r)[0];
    EXPECT_TRUE(warnings(r).empty()) << warnings(r)[0];
    EXPECT_EQ(print(r.model), kOptions);
    const auto& entity = r.model.kinds[3].compartments;
    ASSERT_EQ(entity.size(), 2u);
    EXPECT_EQ(entity[0], (CompartmentDef { "attribute", "columns", std::nullopt, false }));
    EXPECT_EQ(entity[1], (CompartmentDef { "note", "notes", true, false }));
    EXPECT_TRUE(r.model.kinds[2].compartments[0].corner);
    // Each kind the same after a trip through JSON; one that is only named is its name there.
    for (const KindDef& kind : r.model.kinds) {
        auto back = kind_from_json(to_json(kind));
        ASSERT_TRUE(back.ok()) << kind.name;
        EXPECT_EQ(*back, kind);
    }
    EXPECT_EQ(to_json(r.model.kinds[2]).get("compartments")->as_array()[1].as_string(), "step");
    auto bad = kind_from_json(
        *Json::parse(R"({"name":"k","compartments":[{"name":"a","placement":"top"}]})"));
    EXPECT_FALSE(bad.ok());
    // The options may share a line or take one each.
    EXPECT_EQ(parse("kind k {\n  compartment a \"A\" {\n    keepEmpty true\n    placement "
                    "corner\n  }\n  fill \"#ffffff\"\n}\n")
                  .model.kinds[0]
                  .compartments,
        (std::vector<CompartmentDef> { { "a", "A", true, true } }));
}

TEST(CompartmentOptions, AKindChangesOnlyWhatItSaysOfAnInheritedOne)
{
    Model model = parse(kOptions).model;
    EXPECT_EQ(declared_compartment_defs(model.kinds, "bare"),
        (std::vector<CompartmentDef> {
            { "attribute", "", false, false }, { "note", "notes", true, false } }));
    const auto art = test::builtin_art(model).kinds("uml:class");
    ASSERT_TRUE(art);
    const auto defs = declared_compartment_defs(model.kinds, "entity");
    const auto drawn = drawn_compartments(art->compartments, defs);
    ASSERT_EQ(drawn.size(), 4u); // parameter, attribute, method, note
    EXPECT_TRUE(drawn[0].corner);
    EXPECT_EQ(drawn[1].name, "attribute");
    EXPECT_EQ(drawn[1].title, "columns");
    EXPECT_TRUE(drawn[1].keep_empty); // as uml:class has it
    EXPECT_EQ(drawn[3].title, "notes");
}

TEST(CompartmentOptions, DrawTheTitleTheEmptyCompartmentAndTheCorner)
{
    Model model = parse(kOptions).model;
    const auto scene = test::render_with_libraries(model, "all");
    const auto geometry = test::layout_with_libraries(model, "all");
    auto svg = [&](const char* id) { return test::item_svg(scene, "dd-node", id); };
    const std::string login = svg("login");
    EXPECT_LT(login.find(">risks<"), login.find(">stolen password<")) << login;
    EXPECT_LT(login.find(">stolen password<"), login.find(">verified by<")) << login;
    EXPECT_NE(svg("order").find("<path d=\"M"), std::string::npos) << svg("order"); // a line
    const std::string deploy = svg("deploy");
    EXPECT_NE(deploy.find("stroke-dasharray=\"4 3\""), std::string::npos) << deploy;
    // The dashed box follows the round corner of a box drawn with one.
    EXPECT_NE(deploy.find(" Q"), std::string::npos) << deploy;
    const std::string table = svg("table");
    EXPECT_LT(table.find(">columns<"), table.find(">notes<")) << table;
    EXPECT_EQ(svg("plain").find(">columns<"), std::string::npos);
    // The box is measured with the headings it draws.
    EXPECT_GT(geometry.nodes.find("table")->height, geometry.nodes.find("plain")->height);
}

TEST(CompartmentOptions, AMistakeSaysWhatToWrite)
{
    EXPECT_EQ(kind_messages("compartment risk title \"risks\""),
        (Messages {
            "A compartment's title goes after its name: write compartment risk \"risks\"" }));
    EXPECT_EQ(kind_messages("compartment risk { title \"risks\" }"),
        (Messages {
            "A compartment's title goes after its name: write compartment risk \"risks\"" }));
    EXPECT_EQ(kind_messages("compartment risk \"a\" { title \"b\" }"),
        (Messages {
            "A compartment's title goes after its name, where \"a\" is: delete this one" }));
    EXPECT_EQ(kind_messages("compartment risk keepEmpty true"),
        (Messages { "A compartment's options go in a block: write compartment risk { keepEmpty "
                    "true }" }));
    EXPECT_EQ(kind_messages("compartment risk { keepEmty true }"),
        (Messages { "A compartment has no option \"keepEmty\"; did you mean keepEmpty?" }));
    EXPECT_EQ(kind_messages("compartment risk { fill \"#ffffff\" }"),
        (Messages { "A compartment has no option \"fill\"; it takes keepEmpty and placement" }));
    EXPECT_EQ(kind_messages("compartment risk { keepEmpty 1 }"),
        (Messages { "\"keepEmpty\" is on or off: write true or false, not 1" }));
    EXPECT_EQ(kind_messages("compartment risk { placement top }"),
        (Messages { "A compartment's only placement is corner, not \"top\"" }));
    // Outside a compartment's block, the message names the compartment it follows, and no other.
    EXPECT_EQ(kind_messages("compartment risk \"R\" title \"S\" keepEmpty true"),
        (Messages { "A compartment's title goes after its name, where \"R\" is: delete this one",
            "A compartment's options go in a block: write compartment risk \"R\" { keepEmpty true "
            "}" }));
    EXPECT_EQ(kind_messages("compartment risk fill \"#ffffff\" title \"S\" placement corner"),
        (Messages { "\"title\" is no key of a kind; a compartment's title goes after its name, as "
                    "in compartment risk \"risks\"",
            "\"placement\" is no key of a kind; it goes in a compartment's block, as in "
            "compartment risk { placement corner }" }));
    // A value the option does not take is not turned into one it does.
    EXPECT_EQ(kind_messages("compartment risk keepEmpty \"false\""),
        (Messages { "\"keepEmpty\" goes in a compartment's block and is true or false, as in "
                    "compartment risk { keepEmpty true }" }));
    EXPECT_EQ(kind_messages("compartment risk placement top"),
        (Messages { "\"placement\" goes in a compartment's block and is only ever corner, as in "
                    "compartment risk { placement corner }" }));
    EXPECT_EQ(kind_messages("compartment risk { title \"R\" keepEmpty true }"),
        (Messages { "A compartment's title goes after its name: write compartment risk \"R\" { "
                    "keepEmpty true }" }));
    EXPECT_EQ(kind_messages("compartment risk { title \"R\" title \"S\" }"),
        (Messages { "A compartment's title goes after its name: write compartment risk \"R\"",
            "A compartment's title goes after its name, where \"R\" is: delete this one" }));
    // Each message has all that was written for the compartment so far.
    EXPECT_EQ(kind_messages("compartment risk { keepEmpty true } title \"T\" placement corner"),
        (Messages { "A compartment's title goes after its name: write compartment risk \"T\" { "
                    "keepEmpty true }",
            "A compartment's options go in a block: write compartment risk \"T\" { keepEmpty true "
            "placement corner }" }));
    EXPECT_EQ(kind_messages("compartment risk { keepEmpty true keepEmpty false }"),
        (Messages { "`keepEmpty` is already set in this block; the last one wins" }));
}

TEST(CompartmentOptions, TheCornerHoldsOneAndShowsItsLinesAlone)
{
    EXPECT_EQ(
        kind_messages("compartment a { placement corner }\ncompartment b { placement corner }"),
        (Messages { "Only one compartment goes in the corner, and \"a\" is there: delete the "
                    "placement of \"b\"" }));
    EXPECT_EQ(kind_messages("compartment b { placement corner }", "uml:class"),
        (Messages { "Only one compartment goes in the corner, and \"parameter\" is there: delete "
                    "the placement of \"b\"" }));
    const std::string alone = " is drawn in the corner, which shows its lines alone, without ";
    EXPECT_EQ(kind_messages("compartment parameter \"T\"", "uml:class"),
        (Messages { "Compartment \"parameter\"" + alone + "a title: remove it here" }));
    EXPECT_EQ(kind_messages("compartment a \"A\" { keepEmpty true placement corner }"),
        (Messages { "Compartment \"a\"" + alone
            + "a title or keepEmpty: write compartment a { placement corner }" }));
    // Written on one already in the corner, that says nothing the drawing can show.
    EXPECT_EQ(kind_messages(
                  "compartment parameter \"T\" { keepEmpty true placement corner }", "uml:class"),
        (Messages {
            "Compartment \"parameter\"" + alone + "a title or keepEmpty: remove it here" }));
    EXPECT_EQ(kind_messages("compartment parameter \"T\" { keepEmpty false }", "uml:class"),
        (Messages { "Compartment \"parameter\"" + alone + "a title: remove it here" }));
    EXPECT_EQ(kind_messages("compartment a \"A\" { placement corner }", "relationship"),
        (Messages { "A relationship kind has no compartments: a line draws none" }));
    // One moved there says so of what it had, and not once it takes that away.
    EXPECT_EQ(kind_messages("compartment attribute { placement corner }", "uml:signal"),
        (Messages { "Compartment \"attribute\"" + alone
            + "keepEmpty: write compartment attribute { keepEmpty false placement corner }" }));
    EXPECT_EQ(
        kind_messages("compartment attribute { keepEmpty false placement corner }", "uml:signal"),
        Messages { });
    // The second is drawn under the name, so its lines are not lost.
    const std::vector<CompartmentDef> two { { "a", std::nullopt, std::nullopt, true },
        { "b", std::nullopt, std::nullopt, true } };
    const auto drawn = drawn_compartments({ }, two);
    EXPECT_TRUE(drawn[0].corner);
    EXPECT_FALSE(drawn[1].corner);
}

TEST(CompartmentOptions, ACompartmentWrittenTwiceIsItsLastLine)
{
    ParseResult r = parse("kind k {\n  compartment a \"1\"\n  compartment b\n  compartment a { "
                          "keepEmpty true }\n}\n");
    EXPECT_EQ(warnings(r),
        (Messages { "Compartment \"a\" is already declared here; the last one wins" }));
    EXPECT_EQ(r.model.kinds[0].compartments,
        (std::vector<CompartmentDef> { { "a", std::nullopt, true, false }, { "b" } }));
}

TEST(CompartmentOptions, AWarningIsAtTheCompartmentAndACycleAddsNone)
{
    const std::string source = "import \"uml\"\nkind k = uml:class {\n  compartment method\n}\n";
    ParseResult r = parse(source);
    ASSERT_EQ(r.diagnostics.size(), 1u);
    EXPECT_EQ(r.diagnostics[0].span.from, source.find("compartment"));
    EXPECT_TRUE(warnings(parse("kind k = k {\n  compartment a\n}\n")).empty());
}

TEST(CompartmentOptions, ALegendsSampleDrawsTheEmptyCompartment)
{
    Model model
        = parse("kind record = process {\n  compartment field { keepEmpty true }\n}\nmodel {\n"
                "  a = record \"A\"\n}\nview all {\n  include *\n  legend\n}\n")
              .model;
    const std::string svg = test::render_with_libraries(model, "all");
    const auto legend = svg.find("dd-legend");
    ASSERT_NE(legend, std::string::npos);
    // The line under the name, in the sample as in the element.
    EXPECT_NE(svg.find("stroke-width=\"1\"/>", legend), std::string::npos) << svg.substr(legend);
}

// The renderer looks only at the compartments that concern an element; what it draws is the same.
TEST(CompartmentOptions, AnElementsCompartmentsAreThoseOfItsKindsThatItDraws)
{
    const std::vector<KindCompartment> library { { "attribute", std::nullopt, true, false },
        { "method", std::nullopt, true, false }, { "parameter", std::nullopt, false, true } };
    Element e;
    e.take_compartments(std::make_shared<const CompartmentSet>(std::vector<CompartmentDef> {
        { "zeta", "Z", std::nullopt, false }, { "method", std::nullopt, false, false },
        { "unused", "U", std::nullopt, false }, { "empty", std::nullopt, true, false },
        { "alpha", std::nullopt, std::nullopt, true } }));
    e.add_compartment_line("zeta", "z");
    std::vector<std::string> names;
    for (const auto& c : drawn_compartments(library, e)) {
        names.push_back(std::string(c.name) + (c.title.empty() ? "" : " " + std::string(c.title))
            + (c.keep_empty ? " kept" : "") + (c.corner ? " corner" : ""));
    }
    EXPECT_EQ(names,
        (Messages {
            "attribute kept", "method", "parameter corner", "zeta Z", "empty kept", "alpha" }));
    Element plain; // names alone order its compartments, and there is nothing to share
    plain.add_compartment_line("own", "1");
    plain.add_compartment_line("b", "2");
    plain.add_compartment_line("a", "3");
    plain.take_compartments(
        std::make_shared<const CompartmentSet>(std::vector<CompartmentDef> { { "a" }, { "b" } }));
    EXPECT_FALSE(plain.kind_compartments.set);
    ASSERT_EQ(plain.compartments.size(), 3u);
    EXPECT_EQ(plain.compartments[0].name, "a");
    EXPECT_EQ(plain.compartments[1].name, "b");
    EXPECT_EQ(plain.compartments[2].name, "own");
}

TEST(CompartmentOptions, JsonsRepeatedCompartmentIsItsLastOne)
{
    const auto json = Json::parse(
        R"({"name":"k","compartments":[{"name":"a","title":"1"},"b",{"name":"a","keepEmpty":true}]})");
    ASSERT_TRUE(json.ok());
    EXPECT_EQ(test::ok(kind_from_json(json.value())).compartments,
        (std::vector<CompartmentDef> { { "a", std::nullopt, true, false }, { "b" } }));
}

} // namespace compartments_test
