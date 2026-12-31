# Base shapes

`shape`, in a style block, takes a base shape:

```
style db { shape cylinder }
style gate { shape rhombus }

model {
  db = container "Orders"
  gate = process "Paid?"
}
```

| Shapes                   | Names                                                                                                                                                                                                                                                                                                                                                        |
| ------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Outlines and symbols     | `rect`, `rounded`, `ellipse`, `circle`, `rhombus`, `triangle`, `hexagon`, `octagon`, `cylinder`, `parallelogram`, `trapezoid`, `document`, `cloud`, `actor`, `person`, `note`, `card`, `step`, `arrow`, `process`, `stadium`, `cube`, `swimlane`, `folder`, `queue`, `interface`, `text`, `image`, `invisible`, `bar`, `frame`, `module`, `lifeline`, `port` |
| Flowchart outlines       | `delay`, `display`, `stored`, `internal`, `tape`, `drum`, `documents`, `papertape`, `manualinput`, `manual`, `merge`, `extract`, `collate`, `sort`, `offline`, `parallel`, `bracket`, `cardfile`                                                                                                                                                             |
| A flowchart's loop limit | `looplimit`                                                                                                                                                                                                                                                                                                                                                  |
| A table and its rows     | `table`, `row`                                                                                                                                                                                                                                                                                                                                               |
| Drawn from their lines   | `category`, `arc`                                                                                                                                                                                                                                                                                                                                            |
| A pin                    | `pushpin`                                                                                                                                                                                                                                                                                                                                                    |

## What some of them draw

| Shape             | What it draws                                                                                             |
| ----------------- | --------------------------------------------------------------------------------------------------------- |
| `bar`             | A filled bar: a fork or join in activity diagrams                                                         |
| `pushpin`         | A pin to put on a card or a map: a head in its `fill` on a needle in its `stroke`, with its name below it |
| `table`           | Its name in a header, and its children as rows under it                                                   |
| `row`             | A row of a `table`                                                                                        |
| `category`, `arc` | A category set's circle and Barker's exclusive arc, drawn from the lines `in` them                        |

An ER entity and its attributes are drawn as a `table` and its `row`s (see
[Tables, rows, category sets and arcs](../libraries/kind-tables.md)).
[Category sets and exclusive arcs](category-sets-and-exclusive-arcs.md) has
`category` and `arc`.

## Flowchart outlines

`delay` to `cardfile` are the flowchart outlines that the flowchart library's kinds draw. Each is
named as the kind that draws it: `tape` is `fc:tape`'s reel, and `papertape` is `fc:papertape`'s
strip.

| Shape     | What it is                                                                       |
| --------- | -------------------------------------------------------------------------------- |
| `bracket` | The exception to the naming: the bracket that `fc:comment` draws beside its text |
| `merge`   | `fc:merge`'s triangle. UML's merge node (`uml:merge`) is a diamond, `rhombus`    |

## A loop limit

`looplimit` is a flowchart's loop limit, a box with its top corners cut. With children it is drawn
round them as a loop:

- The begin limit is above them, and the end limit, its bottom corners cut, below.
- A flow line runs from the begin limit to each child that no line inside the loop enters.
- A flow line runs to the end limit from each child that no line inside the loop leaves.

Lines into the loop end at its begin limit, and lines out of it start at its end limit, unless
the line's `route` does one of these:

- Fixes that end elsewhere on the loop. The line is then drawn as any other.
- Has bend points.
- Fixes the other end where the line does not go round the boxes from it, on a turned box, say
  (see [Routes](routes.md#where-the-line-leaves-and-enters)).

A line between an `fc:loop` and a step inside it is a warning, since that flow is drawn already.
