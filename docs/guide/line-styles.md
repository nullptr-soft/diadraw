# Line ends and line styles

A relationship's arrow (`->`, `->>`, `<->`) gives the usual look: a solid or dashed line with a
filled arrowhead. In a notation such as UML or an entity-relationship model, the ends and the
line itself carry meaning, and a style picks them.

```diadraw example
style places { startArrow ERmandOne endArrow ERzeroToMany }
style notifies { dashed true dashPattern "1 3" endArrow open }

model {
  customer = process "Customer"
  order = process "Order"
  places = customer -> order "places"
  notifies = order -> customer "notifies"
}
```

A relationship kind brings its notation with it, as in `book -[uml:inherits]-> item` (see
[Relationship kinds](../dsl/styles-and-themes.md#relationship-kinds)). This page is for every
other line.

## Picking them in the app

Select a line. The properties panel shows its look under **Connection style**, and each control
there writes one or two keys of the line's style.

| Control                          | What it picks                                                                                  | Key it writes            |
| -------------------------------- | ---------------------------------------------------------------------------------------------- | ------------------------ |
| **Line**                         | The colour                                                                                     | `stroke`                 |
| **Line width**                   | How thick the line is                                                                          | `strokeWidth`            |
| **Line pattern**                 | Solid, dashed, dotted, short or long dashes, dash and dot, or dash and two dots                | `dashed`, `dashPattern`  |
| **Double line**                  | Two thin lines instead of one                                                                  | `double`                 |
| **Routing**                      | How the line runs between its ends (see [Routing](#routing))                                   | `edgeStyle`              |
| **Corners**                      | Sharp, rounded, or curved smoothly through the bend points                                     | `rounded`, `curved`      |
| **Source**, **Target**           | The end at each side, from four groups: Arrows, Shapes, Lines and Crow's foot                  | `startArrow`, `endArrow` |
| **Filled start**, **Filled end** | Unticked, a triangle, diamond, circle or square is drawn hollow. Shown once that end is picked | `startFill`, `endFill`   |

A control writes its key into the style block that names the line (`style places { … }`) and
leaves the rest of your text as it was. Setting it back to its default removes the key again.

A line needs a name for that. A line without one is named when you first style it, from its
label or else its ends (`customer_order`), and its `route` follows the new name. To choose the
name yourself, type it in the **Name** field under **Advanced** first.

## Writing them in the text

The same keys go in a style block that names the line, as in the example above. To style every
line of a kind or with a tag, name the kind or the tag instead (see
[Styles and themes](styles-and-themes.md)):

```
style relationship async { dashed true dashPattern "1 3" endArrow open }
style relationship tag "legacy" { stroke "#999999" }
```

A line imported from draw.io takes its look from the block of its tag, such as
`style relationship tag "black line" { … }`.

### Ends

`startArrow` and `endArrow` take these values. They are draw.io's names, so a diagram imported
from draw.io keeps its ends.

| Value                                   | Drawn as                    | Typical use                                    |
| --------------------------------------- | --------------------------- | ---------------------------------------------- |
| `classic`                               | Arrow                       | A call or a dependency (the default end)       |
| `block`                                 | Triangle                    | UML inheritance (hollow, `endFill false`)      |
| `open`                                  | Open arrow                  | UML dependency, a message                      |
| `async`, `openAsync`                    | Half arrow, open half arrow | An asynchronous message                        |
| `doubleBlock`                           | Double triangle             | A fast or prioritised flow                     |
| `diamond`                               | Diamond                     | UML composition (filled), aggregation (hollow) |
| `oval`                                  | Circle                      | A connection point                             |
| `box`                                   | Square                      | A port or a qualifier                          |
| `circlePlus`                            | Circle with a plus          | UML containment                                |
| `halfCircle`                            | Socket                      | A required interface                           |
| `baseDash`, `dash`, `cross`             | Bar, slash, cross           | A stop, a break, a forbidden flow              |
| `ERone`, `ERmandOne`, `ERzeroToOne`     | Crow's foot: one            | One, exactly one, zero or one                  |
| `ERmany`, `ERoneToMany`, `ERzeroToMany` | Crow's foot: many           | Many, one or many, zero or many                |
| `none`                                  | Nothing                     | An undirected line                             |

Without `endArrow`, a line ends in an arrow. Without `startArrow`, it has no start end unless it
is written with `<->`. `startFill false` and `endFill false` make a shape hollow.

### The line

| Key                 | Effect                                                                            |
| ------------------- | --------------------------------------------------------------------------------- |
| `dashed true`       | Dashes the line, as `->>` does                                                    |
| `dashPattern "1 3"` | The dashes: `1 3` is dotted, `3 3` short, `12 6` long, and `8 3 1 3` dash and dot |
| `double true`       | Two lines with the page's background colour between them                          |
| `strokeWidth 2`     | The width, 1.25 by default                                                        |
| `stroke "#999999"`  | The colour                                                                        |
| `rounded true`      | Rounded corners                                                                   |
| `curved true`       | Smooth curves through the bend points                                             |

Three of them depend on something else:

- A `dashPattern` shows only on a dashed line. The app's **Line pattern** sets both keys.
- `rounded` and `curved` show only where a line bends: at right angles, around boxes, along a
  `route`, or at the stubs of a Straight+ line.
- The gap in a double line shows the page colour, also where the line crosses a filled group or
  container.

### Routing

`edgeStyle` picks how the line runs. Without it, the layout routes the line.

| `edgeStyle`           | In the app              | The line runs                                         |
| --------------------- | ----------------------- | ----------------------------------------------------- |
| not set               | Default                 | As the layout routes it                               |
| `none`                | Straight                | In one straight line, through its bend points         |
| `perpendicular`       | Straight+ (square ends) | Straight, between two stubs square to its ends' sides |
| `orthogonalEdgeStyle` | Right angles            | At right angles                                       |

```diadraw example
style direct { edgeStyle none }
style square { edgeStyle perpendicular }
style angled { edgeStyle orthogonalEdgeStyle }

model {
  order = process "Order"
  stock = process "Stock"
  invoice = process "Invoice"
  parcel = process "Parcel"
  direct = order -> stock "Straight"
  square = order -> invoice "Straight+"
  angled = order -> parcel "Right angles"
}

view routing {
  include *
  layout fixed
  pin order at 0, 120
  pin stock at 320, 0
  pin invoice at 320, 190
  pin parcel at 320, 340
}
```

A Straight+ line runs 16 pixels straight out of each end, then joins the two stubs with one
straight segment, through any bend points. Where a stub leaves depends on the end:

| The end is at                       | Its stub leaves                                                                   |
| ----------------------------------- | --------------------------------------------------------------------------------- |
| A box                               | The middle of the side that a line from the box's centre to the other end crosses |
| A fixed end (`route … from … to …`) | Square to its nearest side                                                        |
| A port                              | Square to the port's side                                                         |

Some lines are drawn another way:

- In a view laid out automatically, a straight or Straight+ line is drawn from where its ends
  were placed and does not go round other boxes.
- A line to itself or to a table row keeps its own route.
- Where a stub at a port would cut through the port's owner, the line goes round the owner
  between its stubs, unless you gave it bend points.
- The other end of that line, at a box, takes the side the shortest way round reaches, unless a
  `route` fixes that end or the box is turned.

## To draw.io and back

| What                                     | Export to draw.io                                                              | Import from draw.io                                                             |
| ---------------------------------------- | ------------------------------------------------------------------------------ | ------------------------------------------------------------------------------- |
| Ends, `dashPattern`, `curved`, `rounded` | Go with the line                                                               | Come over                                                                       |
| `double`                                 | Is left out: draw.io's double line is another kind of line, with no arrowheads | draw.io's double line (`shape=link`) comes over as `double`, with no arrowheads |
| Straight+                                | The stubs' ends are written as waypoints, so draw.io draws the line the same   | The waypoints are taken off again                                               |

A double line imported from draw.io goes back as it came, unless it was imported without its
draw.io properties. On an ER line, draw.io's double line is total participation, which the ER
notation draws.
