// The aws library: AWS's services and resources as kinds built on the built-in kinds and drawn with
// AWS's icons, aws:service with its category, the group kinds with their corner icons, the amazon
// theme, and the licence exception that lets the library ship.

#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace aws_kinds_test {

using namespace dd;

namespace {

    library::LibrarySet aws_set() { return test::builtin_set("aws", "aws"); }

    /// The parse's diagnostics, then the references the aws library does not know.
    std::vector<std::string> messages_in(const std::string& source)
    {
        auto r = dsl::parse(source);
        std::vector<std::string> out;
        for (const auto& d : r.diagnostics) {
            out.push_back(d.message);
        }
        // What a host adds: less what the text already says (a built-in library's kinds).
        for (const auto& u : library::LibraryCheck(r.model, aws_set()).unknown_references()) {
            if (!dsl::reported_by_parse(r, u)) {
                out.push_back((u.error ? "E " : "W ") + u.element + ": " + u.message());
            }
        }
        return out;
    }

    /// One view drawn as a host draws it, with the aws library's art and themes.
    std::string render_themed(const Model& model, std::string_view view_id)
    {
        return test::render_with_libraries(model, view_id, aws_set().theme_resolver());
    }

    constexpr const char* kShop = R"(use "aws@^1"

model {
  cloud = aws:cloud "AWS Cloud" {
    eu = aws:region "eu-west-1" {
      vpc = aws:vpc "Shop" {
        az = aws:availabilityzone "eu-west-1a" {
          web = aws:ec2instance "Storefront"
          db = aws:rds "Orders" classifier "MySQL 8"
        }
      }
      orders = aws:sqs "orders"
      fn = aws:lambda "Fulfilment"
      other = aws:service "Batch thing" category compute
    }
  }
  users = person "Customers"
  users -> cloud.eu.vpc.az.web
  cloud.eu.vpc.az.web -> cloud.eu.vpc.az.db
  cloud.eu.vpc.az.web -> cloud.eu.orders "order placed"
  cloud.eu.orders -> cloud.eu.fn
}

style users { shape aws:users }

view shop {
  include **
  theme aws:amazon
}
)";

} // namespace

TEST(AwsKinds, TheLibraryIsBuiltInAndAllowedToShip)
{
    const Json* bundle = library::builtin_bundle("aws");
    ASSERT_NE(bundle, nullptr);
    EXPECT_EQ(library::check_license(*bundle).status, library::LicenseStatus::Allowed);
    // The exception is the built-in library's alone: its name, AWS's page and no extra terms.
    auto check = [](const std::string& name, const std::string& license, const std::string& url,
                     const std::string& extra = "") {
        const std::string manifest = R"({"name":")" + name + R"(","license":")" + license + R"(",)"
            + extra + R"("source":{"kind":"other","url":")" + url + R"("}})";
        return library::check_license(*Json::parse(manifest)).status;
    };
    constexpr const char* kAws = "LicenseRef-AWS-Architecture-Icons";
    constexpr const char* kPage = "https://aws.amazon.com/architecture/icons/";
    EXPECT_EQ(check("aws", kAws, kPage), library::LicenseStatus::Allowed);
    EXPECT_EQ(check("aws", kAws, kPage, R"("licenseNotes":" ",)"), library::LicenseStatus::Allowed);
    EXPECT_EQ(check("icons", kAws, kPage), library::LicenseStatus::Unknown);
    EXPECT_EQ(check("aws", kAws, kPage, R"("licenseNotes":"x",)"), library::LicenseStatus::Unknown);
    EXPECT_EQ(check("aws", kAws, "https://example.com/"), library::LicenseStatus::Unknown);
    // Each vendor's licence is its own library's: not Google's for aws, nor AWS's for gcp.
    EXPECT_EQ(check("aws", "LicenseRef-Google-Cloud-Icons", "https://cloud.google.com/icons"),
        library::LicenseStatus::Unknown);
    EXPECT_EQ(check("gcp", kAws, kPage), library::LicenseStatus::Unknown);
    EXPECT_EQ(check("gcp", "LicenseRef-Google-Cloud-Icons", "https://cloud.google.com/icons"),
        library::LicenseStatus::Allowed);
}

