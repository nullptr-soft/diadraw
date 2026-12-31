# The flowchart library

`import "flowchart" as fc` gives the flowchart symbols of Ecma-4, ISO 5807 and draw.io's
Flowchart palette. Version 1.0.0 has 27 element kinds and 5 line kinds. `process`, `decision`,
`start` and `end` stay built in.

```diadraw example
import "flowchart" as fc

model {
  begin = start "Start"
  read = fc:data "Read order"
  each = fc:loop "For each line" {
    price = fc:predefined "Price the line"
  }
  invoice = fc:document "Invoice"
  finish = end "End"
  hint = fc:comment "One line per product"
  begin -> read
  read -> each
  each -> invoice
  invoice -[fc:transport]-> finish
  hint -[fc:annotates]-> each
}

view chart {
  include *
}
```

[Drawing flowcharts on the canvas](../guide/flowcharts.md) shows how to add these symbols in the
apps.

## Every kind

After `import "flowchart" as fc`, `flowchart:data` is `fc:data`.

[Every kind of the flowchart library](../../assets/builtin/flowchart/diadraw-library.json)

### Every kind of line

[Every kind of line of the flowchart library](../../assets/builtin/flowchart/diadraw-library.json#relationships)

## Operations

Nine kinds are built on the built-in `process`, so `style process { … }` reaches them all:

| Kind          | Symbol                          | Stands for                                 |
| ------------- | ------------------------------- | ------------------------------------------ |
| `predefined`  | A box with a bar down each side | A subroutine, treated as one step          |
| `preparation` | A hexagon                       | Setting a switch, initialising a routine   |
| `manual`      | A trapezoid, wide side up       | An offline step at the speed of a person   |
| `auxiliary`   | A square                        | An offline step on separate equipment      |
| `merge`       | A triangle, point down          | One ordered set made from several          |
| `extract`     | A triangle, point up            | The subsets of a set that meet a criterion |
| `collate`     | Two triangles, point to point   | Merging and extracting at once             |
| `sort`        | A diamond cut across the middle | A set arranged by a key                    |
| `delay`       | A box with a rounded right side | A wait before the flow goes on             |

## Data and media

`data` is a parallelogram: data on any medium, or an input or output step. Fourteen media are
built on it, so `include fc:data` takes them all into a view:

| Kind          | Symbol                                                 | Medium                  |
| ------------- | ------------------------------------------------------ | ----------------------- |
| `document`    | A sheet with a wavy bottom edge                        | A printed document      |
| `documents`   | Sheets stacked one behind the other                    | Several documents       |
| `manualinput` | A box with a sloping top                               | A keyboard or a console |
| `card`        | A card with its top left corner cut                    | Punched cards           |
| `carddeck`    | A box in perspective                                   | A deck of cards         |
| `cardfile`    | A card with a corner mark behind it                    | A file of cards         |
| `papertape`   | A strip with wavy top and bottom edges                 | Punched tape            |
| `tape`        | A reel: a circle with a tail                           | Magnetic tape           |
| `drum`        | A cylinder lying on its side                           | A magnetic drum         |
| `disk`        | An upright cylinder                                    | A magnetic disk         |
| `internal`    | A box with a line inside its top and left edges        | Internal storage        |
| `stored`      | A box with a rounded left side and a hollow right side | Stored data, online     |
| `offline`     | A triangle, point down, with a bar near the point      | Offline storage         |
| `display`     | A box with a pointed left side and a rounded right one | A display unit          |

## Flow control and comments

| Kind       | Symbol                                             | Stands for                        |
| ---------- | -------------------------------------------------- | --------------------------------- |
| `parallel` | Two parallel bars, without a name                  | Paths that run at once            |
| `loop`     | A begin limit and an end limit, each with its name | A loop round the steps it repeats |
| `comment`  | Its text beside an open bracket                    | More about a step or a line       |

## Kinds that hold steps

Two kinds hold other elements. The rest say `canContain: false`, or are built on one that does.

| Kind         | Its children    | Where they are drawn                               |
| ------------ | --------------- | -------------------------------------------------- |
| `loop`       | The loop's body | Between its two limits                             |
| `predefined` | The subroutine  | Only in a view of it, such as `view steps of bill` |

`predefined` says `closed: true` for this
([What a kind's elements can hold](kind-contents.md#closed-kinds)).

## Line kinds

A plain `->` is the flow. The library adds five kinds of line:

| Kind        | Drawn as                | Stands for                           |
| ----------- | ----------------------- | ------------------------------------ |
| `transport` | A double arrowhead      | A medium carried by hand or vehicle  |
| `link`      | A zig-zag in its middle | Data sent over a network             |
| `deferred`  | Dotted                  | A flow beyond the chart's time scale |
| `jump`      | A bar across its start  | A jump past the normal flow          |
| `annotates` | Dashed, no arrowhead    | A comment's link to a step or a line |

`annotates` says `connects` with `comment` as the source. A line that you draw from a comment on
the canvas is therefore written `-[fc:annotates]->`.

## draw.io

The draw.io export writes each kind as a draw.io shape, most of them from draw.io's Flowchart
palette, `mxgraph.flowchart.…`. Two kinds share another's shape: `offline` is written as a `merge`
is, and `cardfile` as a `card` is.

The draw.io import reads a page's shapes as these kinds only on a flowchart page. That is a page
which is not read as UML, entity relation or BPMN, and which has either of these:

- a shape that only a flowchart draws, such as a loop limit, an off-page connector, or one of the
  palette's own that the library has a kind for
- a rhombus together with a parallelogram, a hexagon or a box with side bars

| On a flowchart page                                    | Read as                                        |
| ------------------------------------------------------ | ---------------------------------------------- |
| A palette shape that the library has a kind for        | Its kind                                       |
| A plain shape that the palette shares: a parallelogram | Its kind: `data`                               |
| A loop limit and a flipped one with the same label     | One `loop`, which holds the steps between them |
| A loop limit without its partner                       | A `process` with the limit's shape             |
