// An element's or a named line's look is a style block that names it (`style db { shape cylinder
// }`), not a `shape` or `style` clause on its declaration: only a draw.io import, which carries
// `prop "drawio.id"`, keeps its look inline. These tests cover the errors on hand-written looks,
// blocks that name relationships, and the blocks that follow a renamed or removed item, in the
// model and in the text.

#include <gtest/gtest.h>

#include <algorithm>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/model/operations.hpp"
#include "helpers.hpp"

namespace own_style_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    using test::errors;

    bool any_starts_with(const std::vector<std::string>& messages, std::string_view prefix)
    {
        return std::any_of(messages.begin(), messages.end(),
            [&](const std::string& m) { return m.starts_with(prefix); });
    }

    SourceUpdate update(const std::string& source, const Operation& op)
    {
        auto r = update_source(source, op);
        EXPECT_TRUE(r.ok()) << (r.ok() ? "" : r.error().message);
        if (!r.ok()) {
            return { };
        }
        for (const auto& d : r->result.diagnostics) {
            EXPECT_NE(d.severity, Severity::Error) << d.message;
        }
        EXPECT_EQ(print(r->result.model), print(r->model));
        EXPECT_TRUE(r->minimal) << r->source;
        return std::move(*r);
    }

} // namespace

TEST(OwnLooks, AShapeOrStyleOnADeclarationIsAnError)
{
    for (const char* line :
        { R"(db = container "DB" shape cylinder)", R"(db = container "DB" style "fill=#fff")",
            R"(db = container "DB" shape cylinder style "fill=#fff")" }) {
        auto r = parse(std::string("model {\n  ") + line + "\n}\n");
        auto e = errors(r);
        ASSERT_EQ(e.size(), 1u) << line; // once per declaration, however many clauses
        EXPECT_TRUE(e[0].starts_with("A look goes in a style rule, not on the declaration"))
            << e[0];
    }
}

TEST(OwnLooks, ALineNeedsANameForItsLook)
{
    auto named
        = parse("model {\n  a = process\n  b = process\n  ab = a -> b style \"dashed=1\"\n}\n");
    EXPECT_TRUE(
        any_starts_with(errors(named), "A look goes in a style rule, not on the declaration"));
    auto unnamed = parse("model {\n  a = process\n  b = process\n  a -> b style \"dashed=1\"\n}\n");
    EXPECT_TRUE(any_starts_with(
        errors(unnamed), "A look goes in a style rule, not on the line: name the line"));
}

TEST(OwnLooks, DrawIoImportsKeepTheirLooksInBlocksToo)
{
    auto r = parse(R"(theme drawio
model {
  a = process "A" prop "drawio.id" "2"
  b = process "B" prop "drawio.id" "3"
  a_b = a -> b prop "drawio.id" "4"
}
style a { shape ellipse fill "#fff" }
style a_b { dashed true }
)");
    EXPECT_TRUE(errors(r).empty()) << errors(r).front();
    EXPECT_FALSE(r.model.elements.find("a")->shape);
    EXPECT_FALSE(r.model.elements.find("a")->style);
    const Model drawn = test::as_drawn(r.model);
    EXPECT_EQ(drawn.elements.find("a")->shape, "ellipse");
    EXPECT_EQ(drawn.elements.find("a")->style, (Style { { "fill", "#fff" } }));
    EXPECT_EQ(drawn.relationships.find("a_b")->style, (Style { { "dashed", "1" } }));
}

TEST(OwnLooks, AStyleBlockNamesALine)
{
    auto r = parse(R"(style ab { dashed true stroke "#f00" }
model {
  a = process
  b = process
  ab = a -> b
  a -> b
}
)");
    EXPECT_TRUE(errors(r).empty()) << errors(r).front();
    const auto ab = rule_style(r.model.styles, *r.model.relationships.find("ab"), { });
    ASSERT_TRUE(ab.find("stroke"));
    EXPECT_EQ(*ab.find("stroke"), "#f00");
    const auto other = rule_style(
        r.model.styles, *r.model.relationships.find(relationship_id({ "a" }, { "b" })), { });
    EXPECT_FALSE(other.find("stroke"));
}

TEST(OwnLooks, ABlockFollowsARenamedLine)
{
    const std::string source
        = "style ab { dashed true }\nmodel {\n  a = process\n  b = process\n  ab = a -> b\n}\n";
    auto u = update(source, op::RenameRelationships { { { "ab", "flow" } } });
    EXPECT_EQ(u.source,
        "style flow { dashed true }\nmodel {\n  a = process\n  b = process\n  flow = a -> b\n}\n");
    // A name another block already has is refused.
    auto taken = update_source("style ab { dashed true }\nstyle flow { dashed false }\nmodel {\n  "
                               "a = process\n  b = process\n  ab = a -> b\n}\n",
        op::RenameRelationships { { { "ab", "flow" } } });
    ASSERT_FALSE(taken.ok());
    EXPECT_EQ(taken.error().message, "A style block already names \"flow\"");
}

TEST(OwnLooks, ABlockFollowsARenamedElement)
{
    // The element's block and its child's follow; a block of a kind in use stays.
    const std::string source
        = "style db { shape cylinder }\nstyle db.log { fill \"#fff\" }\nstyle container { fill "
          "\"#000\" }\n"
          "model {\n  db = container \"DB\" {\n    log = component \"Log\"\n  }\n}\n";
    auto u = update(source, op::ChangeElementId { "db", "store", { }, { }, std::nullopt });
    EXPECT_EQ(u.source,
        "style store { shape cylinder }\nstyle store.log { fill \"#fff\" }\nstyle container { fill "
        "\"#000\" }\n"
        "model {\n  store = container \"DB\" {\n    log = component \"Log\"\n  }\n}\n");
}

TEST(OwnLooks, ABlockLeavesWithItsElementAndComesBackOnUndo)
{
    const std::string source = "style web { fill \"#fff\" }\nstyle db { shape cylinder }\nmodel "
                               "{\n  web = container\n  db = container\n}\n";
    auto u = update(source, op::RemoveElement { "db" });
    EXPECT_EQ(u.source, "style web { fill \"#fff\" }\nmodel {\n  web = container\n}\n");
    ASSERT_EQ(u.model.styles.size(), 1u);

    Model model = parse(source).model;
    auto inverse = apply_in_place(model, op::RemoveElement { "db" });
    ASSERT_TRUE(inverse.ok());
    EXPECT_EQ(model.styles.size(), 1u);
    ASSERT_TRUE(apply_in_place(model, *inverse).ok());
    EXPECT_EQ(print(model), print(parse(source).model));
}

TEST(OwnLooks, ABlockOfAKindStaysWhenAnElementOfThatKindGoes)
{
    const std::string source
        = "style database { fill \"#fff\" }\nmodel {\n  db = process\n  orders = database\n}\n";
    auto u = update(source, op::RemoveElement { "orders" });
    ASSERT_EQ(u.model.styles.size(), 1u);
}

TEST(OwnLooks, ABlockLeavesWithItsLine)
{
    const std::string source
        = "style ab { dashed true }\nmodel {\n  a = process\n  b = process\n  ab = a -> b\n}\n";
    auto u = update(source, op::RemoveRelationship { "ab" });
    EXPECT_EQ(u.source, "model {\n  a = process\n  b = process\n}\n");
}

TEST(OwnLooks, ANewElementWithAShapeGetsABlock)
{
    Model model = parse("model {\n  a = process\n}\n").model;
    auto created = editor::create_operation(
        model, "container", std::nullopt, std::string("DB"), std::string("cylinder"));
    auto u = update("model {\n  a = process\n}\n", created.operation);
    ASSERT_EQ(u.model.styles.size(), 1u);
    EXPECT_EQ(u.model.styles[0].kind, created.id);
    ASSERT_TRUE(u.model.styles[0].style.find("shape"));
    EXPECT_EQ(*u.model.styles[0].style.find("shape"), "cylinder");
    EXPECT_FALSE(u.model.elements.find(created.id)->shape);
}

TEST(OwnLooks, ALineWithABlockKeepsItsName)
{
    const std::string source
        = "style ab { dashed true }\nmodel {\n  a = process\n  b = process\n  ab = a -> b\n}\n";
    Model model = parse(source).model;
    auto unnamed = apply_operation(
        model, op::RenameRelationships { { { "ab", relationship_id({ "a" }, { "b" }) } } });
    ASSERT_FALSE(unnamed.ok());
    EXPECT_EQ(unnamed.error().message,
        "A style block names \"ab\": the line keeps a name while it has a style");
    // Nor does it move onto a kind in use, where undo would leave it.
    auto onto_kind = apply_operation(model, op::RenameRelationships { { { "ab", "process" } } });
    ASSERT_FALSE(onto_kind.ok());
    EXPECT_EQ(
        onto_kind.error().message, "A style block names \"ab\", and \"process\" is a kind in use");
}

TEST(OwnLooks, UndoingAnAddLeavesTheBlocksThatWereThere)
{
    Model model = parse("style foo { fill \"#f00\" }\nstyle ab { dashed true }\nmodel {\n  a = "
                        "process\n  b = process\n}\n")
                      .model;
    const std::string before = print(model);
    auto inverse = apply_in_place(model, op::AddElement { make_element("foo", "process") });
    ASSERT_TRUE(inverse.ok());
    ASSERT_TRUE(apply_in_place(model, *inverse).ok());
    EXPECT_EQ(print(model), before);
    Relationship ab = make_relationship("ab", { "a" }, { "b" });
    inverse = apply_in_place(model, op::AddRelationship { ab });
    ASSERT_TRUE(inverse.ok());
    ASSERT_TRUE(apply_in_place(model, *inverse).ok());
    EXPECT_EQ(print(model), before);
}

TEST(OwnLooks, ALineNamedLikeAnElementIsAnError)
{
    auto r = parse("model {\n  a = process\n  b = process\n  a = a -> b\n}\n");
    ASSERT_EQ(r.diagnostics.size(), 1u);
    EXPECT_EQ(r.diagnostics[0].severity, Severity::Error);
    EXPECT_TRUE(
        r.diagnostics[0].message.starts_with("\"a\" is an element's id, so it cannot name a line"))
        << r.diagnostics[0].message;
}

TEST(OwnLooks, ANewElementTakesNoIdABlockAlreadyNames)
{
    Model model = parse("style process1 { fill \"#f00\" }\nmodel {\n  x = process\n}\n").model;
    EXPECT_EQ(editor::create_operation(model, "process").id, "process2");
}

TEST(OwnLooks, ALineNamedLikeAnElementLeavesTheElementsBlockAlone)
{
    // `a` is an element, and a line written with its name takes the id its ends give it (an error
    // says so): `style a` is the element's block, whatever happens to the line.
    const std::string source = "style a { fill \"#f00\" }\nmodel {\n  a = process\n  b = process\n "
                               " c = process\n  a = a -> b\n}\n";
    ParseResult parsed = parse(source);
    EXPECT_TRUE(parsed.model.relationships.contains("a->b"));
    EXPECT_FALSE(parsed.model.relationships.contains("a"));
    for (const Operation& op :
        { Operation { op::RemoveRelationship { "a->b" } }, Operation { op::RemoveElement { "b" } },
            Operation { op::RenameRelationships { { { "a->b", "ab" } } } } }) {
        auto u = update(source, op);
        ASSERT_EQ(u.model.styles.size(), 1u) << u.source;
        EXPECT_EQ(u.model.styles[0].kind, "a") << u.source;
        EXPECT_NE(u.source.find("style a {"), std::string::npos) << u.source;
    }
}

TEST(OwnLooks, ALinesBlockDoesNotMoveOntoAnElement)
{
    Model model = parse(
        "style ck { dashed true }\nmodel {\n  a = process\n  db = process\n  ck = a -> db\n}\n")
                      .model;
    auto onto = apply_operation(model, op::RenameRelationships { { { "ck", "db" } } });
    ASSERT_FALSE(onto.ok());
    EXPECT_EQ(onto.error().message,
        "\"db\" is an element's id, so it cannot name a line: name the line otherwise");
    // The inspector does not offer an element's id as a line's name at all.
    Relationship ck = *model.relationships.find("ck");
    auto named = editor::update_relationship_operation(model, ck, std::string("db"));
    ASSERT_FALSE(named.ok());
    EXPECT_EQ(named.error().message, "An element is already named \"db\"");
}

TEST(OwnLooks, UndoingAnAddOfAnItemNamedAfterItsKindKeepsOneBlock)
{
    Model model = parse("style person { fill \"#f00\" }\nmodel {\n  x = process\n}\n").model;
    const std::string before = print(model);
    auto inverse = apply_in_place(model, op::AddElement { make_element("person", "person") });
    ASSERT_TRUE(inverse.ok());
    ASSERT_TRUE(apply_in_place(model, *inverse).ok());
    EXPECT_EQ(print(model), before);
}

TEST(OwnStyle, TheSuggestedRuleReadsCssAndDrawIoSpellings)
{
    // `key: value` as CSS writes it and `true` as draw.io's options do: the rule shown parses.
    auto r = parse("model {\n  a = process \"A\" style \"fill: #fff; stroke: red\"\n"
                   "  b = process \"B\" style \"dashed=true;rounded\"\n}\n");
    ASSERT_EQ(r.diagnostics.size(), 2U);
    EXPECT_EQ(r.diagnostics[0].message,
        "A look goes in a style rule, not on the declaration: write `style a { fill \"#fff\" "
        "stroke red }`");
    EXPECT_EQ(r.diagnostics[1].message,
        "A look goes in a style rule, not on the declaration: write `style b { dashed true rounded "
        "true }`");
    auto rule = parse("model { a = process }\nstyle a { fill \"#fff\" stroke red }\n");
    EXPECT_TRUE(rule.diagnostics.empty());
    auto note = parse("model { a = process }\nview v {\n  include *\n  note \"x\" style "
                      "\"dashed=true; fill: red\"\n}\n");
    ASSERT_EQ(note.diagnostics.size(), 1U);
    EXPECT_EQ(note.diagnostics[0].message,
        "A decoration's look is a block of style keys: write `{ dashed true fill red }`");
    // draw.io's colour names become DiaDraw's; keys it does not draw are named, not dropped
    // silently.
    auto drawio = parse("model {\n  a = process style "
                        "\"fillColor=#ffffff;strokeColor=#000000;html=1;whiteSpace=wrap\"\n}\n");
    ASSERT_EQ(drawio.diagnostics.size(), 1U);
    EXPECT_EQ(drawio.diagnostics[0].message,
        "A look goes in a style rule, not on the declaration: write `style a { fill \"#ffffff\" "
        "stroke \"#000000\" "
        "whiteSpace wrap }`; DiaDraw draws nothing for html, so the rule leaves it out");
    // A shape, by name or as draw.io's flag, goes into the rule; a key written twice, once.
    auto shaped = parse("model {\n  a = process style \"ellipse;fill: red;fillColor=#fff\"\n"
                        "  b = process style \"shape=cylinder;html=1;sketch\"\n}\n");
    ASSERT_EQ(shaped.diagnostics.size(), 2U);
    EXPECT_EQ(shaped.diagnostics[0].message,
        "A look goes in a style rule, not on the declaration: write `style a { shape ellipse fill "
        "\"#fff\" }`");
    EXPECT_EQ(shaped.diagnostics[1].message,
        "A look goes in a style rule, not on the declaration: write `style b { shape cylinder }`; "
        "DiaDraw draws "
        "nothing for html, sketch, so the rule leaves them out");
    // Only an on/off key is on when written alone; a shape that is not DiaDraw's is named.
    auto bare
        = parse("model {\n  a = process style \"fill;dashed;shape=mxgraph.aws4.lambda\"\n}\n");
    ASSERT_EQ(bare.diagnostics.size(), 1U);
    EXPECT_EQ(bare.diagnostics[0].message,
        "A look goes in a style rule, not on the declaration: write `style a { dashed true }`; "
        "DiaDraw draws "
        "nothing for fill, shape=mxgraph.aws4.lambda, so the rule leaves them out");
    // A decoration's look reads draw.io's colour names too.
    auto decoration = parse("model { a = process }\nview v {\n  include *\n  note \"x\" style "
                            "\"fillColor=#ffffff\"\n}\n");
    ASSERT_EQ(decoration.diagnostics.size(), 1U);
    EXPECT_EQ(decoration.diagnostics[0].message,
        "A decoration's look is a block of style keys: write `{ fill \"#ffffff\" }`");
}

} // namespace own_style_test
