# A flowchart's loop and predefined process own their children

Ecma-4 and ISO 5807 draw a loop as two loop-limit symbols that share a name, and a predefined
process as a box with bars whose steps are charted elsewhere. In the model both are ownership: a
`fc.loop` element whose children are its body, and a `fc.predefined` element whose children are
its definition. The pair of limits can then never mismatch, and a call can never drift from what
it calls. ("Semantic flowchart model for DiaDraw", decisions 4 and 5.)

- **A loop is drawn by its shape, `looplimit`.** The base shape is the limit, a box with its top
  corners cut. An element of that shape with children is drawn round them as the loop: the begin
  limit above them and the end limit, flipped, below, each with the loop's name, and the layout
  leaves room for both. The flow lines from the begin limit into the body and from the body to
  the end limit are drawn too, to each child no line inside the loop enters or leaves: they are
  what ownership already says, so writing them as relationships would say it twice. Lines into
  the loop reach its begin limit and lines out of it leave from its end limit, since they reach
  the loop's box. draw.io gets the loop as draw.io users draw one: an unpainted group with a
  loop limit at its top and a flipped one at its bottom, and the lines go into and out of those.
- **A kind can be closed** (`closed: true` in a library's manifest; principle 8: any library can
  say it). A closed element's children are its definition: a view of everything leaves them out,
  `*` and the kind and tag selectors alike, so the main chart draws the element as itself and the
  lines into its definition reach it; `view … of` the element draws the definition, and a view
  that names a step shows it. Without this, `view main { include * }` would draw every subroutine
  open inside its call. A kind built on a closed kind is closed. A kind or tag selector that picks
  only elements inside a closed one is idle and gets the usual warning (principle 4).
- **What would go unseen gets a warning** (principle 4): a closed element with children that no
  view draws inside (neither `view … of` it nor a view that names a step in it), whose definition would then be drawn nowhere, and a line between a loop
  and a step inside it, which says again the flow the loop draws already (and would be drawn
  beside it). The line still counts, so a step it reaches gets no second flow line from the limit.
- **Lines into and out of a loop land on its limits**, on the top and the bottom, from whatever
  side the layout brings them: the loop's box is not painted. The layout gives a loop two ports,
  its begin limit on the north side and its end limit on the south, and its lines go to them, so
  every engine routes them once, round the loop and the other shapes, as it routes any line on a
  port: a loop-back from a decision below goes up beside the loop and comes into the begin limit
  from above. One function, `route_line`, routes every line an engine does not route itself (the
  layered fallback, placement, a fixed layout and the reroute after a pin), so each goes round the
  loop the same way; a fixed layout draws a loop's lines orthogonal, where it draws others
  straight. Lines that share a limit spread over its narrowest width, so each lands on it. Where shapes stand so close that a stub of a line held to a side (a port's) falls in another shape's margin, the router also tries narrower margins, each at a bend's cost, rather than going round far away or through them; every other line keeps the full margin, so diagrams without such lines route as before.
- **Not done**: a document with no view of its own gets no view of a closed element's
  definition, as it gets one for each scenario (the warning says what to add); a document cannot
  yet declare a closed kind of its own, only inherit one (a kind built on `fc.predefined`); the
  warning about a line between a loop and its body knows a loop by its built-in library kind, not
  an element given `shape looplimit` or a kind on disk drawn as one, which lowering cannot see;
  a loop limit the draw.io importer cannot pair (see the importer's section below) is read as
  `looplimit`, so an end limit (`flipV=1`) on its own is drawn with its top corners cut; and
  lines that share a limit outside the
  layered engine's own routing come in at its middle together, as lines routed round shapes may
  run together anywhere.
