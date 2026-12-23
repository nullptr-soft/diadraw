// The editor controls for the aws library, as every native shell uses them: AWS's groups, services
// and resources in Add, after the Google Cloud kinds, with the `use` line they need. The groups
// come first, then the services by category, each followed by its resources.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/library/builtin.hpp"
#include "document_helpers.hpp"
#include "host/document.hpp"

namespace aws_controls_test {

using namespace dd;
using namespace dd::host;
using dd::host::test::add_group;
using dd::host::test::add_values;
using dd::host::test::applied;

namespace {

    std::ptrdiff_t position(const std::vector<std::string>& values, std::string_view value)
    {
        return std::ranges::find(values, value) - values.begin();
    }

} // namespace

TEST(AwsControls, AddOffersEveryAwsKindGroupsFirstAfterGoogleCloud)
{
    auto aws = add_group("AWS");
    ASSERT_FALSE(aws.entries.empty());
    EXPECT_TRUE(aws.together);
    EXPECT_EQ(aws.previous, "Google Cloud");
    EXPECT_EQ(aws.entries.size(), library::builtin_kind_ids("aws").size());
    ASSERT_GE(aws.sections.size(), 3u);
    EXPECT_EQ(aws.sections.front(), "Groups");
    EXPECT_EQ(aws.sections[1], "Analytics");
    EXPECT_EQ(aws.sections.back(), "Other");
    // Each section once: the kinds of a category come together.
    auto sections = aws.sections;
    std::ranges::sort(sections);
    EXPECT_EQ(std::ranges::adjacent_find(sections), sections.end());
    auto values = add_values(aws);
    EXPECT_EQ(values.front(), "aws:cloud");
    EXPECT_EQ(values.back(), "aws:service");
}

TEST(AwsControls, AServicesResourcesComeRightAfterIt)
{
    auto values = add_values(add_group("AWS"));
    const auto s3 = position(values, "aws:s3");
    ASSERT_LT(s3, std::ssize(values));
    // S3's resources follow S3, with nothing but S3's between them.
    constexpr std::string_view kNotS3[]
        = { "aws:s3glacier", "aws:s3glacierarchive", "aws:s3glaciervault", "aws:s3onoutposts" };
    for (std::string_view r :
        { "aws:s3bucket", "aws:s3objectlock", "aws:s3standard", "aws:s3vectors" }) {
        const auto at = position(values, r);
        EXPECT_GT(at, s3) << r;
        for (auto i = s3 + 1; i < at; ++i) {
            EXPECT_TRUE(values[i].starts_with("aws:s3")
                && std::ranges::find(kNotS3, values[i]) == std::ranges::end(kNotS3))
                << r << " after " << values[i];
        }
    }
    const auto lambda = position(values, "aws:lambda");
    ASSERT_LT(lambda + 1, std::ssize(values));
    EXPECT_TRUE(values[lambda + 1].starts_with("aws:lambda")) << values[lambda + 1];
}

TEST(AwsControls, SearchFindsAServiceByItsNameIdOrCategory)
{
    auto aws = add_group("AWS");
    auto found = [&](std::string_view query) {
        std::vector<std::string> out;
        for (const auto* c : aws.entries) {
            if (add_choice_matches(*c, query)) {
                out.push_back(c->value);
            }
        }
        return out;
    };
    auto dynamo = found("dynamodb");
    EXPECT_NE(std::ranges::find(dynamo, "aws:dynamodb"), dynamo.end());
    // DynamoDB and its resources, which follow it.
    for (const auto& v : dynamo) {
        EXPECT_TRUE(v.starts_with("aws:dynamodb")) << v;
    }
    auto storage = found("storage");
    EXPECT_NE(std::ranges::find(storage, "aws:s3bucket"), storage.end());
    EXPECT_LT(storage.size(), aws.entries.size());
    // By the label alone: no id holds "simple storage".
    auto s3 = found("simple storage");
    EXPECT_NE(std::ranges::find(s3, "aws:s3"), s3.end());
    EXPECT_NE(std::ranges::find(s3, "aws:s3bucket"), s3.end());
    // By the group's name, as every entry's heading starts with it.
    EXPECT_EQ(found("AWS ·").size(), aws.entries.size());
}

TEST(AwsControls, AddingAnAwsKindAddsTheUseLineOnceAndNamesItAfterTheService)
{
    const std::string source = "model {\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string created;
    std::string text = applied(doc, source, doc.add("aws:dynamodb", &created));
    EXPECT_EQ(created, "dynamodb1");
    const Element* dynamo = doc.session().model().elements.find("dynamodb1");
    ASSERT_TRUE(dynamo);
    EXPECT_EQ(dynamo->kind, "aws:dynamodb");
    EXPECT_EQ(dynamo->name, "New Amazon DynamoDB");
    text = applied(doc, text, doc.add("aws:vpc", &created));
    text = applied(doc, text, doc.add("aws:region", &created));
    EXPECT_NE(text.find("  region1 = aws:region \"New region\"\n"), std::string::npos) << text;
    const auto use = text.find("use \"aws@^1\"\n");
    ASSERT_NE(use, std::string::npos) << text;
    EXPECT_EQ(use, text.rfind("use \"aws@")) << text;
}

TEST(AwsControls, EveryAwsKindAddsWithoutAProblem)
{
    for (const auto& id : library::builtin_kind_ids("aws")) {
        const std::string source = "model {\n}\n";
        Document doc(source, "test.draw");
        doc.refresh();
        std::string created;
        std::string text = applied(doc, source, doc.add("aws:" + id, &created));
        EXPECT_FALSE(created.empty()) << id;
        EXPECT_TRUE(doc.session().parsed().diagnostics.empty()) << id << "\n" << text;
    }
}

TEST(AwsControls, AServiceIsNotPutIntoASelectedGroup)
{
    const std::string source = "use \"aws@^1\"\n\nmodel {\n  eu = aws:region "
                               "\"eu-west-1\"\n}\n\nview main {\n  include *\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string created;
    applied(doc, source, doc.add("aws:lambda", &created, { { "eu" }, { } }));
    const Element* lambda = doc.session().model().elements.find(created);
    ASSERT_TRUE(lambda);
    EXPECT_FALSE(lambda->parent);
}

} // namespace aws_controls_test
