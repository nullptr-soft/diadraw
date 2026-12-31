# Style keys for lines

A line's look is a style block that names it, so a line needs a name before it has a look of its
own:

```
style check {
  endArrow open
  dashed true
  dashPattern "1 3"
  edgeStyle orthogonalEdgeStyle
  labelAt end
}

model {
  a = process "Billing"
  b = decision "Paid?"
  check = a -> b "check"
}

view page1 {
  include *
  layout fixed
  pin a at 40, 40 size 120, 60
  pin b at 300, 160 size 100, 80
}
```

| Key                      | What it sets                                                                    |
| ------------------------ | ------------------------------------------------------------------------------- |
| `stroke`, `strokeWidth`  | The line's colour and width                                                     |
| `dashed`, `dashPattern`  | With `dashed true`, the dashes: `"1 3"` dotted, `"8 3 1 3"` dash and dot, …     |
| `double`                 | Two lines                                                                       |
| `curved`                 | A curved line                                                                   |
| `rounded`                | Rounded corners. `curved` wins when both are on                                 |
| `edgeStyle`              | [How the line runs](#how-the-line-runs)                                         |
| `startArrow`, `endArrow` | [The ends](#the-ends)                                                           |
| `startFill`, `endFill`   | `false` makes the end's shape hollow                                            |
| `labelAt`, `labelOffset` | [Where the label sits](#where-the-label-sits)                                   |
| `align`, `verticalAlign` | Which side of its spot the label is on: see [Beside its spot](#beside-its-spot) |

How a value is written, and what an unknown key gets, is in
[Style keys for elements](element-style-keys.md#how-a-value-is-written). `fontFamily` is there
too.

## How the line runs

| `edgeStyle`           | The line                                                     |
| --------------------- | ------------------------------------------------------------ |
| `none`                | Is straight                                                  |
| `perpendicular`       | Is straight between 16-pixel stubs square to each end's side |
| `orthogonalEdgeStyle` | Runs at right angles                                         |

Imported lines keep draw.io's other styles:

| draw.io's style                                                                                                                                            | How it is drawn here          |
| ---------------------------------------------------------------------------------------------------------------------------------------------------------- | ----------------------------- |
| `elbowEdgeStyle`, `isometricEdgeStyle`, `entityRelationEdgeStyle`, `segmentEdgeStyle`, `sideToSideEdgeStyle`, `topToBottomEdgeStyle`, `manhattanEdgeStyle` | At right angles               |
| `sequenceEdgeStyle`, `loopEdgeStyle`                                                                                                                       | As the layout routes the line |

Any other value is a warning. A line to itself or to a table row keeps its own route.

Where a `perpendicular` line's stub at a port would cut through the port's owner, the part between
its stubs goes round the owner. It goes to the side of the other end's box that the shortest way
round reaches, unless a `route` fixes that end or the box is turned.

## The ends

The ends take draw.io's names:

| Ends                 | Names                                                                                                                                                      |
| -------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Arrowheads and marks | `classic`, `block`, `open`, `async`, `openAsync`, `doubleBlock`, `diamond`, `oval`, `box`, `circlePlus`, `halfCircle`, `baseDash`, `dash`, `cross`, `none` |
| Crow's foot ends     | `ERone`, `ERmandOne`, `ERzeroToOne`, `ERmany`, `ERoneToMany`, `ERzeroToMany`                                                                               |

`startFill false` or `endFill false` makes a shape hollow.

## Where the label sits

### By a word

`labelAt` is `start`, `middle` or `end`: where every layout but a sequence puts the label along
the line. `start` and `end` are past the end's arrowhead and texts. Without `labelAt` the layout
finds the label a clear place.

It is read from the line's style blocks. A kind's look or a theme that sets it warns.

### By numbers, in a fixed view

A `layout fixed` view puts a line's label as draw.io does:

| Key                   | What it sets                                                                                                    |
| --------------------- | --------------------------------------------------------------------------------------------------------------- |
| `labelAt ALONG, AWAY` | `-1` is the start, `0` halfway along the line and `1` its end. `AWAY` is pixels off it. `ALONG` alone works too |
| `labelOffset DX, DY`  | An offset from that point, or from a word's spot                                                                |
| `align`               | `left` puts the label to the right of that point                                                                |
| `verticalAlign`       | `bottom` puts the label above it                                                                                |

The numbers of `labelAt`, like `labelOffset`, `anchor` and `anchorOffset`, are one item's. So they
are read only from a block that names it, under any theme. In any other block they are a warning
and do nothing, and `labelAt` takes only its words.

### Beside its spot

Any block of a line may set its `align` and `verticalAlign`. A line kind's look and a theme may
not, and warn.

They place a label beside its spot, so on a line with none they do nothing. Under the `drawio`
theme a line with a look of its own has its middle for one, as in draw.io.
