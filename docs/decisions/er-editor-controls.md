# ER editor controls

Every app gets editor controls for the er library, as the flowchart got them: its kinds in Add,
attributes added where they belong, the line kind a line drawn between two ER elements takes,
and each end's cardinality from a list.

- **Add > ER** lists the library's kinds by the `category` its manifest gives each (Entities and
  relationships, Attributes, Subtypes), with the `use` line written in the same change. It is one
  more library in the principle 8 exception for Add's libraries (listed there).
- **An attribute goes into the selected entity**, and beside the selected attribute, because it
  is drawn as its table's row: a kind drawn as a `row` goes into the one selected element drawn as
  a `table`, or into the parent of one drawn as a `row` (`Session::row_parent`). It is the drawing
  that decides, not the kinds' names, so a library of tables and rows gets the same. Adding into
  a row instead would nest attributes on every second Add; a composite attribute is written in
  the text.
- **A line drawn on the canvas takes its library's line kind for the two ends' kinds** (principles
  7 and 8): a relationship kind's `connects` in the manifest lists pairs of the library's kinds (or built-in kinds, such as `port`),
  `er.relates` between two entities, two associative entities or two attributes, and
  `er.participates` from an entity or an associative entity to a relationship, and from an entity
  to an associative entity. The first pair that takes the ends wins, and one that takes them only the other
  way round turns the line round. This replaces the flowchart comment's line, done by the kind's
  name until now: `fc.annotates` says `"connects": [{ "source": ["comment"] }]`, and that
  principle 8 exception is gone. `er.subtype` declares none: a line between two entities cannot
  say whether it is a subtype, so it is picked in the inspector.
- **An end's multiplicity offers what the line's kind draws** (its `endArrows`: `1`, `0..1`,
  `1..*`, `0..*`, `*`, `N`, `M`, each with what it says), for a library's kind and a declared kind
  standing for one; the field still takes any text. No new key: what the library draws is what it
  offers.
- **Done elsewhere:** an attribute's or a relationship's facts (`key`, `identifying`, a
  category's `complete` and `overlap`) are edited in the inspector's Facts field (#138), and a
  view's notation with its picker (#132). A set's or an arc's member lines are written with `in`.
