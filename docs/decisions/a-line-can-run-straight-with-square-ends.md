# A line can run straight with square ends

`edgeStyle perpendicular` (Straight+ in the apps' Routing pop-up) draws a line as three parts: a
16-pixel stub square out of each end's side, and one straight segment between the stubs' tips,
through any bend points. `edgeStyle none` (Straight) draws one straight segment, now in every
layout, not only in fixed views. The owner asked for both in December 2026, as the first of the
routings in draw.io's Waypoints menu that DiaDraw draws itself (draw.io's elbow, isometric and
entity relation routings are to follow, keeping draw.io's `edgeStyle` values).

- **The side** is the one a line from the box's centre towards the other end (or its nearest bend
  point) crosses, and the stub leaves from its middle, which lies on an ellipse's and a rhombus's
  outline too. A fixed end (`from`, `to`) leaves square to its nearest side, and a port's line
  square to the port's side; where that stub would cut through the port's owner, the part between
  the stubs is routed round the owner, unless the line has bend points. The other end, at a box
  that is not turned and whose side no hint fixes, then leaves by whichever side gives the
  shortest route round, a bend costing as much as 40 px of length: the side facing the port can
  be the one the owner blocks. A turned box turns its sides with it.
- **The value is a word, not draw.io's** (principle 6): draw.io has no such style, and the other
  `edgeStyle` values stay draw.io's, as imported files carry them (the owner's choice). An
  `edgeStyle` that is neither DiaDraw's nor draw.io's is a warning (principle 4), and the layout
  reads the same exact names: a misspelt one is drawn as the layout routes the line, and said.
- **Automatic layouts** still rank and place by these lines, then draw them from where their ends
  were placed; they do not go round other boxes, as in draw.io.
- **The stubs are not bend points.** The layout marks the route (`EdgeRoute::stubs`), so the
  canvas puts handles only on the bends between the tips and writes only those to `route … via`.
- **draw.io** gets the stubs' tips as waypoints, so it draws the line the same through them, and
  the line's style gets `diadrawStubs=1`, which draw.io keeps and ignores. The import takes off
  the first and last waypoints of a line so marked, and only of one: a line exported without
  stubs (one on a line) keeps its bends, and a tip at a turned box, which the export writes
  unturned, is not taken for a bend. Guessing tips from where they lie got both wrong.
- **Corners are one pop-up.** Curved and rounded corners apply to any routing, Straight+ too, so
  the apps' check boxes became one Corners pop-up (sharp, rounded, curved) beside Routing, which
  writes `rounded` or `curved` as before (the owner's choice).
- **Not done**: draw.io's elbow, isometric and entity relation routings, which are still drawn at
  right angles. A line to a table row keeps the row's own route.
