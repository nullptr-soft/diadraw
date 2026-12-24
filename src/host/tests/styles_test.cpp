// Style blocks and themes as inspector fields (host/styles.hpp): what the fields show, and the
// text a committed field writes through a Document.

#include "host/styles.hpp"

#include <gtest/gtest.h>

#include "diadraw/dsl/parse.hpp"
#include "host/document.hpp"

namespace styles_test {

using namespace dd;
using namespace dd::host;

namespace {

    const std::string kSource = R"(theme brand extends dark {
  background "#101418"
  style person { fill "#08427b" }
}

theme brand

style container {
  fill "#438dd5"   // blue
}

style tag "external" { fill "#999999" dashed true }

style relationship { dashed true }

model {
  shop = system "Shop" {
    web = container "Web app" tag "external"
    db = database "Orders"
  }
}

view checkout of shop {
  include *
}
)";

    /// Applies an inspector operation to a document and returns the new text.
    std::string commit(const std::string& source, const Result<std::optional<Operation>>& op)
    {
        EXPECT_TRUE(op.ok()) << (op.ok() ? "" : op.error().message);
        if (!op.ok() || !*op) {
            return source;
        }
        Document doc(source, "");
        auto change = doc.apply(**op);
        EXPECT_TRUE(change.ok()) << (change.ok() ? "" : change.error().message);
        if (change.ok() && *change) {
            EXPECT_FALSE((*change)->note) << "reprinted:\n" << doc.text();
        }
        return doc.text();
    }

    const Element& element(const Model& model, const std::string& id)
    {
        return *model.elements.find(id);
    }

} // namespace

TEST(StyleFields, ShowTheBlocksThatApplyToAnElement)
{
    Model model = dsl::parse(kSource).model;
    EXPECT_EQ(shared_styles(model, element(model, "shop.web")),
        "container: fill=#438dd5\ntag \"external\": fill=#999999;dashed=1");
    EXPECT_EQ(shared_styles(model, element(model, "shop.db")), "");
}

TEST(StyleFields, ReadSelectorsAsTheyAreWritten)
{
    auto rules = parse_style_lines(
        "*: fill=#fff\n\ncontainer tag \"a:b\": stroke=red\nrelationship tag async: dashed=1");
    ASSERT_TRUE(rules.ok());
    ASSERT_EQ(rules->size(), 3u);
    EXPECT_FALSE((*rules)[0].kind);
    EXPECT_EQ((*rules)[1].kind, "container");
    EXPECT_EQ((*rules)[1].tag, "a:b");
    EXPECT_EQ((*rules)[2].target, StyleTarget::Relationships);
    EXPECT_EQ((*rules)[2].tag, "async");
    EXPECT_FALSE(parse_style_lines("container fill=red").ok());
    EXPECT_FALSE(parse_style_lines("relationship async container: fill=red").ok());
    auto kind = parse_style_lines("relationship uml:inherits tag \"hot\": stroke=red");
    ASSERT_TRUE(kind.ok()) << kind.error().message;
    EXPECT_EQ((*kind)[0].target, StyleTarget::Relationships);
    EXPECT_EQ((*kind)[0].kind, "uml:inherits");
    EXPECT_EQ((*kind)[0].tag, "hot");
    // What adding the block would refuse, with its line.
    auto key = parse_style_lines("container: fill=red\ncontainer: fill colour=red");
    ASSERT_FALSE(key.ok());
    EXPECT_EQ(key.error().message, "Line 2: Key \"fill colour\" of a style block is not a name");
    EXPECT_FALSE(parse_style_lines("x-y: fill=red").ok());
    EXPECT_FALSE(parse_style_lines("container: =red").ok());
    // The selector ends at the last colon before the keys, written with or without a space.
    auto tight
        = parse_style_lines("container:fill=red\numl:class:fill=blue\numl:class: stroke=red");
    ASSERT_TRUE(tight.ok()) << tight.error().message;
    ASSERT_EQ(tight->size(), 3u);
    EXPECT_EQ((*tight)[0].kind, "container");
    EXPECT_EQ((*tight)[1].kind, "uml:class");
    EXPECT_EQ((*tight)[2].kind, "uml:class");
    // A library's name with no keys is not a selector and a key.
    EXPECT_FALSE(parse_style_lines("uml:class").ok());
}

TEST(StyleFields, ChangingAValueEditsThatEntry)
{
    Model model = dsl::parse(kSource).model;
    auto text = commit(kSource,
        shared_styles_operation(model, element(model, "shop.web"),
            "container: fill=#1168bd\ntag \"external\": fill=#999999;dashed=1"));
    EXPECT_NE(text.find("style container {\n  fill \"#1168bd\"   // blue\n}"), std::string::npos)
        << text;
    EXPECT_NE(
        text.find("style tag \"external\" { fill \"#999999\" dashed true }"), std::string::npos)
        << text;
}

