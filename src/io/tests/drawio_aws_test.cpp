// draw.io's AWS shapes and groups read as the aws kinds (drawio_aws), and written back as
// draw.io's aws4 icons and AWS's groups.

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "../src/drawio_aws.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/model/views.hpp"
#include "drawio_test_helpers.hpp"
#include "helpers.hpp"

namespace drawio_aws_test {

using namespace dd;
using namespace dd::io;
namespace aws = dd::io::drawio_aws;

using namespace dd::test::drawio_pages;

namespace {

    /// A service's resource icon, as draw.io's aws4 palette draws one.
    std::string service(const std::string& id, const std::string& label, const std::string& icon,
        double x, double y, const std::string& parent = "1")
    {
        return vertex(id, label,
            "sketch=0;outlineConnect=0;fontColor=#232F3E;fillColor=#ED7100;strokeColor=#ffffff;"
            "dashed=0;"
            "verticalLabelPosition=bottom;verticalAlign=top;align=center;html=1;fontSize=12;"
            "fontStyle=0;"
            "aspect=fixed;shape=mxgraph.aws4.resourceIcon;resIcon=mxgraph.aws4."
                + icon + ";",
            x, y, 78, 78, parent);
    }

    /// A plain resource shape of draw.io's aws4 palette.
    std::string resource(const std::string& id, const std::string& label, const std::string& shape,
        double x, double y, const std::string& parent = "1")
    {
        return vertex(id, label,
            "sketch=0;outlineConnect=0;fontColor=#232F3E;gradientColor=none;fillColor=#7AA116;"
            "strokeColor=none;"
            "dashed=0;verticalLabelPosition=bottom;verticalAlign=top;align=center;html=1;fontSize="
            "12;"
            "aspect=fixed;pointerEvents=1;shape=mxgraph.aws4."
                + shape + ";",
            x, y, 48, 48, parent);
    }

    /// One of draw.io's aws4 groups, by its icon.
    std::string group(const std::string& id, const std::string& label, const std::string& icon,
        const std::string& colours, double x, double y, double w, double h,
        const std::string& parent = "1")
    {
        return vertex(id, label,
            "points=[[0,0],[1,1]];outlineConnect=0;gradientColor=none;html=1;whiteSpace=wrap;"
            "fontSize=12;"
            "container=1;pointerEvents=0;collapsible=0;recursiveResize=0;shape=mxgraph.aws4.group;"
            "grIcon="
            "mxgraph.aws4."
                + icon + ";" + colours + "verticalAlign=top;align=left;spacingLeft=30;",
            x, y, w, h, parent);
    }

    /// An icon of draw.io's AWS palette, away from the rest: it makes a page AWS's.
    std::string aws_icon() { return service("ai", "", "lambda", 3000, 3000); }

