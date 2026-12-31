# The gcp library

`import "gcp"` gives Google Cloud's products as kinds, drawn with Google's icons:
`db = gcp:cloudsql "Orders"`. It has a kind for each of the 205 products in Google's guide
"Google Cloud product icons" (May 2026), seven kinds for boundaries, and a theme.

```diadraw example
import "gcp"

model {
  shop = gcp:project "shop-prod" {
    eu = gcp:region "europe-west1" {
      web = gcp:cloudrun "Storefront"
      db = gcp:cloudsql "Orders" classifier "PostgreSQL 15"
      events = gcp:pubsub "Order events"
    }
    bq = gcp:bigquery "Analytics"
  }

  shop.eu.web -> shop.eu.db
  shop.eu.web -> shop.eu.events "order placed"
  shop.eu.events -> shop.bq tag "secondary"
}

view shop {
  include *
  layout direction right
  theme gcp:google
}
```

## Every kind

The kinds are in the groups that **Add shape** lists them in.

[Every kind of the gcp library](../../assets/builtin/gcp/diadraw-library.json)

## Products

A kind's id is the product's name in lower case, without spaces or punctuation and without a
leading "Google" or "Google Cloud": `gcp:cloudrun`, `gcp:bigquery`, `gcp:pubsub`, `gcp:spanner`.
Seven long names are shortened, six of them as Google abbreviates them:

| Kind               | Product                                        |
| ------------------ | ---------------------------------------------- |
| `gcp:gke`          | Google Kubernetes Engine                       |
| `gcp:iam`          | Identity and Access Management                 |
| `gcp:kms`          | Key Management Service                         |
| `gcp:vpc`          | Virtual Private Cloud                          |
| `gcp:secops`       | Google Security Operations                     |
| `gcp:managedad`    | Managed Service For Microsoft Active Directory |
| `gcp:fleetrouting` | Cloud Optimization AI Fleet Routing API        |

**Add shape** in the app lists the products under Google's categories, such as Databases and
Networking.

### What a product is built on

Each product is built on a built-in kind, so `include database` and `style container` reach it:

| Built on    | Products                                                                   |
| ----------- | -------------------------------------------------------------------------- |
| `database`  | 21 data stores, such as Cloud SQL, Spanner, BigQuery and Cloud Storage     |
| `queue`     | Pub/Sub and Cloud Tasks                                                    |
| `container` | 19 that run your code, such as Compute Engine, Cloud Run, GKE and Dataflow |
| `component` | The other 163                                                              |

### How a product is drawn

A product is drawn as Google's icon with its name underneath.

| What                             | How it is drawn                                                  |
| -------------------------------- | ---------------------------------------------------------------- |
| One of Google's 19 core products | Its own four-colour icon                                         |
| Every other product              | Its category's two-colour icon, as Google's icon system has it   |
| The product, under the name      | Before the classifiers: Orders over `[Cloud SQL: PostgreSQL 15]` |
| A product with no name           | The product once: `db = gcp:cloudsql` draws Cloud SQL            |

A name that only repeats the element's id or the product counts as no name. The classifier
stays yours: `classifier "PostgreSQL 15"`. The line under the name is the kind's label, which
[A kind's name, label and compartments](kind-text.md#the-kinds-label-under-the-name) describes.

### A product that the library does not list

`gcp:product` is for such a product. Its classifier names it, and its fact `category` picks the
icon:

```
nat = gcp:product "Edge" classifier "Cloud NAT" category networking
```

`category` takes one of Google's 26 category ids, such as `networking` or `databases`. Without it
the category is `other`, which draws a plain tile of DiaDraw's own.

## Boundaries

Seven kinds are built on `group`, and are filled as Google's zone palette fills them:
`gcp:cloud`, `gcp:project`, `gcp:region`, `gcp:zone`, `gcp:subnet`, `gcp:instancegroup` and
`gcp:pod`. A boundary holds what is written inside it, and what names it with `in`.

A VPC network or a GKE cluster is its product with children. It is drawn as a boundary, as any
element with children is:

- Its corner has the product's icon.
- Its title is the name, then the product and its classifiers: `Prod [Google Kubernetes Engine]`.
- Its frame is sized to what it holds, not to its title, so a long title can run past it.

What is not Google Cloud's is a built-in kind:

| What              | Written as                  |
| ----------------- | --------------------------- |
| A user            | `person`                    |
| An outside system | `system … tag "external"`   |
| A data centre     | `group … tag "on-premises"` |

## The theme

`theme gcp:google`, in a view or for the whole document, draws Google's colours. Its lines are
blue, and a tag changes one:

| Tag           | The line |
| ------------- | -------- |
| `"secondary"` | Grey     |
| `"success"`   | Green    |
| `"failure"`   | Red      |
| `"optional"`  | Dotted   |

The theme also gives an external system its fill.

## What the importers write

### PlantUML

The PlantUML importer reads the macros of three icon sets as products: the standard library's
`gcp1` and `gcp2026`, and the older gcp-icons.

- `CloudRun(api, "API")` is written `api = gcp:cloudrun "API"`.
- A third argument is the classifier: `Cloud_SQL(db, "Orders", "PostgreSQL")` gives
  `classifier "PostgreSQL"`. One that only repeats the product's name is dropped.
- A product that Google has retired, such as `CloudTestLab`, is written as a `gcp:product` with
  its category, and the old name as its classifier.
- A category icon, such as `Networking`, is written as a `gcp:product` with its category.

### Structurizr

An element with a tag of one of Structurizr's two Google Cloud themes is read as that product's
kind, and the tag is dropped. The tag is `Google Cloud Platform - Cloud Run` in one theme and
`Google Cloud - Cloud Run` in the other. A technology that only repeats the product's name is
dropped too.

Three things stay as they are, and keep the tag:

- A person stays a `person`.
- An instance stays an instance of what it was.
- A deployment node that says how many `instances` it has stays a `c4:node`.

### draw.io

The draw.io importer reads the icons and zones of draw.io's Google Cloud palettes as this
library's kinds, on a page that draws one of their shapes:

- A product's icon is the product: `shape=mxgraph.gcp3.cloudsql` is a `gcp:cloudsql`.
- A category's icon is the product that its label names: Docs over Firestore is a
  `gcp:firestore`. With no product in the label it is a `gcp:product` with that category.
- A pale box without an outline is the boundary that its fill stands for, such as a `gcp:region`.
- A line drawn as the theme draws a tag gets that tag: a grey line gets `tag "secondary"`.

The draw.io export writes the kinds back as draw.io's Google Cloud icons and zones. It leaves out
a product's classifier and the theme's colours for lines.
[draw.io's Google Cloud shapes are read as the gcp kinds](../decisions/drawios-google-cloud-shapes-are-read-as-the-gcp-kinds.md)
has the whole mapping.

### The retired plantuml-gcp

`plantuml-gcp` drew PlantUML's Google Cloud names as icon boxes. It was retired for this library,
and an `import "plantuml-gcp@…"` gets a warning that says to write `import "gcp"`.

## Licence and source

The icons are Google's, as Google publishes them for diagrams. They carry no licence of their
own, so the library's licence is `LicenseRef-Google-Cloud-Icons`, which the licence check allows
for this library only
([The two vendor exceptions](licences.md#the-two-vendor-exceptions)).
`assets/builtin/gcp/NOTICE` has the details.

[DiaDraw's code](../guide/code.md#libraries-that-a-script-writes) says which scripts write the
library.
