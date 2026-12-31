# AWS editor controls

Every app's Add offers the aws library's kinds, as it offers the gcp library's (see [Google Cloud
editor controls](google-cloud-editor-controls.md)). This is stream 4 of the "AWS elements for
DiaDraw" design, which the owner approved in December 2026; the library itself is [The aws
library ships AWS's icons](the-aws-library.md).

- **Add > AWS** lists all of the library's kinds: AWS's groups first (AWS Cloud, Region,
  Availability Zone, account, subnets…), then the services by AWS's categories (Analytics to
  Storage), each service followed by its resources (Amazon S3, then its bucket, object and storage
  classes) and each category's resources of no service after its services (AWS's general icons
  under General), and `aws.service` under Other last. The
  `use` line is written in the same change (principle 7). The groups come first because an AWS
  diagram is drawn from the outside in: the cloud, the region and the subnets before what runs in
  them. With 761 kinds, a resource beside its service is how one finds it without searching.
- **The order is the manifest's.** Add takes a library's categories in the order they first come
  in its manifest and keeps the kinds' order inside each, so `tools/gen/aws_library.mjs` writes
  the kinds in exactly Add's order, each category once, and no app needs code of its own for it.
  [Where libraries show up](../libraries/where-libraries-show-up.md) says so of every library's
  `kinds`. The web's gallery shows a
  library's sections in its kinds' order, as the native apps do, when every shape of the library
  is another look of a kind in a category that holds kinds (aws's alternate icons); a library with
  sections of shapes alone (C4's) keeps the order it had.
- **The search** finds a kind by its name, its id or its section, as for every library (the web's
  also by the manifest's keywords, which name a resource's service: "simple storage service"
  finds S3's resources). On the web the library's button follows Google Cloud's and is named AWS,
  as the native apps' group is. It is one more library in the principle 8 exception for Add's
  libraries (listed there).
- **Names keep AWS's capitals**, by the rule Google Cloud's products brought: "New Amazon
  DynamoDB", "New AWS Lambda", and a group as a sentence writes it, "New region".
- **Kinds are added as they are**: a service or resource with no classifier, a group with no
  children. Add does not put a new element into a selected group, as for any kind not drawn as a
  row; it is moved in on the canvas or by writing `in`.
