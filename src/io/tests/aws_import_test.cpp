// AWS's services, resources and groups come in as the aws library's kinds: the macros of PlantUML's
// awslib sets and of aws-icons-for-plantuml, and the elements Structurizr's AWS themes tag. Another
// look of a kind is that kind with an aws shape, a service the library does not list and a
// category icon are aws:service with its category, the stdlib's older aws set (`LAMBDAFUNCTION`)
// comes in the same way, AWS's generic groups keep their colour, and the retired plantuml-aws
// library is reported with a message that names aws.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/base/string_pool.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/plantuml.hpp"
#include "diadraw/io/structurizr.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "helpers.hpp"
#include "icon_kinds_helpers.hpp"

namespace aws_import_test {

using namespace dd;
using namespace dd::io;
using dd::test::category;
using dd::test::element;
using dd::test::round_trip;
using dd::test::uses;

namespace {

// The importers' table, to check it against the library.
#include "../src/aws_names.inc"

    constexpr std::string_view name_of(const AwsName& n) { return n.name.view(); }

} // namespace

TEST(AwsImport, EveryNameIsAKindShapeOrCategoryOfTheLibrary)
{
    const Json* bundle = library::builtin_bundle("aws");
    ASSERT_NE(bundle, nullptr);
    const Json* kinds = bundle->get("kinds");
    const Json* shapes = bundle->get("shapes");
    ASSERT_NE(kinds, nullptr);
    ASSERT_NE(shapes, nullptr);
    const Json* values = kinds->get("service")->get("facts")->get("category")->get("values");
    ASSERT_NE(values, nullptr);
    auto check = [&](const AwsName& row) {
        const std::string_view name = row.name.view();
        const std::string_view kind = row.kind.view();
        const std::string_view shape = row.shape.view();
        const std::string_view cat = row.category.view();
        if (row.flags & kAwsBuiltin) {
            EXPECT_TRUE(kind == "person" || kind == "database" || kind == "group") << name;
        } else {
            const Json* k = kinds->get(kind);
            ASSERT_NE(k, nullptr) << name << ": no aws:" << kind;
            // An aws group kind is built on `group`, and is marked so.
            EXPECT_EQ((row.flags & kAwsGroup) != 0, k->get("kind")->as_string() == "group") << name;
        }
        if (!shape.empty()) {
            EXPECT_NE(shapes->get(shape), nullptr) << name << ": no shape aws:" << shape;
        }
        if (!cat.empty()) {
            EXPECT_EQ(kind, "service") << name;
            EXPECT_TRUE(std::ranges::any_of(
                values->as_array(), [&](const Json& v) { return v.as_string() == cat; }))
                << name << ": no category " << cat;
        }
    };
    for (const auto& n : kAwsPlantUmlNames) {
        check(n);
    }
    for (const auto& n : kAwsPlantUmlAlternatives) {
        check(n);
        EXPECT_TRUE(n.flags & kAwsCapitals) << n.name.view();
    }
    // Only a built-in group has a look of its own (AWS's generic groups).
    for (const auto& look : kAwsGroupLooks) {
        const auto row = std::ranges::find(kAwsPlantUmlNames, look.name.view(), name_of);
        ASSERT_NE(row, std::end(kAwsPlantUmlNames)) << look.name.view();
        EXPECT_TRUE((row->flags & kAwsBuiltin) && row->kind.view() == "group") << look.name.view();
        EXPECT_EQ(look.stroke.size, 7u) << look.name.view();
    }
    for (const auto& n : kAwsStructurizrNames) {
        check(n);
    }
    EXPECT_GT(std::size(kAwsPlantUmlNames), 1000u);
    // The older aws set's capital-letter macros.
    EXPECT_GT(std::ranges::count_if(kAwsPlantUmlNames,
                  [](const AwsName& n) { return (n.flags & kAwsCapitals) != 0; }),
        600);
    EXPECT_GT(std::size(kAwsStructurizrNames), 1000u);
}

TEST(AwsImport, PlantUmlAwslibMacrosAreTheKinds)
{
    ImportResult r = import_plantuml(R"(@startuml
!include <awslib14/AWSCommon>
!include <awslib14/Compute/Lambda>
!include <awslib14/Database/RDS>
!include <awslib14/Storage/SimpleStorageServiceBucket>
Lambda(fn, "Handler", "AWS Lambda")
RDS(db, "Orders", "MySQL 8")
SimpleStorageServiceBucket(bucket, "Uploads", "")
fn --> db
fn --> bucket
@enduml)");
    const Model& m = r.model;
    EXPECT_TRUE(uses(m, "aws"));
    EXPECT_FALSE(uses(m, "plantuml-aws"));

    const Element& fn = element(m, "fn");
    EXPECT_EQ(fn.kind, "aws:lambda");
    EXPECT_EQ(fn.name, "Handler");
    EXPECT_TRUE(fn.classifiers.empty()); // it only said the service
    EXPECT_FALSE(fn.shape);
    EXPECT_FALSE(fn.properties.find("icon"));
    EXPECT_FALSE(fn.properties.find("iconLibrary"));

    const Element& db = element(m, "db");
    EXPECT_EQ(db.kind, "aws:rds");
    EXPECT_EQ(db.classifiers, std::vector<std::string> { "MySQL 8" });

    EXPECT_EQ(element(m, "bucket").kind, "aws:s3bucket");
    EXPECT_FALSE(test::contains(dsl::print(m), "shape"));
    EXPECT_EQ(round_trip(m), std::vector<std::string> { });
}

TEST(AwsImport, PlantUmlAwsIconsByUrlWithGroupsAreTheKinds)
{
    ImportResult r = import_plantuml(R"(@startuml
!define AWSPuml https://raw.githubusercontent.com/awslabs/aws-icons-for-plantuml/v20.0/dist
!include AWSPuml/AWSCommon.puml
!include AWSPuml/Groups/all.puml
!include AWSPuml/Compute/EC2Instance.puml
!include AWSPuml/General/Users.puml
AWSCloudGroup(cloud) {
  VPCGroup(vpc, "Shop VPC") {
    PublicSubnetGroup(pub, "Public subnet") {
      EC2Instance(web, "Web", "t3.large")
    }
  }
  GenericGroup(misc, "Shared") {
  }
}
Users(users, "Customers", "")
users --> web
@enduml)");
    const Model& m = r.model;
    const Element& cloud = element(m, "cloud");
    EXPECT_EQ(cloud.kind, "aws:cloud");
    EXPECT_EQ(cloud.name, "AWS Cloud"); // written without a label: AWS's own
    const Element& vpc = element(m, "cloud.vpc");
    EXPECT_EQ(vpc.kind, "aws:vpc");
    EXPECT_EQ(vpc.name, "Shop VPC");
    EXPECT_EQ(element(m, "cloud.vpc.pub").kind, "aws:publicsubnet");
    const Element& web = element(m, "cloud.vpc.pub.web");
    EXPECT_EQ(web.kind, "aws:ec2instance");
    EXPECT_EQ(web.classifiers, std::vector<std::string> { "t3.large" });
    EXPECT_EQ(element(m, "cloud.misc").kind, "group"); // AWS's generic group is the built-in one
    // AWS's user icons are a person drawn with AWS's look.
    EXPECT_EQ(element(m, "users").kind, "person");
    const std::string text = dsl::print(m);
    EXPECT_TRUE(test::contains(text, "style users {\n  shape \"aws:users\"\n}")) << text;
    EXPECT_EQ(round_trip(m), std::vector<std::string> { });
}

TEST(AwsImport, PlantUmlRetiredServicesCategoriesAndInstanceTypes)
{
    ImportResult r = import_plantuml(R"(@startuml
!include <awslib10/AWSCommon>
!include <awslib10/ManagementGovernance/OpsWorks>
!include <awslib10/Compute/EC2C5Instance>
!include <awslib10/Analytics/Analytics>
!include <awslib10/Analytics/KinesisFirehose>
!include <awslib10/Database/AuroraAmazonRDSInstanceAternate>
OpsWorks(ops, "Config", "AWS OpsWorks")
EC2C5Instance(worker, "Worker", "")
Analytics(bi, "Reports", "")
KinesisFirehose(stream, "Clicks", "")
AuroraAmazonRDSInstanceAternate(replica, "Replica", "")
@enduml)");
    const Model& m = r.model;
    // A service AWS retired: aws:service with its category, named by its classifier, once.
    const Element& ops = element(m, "ops");
    EXPECT_EQ(ops.kind, "aws:service");
    EXPECT_EQ(category(ops), std::vector<std::string> { "managementtools" });
    EXPECT_EQ(ops.classifiers, std::vector<std::string> { "AWS OpsWorks" });
    // An instance type is an EC2 instance whose classifier is the type.
    const Element& worker = element(m, "worker");
    EXPECT_EQ(worker.kind, "aws:ec2instance");
    EXPECT_EQ(worker.classifiers, std::vector<std::string> { "C5" });
    // A category icon names no service.
    const Element& bi = element(m, "bi");
    EXPECT_EQ(bi.kind, "aws:service");
    EXPECT_EQ(category(bi), std::vector<std::string> { "analytics" });
    EXPECT_TRUE(bi.classifiers.empty());
    // A renamed service is today's.
    EXPECT_EQ(element(m, "stream").kind, "aws:datafirehose");
    // An alternate icon is the kind with AWS's other shape.
    EXPECT_EQ(element(m, "replica").kind, "aws:aurorardsinstance");
    const std::string text = dsl::print(m);
    EXPECT_TRUE(
        test::contains(text, "style replica {\n  shape \"aws:aurorardsinstancealternate\"\n}"))
        << text;
    EXPECT_EQ(round_trip(m), std::vector<std::string> { });
}

TEST(AwsImport, PlantUmlAwsMacrosInAC4DiagramAreTheKinds)
{
    ImportResult r = import_plantuml(R"(@startuml
!include <C4/C4_Container>
!include <awslib14/AWSCommon>
!include <awslib14/AWSC4Integration>
!include <awslib14/Database/DynamoDB>
Container(api, "API", "Java")
DynamoDB(db, "Orders", "Amazon DynamoDB")
Rel(api, db, "Reads")
@enduml)");
    const Element& db = element(r.model, "db");
    EXPECT_EQ(db.kind, "aws:dynamodb");
    EXPECT_TRUE(db.classifiers.empty());
    EXPECT_FALSE(db.shape);
    EXPECT_EQ(round_trip(r.model), std::vector<std::string> { });
}

TEST(AwsImport, PlantUmlParticipantAndAliasFormsAreTheKinds)
{
    ImportResult r = import_plantuml(R"(@startuml
!include <awslib14/AWSCommon>
!include <awslib14/ApplicationIntegration/SimpleQueueService>
!include <awslib14/Compute/Lambda>
$SimpleQueueService(q, "Jobs", "") as jobs
$AWSIcon(Lambda, "Worker", "") as worker
@enduml)");
    EXPECT_EQ(element(r.model, "jobs").kind, "aws:sqs");
    EXPECT_EQ(element(r.model, "worker").kind, "aws:lambda");
}

TEST(AwsImport, PlantUmlOlderAwsSetMacrosAreTheKinds)
{
    // The stdlib's older aws set: capital-letter macros, named after their icon files, with
    // PlantUML's element type after the label, and a large icon of each.
    ImportResult r = import_plantuml(R"(@startuml
!include <aws/common>
!include <aws/Compute/AWSLambda/LambdaFunction/LambdaFunction>
!include <aws/Storage/AmazonS3/bucket/bucket>
!include <aws/Database/AmazonRDS/MySQLDBinstance/MySQLDBinstance>
!include <aws/Messaging/AmazonPinpoint/AmazonPinpoint>
!include <aws/General/users/users>
LAMBDAFUNCTION(fn, "Handler", "node")
BUCKET(bucket)
MYSQLDBINSTANCE_LARGE(db, "Orders")
MESSAGING_AMAZONPINPOINT(events, "Campaigns")
USERS(people, "Customers")
TOPIC(topic, "Orders")
fn --> bucket
@enduml)");
    const Model& m = r.model;
    EXPECT_TRUE(uses(m, "aws"));
    const Element& fn = element(m, "fn");
    EXPECT_EQ(fn.kind, "aws:lambdafunction");
    EXPECT_EQ(fn.name, "Handler");
    EXPECT_TRUE(fn.classifiers.empty()); // `node` is PlantUML's element type
    EXPECT_FALSE(fn.properties.find("icon"));
    EXPECT_EQ(element(m, "bucket").kind, "aws:s3bucket");
    // An RDS engine's icon is RDS with the engine.
    const Element& db = element(m, "db");
    EXPECT_EQ(db.kind, "aws:rds");
    EXPECT_EQ(db.classifiers, std::vector<std::string> { "MySQL" });
    EXPECT_EQ(element(m, "events").kind, "aws:pinpoint"); // its category's name for it
    EXPECT_EQ(element(m, "people").kind, "person");
    // Two files define TOPIC; the table names SNS's.
    EXPECT_EQ(element(m, "topic").kind, "aws:snstopic");
    const std::string text = dsl::print(m);
    EXPECT_FALSE(test::contains(text, "shape image")) << text;
    EXPECT_EQ(round_trip(m), std::vector<std::string> { });
}

TEST(AwsImport, PlantUmlOlderAwsSetSharedMacrosFollowTheirInclude)
{
    // TOPIC, RULE and LAMBDAFUNCTION are each defined by two files: the one included says which.
    ImportResult iot = import_plantuml(R"(@startuml
!include <aws/common>
!include <aws/InternetOfThings/AWSIoT/topic/topic>
!include <aws/InternetOfThings/AWSIoT/rule/rule>
!include <aws/InternetOfThings/AWSIoT/lambdafunction/lambdafunction_LARGE>
TOPIC(t, "Telemetry")
RULE(r, "Route")
LAMBDAFUNCTION_LARGE(fn, "Handler")
@enduml)");
    EXPECT_EQ(element(iot.model, "t").kind, "aws:iottopic");
    EXPECT_EQ(element(iot.model, "r").kind, "aws:iotrule");
    EXPECT_EQ(element(iot.model, "fn").kind, "aws:lambdafunction");
    EXPECT_TRUE(test::contains(dsl::print(iot.model), "shape \"aws:iotlambdafunction\""))
        << dsl::print(iot.model);

    ImportResult sns = import_plantuml(R"(@startuml
!include <aws/common>
!include <aws/InternetOfThings/AWSIoT/topic/topic.puml>
!include <aws/Messaging/AmazonSNS/topic/topic.puml>
!include <aws/ManagementTools/AmazonCloudWatch/rule/rule>
TOPIC(t, "Orders")
RULE(r, "Nightly")
@enduml)");
    EXPECT_EQ(element(sns.model, "t").kind, "aws:snstopic"); // the later include before it wins
    EXPECT_EQ(element(sns.model, "r").kind, "aws:cloudwatchrule");

    // The definition in force where the macro is used, and a large icon's file defines only the
    // large macro.
    ImportResult order = import_plantuml(R"(@startuml
!include <aws/common>
!include <aws/InternetOfThings/AWSIoT/topic/topic>
TOPIC(first, "First")
!include <aws/Messaging/AmazonSNS/topic/topic>
TOPIC(second, "Second")
!include <aws/Compute/AWSLambda/LambdaFunction/LambdaFunction>
!include <aws/InternetOfThings/AWSIoT/lambdafunction/lambdafunction_LARGE>
LAMBDAFUNCTION(fn, "Handler")
@enduml)");
    EXPECT_EQ(element(order.model, "first").kind, "aws:iottopic");
    EXPECT_EQ(element(order.model, "second").kind, "aws:snstopic");
    EXPECT_FALSE(element(order.model, "fn").shape)
        << dsl::print(order.model); // Compute's, not IoT's

    // A file included again, however it is written, counts at its first include: PlantUML reads it
    // once.
    ImportResult again = import_plantuml(R"(@startuml
!include <aws/common>
!include <aws/InternetOfThings/AWSIoT/topic/topic>
!include <aws/Messaging/AmazonSNS/topic/topic>
!include <aws/InternetOfThings/AWSIoT/topic/topic.puml>
TOPIC(t, "Orders")
@enduml)");
    EXPECT_EQ(element(again.model, "t").kind, "aws:snstopic");

    // A large icon whose name is not the small one's, and the C4 form, whose element type is
    // dropped too.
    ImportResult c4 = import_plantuml(R"(@startuml
!include <C4/C4_Container>
!include <aws/common>
!include <aws/Compute/ElasticLoadBalancing/ApplicationLoadBalancing/ApplicationLoadBalancing_LARGE>
!include <aws/Compute/AWSLambda/LambdaFunction/LambdaFunction>
APPLICATIONLOADBALANCING_LARGE(lb, "Front")
LAMBDAFUNCTION(fn, "Handler", "node", "#F58536")
Rel(lb, fn, "Calls")
@enduml)");
    EXPECT_EQ(element(c4.model, "lb").kind, "aws:elbapplicationloadbalancer");
    const Element& fn = element(c4.model, "fn");
    EXPECT_EQ(fn.kind, "aws:lambdafunction");
    EXPECT_TRUE(fn.classifiers.empty());
    EXPECT_FALSE(fn.description);
}

TEST(AwsImport, AnIconMacroThatIsNoAwsNameKeepsItsImage)
{
    // A macro no AWS set defines, and the older set's macros without an AWS include, are icon
    // boxes.
    ImportResult r = import_plantuml(R"(@startuml
!include <aws/common>
NOTANAWSICON(fn, "Handler")
LAMBDAFUNCTION_HUGE(big, "Big")
@enduml)");
    const Element& fn = element(r.model, "fn");
    EXPECT_EQ(fn.kind, "component");
    EXPECT_EQ(element(r.model, "big").kind, "component");
    const std::string text = dsl::print(r.model);
    EXPECT_TRUE(test::contains(text, "style fn {\n  shape image\n}")) << text;
    EXPECT_FALSE(fn.properties.find("iconLibrary"));
    EXPECT_FALSE(uses(r.model, "plantuml-aws"));

    ImportResult other = import_plantuml(R"(@startuml
!include <tupadr3/common>
LAMBDAFUNCTION(fn, "Handler", "node")
@enduml)");
    const Element& kept = element(other.model, "fn");
    EXPECT_EQ(kept.kind, "component");
    EXPECT_EQ(kept.classifiers, std::vector<std::string> { "node" });
}

namespace {