    aws::Page read(const std::vector<Raw>& raws)
    {
        return read_raw(raws, [](const auto& v) { return aws::read_page(v); });
    }

} // namespace

TEST(DrawioAws, ReadsTheIconsOfEachPalette)
{
    ImportResult r = import_drawio(
        page(service("fn", "Checkout", "lambda", 0, 0) + service("s3", "", "s3", 100, 0)
            + service("q", "Orders&lt;br&gt;Amazon SQS", "sqs", 200, 0)
            + vertex("p", "Old", "shape=mxgraph.aws4.productIcon;prIcon=mxgraph.aws4.dynamodb;",
                300, 0, 80, 100)
            + resource("b", "Invoices", "bucket", 400, 0)
            + resource("lf", "Lambda Function", "lambda_function", 500, 0)
            + resource("u", "Customers", "users", 600, 0)
            + resource("alt", "Primary", "rds_mysql_instance_alt", 700, 0)
            + vertex("l3", "Legacy", "shape=mxgraph.aws3.lambda;", 800, 0, 50, 50)
            + service("cat", "Billing&lt;br&gt;Amazon Fancy", "compute", 900, 0)
            + service("catk", "Amazon EKS", "containers", 1000, 0)
            + resource("unk", "Something", "no_such_shape", 1100, 0)));
    const Model drawn = test::as_drawn(r.model);
    const Element* fn = cell(drawn, "fn");
    ASSERT_NE(fn, nullptr);
    EXPECT_EQ(fn->kind, "aws:lambda");
    EXPECT_EQ(fn->name, "Checkout");
    EXPECT_FALSE(fn->properties.find("drawio.style")); // the kind draws AWS's icon
    EXPECT_EQ(cell(drawn, "s3")->kind, "aws:s3");
    EXPECT_EQ(cell(drawn, "s3")->name, "");
    // A last line that names the kind is the kind, not the name.
    EXPECT_EQ(cell(drawn, "q")->kind, "aws:sqs");
    EXPECT_EQ(cell(drawn, "q")->name, "Orders");
    EXPECT_EQ(cell(drawn, "p")->kind, "aws:dynamodb");
    EXPECT_EQ(cell(drawn, "b")->kind, "aws:s3bucket");
    EXPECT_EQ(cell(drawn, "b")->name, "Invoices");
    // A label that is the kind's own names nothing.
    EXPECT_EQ(cell(drawn, "lf")->kind, "aws:lambdafunction");
    EXPECT_EQ(cell(drawn, "lf")->name, "");
    // Another look of a kind is the kind, drawn with the library's shape.
    EXPECT_EQ(cell(drawn, "u")->kind, "person");
    EXPECT_EQ(cell(drawn, "u")->shape, std::optional<std::string>("aws:users"));
    EXPECT_EQ(cell(drawn, "alt")->kind, "aws:auroramysqlinstance");
    EXPECT_EQ(
        cell(drawn, "alt")->shape, std::optional<std::string>("aws:auroramysqlinstancealternate"));
    EXPECT_EQ(cell(drawn, "l3")->kind, "aws:lambda");
    // A category icon: the kind its label names, else aws:service of the category.
    const Element* cat = cell(drawn, "cat");
    EXPECT_EQ(cat->kind, "aws:service");
    EXPECT_EQ(cat->name, "Billing");
    EXPECT_EQ(cat->classifiers, (std::vector<std::string> { "Amazon Fancy" }));
    EXPECT_EQ(fact(*cat, "category"), std::optional<std::string>("compute"));
    EXPECT_EQ(cell(drawn, "catk")->kind, "aws:eks");
    // A shape the table does not know stays draw.io's.
    EXPECT_FALSE(cell(drawn, "unk")->kind.starts_with("aws:"));
}

TEST(DrawioAws, ReadsGroupsAndTheBoxesDrawnInside)
{
    // draw.io's AWS Cloud, Region and VPC groups hold their children; its Availability Zone and
    // security group are plain boxes drawn over the boxes beside them.
    ImportResult r = import_drawio(page(
        group("cloud", "AWS Cloud", "group_aws_cloud_alt",
            "strokeColor=#232F3E;fillColor=none;dashed=0;", 0, 0, 1000, 700)
        + group("region", "us-east-1", "group_region",
            "strokeColor=#00A4A6;fillColor=none;dashed=1;", 20, 40, 900, 600, "cloud")
        + group("vpc", "Shop", "group_vpc2", "strokeColor=#8C4FFF;fillColor=none;dashed=0;", 20, 40,
            800, 500, "region")
        + vertex("az", "Availability Zone 1",
            "fillColor=none;strokeColor=#147EBA;dashed=1;verticalAlign=top;fontStyle=0;fontColor=#"
            "147EBA;html=1;",
            20, 40, 350, 400, "vpc")
        + group("pub", "Public subnet", "group_security_group",
            "grStroke=0;strokeColor=#7AA116;fillColor=#F2F6E8;dashed=0;", 40, 80, 300, 300, "vpc")
        + group("priv", "Private subnet", "group_security_group",
            "grStroke=0;strokeColor=#00A4A6;fillColor=#E6F6F7;dashed=0;", 400, 80, 300, 300, "vpc")
        + vertex("sg", "Web tier",
            "fillColor=none;strokeColor=#DD3522;verticalAlign=top;fontColor=#DD3522;html=1;", 420,
            100, 200, 200, "vpc")
        + service("ec2", "Web", "ec2", 450, 150, "vpc")
        + vertex(
            "box", "Plain", "fillColor=none;strokeColor=#5A6C86;dashed=1;html=1;", 0, 800, 100, 100)
        + vertex("gg", "Workers", "fillColor=none;strokeColor=#5A6C86;dashed=1;html=1;", 200, 800,
            300, 200)
        + resource("w", "Worker", "lambda_function", 220, 850)));
    EXPECT_EQ(cell(r.model, "cloud")->kind, "aws:cloud");
    EXPECT_FALSE(cell(r.model, "cloud")->properties.find("drawio.style")); // drawn as AWS's group
    EXPECT_EQ(cell(r.model, "region")->kind, "aws:region");
    EXPECT_EQ(cell(r.model, "vpc")->kind, "aws:vpc");
    EXPECT_EQ(cell(r.model, "vpc")->name, "Shop");
    EXPECT_EQ(cell(r.model, "az")->kind, "aws:availabilityzone");
    EXPECT_EQ(cell(r.model, "pub")->kind, "aws:publicsubnet");
    EXPECT_EQ(cell(r.model, "priv")->kind, "aws:privatesubnet");
    EXPECT_EQ(cell(r.model, "sg")->kind, "aws:securitygroup");
    // Inside the security group's outline, which is inside the private subnet's.
    EXPECT_EQ(cell(r.model, "ec2")->parent, std::optional<ElementId>(cell(r.model, "sg")->id));
    EXPECT_EQ(cell(r.model, "sg")->parent, std::optional<ElementId>(cell(r.model, "priv")->id));
    // The public subnet is drawn inside the Availability Zone.
    EXPECT_EQ(cell(r.model, "pub")->parent, std::optional<ElementId>(cell(r.model, "az")->id));
    // A generic group's box is a group only when it holds something.
    EXPECT_NE(cell(r.model, "box")->kind, "group");
    EXPECT_EQ(cell(r.model, "gg")->kind, "group");
    EXPECT_TRUE(cell(r.model, "gg")->properties.find("drawio.style")); // it keeps draw.io's look
    EXPECT_EQ(cell(r.model, "w")->parent, std::optional<ElementId>(cell(r.model, "gg")->id));
}

TEST(DrawioAws, WritesIconsThatReadBack)
{
    ImportResult r = import_drawio(page(service("fn", "Checkout", "lambda", 0, 0)
        + service("s3", "", "s3", 100, 0) + resource("b", "Invoices", "bucket", 200, 0)
        + resource("u", "Customers", "users", 300, 0)
        + service("cat", "Billing&lt;br&gt;Amazon Fancy", "compute", 400, 0)
        + resource("alt", "Primary", "rds_mysql_instance_alt", 500, 0)));
    // A description goes between the name and the kind; a kind with no draw.io shape of its own
    // goes as its category's icon, labelled with the kind.
    {
        Element q = *cell(r.model, "fn");
        q.description = "FIFO";
        r.model.elements.set(q.id, q);
    }
    const std::string drawio = exported_drawio(r.model);
    EXPECT_NE(drawio.find("shape=mxgraph.aws4.resourceIcon;resIcon=mxgraph.aws4.lambda;"),
        std::string::npos)
        << drawio;
    EXPECT_NE(drawio.find("shape=mxgraph.aws4.bucket;"), std::string::npos);
    EXPECT_NE(drawio.find("shape=mxgraph.aws4.users;"), std::string::npos);
    EXPECT_NE(drawio.find("Checkout&lt;br&gt;FIFO&lt;br&gt;AWS Lambda"), std::string::npos);
    ImportResult back = import_drawio(drawio);
    for (const std::string id : { "fn", "s3", "b", "u", "cat", "alt" }) {
        const Element* before = cell(r.model, id);
        const Element* after = cell(back.model, id);
        ASSERT_NE(after, nullptr) << id;
        EXPECT_EQ(after->kind, before->kind) << id;
        EXPECT_EQ(after->name, before->name) << id;
        EXPECT_EQ(after->shape, before->shape) << id;
        EXPECT_EQ(after->description, before->description) << id;
        EXPECT_EQ(after->classifiers, before->classifiers) << id;
        EXPECT_EQ(fact(*after, "category"), fact(*before, "category")) << id;
    }
    // No draw.io shape of its own (Pinpoint APIs): its category's icon with the kind under the
    // name.
    std::optional<aws::Cell> apis
        = aws::vertex_cell("pinpointapis", "", "Push", { }, std::nullopt, { }, false);
    ASSERT_TRUE(apis);
    EXPECT_NE(apis->style.find("resIcon=mxgraph.aws4.business_application;"), std::string::npos)
        << apis->style;
    EXPECT_EQ(apis->label, "Push<br>Amazon Pinpoint APIs");
    EXPECT_FALSE(aws::vertex_cell("nosuchkind", "", "x", { }, std::nullopt, { }, false));
    EXPECT_EQ(
        aws::vertex_cell("lambda", "", "A & B", { }, std::nullopt, { }, false)->label, "A &amp; B");
}

TEST(DrawioAws, WritesGroupsThatReadBack)
{
    std::optional<aws::Cell> region
        = aws::vertex_cell("region", "", "us-east-1", { }, std::nullopt, { }, true);
    ASSERT_TRUE(region);
    EXPECT_NE(region->style.find("grIcon=mxgraph.aws4.group_region;"), std::string::npos);
    EXPECT_NE(region->style.find("container=1;"), std::string::npos);
    std::optional<aws::Cell> az
        = aws::vertex_cell("availabilityzone", "", "1a", { }, std::nullopt, { }, true);
    ASSERT_TRUE(az);
    EXPECT_NE(az->style.find("strokeColor=#147EBA;dashed=1;"), std::string::npos);
    // A service holding others that AWS draws no group for: a generic group over its service.
    std::optional<aws::Cell> api
        = aws::vertex_cell("apigateway", "", "API", { }, std::nullopt, { }, true);
    ASSERT_TRUE(api);
    EXPECT_EQ(api->label, "API<br>Amazon API Gateway");

    // Made in DiaDraw: written as AWS's groups, read back as the same kinds and nesting.
    ImportResult r = import_drawio(page(aws_icon()
        + group("cloud", "Production", "group_aws_cloud_alt", "strokeColor=#232F3E;fillColor=none;",
            0, 0, 1000, 700)
        + group("vpc", "Shop", "group_vpc2", "strokeColor=#8C4FFF;fillColor=none;", 20, 40, 800,
            500, "cloud")
        + vertex("az", "1a", "fillColor=none;strokeColor=#147EBA;dashed=1;html=1;container=1;", 20,
            40, 350, 400, "vpc")
        + vertex("api", "API&lt;br&gt;Amazon API Gateway",
            "fillColor=none;strokeColor=#5A6C86;dashed=1;html=1;", 400, 40, 300, 300, "vpc")
        + service("fn", "Handler", "lambda", 20, 40, "api")
        + resource("ec2", "Web", "instance2", 20, 40, "az")));
    EXPECT_EQ(cell(r.model, "api")->kind, "aws:apigateway");
    EXPECT_EQ(cell(r.model, "api")->name, "API");
    const std::string drawio = exported_drawio(r.model);
    ImportResult back = import_drawio(drawio);
    for (const std::string id : { "cloud", "vpc", "az", "api", "fn", "ec2" }) {
        const Element* before = cell(r.model, id);
        const Element* after = cell(back.model, id);
        ASSERT_NE(after, nullptr) << id << drawio;
        EXPECT_EQ(after->kind, before->kind) << id;
        EXPECT_EQ(after->name, before->name) << id;
    }
    EXPECT_EQ(
        cell(back.model, "ec2")->parent, std::optional<ElementId>(cell(back.model, "az")->id));
    EXPECT_EQ(
        cell(back.model, "fn")->parent, std::optional<ElementId>(cell(back.model, "api")->id));
    EXPECT_EQ(
        cell(back.model, "az")->parent, std::optional<ElementId>(cell(back.model, "vpc")->id));
}

TEST(DrawioAws, ReadsDrawiosAwsTemplates)
{
    // draw.io's AWS templates (corpus/drawio): every one reads, with AWS's icons as aws kinds.
    int files = 0, kinds = 0, clouds = 0;
    for (const auto& dir : { "drawio/templates", "drawio/drawio-diagrams" }) {
        for (const auto& entry :
            std::filesystem::directory_iterator(std::filesystem::path(DIADRAW_CORPUS_DIR) / dir)) {
            const std::string name = entry.path().filename().string();
            if (name.find("aws") == std::string::npos || name.find("aws_3d") != std::string::npos
                || name.find("aws-robot") != std::string::npos) {
                continue;
            }
            std::ifstream in(entry.path(), std::ios::binary);
            std::stringstream text;
            text << in.rdbuf();
            ImportResult r = import_drawio(text.str());
            ++files;
            for (const auto& e : r.model.elements) {
                if (e.kind == "aws:cloud") {
                    ++clouds;
                }
                if (e.kind.starts_with("aws:")) {
                    ++kinds;
                }
            }
        }
    }
    EXPECT_EQ(files, 15);
    EXPECT_GE(clouds, 10);
    EXPECT_GE(kinds, 200);
}

TEST(DrawioAws, ReadsNothingOnAPageWithoutAws)
{
    // A dashed blue box and a red one are no AWS groups without an AWS shape on the page.
    aws::Page plain = read({ { "az", "1", "fillColor=none;strokeColor=#147EBA;dashed=1;",
                                 "Availability Zone", 0, 0, 300, 300 },
        { "sg", "1", "fillColor=none;strokeColor=#DD3522;", "Security group", 400, 0, 300, 300 },
        { "in", "1", "rounded=1;", "Box", 20, 20, 50, 50 } });
    EXPECT_FALSE(plain.aws);
    EXPECT_TRUE(plain.meanings.empty());
    EXPECT_TRUE(plain.holder.empty());
    // On an AWS page they are.
    aws::Page read_back = read({ { "az", "1", "fillColor=none;strokeColor=#147EBA;dashed=1;",
                                     "Availability Zone", 0, 0, 300, 300 },
        { "in", "1", "rounded=1;", "Box", 20, 20, 50, 50 },
        { "i", "1", "shape=mxgraph.aws4.lambda_function;", "", 1000, 0, 50, 50 } });
    EXPECT_TRUE(read_back.aws);
    EXPECT_EQ(read_back.meanings.at("az").kind, "availabilityzone");
    EXPECT_EQ(read_back.holder.at("in"), "az");
}

TEST(DrawioAws, ReadsBrokenGroupsWithoutHarm)
{
    // A group with no size, one with a negative size, a cycle of parents and an unknown icon.
    aws::Page read_back
        = read({ { "g1", "g2", "shape=mxgraph.aws4.group;grIcon=mxgraph.aws4.group_region;", "", 0,
                     0, 0, 0 },
            { "g2", "g1", "shape=mxgraph.aws4.group;grIcon=mxgraph.aws4.group_vpc2;", "", 0, 0, -5,
                -5 },
            { "g3", "1", "shape=mxgraph.aws4.group;grIcon=mxgraph.aws4.no_such_group;", "", 0, 0, 9,
                9 },
            { "r", "1", "shape=mxgraph.aws4.resourceIcon;", "", 0, 0, 10, 10 },
            { "b", "1", "fillColor=none;strokeColor=#5A6C86;dashed=1;", "", 500, 0, 100, 100 } });
    EXPECT_TRUE(read_back.aws);
    EXPECT_EQ(read_back.meanings.at("g1").kind, "region");
    EXPECT_FALSE(read_back.meanings.contains("g3"));
    EXPECT_FALSE(read_back.meanings.contains("r"));
    EXPECT_FALSE(read_back.meanings.contains("b")); // holds nothing
    // The importer survives a cycle of groups.
    ImportResult r = import_drawio(page(aws_icon()
        + group("a", "A", "group_region", "strokeColor=#00A4A6;", 0, 0, 100, 100, "b")
        + group("b", "B", "group_vpc2", "strokeColor=#8C4FFF;", 0, 0, 200, 200, "a")));
    EXPECT_NE(cell(r.model, "ai"), nullptr);
}

TEST(DrawioAws, KeepsAOneWordNameAndABoxNamedLikeAService)
{
    // One word of a longer label is a name of its own; a generic group's box labelled with one
    // service's name is that service only round what it holds.
    ImportResult r = import_drawio(
        page(service("eks", "Service", "eks", 0, 0) + resource("i", "Instance", "instance2", 100, 0)
            + vertex("bk", "Backup", "fillColor=none;strokeColor=#5A6C86;dashed=1;html=1;", 0, 300,
                100, 100)
            + vertex("api", "Amazon API Gateway",
                "fillColor=none;strokeColor=#5A6C86;dashed=1;html=1;", 300, 300, 300, 300)
            + service("fn", "Handler", "lambda", 320, 340)));
    EXPECT_EQ(cell(r.model, "eks")->kind, "aws:eks");
    EXPECT_EQ(cell(r.model, "eks")->name, "Service");
    EXPECT_EQ(cell(r.model, "i")->name, "Instance");
    EXPECT_FALSE(cell(r.model, "bk")->kind.starts_with("aws:"));
    EXPECT_EQ(cell(r.model, "api")->kind, "aws:apigateway");
    EXPECT_EQ(cell(r.model, "api")->name, "");
    EXPECT_EQ(cell(r.model, "fn")->parent, std::optional<ElementId>(cell(r.model, "api")->id));
}

TEST(DrawioAws, KeepsALabelNothingElseWouldDraw)
{
    // Only a kind that draws its label under the name (kindLabel) with its own look has a name
    // that is the label emptied: a shape ("Users"), a built-in kind ("Database") and aws:service,
    // which draws no label, keep it.
    ImportResult r = import_drawio(page(resource("u", "Users", "users", 0, 0)
        + resource("db", "Database", "generic_database", 100, 0)
        + service("cat", "Compute", "compute", 200, 0)
        + service("fn", "AWS Lambda", "lambda", 300, 0)));
    EXPECT_EQ(cell(r.model, "u")->kind, "person");
    EXPECT_EQ(cell(r.model, "u")->name, "Users");
    EXPECT_EQ(cell(r.model, "db")->name, "Database");
    EXPECT_EQ(cell(r.model, "cat")->kind, "aws:service");
    EXPECT_EQ(cell(r.model, "cat")->name, "Compute");
    EXPECT_EQ(cell(r.model, "fn")->name, "");
}

TEST(DrawioAws, WritesTheClassifierAfterTheKind)
{
    // A classifier goes after the kind's label, as the kind draws it, and reads back.
    const std::optional<aws::Cell> rds = aws::vertex_cell(
        "rds", "", "Orders", std::vector<std::string> { "MySQL 8" }, std::nullopt, { }, false);
    ASSERT_TRUE(rds);
    EXPECT_EQ(rds->label, "Orders<br>Amazon RDS: MySQL 8");
    ImportResult r
        = import_drawio(page(service("a", "Orders&lt;br&gt;Amazon RDS: MySQL 8", "rds", 0, 0)
            + service("b", "Amazon RDS: PostgreSQL", "rds", 100, 0)
            + service("c", "Ledger&lt;br&gt;Amazon RDS: MySQL 8", "database", 200, 0)));
    for (const char* id : { "a", "c" }) {
        EXPECT_EQ(cell(r.model, id)->kind, "aws:rds") << id;
        EXPECT_EQ(cell(r.model, id)->classifiers, (std::vector<std::string> { "MySQL 8" })) << id;
    }
    EXPECT_EQ(cell(r.model, "a")->name, "Orders");
    EXPECT_EQ(cell(r.model, "b")->name, "");
    EXPECT_EQ(cell(r.model, "b")->classifiers, (std::vector<std::string> { "PostgreSQL" }));
    EXPECT_EQ(cell(r.model, "c")->name, "Ledger");

    // A classifier that spells another kind after the kind's label ("AWS Glue: Crawler" is not AWS
    // Glue Crawler), and free words after a shorter name of the kind, which are no classifier.
    ImportResult more
        = import_drawio(page(service("g", "Jobs&lt;br&gt;AWS Glue: Crawler", "glue", 0, 0)
            + service("p", "RDS: the orders database", "rds", 100, 0)));
    EXPECT_EQ(cell(more.model, "g")->kind, "aws:glue");
    EXPECT_EQ(cell(more.model, "g")->name, "Jobs");
    EXPECT_EQ(cell(more.model, "g")->classifiers, (std::vector<std::string> { "Crawler" }));
    EXPECT_EQ(cell(more.model, "p")->name, "RDS: the orders database");
    EXPECT_TRUE(cell(more.model, "p")->classifiers.empty());

    // Unnamed, described and classified; named and classified; one word: each reads back.
    Model model = r.model;
    {
        Element unnamed = *cell(model, "b");
        unnamed.description = "Primary";
        model.elements.set(unnamed.id, unnamed);
    }
    ImportResult back = import_drawio(exported_drawio(model));
    for (const char* id : { "a", "b", "c" }) {
        const Element* before = cell(model, id);
        const Element* after = cell(back.model, id);
        ASSERT_NE(after, nullptr) << id;
        EXPECT_EQ(after->name, before->name) << id;
        EXPECT_EQ(after->classifiers, before->classifiers) << id;
        EXPECT_EQ(after->description, before->description) << id;
    }
}

TEST(DrawioAws, AOneWordNameIsNotTheId)
{
    // A name that is the id stands for no name written, and an icon's kind would draw its label
    // alone: an icon that draws its kind's label takes the kind's id.
    ImportResult r = import_drawio(page(service("a", "Payers", "lambda", 0, 0)
        + service("b", "Payers", "lambda", 100, 0) + service("c", "", "lambda", 200, 0)));
    for (const char* id : { "a", "b" }) {
        const Element* e = cell(r.model, id);
        EXPECT_EQ(e->name, "Payers") << id;
        EXPECT_NE(last_name(e->id), "Payers") << id;
    }
    const std::string svg = test::render_with_libraries(r.model, r.model.views.begin()->id);
    std::size_t drawn = 0;
    for (std::size_t at = svg.find(">Payers<"); at != std::string::npos;
        at = svg.find(">Payers<", at + 1)) {
        ++drawn;
    }
    EXPECT_EQ(drawn, 2U);
    // A longer label keeps the id it gives.
    ImportResult longer = import_drawio(page(service("a", "Payment jobs", "lambda", 0, 0)));
    EXPECT_EQ(last_name(cell(longer.model, "a")->id), "Payment_jobs");
}

TEST(DrawioAws, AnItemWrittenWithoutANameGoesWithout)
{
    // Its name is the id's last part, which draws the kind's label alone: draw.io gets none, and
    // it reads back unnamed.
    const Model model = test::parse_clean(R"(import "aws"

model {
  Payers = aws:lambda
  db = aws:rds classifier "MySQL 8" description "Primary"
  api = aws:apigateway "API" {
    fn = aws:lambda "Handler"
  }
  data = aws:rds "Data" classifier "Aurora" {
    q = aws:sqs
  }
}

view Main { include ** }
)")
                            .model;
    const std::string drawio = exported_drawio(model);
    EXPECT_EQ(drawio.find("value=\"Payers\""), std::string::npos) << drawio;
    ImportResult back = import_drawio(drawio);
    std::vector<std::string> lines;
    for (const Element& e : back.model.elements) {
        lines.push_back(e.kind + " \"" + e.name + "\""
            + (e.classifiers.empty() ? "" : " " + e.classifiers.front())
            + (e.description ? " /" + *e.description : ""));
    }
    std::ranges::sort(lines);
    EXPECT_EQ(lines,
        (std::vector<std::string> {
            "aws:apigateway \"API\"",
            "aws:lambda \"\"",
            "aws:lambda \"Handler\"",
            "aws:rds \"\" MySQL 8 /Primary",
            "aws:rds \"Data\" Aurora",
            "aws:sqs \"\"",
        }));
}

TEST(DrawioAws, LeavesGoogleCloudCellsToGoogleCloud)
{
    // A page with both palettes: Google's zone and the box inside it stay Google's.
    ImportResult r = import_drawio(
        page(aws_icon() + vertex("gi", "", "shape=mxgraph.gcp2.cloud_run;", 2500, 2500, 50, 50)
            + vertex("z", "Zone 1", "rounded=1;html=1;strokeColor=none;shadow=0;fillColor=#EFF0F3;",
                0, 0, 400, 300)
            + vertex("in", "Box", "rounded=1;", 20, 40, 60, 40)
            + vertex("opt", "Availability Zone a",
                "strokeColor=#4284F3;dashed=1;fillColor=none;html=1;", 500, 0, 300, 300)
            + vertex("in2", "Box 2", "rounded=1;", 520, 40, 60, 40)));
    EXPECT_EQ(cell(r.model, "z")->kind, "gcp:zone");
    EXPECT_EQ(cell(r.model, "in")->parent, std::optional<ElementId>(cell(r.model, "z")->id));
    EXPECT_EQ(cell(r.model, "opt")->kind, "group"); // Google's optional component
    EXPECT_EQ(cell(r.model, "in2")->parent, std::optional<ElementId>(cell(r.model, "opt")->id));
}

TEST(DrawioAws, WritesTheKindWhenItsShapeIsAnotherKinds)
{
    // An aws:lambda drawn with AWS's users goes as Lambda's icon: the users icon would read back as
    // a person.
    const std::optional<aws::Cell> mixed
        = aws::vertex_cell("lambda", "users", "Mixed", { }, std::nullopt, { }, false);
    ASSERT_TRUE(mixed);
    EXPECT_NE(mixed->style.find("resIcon=mxgraph.aws4.lambda;"), std::string::npos);
    const std::optional<aws::Cell> users
        = aws::vertex_cell("", "users", "Customers", { }, std::nullopt, { }, false);
    ASSERT_TRUE(users);
    EXPECT_NE(users->style.find("shape=mxgraph.aws4.users;"), std::string::npos);
    // aws:service holding others goes as a generic group over its classifier, and reads back as a
    // group (the documented loss).
    const std::vector<std::string> classifiers { "Amazon Fancy" };
    std::optional<aws::Cell> held = aws::vertex_cell("service", "", "Billing", classifiers,
        std::nullopt, { Fact { "category", { "compute" }, FactValueKind::Word } }, true);
    ASSERT_TRUE(held);
    EXPECT_EQ(held->label, "Billing<br>Amazon Fancy");
    EXPECT_NE(held->style.find("strokeColor=#5A6C86;dashed=1;"), std::string::npos);
}

} // namespace drawio_aws_test