TEST(StyleFields, KeysKeepTheirOrderWhateverOrderTheyAreTyped)
{
    Model model = dsl::parse(kSource).model;
    auto text = commit(kSource,
        shared_styles_operation(model, element(model, "shop.web"),
            "container: fill=#438dd5\ntag \"external\": opacity=50;dashed=1;fill=#999999"));
    EXPECT_NE(text.find("style tag \"external\" { fill \"#999999\" dashed true opacity 50 }"),
        std::string::npos)
        << text;
}

TEST(StyleFields, ANewLineAddsABlockAfterTheShownOnes)
{
    Model model = dsl::parse(kSource).model;
    auto text = commit(kSource,
        shared_styles_operation(model, element(model, "shop.db"), "database: fill=#ffcc00"));
    EXPECT_NE(text.find("style relationship { dashed true }\n\nstyle database {\n  fill "
                        "\"#ffcc00\"\n}\n\nmodel"),
        std::string::npos)
        << text;
    text = commit(kSource,
        shared_styles_operation(model, element(model, "shop.web"),
            "container: fill=#438dd5\ncontainer tag \"external\": stroke=#000000\n"
            "tag \"external\": fill=#999999;dashed=1"));
    EXPECT_NE(text.find("// blue\n}\n\nstyle container tag \"external\" {\n  stroke "
                        "\"#000000\"\n}\n\nstyle tag"),
        std::string::npos)
        << text;
}

TEST(StyleFields, DeletingALineRemovesItsBlockAndEditingTheSelectorKeepsTheBody)
{
    Model model = dsl::parse(kSource).model;
    auto text = commit(kSource,
        shared_styles_operation(
            model, element(model, "shop.web"), "tag \"external\": fill=#999999;dashed=1"));
    EXPECT_EQ(text.find("style container"), std::string::npos);
    text = commit(kSource,
        shared_styles_operation(model, element(model, "shop.web"),
            "container: fill=#438dd5\ncontainer tag \"external\": fill=#999999;dashed=1"));
    EXPECT_NE(text.find("style container tag \"external\" { fill \"#999999\" dashed true }"),
        std::string::npos)
        << text;
}

TEST(StyleFields, RefuseBlocksThatDoNotApply)
{
    Model model = dsl::parse(kSource).model;
    auto op = shared_styles_operation(model, element(model, "shop.db"), "container: fill=red");
    ASSERT_FALSE(op.ok());
    EXPECT_NE(op.error().message.find("does not apply to shop.db"), std::string::npos);
    EXPECT_FALSE(
        shared_styles_operation(model, element(model, "shop.db"), "relationship: dashed=1").ok());
}

TEST(DocumentFields, ShowThemesStylesAndTheDeclaredTheme)
{
    Model model = dsl::parse(kSource).model;
    DocumentFields f = document_fields(model, "checkout");
    EXPECT_EQ(f.theme, "brand");
    EXPECT_EQ(f.view_theme, "");
    EXPECT_EQ(f.styles,
        "container: fill=#438dd5\ntag \"external\": fill=#999999;dashed=1\nrelationship: dashed=1");
    EXPECT_EQ(f.declared, "brand");
    EXPECT_EQ(f.extends, "dark");
    EXPECT_EQ(f.theme_keys, "background=#101418");
    EXPECT_EQ(f.theme_rules, "person: fill=#08427b");
    EXPECT_FALSE(document_operation(model, "checkout", f)->has_value());
}

TEST(DocumentFields, GiveTheModelATitleAndADescription)
{
    Model model = dsl::parse(kSource).model;
    DocumentFields f = document_fields(model, "checkout");
    EXPECT_EQ(f.title, "");
    EXPECT_EQ(f.description, "");
    f.title = "  Shop  ";
    f.description = "Orders, from the web\nto the warehouse.\n";
    auto text = commit(kSource, document_operation(model, "checkout", f));
    EXPECT_NE(text.find("model \"Shop\" description \"\"\"\n  Orders, from the web\n  to the "
                        "warehouse.\n\"\"\" {\n  shop = system"),
        std::string::npos)
        << text;

    Model described = dsl::parse(text).model;
    f = document_fields(described, "checkout");
    EXPECT_EQ(f.title, "Shop");
    EXPECT_EQ(f.description, "Orders, from the web\nto the warehouse.");
    f.title = "Shop ";
    EXPECT_FALSE(document_operation(described, "checkout", f)->has_value()); // blanks only
    f.title = "";
    f.description = " ";
    text = commit(text, document_operation(described, "checkout", f));
    EXPECT_NE(text.find("\nmodel {\n"), std::string::npos) << text;

    // A field not typed in keeps the model's own value, blanks and all.
    Model spaced = dsl::parse("model \" Shop \" {\n}\n").model;
    DocumentFields h = document_fields(spaced, "");
    h.description = "About";
    auto op = document_operation(spaced, "", h);
    ASSERT_TRUE(op.ok() && op->has_value());
    EXPECT_EQ(std::get<op::DescribeModel>(**op).title, " Shop ");
    h = document_fields(spaced, "");
    h.theme = "dark";
    op = document_operation(spaced, "", h);
    ASSERT_TRUE(op.ok() && op->has_value());
    EXPECT_FALSE(std::holds_alternative<op::DescribeModel>(**op));
}