    constexpr const char* kWorkspace = R"(workspace {
  model {
    customers = person "Customers" "" "Amazon Web Services - Lambda,Amazon Web Services - Users"
    shop = softwareSystem "Shop" {
      api = container "API" "Serves the shop" "AWS Lambda" "Amazon Web Services - Lambda"
      db = container "Orders" "" "DynamoDB" "Amazon Web Services - DynamoDB,Database"
      jobs = container "Jobs" "" "" "Amazon Web Services - OpsWorks"
      files = container "Files" "" "" "Amazon Web Services - Simple Storage Service S3 Bucket"
      admins = container "Admins" "" "" "Amazon Web Services - Users"
      web = container "Web" "" "React"
    }
    api -> db "Reads"
    live = deploymentEnvironment "Live" {
      region = deploymentNode "eu-west-1" "" "" "Amazon Web Services - Region" {
        fleet = deploymentNode "Fleet" "" "" "Amazon Web Services - EC2" 3 {
          liveApi = containerInstance api "" "Amazon Web Services - Lambda"
        }
      }
    }
  }
})";

} // namespace

TEST(AwsImport, StructurizrThemeTagsAreTheKinds)
{
    ImportResult r = import_structurizr(kWorkspace, { });
    const Model& m = r.model;
    EXPECT_TRUE(uses(m, "aws"));

    const Element& api = element(m, "shop.api");
    EXPECT_EQ(api.kind, "aws:lambda");
    EXPECT_TRUE(api.classifiers.empty()); // its technology only said the service
    EXPECT_TRUE(api.tags.empty()); // the kind says what the tag did

    const Element& db = element(m, "shop.db");
    EXPECT_EQ(db.kind, "aws:dynamodb");
    EXPECT_EQ(db.tags, std::vector<std::string> { "Database" });

    const Element& jobs = element(m, "shop.jobs");
    EXPECT_EQ(jobs.kind, "aws:service");
    EXPECT_EQ(category(jobs), std::vector<std::string> { "managementtools" });
    EXPECT_EQ(jobs.classifiers, std::vector<std::string> { "AWS OpsWorks" });

    EXPECT_EQ(element(m, "shop.files").kind, "aws:s3bucket");
    // A built-in kind's AWS look keeps the element's kind and takes the shape.
    const Element& admins = element(m, "shop.admins");
    EXPECT_EQ(admins.kind, "container");
    EXPECT_TRUE(test::contains(dsl::print(m), "style shop.admins {\n  shape \"aws:users\"\n}"))
        << dsl::print(m);
    EXPECT_TRUE(admins.tags.empty());
    // A person with AWS's look of one stays a person, drawn with it.
    const Element& customers = element(m, "customers");
    EXPECT_EQ(customers.kind, "person");
    EXPECT_EQ(customers.tags,
        std::vector<std::string> { "Amazon Web Services - Lambda" }); // not a person's
    EXPECT_TRUE(test::contains(dsl::print(m), "style customers {\n  shape \"aws:users\"\n}"))
        << dsl::print(m);
    EXPECT_EQ(element(m, "shop.web").kind, "container");

    // A deployment node is its kind; one that says how many instances it has stays a c4 node, and
    // an instance stays an instance of what it was.
    EXPECT_EQ(element(m, "live.region").kind, "aws:region");
    EXPECT_EQ(element(m, "live.region.fleet").kind, "c4:node");
    EXPECT_EQ(element(m, "live.region.fleet.liveApi").kind, "c4:instance");

    EXPECT_EQ(round_trip(m), std::vector<std::string> { });
}

