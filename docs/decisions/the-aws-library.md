# The aws library ships AWS's icons

AWS had no meaning in DiaDraw: PlantUML's AWS icons came in as components drawn as icon boxes
(`plantuml-aws`, names only), and draw.io's AWS shapes as stencils, read only from a copy of
draw.io's restricted sets, or as icon boxes. This is decisions 1 to 7 of the "AWS elements for
DiaDraw" design, which the owner approved in December 2026, made as the gcp library was (see [The
gcp library ships Google's icons](the-gcp-library.md)).

- **AWS's icons are shipped, as AWS publishes them.** AWS's architecture icons page
  (https://aws.amazon.com/architecture/icons/) allows customers and partners to use its icons "to
  create architecture diagrams" and lists diagramming tools that carry them; the package has no
  licence of its own. The library's licence is `LicenseRef-AWS-Architecture-Icons`, which the
  licence check allows for this library only (its name, AWS's page as its source and no extra
  terms). Google's exception and AWS's are now two rows of one table in `check_license`
  (`src/library/src/manifest.cpp`), so another vendor adds a row. `assets/builtin/aws/NOTICE` says
  whose they are. `tools/gen/aws_library.mjs` keeps every shape and colour and rounds numbers to
  two decimals, a thousandth of an icon's size or less, which makes the library about a quarter
  smaller. The other way, kinds with plain tiles and the icons from each user's own download,
  would have made the web app and every new install look generic. Revisit if AWS publishes terms
  that say otherwise.
- **Services and resources are both shipped.** Real AWS diagrams draw both ("Amazon S3" and "S3
  bucket"), and draw.io's palette, aws-icons-for-plantuml and Structurizr's themes name
  resources, so imports need them. Together they are about 1.8 MB of SVG in the core, half of it
  resources (see the performance review in the pull request for the cost of parsing it). Only the light variants ship: AWS's dark variants are for dark slides.
- **A service is a kind, built on what it is** (principle 7: `db = aws.dynamodb "Orders"`), as
  gcp's products are: `database`, `queue`, `container`, else `component`. **A resource is a kind
  built on its service's kind**, so a bucket is a database as S3 is; AWS names a few services'
  resources differently (Identity Access Management for IAM, IoT for IoT Core, Aurora instances,
  RDS Proxy, Elastic File System for EFS), and the catalog links those too, to the longest
  service a name starts with (Greengrass's resources are Greengrass's, not IoT Core's), which the
  generator checks. AWS's general icons are resources of no service. `aws.service` with the fact
  `category` takes a service the library does not list.
- **One kind per thing (principles 1 and 2): another look is a shape.** An icon that draws
  something that is a kind already (AWS's alternate icons, the resource icons that draw a service
  again, IoT's Lambda function, the general Database and Shield icons, AWS's person icons, the AWS
  Cloud group without its logo) is a shape a style block picks, or is left out, not a kind of its
  own: a user is a `person`, as in the gcp library, with `style … { shape aws.users }` for AWS's
  look. Writing such a shape as a kind gets a note that it is a shape. AWS's generic group is the
  built-in `group`, which the theme draws grey and dashed.
- **Ids are AWS's names run together** (principle 6), without a leading "Amazon" or "AWS", and
  where AWS's own short name is what everyone writes, that name (`s3`, `sqs`, `eks`, `iam`, …). A
  resource's id is its service's id and its own name run together (`s3bucket`, `iamrole`). An id
  that would be a service's ends in `resource` (`cloudmapresource`, Cloud Map's resource called
  Resource, and shapes such as `shieldresource`). AWS's typo `Aternate` is spelled `alternate`.
  IoT Core's resources start with `iot` (`iotrule`), as AWS files most of them, except the two
  AWS files under IoT Core by name (`iotcoredeviceadvisor`, `iotcoredevicelocation`).
- **AWS's groups are kinds built on `group`**, drawn as AWS draws them: an outline in the group's
  colour, dashed where AWS dashes, square corners (the `rounded` style key, which a style block
  can turn back on), and the group's icon in the top left corner. The icon is the kind's
  `drawing`: any library kind with a drawing now draws it in its frame's corner when it has
  children, with its name after it, both moved together when children cover the corner
  (`src/render/src/corner_icon.cpp`). That reaches the gcp library too: a GKE cluster has Google's
  icon in its corner. A drawing whose label goes inside it (BPMN's activities) and an element a
  style block gives a `shape` keep the plain frame. A VPC, an Elastic Beanstalk environment, a
  Step Functions workflow and an IoT Greengrass core are their services with children, as gcp's
  VPC network and GKE cluster are: the service kind carries the group's outline colour, and its
  own icon goes in the corner.
- **AWS's look is the theme `aws.amazon`**: lines and their labels in AWS's Squid Ink, and any
  other frame as AWS's generic group.

- **The service under the name**: services and resources set `kindLabel`, as gcp's products do,
  so `db = aws.rds "Orders" classifier "MySQL 8"` draws Orders over `[Amazon RDS: MySQL 8]`, and
  a VPC with children `Shop [Amazon Virtual Private Cloud]`.

Not done here: draw.io's, PlantUML's and Structurizr's AWS shapes imported as these kinds,
retiring `plantuml-aws`, and Add > AWS in the apps.