TEST(AwsKinds, ServicesResourcesGroupsAndTheOtherServiceAreKinds)
{
    const auto set = aws_set();
    for (const char* kind :
        { "aws:lambda", "aws:s3", "aws:s3glacier", "aws:dynamodb", "aws:sqs", "aws:sns", "aws:eks",
            "aws:ecs", "aws:iam", "aws:vpc", "aws:apigateway", "aws:cloudfront", "aws:ec2instance",
            "aws:s3bucket", "aws:lambdafunction", "aws:iamrole", "aws:auroramysqlinstance",
            "aws:iotthingfreertosdevice", "aws:cloudmapresource", "aws:service", "aws:cloud",
            "aws:region", "aws:availabilityzone", "aws:publicsubnet", "aws:privatesubnet",
            "aws:securitygroup", "aws:autoscalinggroup" }) {
        EXPECT_TRUE(set.has_kind(kind)) << kind;
    }
    EXPECT_EQ(library::builtin_kind_ids("aws").size(), 302U + 445U + 1U + 13U);
    // Another look of a thing that is a kind already is a shape, not a kind.
    for (const char* look : { "aws:internetalt1", "aws:aurorainstancealternate", "aws:database",
             "aws:cloud9resource", "aws:user", "aws:users", "aws:authenticateduser",
             "aws:iotlambdafunction", "aws:cloudplain", "aws:genericgroup" }) {
        EXPECT_FALSE(set.has_kind(look)) << look;
    }
    const auto facts = set.kind_facts("aws:service");
    ASSERT_EQ(facts.size(), 1U);
    EXPECT_EQ(facts[0].name, "category");
    const auto shop = messages_in(kShop);
    EXPECT_TRUE(shop.empty()) << testing::PrintToString(shop);
}