TEST(AwsImport, StructurizrKeepsAWorkspacesOwnAwsId)
{
    ImportResult r = import_structurizr(R"(workspace {
  model {
    fn = softwareSystem "Fn" "" "Amazon Web Services - Lambda"
    ops = softwareSystem "Ops" "" "Amazon Web Services - Users"
    aws = softwareSystem "AWS"
  }
})",
        { });
    const Model& m = r.model;
    EXPECT_EQ(element(m, "aws").kind, "system");
    EXPECT_EQ(element(m, "fn").kind, "aws2:lambda");
    EXPECT_TRUE(test::contains(dsl::print(m), "style ops {\n  shape \"aws2:users\"\n}"))
        << dsl::print(m);
    EXPECT_EQ(round_trip(m), std::vector<std::string> { });
}

TEST(AwsImport, StructurizrJsonThemeTagsAreTheKinds)
{
    ImportResult r = import_structurizr(R"({
  "name": "Shop",
  "model": {
    "softwareSystems": [{
      "id": "1", "name": "Shop", "tags": "Element,Software System",
      "containers": [
        {"id": "2", "name": "Events", "technology": "Amazon SQS", "tags": "Element,Container,Amazon Web Services - Simple Queue Service"}
      ]
    }]
  },
  "views": {"configuration": {"themes": ["https://static.structurizr.com/themes/amazon-web-services-2023.01.31/theme.json"]}}
})",
        { });
    const Element* found = nullptr;
    for (const auto& e : r.model.elements) {
        if (e.name == "Events") {
            found = &e;
        }
    }
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(found->kind, "aws:sqs");
    EXPECT_TRUE(found->tags.empty());
}

