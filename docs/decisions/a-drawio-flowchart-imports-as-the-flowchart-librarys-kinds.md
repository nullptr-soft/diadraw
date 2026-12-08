# A draw.io flowchart imports as the flowchart library's kinds

The design in "Semantic flowchart model for DiaDraw" (December 2026) gave Ecma-4's and ISO 5807's
flowchart symbols a `flowchart` library of 27 element kinds and 5 line kinds ("The flowchart
library" above). A draw.io flowchart
came in as `process` with a `shape` on every symbol, so the import kept the drawing and lost what
each symbol says. Reading the symbol as its kind puts the meaning in the model and leaves the look
to the presentation (principle 1), in the flowchart's own words, not draw.io's stencil names
(principle 6).

- **A symbol from draw.io's Flowchart palette is a kind.** The palette's symbols map to the
  library's kinds (`data` → `fc.data`, `sequential_data` → `fc.tape`, `multi-document` →
  `fc.documents`, `delay` → `fc.delay`, the annotations → `fc.comment`, …), and the import writes
  `use "flowchart@^1" as fc` (`fc2` when the drawing already has an element called `fc`). A library
  kind draws its own symbol, so the element gets no `shape` and none of the shape's style keys;
  draw.io's style stays in `drawio.style` for the export. The palette's connectors, loop limits,
  logic junctions and block arrow are not mapped here (below).
