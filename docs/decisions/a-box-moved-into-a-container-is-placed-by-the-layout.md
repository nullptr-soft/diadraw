# A box moved into a container is placed by the layout

A box dragged into another container was pinned where it was let go, as any plain drop is. The
point was the pointer's, not a place chosen in the new container, and it held the container there
too: moving the container left it where it was, with a warning that a hint could not be honoured.
With Option (Alt) held, nothing was written and all was well.

- **An element that changes its parent starts at the default place in the new one.** The owner's
  rule. No `pin` is written, with Option or without, into a container or out of one: the least text
  gives the diagram (principle 7). A second drag, inside the container, places it.
- **What placed it before goes with the move.** Its `pin` would hold it where it was. A `pin`
  between it and a box that stayed behind would tie the two containers together, and an `align` or
  `order` across them says nothing any more. Hints among what it holds stay, `pin … at` lines too,
  which count from its corner ([the decision](a-nested-pin-counts-from-its-container.md)), and so do
  its `size` and `rotate`.
- **In every view that drew it where it was,** since the parent is the model's and changes in all of
  them (principle 5: only lines the move contradicts). A view that
  still draws it, in the same container as before or with none round it both times, keeps its lines,
  and so does a sequence view, where `order` is the
  order of the lifelines.
- **The `layout fixed` view it is dropped in still pins it where it was let go,** as every drop
  there does. Another fixed view gives it its default place, in the row under what is pinned in the
  new container, and writes the size its pin had as a `size`. The bends of the lines among what it
  holds go there, since they were drawn round where it was.
- **No alignment guides on the way,** except in a fixed view: the box does not land where they show.
