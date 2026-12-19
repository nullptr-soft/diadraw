# PlantUML's and Structurizr's AWS icons are the aws kinds

PlantUML's AWS macros came in as components drawn as icon boxes, through the open `plantuml-aws`
library, and Structurizr's AWS theme tags as plain tags. Now that the
[aws library](the-aws-library.md) has AWS's services, resources and groups as kinds, both importers
write those kinds, as they do for Google Cloud
([PlantUML's and Structurizr's Google Cloud icons are the gcp kinds](plantumls-and-structurizrs-google-cloud-icons-are-the-gcp-kinds.md)).
This is stream 3 of the "AWS elements for DiaDraw" design, which the owner approved in December 2026.

- **A macro or a theme tag is its kind** (principle 7): `RDS(db, "Orders", "MySQL 8")` is
  `db = aws:rds "Orders" classifier "MySQL 8"`, a group macro with children is a group kind
  (`VPCGroup(vpc, "Shop") {` is an `aws:vpc` holding what is written inside it), and a container
  tagged `Amazon Web Services - DynamoDB` is an `aws:dynamodb` without the tag, since the kind says
  what the tag did. The PlantUML sets are the standard library's `awslib10` and `awslib14`
  (`awslib` is `awslib14`) and aws-icons-for-plantuml's current release by its `AWSPuml` URL or a
  local copy; their macros, participant forms included, are read only when the diagram includes
  one of them. A name the Google Cloud sets define too (`Batch`) stays the Google Cloud product
  when both are included, as that decision says. Structurizr's three `amazon-web-services` themes
  are read whether or not the workspace names them, because a tag that starts
  `Amazon Web Services - ` says what it means on its own. An AWS group written without a label
  (`AWSCloudGroup(cloud) {`, `RegionGroup(eu) {`) is titled with the group's name, as AWS's macro
  titles it; a service with children (`VPCGroup(vpc) {`) keeps its alias as its name, since it
  draws the service under it (`kindLabel`).
- **Another look of a kind is that kind with the shape** (principles 1 and 2, as the aws library
  decided): an alternate icon (`AuroraAmazonRDSInstanceAlternate`) is its kind with the alternate
  shape in a style block, AWS's user icons (`User`, `Users`, `AuthenticatedUser`) are a `person`
  with AWS's shape, the general Database icon a `database`, and the generic groups the built-in
  `group`. A Structurizr element keeps its own kind for a person icon's tag (its c4 kind says more
  than `person`) and gets the shape; a Structurizr person gets it too.
- **A classifier that only repeats the kind is dropped** (principle 7): the service's name, with or
  without "Amazon" or "AWS", or the macro's own name. The kind's label is drawn under the
  element's name (`kindLabel`), so writing it again would show it twice.
- **Renamed services are today's kinds, retired ones `aws:service`**: AWS's sets are older than
  its current icons, so `KinesisFirehose` is `aws:datafirehose`, `ElasticsearchService`
  `aws:opensearchservice`, `SingleSignOn` `aws:iamidentitycenter`. A service AWS has retired
  (OpsWorks, RoboMaker, IoT Analytics, …) is `aws:service` with its category and its name as the
  classifier, as the library says a service it does not list is written; a category icon has the
  category alone (the retired AR & VR and Robotics categories are `other`). An EC2 instance type,
  which AWS no longer draws with its own icon, is an `aws:ec2instance` whose classifier is the
  type (`C5`). These are placed by hand in `tools/gen/aws_import_names.json`, the rest matched by
  name and icon file; `tools/gen/aws_import_names.mjs` stops on any macro or tag the JSON does not
  place, so a new release of a set is never read half-way.
- **What keeps another meaning keeps its kind**: a Structurizr person stays a `person` (with its
  tag, unless the tag is one of AWS's person icons), an instance stays a `c4:instance` of what it
  is an instance of, and a deployment node that says how many `instances` it has stays a
  `c4:node`, its tag kept. An element tagged by both a Google Cloud and an AWS theme is the Google
  Cloud product, as in PlantUML, and keeps its AWS tag as a tag. A workspace's own `aws` identifier
  keeps its id: the library's `use` takes its alias after every element has one.
- **`plantuml-aws` is retired** (principle 2: two libraries for the same services): its include
  mappings move to `aws`, and `use "plantuml-aws@…"` is reported as a library that cannot be found
  is, with a warning that names `aws` (write `use "aws@^1"`), as `plantuml-gcp` is. An icon macro
  under an AWS include that is not one of these names (a release newer than the table) stays an
  icon box with `shape image`; with another icon set included too, it gets that set's shape, as
  for Google Cloud, since the importer cannot tell which include defined it.
- **The stdlib's older `aws` set is read too** (added after #205): its capital-letter macros
  (`LAMBDAFUNCTION`, `MESSAGING_AMAZONPINPOINT`, and the large icons' `LAMBDAFUNCTION_LARGE`) are
  placed in the same JSON, by the icon file that defines them (`plantumlAws`), and come in as the
  same kinds. What such a macro takes after the label is PlantUML's element type (`node`), so it
  is dropped, not made the classifier, in a C4 diagram too. An RDS engine's icon, which the
  library has no kind for, is `aws:rds` with the engine as its classifier, as an EC2 instance type
  is. This set has no file that includes the others, so a diagram includes each icon's own file
  by its path: where two of the set's files define one macro for different things (`TOPIC` of
  SNS and of IoT, `RULE`, `STACK`, …), the importer reads the folder of the one included before
  the macro's line (the later, if both are, as PlantUML expands a macro with the definition in
  force there; a large icon's file defines only the `_LARGE` macros), and only when neither is (a local
  copy under another path) takes the more common meaning `plantumlAwsShared` names. A stereotype
  written after the element type and colour is still dropped, as any icon macro's further
  arguments are.
- **AWS's generic groups keep their colour** (added after #205): they stay the built-in `group`,
  as above, with the outline colour aws-icons-for-plantuml gives each (`GenericBlueGroup`
  `#C925D1`, the plain ones AWS's grey `#7D8998`) as a `stroke` in its style block, drawn solid as
  AWS draws them, but for the plain `GenericGroup`, which AWS dashes as the `group` already is.
  The colours are aws-icons-for-plantuml's, AWS's current palette (the aws library's group
  colours), not the older awslib14's, since the macros have the same names in both and every
  icon is drawn in today's look.

Not done here: a diagram of the sets' participant macros (`LambdaParticipant(fn, "Handler")`) is
not recognised as a sequence diagram, as for Google Cloud; and a sprite written in a label
(`<$Lambda>`) is dropped from the text, as before.
