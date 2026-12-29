// Relationship kinds: `->>`, `-[kind]->`, `kind x = relationship { … }`, the uml and bpmn
// libraries' kinds, and how they are parsed, printed, patched, styled, drawn, imported and
// exported.

#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/dsl/format.hpp"
#include "diadraw/dsl/highlight.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/bpmn.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/io/import.hpp"
#include "diadraw/io/plantuml.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/lsp/features.hpp"
#include "diadraw/model/json.hpp"
#include "helpers.hpp"

namespace relationship_kind_test {

using namespace dd;
using dd::test::contains;
using dd::test::item_svg;
using dd::test::render;
using dd::test::summary;

namespace {

    std::vector<std::string> messages(const dsl::ParseResult& r)
    {
        std::vector<std::string> out;
        for (const auto& d : r.diagnostics) {
            out.push_back(d.message);
        }
        return out;
    }

    const Relationship& rel(const dsl::ParseResult& r, std::string_view id)
    {
        const Relationship* found = r.model.relationships.find(std::string(id));
        if (!found) {
            dd::test::stop("no relationship " + std::string(id));
        }
        return *found;
    }

    library::LibrarySet builtin(const std::vector<LibraryUse>& uses)
    {
        return library::resolve_uses(uses, { library::builtin_source() }).set;
    }

} // namespace

TEST(RelationshipKinds, ArrowsCarryTheKind)
{
    auto r = dsl::parse(R"(import "uml" as uml
model {
  a = uml:class
  b = uml:class
  a -> b
  a ->> b
  a -[uml:inherits]-> b
  a <-[uml:composes]-> b
  a <-> b
  a -[ async ]-> b
}
)");
    EXPECT_TRUE(summary(r).empty()) << ::testing::PrintToString(summary(r));
    EXPECT_EQ(rel(r, "a->b").kind, std::nullopt);
    EXPECT_EQ(rel(r, "a->b#2").kind, std::optional<std::string>("async"));
    EXPECT_EQ(rel(r, "a->b#3").kind, std::optional<std::string>("uml:inherits"));
    EXPECT_FALSE(rel(r, "a->b#3").bidirectional);
    EXPECT_EQ(rel(r, "a->b#4").kind, std::optional<std::string>("uml:composes"));
    EXPECT_TRUE(rel(r, "a->b#4").bidirectional);
    EXPECT_EQ(rel(r, "a->b#5").kind, std::nullopt);
    EXPECT_TRUE(rel(r, "a->b#5").bidirectional);
    EXPECT_EQ(rel(r, "a->b#6").kind, std::optional<std::string>("async"));
    // The kind's span is the arrow's.
    const auto& src = r.source_map.relationships.at("a->b#3");
    EXPECT_EQ(src.arrow.to - src.arrow.from, std::string("-[uml:inherits]->").size());
}

TEST(RelationshipKinds, DashedArrowInTheModelIsAnErrorThatSaysWhatToWrite)
{
    auto r = dsl::parse("model {\n  a = process\n  b = process\n  pay = a --> b\n}\nview v {\n  "
                        "include *\n  route pay via 1, 2\n}\n");
    EXPECT_EQ(summary(r),
        (std::vector<std::string> { "4:11 error --> is a sequence's reply; write ->> for an "
                                    "asynchronous flow or -> for a plain arrow" }));
    // The line stays, as the asynchronous flow it most likely means, so the route still finds it.
    EXPECT_EQ(rel(r, "pay").kind, std::optional<std::string>("async"));
}

TEST(RelationshipKinds, ARouteFindsItsLineByItsEndsNotItsKind)
{
    auto r = dsl::parse(
        "model {\n  a = process\n  b = process\n  a -> b\n}\nview v {\n  route a -[x]-> b via 1, "
        "2\n}\n"
        "view w {\n  route a <-> b via 1, 2\n}\nview x {\n  route a ->> b via 1, 2\n}\n"
        "view y {\n  route a --> b via 1, 2\n}\n");
    EXPECT_EQ(messages(r),
        (std::vector<std::string> {
            "A route finds its line by its name or its ends, not its kind: write route a -> b",
            "A route finds its line by its name or its ends, not its kind: write route a -> b",
            "A route finds its line by its name or its ends: write route a -> b" }));
}

TEST(RelationshipKinds, MalformedArrowsAreErrorsAndHighlightSafely)
{
    for (std::string arrow : { "-[]->", "-[uml.]->", "-[x b", "-[x]- b", "<-[" }) {
        std::string text = "import \"uml\" as uml\nmodel {\n  a = uml:class\n  b = uml:class\n  a "
            + arrow + " b\n}\n";
        auto r = dsl::parse(text);
        EXPECT_TRUE(std::any_of(r.diagnostics.begin(), r.diagnostics.end(),
            [](const dsl::Diagnostic& d) { return d.severity == dsl::Severity::Error; }))
            << arrow;
        for (const auto& t : dsl::highlight(text)) {
            EXPECT_LE(t.from, t.to) << arrow;
        }
        std::string tail = "model {\n  a " + arrow;
        (void)dsl::parse(tail);
        for (const auto& t : dsl::highlight(tail)) {
            EXPECT_LE(t.to, tail.size()) << arrow;
        }
    }
}

TEST(RelationshipKinds, DiagnosticsNameTheRightSort)
{
    auto r = dsl::parse(R"(kind weak = relationship {}
kind thin = weak { shape ellipse }
model {
  a = process
  c = async
  a -[process]-> c
}
)");
    EXPECT_EQ(messages(r),
        (std::vector<std::string> {
            "A relationship kind has no shape",
            "\"async\" is a relationship kind: write it in an arrow, as a -[async]-> b",
            "\"process\" is an element kind, not a relationship kind",
        }));
}

TEST(RelationshipKinds, JsonRefusesAKindThatIsNotAName)
{
    auto base = R"({"id":"a->b","source":{"element":"a"},"target":{"element":"b"},"kind":)";
    auto empty = relationship_from_json(*Json::parse(std::string(base) + R"(""})"));
    ASSERT_TRUE(empty);
    EXPECT_FALSE(empty->kind);
    EXPECT_FALSE(relationship_from_json(*Json::parse(std::string(base) + R"("a b"})")));
}

TEST(RelationshipKinds, UnknownAndMisplacedKindsWarn)
{
    auto r = dsl::parse(R"(kind weak = relationship { dashed true }
kind box2 = process {}
model {
  a = process
  b = process
  c = weak
  a -[asyn]-> b
  a -[box2]-> b
  a -[nolib:x]-> b
  a -[weak]-> b
}
)");
    auto m = messages(r);
    EXPECT_EQ(m,
        (std::vector<std::string> {
            "\"weak\" is a relationship kind: write it in an arrow, as a -[weak]-> b",
            "Unknown relationship kind \"asyn\"; did you mean async?",
            "\"box2\" is an element kind, not a relationship kind",
            "No library is imported as \"nolib\"; write import \"…\" as nolib",
        }));
    EXPECT_EQ(rel(r, "a->b#4").kind, std::optional<std::string>("weak"));
}

TEST(RelationshipKinds, KindDeclarationsBuildOnRelationshipAndAsync)
{
    auto r = dsl::parse(R"(kind weak = relationship { dashed true shape ellipse }
kind ping = async { stroke "#7c3aed" }
kind relationship = relationship {}
model {
  a = process
  b = process
  a -[ping]-> b
}
)");
    EXPECT_EQ(messages(r),
        (std::vector<std::string> { "A relationship kind has no shape",
            "\"relationship\" is a built-in kind; give yours another name" }));
    EXPECT_TRUE(is_relationship_kind(r.model.kinds, "weak"));
    EXPECT_TRUE(is_relationship_kind(r.model.kinds, "ping"));
    EXPECT_TRUE(is_relationship_kind(r.model.kinds, "async"));
    EXPECT_FALSE(is_relationship_kind(r.model.kinds, "process"));
    Style ping = relationship_kind_style(r.model.kinds, std::string("ping"));
    ASSERT_TRUE(ping.find("dashed") && ping.find("stroke"));
    EXPECT_EQ(*ping.find("dashed"), "1");
    EXPECT_EQ(*ping.find("stroke"), "#7c3aed");
    EXPECT_EQ(relationship_kind_root(r.model.kinds, "ping"), "async");
}

TEST(RelationshipKinds, KindStyleWalksDeclaredKindsDownToALibrary)
{
    std::vector<KindDef> kinds { { "mine", "uml:inherits", std::nullopt,
                                     Style { { "stroke", "#999999" } } },
        { "loop1", "loop2", std::nullopt, { } }, { "loop2", "loop1", std::nullopt, { } } };
    auto library = [](const std::string& ref) -> std::optional<Style> {
        if (ref == "uml:inherits") {
            return Style { { "endArrow", "block" }, { "stroke", "#000000" } };
        }
        return std::nullopt;
    };
    Style mine = relationship_kind_style(kinds, std::string("mine"), library);
    EXPECT_EQ(*mine.find("endArrow"), "block");
    EXPECT_EQ(*mine.find("stroke"), "#999999"); // the declared kind's own key wins
    EXPECT_TRUE(
        relationship_kind_style(kinds, std::string("loop1"), library).empty()); // a cycle ends
    EXPECT_TRUE(relationship_kind_style(kinds, std::nullopt, library).empty());
    EXPECT_EQ(relationship_kind_root(kinds, "loop1"), "loop1");
}

TEST(RelationshipKinds, PrintWritesTheShortestArrowAndReadsBack)
{
    const std::string text = R"(import "uml" as uml

kind weak = relationship {
  dashed true
}

model {
  a = uml:class
  b = uml:class
  a -> b
  a ->> b
  a -[uml:inherits]-> b
  a <-[weak]-> b
  a <-[async]-> b
}
)";
    auto r = dsl::parse(text);
    ASSERT_TRUE(summary(r).empty()) << ::testing::PrintToString(summary(r));
    std::string printed = dsl::print(r.model);
    EXPECT_TRUE(contains(printed, "  a ->> b\n")) << printed;
    EXPECT_TRUE(contains(printed, "  a -[uml:inherits]-> b\n")) << printed;
    EXPECT_TRUE(contains(printed, "  a <-[weak]-> b\n")) << printed;
    EXPECT_TRUE(contains(printed, "  a <-[async]-> b\n")) << printed;
    EXPECT_TRUE(contains(printed, "kind weak = relationship {")) << printed;
    EXPECT_EQ(dsl::parse(printed).model, r.model);
}

