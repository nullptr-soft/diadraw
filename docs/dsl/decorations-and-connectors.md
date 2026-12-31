# Notes and decorations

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
  note "Two people review each change" right of web size 120, 90
  note legacy "Legacy: remove in Q3" below db {
    fill "#fee2e2"
    stroke "#dc2626"
  }
  legend below db
  consistency -> api
}
```

| Item                                                | Placed                                                                                        |
| --------------------------------------------------- | --------------------------------------------------------------------------------------------- |
| `note [name] "text" [anchor] [size] [{ look }]`     | a sticky note; attached to an element it gets a dashed line                                   |
| `text [name] "text" [anchor] [size] [{ look }]`     | free text, a title or caption                                                                 |
| `box [name] ["label"] around a b … [{ look }]`      | a dashed, rounded frame around the boxes of the elements, label at the top left               |
| `box [name] ["label"] at X, Y size W, H [{ look }]` | a frame at fixed coordinates                                                                  |
| `legend [name] [anchor] [size] [{ look }]`          | a key to what the view draws ([below](#legend))                                               |
| `[name =] end -> end [{ look }]`                    | a line from a decoration to an element or another decoration ([Arrows](decoration-arrows.md)) |

## Where a decoration goes

An anchor is `below`, `above`, `left of` or `right of` an element of the view, or `at X, Y`. Without
one, text stacks above the diagram, and notes and legends stack in a column on its right.

Decorations are placed after the layout, so they never move elements. One that would cover a box,
a relationship's label or another note steps further out from its element.

## How large it is

A size is `size W, H`, after the anchor or without one. `note "Hi" right of api size 200, 80` stays
beside its element at that size. Both numbers are more than 0.

| Without a size          | How large it is                                    |
| ----------------------- | -------------------------------------------------- |
| A note                  | As large as its text needs, wrapped at 200 px      |
| A text                  | As large as its text                               |
| A legend                | As large as its rows                               |
| A box `around` elements | As large as they need: it takes no size of its own |

A box `at X, Y` always has a size.

## Names

The name is optional and must be unique in the view. It lets edits and hosts address the item:

| In the SVG                  | What it holds                                                                      |
| --------------------------- | ---------------------------------------------------------------------------------- |
| `data-name`                 | the decoration's name                                                              |
| `data-decoration="<index>"` | the decoration's index; every decoration has it                                    |
| `class`                     | `dd-decoration` and one of `dd-note`, `dd-text`, `dd-box`, `dd-legend`, `dd-arrow` |

A decoration's name that is also an element's id is a warning. `note customer "VIP"` is a free
note named `customer`, and the warning shows `note "VIP" below customer`, which attaches it.

### Words that are also names

`note`, `text`, `box`, `legend` and `around` are contextual keywords: elements can still have the
names `text`, `box`, `legend` and `around`. An element cannot be named `note`, which is also the
base of the kinds drawn as a note.

In a list of names each is a name (`include api legend db`), since a list ends with its line and a
decoration starts its own.

Inside a scenario, `note "…" over …` and `note "…" left of …` are steps, not decorations.

## The look

The look is a block of `key value` entries, as a style block takes them, on the decoration's line
or one to a line. It takes `fill`, `stroke`, `strokeWidth`, `dashed`, `dashPattern`, `rounded`,
`opacity`, `fontColor`, `fontSize`, `bold`, `italic`, `align` and `verticalAlign`.

- Boxes are dashed unless `dashed false`.
- Any other key is a warning and is left out, since a decoration draws none.
- A `fontStyle` with bold or italic in it warns, since a decoration writes those as `bold true` and
  `italic true`.
- A `fontStyle`'s bold and italic are read as those keys, and its other bits stay `fontStyle`.
- The printer keeps a look on the decoration's line while that line stays within 100 columns, and
  writes a longer one a key to a line.
- A decoration with no look of its own stays one line.

### The look of every note

The look of every note at once comes from the theme: its `style note` rule. The document's
`style note` block styles the elements of kinds the document builds on note
(`kind remark = note { }`), not these notes, and warns when there are none.

### A look written as a string

`style "…"` on a decoration is an error:

| Written                                                                     | The error                         |
| --------------------------------------------------------------------------- | --------------------------------- |
| `text "Title" style "fontSize=18;fontStyle=1"`                              | shows `{ fontSize 18 bold true }` |
| A string and a block                                                        | says to delete the string         |
| A string with none of the keys a decoration draws (`style "shape=hexagon"`) | says to delete it                 |

The block the error shows holds only the keys a decoration draws, so a `shape=…` in the string
does not carry over.

## On the canvas

A decoration is selected by a click, as an element is, and Delete removes its line. A box is
selected by a click inside it on nothing smaller.

| Gesture                                                                            | What it does                                                                                     |
| ---------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------ |
| Dragging a note, text or legend, or a box placed `at X, Y`                         | Pins it where it is dropped: its anchor becomes `at X, Y`, its top-left corner in whole numbers  |
| Dropping a note, text or legend on an element                                      | Attaches it there instead: its anchor becomes the side of the element that the pointer is toward |
| Dragging a corner of a selected note, text or legend, or of a box placed `at X, Y` | Writes its `size W, H` in whole numbers after its anchor                                         |
| Double-clicking a corner                                                           | Takes the size out again, except a box's                                                         |

- A decoration dragged to another place keeps its size and look.
- A note pinned at a point is no longer attached: it has no dashed line, and removing the element
  leaves it.
- For a drop on a port, the side is the edge the port is on, and for a row of a table its left or
  right.
- On an element with others drawn inside, only a drop on its border attaches. ⌘ (Ctrl on Linux and
  Windows) held at the drop always pins.
- A box `around` elements goes with them and is not dragged, and neither is an arrow.
- Dragging a corner keeps the anchor, except that one placed `at X, Y` gets its new top-left
  corner.
- Removing an element removes the decorations attached to it or framing it, and the arrows that
  end at it or at one of them.

## Legend

A legend is a key to the view, made from what the view draws, so it never goes stale. It has no
text of its own: under the heading "Legend" it lists rows, each with a sample drawn as the view
draws it.

```
view containers of shop {
  include **
  legend key below db { fontSize 12 }
}
```

A sample is in the view's theme and with the document's style rules, but without a C4 type line,
which the label beside it says.

### What it lists

| A row for                                                                 | Its label                                                                                                         |
| ------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------- |
| Each element kind the view draws as a box                                 | Its library label (`User task`), or C4's type for a built-in C4 kind (`Software System`), or its name (`Process`) |
| Each tag a style rule gives a look of its own                             | The kind it is on, and the tag: `Software System (external)`                                                      |
| Each line kind                                                            | `Inherits`, `Aggregates`                                                                                          |
| Each line tag with a look                                                 | `Relationship (async)`                                                                                            |
| A plain line, when the view draws one and lists a line kind or a line tag | `Relationship`, beside them                                                                                       |

- An element drawn as the boundary round its children is not a box.
- An element with a tag that has a look is listed there and not under its plain kind.
- A tag no rule draws differently is not listed.
- Within each of these groups, the rows come in the order the view's elements and lines are
  written.
- In a view of a scenario it lists the participants' kinds. The messages are not listed yet.

### Instances

A `c4:instance` is listed as what it is an instance of: `Container`, or `Container (hot)` when it
or that element has a tag with a look.

Its own kind's style rules, or a kind declared on it, can give an instance a look or shape of its
own. Then it has a row of its own:

| The instance                                 | Its label                                                                       |
| -------------------------------------------- | ------------------------------------------------------------------------------- |
| Has no tag with a look                       | `Container instance`, or `Container replica` for a `kind replica = c4:instance` |
| Has such a tag                               | `Container instance (hot)`                                                      |
| Is an instance of an element with such a tag | `Container (hot) instance`                                                      |
| Both                                         | `Container (hot) instance (hot)`                                                |

### Its look, place and name

Its look takes `fill` (the theme's background unless it says), `stroke`, `strokeWidth`, `dashed`,
`dashPattern`, `rounded` and `opacity` for its frame, and `fontColor`, `fontSize` and `italic` for
its text.

- Any other key is a warning, and a `fontStyle` is read for its italic only.
- Its rows grow with `fontSize`. A `size` smaller than its rows does not cut them: they run past
  the frame.
- A legend placed by an element has no dashed line to it, and goes with the element when that is
  removed, as a note does.
- A name that is also an element's id warns, and shows `legend below <element>`.

A word that starts an anchor (`below`, `above`, `left`, `right`, `at`), a size (`size`) or a look
string (`style "…"`) is never a legend's name. So `legend left` is an anchor that lacks its `of`
and element.
