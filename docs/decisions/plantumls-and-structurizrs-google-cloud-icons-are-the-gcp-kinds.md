# PlantUML's and Structurizr's Google Cloud icons are the gcp kinds

PlantUML's Google Cloud macros came in as components drawn as icon boxes, through the open
`plantuml-gcp` library, and Structurizr's Google Cloud theme tags as plain tags. Now that the
[gcp library](the-gcp-library.md) has Google Cloud's products as kinds, both importers write those
kinds. This is decision 7 of the "Google Cloud elements for DiaDraw" design, which the owner
approved in December 2026.

- **A macro or a theme tag is its product's kind** (principle 7):
  `Cloud_SQL(db, "Orders", "PostgreSQL")` is `db = gcp.cloudsql "Orders" classifier "PostgreSQL"`,
  and a container tagged `Google Cloud Platform - Cloud SQL` is a `gcp.cloudsql` without the tag,
  since the kind says what the tag did. The PlantUML sets are the standard library's `gcp1` (also
  `gcp`) and `gcp2026`, and the older gcp-icons set they came from; their macros, current names
  and aliases alike (`CloudRun`, `Cloud_Run`, `Cloud_SQLParticipant`), are read only when the
  diagram includes one of them. A diagram that includes another icon set too gets that set's
  shapes for its own macros, and a name both sets define (`Batch`) is read as the Google Cloud
  product, since the importer cannot tell which include defined it. Structurizr's two Google Cloud
  themes, `google-cloud-platform` and `google-cloud`, tag the same 107 products; their tags are
  read whether or not the workspace names the theme, because a tag that starts
  `Google Cloud Platform - ` says what it means on its own, while a macro name like `Batch` does
  not.
- **A classifier that only repeats the product is dropped** (principle 7: what the kind says is not
  written again). PlantUML's examples write the product as the technology
  (`Cloud_Functions(fn, "Start", "Cloud Functions")`), and so do Structurizr workspaces. The kind
  names the product, and its label is drawn as a second line under the element's name once the
  `kindLabel` key lands (stream 2 of the design); until then the picture shows the icon and the
  name only. Any other technology stays the user's classifier.
- **A retired product, or a category icon, is `gcp.product` with its category**: Google's guide
  no longer lists Cloud Test Lab or IoT Core, so they import as
  `gcp.product "Tests" classifier "Cloud Test Lab" category developertools`, drawn with their
  category's icon and named by the classifier, as the gcp library says a product it does not list
  is written. A category icon (`Networking(net, "Edge")`) names no product, so it has the
  category alone. Which category a retired product is in is placed by hand in
  `tools/gen/gcp_import_names.json`, from the set's own folders where it has them;
  `tools/gen/gcp_import_names.mjs` stops on any icon file the JSON does not place, so a new
  release of a set is never read half-way.
- **What keeps another meaning keeps its kind**: a Structurizr person stays a `person`, an
  instance stays a `c4.instance` of what it is an instance of (it is drawn as that), and a
  deployment node that says how many `instances` it has stays a `c4.node`, its tag kept, since a
  gcp kind has no instance count. A deployment node without one becomes its product and holds
  what it held, drawn as a boundary. A workspace's own `gcp` identifier keeps its id: the
  library's `use` takes its alias after every element has one.
- **`plantuml-gcp` is retired** (principle 2: two libraries for the same products): its include
  mappings move to `gcp`, and `use "plantuml-gcp@…"` is reported, as a library that cannot be
  found is, with a message that names `gcp` (write `use "gcp@^1"`). That report is a warning, not
  the error the design named, because every unresolved library is one; principle 9 allows either
  before 1.0, as long as the message shows the new spelling. The file's old
  `shape "gcp.Cloud_SQL"` lines then draw as plain boxes until it is rewritten with the gcp kinds. Its
  shapes had no icons and named no product the model could ask about, so nothing is lost; the
  other PlantUML icon sets (`plantuml-azure`, …) stay as they are (AWS's later became the aws kinds too).

Not done here: a diagram of the sets' participant macros (`Cloud_SQLParticipant(db, "Orders")`)
is not recognised as a sequence diagram, so its participants come in as products on a use case
view; and a sprite written in a label (`<$CloudRun>`) is dropped from the text, as before.