TEST(RelationshipKinds, JsonKeepsTheKind)
{
    auto r = dsl::parse("model {\n  a = process\n  b = process\n  a ->> b\n  a -> b\n}\n");
    Json j = to_json(r.model);
    auto back = test::ok(model_from_json(j));
    EXPECT_EQ(back, r.model);
    EXPECT_TRUE(contains(j.dump(), "\"kind\":\"async\""));
    EXPECT_FALSE(contains(j.dump(), "\"line\""));
}

TEST(RelationshipKinds, OperationsRefuseAKindThatIsNotAName)
{
    Model m = test::build({ op::AddElement { make_element("a", "process") },
        op::AddElement { make_element("b", "process") } });
    Relationship r = make_relationship("r", { "a" }, { "b" });
    r.kind = "not a name";
    EXPECT_EQ(test::apply_error(m, op::AddRelationship { r }),
        "Kind \"not a name\" of relationship \"r\" is not a name");
}

TEST(RelationshipKinds, FormatKeepsTheKindTightInItsArrow)
{
    EXPECT_EQ(dsl::format_source("model {\na -[ uml:inherits ]->   b\nc  ->>d\n}\n", { }),
        "model {\n  a -[uml:inherits]-> b\n  c ->> d\n}\n");
}

TEST(RelationshipKinds, HighlightShowsTheKindAsAKind)
{
    std::string text = "model {\n  a -[uml:inherits]-> b\n}\n";
    auto tokens = dsl::highlight(text);
    bool kind = false, open = false, close = false;
    for (const auto& t : tokens) {
        std::string piece = text.substr(t.from, t.to - t.from);
        if (piece == "uml:inherits" && t.kind == dsl::TokenKind::Kind) {
            kind = true;
        }
        if (piece == "-[" && t.kind == dsl::TokenKind::Operator) {
            open = true;
        }
        if (piece == "]->" && t.kind == dsl::TokenKind::Operator) {
            close = true;
        }
    }
    EXPECT_TRUE(kind && open && close);

    std::string spaced = "model {\n  a -[ async ]-> b\n}\n";
    bool spaced_kind = false, spaced_close = false;
    for (const auto& t : dsl::highlight(spaced)) {
        std::string piece = spaced.substr(t.from, t.to - t.from);
        if (piece == "async" && t.kind == dsl::TokenKind::Kind) {
            spaced_kind = true;
        }
        if (piece == "]->" && t.kind == dsl::TokenKind::Operator) {
            spaced_close = true;
        }
    }
    EXPECT_TRUE(spaced_kind && spaced_close);
}

