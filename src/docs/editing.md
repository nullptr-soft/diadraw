# Editing

This page follows a gesture on the canvas until it is text.

## The session

dd::editor::Session is an open document. It has the text, its parse, the model, and the last
geometry of each view. A user interface talks to it in two ways:

- `set_source` when someone types.
- A gesture function when someone uses the canvas: `drop`, `connect`, `resize`, `create`, `remove`,
  `rename_element` and so on.

Both end the same way: the session moves to the new text and tells its listener. The app redraws
from that event and does not care which side made the change. So the two panes cannot drift apart.

Each gesture is a short function with the same shape:

1. Work out what the gesture means, as a dd::Operation. Often it means nothing, such as a box
   dropped where it was. Then stop.
2. dd::dsl::update_source writes it into the text (see [Writing: patches](text.md)).
3. Lay the view out, starting from the last geometry.
4. Settle hints that now contradict each other (below).
5. Adopt the new text and tell the listener.

The last geometry stays useful even when ids change. After a rename the session changes the ids in
it, so the diagram does not jump.

## What a drop means

Someone drags a box and lets go. In a `layout fixed` view that is simple: `pin web at 120, 80`. In
every other view the author should get a wish that survives later edits, not a coordinate.
dd::editor::hint_for_drop looks for the best one, in this order:

1. **Order.** The box moved past others in its row: `order api web db`, with the boxes it passed.
2. **Align.** Its centre is within 14 pixels of another box's centre line: `align api web`. The
   nearer of two wins.
3. **Pin.** Otherwise, `pin web right of api`, against the nearest box, on the side that differs the
   most.

The new hint replaces the older ones that placed the same box.

## No hint may be left that cannot be met

Suppose the text says `pin web below api`, and someone drags `web` above `db`. If both hints stayed
and could not both hold, one of them would be dead text with a warning.
[The rule](../../docs/decisions/a-gesture-leaves-no-hint-unmet.md) is that the edit that causes a
contradiction also removes it, so that a single undo brings back both.

But which older hint is to blame? `Session::settle_hints` ([settle.cpp](../editor/src/settle.cpp))
finds out by trying:

1. Lay out the result. If every hint is met, and no box in an `order` was dropped at a point, done.
   This is by far the usual case.
2. Hints that were unmet _before_ the edit were written that way by the author. Leave them.
3. Take out what can never be met, such as a hint about an element the edit removed from the view. A
   box dropped past the others of an `order` leaves that `order` too, even though the layout could
   keep it: it would do so by moving the others, which is not what the drag says.
4. Take the edited boxes out of the older hints that are now unmet. If that helps, keep it.
5. If the new hint itself is unmet, some older one is in its way. Take the edited boxes out of
   **all** older hints that tie them to something. If that helps, not all of them were guilty. So
   put them back in groups, first by halves, then quarters, and so on, and leave each group in if
   all is still well.
6. If the new hint puts a box beside one that is pinned at a point, and is still unmet, as when
   there is no room there, take that pin out. If that helps, keep it.

Each try is a full layout, so the number is limited: at most 18 for one edit, 22 for a layer command. What remains is
written into the text together with the edit itself.

## Alignment guides

While a box is dragged, lines appear where its edges or centre match those of another.
dd::canvas::GuideIndex sorts all left edges, centres and right edges once, when the drag starts, and
the same for the vertical direction. For each movement of the mouse, three binary searches in each
direction find the nearest match. That keeps up with the mouse in large diagrams. Where two matches
are equally near, an edge beats a centre.

## Renaming, moving and grouping

An id is a path, so renaming `shop` changes `shop.web`, the lines `shop.web->db`, hints, views and
scenarios. dd::editor::rename_element works out all ids that follow from the new one, and refuses a
name that would make some other reference mean something else.

A `group` block has no name of its own in the text. Its id is worked out from the titles and their
order: `Backend`, `Backend/Data`, `Backend#2`. So making a group, dissolving one or changing a title
can change the ids of others. [group_ids.cpp](../editor/src/group_ids.cpp) works them all out as
reading the new text will. In the text, a new group is written where the first of its declarations
is, and the others move up to it ([patch_groups.cpp](../dsl/src/patch_groups.cpp)).

A box dropped on a group's frame or off it is an op::MoveElement, as one dropped into a container
is. Its lines go to the end of the group's block, or right after the block it leaves
([patch_move.cpp](../dsl/src/patch_move.cpp)). Comments and strings on several lines go along and
keep what they say ([patch_lines.cpp](../dsl/src/patch_lines.cpp)).

## Testing gestures

A gesture script is a text file with one step to a line, such as `select shop` or `drag db 300 0`.
dd::canvas runs it against an app and writes down what happened, and the log is compared with the
expected one. The scripts are in `src/apps/shell-tests`, and
[the end-to-end runner](../apps/e2e/README.md) plays the same ones against the real apps.