TEST(AwsKinds, ServicesAndResourcesAreTheBuiltInKindTheyAre)
{
    auto r = dsl::parse(R"(use "aws@^1"
model {
  db = aws:dynamodb "Orders"
  bucket = aws:s3bucket "Files"
  aurora = aws:aurorainstance "Aurora"
  topic = aws:sqs "orders"
  fn = aws:lambda "Web"
  vm = aws:ec2instance "VM"
  cf = aws:cloudfront "CDN"
  who = person "Customers"
  gg = aws:iotgreengrasscomponent "Edge app"
}
view data { include database }
view queues { include queue }
view runs { include container }
view rest { include component }
view people { include person }
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    const auto bases = library::builtin_kind_bases(r.model.libraries);
    auto ids = [&](const char* view) {
        std::vector<std::string> out;
        for (const auto& e : test::ok(resolve_view(r.model, view, bases)).elements) {
            out.push_back(e.id);
        }
        return out;
    };
    EXPECT_EQ(ids("data"), (std::vector<std::string> { "db", "bucket", "aurora" }));
    EXPECT_EQ(ids("queues"), (std::vector<std::string> { "topic" }));
    EXPECT_EQ(ids("runs"), (std::vector<std::string> { "fn", "vm", "gg" }));
    EXPECT_EQ(ids("rest"), (std::vector<std::string> { "cf" }));
    EXPECT_EQ(ids("people"), (std::vector<std::string> { "who" }));
}

TEST(AwsKinds, AServiceDrawsItsIconAndAnotherServiceItsCategorys)
{
    auto r = dsl::parse(kShop);
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    const std::string svg = test::render_with_libraries(r.model, "shop");
    // Lambda: a glyph on Compute's orange tile, its name underneath.
    const std::string fn = test::item_svg(svg, "dd-node", "cloud.eu.fn");
    EXPECT_TRUE(test::contains(fn, "viewBox=\"0 0 80 80\"")) << fn;
    EXPECT_TRUE(test::contains(fn, "#ED7100")) << fn;
    EXPECT_TRUE(test::contains(svg, ">Fulfilment</text>")) << svg;
    // The service under the name (kindLabel), before the classifier.
    EXPECT_TRUE(test::contains(svg, "[AWS Lambda]")) << svg;
    EXPECT_TRUE(test::contains(svg, "[Amazon RDS: MySQL 8]")) << svg;
    // An EC2 instance draws its resource icon, and aws:service its category's: Compute's.
    const std::string web = test::item_svg(svg, "dd-node", "cloud.eu.vpc.az.web");
    EXPECT_TRUE(test::contains(web, "viewBox=\"0 0 48 48\"")) << web;
    const std::string other = test::item_svg(svg, "dd-node", "cloud.eu.other");
    EXPECT_TRUE(test::contains(other, "viewBox=\"0 0 90 90\"")) << other;
}

TEST(AwsKinds, AServiceWithNoCategoryIsAPlainTileWithItsNameUnderneath)
{
    auto r = dsl::parse(
        "use \"aws@^1\"\nmodel {\n  x = aws:service \"New thing\"\n}\nview v {\n  include *\n}\n");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    const std::string x = test::item_svg(test::render_with_libraries(r.model, "v"), "dd-node", "x");
    EXPECT_TRUE(test::contains(x, "fill=\"#7D8998\"")) << x;
    EXPECT_TRUE(test::contains(test::render_with_libraries(r.model, "v"), ">New thing</text>"));
}

TEST(AwsKinds, GroupsAreOutlinedInTheirColourWithTheirIconInTheCorner)
{
    auto r = dsl::parse(kShop);
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    const std::string svg = test::render_with_libraries(r.model, "shop");
    // A Region: a dashed teal outline, its flag in the corner, square corners, its name after it.
    const std::string eu = test::item_svg(svg, "dd-node", "cloud.eu");
    EXPECT_TRUE(test::contains(eu, "stroke=\"#00A4A6\"")) << eu;
    EXPECT_TRUE(test::contains(eu, "stroke-dasharray")) << eu;
    EXPECT_TRUE(test::contains(eu, "rx=\"0\"")) << eu;
    EXPECT_TRUE(test::contains(eu, "viewBox=\"0 0 40 40\"")) << eu;
    EXPECT_TRUE(test::contains(svg, ">eu-west-1</text>")) << svg;
    // The AWS Cloud: a solid outline. An Availability Zone has no icon, and square corners too.
    const std::string cloud = test::item_svg(svg, "dd-node", "cloud");
    EXPECT_TRUE(test::contains(cloud, "stroke=\"#232F3E\"")) << cloud;
    EXPECT_FALSE(test::contains(cloud.substr(0, cloud.find("<svg")), "stroke-dasharray")) << cloud;
    const std::string az = test::item_svg(svg, "dd-node", "cloud.eu.vpc.az");
    EXPECT_TRUE(test::contains(az, "rx=\"0\"")) << az;
    EXPECT_FALSE(test::contains(az, "<svg")) << az;
    // A VPC with children: the group's purple outline, its service icon in the corner, titled with
    // the service.
    const std::string vpc = test::item_svg(svg, "dd-node", "cloud.eu.vpc");
    EXPECT_TRUE(test::contains(vpc, "stroke=\"#8C4FFF\"")) << vpc;
    EXPECT_TRUE(test::contains(vpc, "viewBox=\"0 0 80 80\"")) << vpc;
    EXPECT_TRUE(test::contains(svg, ">Shop [Amazon Virtual Private Cloud]</text>")) << svg;
}

TEST(AwsKinds, TheAmazonThemeDrawsLinesInSquidInk)
{
    const auto set = aws_set();
    EXPECT_EQ(set.theme_refs(), (std::vector<std::string> { "aws:amazon" }));
    auto t = resolve_theme("aws:amazon", { }, set.theme_resolver());
    ASSERT_TRUE(t);
    EXPECT_EQ(t->edge, "#232F3E");
}

TEST(AwsKinds, AnUnknownCategoryIsReported)
{
    const auto m
        = messages_in("use \"aws@^1\"\nmodel {\n  x = aws:service \"X\" category computing\n}\n");
    ASSERT_EQ(m.size(), 1U) << testing::PrintToString(m);
    EXPECT_TRUE(test::contains(m[0], "computing")) << m[0];
    EXPECT_TRUE(test::contains(m[0], "compute")) << m[0];
}

TEST(AwsKinds, RoundedDecidesAGroupsCorners)
{
    auto r = dsl::parse(R"(use "aws@^1"
model {
  eu = aws:region "eu" {
    az = aws:availabilityzone "a" {
      x = aws:lambda "X"
    }
  }
  g = group "Mine" {
    y = aws:lambda "Y"
  }
}
style aws:region { rounded true }
view v {
  include **
  theme aws:amazon
}
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    const std::string svg = render_themed(r.model, "v");
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "eu"), "rx=\"8\"")) << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "eu.az"), "rx=\"0\"")) << svg;
    // Any other group, in the amazon theme: AWS's generic group, grey, dashed and square.
    const std::string g = test::item_svg(svg, "dd-node", "g");
    EXPECT_TRUE(test::contains(g, "stroke=\"#7D8998\"")) << g;
    EXPECT_TRUE(test::contains(g, "stroke-dasharray")) << g;
    EXPECT_TRUE(test::contains(g, "rx=\"0\"")) << g;
}