TEST(RelationshipKinds, StyleBlocksRestyleByKindOverTheNotation)
{
    auto r = dsl::parse(R"(style relationship { endArrow none stroke "#111111" }
style relationship async { stroke "#7c3aed" }
style relationship async tag "hot" { strokeWidth 3 }
model {
  a = process
  b = process
  a ->> b tag "hot"
  a -> b
}
view v {
  include *
}
)");
    EXPECT_TRUE(summary(r).empty()) << ::testing::PrintToString(summary(r));
    const Relationship& hot = rel(r, "a->b");
    Style s = rule_style(r.model.styles, hot, relationship_kind_style(r.model.kinds, hot.kind));
    EXPECT_EQ(*s.find("dashed"), "1"); // the kind's notation
    EXPECT_EQ(*s.find("endArrow"), "none"); // a `relationship` block it does not override
    EXPECT_EQ(*s.find("stroke"), "#7c3aed"); // a kind block over the `relationship` block
    EXPECT_EQ(*s.find("strokeWidth"), "3"); // kind and tag
    const Relationship& plain = rel(r, "a->b#2");
    Style p = rule_style(r.model.styles, plain, relationship_kind_style(r.model.kinds, plain.kind));
    EXPECT_EQ(p.find("dashed"), nullptr);
    EXPECT_EQ(*p.find("stroke"), "#111111");
    // A kind's notation goes over every-line blocks: `style relationship { endArrow none }` leaves
    // an inheritance's triangle alone.
    std::vector<StyleRule> rules { { StyleTarget::Relationships, std::nullopt, std::nullopt,
        Style { { "endArrow", "none" } } } };
    Relationship inherits = make_relationship("i", { "a" }, { "b" });
    inherits.kind = "uml:inherits";
    EXPECT_EQ(
        *rule_style(rules, inherits, Style { { "endArrow", "block" } }).find("endArrow"), "block");
}

