# The gcp library ships Google's icons

Google Cloud had no meaning in DiaDraw: PlantUML's Google icons came in as components drawn as
icon boxes (`plantuml-gcp`, names only), and draw.io's Google shapes as stencils, read only from a
copy of draw.io's restricted sets, or as icon boxes. This is decisions 1, 2, 3, 5 and 6 of the
"Google Cloud elements for DiaDraw" design, which the owner approved in December 2026.

- **Google's icons are shipped, as Google publishes them.** Google's icon library
  (https://cloud.google.com/icons) offers the icons "for your diagrams, technical documentation,
  and more", with no licence of its own. The library's licence is `LicenseRef-Google-Cloud-Icons`,
  which the licence check allows as its one vendor exception, for this library only (its
  name, Google's page as its source and no extra terms; `check_license` in
  `src/library/src/manifest.cpp`): a manifest must name the built-in gcp library and Google's
  page to carry it, and `assets/builtin/gcp/NOTICE` says whose they are. Only the
  2025 icon system ships (19 core product icons, 26 category icons): Google says its legacy console
  icons should not be used from 2026. `tools/gen/gcp_library.mjs` keeps every shape and colour and
  writes CSS classes as fill attributes, so that every renderer draws them alike. The other way,
  kinds with plain tiles and the icons from each user's own download, would have made the web app
  and every new install look generic. Revisit if Google publishes terms that say otherwise.
- **A product is a kind** (principle 7: `db = gcp.cloudsql "Orders"`, not `database classifier
"Cloud SQL"` with a look), so `include`, `style`, the legend and Add name it, and the classifier
  stays the user's. There are 205, one per product in Google's guide, each built on the built-in
  kind it is (`database`, `queue`, `container`, else `component`), so C4 views and selectors keep
  reaching them. `gcp.product` with the fact `category` takes a product the guide does not list; without a
  category it is drawn as a plain tile of DiaDraw's own (`parts/other.svg`). A product draws
  its label under the element's name (`kindLabel`, see
  [A kind can draw its label under the name](a-kind-can-draw-its-label-under-the-name.md)):
  "Orders" over `[Cloud SQL]`, and `[Cloud SQL: PostgreSQL 15]` with a classifier; an unnamed one
  draws the product once, as its name. A product with children (a VPC network, a GKE cluster) is
  drawn as a boundary titled with the same line: `Prod [Google Kubernetes Engine]`. The frame
  is not yet sized to its title, so a long title runs past it; that is the layout's, for every
  library, and is left to its own change.
- **Ids are Google's names run together** (principle 6), without a leading "Google" or "Google
  Cloud", and seven long ones shortened: six as Google abbreviates them, `gke`, `iam`, `kms`, `vpc`,
  `secops`, `managedad`, and `fleetrouting`. Where Google's guide lists a product under an older and
  a current name (Migrate For Compute Engine and Migrate To Virtual Machines, Asset Inventory and
  Cloud Asset Inventory), each is a kind, as the
  guide has them.
- **A product draws its icon from the kind's `drawing`**, as BPMN's markers are drawn: the icons
  are the library's parts, so `gcp.product` picks its category's icon by its fact
  (`icon_{category}`) with no second copy of the icons as shapes.
- **Google Cloud's boundaries are seven kinds built on `group`** (cloud, project, region, zone,
  subnetwork, instance group, pod), filled as Google's zone palette fills them: an element is in
  one by being written inside it, or with `in` where boundaries cross (a subnetwork spans zones). A
  VPC network or a GKE cluster is its product with children; users, outside systems and data
  centres are `person`, `system tag "external"` and `group tag "on-premises"`.
- **Google's colours are the theme `gcp.google`**: what is not a kind (a secondary, optional,
  success or failure line; an external system) is a tag, and the theme draws it
  (principle 1).

Not done here: the product's name as a second line under the element's (stream 2, a manifest key
any library can use), draw.io's and PlantUML's Google shapes imported as these kinds, retiring
`plantuml-gcp`, and Add > Google Cloud in the apps.
