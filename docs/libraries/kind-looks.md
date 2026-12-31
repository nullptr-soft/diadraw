# How a kind is drawn

A kind's keys give its elements their look. Each section says what a document can put over it.

| Keys                          | What they give                                   |
| ----------------------------- | ------------------------------------------------ |
| `shape`, `base`               | A drawing of the library, or a base shape        |
| `fill`, `stroke`, `fontColor` | The kind's colours                               |
| `style`                       | Element style keys the kind draws with           |
| `width`, `height`             | The size of its elements                         |
| `factStyles`                  | Style keys that a fact adds                      |
| `drawing`                     | A notation put together from the library's parts |

## Shape and outline

| Key     | Draws the kind's elements with                                        |
| ------- | --------------------------------------------------------------------- |
| `shape` | A drawing of the library, sized and labelled like a `shape` reference |
| `base`  | A base shape of the renderer, such as `hexagon` or `cylinder`         |

With both, `base` is the outline: layout clips lines to it, and the exporters draw it.

A style block's `shape` wins. A base shape there replaces the drawing and the outline.

A drawing of a library replaces the drawing only: the outline stays the kind's. A
[shape that is a kind](kinds.md#shapes-that-are-kinds-and-renamed-kinds) brings that kind's
outline.

A kind with neither draws like the kind it is built on: see
[A kind built on another](kinds.md#a-kind-built-on-another).

## Colours

`fill`, `stroke` and `fontColor` are the kind's own colours, as a declared kind's are. Three
things colour an element, and each draws over the one before:

1. The theme's rules: its rule for the kind, and its rule for `tag "external"` too.
2. The kind's colours.
3. The document's style blocks.

## Style keys

`style` holds element style keys the kind draws with, under the document's style blocks.

| The kind               | Its `style`     | What it gives          |
| ---------------------- | --------------- | ---------------------- |
| `uml`'s interface      | `fontStyle 0`   | A plain name           |
| `uml`'s final node     | `strokeWidth 4` | Its ring               |
| `bpmn`'s pool and lane | `horizontal 0`  | The name down the side |

The renderer and the exporters draw the rest of UML's and BPMN's notation by the kind's name in
its library: solid activity nodes, the BPMN types. They draw the flowchart link's zig-zag the same
way. So it does not matter which alias a document gives the library.

## Size

`width` and `height`, given together, are the size its elements are drawn at when a view sets
none: `size a 40, 40` wins. The `uml` library's lollipop is 24 × 24.

The size also says how a kind built on `port` (`"kind": "port"`) is drawn:

| The kind of port                           | Its elements                                          |
| ------------------------------------------ | ----------------------------------------------------- |
| Has a size                                 | A symbol on the owner's edge, with the name beside it |
| Has no size, and a shape other than `port` | The shape holds the name                              |

The `uml` library's pins are drawn the first way.

## Looks that a fact adds

`factStyles` gives the element style keys that a fact adds to the kind's look. They apply when an
element states the fact and it is not `false`, under the style blocks.
`"factStyles": { "key": { "fontStyle": "4" } }` underlines a key attribute's name.

## A drawing from parts

`drawing` puts the kind's notation together from the library's `parts`, by the facts its
elements state.

| Key of `drawing`  | What it says                                                                    |
| ----------------- | ------------------------------------------------------------------------------- |
| `width`, `height` | The box the parts are drawn in                                                  |
| `labelPosition`   | `inside` puts the name inside. Without it, the name goes underneath             |
| `row`             | `x`, `y` and `step`: where markers along an edge are centred, and how far apart |
| `layers`          | The parts to draw, in order                                                     |

### A layer

| Key of a layer | What it says                                                                          |
| -------------- | ------------------------------------------------------------------------------------- |
| `part`         | The part to draw. With `{fact}` in it, the part for the fact's value                  |
| `if`           | Draws the layer only for those values: `{"interrupting": "false"}`, a value or a list |
| `unlessStyle`  | Does not draw it when the element's style has that value: `{"gatewayMarker": "0"}`    |
| `row: true`    | Puts the layer in the row                                                             |

With `trigger timer`, `marker_{trigger}` is the part `marker_timer`. A value with no part of its
own draws nothing. A part's name says its value up to the next `_`, so `marker_timer_filled` is no
`marker_{trigger}`.

In `unlessStyle`, an on/off key takes `"1"` or `"0"`, as in a kind's `style`.

`lib build` checks that the facts a layer names are the kind's own, or those of a kind it is built
on.

### An element with children

An element of the kind that has children is drawn as a boundary around them. The drawing goes in
the boundary's top left corner, 24 × 24, with the name after it: an `aws:region`'s flag, a
`gcp:gke`'s icon. Such a frame has square corners unless its style says `rounded`.

The element is not drawn that way when one of these holds:

- The drawing's `labelPosition` is `inside`.
- A style block gives the element a `shape`.
- The element has compartment lines.
