# Line ends and line styles

A relationship's arrow (`->`, `->>`, `<->`) gives the usual look: a solid or dashed line with a
filled arrowhead. When a diagram follows a notation, such as UML, an entity-relationship model
or a data flow, the ends and the line itself carry meaning. A relationship kind brings its
notation (`book -[uml:inherits]-> item`, see [Relationship kinds](../dsl/styles-and-themes.md#relationship-kinds));
for anything else, give the relationship a style to pick them, on one line or for every line of a
kind or with a tag.

## Picking them in the app

Select a line. The **Style** section of the properties panel has a control for each:

- **Start** and **End** pick the ends. On macOS and Linux each entry shows a small picture of
  the line. On macOS and the web the entries are grouped into Arrows, Shapes, Lines and Crow's
  foot.
- **Filled start** and **Filled end** draw a triangle, half arrow, diamond, circle or square
  hollow when unticked.
- **Line style** picks how the line is drawn: solid, dashed, dotted, short or long dashes, dash
  and dot, or dash and two dots. On macOS and Linux each entry shows a small picture of the line.
- **Double line** draws two thin lines instead of one; **Line width** makes the line thicker.
- **Routing** picks how the line runs: as the layout routes it (Default), in one straight line
  (Straight), straight with a short stub square out of each end's side (Straight+), or at right
  angles. **Corners** draws its corners sharp, rounded off, or curved smoothly through its bend
  points, whatever the routing.

Each control writes its key into the style block that names the line (`style places { … }`) and
leaves the rest of your text as it was. Line style writes `dashed` and `dashPattern`, and
Corners writes `rounded` or `curved`. Setting a control back to its default removes its key
again. A line needs a name for that: a line without one is named when you first style it, from its label
or else its ends (`a_b`), and its `route` follows the new name. To choose the name yourself, type
it in the Name field first.

## Writing them in the text

The same keys go in a style block that names the line:

```
style places { startArrow ERmandOne endArrow ERzeroToMany }
style notifies { dashed true dashPattern "1 3" endArrow open curved true }

model {
  customer = process "Customer"
  order = process "Order"
  places = customer -> order "places"
  notifies = order -> customer "notifies"
}
```

A line imported from draw.io takes its look from the block of its tag instead, such as
`style relationship tag "black line" { … }`.

To style every line of a kind or with a tag, use a style block instead (see
[Styles and themes](styles-and-themes.md)):

```
style relationship async { dashPattern "1 3" endArrow open }
style relationship tag "legacy" { stroke "#999999" }
```

### Ends

`startArrow` and `endArrow` take these values. They are draw.io's names, so a diagram imported
from draw.io keeps its ends.

| Value                                   | Drawn as                    | Typical use                                    |
| --------------------------------------- | --------------------------- | ---------------------------------------------- |
| `classic`                               | arrow                       | a call or a dependency (the default end)       |
| `block`                                 | triangle                    | UML inheritance (hollow, `endFill=0`)          |
| `open`                                  | open arrow                  | UML dependency, a message                      |
| `async`, `openAsync`                    | half arrow, open half arrow | an asynchronous message                        |
| `doubleBlock`                           | double triangle             | a fast or prioritised flow                     |
| `diamond`                               | diamond                     | UML composition (filled), aggregation (hollow) |
| `oval`                                  | circle                      | a connection point                             |
| `box`                                   | square                      | a port or a qualifier                          |
| `circlePlus`                            | circle with a plus          | UML containment                                |
| `halfCircle`                            | socket                      | a required interface                           |
| `baseDash`, `dash`, `cross`             | bar, slash, cross           | a stop, a break, a forbidden flow              |
| `ERone`, `ERmandOne`, `ERzeroToOne`     | crow's foot: one            | one, exactly one, zero or one                  |
| `ERmany`, `ERoneToMany`, `ERzeroToMany` | crow's foot: many           | many, one or many, zero or many                |
| `none`                                  | nothing                     | an undirected line                             |

Without `startArrow`, a line has no start end unless it is written with `<->`. Without
`endArrow`, it ends in an arrow. `startFill=0` and `endFill=0` make the shapes hollow.

### The line

| Key                             | Effect                                                                     |
| ------------------------------- | -------------------------------------------------------------------------- |
| `dashed=1`                      | dashes the line (as `->>` does)                                            |
| `dashPattern=…`                 | the dashes: `1 3` dotted, `3 3` short, `12 6` long, `8 3 1 3` dash and dot |
| `double=1`                      | two lines with the background between them                                 |
| `strokeWidth=…`                 | the width, 1.25 by default                                                 |
| `stroke=#…`                     | the colour                                                                 |
| `edgeStyle=none`                | a straight line, through its bend points                                   |
| `edgeStyle=perpendicular`       | straight, between 16-pixel stubs square to each end's side                 |
| `edgeStyle=orthogonalEdgeStyle` | right-angle routing                                                        |
| `curved=1`                      | smooth curves through the bend points                                      |
| `rounded=1`                     | rounded corners                                                            |

A `dashPattern` only shows on a dashed line; the app's Line style control sets both.

A `perpendicular` line leaves each end from the middle of the side that a line from the box's
centre towards the other end crosses, runs 16 pixels straight out of it, and joins the two stubs
with one straight segment, through any bend points. A fixed end (`route … from … to …`) leaves
square to its nearest side, and a line to a port leaves square to the port's side. In a view
laid out automatically, a straight or `perpendicular` line is drawn from where its ends were
placed and does not go round other boxes. A line to itself or to a table row keeps its own
route. Where a stub at a port would cut through the port's owner, the line keeps its stubs and
goes round the owner between them, unless you gave it bend points; its other end, at a box, then
takes the side of that box the shortest way round reaches, unless a `route`'s `from` or `to`
fixes it or the box is turned. draw.io has no such style: the export writes the stubs' ends as waypoints, so draw.io draws the line the same, and the import
takes them off again.

## Things to know

- A straight line has no corners, so `curved` and `rounded` change nothing on it. They show
  once the line bends: in a layout that routes it around boxes, at right angles, along the
  bend points of a `route`, or at the two stubs of a `perpendicular` line.
- The gap in a double line is painted in the page's background colour, so where a double line
  crosses a filled group or container the gap shows the page colour.
- On export to draw.io, the ends, `dashPattern`, `curved` and `rounded` go with the line;
  `double` does not, as draw.io draws double lines as a different kind of line, without
  arrowheads. A double line imported from draw.io goes back as it came, unless it
  was imported without its draw.io properties.
- When importing from draw.io, the ends, curves, rounded corners and a dashed line's
  `dashPattern` come over. draw.io's double line (`shape=link`) comes over as `double` with no
  arrowheads, as draw.io draws it; on an ER line it is total participation, which the ER
  notation draws.
