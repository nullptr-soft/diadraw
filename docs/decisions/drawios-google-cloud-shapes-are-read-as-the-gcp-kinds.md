# draw.io's Google Cloud shapes are read as the gcp kinds

The draw.io importer reads what draw.io's Google Cloud palettes draw as the gcp library's kinds,
and the export writes those kinds back as draw.io's Google Cloud icons and zones. This is stream
3 of "Google Cloud elements for DiaDraw"; the mapping lives in `src/io/src/drawio_gcp.cpp`.

- **Only a Google Cloud page.** A page is read so only when it draws a shape of draw.io's Google
  Cloud palettes (an icon, a device pictogram, the Google Cloud logo, which every one of its
  reference architectures carries). A pale box labelled "Project plan", a green line or a picture
  captioned "Trace" elsewhere stay as drawn. So does a page built only of product cards with
  embedded pictures and no such shape: nothing on it says Google Cloud.
- **Icons are their products.** draw.io's 2025 set (`mxgraph.gcp3.*`) has 19 core product icons,
  each its product (`mxgraph.gcp3.cloudsql` is `gcp.cloudsql`), and 26 category icons: a category
  icon is the product its label names (`Orders` over `Firestore` is `gcp.firestore`), else
  `gcp.product` with that `category`, read as a card's label: its first line the name, its last
  line the product's name (its classifier), the lines between the description. The export writes
  a description for `gcp.product` only beside a name and a product, where it reads back.
  The palette's own label (`Data` over `Analytics`) names nothing.
  The older sets' product icons (84 of `mxgraph.gcp2.*`, 38 of `mxgraph.gcp.<section>.*`) are the
  current product they became (`container_engine` is `gcp.gke`). Device pictograms, service
  cards and other icons stay as draw.io drew them.
- **A product card is its product.** draw.io's cards (and every one of its 25 Google Cloud
  reference architectures) draw a product as a white box holding one icon, often an embedded
  picture, whose label is the text: `Analytics Backend` over `BigQuery`, or `Cloud` over `SQL`.
  A box with no label of its own holding only such an icon is the product the icon, or its
  label, names; the icon is read into it. The label's first line is the name, the lines between
  it and the product (`(Data Warehouse)`) the description. A label that is only the product names
  nothing: the kind draws the product under the name (`kindLabel`). A label names a product by
  the gcp manifest's label, without "Google" or "Google Cloud", with "Cloud" before it (`Cloud
Dataflow`), or by its id (`GKE`). A picture that names no product (`DevTools`) stays a picture.
- **A product drops draw.io's look.** The kind draws Google's icon, so the card's or icon's style
  and HTML label are not kept, and the export writes the product as draw.io's gcp3 icon (its own
  for a core product, its category's for the rest), with its name, description and product as
  the label's lines, which reads back as the same element. An icon keeps its aspect: the largest
  square in the element's box. A product named with one word that would be its id (`Payers`)
  takes the kind's id instead (`spanner = gcp:spanner "Payers"`), since a name that is the id
  stands for no name written and would draw the kind's label alone; for the same reason a product
  written without a name goes to draw.io without one.
- **Zones are boundaries.** A plain box with no outline (or the optional component's dashed blue
  one) is a zone. Its fill says which, as draw.io's zone palette fills them: region, zone,
  subnetwork, instance group (and replica pool), pod, a Kubernetes cluster (`gcp.gke`), and
  Google's grey for a project, or the cloud when it carries the Google Cloud logo or says
  "Google Cloud". Logical grouping is a `group`; on-premises, account and firewall are a `group`
  with that tag; the optional component a `group` tagged `optional`. Another fill is a zone by its
  label's first words (`Zone 1`, `Region`), or a product by its last line, else a `group` when it
  holds anything; a coloured box that holds nothing stays a box. draw.io's templates use the
  palette's other colours (external, system) for any grouping, so those colours say nothing more.
- **What is inside a zone is its child.** draw.io draws a zone under the boxes beside it rather
  than as their parent, so a box inside a zone's outline (the smallest that holds it whole) that
  is a sibling of it in draw.io becomes the zone's child. A zone goes before what it holds. A zone
  keeps its draw.io look and goes back as it came; one made in DiaDraw goes as Google's zone, the
  cloud with its logo, and a product holding others (a GKE cluster, a VPC) as a zone labelled with
  its name over the product.
- **Paths are tags.** On a page with a Google Cloud shape, a line in Google's path colours says
  what it is, as the gcp library's theme draws it: grey `secondary`, dotted `optional`, green
  `success`, red `failure`. The blue primary path is a plain line. The lines keep draw.io's look.
- **Not yet:** a box drawn inside a zone that is in another draw.io container is not found (only
  siblings are compared). The PlantUML and Structurizr imports are stream 4.