TEST(RelationshipKinds, AStyleBlockForAKindNothingHasWarns)
{
    auto r = dsl::parse(R"(style relationship asyn { stroke "#ff0000" }
style relationship async { stroke "#00ff00" }
style persn { stroke "#0000ff" }
model {
  a = process
}
)");
    EXPECT_EQ(messages(r),
        (std::vector<std::string> { "Unknown relationship kind \"asyn\"; did you mean async?",
            "No element has the kind \"persn\", so this style block applies to nothing; did you "
            "mean person?" }));
}

TEST(RelationshipKinds, ABareRelationshipKindInAStyleBlockShowsTheNewSpelling)
{
    auto r = dsl::parse(R"(import "uml" as uml
kind ping = relationship { dashed true }
style async { stroke "#00ff00" }
style ping tag "hot" { strokeWidth 3 }
style uml:inherits { stroke "#ff0000" }
model {
  a = uml:class
  b = uml:class
  a ->> b
}
)");
    EXPECT_EQ(messages(r),
        (std::vector<std::string> { "A rule for a relationship kind starts with `relationship`: "
                                    "write `style relationship async { … }`",
            "A rule for a relationship kind starts with `relationship`: write `style relationship "
            "ping { … }`",
            "A rule for a relationship kind starts with `relationship`: write `style relationship "
            "uml:inherits { … }`" }));
    for (const auto& d : r.diagnostics) {
        EXPECT_EQ(d.severity, dsl::Severity::Error);
    }
    // Such a block styles nothing: the line keeps the colour of its notation.
    const Relationship& line = rel(r, "a->b");
    EXPECT_EQ(rule_style(r.model.styles, line, Style { }).find("stroke"), nullptr);
}

TEST(RelationshipKinds, ARelationshipRuleNamesAKindOfALibraryOrADeclaredOne)
{
    auto r = dsl::parse(R"(import "uml" as uml
import "bpmn" as bpmn
kind ping = relationship { dashed true }
style relationship uml:inherits { stroke "#ff0000" }
style relationship uml:inherit { stroke "#ff0000" }
style relationship uml:class { stroke "#ff0000" }
style relationship ping tag "hot" { strokeWidth 3 }
style relationship bpmn:message { stroke "#00ff00" }
style bpmn:message { fill "#ffffff" }
style relationship pay { stroke "#0000ff" }
model {
  a = uml:class
  b = uml:class
  pay = a -[ping]-> b tag "hot"
  a -[uml:inherits]-> b
}
)");
    EXPECT_EQ(messages(r),
        (std::vector<std::string> {
            "Library \"uml\" has no relationship kind \"inherit\"; did you mean uml:inherits?",
            "\"uml:class\" is an element kind, not a relationship kind",
            "\"bpmn:message\" was renamed: write bpmn:messageflow",
            "`relationship` takes a relationship kind, and \"pay\" is a line's name: write `style "
            "pay { … }`" }));
    const Relationship& pay = rel(r, "pay");
    EXPECT_EQ(*rule_style(r.model.styles, pay, Style { }).find("strokeWidth"), "3");
    const Relationship& inherits = rel(r, "a->b");
    EXPECT_EQ(*rule_style(r.model.styles, inherits, Style { }).find("stroke"), "#ff0000");
    // The printer writes the kind after `relationship`, and the text reads back the same.
    std::string printed = dsl::print(r.model);
    EXPECT_NE(printed.find("style relationship uml:inherits {\n"), std::string::npos) << printed;
    EXPECT_NE(printed.find("style relationship ping tag \"hot\" {\n"), std::string::npos)
        << printed;
    EXPECT_EQ(dsl::parse(printed).model.styles, r.model.styles);
}

