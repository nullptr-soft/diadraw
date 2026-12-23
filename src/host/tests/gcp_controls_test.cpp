// The editor controls for the gcp library, as every native shell uses them: Google Cloud's products
// and boundaries in Add, after the C4 kinds and grouped by the manifest's categories, with the
// `use` line they need. A product is named after its label as written, as the product's name is.

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/library/builtin.hpp"
#include "document_helpers.hpp"
#include "host/document.hpp"

namespace gcp_controls_test {

using namespace dd;
using namespace dd::host;
using dd::host::test::add_group;
using dd::host::test::add_values;
using dd::host::test::applied;

TEST(GcpControls, AddOffersEveryGcpKindByCategoryAfterTheC4)
{
    auto gcp = add_group("Google Cloud");
    ASSERT_FALSE(gcp.entries.empty());
    EXPECT_TRUE(gcp.together);
    EXPECT_EQ(gcp.previous, "C4");
    EXPECT_EQ(gcp.entries.size(), library::builtin_kind_ids("gcp").size());
    // Each category is one section, in the manifest's order: the products by category, then the
    // generic product, then the boundaries.
    ASSERT_GE(gcp.sections.size(), 3u);
    EXPECT_EQ(gcp.sections.front(), "AI Applications & Agents");
    EXPECT_EQ(gcp.sections[gcp.sections.size() - 2], "Other");
    EXPECT_EQ(gcp.sections.back(), "Boundaries");
    auto values = add_values(gcp);
    EXPECT_NE(std::ranges::find(values, "gcp:bigquery"), values.end());
    ASSERT_GE(values.size(), 7u);
    EXPECT_EQ(std::vector(values.end() - 7, values.end()),
        (std::vector<std::string> { "gcp:cloud", "gcp:project", "gcp:region", "gcp:zone",
            "gcp:subnet", "gcp:instancegroup", "gcp:pod" }));
}

TEST(GcpControls, SearchFindsAProductByItsNameOrCategory)
{
    auto gcp = add_group("Google Cloud");
    auto found = [&](std::string_view query) {
        std::vector<std::string> out;
        for (const auto* c : gcp.entries) {
            if (add_choice_matches(*c, query)) {
                out.push_back(c->value);
            }
        }
        return out;
    };
    EXPECT_EQ(found("bigquery"),
        (std::vector<std::string> { "gcp:bigquery", "gcp:bigqueryfunctions", "gcp:bigqueryomni" }));
    auto networking = found("networking");
    EXPECT_FALSE(networking.empty());
    EXPECT_LT(networking.size(), gcp.entries.size());
    EXPECT_EQ(found("google cloud").size(), gcp.entries.size());
}

TEST(GcpControls, AddingAGcpKindAddsTheUseLineOnceAndKeepsTheProductsName)
{
    const std::string source = "model {\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string created;
    std::string text = applied(doc, source, doc.add("gcp:bigquery", &created));
    EXPECT_EQ(created, "bigquery1");
    const Element* bigquery = doc.session().model().elements.find("bigquery1");
    ASSERT_TRUE(bigquery);
    EXPECT_EQ(bigquery->kind, "gcp:bigquery");
    EXPECT_EQ(bigquery->name, "New BigQuery");
    text = applied(doc, text, doc.add("gcp:cloudrun", &created));
    EXPECT_NE(text.find("  cloudrun1 = gcp:cloudrun \"New Cloud Run\"\n"), std::string::npos)
        << text;
    const auto use = text.find("use \"gcp@^1\"\n");
    ASSERT_NE(use, std::string::npos) << text;
    EXPECT_EQ(use, text.rfind("use \"gcp@")) << text;
}

TEST(GcpControls, EveryGcpKindAddsWithoutAProblem)
{
    for (const auto& id : library::builtin_kind_ids("gcp")) {
        const std::string source = "model {\n}\n";
        Document doc(source, "test.draw");
        doc.refresh();
        std::string created;
        std::string text = applied(doc, source, doc.add("gcp:" + id, &created));
        EXPECT_FALSE(created.empty()) << id;
        EXPECT_TRUE(doc.session().parsed().diagnostics.empty()) << id << "\n" << text;
    }
}

TEST(GcpControls, AProductIsNotPutIntoASelectedBoundary)
{
    const std::string source = "use \"gcp@^1\"\n\nmodel {\n  eu = gcp:region "
                               "\"europe-west1\"\n}\n\nview main {\n  include *\n}\n";
    Document doc(source, "test.draw");
    doc.refresh();
    std::string created;
    applied(doc, source, doc.add("gcp:cloudrun", &created, { { "eu" }, { } }));
    const Element* run = doc.session().model().elements.find(created);
    ASSERT_TRUE(run);
    EXPECT_FALSE(run->parent);
}

} // namespace gcp_controls_test
