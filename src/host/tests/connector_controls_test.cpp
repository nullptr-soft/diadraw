// The editor controls for connectors: Draw as Connectors… and Draw as Line on the line selected
// in the current view.

#include <gtest/gtest.h>

#include <optional>
#include <string>

#include "diadraw/dsl/patch.hpp"
#include "host/document.hpp"

namespace connector_controls_test {

using namespace dd;
using namespace dd::host;

namespace {

    const char* const kSource = R"(model {
  a = process "A"
  b = process "B"
  a -> b
}

view v {
  include *
}
)";

} // namespace

TEST(ConnectorControls, DrawAsConnectorsTrimsTheLabelAndSuggestsAFreeOne)
{
    Document doc(kSource, "test.draw");
    doc.refresh();
    doc.choose_view("v");
    EXPECT_EQ(doc.suggested_connector_label("a->b"), "A");
    auto change = doc.set_connector("a->b", "  P1 ");
    ASSERT_TRUE(change && *change) << (change ? "" : change.error().message);
    EXPECT_NE(doc.text().find("  connector \"P1\" a -> b\n}"), std::string::npos) << doc.text();
    EXPECT_EQ(doc.connector_label("a->b"), "P1");
    EXPECT_EQ(doc.suggested_connector_label("a->b"), "P1"); // the one it has
}

TEST(ConnectorControls, ALabelOfSpacesIsRefused)
{
    Document doc(kSource, "test.draw");
    doc.refresh();
    doc.choose_view("v");
    EXPECT_FALSE(doc.set_connector("a->b", "   "));
    EXPECT_EQ(doc.text(), kSource);
}

TEST(ConnectorControls, DrawAsLineSaysWhenTheLineIsOneAlready)
{
    Document doc(kSource, "test.draw");
    doc.refresh();
    doc.choose_view("v");
    auto refused = doc.set_connector("a->b", std::nullopt);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.error().message.find("no connectors in this view"), std::string::npos);
    ASSERT_TRUE(doc.set_connector("a->b", "A"));
    auto back = doc.set_connector("a->b", std::nullopt);
    ASSERT_TRUE(back && *back);
    EXPECT_EQ(doc.text(), kSource);
}

TEST(ConnectorControls, TheSelectedLineIsOneLineAndNothingElse)
{
    EXPECT_EQ(selected_line({ { }, { "a->b" } }), "a->b");
    EXPECT_EQ(selected_line({ { "a" }, { "a->b" } }), std::nullopt);
    EXPECT_EQ(selected_line({ { }, { "a->b", "b->a" } }), std::nullopt);
    EXPECT_EQ(selected_line({ }), std::nullopt);
}

TEST(ConnectorControls, ConnectorsNeedAView)
{
    Document doc(kSource, "test.draw");
    doc.refresh();
    doc.choose_view("");
    EXPECT_FALSE(doc.set_connector("a->b", "A"));
    EXPECT_EQ(doc.text(), kSource);
}

} // namespace connector_controls_test
