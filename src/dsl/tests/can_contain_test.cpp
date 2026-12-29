// Which elements can contain others: the built-in kinds, a library's `canContain`, what a kind
// takes from the one it is built on, and what the text and the importers do about one that can't.

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/import.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "helpers.hpp"

namespace can_contain_test {

using namespace dd;
using dsl::parse;

namespace {

    std::vector<std::string> messages(const dsl::ParseResult& r)
    {
        std::vector<std::string> out;
        for (const auto& d : r.diagnostics) {
            out.push_back((d.severity == dsl::Severity::Error ? "E " : "W ") + d.message);
        }
        return out;
    }

    bool holds(const std::string& kind, const std::string& library = { })
    {
        std::vector<LibraryUse> uses;
        if (!library.empty()) {
            uses.push_back({ library, "*", library });
        }
        return can_contain({ }, kind, library::builtin_kind_bases(uses));
    }

    io::ImportResult imported(const std::string& text, io::Format format)
    {
        auto r = io::import_diagram(text, format, { });
        EXPECT_TRUE(r) << (r ? "" : r.error().message);
        return r ? std::move(*r) : io::ImportResult { };
    }

    /// The model as printed text reads back, which has no error.
    void expect_reads_back(const Model& model)
    {
        const std::string text = dsl::print(model);
        for (const auto& d : parse(text).diagnostics) {
            EXPECT_NE(d.severity, dsl::Severity::Error) << d.message << "\n" << text;
        }
    }

} // namespace

TEST(CanContain, TheKindSaysIt)
{
    for (const char* kind : { "person", "decision", "start", "end", "port" }) {
        EXPECT_FALSE(holds(kind)) << kind;
    }
    for (const char* kind : { "system", "container", "component", "database", "queue", "process",
             "group", "anything", "nolib:actor" }) {
        EXPECT_TRUE(holds(kind)) << kind;
    }
    for (const char* kind : { "uml:actor", "uml:usecase", "uml:interface", "uml:action",
             "uml:initial", "uml:inputpin", "uml:entrypoint", "uml:comment" }) {
        EXPECT_FALSE(holds(kind, "uml")) << kind;
    }
    for (const char* kind : { "uml:state", "uml:class", "uml:activity", "uml:component" }) {
        EXPECT_TRUE(holds(kind, "uml")) << kind;
    }
    // Through the library's own base kinds, the nearest that says it.
    EXPECT_FALSE(holds("bpmn:usertask", "bpmn"));
    EXPECT_FALSE(holds("bpmn:boundary", "bpmn"));
    EXPECT_FALSE(holds("bpmn:callconversation", "bpmn"));
    EXPECT_TRUE(holds("bpmn:subconversation", "bpmn"));
    EXPECT_TRUE(holds("bpmn:transaction", "bpmn"));
    EXPECT_FALSE(holds("flowchart:document", "flowchart"));
    EXPECT_TRUE(holds("flowchart:predefined", "flowchart"));
    EXPECT_TRUE(holds("flowchart:loop", "flowchart"));
    EXPECT_FALSE(holds("cmmn:humantask", "cmmn"));
    EXPECT_TRUE(holds("cmmn:stage", "cmmn"));
    EXPECT_FALSE(holds("dmn:decision", "dmn"));
    EXPECT_TRUE(holds("dmn:decisionservice", "dmn"));
    EXPECT_TRUE(holds("c4:browserapp", "c4"));
    EXPECT_TRUE(holds("aws:vpc", "aws")); // it holds subnets
}

TEST(CanContain, AnElementInsideOneThatCannotIsAnErrorAndLeftOut)
{
    auto r = parse(R"(import "uml"
kind buyer = person { }
model {
  alice = person "Alice" {
    phone = component "Phone" {
      app = component
    }
    pocket = port
    alice -> bob
  }
  bob = buyer {
    group "Bag" {
      key = process
    }
  }
  ship = uml:action {
    order = uml:inputpin
    step = uml:action
  }
}
)");
    EXPECT_EQ(messages(r),
        (std::vector<std::string> { "E \"alice\" (person) can't contain other elements: declare "
                                    "`phone` beside it, not inside it",
            "E \"bob\" (buyer) can't contain other elements: declare `key` beside it, not inside "
            "it",
            "E \"ship\" (uml:action) can't contain other elements: declare `step` beside it, not "
            "inside it" }));
    std::vector<std::string> ids;
    for (const auto& e : r.model.elements) {
        ids.push_back(e.id);
    }
    EXPECT_EQ(
        ids, (std::vector<std::string> { "alice", "alice.pocket", "bob", "ship", "ship.order" }));
    EXPECT_EQ(r.model.relationships.size(), 1u);
}

TEST(CanContain, InFollowsTheSameRuleForElementsNotForLines)
{
    auto r = parse("model {\n  who = person\n  a = process in who\n  b = process\n"
                   "  a -> b in who\n}\n");
    EXPECT_EQ(messages(r),
        (std::vector<std::string> { "E \"who\" (person) can't contain other elements, so "
                                    "\"a\" can't be in it: remove it from `in`" }));
    EXPECT_TRUE(r.model.elements.find("a")->member_of.empty());
}

TEST(CanContain, AReferenceToAnElementLeftOutNamesItsLine)
{
    auto r = parse("model {\n  alice = person {\n    phone = component {\n      app = component\n"
                   "    }\n  }\n  bob = person\n  bob -> alice.phone\n  bob -> alice.phone.app\n"
                   "  bob -> tablet\n}\n");
    const auto said = messages(r);
    ASSERT_EQ(said.size(), 4u);
    EXPECT_EQ(said[1], "E \"alice.phone\" is left out, as line 3 has an error");
    EXPECT_EQ(said[2], "E \"alice.phone.app\" is left out, as line 3 has an error");
    EXPECT_EQ(said[3].find("left out"), std::string::npos) << said[3];
}

TEST(CanContain, EveryElementLeftOutIsKnownByItsOwnLine)
{
    auto r = parse("model {\n  bob = person {\n    x = process\n  }\n  carl = person {\n"
                   "    x = process\n  }\n  carl -> carl.x\n  carl -> .bob.x\n}\n");
    const auto said = messages(r);
    ASSERT_EQ(said.size(), 4u);
    EXPECT_EQ(said[2], "E \"carl.x\" is left out, as line 6 has an error");
    EXPECT_EQ(said[3], "E \"bob.x\" is left out, as line 3 has an error");
}

TEST(CanContain, AReferenceIsReadFromItsScope)
{
    auto r = parse("model {\n  bob = person {\n    x = process\n  }\n  carl = person {\n"
                   "    x = process\n    y = process\n    x -> y\n  }\n  bob -> y\n}\n");
    const auto said = messages(r);
    ASSERT_EQ(said.size(), 5u);
    EXPECT_EQ(said[3], "E \"x\" is left out, as line 6 has an error");
    EXPECT_FALSE(test::contains(said[4], "left out")) << said[4]; // `y` alone is not carl's
}

TEST(CanContain, AReferenceIntoAnElementLeftOutIsReadFromItsScopeToo)
{
    auto r = parse("model {\n  bob = person\n  carl = person {\n    y = process {\n"
                   "      z = process\n    }\n    bob -> y.z\n  }\n}\n"
                   "view v {\n  include *\n  route bob -> carl.y.z { }\n}\n");
    const auto said = messages(r);
    ASSERT_GE(said.size(), 2u);
    EXPECT_EQ(said[1], "E \"y.z\" is left out, as line 4 has an error");
}

TEST(CanContain, AStyleBlockOfAnElementLeftOutSaysSoByItsWholeId)
{
    auto r = parse("model {\n  bob = person {\n    phone = process\n  }\n}\n"
                   "style bob.phone { fill red }\nstyle phone { fill red }\n"
                   "theme t {\n  style phone { fill red }\n}\n");
    std::size_t left_out = 0;
    std::size_t no_kind = 0;
    for (const auto& m : messages(r)) {
        left_out += test::contains(m, "\"bob.phone\" is left out, as line 3") ? 1 : 0;
        no_kind += test::contains(m, "No element has the kind \"phone\"") ? 1 : 0;
    }
    EXPECT_EQ(left_out, 1u);
    EXPECT_EQ(no_kind, 2u);
}

TEST(CanContain, ADocumentsBlockCannotSayIt)
{
    // A near miss of it too, but not a key of its own.
    const auto near = messages(parse("kind k = person { cancontain true }\nmodel {\n  r = k\n}\n"));
    ASSERT_EQ(near.size(), 1u);
    EXPECT_TRUE(near[0].starts_with("W canContain is a key of a library's kinds")) << near[0];
    EXPECT_TRUE(messages(parse("kind k = person { container 1 }\nmodel {\n  r = k\n}\n")).empty());
    for (const std::string block : { "kind robot = person { canContain true }",
             "kind robot = person { }\nstyle robot { canContain true }" }) {
        auto r = parse(block + "\nmodel {\n  r = robot\n}\n");
        EXPECT_EQ(messages(r),
            (std::vector<std::string> {
                "W canContain is a key of a library's kinds, not of a block: "
                "a kind declared here takes it from the kind it is built "
                "on" }))
            << block;
    }
}

TEST(CanContain, ALibraryOnDiskSaysItToo)
{
    auto manifest = Json::parse(R"({"name":"acme","version":"1.0.0","license":"MIT","kinds":{
        "robot":{"base":"rect","canContain":false},
        "arm":{"kind":"robot"},"pin":{"kind":"port"},
        "hub":{"kind":"pin","canContain":true},"fleet":{"kind":"robot","canContain":true}}})");
    ASSERT_TRUE(manifest);
    const library::LibrarySet set(
        { { { "acme", "^1", "acme" }, std::make_shared<const Json>(std::move(*manifest)) } });
    EXPECT_FALSE(can_contain({ }, "acme:hub", set.kind_bases())); // still a port
    EXPECT_TRUE(can_contain({ }, "acme:fleet", set.kind_bases()));
    dsl::ParseOptions options;
    options.libraries = set.lookup();
    options.kind_bases = set.kind_bases();
    auto r = parse("import \"acme\"\nmodel {\n  r = acme:arm {\n    x = process\n"
                   "    p = acme:pin\n  }\n"
                   "  f = acme:fleet {\n    y = process\n  }\n}\n",
        options);
    EXPECT_FALSE(r.model.elements.contains("r.x"));
    EXPECT_TRUE(r.model.elements.contains("r.p")); // a port, by the library on disk
    EXPECT_TRUE(r.model.elements.contains("f.y"));
}

