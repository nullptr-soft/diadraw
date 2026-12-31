# Style keys for elements

A block's keys set the look, one `key value` per line:

```
style api {
  fill "#dae8fc"
  stroke "#6c8ebf"
  strokeWidth 2
  dashed true
  dashPattern "4 2"
  italic true
}

model {
  api = process "API"
}
```

| Keys for                                         | Keys                                                                                                                                           |
| ------------------------------------------------ | ---------------------------------------------------------------------------------------------------------------------------------------------- |
| The fill and the outline                         | `fill`, `stroke`, `strokeWidth`, `dashed`, `dashPattern`, `rounded`, `double`, `opacity`                                                       |
| The text                                         | `fontColor`, `fontSize`, `fontStyle`, `bold`, `italic`, `lineFontStyles`, `fontRuns`, `fontFamily`                                             |
| Where the label sits                             | `align`, `verticalAlign`, `labelPosition`, `verticalLabelPosition`, `spacingTop`, `spacingLeft`, `spacingRight`, `spacingBottom`, `boundedLbl` |
| draw.io's shapes                                 | `size`, `direction`, `tabWidth`, `tabHeight`, `tabPosition`, `jettyWidth`, `jettyHeight`                                                       |
| Ports, frames, lifelines, swimlanes and gateways | `side`, `labelAt`, `bodyFill`, `participant`, `lifelineDashed`, `horizontal`, `gatewayMarker`                                                  |
| The kind's text                                  | `kindText`                                                                                                                                     |
| Adornments                                       | `anchor`, `anchorOffset`                                                                                                                       |

[Style keys for lines](line-style-keys.md) has a line's keys, and [Base shapes](base-shapes.md)
what `shape` takes.

## How a value is written

`labelAt`, `labelOffset`, `anchor`, `anchorOffset` and `lineFontStyles` take several numbers as a
view's pins do: `labelOffset 0, 10`. In quotes (`"0,10"`) they are an error that shows this
spelling, and are not read.

In a block an on-off key is written `true` or `false`. `1` or `0` there is a warning that shows
which: `dashed 1` warns, write `dashed true`.

Unknown keys are kept, so draw.io's styles pass through. These get a warning:

- A key one letter or two from a known one: `fontcolor`, `colour`.
- A word where a key takes a number: `fontStyle bold`, `dashed yes`.

## The fill and the outline

| Key           | What it takes                                     |
| ------------- | ------------------------------------------------- |
| `dashPattern` | With `dashed true`, the dashes in quotes: `"4 2"` |
| `double`      | A second outline inside the first                 |
| `opacity`     | 0–100                                             |

## The text

| Key              | What it takes                                                                                             |
| ---------------- | --------------------------------------------------------------------------------------------------------- |
| `fontStyle`      | Bold 1, italic 2, underline 4, strike-through 8                                                           |
| `bold`, `italic` | `true` or `false`                                                                                         |
| `lineFontStyles` | One `fontStyle` per line of the label, such as `0, 1` for a plain first line and a bold second            |
| `fontRuns`       | Runs of the label's code points, line breaks included, each `count:fontStyle` and all in quotes           |
| `fontFamily`     | A label's font, on an element or a line: `"Courier New"`, or a list such as `"Permanent Marker, cursive"` |

`fontRuns "5:0,4:8,5:0"` is "Text " plain, "Text" struck through and " Text" plain. It is ignored
when the counts do not add up to the label, as after an edit. While `fontRuns` applies,
`fontStyle` and `lineFontStyles` do not.

A viewer without the `fontFamily` falls back on the theme's font, or on Helvetica and Arial for an
imported item.

## Where the label sits

The spacing keys keep room clear around a label in the shape, or off its corner.

- With both a `labelPosition` of `left` or `right` and a `verticalLabelPosition` of `top` or
  `bottom`, the label is off that corner, aligned in a box of the shape's size there.
- A negative spacing, down to -10000, moves that box back towards the shape. Negative ones count
  nowhere else.
- A label on one side takes no spacing.

`boundedLbl true` keeps the label off a cube's depth, a note's fold and a folder's tab.

A `labelPosition` of `left` or `right` said alone puts the label beside the shape, whatever is
under it says of above and below. A UML accept time's name is below it, and beside it with
`labelPosition right`.

For this, the document's style blocks count together, then each kind from the element's own to
its base, then the theme's blocks.

## draw.io's shape keys

| Key                                       | What it sets                                                                                     |
| ----------------------------------------- | ------------------------------------------------------------------------------------------------ |
| `size`                                    | A cube's depth, a note's folded corner, how far an octagon's corners are cut                     |
| `direction` of a cube                     | Where the depth is: `east` top left, `south` top right, `west` bottom right, `north` bottom left |
| `tabWidth`, `tabHeight` and `tabPosition` | A folder's square tab. `tabPosition` is `left` or `right`                                        |
| `jettyWidth` and `jettyHeight`            | A module's two jetties                                                                           |

