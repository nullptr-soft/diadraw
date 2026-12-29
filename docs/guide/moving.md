# Moving boxes

Drag a box to move it. It stays where you let go, in every view, whatever its layout, unless it
goes [into another container](#moving-a-box-into-a-container). Letting go writes one line into the
view:

```
view main {
  include *
  pin db at 262, 246
}
```

Like a `size` or a `rotate`, the line belongs to that view only, so the same element can sit in
different places in different views. In an automatic layout the other boxes are still arranged
by the algorithm; any box the moved one lands on is pushed aside and the lines touching it are
rerouted. Drag the same box again and its `pin … at` line changes to the new position.

While you drag, the box snaps into line with the boxes around it, and guide lines show what it
lines up with. See [Alignment guides](alignment-guides.md).

## Placing by the neighbours

Hold Option (Alt on Windows and Linux) while you drag to place the box relative to the others
instead. While you drag, the line it would write is shown above the box:

- If it stays in its own row (its column when the view flows sideways) and lands at another
  place among the boxes there, the drag writes `order`: the box with the boxes it passed and the
  one it now lies beside. Dragging `cache` of `api db web cache` between `api` and `db` writes
  `order api cache db web`.
- If it lines up with another box, within 14 pixels, the drag writes
  `align api db horizontally` (or `vertically`).
- Otherwise it writes `pin db right of api` (or `left of`, `above`, `below`) against the nearest
  box.

Those lines keep their meaning when the layout changes, so they suit diagrams that keep
growing. If the line is already true, for example two boxes that already share a row, the box
stays where the layout had it.

The row is the band the box covered before the drag, and its boxes are the others the layout
lays out with it: in the same container or group, and in the same lanes. Radial and force
layouts have no rows, so there the drag writes `align` or `pin`. An `order` drag keeps a `pin`
above or below (beside, when the view flows sideways) and an `align` along the row, which still
hold, and takes the box out of an `align` across the row and of the `order` lines that named it
before, since those said where it was; a line left with a single name goes. When the last of
those `order` lines still has the box's new neighbours side by side, the box goes back into
that line instead of a new one: dragging `db` between `api` and `web` turns
`order api web cache db` into `order api db web cache`. The label shown while you drag is the
line on its own, before it goes into another.

In a `layout fixed` view the drop always writes `pin … at`, Option or not. See
[Drawing by hand in fixed views](fixed-views.md).

## Selecting and moving several boxes

Click a box to select it. Shift-click (or Command-click on macOS, Ctrl-click on Windows and Linux)
adds a box or a line to the selection, or takes it out again. To pick out a region, press on an
empty part of the canvas and drag a band over it: everything wholly inside the band is selected,
boxes and lines alike (hold Shift or Command/Ctrl to add to what is already selected). On the
canvas, Command-A (Ctrl-A on Windows and Linux) selects everything in the view, and Escape or a
click on empty canvas clears it. Clicking one of several selected boxes, without dragging, selects it
alone.

Drag any one of the selected boxes and they all move together, keeping their places relative to
each other; the outline of each is shown where it will land. Letting go writes a `pin … at` line
for every box, as one change, so a single Undo puts them all back:

```
view main {
  include *
  pin api at 262, 120
  pin db at 262, 246
}
```

A group always lands where you let go: Option (Alt) does not place it by its neighbours. In a
`layout fixed` view, a line whose two ends both move keeps its shape, because its bend points move
with it. Delete (or Backspace) removes everything selected from the file;
[**Remove from this view**](what-a-view-shows.md#removing-a-shape-from-one-view) leaves it out of
this view only.

Pressing inside a container selects the container rather than starting a band, so start a band
outside it, or select its boxes with Shift-click.

## Moving a box into a container

Drag a box over another box and let go, with the pointer inside it: the box moves into it.
That box may already hold others or hold nothing yet, which makes it a container. While you
drag, the box it would go into is outlined and the dragged box says `into Shop`; with boxes
inside boxes, the smallest one under the pointer is the one. A person, a decision, a UML actor or
any other element [that can't contain others](../dsl/ports-and-groups.md#what-can-contain-other-elements)
takes nothing in: over one, the box goes into the container around it. Nor do ports, tables and
their rows, adornments, boxes drawn on another box's edge and the frame of a
`group "Backend" { … }`: to put a box in a group, move its declaration there in the text. Drag a
box off the container it is drawn in, onto empty canvas, and it moves out, to the container around
that one or to the top level (`out of Shop`). Its declaration moves in the text, last in its new
container, with the comment at the end of its line and the comments right above it, and
everything that names it follows its new id:

```
model {
  shop = system "Shop" {
    db = database "Orders"
  }
  edge = system "Edge" {
    cdn = container "CDN"
    web = container "Web app"  // the storefront
  }
  edge.web -> shop.db "writes"
}
```

Here `web` was dragged from `shop` into `edge`, so `shop.web` became `edge.web` in the line, in
every view's `route`, and in every other reference; what it holds moves with it. The layout places
it in its new container, with or without Option (Alt), so no `pin` is written, and what placed it
before goes: its own `pin`, a `pin … at` on anything inside it, a `pin` between it and a box it left
behind, and its name in an `align` or `order`. That is so in every view that drew it where it was,
except a sequence view, which keeps the order of its lifelines, and a `layout fixed` one, which
keeps its pins. Its `size` and `rotate` stay. Drag it again inside the container to place it there.
Dropped in a `layout fixed` view, which has no automatic places, the box is pinned where you let go.
A box cannot go into itself or into a box it holds, nor into a container that already holds a box of
the same name. When its name would hide another element from a line written in the new container (a
`web` there meant the top-level `web`), that line names the other one from the top level instead,
`.web`. When the text cannot be changed in place, the move is refused rather than printing the whole
file: when a view names a scenario inside it (move it in the text then). The status line says why.
Ports, a table's rows, adornments and boxes drawn on another box's edge stay where they are (a drag
only moves them), several selected boxes move together without changing containers, and sequence
views do not move boxes between containers. Undo puts it back.

## Putting a box back

Delete its `pin`, `align` or `order` line from the view, and the layout places it again.
