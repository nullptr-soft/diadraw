# A database and a queue are kinds

The review asked how a C4 database is written: the `database` kind, a tag with a style rule as in
Structurizr, or a local kind based on `container`. It decided on the kind.

- **`database` is the kind, and `queue` is a new built-in one** (drawn as a queue). Twelve kinds
  are built in. The C4 level comes from nesting, so a database inside a system is at the
  container level without being a `container`; the kind says what the element is. A tag with a
  rule would be the notation written out by hand in every file, which the looks decision
  removes.
- **`include container` and `style container { … }` no longer pick a database or a queue.**
  Select them by their own kind.
- **The C4-PlantUML importer writes `ContainerDb`, `SystemDb` and `ComponentDb` as `database`, and
  the `…Queue` macros as `queue`; the Structurizr importer does the same for its cylinder and
  pipe shapes (a bucket, drawn as a cylinder, is a data store too, so it is a `database`), but a
  person or a deployment or infrastructure node keeps its kind and the outline. Plain PlantUML `queue` is a
  `queue`, and a draw.io cylinder on its side comes back as one. The samples, the tutorial and
  the docs write `db = database "Orders DB"`.
- **The themes colour a queue as they colour a database**, so a C4 diagram's queue keeps its
  container look.