- **The four flowchart words stay built in.** Process and decision symbols are `process` and
  `decision`, and keep draw.io's shape as their look. A terminator is `start` when flow lines only
  leave it, `end` when they only arrive at it (a comment's line is no flow), and otherwise its
  English label says (`End`, `Stop`, …), the palette's language.
- **Generic shapes are read only on a flowchart page.** The palette also draws with draw.io's
  plain shapes (a parallelogram for data, `shape=process` for a predefined process, a hexagon, a
  card, a tape, an upside-down trapezoid). They mean a flowchart symbol only on a page that has a
  shape no other palette draws, or a decision diamond beside a parallelogram, a predefined process
  or a hexagon, and that is neither a UML nor an entity relation page. Of the 304 files in the
  draw.io corpus, 5 change, 4 of them flowchart templates.
- **Lines:** a line between a comment and any other element is `fc.annotates` and runs from the
  comment, whichever way it was drawn; a double arrowhead is `fc.transport`; and a dashed flow with
  an arrowhead between two steps (Ecma-4's "beyond the time scale") is `fc.deferred`. A plain flow
  line, and a line between two comments, keeps no kind.
- **Drawn as draw.io drew it**: a kind's own look (`fc.annotates` dashed without arrowheads,
  `fc.deferred` dotted, `fc.comment`'s label to the left) would redraw a symbol or a line that
  draw.io drew otherwise. Where a kind's look sets a key, the import writes what draw.io drew:
  the cell's own value when it sets the key (its `dashPattern` too, and an empty arrowhead as
  `none`), else, when it is unset or empty, draw.io's default (`dashed=0`, `endArrow=classic`, `align=center`), as the UML
  import writes out draw.io's classic end. A pattern is written only on a dashed line.
- **Beside the UML import**: a page the UML import reads as UML reads no flowchart kinds, even
  with flowchart stencils on it (they keep their shapes, as before). On any other page a line's
  flowchart kind comes first, and a line with a flowchart kind, or from or to a flowchart step,
  reads no UML ends: the labels at its ends join its label, and its arrowheads stay as drawn.
- **Connectors are the line they stand for**: connectors (draw.io's on-page reference, or an ellipse
  with `aspect=fixed`, and its off-page connector) with one label are joined when lines go into one
  or more of them and out of exactly one, by exactly one line. Then they are not imported as shapes:
  each line in and the line out become one flow from the step before to the step after, and each
  page's view draws it with `connector "label"`, a pair of circles on one page, an off-page
  connector on each of two pages (off-page ones pair across the file by their label). One line out
  per label keeps the joined lines as many as the lines drawn; connectors with several ways out
  stand for no one line and stay shapes, as an unpaired connector does. The flow keeps the first
  half's label and look, and takes the flowchart kind the two steps and that look give an unbroken
  line (`fc.deferred`, `fc.transport`). The report names what is not kept: a second half's different
  label or look (its arrowheads, where it meets its shapes and draw.io's `html`, `jettySize`,
  `orthogonalLoop` and `rounded=0` aside, which differ on each half as the export or draw.io draws
  them), a half whose other half's step was not imported, and a line to a joined connector that is
  not a flow (a comment's, or one between two connectors). Several lines into one label each keep
  their own `connector` line, so the page after draws a connector for each. Only a line between
  two shapes joins: one drawn from a line's label leaves no step, and its connector stays a shape.
  Connectors are joined only on a page read as a flowchart, not as UML, and the connectors and the
  shapes of a page always agree on which it is.
- **Loop limits are one loop**: a loop limit and a flipped one (`flipV=1`) with the same label and
  the same parent, the only two on the page with that label, are one `fc.loop`. Its body is the
  steps on a flow from the begin limit to the end limit that lie between the two (a flow back to a
  step before the loop does not take that step in, and the search does not go on from it, so it
  covers the loop's own area); it owns them as its children, and its pin takes in both limits and
  the body. Lines into the end limit or out of it are the loop's. The loop draws a flow from its
  begin limit to each step of its body that no flow in the body reaches, and to its end limit from
  each that no flow in the body leaves, so an unlabelled line drawn there is dropped, and the note
  counts it; any other line between the loop and its body (a labelled one, a break from a step that
  goes on in the loop) cannot be drawn by the loop, and the report says it is not kept. Loops in
  each other's bodies own steps by the inner one, and two that would own each other are not both
  loops. The export's loop, an unlabelled group holding both limits, no other limits, and the body,
  reads back as the loop: the export draws a line into the loop to its begin limit and one out of it
  from its end limit, and a line between the loop and its body from its begin limit or to its end
  limit, which is read as above. A group a user drew round a chart has lines from its steps into the
  begin limit or from the end limit to its steps, and is read by its flows; a group drawn round just
  the loop reads as the export's. A loop keeps no `drawio.style`, so the export writes both limits
  again.
- **Lanes are groups**: on a page not read as UML, a swimlane inside a swimlane (a pool) is a lane
  when it does not stack its children (a stacked one is a list), holds no unstacked swimlane itself
  (then it is a pool), and either the page draws a flowchart or the lane has draw.io's lane look:
  the lane or its pool titled at the side (`horizontal=0`), or the pool stacking its lanes, as
  draw.io's pool and lane shapes draw them. Elsewhere a swimlane in a swimlane is draw.io's titled
  container in another (an architecture diagram's boxes), and stays a container of its children. A
  lane is a `group` drawn as a swimlane, and its steps are the pool's children and `in` the lane (a
  loop's steps are in its lane through the loop, and one over another lane is in that one). A step
  of a pool that lies inside a lane but is drawn as the pool's child is in that lane too. The BPMN
  importer nests a lane's nodes in a `bpmn.lane` instead, since BPMN's lanes are its own kind and
  its nodes belong to one lane each; draw.io's lanes are plain swimlanes a step can sit in or over.
  The export writes a lane's steps inside the lane's cell, whether the swimlane look is on the
  group, in a style block or the group's kind's, so the lanes come back from a round trip. It does
  so only where the import reads a lane, by the same rule: for a lane in a swimlane pool that holds
  no unstacked swimlane, with the lane look or on a page it writes with flowchart symbols, and not
  on a page with a kind of the uml library or one built on it (the import reads that page as UML,
  where a partition holds its steps). Elsewhere the lane comes back as an empty container, and its
  steps as the pool's children without their `in`. draw.io's lanes are one level inside their
  pool, so a lane is never written inside another lane: a lane that is `in` a lane is written as
  its pool's child, holds its own steps, and comes back without that `in`. A partition drawn at the
  top, in no pool, holds no cells: its steps stay at the top and come back without their `in`. A
  loop's step over another lane than the loop's is written in the loop's group, and comes back
  without that `in`.
- **Not yet**: a comment attached to a line rather than a step is not read; a lane keeps its
  `horizontal=0` only in its `drawio.style` (DiaDraw draws its title at the top, as before), so off
  a flowchart page a lane whose `drawio.style` is removed loses the lane look, and with it the lane
  on the next round trip. Or, summing junction and the
  block-arrow transfer are not flowchart symbols and import as before.
