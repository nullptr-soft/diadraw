# Resizing and bend points in fixed views

- **Bend points only in `layout fixed` views.** Elsewhere routes come from the layout. (Resizing
  now works in every view; see "Size and rotation in every view" below.) A fixed view ignores relative hints, so a drag there always
  writes `pin … at` (as Alt does elsewhere) and keeps the size the pin had.
- **A canvas edit rewrites its hint in place.** A new `replaceHint` operation (its inverse is
  another `replaceHint`) lets a resized or moved node's `pin … at` and a rerouted edge's `route`
  change where they stand, keeping the trailing comment and the subject as written (`pin web`
  in a scoped view, a route by its name or its ends); only the coordinates are reprinted. A drop
  that changes the sort of hint (a `pin … below` becoming an alignment) still removes the old one and appends.
- **The canvas reports all bend points.** A drag sends the edge's inner points with one moved,
  added or removed; the session writes them as `via`, keeps `from` and `to`, and removes a route
  left with nothing in it. The shared C++ canvas and the web canvas implement the same handles,
  so every shell behaves alike.
- **An end of a line is fixed by dragging it along its box.** The end handle that reconnects a
  line does it: let go near the border of its own box, the end is written there as `from` or `to`,
  the words the language already has for it (principle 2); let go well inside, the word goes
  again. A second handle beside the first would be hard to hit, and dropping an end on its own box
  did nothing before. Brought back to where it was, the end stays free, so a drag that is thought
  better of writes nothing. Reconnected, an end that was fixed is let go: its place was one on the
  box it left, and on the new one it could lie beside a diamond or move a port.
- **What is written is a place on the box, not on the page:** fractions of it, rounded to four
  digits, so that the end keeps its place when the box is moved, resized or turned. On a diamond,
  an ellipse or a circle it is a point of the shape (the core names those outlines with the
  rendered view), since one on the box beside the shape would end the line in the air.
- **A fixed end does not turn off going round the boxes.** A right-angled line with a `from` or
  `to` and no bend points used to run straight to the other box, through what was in its way and
  its own box too, so fixing one end on the canvas would have spoilt the line. It is now routed
  from the fixed end as from a port, also when its other end is a port or a loop's limit. Files that
  already have such a route draw it differently; one with a `via`, one at a turned box, and one
  with a draw.io look of its own under the `drawio` theme draw as before.