TEST(AwsImport, ThePlantumlAwsLibraryIsRetiredForAws)
{
    auto r
        = library::resolve_uses({ { "plantuml-aws", "^1", "aws" } }, { library::builtin_source() });
    ASSERT_EQ(r.unresolved.size(), 1u);
    EXPECT_TRUE(test::contains(r.unresolved[0].message, "plantuml-aws was retired"))
        << r.unresolved[0].message;
    EXPECT_TRUE(test::contains(r.unresolved[0].message, "use \"aws@^1\""))
        << r.unresolved[0].message;
    EXPECT_TRUE(test::contains(r.unresolved[0].message, "`aws:lambda`")) << r.unresolved[0].message;
    EXPECT_EQ(library::builtin_bundle("plantuml-aws"), nullptr);
}

TEST(AwsImport, PlantUmlGroupsAreTitledOnlyWhenWrittenWithoutALabel)
{
    ImportResult r = import_plantuml(R"(@startuml
!include <awslib14/AWSCommon>
!include <awslib14/Groups/all>
!include <awslib14/Compute/Lambda>
AWSCloudGroup(cloud) {
  RegionGroup(eu) {
    VPCGroup(vpc) {
      Lambda(fn, "Handler", "")
    }
    VPCGroup(vpc2, "vpc2") {
    }
  }
}
@enduml)");
    const Model& m = r.model;
    EXPECT_EQ(element(m, "cloud").name, "AWS Cloud");
    EXPECT_EQ(element(m, "cloud.eu").name, "Region"); // nested, without a label
    // A VPC is its service, which draws its own name under the element's: the alias stays.
    EXPECT_EQ(element(m, "cloud.eu.vpc").name, "vpc");
    EXPECT_EQ(element(m, "cloud.eu.vpc2").name, "vpc2"); // a label that is the alias is a label
    EXPECT_EQ(round_trip(m), std::vector<std::string> { });
}

