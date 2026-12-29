# Notes, decorations and connectors

## Notes and decorations

Notes, free text, boxes, legends and the arrows between them belong to one view, not to the model:
they annotate a diagram without adding elements to it, so other views of the same model stay clean.

```
view checkout of shop {
  include *
  layout direction right
  text "Checkout, container level" { fontSize 18 bold true }
  note consistency "Orders are eventually consistent" below db
  note "Owned by team Web" left of web
  box pci "PCI scope" around api db
  note "Check the cache TTL"
  note "Draft" at 40, -80 size 160, 60
  note legacy "Legacy: remove in Q3" below db {
    fill "#fee2e2"
    stroke "#dc2626"
  }
  legend below db
  consistency -> api
}
```

| Item                                                | Placed                                                                          |
| --------------------------------------------------- | ------------------------------------------------------------------------------- |
| `note [name] "text" [anchor] [{ look }]`            | a sticky note; attached to an element it gets a dashed line                     |
| `text [name] "text" [anchor] [{ look }]`            | free text, a title or caption                                                   |
| `box [name] ["label"] around a b … [{ look }]`      | a dashed, rounded frame around the boxes of the elements, label at the top left |
| `box [name] ["label"] at X, Y size W, H [{ look }]` | a frame at fixed coordinates                                                    |
| `legend [name] [anchor] [{ look }]`                 | a key to what the view draws (below)                                            |
| `[name =] end -> end [{ look }]`                    | a line from a decoration to an element or another decoration ([below](#arrows)) |

An anchor is `below`, `above`, `left of` or `right of` an element of the view, or `at X, Y` with an
optional `size W, H`. Without one, text stacks above the diagram and notes and legends stack in a
column on its right. Decorations are placed after the layout, so they never move elements: one that would cover
a box, a relationship's label or another note steps further out from its element. A note wraps at 200 px.

- The name is optional and must be unique in the view; it lets edits and hosts address the item
  (the SVG carries it as `data-name`, and every decoration has `data-decoration="<index>"` and
  the class `dd-decoration dd-note|dd-text|dd-box|dd-legend|dd-arrow`).
- The look is a block of `key value` entries, as a style block takes them, on the decoration's
  line or one to a line: `fill`, `stroke`, `strokeWidth`, `dashed` (boxes are dashed unless
  `dashed false`), `dashPattern`, `rounded`, `opacity`, `fontColor`, `fontSize`, `bold`, `italic`,
  `align`, `verticalAlign`. Any other key is a warning and is left out, since a decoration draws
  none. A `fontStyle` with bold or italic in it warns, since a decoration writes those as
  `bold true` and `italic true`; its bold and italic are read that way and any other bits stay
  `fontStyle`. The printer keeps a look on the decoration's line while that line stays within
  100 columns, and writes a longer one a key to a line. A decoration with no look of its own stays
  one line. The look of every note at once comes from the theme: its `style note` rule. The
  document's `style note` block styles the elements of kinds the document builds on note
  (`kind remark = note { }`), not these notes, and warns when there are none.
- `style "…"` on a decoration is an error that shows the block to write instead
  (`text "Title" style "fontSize=18;fontStyle=1"` gives `{ fontSize 18 bold true }`), or, when the
  block is there too, says to delete the string. The block it shows holds only the keys a
  decoration draws, so a `shape=…` in the string does not carry over; a string with none of them
  (`style "shape=hexagon"`) says to delete it.
- Removing an element removes the decorations attached to it or framing it, and the arrows that
  end at it or at one of them.
- On the canvas a decoration is selected by a click, as an element is (a box by a click inside it
  on nothing smaller), and Delete removes its line. Dragging a note, text or legend, or a box placed
  `at X, Y`, pins it where it is dropped: its anchor becomes `at X, Y`, its top-left corner in whole
  numbers, and its size and look stay. A note pinned so is no longer attached: it has no dashed
  line, and removing the element leaves it. A box `around` elements goes with them and is not
  dragged, and neither is an arrow.
- `note`, `text`, `box`, `legend` and `around` are contextual keywords: elements can still have
  those names. In a list of names each is a name (`include api legend db`), since a list ends with
  its line and a decoration starts its own.
  A decoration's name that is also an element's id is a warning: `note customer "VIP"` is a free
  note named `customer`, and the warning shows `note "VIP" below customer`, which attaches it.
  Inside a scenario, `note "…" over …` and `note "…" left of …` are steps, not decorations.

### Legend

A legend is a key to the view, made from what the view draws, so it never goes stale. It has no
text of its own: under the heading "Legend" it lists, each with a sample drawn as the view draws
it, in the view's theme and with the document's style rules (but without a C4 type line, which
the label beside it says):

- each element kind the view draws as a box (an element drawn as the boundary round its children
  is not one), by its library label (`User task`), C4's type for a built-in C4 kind
  (`Software System`), or its name (`Process`). A `c4:instance` is listed as what it is an instance
  of, unless its own kind's style rules, or a kind declared on it, give it a look or shape of its
  own: `Container instance`, or `Container replica` for a `kind replica = c4:instance`;
- each tag a style rule gives a look of its own, with the kind it is on:
  `Software System (external)`, `Container instance (hot)` (or `Container (hot) instance` when the
  tag is on what it is an instance of, and `Container (hot) instance (hot)` when on both). An
  element with such a tag is listed there and not under its plain kind, and a tag no rule draws
  differently is not listed;
- each line kind (`Inherits`, `Aggregates`), and each line tag with a look (`Relationship (async)`),
  with a plain line (`Relationship`) beside them when the view also draws one.

Within each of these groups, the rows come in the order the view's elements and lines are written.
In a view of a scenario it lists the participants' kinds; the messages are not listed yet.

Its look takes `fill` (the theme's background unless it says), `stroke`, `strokeWidth`, `dashed`,
`dashPattern`, `rounded` and `opacity` for its frame, and `fontColor`, `fontSize` and `italic` for
its text; any other key is a warning, and a `fontStyle` is read for its italic only. Its rows grow
with `fontSize`. A `size` smaller than its rows does not cut them: they run past the frame. A
legend placed by an element has no dashed line to it, and goes with the element when that is
removed, as a note does; a name that is also an element's id warns, and shows
`legend below <element>`. A word that starts an anchor (`below`, `above`, `left`, `right`, `at`)
or a look string (`style "…"`) is never a legend's name, so `legend left` is an anchor that lacks
its `of` and element.

```
view containers of shop {
  include **
  legend key below db { fontSize 12 }
}
```

### Arrows

An arrow is a line from a note, text, box or legend to an element, or to another of them: a note
pointing at the element it explains, a caption pointing at a box, two notes linked. Like the
decorations it joins, it belongs to the view, and the model and its exports know nothing of it.

```
view checkout of shop {
  include *
  note memo "Eventually consistent" below db
  text title "Checkout"
  memo -> api                                        // a note to an element
  memo -> web                                        // and to another: one arrow each
  title -> memo { dashed false startArrow classic }  // two decorations, a head at each end
  plain = title -> db { endArrow none }              // a plain line, with a name
}
```

- It is written in the view as a relationship is in the model, with no keyword: `memo -> api`, or
  `plain = title -> db` with a name. A view's statement that starts with a name and `->` is an
  arrow (it may go on over lines indented under its first, as any statement does). An element
  end may be read from the top level, as `.db`, as a relationship's may, and that is how an arrow reaches an element that shares a decoration's name: `t -> .memo`.
- Each end is a decoration's name in the view or an element the view draws, and at least one end
  is a decoration: between two elements, write the relationship in the model. A decoration needs a
  name to be an end. The name may be written below the arrow, as the view's statements may come in
  any order. A decoration's name comes before an element's id of the same name, which is warned
  about where the decoration is written.
- It is written with `->` alone, which draws a head at its end; `startArrow` and `endArrow` in its
  look set the heads. `<->` is an error that shows `{ startArrow classic }`, and `->>` or
  `-[kind]->` one that shows the look setting the heads, as an arrow has no kind.
- An end that names a relationship is an error, as is one that names another arrow: an arrow's
  name never hides an element of the same id. The same arrow written twice is a warning, and so is
  an arrow from a note to the element it is placed beside, which draws its dashed line there
  already. So is the arrow the other way round (give the first `{ startArrow classic }`), and one
  between a box and an element it is drawn around, which has no room to be drawn.
- It is drawn after the layout and after the other decorations, so it never moves an element: a
  straight line between the outlines of its ends, along the line between their middles. It is
  drawn in the theme's frame colour, dashed as a note's line is, over the elements.
- Its look takes `stroke`, `strokeWidth`, `dashed` (`dashed false` for a solid line),
  `dashPattern`, `opacity`, `startArrow` and `endArrow` (the heads a line takes, `none` for none).
  Any other key is a warning and is left out.
- The arrow has an optional name (`plain = title -> db`), as every decoration does, but it is never
  an end itself.
- An end at an element the view does not draw is a warning, and the arrow is not drawn. Removing a
  decoration on the canvas removes the arrows that end at it.
- On the canvas, a click near its line selects it and Delete removes it. A selected arrow has a
  handle on each end: drag one onto an element or another decoration to move that end there. A
  selected note, text, box or legend has a handle on its right: drag it onto an element or another
  decoration to draw an arrow there, and drag an element's handle onto a decoration to draw one from
  the element. A decoration without a name is given one (`note1`, `text1`) when it becomes an end.
- The SVG gives an arrow the class `dd-decoration dd-arrow` and its `data-decoration` index. The
  draw.io export leaves arrows out for now.

## Connectors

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

- `connector "label" line` names its line as `route` does: by its ends when no other line joins
  them (`connector "A" a -> b`), or by the relationship's name (`connector "A" retry`).
  The label is required; it is what the two connectors of a pair have in common.
- When the view shows both ends of the line, it draws a pair: a short line from the source into a
  circle, and from a second circle into the target. The line's label and classifiers go on the
  first part. Each part draws the end it touches, its role, multiplicity, qualifiers and marks (a
  diamond, an arrowhead or a cross, whether it comes from the end, a style or the line's kind), and
  none of the other end's. At its connector a part repeats the arrowhead the line has at the
  other end (a classic, open or filled block one), so the way the line goes shows there too: the
  source's part of `a -> b` runs into its circle with the line's arrowhead, and the target's part of
  `a <-> b` leaves its circle with one. No other mark is drawn at a connector: not a diamond, a
  crow's foot or UML's hollow triangle. The test is by shape, so a kind whose direction is
  drawn as some other mark (BPMN's `message`, with its hollow head, or an `async` half arrowhead)
  shows no direction at a connector yet.
- When the view shows one end and leaves the other out, it draws an off-page connector at the end it
  shows: a pentagon pointing down, with the line's label on its short line, which meets the
  pentagon as a pair's part meets its circle.
- A line between hidden descendants is drawn between their visible ancestors, as any line is, and
  so are its connectors.
- Each automatic layout places the connectors as it places nodes, each in its end's container and
  lanes. A fixed layout keeps its containers and lanes as drawn and puts each connector just off a
  side of its end, out of the source along the view's direction and into the target against it,
  and out of a port's side for a line at a port, so a connector there can fall outside its end's
  lane.
- The connectors are part of the line: clicking one selects the line, and SVG gives them the line's
  `data-id` and the class `dd-edge dd-connector`. The draw.io export writes them as draw.io's
  on-page and off-page references, each with its own short line.
- Removing the line removes its connectors, and renaming or reconnecting it rewrites the line
  the connector names, as it does a route's.
- A connector is sized for its label at the theme's size; a larger `fontSize` from the line's look
  is drawn in the connector only as large as fits it.
- One label stands for one place to carry on at: lines that share a label must end at the same
  element as the view draws it.
- Warnings: a second `connector` for the same line (the last one wins), a `route` for a line the
  view draws as connectors (it has no route of its own to bend), an empty label, one label for
  lines that end at different elements, and a connector the view cannot draw: neither end of the
  line is in the view, the view draws no line of its own between its ends (both are inside one
  element, one is inside the other, or another line already joins the same two elements), or the
  view is a scenario's, which draws steps.
- A line that ends on a line has no end of its own for a connector: the view draws it whole, with
  a warning. A line or a link (`on`) to a line drawn as connectors goes to the middle of its short
  line at the source, or at the target when only the target is drawn; the draw.io export ends it
  on that short line too.
- This is not UML's connector between parts or ports, which is a line of kind `uml:connects`.
- `connector` is a contextual keyword: in a list, as in `include api connector db`, it is the name
  of an element, since a list ends with its line.