A folder with a square tab that holds elements writes its name in the tab.

## Ports

| Key       | What it sets                                                                                      |
| --------- | ------------------------------------------------------------------------------------------------- |
| `side`    | The side of its owner the port sits on: `north`, `south`, `east` or `west`                        |
| `labelAt` | Whether the port's name is drawn inside its owner or outside: `inside`, or `outside`, the default |

See [Ports](ports-and-groups.md#where-a-port-sits).

## Frames

| Key                     | What it sets for a `frame`                                         |
| ----------------------- | ------------------------------------------------------------------ |
| `tabWidth`, `tabHeight` | Its name tab, at least 10 × 15. Without them the tab fits the name |
| `fill`                  | The tab's colour                                                   |
| `bodyFill`              | The colour of the rest of the frame, which is otherwise unfilled   |

A filled body is drawn under the lifelines, containers, boxes, groups and smaller frames it
encloses, and over those that enclose it. A frame drawn with the `drawio` theme keeps its place,
as in draw.io.

A tab set by `tabWidth` or `tabHeight` is never larger than the frame. A `size f W, H` line in the
view makes room for a wider one, whether the frame has children or not:

- A frame with children is as wide as they make it, or as its `size` where that is wider.
- It gets the usual room above them, whatever its tab's height.

## Lifelines

A `lifeline` draws its label in a head `size` deep (40 by default), and a dashed line down its
middle.

| Key                    | What it does                  |
| ---------------------- | ----------------------------- |
| `participant umlActor` | Makes the head a stick figure |
| `lifelineDashed false` | Makes the line solid          |

## Swimlanes

| Key                | What it sets for a `swimlane`                                                                        |
| ------------------ | ---------------------------------------------------------------------------------------------------- |
| `size`             | How deep its header is, 26 without one                                                               |
| `fill`             | The header's colour                                                                                  |
| `bodyFill`         | The body's colour. Without one the body takes the `fill` too, and `bodyFill none` leaves it unfilled |
| `horizontal false` | Puts the header down the left side, `size` wide, with the name turned up in its middle               |

`size` and `bodyFill` are draw.io's startSize and swimlaneFillColor. An import writes
swimlaneFillColor's unfilled default as `bodyFill none`. A frame's body, by contrast, is unfilled
without a `bodyFill`.

With a `size`, the name sits in the header where `verticalAlign` and the spacing keys put it. An
automatic layout keeps its usual room above a container's children, so a deeper header is for a
`layout fixed` view, where the children are pinned.

A UML kind drawn as a container takes `bodyFill` too (see
[UML kinds that hold others](library-drawings.md#uml-kinds-that-hold-others)). So does an element
with compartment lines and children (see [Compartments](compartments-and-ends.md)).

## Gateways

`gatewayMarker false` draws a `bpmn:exclusive` gateway without its X, as BPMN's
`isMarkerVisible="false"` does.

## Kind text

`kindText false` leaves out the kind's text beside an element's name:

| The kind's text                           | For example                                                                                 |
| ----------------------------------------- | ------------------------------------------------------------------------------------------- |
| C4's type                                 | `[Container: Java]` becomes `[Java]`                                                        |
| The label of a library kind that draws it | `[Cloud SQL]` (see [`kindLabel`](../libraries/kind-text.md#the-kinds-label-under-the-name)) |
| A kind's stereotype                       | A UML data type's «dataType», `[Software System]` beside a boundary's name                  |

The element's own classifiers stay. An element whose name is not written is still named by its
kind's label, and the box is sized without the line.

| Written                                            | What it does                                                                       |
| -------------------------------------------------- | ---------------------------------------------------------------------------------- |
| `style * { kindText false }`                       | Turns it off for the whole document                                                |
| `kindText true` in a more specific block           | Turns it back on                                                                   |
| `kindText` in a declared kind's body               | Sets it for its elements where no block does, since blocks draw over a kind's look |
| The Properties panel's **Kind text** box, unticked | Writes `kindText false` in the element's block                                     |

It is the document's. A theme's rule warns and ignores it, where it would hide text the layout
made room for. So do a block for lines and a relationship kind's body: a line's keyword, such as
«include», is what the line means.

A library says whether its kind draws its label with the manifest's `kindLabel`.

## Adornments

`anchor X, Y` makes an element in a container (and in no `group`) an adornment of it, as draw.io's
relative geometry does.

In a `layout fixed` view the adornment sits at that fraction of its parent's box, moved by
`anchorOffset DX, DY` pixels: `1, 0` is the top right corner. It stays there when the parent is
moved or resized.

- Its size comes from `size`. A `pin … at` does not move it.
- Dragging it changes its `anchorOffset`.
- An adornment is a leaf: it neither sizes its parent nor wraps children of its own.