TEST(AwsImport, NextToAnotherIconSetItsMacrosKeepThatSetsShapes)
{
    // Azure's macro keeps its shape. A macro neither set's table names is read as the other set's,
    // as for gcp: the importer cannot tell which include defined it.
    ImportResult r = import_plantuml(R"(@startuml
!include <awslib14/AWSCommon>
!include <azure/AzureCommon>
!include <awslib14/Compute/Lambda>
!include <azure/Compute/AzureFunction>
Lambda(fn, "Handler")
AzureFunction(af, "Az fn")
NewServiceNotInTheTable(x, "New")
@enduml)");
    EXPECT_EQ(element(r.model, "fn").kind, "aws:lambda");
    EXPECT_FALSE(element(r.model, "fn").properties.find("iconLibrary"));
    const std::string text = dsl::print(r.model);
    EXPECT_TRUE(test::contains(text, "shape \"azure:AzureFunction\"")) << text;
    EXPECT_TRUE(uses(r.model, "plantuml-azure")) << text;
    EXPECT_TRUE(test::contains(text, "shape \"azure:NewServiceNotInTheTable\"")) << text;
}

TEST(AwsImport, PlantUmlGenericGroupsNeedNoLibrary)
{
    ImportResult r = import_plantuml(R"(@startuml
!include <awslib14/AWSCommon>
!include <awslib14/Groups/GenericGroup>
GenericGroup(g, "Shared") {
  [Billing]
}
@enduml)");
    EXPECT_EQ(element(r.model, "g").kind, "group");
    EXPECT_FALSE(uses(r.model, "aws")) << dsl::print(r.model);
}