TEST(RelationshipKinds, TheRendererDrawsTheNotation)
{
    auto r = dsl::parse(R"(import "uml" as uml
model {
  a = uml:class
  b = uml:class
  c = uml:class
  a ->> b
  a -[uml:inherits]-> c
  b -> c
}
view v {
  include *
}
)");
    ASSERT_TRUE(summary(r).empty()) << ::testing::PrintToString(summary(r));
    RenderOptions options;
    options.relationships = builtin(*r.model.libraries).relationship_kind_resolver();
    std::string svg = render(r.model, "v", options);
    EXPECT_TRUE(contains(item_svg(svg, "dd-edge", "a-&gt;b"), "stroke-dasharray")) << svg;
    EXPECT_FALSE(contains(item_svg(svg, "dd-edge", "b-&gt;c"), "stroke-dasharray"));
    std::string with = render(r.model, "v", options);
    std::string without = render(r.model, "v");
    // The library's hollow triangle only when the library resolves the kind.
    EXPECT_NE(item_svg(with, "dd-edge", "a-&gt;c"), item_svg(without, "dd-edge", "a-&gt;c"));
}

TEST(RelationshipKinds, LibrariesDeclareThemAndReportMissingOnes)
{
    auto set = builtin({ { "uml", "^1", "uml" }, { "bpmn", "^1", "bpmn" } });
    auto inherits = set.relationship_kind("uml:inherits");
    ASSERT_TRUE(inherits);
    EXPECT_EQ(*inherits->find("endArrow"), "block");
    EXPECT_EQ(*inherits->find("endFill"), "0");
    EXPECT_TRUE(set.has_relationship_kind("bpmn:messageflow"));
    EXPECT_TRUE(set.has_relationship_kind("bpmn:dataassociation"));
    EXPECT_FALSE(set.has_relationship_kind("bpmn:message"));
    EXPECT_EQ(set.renamed("bpmn:message", true), std::optional<std::string>("bpmn:messageflow"));
    EXPECT_FALSE(set.has_relationship_kind("uml:nope"));
    EXPECT_FALSE(set.has_relationship_kind("inherits"));
    auto kinds = set.relationship_kinds();
    ASSERT_FALSE(kinds.empty());
    EXPECT_NE(std::find(kinds.begin(), kinds.end(),
                  std::pair<std::string, std::string> { "uml:inherits", "Inherits" }),
        kinds.end());

    auto r = dsl::parse(R"(import "uml" as uml
import "bpmn" as bpmn
kind mine = uml:depends
kind task2 = bpmn:task {}
model {
  a = uml:class
  b = uml:class
  bad = a -[uml:inherit]-> b
  a -[mine]-> b
  worse = a -[task2]-> b
}
)");
    auto unknown = library::LibraryCheck(r.model, builtin(*r.model.libraries)).unknown_references();
    ASSERT_EQ(unknown.size(), 2u);
    for (const auto& u : unknown) {
        EXPECT_NE(u.element, "") << u.message();
    }
    EXPECT_TRUE(unknown[0].relationship);
    EXPECT_EQ(unknown[0].element, "bad");
    EXPECT_EQ(unknown[0].message(), "No relationship kind \"uml:inherit\" in its library");
    // A declared kind standing for a library's element kind is no relationship kind.
    EXPECT_EQ(unknown[1].element, "worse");
    EXPECT_EQ(unknown[1].message(), "No relationship kind \"bpmn:task\" in its library");
}

TEST(RelationshipKinds, AMisspelledLibraryBaseIsReportedOnceAndElementsCannotUseOne)
{
    auto r = dsl::parse(R"(import "uml" as uml
kind mine = uml:dpends
kind heir = uml:inherits
model {
  a = uml:class
  b = uml:class
  c = heir
  a -[mine]-> b
  b -[mine]-> a
}
)");
    auto unknown = library::LibraryCheck(r.model, builtin(*r.model.libraries)).unknown_references();
    ASSERT_EQ(unknown.size(), 2u);
    EXPECT_EQ(unknown[0].declared_kind, "mine");
    EXPECT_EQ(unknown[0].message(), "No kind \"uml:dpends\" in its library");
    EXPECT_EQ(unknown[1].element, "c");
    EXPECT_EQ(unknown[1].message(), "No kind \"uml:inherits\" in its library");
}

