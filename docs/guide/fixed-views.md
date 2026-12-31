# Drawing by hand in fixed views

Most views are laid out for you: you say what is in them, and can steer the layout with hints
such as `pin db below web`. A view with `layout fixed` is the opposite. Every box stays where you
put it, at the size you chose, and lines bend where you tell them to.

Diagrams imported from draw.io use it, and so can any view you write:

```diadraw example
model {
  web = container "Web app"
  db = database "Orders"
  writes = web -> db "writes"
}

view checkout {
  include *
  layout fixed
  pin web at 40, 40 size 160, 70
  pin db at 320, 200
  route writes via 380, 90
}
```

| The line                   | What it does                                                                      |
| -------------------------- | --------------------------------------------------------------------------------- |
| `pin web at 40, 40`        | Puts the box's top-left corner at that point                                      |
| `size 160, 70` after it    | Gives the box a width and a height. Without one it keeps the size its label needs |
| `route writes via 380, 90` | Lists the points the line bends at                                                |

A `route` names its line by name, or by its ends, as `route web -> db` (see
[Routing by name](relationship-ids.md#routing-by-name)). Elements without a `pin` line up in a row
under the pinned ones.

## Boxes inside a container

The point of a box inside a container counts from the container's top-left corner:

```
view checkout {
  include *
  layout fixed
  pin shop at 200, 100
  pin shop.web at 40, 60
}
```

Here `web` stands at 240, 160 on the page.

- A container without a size is as large as what it holds asks for.
- What has no `pin` lines up under the pinned boxes of its own container. A container without one
  lines up like any other box, with what it holds.
- The bend points of a `route` always count from the page.

## Drawing on the canvas

On the canvas you can draw all of that:

| To                              | Do this                                         | What changes in the text   |
| ------------------------------- | ----------------------------------------------- | -------------------------- |
| Move a box                      | Drag it                                         | Its `pin … at`             |
| Resize a box                    | Drag one of its corner handles                  | Its `pin … at … size`      |
| Bend a line                     | Drag a handle on the line                       | Its `route … via`          |
| Choose where a line meets a box | Drag the line's end along the border of the box | Its `route … from` or `to` |

The handles show while exactly one box or one line is selected, in the web app and in the desktop
app.

They work inside a [turned container](resize-and-rotate.md#turning-a-container) too. The `pin`
and `route` lines of what is inside [say where it is before the
turn](resize-and-rotate.md#hints-in-a-turned-container).

## Moving

Drag a box and it lands where you drop it, with Option (Alt) held or not. Its `pin … at` line
changes to the new position, and a size it had stays. A container takes along everything inside it,
and the bends of the lines between them.

While the [grid](grid.md) shows, the box lands on a grid point. [Moving boxes](moving.md) says
what a drag does in the other layouts.

## Resizing

Drag a corner handle of a selected box, [as in every view](resize-and-rotate.md#resizing). When
you let go, the box's `pin` gets the new position and size:

| Before                              | After                                            |
| ----------------------------------- | ------------------------------------------------ |
| `pin web at 40, 40   // storefront` | `pin web at 40, 40 size 180, 80   // storefront` |

A box without a `pin` gets one, at the place it had. To take a size out again, see
[Sizing a box to fit its content](resize-and-rotate.md#sizing-a-box-to-fit-its-content).

What is pinned inside a container stays where it is on the page: when the container's left or top
side moves, the `pin` lines inside are rewritten. The rest lines up from the new corner.

A turned container turns about its middle. So moving any side of it, or of a container inside it,
can rewrite the bends of the lines inside and change the pins there by a fraction.

## Bending lines

Select one line and handles appear on it:

| What you drag                                          | What it does      |
| ------------------------------------------------------ | ----------------- |
| The round handle on a bend point                       | Moves that bend   |
| The smaller, lighter handle in the middle of a segment | Adds a bend there |
| A bend, onto the straight line between its neighbours  | Removes that bend |

When you let go, the line's `route` lists all its bend points, in order:

```
  route writes via 380, 90 380, 150
```

### What stays on a route

- A `from` or `to` already on the route, which says
  [where the line meets its boxes](#where-a-line-meets-its-boxes), is kept.
- A route with no bend points left and no `from` or `to` is removed, and the line is drawn
  straight again.

Where lines would run on top of each other, DiaDraw draws them a few pixels apart. The handles
stay on the bends as written, and only those are written back.

### Lines that keep their shape

A line's shape is its [connection style](line-styles.md). Two of them keep it while you bend:

| The shape                                | What it keeps                                                                          |
| ---------------------------------------- | -------------------------------------------------------------------------------------- |
| Right angles (`orthogonalEdgeStyle`)     | Its right angles: after you move a bend, it gets the corners it needs                  |
| Straight+, square ends (`perpendicular`) | Its stubs: the handles are on the bends between them, and the stubs move with the ends |

### Which name the route uses

| The line                                                 | What bending it writes              |
| -------------------------------------------------------- | ----------------------------------- |
| Has a name                                               | `route writes via …`                |
| Has no name, and is the only line between its ends       | `route web -> db via …`             |
| Has no name, and is one of several between the same ends | A name for it first, then its route |

The canvas takes the name from the line's label, or from its ends:
`web -> cache "reads"` becomes `reads = web -> cache "reads"`, with `route reads via …`.

Reconnecting a line, or making it one-way or two-way, can put it beside a routed line between the
same ends. The canvas then names the routed line the same way.

If you change a line's ends in the text, a route by its ends may stop applying. So
[name the relationship](relationship-ids.md#when-to-name-a-relationship) when you shape its line by
hand: `writes = web -> db`.

## Where a line meets its boxes

A line leaves and enters its boxes where it points at them. To choose the place yourself, select
the line and drag the round handle at its end along the border of the box it is on.

A dashed line and the place's position show where it goes. Let go, and the end is **fixed** there:

```
  route writes from 1, 0.25 to 0, 0.5
```

`from` is where the line leaves its source and `to` where it enters its target, as fractions of
the box. `0, 0` is its top left corner and `1, 1` its bottom right one, so `1, 0.25` is a quarter
of the way down the right side.

The end keeps its place on the box when the box is moved, resized or turned, and the line's bend
points stay as they are.

| Where you let the end go                       | What happens                                                                                              |
| ---------------------------------------------- | --------------------------------------------------------------------------------------------------------- |
| Near the border of its box                     | It is fixed there                                                                                         |
| Well inside its box                            | It is let go: the line points at the box as before                                                        |
| Where you took it                              | Nothing                                                                                                   |
| On another element, port or line, as elsewhere | The line is [reconnected](reconnecting-lines.md#reconnecting-a-line), and an end that was fixed is let go |

The end snaps to the middle of a side, and to the [grid](grid.md) while it shows. On a diamond, an
ellipse or a circle it follows the shape, and snaps to its four outermost points.

### Ends that keep their place

| The end                                                                                 | Where it stays            |
| --------------------------------------------------------------------------------------- | ------------------------- |
| On a port                                                                               | At the port               |
| Of a line from or to a row of a table                                                   | At the row's side         |
| The one the lines of a [category set](../dsl/category-sets-and-exclusive-arcs.md) share | At the set's circle       |
| Of a line that ends on another line                                                     | Where the layout draws it |

### Right-angled lines with a fixed end

One without bend points goes round the other boxes from the side its end is fixed to. One with
bend points meets that side square: when its last bend would bring it in along the side, after the
box moved, say, it turns 20 pixels out from the side and comes straight in.

Some are left as the route puts them and may cross a box, so give them bend points:

- one with an end fixed on a turned box;
- one with an end fixed at a corner of a container, or inside it, whose other end is in that
  container;
- under the `drawio` theme, one with a draw.io look of its own, as imported lines have, which is
  bent as draw.io bends it.

## What happens to your text

Each change is a small edit to your file and one undo step, shared with the text editor.

| The edit                                 | What is written                                                                  |
| ---------------------------------------- | -------------------------------------------------------------------------------- |
| A `pin` or `route` that is already there | Rewritten where it stands. A comment after it stays                              |
| The same, in a view of a system          | The name stays as you wrote it: `pin web`, not `pin shop.web`                    |
| A new `pin` or `route`                   | Added after the view's other lines                                               |
| Coordinates                              | Rounded to whole numbers, except to keep what is in a resized container in place |
| The fractions of a `from` or `to`        | Rounded to four digits                                                           |

## In the other layouts

Bend handles show only in fixed views, and dragging a line's end elsewhere only reconnects it. In
the other views the lines come from the layout: add `layout fixed` to draw a view by hand, or steer
the layout with hints ([Layouts](layouts.md)).

Resizing works in every view, and turning in all but a sequence diagram: see
[Resizing and rotating](resize-and-rotate.md).
