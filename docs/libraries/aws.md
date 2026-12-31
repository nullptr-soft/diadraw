# The aws library

`import "aws"` gives AWS's services and resources as kinds, drawn with AWS's architecture icons:
`db = aws:dynamodb "Orders"`. Version 1.0.0 has 302 services, 445 resources, 13 groups, 21 shapes
and a theme, from AWS's icon package of 31 July 2026.

```diadraw example
import "aws"

model {
  cloud = aws:cloud "AWS Cloud" {
    eu = aws:region "eu-west-1" {
      vpc = aws:vpc "Shop" {
        az = aws:availabilityzone "eu-west-1a" {
          web = aws:ec2instance "Storefront"
          db = aws:rds "Orders" classifier "MySQL 8"
        }
      }
      backup = aws:backup "Backups"
    }
  }

  cloud.eu.vpc.az.web -> cloud.eu.vpc.az.db "reads and writes"
  cloud.eu.vpc.az.db -> cloud.eu.backup
}

view shop {
  include *
  layout direction right
  theme aws:amazon
}
```

## Every kind

The kinds are in the groups that **Add shape** lists them in.

[Every kind of the aws library](../../assets/builtin/aws/diadraw-library.json)

## Services

There is a kind for each of AWS's 302 service icons. Its id is AWS's name in lower case, without
spaces or punctuation and without a leading "Amazon" or "AWS": `aws:lambda`, `aws:apigateway`,
`aws:cloudfront`, `aws:stepfunctions`.

Where AWS's own short name is what everyone writes, the id is that name:

| Kind             | AWS's name                                  |
| ---------------- | ------------------------------------------- |
| `aws:s3`         | Amazon Simple Storage Service               |
| `aws:s3glacier`  | Amazon Simple Storage Service Glacier       |
| `aws:ebs`        | Amazon Elastic Block Store                  |
| `aws:sqs`        | Amazon Simple Queue Service                 |
| `aws:sns`        | Amazon Simple Notification Service          |
| `aws:ses`        | Amazon Simple Email Service                 |
| `aws:msk`        | Amazon Managed Streaming for Apache Kafka   |
| `aws:mwaa`       | Amazon Managed Workflows for Apache Airflow |
| `aws:flink`      | Amazon Managed Service for Apache Flink     |
| `aws:ecs`        | Amazon Elastic Container Service            |
| `aws:eks`        | Amazon Elastic Kubernetes Service           |
| `aws:ecr`        | Amazon Elastic Container Registry           |
| `aws:evs`        | Amazon Elastic VMware Service               |
| `aws:iam`        | AWS Identity and Access Management          |
| `aws:kms`        | AWS Key Management Service                  |
| `aws:vpc`        | Amazon Virtual Private Cloud                |
| `aws:elb`        | Elastic Load Balancing                      |
| `aws:dms`        | AWS Database Migration Service              |
| `aws:cli`        | AWS Command Line Interface                  |
| `aws:cdk`        | AWS Cloud Development Kit                   |
| `aws:prometheus` | Amazon Managed Service for Prometheus       |
| `aws:grafana`    | Amazon Managed Grafana                      |

**Add shape** in the app lists the services under AWS's categories, such as Compute and Storage.

## Resources

There is a kind for each of the 445 resource icons that is a thing of its own. A resource's id is
its service's id and the resource's name run together: `aws:ec2instance`, `aws:s3bucket`,
`aws:lambdafunction`, `aws:iamrole`.

Three rules cover the rest:

- AWS's general icons are resources of no service: `aws:client`, `aws:internet`,
  `aws:officebuilding`, `aws:server`.
- IoT Core's resources start with `iot` alone: `aws:iottopic`, `aws:iotrule`.
- Where the id would be a service's, it ends in `resource`: `aws:cloudmapresource` is Cloud Map's
  resource called Resource.

## What a kind is built on

Each service is built on a built-in kind, and a resource on what its service is built on. So
`include database` and `style container` reach them, and a bucket is a `database` as S3 is.