TEST(RelationshipKinds, ManifestsCheckTheirRelationshipKinds)
{
    auto json = Json::parse(R"({"name":"x","version":"1.0.0","license":"MIT","relationships":{
    "ok":{"label":"Ok","style":{"dashed":"1"}},
    "bad name":{},
    "odd":{"style":{"fill":"#fff","dashed":1}},
    "notobj":3}})");
    std::vector<std::string> out;
    for (const auto& i : library::validate_manifest(*json)) {
        out.push_back((i.error ? "error " : "warning ") + i.path.value_or("") + ": " + i.message);
    }
    EXPECT_EQ(out,
        (std::vector<std::string> {
            "error relationships.bad name: Relationship kind name \"bad name\" is not an "
            "identifier",
            "warning relationships.odd.style.fill: Unknown relationship style key \"fill\"",
            "error relationships.odd.style.dashed: A style value is a string",
            "error relationships.notobj: A relationship kind is an object",
        }));
}

TEST(RelationshipKinds, PlantUmlArrowsBecomeUmlKinds)
{
    auto r = io::import_plantuml(R"(@startuml
class Animal
class Dog
class Cat
interface Pet
class Zoo
Animal <|-- Dog
Pet <|.. Cat
Zoo *-- Animal
Zoo o-- Cat
Dog ..> Zoo
Dog --> Cat
class Bird extends Animal implements Pet
@enduml
)");
    auto kind_of
        = [&](const std::string& from, const std::string& to) -> std::optional<std::string> {
        for (const auto& rel : r.model.relationships) {
            if (rel.source.element == from && rel.target.element == to) {
                return rel.kind.value_or("");
            }
        }
        return std::nullopt;
    };
    EXPECT_EQ(kind_of("Dog", "Animal"), std::optional<std::string>("uml:inherits"));
    EXPECT_EQ(kind_of("Cat", "Pet"), std::optional<std::string>("uml:realizes"));
    // Associations, as the draw.io importer reads them: the plain kind with what each end says.
    EXPECT_EQ(kind_of("Zoo", "Animal"), std::optional<std::string>("uml:associates"));
    EXPECT_EQ(kind_of("Zoo", "Cat"), std::optional<std::string>("uml:associates"));
    EXPECT_EQ(kind_of("Dog", "Zoo"), std::optional<std::string>("uml:depends"));
    EXPECT_EQ(kind_of("Dog", "Cat"), std::optional<std::string>("uml:associates"));
    auto ends_of = [&](const std::string& from, const std::string& to) {
        for (const auto& rel : r.model.relationships) {
            if (rel.source.element == from && rel.target.element == to) {
                return std::pair { rel.source_end, rel.target_end };
            }
        }
        return std::pair<RelationshipEnd, RelationshipEnd> { };
    };
    EXPECT_EQ(ends_of("Zoo", "Animal").first.aggregation, Aggregation::Composite);
    EXPECT_EQ(ends_of("Zoo", "Cat").first.aggregation, Aggregation::Shared);
    EXPECT_EQ(ends_of("Dog", "Cat").second.navigable, std::optional<bool>(true));
    EXPECT_FALSE(ends_of("Dog", "Cat").first.navigable);
    EXPECT_EQ(kind_of("Bird", "Animal"), std::optional<std::string>("uml:inherits"));
    EXPECT_EQ(kind_of("Bird", "Pet"), std::optional<std::string>("uml:realizes"));
    ASSERT_TRUE(r.model.libraries);
    EXPECT_EQ(r.model.libraries->size(), 1u);
    EXPECT_EQ(r.model.libraries->front().name, "uml");
    // Read back from the text it prints, with no warnings.
    std::string text = dsl::print(r.model);
    EXPECT_TRUE(contains(text, "import \"uml\"\n")) << text;
    EXPECT_TRUE(contains(text, "Dog -[uml:inherits]-> Animal")) << text;
    EXPECT_TRUE(summary(dsl::parse(text)).empty())
        << ::testing::PrintToString(summary(dsl::parse(text)));
}

