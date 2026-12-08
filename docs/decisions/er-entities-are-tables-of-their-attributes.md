# ER entities are tables of their attributes

The `er` library draws Chen's and crow's foot ER from one model (the "Semantic ER model" design,
decisions approved by the owner). An entity is a `table`, its attributes are child elements drawn
as its `row`s, and a line written to an attribute leaves the table from that row.

- **Attributes are children** (the owner approved this exception to principle 2 for the design):
  an attribute has a key, a type, facts and lines of its own, which a compartment line cannot
  carry. The er kinds declare no compartments, so an `attribute "…"` line on an entity is the
  compartment check's error, as on any kind that does not declare it.
- **What an attribute is, is a kind fact** (principles 1 and 3): `key`, `partial`, `foreign`,
  `alternate "AK1"`, `multivalued`, `derived`, `optional`, and `identifying` on a relationship,
  in the kind-facts construct. A category states `complete` and `overlap`; whether it is a union
  is read from its lines (they share their source), not written. `foreign` is a bool, not a
  reference, because the line from the attribute already says what it refers to. A document
  writes them as kind facts (`key true`, `alternate "AK1"`), which the library declares and
  draws. `er.attribute` keeps the name the design
  gave it, although UML's `attribute` clause has the same word: one is a kind behind a library's
  alias, the other a clause.
- **The notation is the library's data** (principle 8): a kind's `marks` (PK, FK, AK in the row),
  `factStyles` (a key underlined, an identifying line solid) and a relationship kind's
  `endArrows` (each multiplicity drawn as a crow's foot). Another notation for the same model is
  another library or theme, not new syntax. Style blocks still win over all of it.
- **A weak entity is derived, not written**: it is the dependent end of an `identifying`
  relationship, so the model cannot say it twice and disagree.
- **Multiplicities are PR #122's end multiplicities**: `1`, `0..1`, `1..*` and `0..*` draw
  their crow's feet; `*`, `N` and `M` mean many with the optionality unstated, and draw the
  plain many foot. Any other text (`3`, `2..5`) stays text at the end.
- **Rows belong to their table**: no engine lays them out, the table is sized to them and places
  them; a `pin`, `size` or `rotate` on a row, and a `route` for a line to one, is reported as
  ignored, and the canvas does not move or size one. A port on the table sits on its edge as on
  any element; a table holding anything else but rows, a port on a row included (a row has no
  edge of its own), is an ordinary container. A line to a row drawn as connectors leaves from the
  row's side too.
- **A table or a row takes no compartment lines** (principle 4: nothing written is dropped
  silently), whatever its kind declares: its rows, and the rows set in under a row, are elements
  inside it. A compartment declared on such a kind is a warning (in a
  document and in a manifest), and a line in one is an error, the same in the text, the inspector
  and `diadraw check`.
- **Not done**: Chen's notation (diamonds and ovals), and an ER importer or exporter beyond
  draw.io's (see the next entry). Categories and arcs were placeholders here; they are drawn from
  their lines since (see "A category set and an exclusive arc are shapes drawn from the lines `in`
  them").
