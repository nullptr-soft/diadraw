# A dragged decoration is pinned at a point

- **A drop writes `at X, Y`.** Dragging a note, text or legend, or a box placed `at` a point, on
  the canvas, and letting go over no element, writes the decoration's own `at X, Y`, its top-left
  corner in whole diagram units, in place of its anchor (`below db`). Its size and its look stay.
  The owner chose this over a hint: a decoration is placed after the layout and never moves an
  element, so a point is what a drop means for it, and `at` was already one of its anchors (no new
  construct, principle 2). The coordinates are in the view, not the model (principle 1), and only
  the decoration's line changes (principle 5).
- **What pinning costs.** A note pinned at a point is no longer attached: it loses its dashed line
  to the element, does not follow the element when the layout moves it, and is not removed with
  it. Dropping it on the element attaches it again
  ([the decision](a-decoration-dropped-on-an-element-is-attached.md)).
- **A box around elements is not dragged.** It is drawn around their boxes and goes with them; a
  drag from inside it draws a selection band, as on empty canvas.
- **Selected by index, in one view.** A canvas selection names a decoration by its index in its
  view's list. The canvas keeps it selected while the same view draws a decoration of the same
  kind and text at that index (so a drag keeps it), and drops it when another view is shown or
  an edit puts another decoration there, so Delete never removes one that was not selected.
- **Every canvas.** The shared C++ canvas (macOS, GTK, Windows) and the web canvas select, move
  and delete decorations alike; the `decorations` gesture script checks them in each app.
