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