TEST(AwsKinds, TheCornerIconMovesWithTheNameWhenChildrenCoverTheCorner)
{
    // A child over the name and the icon, then one over the icon alone.
    for (const char* pin : { "5, 5 size 48, 48", "2, 2 size 22, 22" }) {
        auto r = dsl::parse(std::string(R"(use "aws@^1"
model {
  eu = aws:region "eu-west-1" {
    a = aws:lambda "A"
    b = aws:lambda "B"
  }
}
view v {
  include **
  layout fixed
  pin eu at 0, 0 size 400, 200
  pin eu.a at )")
            + pin + R"(
  pin eu.b at 220, 5 size 48, 48
}
)");
        ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
        const std::string svg = test::render_with_libraries(r.model, "v");
        const std::string eu = test::item_svg(svg, "dd-node", "eu");
        // Not at the covered corner: in the gap after A, with the name 30 to its right.
        EXPECT_FALSE(test::contains(eu, "<svg x=\"0\" y=\"0\"")) << pin << "\n" << eu;
        const auto icon_x = eu.find("<svg x=\"");
        ASSERT_NE(icon_x, std::string::npos) << pin << "\n" << eu;
        double x = 0;
        const char* from = eu.data() + icon_x + 8;
        ASSERT_EQ(from_chars_double(from, eu.data() + eu.size(), x).ec, std::errc { }) << eu;
        EXPECT_GT(x, 20) << pin;
        // The name follows the icon, before the first child's group (item_svg stops inside the
        // icon).
        const std::string rest = svg.substr(svg.find(eu) + icon_x);
        const std::string name_at = "x=\"" + coordinate_string(x + 30) + "\"";
        EXPECT_TRUE(
            test::contains(rest.substr(0, rest.find("<g class=\"dd-node\"")), name_at + " y="))
            << pin;
    }
}

TEST(AwsKinds, AnotherLookIsAShapeAStyleBlockPicks)
{
    const auto set = aws_set();
    for (const char* look : { "aws:internetalt1", "aws:aurorainstancealternate", "aws:database",
             "aws:cloud9resource", "aws:user", "aws:iotlambdafunction" }) {
        EXPECT_TRUE(set.has(look)) << look;
    }
    auto r = dsl::parse(R"(use "aws@^1"
model {
  db = aws:aurorainstance "Orders"
}
style db { shape aws:aurorainstancealternate }
view v {
  include **
}
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    const auto refs = test::unknown_reference_lines(r.model, set);
    EXPECT_TRUE(refs.empty()) << testing::PrintToString(refs);
    const std::string with
        = test::item_svg(test::render_with_libraries(r.model, "v"), "dd-node", "db");
    r.model.styles.clear();
    const std::string without
        = test::item_svg(test::render_with_libraries(r.model, "v"), "dd-node", "db");
    // The alternate's own art, not Aurora's instance icon.
    const std::string art = "M34.25,25.97 C34.01,26.21";
    EXPECT_TRUE(test::contains(with, art)) << with;
    EXPECT_FALSE(test::contains(without, art)) << without;
}

TEST(AwsKinds, AShapeWrittenAsAKindIsReportedAsAShape)
{
    const auto m = messages_in("use \"aws@^1\"\nmodel {\n  i = aws:internetalt1 \"Web\"\n}\n");
    ASSERT_EQ(m.size(), 1U) << testing::PrintToString(m);
    EXPECT_TRUE(test::contains(m[0], "is a shape, not a kind")) << m[0];
    EXPECT_TRUE(test::contains(m[0], "style i { shape aws:internetalt1 }")) << m[0];
    // A declared kind built on one is told to take it as its shape.
    const auto k = messages_in("use \"aws@^1\"\nkind web = aws:internetalt1 {\n}\nmodel {\n}\n");
    ASSERT_EQ(k.size(), 1U) << testing::PrintToString(k);
    EXPECT_TRUE(test::contains(k[0], "kind web = <the kind it draws> { shape aws:internetalt1 }"))
        << k[0];
}

TEST(AwsKinds, AStyleBlocksShapeTakesTheCornerIconAway)
{
    auto r = dsl::parse(R"(use "aws@^1"
model {
  eu = aws:region "eu" {
    x = aws:lambda "X"
  }
}
style aws:region { shape hexagon }
view v {
  include **
}
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics[0].message;
    const std::string eu
        = test::item_svg(test::render_with_libraries(r.model, "v"), "dd-node", "eu");
    EXPECT_FALSE(test::contains(eu, "viewBox=\"0 0 40 40\"")) << eu;
}

} // namespace aws_kinds_test