TEST(RelationshipKinds, BpmnFlowsAreKindsBothWays)
{
    const char* xml = R"(<?xml version="1.0" encoding="UTF-8"?>
<definitions xmlns="http://www.omg.org/spec/BPMN/20100524/MODEL" id="d">
  <collaboration id="c">
    <participant id="p1" processRef="pr1"/>
    <participant id="p2" processRef="pr2"/>
    <messageFlow id="m" sourceRef="t1" targetRef="t2"/>
  </collaboration>
  <process id="pr1">
    <task id="t1" name="Send"/>
    <textAnnotation id="n"><text>Note</text></textAnnotation>
    <association id="as" sourceRef="n" targetRef="t1"/>
    <dataObjectReference id="dor" dataObjectRef="do"/>
    <dataObject id="do"/>
    <task id="t3" name="Read">
      <dataInputAssociation id="di"><sourceRef>dor</sourceRef><targetRef>t3</targetRef></dataInputAssociation>
    </task>
  </process>
  <process id="pr2">
    <task id="t2" name="Receive"/>
  </process>
</definitions>
)";
    auto r = io::import_bpmn(xml);
    std::map<std::string, std::string> kinds;
    for (const auto& rel : r.model.relationships) {
        if (const std::string* id = rel.properties.find("bpmn.id")) {
            kinds[*id] = rel.kind.value_or("");
        }
    }
    EXPECT_EQ(kinds["m"], "bpmn:messageflow");
    EXPECT_EQ(kinds["as"], "bpmn:association");
    EXPECT_EQ(kinds["di"], "bpmn:dataassociation");

    // The export goes by the kind, with no bpmn.type to go by.
    Model m = r.model;
    for (const auto& rel : r.model.relationships) {
        Relationship bare = rel;
        bare.properties = { };
        m.relationships.set(bare.id, bare);
    }
    std::string out = io::export_bpmn(m, { });
    EXPECT_TRUE(contains(out, "messageFlow")) << out;
    EXPECT_TRUE(contains(out, "association")) << out;
}

TEST(RelationshipKinds, MermaidDottedLinksAreAsync)
{
    auto r = io::import_mermaid("flowchart LR\n  a --> b\n  b -.-> c\n");
    std::map<std::string, std::string> kinds;
    for (const auto& rel : r.model.relationships) {
        kinds[rel.source.element] = rel.kind.value_or("");
    }
    EXPECT_EQ(kinds["a"], "");
    EXPECT_EQ(kinds["b"], "async");
}

TEST(RelationshipKinds, DrawioExportDrawsTheNotation)
{
    auto r = dsl::parse("import \"uml\" as uml\nmodel {\n  a = uml:class\n  b = uml:class\n  a "
                        "-[uml:realizes]-> b\n}\n");
    ASSERT_TRUE(summary(r).empty());
    Model m = with_default_view(r.model);
    auto lib = builtin(*r.model.libraries).renderer();
    const ViewId id = m.views.keys().front();
    auto view = test::ok(resolve_view(m, id));
    auto geometry = test::ok(layout(view, create_measure()));
    std::string xml = io::export_drawio(m, { { id, geometry.nodes, geometry.edges } }, lib);
    EXPECT_TRUE(contains(xml, "endArrow=block")) << xml;
    EXPECT_TRUE(contains(xml, "dashed=1")) << xml;
}

TEST(RelationshipKinds, CompletionOffersKindsInAnArrow)
{
    std::string text = "import \"uml\" as uml\nkind weak = relationship {}\nmodel {\n  a = "
                       "uml:class\n  b = uml:class\n  a -[";
    auto r = dsl::parse(text);
    lsp::LibraryContext lib { builtin(*r.model.libraries), { } };
    std::vector<std::string> labels;
    for (const auto& c : lsp::completions(text, text.size(), r, &lib)) {
        labels.push_back(c.label);
    }
    ASSERT_GE(labels.size(), 3u);
    // The document's own kinds first, then the language's, then the libraries'.
    EXPECT_EQ(labels[0], "weak");
    EXPECT_EQ(labels[1], "async");
    EXPECT_NE(std::find(labels.begin(), labels.end(), "uml:inherits"), labels.end());
    // After the closing `]->`, the target.
    std::string after = text + "uml:inherits]-> ";
    std::vector<std::string> targets;
    for (const auto& c : lsp::completions(after, after.size(), dsl::parse(after), &lib)) {
        targets.push_back(c.label);
    }
    EXPECT_NE(std::find(targets.begin(), targets.end(), "b"), targets.end());
}

TEST(RelationshipKinds, CompletionOffersKindsAfterStyleRelationship)
{
    std::string text = "import \"uml\" as uml\nkind weak = relationship {}\nstyle relationship ";
    auto r = dsl::parse(text);
    lsp::LibraryContext lib { builtin(*r.model.libraries), { } };
    std::vector<std::string> labels;
    for (const auto& c : lsp::completions(text, text.size(), r, &lib)) {
        labels.push_back(c.label);
    }
    auto has = [&](std::string_view l) {
        return std::find(labels.begin(), labels.end(), l) != labels.end();
    };
    EXPECT_TRUE(has("tag") && has("async") && has("weak") && has("uml:inherits"))
        << ::testing::PrintToString(labels);
    EXPECT_FALSE(has("person"));
    // After a bare `style`, a relationship kind is left out: its rule starts with `relationship`.
    std::string bare = "kind weak = relationship {}\nkind svc = service {}\nstyle ";
    auto b = dsl::parse(bare);
    labels.clear();
    for (const auto& c : lsp::completions(bare, bare.size(), b, nullptr)) {
        labels.push_back(c.label);
    }
    EXPECT_TRUE(has("svc") && has("relationship")) << ::testing::PrintToString(labels);
    EXPECT_FALSE(has("weak") || has("async")) << ::testing::PrintToString(labels);
}

