# A drag along a layer writes `order`

An Option-drag (Alt on Windows and Linux) wrote `align` when the box lined up with another and
`pin … beside` otherwise. A box dragged sideways within its own row lined up with that row, so it
wrote an `align` that was already true, and the layout put the box back: a layer could not be
reordered from the canvas. (A sequence view's lifelines are reordered by their own drag, which
writes an `order` of every lifeline: see
[The canvas edits a sequence by its printed lines](the-canvas-edits-a-sequence-by-its-printed-lines.md).)

- **A drop in the band the box covered, at another place among the others there, writes
  `order`.** The others are the boxes the layout lays out with it, read from the layout's own
  graph: the same drawn parent or group, and the same lanes; never a lane or a box drawn round
  its members. Radial and force layouts have no layers, so they keep `align` and `pin`. A drop
  that leaves the band, or keeps the box's place, writes what it wrote before.
- **The line names the box, the boxes it passed and the one it now lies beside**: `order b c a d`
  for `a` of `a b c d` dropped between `c` and `d`. `order c a d` would be shorter, but the
  correction pass swaps only the boxes a line names, and would draw `a` elsewhere than it was
  let go (principle 4: the line says what the drop did). The cost: the boxes it passed are ordered
  among themselves from then on, so the layout no longer swaps them to save a crossing, and a
  drag across a long row writes a long line.
- **What placed the box changes only where the move contradicts it** (principle 5). A pin along
  the flow and an `align` along the layer still hold, so they stay. A `pin … at`, a pin across
  the flow, and the box in an `align` across the layer go; the `align` keeps its other boxes.
  The `order`s that named the box lose it, since they said where it was, and a list left with
  fewer than two names goes.
- **One line per row, not a line per drag.** When the last `order` that named the box already has
  the new neighbours next to each other (or the one before last, or the one after first), the
  box goes into it there instead of a new line, as long as that line then orders everything the
  new one does. Rewritten, an `order` or an `align` keeps each name as written (`web` in a view
  of `shop`); a name it did not have is written in full, as a new line writes it.

Not done: the drag preview shows the line the drop would write on its own, not the line it may
be merged into.
