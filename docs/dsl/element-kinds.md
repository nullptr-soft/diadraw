# Element kinds

The kind says what an element is. Style blocks and themes select by it, and the BPMN export reads
it:

```
model {
  ann = person "Ann"
  shop = system "Shop" {
    web = container "Web app"
    orders = database "Orders"
    jobs = queue "Jobs"
  }
  ann -> shop.web "orders"
}
```

Element kinds are open identifiers. Any kind that is not built in or declared is accepted with a
warning.

- Libraries add more: see [Kinds of the built-in libraries](built-in-library-kinds.md).
- A document declares its own: see [your own kinds](your-own-kinds.md).

## The built-in kinds

Twelve kinds are built in, the words no library owns. The
[notation check](../guide/notation-check.md) counts `person`, `system`, `container` and
`component` as C4's. Each draws a shape of its own, which a style block's `shape` overrides:

| Kind                               | Shape      |
| ---------------------------------- | ---------- |
| `person`                           | `person`   |
| `system`, `container`, `component` | `rounded`  |
| `database`                         | `cylinder` |
| `queue`                            | `queue`    |
| `process`                          | `rounded`  |
| `decision`                         | `rhombus`  |
| `start`, `end`                     | `stadium`  |
| `group`                            | `rect`     |
| `port`                             | `port`     |

`person`, `decision`, `start` and `end` can't contain other elements, nor can a kind built on one
of them, unless its library says it can. A port, of any kind, never can
([what can contain other elements](what-can-contain-other-elements.md)).

## A kind's name is not an id

No element, line or scenario may be named after a kind, at any level of nesting. A kind here is
any of these:

| Named after                                                        | For example                               |
| ------------------------------------------------------------------ | ----------------------------------------- |
| A built-in kind                                                    | `queue`, `decision`, …                    |
| The word for every relationship, or the built-in relationship kind | `relationship`, `async`                   |
| The word that starts a tag in a selector                           | `tag`                                     |
| A kind the file declares                                           | `phase`, after `kind phase = process { }` |
| A kind an element or a line is written with                        | `widget`, after `a = widget "A"`          |
| The alias of a library the file uses                               | `uml`                                     |

Each clash is an error at the name, and so is a line named after an element. Then a word in a
selector means one thing. The importers give such an element another id (`queue1`).

## A note is not a kind

A note is no element's kind. It explains one picture, so it is the view's:
`note "…" right of a` (see [decorations](decorations-and-connectors.md)). `x = note` is an error
that shows that line.

A remark that is part of the model is a kind drawn as a note:

- A library's: `uml:comment` or `bpmn:annotation`.
- One of your own, built on the base `note`: `kind remark = note { }`.

A theme's `style note` colours the view's notes and the elements of kinds declared on note.

## A shape, or another case, as a kind

| Written                                | The warning                              |
| -------------------------------------- | ---------------------------------------- |
| A shape as a kind: `a = cylinder "DB"` | Names the kind that draws it, `database` |
| A kind in another case: `Person`       | Names the kind it misspells              |

## A shape that contradicts its kind

For kinds whose outline is their meaning, a `shape` that gives them another such kind's outline is
a warning: `style check { shape person }` for `check = decision "In stock?"`. The families are:

| Family            | Shapes                         |
| ----------------- | ------------------------------ |
| The person        | `person`, `actor`              |
| The decision      | `rhombus`                      |
| The start and end | `stadium`, `circle`, `ellipse` |

Within a family any shape is fine: a `start` with `shape circle`.

A built-in library's kind draws its own look, so its outline is a family of its own unless it is
one of these. `style paid { shape person }` for a `uml:state` is a warning too. A library read
from disk is not checked yet.

Any other kind takes any shape.

## How a person is drawn

A `person` is drawn as a stick figure with its label underneath in the theme's `labelText` colour,
since the label sits on the canvas. A style's `fontColor` overrides that colour, and a draw.io
import's own `style` keeps draw.io's black.

Its fill colours the head. The theme's `style person { fontColor }` colours the label only when a
`shape` draws the person as a filled box.
