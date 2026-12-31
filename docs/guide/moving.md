# Moving boxes

Drag a box to move it. It stays where you let go, in every view, whatever its layout. Letting go
writes one line into the view:

```
view main {
  include *
  pin db at 262, 246
}
```

The line belongs to that view only, like a `size` or a `rotate`, so the same element can sit in
different places in different views. Drag the box again and its line changes.

What a drag writes depends on what you drag, and where:

| You drag                                        | It writes                                                                                       |
| ----------------------------------------------- | ----------------------------------------------------------------------------------------------- |
| A box                                           | `pin … at`, where you let go                                                                    |
| A box, holding Option (Alt)                     | `order`, `align` or `pin`, [by its neighbours](#placing-by-the-neighbours)                      |
| Several selected boxes                          | A `pin … at` [for each of them](#selecting-and-moving-several-boxes)                            |
| A box onto another box, or off the one it is in | Nothing in the view: the box [changes its container](#moving-a-box-into-a-container) in `model` |

While you drag, a label above the box says what letting go would write, such as `at 262, 246`.
The box also snaps into line with the boxes around it, and
[guide lines](alignment-guides.md) show what it lines up with.

In an automatic layout the algorithm still arranges the other boxes. Any box the moved one lands
on is pushed aside, and the lines touching it are rerouted. A box with a `pin … at` of its own is
never pushed, so two pinned boxes can lie over each other.

In a container, the point counts from the container's top-left corner:

```
view main {
  include *
  pin shop at 200, 100
  pin shop.web at 40, 60
}
```

Here `web` is 40 to the right of `shop`'s left side and 60 below its top. Moving `shop` takes `web`
along and changes only the line of `shop`.

Inside a [turned container](resize-and-rotate.md#turning-a-container) the box follows the pointer
too. Its `pin` says where it is before the turn.

## Placing by the neighbours

Hold Option (Alt on Windows and Linux) while you drag to place the box relative to the others
instead. Where it lands decides the line:

| Where the box lands                                                                | The line it writes                                                             | The label while you drag            |
| ---------------------------------------------------------------------------------- | ------------------------------------------------------------------------------ | ----------------------------------- |
| At another place in its own row                                                    | `order`, with the boxes it passed and the one it now lies beside               | `order API, Cache, Orders, Web app` |
| Past every box of its container, along the flow, in a `layered` view               | `pin db first`, or `pin db last`                                               | `first layer`, `last layer`         |
| In line with another box, within 14 pixels, in its row and container               | `align api db`                                                                 | `align with layer of API`           |
| In line with another box, within 14 pixels, along the flow or in another container | `align api db horizontally`, or `vertically`                                   | `align with row of API`             |
| Anywhere else                                                                      | `pin db right of api`, or `left of`, `above`, `below`, against the nearest box | `right of API`                      |

Dragging `cache` of `api db web cache` between `api` and `db` writes `order api cache db web`.

Dropping `db` above the top row of a view flowing down writes `pin db first`. A later drag that
places it another way takes it out of that line, and leaves the others it names pinned.

When the line picks the box by a tag (`pin tag "db" last`), the drag writes the names of the others instead
of the tag.

Those lines keep their meaning when the layout changes, so they suit diagrams that keep growing.
If the line is already true, for example two boxes that already share a row, the box stays where
the layout had it.

In a [`layout fixed` view](fixed-views.md) the drop always writes `pin … at`, Option or not.

### What counts as a row

- The row is the band the box covered before the drag. In a view that flows sideways it is a
  column.
- Its boxes are the others the layout lays out with it: those in the same container or group,
  and in the same lanes.
- Radial and force layouts have no rows, so there the drag writes `align` or `pin`.

### What an `order` drag does to the other lines

An `order` drag keeps the lines that still hold, and takes the box out of the lines that said
where it was:

| A line that names the box                                     | After the drag |
| ------------------------------------------------------------- | -------------- |
| A `pin` above or below (beside, when the view flows sideways) | Stays          |
| An `align` along the row                                      | Stays          |
| An `align` across the row                                     | Loses the box  |
| An `order` written before                                     | Loses the box  |

A line left with a single name goes.

The box goes back into the last of those `order` lines, instead of a new line, when that line
still has the box's new neighbours side by side. Dragging `db` between `api` and `web` turns
`order api web cache db` into `order api db web cache`.

The label shown while you drag is the line on its own, before it goes into another.

### When a move contradicts another line

Any other move that an older `align`, `order` or `pin` beside a box does not allow takes the box
out of that line, in the same change. Dragging `b` far past the others turns `order a b c` into
`order a c`. An older line that can still hold stays as it is.

## Choosing a layer from the menu

In a [`layered`](layouts.md#layered) view, **Diagram › Layer** says where the selected boxes go,
without a drag. A right-click on a box has the same menu, and in VS Code it is **Layer…**.

| Command                              | The line it writes      | What it does                                                   |
| ------------------------------------ | ----------------------- | -------------------------------------------------------------- |
| **First layer**                      | `pin a b first`         | Puts the boxes in the first row, or column, of their container |
| **Last layer**                       | `pin a b last`          | Puts them in the last one                                      |
| **Same layer**                       | `align a b`             | Puts two or more boxes in one row or column                    |
| **Every “db” in the first layer**, … | `pin tag "db" first`, … | The same for every box with a tag that the selected ones share |

- A tick marks what the view says already. Choosing it again takes it back.
- An older line that says otherwise, such as a `pin … at` or the other end, loses those boxes in
  the same change, and one Undo restores it.
- When the layout cannot do it with the lines that stay, the command says so and changes nothing.
- Boxes in different containers have no layer in common, so **Same layer** is off for them.

**Diagram › Let the layout place it** does the opposite: it takes the selected boxes out of every
`pin`, `align` and `order` of the view, so that the layout puts them where it finds best. It works
in every layout but `fixed` and `sequence`. Boxes pinned beside one of them stay beside it.

## Selecting and moving several boxes

| To                                                   | Do this                                                               |
| ---------------------------------------------------- | --------------------------------------------------------------------- |
| Select a box                                         | Click it                                                              |
| Add a box or a line to the selection, or take it out | Shift-click it, or Command-click it (Ctrl-click on Windows and Linux) |
| Select a region                                      | Press on an empty part of the canvas and drag a band over it          |
| Add a region to the selection                        | Hold Shift, or Command (Ctrl), while you drag the band                |
| Select everything in the view                        | Command-A (Ctrl-A on Windows and Linux), on the canvas                |
| Clear the selection                                  | Escape, or a click on empty canvas                                    |
| Select one of several selected boxes alone           | Click it without dragging                                             |

A band selects everything wholly inside it, boxes and lines alike. Pressing inside a container
selects the container rather than starting a band, so start a band outside it, or select its
boxes with Shift-click.

Drag any one of the selected boxes and they all move together. The outline of each shows where it
will land.

Letting go writes a `pin … at` line for every box, as one change, so a single Undo puts them all
back. A box inside another selected one goes along with it and needs no line:

```
view main {
  include *
  pin api at 262, 120
  pin db at 262, 246
}
```

- Several boxes always land where you let go: Option (Alt) does not place them by their
  neighbours.
- In a `layout fixed` view, a line whose two ends both move keeps its shape, because its bend
  points move with it.
- Delete (or Backspace) removes everything selected from the file.
  [**Remove from this view**](what-a-view-shows.md#removing-a-shape-from-one-view) leaves it out
  of this view only.
- ⌘G (Ctrl+G on Windows and Linux) [puts them in a group](grouping.md).

## Moving a box into a container

Drag a box over another box and let go with the pointer inside it: the box moves into it. That
box may already hold others, or hold nothing yet, which makes it a container.

Drag a box off the container it is drawn in, onto empty canvas, and it moves out, to the container
around that one or to the top level. The frame of a [group](grouping.md#moving-a-shape-in-or-out)
works the same way.

While you drag, the box it would go into is outlined, and the label says `into Shop` or
`out of Shop`. With boxes inside boxes, the smallest one under the pointer is the one.

### What changes in the text

The declaration moves in the text, to the end of its new container. The comment at the end of its
line and the comments right above it go with it, and so does what the box holds. Everything that
names it follows its new id:

```diadraw example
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

Here `web` was dragged from `shop` into `edge`. `shop.web` became `edge.web` in the line, in
every view's `route` and in every other reference. Undo puts it back.

The box's name may hide another element from a line written in the new container: a `web` there
meant the top-level `web`. That line then names the other one from the top level, as `.web`.

### Where the box is placed

The layout places the box in its new container, with or without Option (Alt), so no `pin` is
written. What placed it before goes, in every view that drew the box where it was:

- its own `pin`; in a `layout fixed` view the size the `pin` had stays, as a `size`
- a `pin` between it, or something inside it, and a box it left behind
- its name in an `align` or an `order`
- in a `layout fixed` view, the bend points of the lines between what is inside it

Its `size` and `rotate` stay, and so do the pins of what is inside it, which count from its own
corner. Drag it again inside the container to place it there.

A sequence view keeps the order of its lifelines. The `layout fixed` view you drop the box in pins
it where you let go.

### What takes nothing in

| You let go over                                                                                                             | What happens                                        |
| --------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------- |
| A person, a decision, a UML actor or another element [that can't contain others](../dsl/what-can-contain-other-elements.md) | The box goes into the container around that element |
| A port, a table or one of its rows, an adornment, or a box drawn on another box's edge                                      | Nothing goes in                                     |

On the frame of a group, the box goes [into that group](grouping.md#moving-a-shape-in-or-out).

### When a box keeps its container

| The drag                                                                               | What happens                                                              |
| -------------------------------------------------------------------------------------- | ------------------------------------------------------------------------- |
| A box into itself, or into a box it holds                                              | Not possible                                                              |
| A box into a container that already has a box, a named line or a scenario of that name | Refused: change its id first                                              |
| A box that holds a scenario a view names                                               | Refused, because the text cannot be changed in place. Move it in the text |
| A port, a table's row, an adornment or a box drawn on another box's edge               | It only moves                                                             |
| Several selected boxes                                                                 | They move together and keep their containers                              |
| Any box in a sequence view                                                             | It does not change containers                                             |

When a move is refused, the status line says why.

## Changing the order in the text

Where the view's hints and lines leave a choice, a layout places the shapes in the order the text
declares them. So do a table's rows, the lanes of a pool and the ports on one side of a shape.

To change that order, select one element and do one of these:

- Choose **Move up** or **Move down** in **Edit › Order** or in the canvas menu.
- Press Alt+↑ or Alt+↓ (⌥↑ and ⌥↓ on a Mac).

The element's lines move in front of those of the one before it, or after those of the next one,
with their comments and whatever its `{ … }` holds:

```
model {
  // Takes the orders.
  api = container "API"
  db = database "Orders"
}
```

With `db` moved up:

```
model {
  db = database "Orders"
  // Takes the orders.
  api = container "API"
}
```

It passes the nearest one that this view draws beside it: in the same container, group and lane, and
for a port on the same side. Everything else in the text stays where it is.

The view's own lines, such as `pin`, `align` and `order`, stay and say where a shape is, whatever
the order. Only in a `fixed` view can the two disagree, as shapes without a `pin` stand in a row
there in the order of the text. A line that the new order contradicts is then removed.

Undo brings everything back.

What you see depends on the view:

| In                 | The new order shows as                                                         |
| ------------------ | ------------------------------------------------------------------------------ |
| A `layered` view   | Its place in its layer, where that adds no crossings                           |
| A `tree`           | The order of the roots. Children follow the order of their lines               |
| A `grid`           | The next cell                                                                  |
| A `fixed` view     | Which of two overlapping shapes is drawn over the other: the later in the text |
| A table, a pool    | The order of the rows and of the lanes                                         |
| A sequence diagram | Nothing, so the commands are off. The steps order the lifelines                |

When the shape is still drawn where it was, a message says so. The order in the text has changed all
the same, for the other views too.

An attribute of a table can also go [into the row above it](er-diagrams.md#composite-attributes).

## Putting a box back

Delete its `pin`, `align` or `order` line from the view, and the layout places it again.