TEST(RelationshipKinds, AKindDeclaredOnALibrarysLineIsARelationshipKindInARule)
{
    auto r = dsl::parse("import \"uml\" as uml\nkind dep = uml:depends { dashed true }\nkind svc = "
                        "uml:class {}\nstyle dep { stroke "
                        "\"#f00\" }\nstyle relationship svc { stroke \"#0f0\" }\nstyle "
                        "relationship dep { stroke \"#00f\" }\nmodel {\n  "
                        "a = uml:class\n  b = uml:class\n  a -[dep]-> b\n}\n");
    EXPECT_EQ(messages(r),
        (std::vector<std::string> { "A rule for a relationship kind starts with `relationship`: "
                                    "write `style relationship dep "
                                    "{ … }`",
            "\"svc\" is an element kind, not a relationship kind" }));
}

TEST(RelationshipKinds, AKindCannotBeCalledTag)
{
    auto r = dsl::parse("kind tag = relationship { dashed true }\n");
    EXPECT_EQ(messages(r),
        (std::vector<std::string> { "\"tag\" starts a tag in a selector, so no rule could name the "
                                    "kind; give your kind another name" }));
    // Nor an element, and `tag` starts a tag after `style` as after `style relationship`.
    auto element = dsl::parse("style tag { fill \"#f00\" }\nmodel {\n  tag = system\n}\n");
    EXPECT_EQ(messages(element),
        (std::vector<std::string> { "Expected text in quotes after tag, found \"{\"",
            "\"tag\" starts a tag in a selector, so it cannot name an element: give the "
            "element another name" }));
    // A declared kind on a base the library lacks is reported at the declaration only.
    auto ghost = dsl::parse("import \"uml\" as uml\nkind ghost = uml:nope {}\nstyle relationship "
                            "ghost { dashed true }\n");
    for (const auto& m : messages(ghost)) {
        EXPECT_EQ(m.find("element kind"), std::string::npos) << m;
    }
    // Nor a library's alias, which no rule could name either.
    EXPECT_EQ(messages(dsl::parse("import \"uml\" as relationship\n")),
        (std::vector<std::string> {
            "\"relationship\" is a keyword in a selector, so no rule could name the library's "
            "kinds: give it another alias" }));
    // An alias taken from the name says what to write.
    EXPECT_EQ(messages(dsl::parse("import \"@acme/tag@^1\"\n")),
        (std::vector<std::string> {
            "\"tag\" is a keyword in a selector, so no rule could name the library's kinds: "
            "add `as` and another alias" }));
    auto alias = dsl::parse("import \"uml\" as tag\n");
    EXPECT_EQ(messages(alias),
        (std::vector<std::string> { "\"tag\" is a keyword in a selector, so no rule could name "
                                    "the library's kinds: give it another alias" }));
    // A view reads `tag` as a style rule does.
    for (const char* include : { "include tag", "include system tag", "include *\n  exclude tag",
             "include a\n  include tag" }) {
        auto view
            = dsl::parse(std::string("model {\n  a = system\n}\nview v {\n  ") + include + "\n}\n");
        ASSERT_EQ(messages(view).size(), 1u) << include;
        EXPECT_EQ(messages(view)[0].rfind("Expected text in quotes after tag", 0), 0u)
            << messages(view)[0];
    }
}

TEST(RelationshipKinds, AnUnfinishedRelationshipSelectorLeavesTheNextStatementAlone)
{
    auto r = dsl::parse("style relationship\nmodel {\n  a = system\n}\n");
    EXPECT_TRUE(r.model.elements.contains("a"));
    EXPECT_EQ(messages(r),
        (std::vector<std::string> { "Expected { to open the block, found \"model\"" }));
    // `tag` with no string is a tag being written, not a kind called tag.
    auto t = dsl::parse("style relationship tag { dashed true }\nmodel {\n  a = system\n}\n");
    ASSERT_FALSE(messages(t).empty());
    EXPECT_EQ(messages(t)[0].find("Unknown relationship kind"), std::string::npos)
        << messages(t)[0];
}

} // namespace relationship_kind_test