| Built on    | Services and resources                                                       |
| ----------- | ---------------------------------------------------------------------------- |
| `database`  | 138 data stores, such as RDS, Aurora, DynamoDB, S3, EBS and EFS              |
| `queue`     | 25 for messaging, such as SQS, SNS, MQ, EventBridge, Kinesis and MSK         |
| `container` | 77 that run your code, such as EC2, Lambda, ECS, EKS, Fargate and App Runner |
| `component` | The other 507                                                                |

## How a kind is drawn

A service or a resource is drawn as AWS's icon with its name underneath.

| What                           | How it is drawn                                             |
| ------------------------------ | ----------------------------------------------------------- |
| A service                      | A glyph on a tile in its category's colour                  |
| A resource                     | AWS's icon for that resource                                |
| AWS's name for it, under yours | Before the classifiers: Orders over `[Amazon RDS: MySQL 8]` |
| A kind with no name            | AWS's name once: `db = aws:rds` draws Amazon RDS            |

A name that only repeats the element's id or AWS's name counts as no name. The classifier stays
yours: `classifier "MySQL 8"`. The line under the name is the kind's label, which
[A kind's name, label and compartments](kind-text.md#the-kinds-label-under-the-name) describes.

### Other looks are shapes

An icon that draws something that is a kind already is a shape, which a style block picks. There
are 21:

- 11 of AWS's alternate icons, such as `aws:aurorainstancealternate` and `aws:internetalt1`.
- 5 resource icons that draw a service again, such as `aws:ec2autoscalingresource` and
  `aws:cloud9resource`.
- The general Database and Shield icons: `aws:database` and `aws:shieldresource`.
- 3 person icons: `aws:user`, `aws:users` and `aws:authenticateduser`.

`style db { shape aws:aurorainstancealternate }` gives an Aurora instance its other look, and
`style customers { shape aws:users }` draws a `person` as AWS's users. A shape written as a kind
gets a warning that says what to write.

### A service that the library does not list

`aws:service` is for such a service. Its classifier names it, and its fact `category` picks the
icon:

```
cache = aws:service "Edge cache" classifier "Amazon Example" category compute
```

`category` takes one of AWS's 26 category ids, such as `compute` or `databases`. Without it the
category is `other`, which draws a plain tile of DiaDraw's own.

## Groups

Thirteen kinds are built on `group`: `aws:cloud`, `aws:region`, `aws:availabilityzone`,
`aws:account`, `aws:publicsubnet`, `aws:privatesubnet`, `aws:securitygroup`,
`aws:autoscalinggroup`, `aws:ec2instancecontents`, `aws:servercontents`,
`aws:corporatedatacenter`, `aws:spotfleet` and `aws:iotgreengrassdeployment`.

Each is drawn as AWS draws it:

- Its outline has the group's colour and square corners, and is dashed where AWS dashes it.
- AWS's icon for the group is in the top left corner. The Availability Zone and the security
  group have none.
- The two subnets are filled.

A group holds what is written inside it, and what names it with `in`. So a subnet written inside
its VPC can be `in` an Availability Zone too.

### A service with children

A service with children is drawn as a frame, as any element with children is. The service's icon
is in the frame's corner. Its title is the name, then the service and its classifiers:
`Shop [Amazon Virtual Private Cloud]`.

Four services get AWS's colour for their group and a solid outline: a VPC, an Elastic Beanstalk
environment, a Step Functions workflow and an IoT Greengrass core. A title that is longer than
its frame runs past it.

Any other grouping is a plain `group`.

## The theme

`theme aws:amazon`, in a view or for the whole document, draws AWS's colours:

| What                                            | With the theme                               |
| ----------------------------------------------- | -------------------------------------------- |
| Lines, their labels and a frame's title         | AWS's Squid Ink, a dark blue-grey            |
| A plain `group`                                 | AWS's generic group: grey, dashed and square |
| Any other frame, such as a system with children | That grey                                    |

## What the importers write

### PlantUML

The PlantUML importer reads the macros of four icon sets as these kinds: the standard library's
`awslib10` and `awslib14` (`awslib` is `awslib14`), its older `aws`, and aws-icons-for-plantuml
by its `AWSPuml` URL or a local copy.

| In PlantUML                      | In DiaDraw                                               |
| -------------------------------- | -------------------------------------------------------- |
| `Lambda(fn, "Handler")`          | `fn = aws:lambda "Handler"`                              |
| `VPCGroup(vpc, "Shop") {`        | An `aws:vpc` that holds what is written inside           |
| `AWSCloudGroup(cloud)`           | An `aws:cloud` titled AWS Cloud                          |
| `Users(u, "Customers")`          | A `person` with `style u { shape aws:users }`            |
| An alternate icon                | Its kind, with the alternate shape                       |
| `KinesisFirehose`, since renamed | Today's service: `aws:datafirehose`                      |
| `OpsWorks`, since retired        | `aws:service` with its category, classifier AWS OpsWorks |
| `Analytics`, a category icon     | `aws:service` with that category                         |
| `EC2C5Instance`                  | `aws:ec2instance` with `classifier "C5"`                 |
| `GenericGreenGroup`              | A `group` with AWS's green as its `stroke`, drawn solid  |
| `GenericGroup`                   | A `group` in AWS's grey, dashed as groups are            |

A third argument is the classifier, unless it only repeats the service's name.

### PlantUML's older aws set

The older `aws` set writes its macros in capitals:

- `LAMBDAFUNCTION(fn, "Handler")` is written `fn = aws:lambdafunction "Handler"`.
- The large icon, `LAMBDAFUNCTION_LARGE`, and the name with its category,
  `MESSAGING_AMAZONPINPOINT`, are read the same way.
- What the macro takes after the label is PlantUML's element type, and is dropped.
- An RDS engine's icon is `aws:rds` with the engine as its classifier: `MYSQLDBINSTANCE` gives
  `classifier "MySQL"`.

Six macros mean different things in two files of the set: `TOPIC`, `RULE`, `STACK`,
`INSTANCES`, `PERMISSIONS` and `LAMBDAFUNCTION`. Such a macro means the file that the diagram
included last before it.

With neither included, the six are SNS's topic, CloudWatch's rule, CloudFormation's stack, EC2's
instances, IAM's permissions and Lambda's function.

### Structurizr

An element with a tag of one of Structurizr's three AWS themes, such as
`Amazon Web Services - Lambda`, is read as that kind, and the tag is dropped. A technology that
only repeats the service's name is dropped too.

- A tag for a person icon, such as `Amazon Web Services - Users`, gives the element AWS's shape
  and leaves its kind.
- A person with any other tag stays a `person` and keeps the tag.
- An instance stays an instance of what it was.
- A deployment node that says how many `instances` it has stays a `c4:node` and keeps the tag.

### draw.io

The draw.io importer reads draw.io's AWS icons, resource shapes and groups as these kinds, from
its aws4 palette and the legacy aws3 one. On a page that draws one of those shapes, an
Availability Zone box and a security group box are read as those groups, and hold the boxes drawn
inside them.

The draw.io export writes the kinds back as draw.io's AWS shapes.
[draw.io's AWS shapes are read as the aws kinds](../decisions/drawios-aws-shapes-are-read-as-the-aws-kinds.md)
has the whole mapping.

### The retired plantuml-aws

`plantuml-aws` drew PlantUML's AWS names as icon boxes. It was retired for this library, and an
`import "plantuml-aws@…"` gets a warning that says to write `import "aws"`.

## Licence and source

The icons are AWS's, as AWS publishes them for diagrams. They carry no licence of their own, so
the library's licence is `LicenseRef-AWS-Architecture-Icons`, which the licence check allows for
this library only
([The two vendor exceptions](licences.md#the-two-vendor-exceptions)).
`assets/builtin/aws/NOTICE` has the details.

[DiaDraw's code](../guide/code.md#libraries-that-a-script-writes) says which scripts write the
library.
