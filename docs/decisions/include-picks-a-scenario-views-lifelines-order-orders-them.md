# `include` picks a scenario view's lifelines, `order` orders them

In an ordinary view `include web api` draws exactly those elements. In a view of a scenario the
same line put `web` and `api` first and then drew every other participant the steps named, so
`include` both chose and ordered, and chose differently from everywhere else. The language also
had `order` for the order of elements, which a sequence ignored. The review of December 2026
(2.2) found this against principles 2 and 3: two constructs for ordering, and one word with two
meanings.

- **`include` picks exactly what it lists, in every view.** A scenario's view without `include`
  draws every participant the steps name, as an ordinary view without one draws everything in
  scope; with `include` it draws what the list picks, `*` and kind selectors included, and no
  other participant. `exclude` still leaves one out of either.
- **`order` orders the lifelines.** `order user web api` puts those lifelines in that order, left
  to right, as it puts elements in that order in a layered view. Without `order` the lifelines
  come in the order the steps first name them (any step: a message, an activation, a note),
  then any other element the view draws. A lifeline an `order` puts before another is pulled
  forward to just before the first lifeline that must follow it, and the others keep their order
  among themselves. As in a layered view, `order` orders each two names next to each other in
  it, so a name the view does not draw breaks the chain. Where two `order` lines contradict each
  other, every lifeline is still drawn once, and the one not followed is reported as any layout
  reports a hint it cannot follow. On the boxes `order` is the layered layout's, as before.
- **A participant the view leaves out is warned about.** In a sequence its steps are not drawn,
  so each participant the steps name and `include` does not pick gets a warning at the `include`
  line, which says to add it or to leave `include` out (principle 4). A participant the view
  excludes keeps its own warning. On the boxes, a message whose end is not drawn at all has its
  warning already, and one drawn at an ancestor is how the view zooms out.
- **An `include` that would have ordered the lifelines is warned about.** In a sequence view
  with no `order`, an `include` whose names, first and in its order, would give other lifelines
  than the view draws (the names a wildcard or selector stands beside too) gets a warning that
  shows the `order` that keeps the drawing (`order api web user`), or says to list them in the
  order they are drawn. An older file that listed the lifelines to order them, all of them or
  some to put them first, is told what changed and how to keep its drawing (principles 4 and
  9). It is a migration aid: an `include` that lists its lifelines out of their order is valid,
  so the warning can go at 1.0.0, once files no longer carry the old meaning.
- **The importers write `order`.** An importer that lists a sequence's lifelines in the order it
  read them (draw.io, PlantUML, Structurizr) now leaves `include` out, unless it lists
  an element no step names, and writes `order` where the steps alone would put the lifelines in
  another order.

The language is before version 1.0.0, so the old meaning is replaced outright. It is a warning,
not an error, since `include` is still the right word for what it now does, and the file still
draws.

A drag of a lifeline's head on the canvas writes `order` with every lifeline in its new place
(see [The canvas edits a sequence by its printed lines](the-canvas-edits-a-sequence-by-its-printed-lines.md)).
