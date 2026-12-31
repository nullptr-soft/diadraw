# Connectors

A long line, or a line to a step another view draws, can be drawn as connectors instead: small
labelled symbols that say "carry on at the one with the same label". The line stays one line in the
model; only this view draws it in two parts.

```
view main {
  exclude archive
  connector "A" err -> read         // a pair of circles labelled A
  connector "P2" post -> archive    // archive is left out: an off-page connector at post
}
```

## Writing a connector

`connector "label" line` names its line as `route` does: by its ends when no other line joins them
(`connector "A" a -> b`), or by the relationship's name (`connector "A" retry`). The label is
required; it is what the two connectors of a pair have in common.

One label stands for one place to carry on at: lines that share a label must end at the same
element as the view draws it.

`connector` is a contextual keyword: in a list, as in `include api connector db`, it is the name
of an element, since a list ends with its line.

This is not UML's connector between parts or ports, which is a line of kind `uml:connects`.

## What the view draws

| The view shows                    | It draws                                                                                     |
| --------------------------------- | -------------------------------------------------------------------------------------------- |
| Both ends of the line             | A pair: a short line from the source into a circle, and from a second circle into the target |
| One end, and leaves the other out | An off-page connector at the end it shows: a pentagon pointing down                          |

The off-page connector has the line's label on its short line, which meets the pentagon as a
pair's part meets its circle.

A line between hidden descendants is drawn between their visible ancestors, as any line is, and so
are its connectors.

A connector is sized for its label at the theme's size. A larger `fontSize` from the line's look
is drawn in the connector only as large as fits it.

### What each part of a pair shows

- The line's label and classifiers go on the first part.
- Each part draws the end it touches, its role, multiplicity, qualifiers and marks, and none of
  the other end's.
- A mark is a diamond, an arrowhead or a cross, whether it comes from the end, a style or the
  line's kind.

At its connector a part repeats the arrowhead the line has at the other end (a classic, open or
filled block one), so the way the line goes shows there too:

| The line  | The part     | At its circle                          |
| --------- | ------------ | -------------------------------------- |
| `a -> b`  | the source's | runs into it with the line's arrowhead |
| `a <-> b` | the target's | leaves it with one                     |

No other mark is drawn at a connector: not a diamond, a crow's foot or UML's hollow triangle.

The test is by shape. So a kind whose direction is drawn as some other mark shows no direction at
a connector yet: BPMN's `bpmn:messageflow`, with its hollow head, or an `async` half arrowhead.

## Where the connectors are placed

Each automatic layout places the connectors as it places nodes, each in its end's container and
lanes.

A fixed layout keeps its containers and lanes as drawn and puts each connector just off a side of
its end:

- out of the source along the view's direction, and into the target against it;
- out of a port's side for a line at a port.

So a connector there can fall outside its end's lane.

## The connectors are part of the line

- Clicking a connector selects the line.
- SVG gives the connectors the line's `data-id` and the class `dd-edge dd-connector`.
- The draw.io export writes them as draw.io's on-page and off-page references, each with its own
  short line.
- Removing the line removes its connectors.
- Renaming or reconnecting the line rewrites the line the connector names, as it does a route's.

## Warnings

| Written                                            | The warning                        |
| -------------------------------------------------- | ---------------------------------- |
| A second `connector` for the same line             | The last one wins                  |
| A `route` for a line the view draws as connectors  | It has no route of its own to bend |
| An empty label                                     | Asks for a label                   |
| One label for lines that end at different elements | Asks for another label             |
| A connector the view cannot draw                   | Says the connector draws nothing   |

The view cannot draw a connector when:

- neither end of the line is in the view;
- the view draws no line of its own between its ends: both are inside one element, one is inside
  the other, or another line already joins the same two elements;
- the view is a scenario's, which draws steps.

## Lines that end on a line

A line that ends on a line has no end of its own for a connector: the view draws it whole, with a
warning.

A line or a link (`on`) to a line drawn as connectors goes to the middle of its short line at the
source, or at the target when only the target is drawn. The draw.io export ends it on that short
line too.
