# draw.io's AWS shapes are read as the aws kinds

The draw.io importer reads what draw.io's AWS palettes draw as the aws library's kinds, and the
export writes those kinds back as draw.io's AWS icons and groups. This is stream 2 of "AWS
elements for DiaDraw", made as [draw.io's Google Cloud
shapes](drawios-google-cloud-shapes-are-read-as-the-gcp-kinds.md) were; the mapping lives in
`src/io/src/drawio_aws.cpp`, and the names in `tools/gen/drawio_aws_names.json`, which
`tools/gen/drawio_aws_names.mjs` turns into `src/io/src/drawio_aws_names.inc`.

- **Icons are their kinds.** draw.io's aws4 palette draws a service as a resource icon (a tile,
  `shape=mxgraph.aws4.resourceIcon;resIcon=mxgraph.aws4.lambda`), older files as a product icon
  (`productIcon;prIcon=…`), and a resource as a plain shape (`shape=mxgraph.aws4.bucket`). 865
  of those names are the kinds AWS's icons draw (`lambda` is `aws:lambda`, `bucket` is
  `aws:s3bucket`), matched by the design's catalog and by name, and 242 of the legacy
  `mxgraph.aws3.*` names are too. draw.io's EC2 instance types (`m5_instance`), which AWS's
  current icons no longer draw, are `aws:ec2instance`, and its retired services the service that
  replaced them where there is one (Kinesis Data Analytics is Managed Service for Apache Flink).
  A name that is another look of a kind (an alternate icon, AWS's users) is that kind drawn with
  the library's shape: `users` is a `person` with `shape aws:users`. A name the table does not
  know stays as draw.io drew it.
- **Category icons.** A resource icon of a category (`resIcon=mxgraph.aws4.compute`) is the kind
  its label names ("Amazon EKS"), else `aws:service` with that `category`, read as a card's
  label: its first line the name, its last line the service (its classifier), the lines between
  the description.
- **The label.** A label that is only the kind ("Amazon S3", "S3", "Lambda function") names
  nothing when the kind draws its label under the name (`kindLabel`) with its own icon: the
  drawing says it once, as it did in draw.io. A label that names a shape ("Users"), a built-in
  kind ("Database"), a category ("Compute" on `aws:service`) or a kind drawn with another look
  stays the name, since nothing else would draw it. A label whose last line is the kind is the
  name over it, with the lines between as the description; a last line `Amazon RDS: MySQL 8` is
  the kind and its classifier. Any other label is the name. The words are the user's (principle
  6): a name is emptied only where the drawing still shows it. A name that is the id stands for no
  name written and would draw the kind's label alone, so such an item named with one word that
  would be its id takes the kind's id (`lambda = aws:lambda "Payers"`), and one written without a
  name goes to draw.io without one. A name that is not quite the kind's label now shows both,
  as "Video Camera [Camera]", where draw.io showed the name alone.
- **An icon and an AWS group drop draw.io's look.** The kind draws AWS's icon, or AWS's outline
  with its icon in the corner, which is what draw.io drew; the export writes it back as draw.io's
  palette does. An item that drops its look draws its kind's label as an item written in DiaDraw
  does; one that keeps draw.io's look (`drawio.style`) draws its label as draw.io did. A built-in
  group keeps draw.io's look. The look is the kind's, not the item's (principle 1), so a colour
  changed in draw.io on an AWS icon is not kept.
- **Groups are kinds.** draw.io's group shapes (`shape=mxgraph.aws4.group;grIcon=…`) are the
  group kinds their icons are: the AWS Cloud (with or without its logo), Region, account, Auto
  Scaling group, the subnets (public or private by their colours), server contents, corporate
  data center, EC2 instance contents, Spot Fleet and IoT Greengrass deployment; the VPC, Elastic
  Beanstalk, Step Functions and IoT Greengrass groups are those services holding others. On an
  AWS page (one that draws a shape of draw.io's aws4 or aws3 palettes), a plain box drawn as the
  palette draws the Availability Zone (dashed blue, or the older dashed teal) or the security group
  (red) is that kind, and so is an outlined box whose label starts "Availability Zone", "AZ" or
  "Security group"; one drawn as the generic group (dashed grey, or filled light grey) is the
  built-in `group` when it holds something, or the service its last line names. The same boxes on
  another page stay boxes.
- **What is inside a group is its child.** The palette's groups are containers, so what is in one
  is its child in draw.io already. The Availability Zone and the security group are drawn over
  the boxes beside them: a box inside one's outline (the smallest that holds it whole) becomes its
  child, as inside a Google Cloud zone. A group goes before what it holds.
- **The export writes AWS's shapes.** A service goes as its resource icon in its category's
  colour, a resource or another look as its plain shape, a kind with no draw.io shape of its own
  as its category's icon with the kind's label as the label's last line, and a description between
  the name and the kind. Classifiers follow the kind's label, as the kind draws them
  (`Amazon RDS: MySQL 8`). A group kind goes as draw.io's palette entry for it; a service holding
  others that AWS draws no group for, as the generic group labelled with its name over the
  service. Each reads back as the same element, except that several classifiers are written
  joined by commas and read back as one, and an item drawn with another look (AWS's users) keeps
  no classifier.

Not yet: draw.io's 3D AWS shapes (`mxgraph.aws3d.*`) and its illustrations name no kind and stay
as drawn; lines keep draw.io's look, as the aws theme gives them no tags. PlantUML's and
Structurizr's AWS icons are read the same way
([their record](plantumls-and-structurizrs-aws-icons-are-the-aws-kinds.md)).
