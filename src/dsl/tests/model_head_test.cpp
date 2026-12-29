// The model's title and description (`model "Shop" description "…" { … }`): how they are read,
// printed, kept in JSON, and written back by op::DescribeModel as the smallest edit of the head.

#include <gtest/gtest.h>

#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/model/json.hpp"
#include "diadraw/model/operations.hpp"
#include "helpers.hpp"

namespace model_head_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    SourceUpdate describe(const std::string& source, std::optional<std::string> title,
        std::optional<std::string> description)
    {
        op::DescribeModel o { std::move(title), std::move(description) };
        auto r = update_source(source, o);
        EXPECT_TRUE(r.ok()) << (r.ok() ? "" : r.error().message);
        if (!r.ok()) {
            return { };
        }
        for (const auto& d : r->result.diagnostics) {
            EXPECT_NE(d.severity, Severity::Error) << d.message;
        }
        EXPECT_EQ(r->result.model.title, o.title);
        EXPECT_EQ(r->result.model.description, o.description);
        return std::move(*r);
    }

} // namespace

TEST(ModelHead, ReadsTheTitleAndTheDescription)
{
    auto r = test::parse_clean(R"(model "Shop" description """
  How orders flow.

  From the web to the warehouse.
""" {
  web = container "Web"
}
)");
    EXPECT_EQ(r.model.title, "Shop");
    EXPECT_EQ(r.model.description, "How orders flow.\n\nFrom the web to the warehouse.");
    EXPECT_NE(r.model.elements.find("web"), nullptr);
}

TEST(ModelHead, AModelWithoutAHeadHasNone)
{
    auto r = parse("model {\n  a = container \"A\"\n}\n");
    EXPECT_FALSE(r.model.title);
    EXPECT_FALSE(r.model.description);
    EXPECT_EQ(print(r.model), "model {\n  a = container \"A\"\n}\n");
}

TEST(ModelHead, TheDescriptionAloneNeedsNoTitle)
{
    auto r = test::parse_clean("model description \"What it is\" {\n}\n");
    EXPECT_FALSE(r.model.title);
    EXPECT_EQ(r.model.description, "What it is");
}

TEST(ModelHead, WrittenTwiceTheLastWinsWithAWarning)
{
    auto r = parse(R"(model "One" description "first" {
}
model "Two" description "second" description "third" {
}
)");
    EXPECT_EQ(r.model.title, "Two");
    EXPECT_EQ(r.model.description, "third");
    EXPECT_TRUE(test::errors(r).empty());
    EXPECT_EQ(test::warnings(r),
        (std::vector<std::string> { "The model's title is already set; the last one wins",
            "The model's description is already set; the last one wins",
            "The model's description is already set; the last one wins" }));
}

TEST(ModelHead, AnotherClauseOnTheHeadIsAnError)
{
    // The first error is the head's; the rest of the line is skipped as any statement's is.
    auto first_error = [](std::string_view source) {
        auto errors = test::errors(parse(source));
        return errors.empty() ? std::string() : errors.front();
    };
    EXPECT_EQ(first_error("model \"Shop\" tag \"x\" {\n}\n"),
        "Before its {, the model takes a title and a description only, as model \"Shop\" "
        "description \"…\"; found \"tag\"");
    EXPECT_EQ(first_error("model \"Shop\" \"About\" {\n}\n"),
        "The model has one title; say what it is about with description \"About\"");
    EXPECT_EQ(first_error("model description \"About\" \"Shop\" {\n}\n"),
        "The model's title comes first, as model \"Shop\" description \"…\"");
    // A missing { before the next line says so.
    EXPECT_EQ(first_error("model \"Shop\"\nview v {\n}\n"),
        "Expected { to open the block, found \"view\"");
}

TEST(ModelHead, ABlockInTheModelKeepsItsOwnMessage)
{
    // The rest of the group's line goes with it, its block too, so the model's `}` closes it.
    EXPECT_EQ(test::errors(parse("model {\n  group \"G\" tag \"x\" {\n  }\n}\n")),
        (std::vector<std::string> { "Expected { to open the block, found \"tag\"" }));
}

TEST(ModelHead, ADescriptionBeingTypedKeepsTheModel)
{
    auto r = parse("model description {\n  a = container \"A\"\n}\n");
    EXPECT_FALSE(test::errors(r).empty());
    EXPECT_NE(r.model.elements.find("a"), nullptr);
    EXPECT_FALSE(r.model.description);
}

TEST(ModelHead, PrintsAndReadsBack)
{
    Model m;
    m.title = "Order \"system\"";
    m.description = "Line one\nLine two";
    std::string text = print(m);
    EXPECT_EQ(text.substr(0, text.find('{')),
        "model \"Order \\\"system\\\"\" description \"\"\"\n  Line one\n  Line two\n\"\"\" ");
    auto r = test::parse_clean(text);
    EXPECT_EQ(r.model.title, m.title);
    EXPECT_EQ(r.model.description, m.description);
}

TEST(ModelHead, KeptInJson)
{
    Model m;
    m.title = "Shop";
    m.description = "About the shop";
    auto back = model_from_json(to_json(m));
    ASSERT_TRUE(back.ok());
    EXPECT_EQ(back->title, "Shop");
    EXPECT_EQ(back->description, "About the shop");

    Operation o = op::DescribeModel { "Shop", std::nullopt };
    auto read = operation_from_json(to_json(o));
    ASSERT_TRUE(read.ok());
    EXPECT_EQ(*read, o);
}

TEST(ModelHead, TheOperationsInverseRestoresBoth)
{
    Model m;
    m.title = "Before";
    auto applied = apply_operation(m, op::DescribeModel { "After", "Now described" });
    ASSERT_TRUE(applied.ok());
    EXPECT_EQ(applied->model.title, "After");
    EXPECT_EQ(applied->model.description, "Now described");
    EXPECT_EQ(applied->inverse, Operation(op::DescribeModel { "Before", std::nullopt }));
    auto undone = apply_operation(applied->model, applied->inverse);
    ASSERT_TRUE(undone.ok());
    EXPECT_EQ(undone->model, m);
}

TEST(ModelHead, AddsATitleRightAfterModel)
{
    auto r = describe("model {  // the shop\n  a = container \"A\"\n}\n", "Shop", std::nullopt);
    EXPECT_TRUE(r.minimal);
    EXPECT_EQ(r.source, "model \"Shop\" {  // the shop\n  a = container \"A\"\n}\n");
}

TEST(ModelHead, AddsBothInOrder)
{
    auto r = describe("model {\n}\n", "Shop", "About it");
    EXPECT_TRUE(r.minimal);
    EXPECT_EQ(r.source, "model \"Shop\" description \"About it\" {\n}\n");
}

TEST(ModelHead, AddsADescriptionAfterTheTitle)
{
    auto r = describe("model \"Shop\" {\n}\n", "Shop", "Line one\nLine two");
    EXPECT_TRUE(r.minimal);
    EXPECT_EQ(r.source, "model \"Shop\" description \"\"\"\n  Line one\n  Line two\n\"\"\" {\n}\n");
}

TEST(ModelHead, AddsATitleBeforeADescription)
{
    auto r = describe("model description \"About\" {\n}\n", "Shop", "About");
    EXPECT_TRUE(r.minimal);
    EXPECT_EQ(r.source, "model \"Shop\" description \"About\" {\n}\n");
}

TEST(ModelHead, RewritesOnlyWhatChanged)
{
    const std::string source = "// top\nmodel \"Shop\" description \"Old\" {  // keep\n}\n";
    auto r = describe(source, "Store", "Old");
    EXPECT_EQ(r.source, "// top\nmodel \"Store\" description \"Old\" {  // keep\n}\n");
    r = describe(source, "Shop", "New");
    EXPECT_EQ(r.source, "// top\nmodel \"Shop\" description \"New\" {  // keep\n}\n");
}

TEST(ModelHead, SwapsTheTitleForADescription)
{
    auto r = describe("model \"Shop\" {\n}\n", std::nullopt, "About");
    EXPECT_TRUE(r.minimal);
    EXPECT_EQ(r.source, "model description \"About\" {\n}\n");
}

TEST(ModelHead, RemovesBoth)
{
    auto r = describe("model \"Shop\" description \"Old\" {\n  a = container \"A\"\n}\n",
        std::nullopt, std::nullopt);
    EXPECT_TRUE(r.minimal);
    EXPECT_EQ(r.source, "model {\n  a = container \"A\"\n}\n");
}

TEST(ModelHead, WritesInTheBlockThatGivesThem)
{
    const std::string source = "model {\n  a = container \"A\"\n}\n\nmodel \"Shop\" {\n  b = "
                               "container \"B\"\n}\n";
    auto r = describe(source, "Store", std::nullopt);
    EXPECT_TRUE(r.minimal);
    EXPECT_EQ(r.source,
        "model {\n  a = container \"A\"\n}\n\nmodel \"Store\" {\n  b = container \"B\"\n}\n");
}

TEST(ModelHead, NoModelBlockIsReprinted)
{
    auto r = describe("view v {\n  include *\n}\n", "Shop", std::nullopt);
    EXPECT_FALSE(r.minimal);
    EXPECT_EQ(r.source.substr(0, r.source.find('\n')), "model \"Shop\" {");
}

} // namespace model_head_test