TEST(DocumentFields, PickABuiltInThemeForTheDocumentOrTheView)
{
    Model model = dsl::parse(kSource).model;
    DocumentFields f = document_fields(model, "checkout");
    f.view_theme = "mono";
    auto text = commit(kSource, document_operation(model, "checkout", f));
    EXPECT_NE(text.find("view checkout of shop {\n  include *\n  theme mono\n}"), std::string::npos)
        << text;
    f = document_fields(model, "checkout");
    f.theme = "";
    text = commit(kSource, document_operation(model, "checkout", f));
    EXPECT_EQ(text.find("theme brand\n"), std::string::npos) << text;
}

TEST(DocumentFields, AnUnknownNameStartsANewThemeFromTheOldOne)
{
    Model model = dsl::parse(kSource).model;
    DocumentFields f = document_fields(model, "checkout");
    f.theme = "night";
    auto text = commit(kSource, document_operation(model, "checkout", f));
    EXPECT_NE(text.find("theme brand extends dark {\n  background \"#101418\"\n  style person { "
                        "fill \"#08427b\" }\n}\n\n"
                        "theme night extends brand {}\n\ntheme night\n"),
        std::string::npos)
        << text;
}

TEST(DocumentFields, EditTheDeclaredThemesKeysAndRules)
{
    Model model = dsl::parse(kSource).model;
    DocumentFields f = document_fields(model, "checkout");
    f.extends = "mono";
    f.theme_keys = "background=#000000\nfontSize=14";
    f.theme_rules = "person: fontColor=#ffffff;fill=#08427b\nrelationship: stroke=#9aa5b1";
    auto text = commit(kSource, document_operation(model, "checkout", f));
    // A rule that keeps its selector keeps its key order.
    EXPECT_NE(text.find(R"(theme brand extends mono {
  background "#000000"
  style person { fill "#08427b" fontColor "#ffffff" }
  fontSize 14
  style relationship {
    stroke "#9aa5b1"
  }
})"),
        std::string::npos)
        << text;
    // A rule's mistake says which line.
    f.theme_rules = "person: fill=#08427b\nnope";
    auto bad = document_operation(model, "checkout", f);
    ASSERT_FALSE(bad.ok());
    EXPECT_EQ(bad.error().message.rfind("Rules, line 2: ", 0), 0u) << bad.error().message;
}

TEST(DocumentFields, EditAllStyleBlocksIncludingRelationshipOnes)
{
    Model model = dsl::parse(kSource).model;
    DocumentFields f = document_fields(model, "checkout");
    f.styles = "container: fill=#438dd5\ntag \"external\": fill=#999999;dashed=1\nrelationship: "
               "dashed=1;endArrow=open";
    auto text = commit(kSource, document_operation(model, "checkout", f));
    EXPECT_NE(text.find("style relationship { dashed true endArrow open }"), std::string::npos)
        << text;
}

TEST(DocumentFields, PickOrClearTheViewsNotation)
{
    Model model = dsl::parse(kSource).model;
    DocumentFields f = document_fields(model, "checkout");
    EXPECT_EQ(f.view_notation, "");
    f.view_notation = " er:chen ";
    auto text = commit(kSource, document_operation(model, "checkout", f));
    EXPECT_NE(
        text.find("view checkout of shop {\n  include *\n  notation er:chen\n}"), std::string::npos)
        << text;
    Model drawn = dsl::parse(text).model;
    f = document_fields(drawn, "checkout");
    EXPECT_EQ(f.view_notation, "er:chen");
    EXPECT_FALSE(document_operation(drawn, "checkout", f)->has_value());
    f.view_notation = "";
    EXPECT_EQ(commit(text, document_operation(drawn, "checkout", f)), kSource);
    // Not a library's notation: the operation says what to write.
    f.view_notation = "chen";
    auto refused = document_operation(drawn, "checkout", f);
    ASSERT_FALSE(refused.ok());
    EXPECT_EQ(
        refused.error().message, "A notation is a library's: write alias:name, such as er:chen");
    // A library's theme takes a colon: the dotted spelling declares nothing.
    f = document_fields(drawn, "checkout");
    f.theme = "acme.corporate";
    auto dotted = document_operation(drawn, "checkout", f);
    ASSERT_FALSE(dotted.ok());
    EXPECT_EQ(dotted.error().message,
        "A theme is a word, or a library's alias:name, such as acme:corporate");
}

} // namespace styles_test
