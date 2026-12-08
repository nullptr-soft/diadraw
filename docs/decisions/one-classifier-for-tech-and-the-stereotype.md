# One classifier for tech and the stereotype

`tech "…"` and `prop "stereotype" "…"` said the same kind of thing, a short line beside the name,
with different rules: one was drawn under a C4 box's name and nowhere on a class, the other above
a class's name and nowhere else. The review merged them into `classifier`.

- **The word stays, defined in the reference's word list.** In UML a classifier is the element
  type itself; here it is the line UML calls a stereotype and C4 a technology.
- **It repeats, as `tag` does**: `classifier "entity" classifier "Java"`. The model keeps a list,
  `classifiers`, on elements and relationships. A class no longer tells what it is from what it
  is built with, since both are classifiers.
- **The kind's notation draws it, on every kind**: several values share one line,
  `«entity, Java»` above a class's or an object's name, `[React, TypeScript]` under any other
  element's name and a relationship's label, and `Shop [Kubernetes]` on a boundary, where a
  kind's own stereotype (`[queue]`, `[container]`) is the default.
- **No old spelling is kept.** DiaDraw's few users know the DSL changes, so `tech` is an unknown
  clause that suggests `classifier`, `prop "stereotype"` is an ordinary property, and model JSON
  has `classifiers` only. The importers write classifiers: PlantUML stereotypes and C4
  technologies, and Structurizr technologies.
- **The inspectors** have a Classifiers field, comma-separated as Tags is, with the document's
  classifiers to pick from. Changing one classifier rewrites its clause where it is written.
