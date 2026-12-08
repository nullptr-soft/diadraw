# DSL consistency fixes that break no file

A review of the DSL's consistency (November 2026) set two guiding principles: separate the model
from its presentation, and one construct for each purpose. Those two and seven more, with their
tests and standing, are in [dsl-principles.md](../dsl-principles.md). These changes come first because every
existing file still parses and means the same. Two things draw differently: steps that were
silently dropped are now drawn, and the BPMN and notation kinds that drew as plain boxes now draw
their own shapes (see the last item).

- **Nothing fails silently.** A line that does nothing, or something else than it says, gets a
  warning: a style key one or two letters from a known one (unknown keys still pass through, as
  draw.io's must), a word where a style key takes a number, a style block for a kind nothing has,
  a clause or a view statement written twice, steps in a view with another layout, a participant
  the view excludes, and a scoped view that shows nothing.
- **Syntax errors say what was expected.** The parser's error nodes sit in the tree where the
  statement broke, so lowering reads the statement and the child it stopped at to say what was
  missing, and names the token it found once, quoted whole. One error per line: what follows a
  mistake on its line is a consequence of it. Hints cover the habits of Mermaid, PlantUML, D2,
  Structurizr and CSS users. A block ends at a line that starts a top-level statement, so a
  missing `}` is one message and the next block still parses; no valid file has such a line
  inside a block, except a view's own `theme`.
- **A view of a scenario implies `layout sequence`** (it was once a view's `sequence` block), and
  the lifelines include every participant the steps name, unless the view excludes it. Before, such steps were dropped without a message.
- **`route` names its line as other hints name elements:** by its ends in the view's scope, with
  `#n` for the n-th line between them in declaration order (D2 indexes parallel lines the same
  way), by a relationship's name, or by the quoted id. Canvas edits still write the quoted id;
  writing names there is a later step. A route by its ends follows element renames through the
  source map's references; a reconnect rewrites it to the new id.
- **`true` and `false` in inline styles** read as `1` and `0`, as style blocks read them. The
  one reader, `parse_style_text`, does it, so the inspectors and the parser agree.
- **`include` and `exclude` select as style blocks do:** a kind, `tag "…"`, or both. The model
  keeps selectors as strings (`kind:container tag:legacy`), which no element id can be, so JSON
  and hosts are unchanged. A name that resolves to an element stays an element.
- **Every built-in kind draws its own shape** (the table in docs/dsl.md), so `gateway "Valid?"`
  is a rhombus without `shape`. Before, `event`, `task`, `subprocess`, `gateway`, `data`,
  `annotation`, `pool`, `lane` and `conversation` drew as boxes unless a `shape` or a library said
  otherwise, so such files now draw (and lay out, and export to draw.io) with these shapes. The
  kind list and the base shapes now live once, in the renderer,
  for the parser, the language server, the inspectors and the MCP reference. A `shape` that gives
  a kind whose outline is its meaning (person, decision, start/end/event) another such outline is
  a warning; local kinds, which would let a document define its own, are a separate change.