TEST(CanContain, AManifestSaysItWithTrueOrFalse)
{
    auto m = Json::parse(R"({"name":"k","version":"1.0.0","license":"MIT",
        "kinds":{"a":{"base":"rect","canContain":"no"},"b":{"base":"rect","canContain":true},
            "pin":{"kind":"port"},"hub":{"kind":"pin","canContain":true}},
        "notations":{"n":{"kinds":{"b":{"canContain":false}}}}})");
    ASSERT_TRUE(m);
    std::vector<std::string> found;
    for (const auto& issue : library::validate_manifest(*m)) {
        if (issue.message.find("canContain") != std::string::npos) {
            found.push_back(issue.message);
        }
    }
    EXPECT_EQ(found,
        (std::vector<std::string> { "canContain must be true or false",
            "A port holds nothing: canContain has no effect on a kind of port",
            "`canContain` belongs to the kind, not a notation" }));
}

TEST(CanContain, DrawioShapesInsideOneAreImportedBesideItWhereTheyWereDrawn)
{
    auto r = imported(
        R"(<mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>
<mxCell id="box" value="Box" style="swimlane;" vertex="1" parent="1"><mxGeometry x="100" y="100" width="400" height="300" as="geometry"/></mxCell>
<mxCell id="ok" value="Ok" style="rhombus;" vertex="1" parent="box"><mxGeometry x="50" y="60" width="200" height="160" as="geometry"/></mxCell>
<mxCell id="inner" value="Inner" style="rounded=0;" vertex="1" parent="ok"><mxGeometry x="60" y="70" width="80" height="40" as="geometry"/></mxCell>
<mxCell id="badge" value="Badge" style="ellipse;" vertex="1" parent="ok"><mxGeometry x="1" y="0" width="20" height="20" relative="1" as="geometry"><mxPoint x="-10" y="-10" as="offset"/></mxGeometry></mxCell>
</root></mxGraphModel>)",
        io::Format::Drawio);
    ASSERT_TRUE(r.model.elements.contains("Box.Ok"));
    ASSERT_TRUE(r.model.elements.contains("Box.Inner"));
    ASSERT_TRUE(r.model.elements.contains("Box.Badge"));
    const std::string text = dsl::print(r.model);
    // The page starts at the box, drawn at 100, 100: Inner is at 50 + 60, 60 + 70 in it.
    EXPECT_TRUE(test::contains(text, "pin Box.Inner at 110, 130 size 80, 40")) << text;
    EXPECT_TRUE(test::contains(text, "pin Box.Badge at 240, 50 size 20, 20")) << text;
    EXPECT_FALSE(test::contains(text, "anchor")) << text;
    ASSERT_FALSE(r.report.notes.empty());
    EXPECT_EQ(r.report.notes.back(),
        "2 element(s) drawn inside one that can't contain others are beside it: Box.Inner, "
        "Box.Badge");
    expect_reads_back(r.model);
}

} // namespace can_contain_test