TEST(AwsImport, PlantUmlGenericGroupsKeepAwssColour)
{
    // AWS's generic groups are the built-in group in the colour AWS gives them: the plain ones
    // grey, dashed or not, the coloured ones solid in their colour.
    ImportResult r = import_plantuml(R"(@startuml
!include <awslib14/AWSCommon>
!include <awslib14/Groups/all>
GenericGroup(shared, "Shared") {
  [A]
}
GenericAltGroup(other, "Other") {
  [B]
}
GenericBlueGroup(blue, "Blue") {
  [C]
}
GenericGreenGroup(green, "Green") {
  [D]
}
@enduml)");
    const Model& m = r.model;
    for (const char* key : { "shared", "other", "blue", "green" }) {
        EXPECT_EQ(element(m, key).kind, "group") << key;
    }
    EXPECT_FALSE(uses(m, "aws"));
    const std::string text = dsl::print(m);
    // The plain group keeps the group's own dashes.
    EXPECT_TRUE(test::contains(text, "style shared {\n  stroke \"#7D8998\"\n}")) << text;
    EXPECT_TRUE(test::contains(text, "style other {\n  stroke \"#7D8998\"\n  dashed false\n}"))
        << text;
    EXPECT_TRUE(test::contains(text, "style blue {\n  stroke \"#C925D1\"\n  dashed false\n}"))
        << text;
    EXPECT_TRUE(test::contains(text, "style green {\n  stroke \"#7AA116\"\n  dashed false\n}"))
        << text;
    EXPECT_EQ(round_trip(m), std::vector<std::string> { });
}

TEST(AwsImport, StructurizrAnElementTaggedByBothCloudsIsTheGoogleCloudProduct)
{
    ImportResult r = import_structurizr(R"(workspace {
  model {
    fn = softwareSystem "Fn" "" "Google Cloud Platform - Cloud Run,Amazon Web Services - Lambda"
    cat = softwareSystem "Data" "" "Amazon Web Services - Category Database"
  }
})",
        { });
    const Element& fn = element(r.model, "fn");
    EXPECT_EQ(fn.kind, "gcp:cloudrun");
    EXPECT_EQ(fn.tags, std::vector<std::string> { "Amazon Web Services - Lambda" });
    // A category icon's tag is aws:service with that category, as PlantUML's is.
    const Element& cat = element(r.model, "cat");
    EXPECT_EQ(cat.kind, "aws:service");
    EXPECT_EQ(category(cat), std::vector<std::string> { "databases" });
    EXPECT_EQ(round_trip(r.model), std::vector<std::string> { });
}

} // namespace aws_import_test
