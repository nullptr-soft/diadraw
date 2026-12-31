# Layouts

A view's `layout` line picks the algorithm that places its elements and draws its lines. You
never give coordinates for the automatic ones: you pick the algorithm that suits the picture,
point it in a direction, and nudge it with hints when it guesses wrong.

```
view checkout of shop {
  include *
  layout tree direction right spacing 40
}
```

`direction` (`down`, `right`, `up`, `left`) and `spacing` (pixels between boxes) are optional,
and so is the algorithm: `layout direction right` is a layered view flowing right. Without a
`layout` line a view uses `layered`, flowing down (a view of a scenario uses `sequence`). DiaDraw
writes none of these defaults when it changes a file.

## Setting the layout from the canvas

Click an empty part of the canvas. The properties panel starts with **View**, about the view you are
looking at. Below [what it shows](what-a-view-shows.md#choosing-what-it-shows) are the parts of its
`layout` line:

| Field         | What it sets                                                           | There for                                                  |
| ------------- | ---------------------------------------------------------------------- | ---------------------------------------------------------- |
| **Layout**    | The algorithm, with a line on what it does                             | Every view. **Sequence** is there for a view of a scenario |
| **Direction** | Which way the view flows                                               | Layered, Tree and Grid                                     |
| **Spacing**   | The pixels between boxes. Empty, it is **Automatic**: the layout's own | Every layout but Fixed and Sequence                        |

Trying another layout keeps the direction and the spacing for the next one, except in a sequence,
which takes neither.

**Fixed** places only what has a `pin … at`: the boxes without one line up in a row. Pick it for a
view you mean to [draw by hand](fixed-views.md). Undo brings the last layout back.

A container's own direction is in its properties: see [Containers](#containers).

## Choosing an algorithm

| Algorithm  | Places elements                                      | Lines           | Good for                                        |
| ---------- | ---------------------------------------------------- | --------------- | ----------------------------------------------- |
| `layered`  | in layers along the flow, with few crossings         | right angles    | architecture, flowcharts, anything with a flow  |
| `tree`     | as a tidy tree, parents centred over children        | org-chart style | org charts, hierarchies, decision trees, menus  |
| `grid`     | in rows or columns, in the order the model has them  | right angles    | catalogs, inventories, "all our services" pages |
| `radial`   | on rings around the best-connected element           | straight        | hub and spoke, a system and its neighbours      |
| `force`    | where connected elements pull together, others repel | straight        | networks and maps with no main direction        |
| `fixed`    | exactly where `pin … at` puts them                   | as routed       | hand-drawn and imported diagrams                |
| `sequence` | as lifelines, with the steps of a scenario           | messages        | interactions over time (see the DSL reference)  |

When in doubt, start with `layered`: it handles any graph and respects the direction of your
arrows. Switch when the picture you want has a shape of its own.

### layered

The default. Elements sit in layers so that most lines point in the view's direction, and the
order inside each layer is chosen to avoid crossings. Lines bend at right angles around boxes.

A layer is a row when the view flows down or up, a column when it flows right or left. The lines
decide the layers, and an element shares one only with others of its own container.

#### Steering the layers

A few lines in the view steer them:

```
view orders {
  layout layered direction down
  pin start first                 // in the top row
  pin done failed last            // both in the bottom row
  align review approve reject     // one row, whichever way the view flows
  order approve review reject     // their order within it
  pin archive below done          // a later row than done's
}
```

| The line                   | What it does                                                                       |
| -------------------------- | ---------------------------------------------------------------------------------- |
| `pin a b first`            | Puts them in the first layer. Other elements may share it                          |
| `pin a b last`             | Puts them in the last layer                                                        |
| `align a b c`              | Puts them in one layer: a row in this view, a column if it flowed right            |
| `align a b c horizontally` | Lines them up side by side, whichever way the view flows. `vertically` stacks them |
| `order a b c`              | Their order within a layer                                                         |

- A line into a first element, or out of a last one, runs against the flow.
- Inside a container, the first and last layers are the container's. In a grid of lanes, they are
  those of the element's row.
- Aligned elements of two containers line up, but each is laid out with its own container.
- **Diagram › Layer** writes these lines for the boxes you select, and takes them back: see
  [Choosing a layer from the menu](moving.md#choosing-a-layer-from-the-menu).

There is no layer number to give. The layers are worked out again when the lines change, so a
number would point at another row after an unrelated edit. These lines keep their meaning.

#### Steering all elements with a tag

`tag "db"` in an `align` or a `pin … first` or `last` stands for every element drawn with that tag.
`database tag "db"` stands for the databases with it. So `pin tag "db" last` keeps them all in the
last layer, also those you add later. Dragging one of them writes the names of the others instead.

### tree

Each element hangs under the element whose line reaches it first, so `a -> b` makes `b` a child
of `a`. Elements nothing points to are the roots, side by side in the order the model declares
them. Children follow the order of their lines.

A line that is not part of the tree, such as a second parent or a line back up, is still drawn,
routed around the boxes.

Tree lines go from the parent to a bar just past its row, across, and on to the child, like an
org chart. A line's label sits on its last stretch, next to the child, and the gap between rows
grows to fit it. `direction right` turns the tree on its side; `up` and `left` flip it.

### grid

Elements fill a grid in the order the model declares them, about as many rows as columns. Nine
elements make three rows of three; ten make rows of four, four and two. To put one before another,
[move it up or down](moving.md#changing-the-order-in-the-text) in the text.

Each column is as wide as its widest box and each row as tall as its tallest, with boxes centred
in their cells.

| `direction`         | How the grid fills                    |
| ------------------- | ------------------------------------- |
| `down`, the default | Row by row, rows going down           |
| `right`             | Column by column, columns going right |
| `up`, `left`        | The same two, from the other side     |

Lines are routed between the cells, so a grid suits views with few lines. For many lines pick
`layered`.

### radial

The element with the most lines goes in the middle. The elements it connects to sit on a ring
around it, theirs on the next ring out, and so on.

- Each branch gets a slice of the circle in proportion to how many elements hang from it.
- Rings are spaced so that boxes and labels fit.
- Parts of the view that are not connected to each other sit side by side.
- Direction does not apply.

### force

Every pair of elements pushes apart and every line pulls its ends together, until the movement
settles. Tightly connected elements end up close together, which shows clusters you might not see
in a layered view. Direction does not apply.

The same view always gives the same result, but adding or removing one element can move the others
noticeably. If you need the picture to stay put, use hints, or switch to `fixed` once you like it.

## Containers

All the automatic algorithms lay out the inside of each [container](../dsl/containers.md) (a
system's containers, a group's members) first, with the same algorithm, then place the container
as one box among its neighbours. Lines between elements in different containers are routed
around the boxes in between.

In a `layered` view a container can flow its own way: `layout of` names it and gives its
direction, and the containers inside it flow that way too, unless they say otherwise.

```
view pipeline {
  layout of build direction right     // build's steps in a row, the rest of the view top to bottom
}
```

On the canvas, select the container and pick **Direction** in the **Layout** section of its
properties. **Inherited** takes the line out again, and names the direction the container then
follows: that of the container around it, else the view's.

`layout of` takes only `direction`: the algorithm and the spacing are the view's. Mermaid's
`direction` inside a `subgraph` imports as this line. It is a warning in these cases:

- In a view with another algorithm, as only `layered` reads it.
- For the view's own scope. Its children are the view's top level, so set the view's `direction`.
- For an element the view does not draw, or draws no child of.

## Hints still apply

The lines that place a box work in every automatic layout, with one exception:

| Hint                        | In the automatic layouts                                                                      |
| --------------------------- | --------------------------------------------------------------------------------------------- |
| `pin a below b`             | Works in all                                                                                  |
| `order a b c`               | Works in all                                                                                  |
| `align a b`, with no axis   | Lines them up across the view's direction. In `radial` and `force`, which have none, in a row |
| `pin a at X, Y`             | Puts the box at that point                                                                    |
| `pin a first`, `pin a last` | Works in `layered` only, as they need layers. Others warn on the line                         |

Where the algorithm's own placement does not satisfy a hint, DiaDraw moves the elements afterwards
and reroutes the lines it touched. `diadraw render` warns about any hint that still could not be
met.

The point of a `pin … at` is counted from the top-left corner of the element's container. So
`pin shop.web at 40, 60` keeps `web` there inside `shop` wherever the layout puts `shop`: see
[Pins inside a container](../dsl/pins-inside-a-container.md).

Dragging an element on the canvas writes `pin … at`. With Option or Alt held it writes one of the
others instead: see [Moving boxes](moving.md).

## Names DiaDraw does not know

A misspelled or unsupported name, such as `layout circular` or `layout layred`, draws the view
with `layered` and shows a warning on the `layout` line that lists the names it knows. The name
stays in your file, so nothing is lost if a later version adds it.
