# Boundaries

An element with children draws as a boundary around them, whatever its shape:

```
model {
  shop = system "Shop" {
    web = container "Web app"
    orders = database "Orders"
  }
}
```

`shop` is a dashed box round `web` and `orders`, with its name at the top.
[Containers and nesting](containers.md) says what can hold other elements.

## What is drawn another way

These are not drawn as a boundary:

| An element with children that                                                          | Is drawn as                                                                     |
| -------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------- |
| Has a look of its own under the `drawio` theme                                         | That look                                                                       |
| Has the shape `frame`, `lifeline` or `swimlane`                                        | That shape                                                                      |
| Has the shape `looplimit`                                                              | A loop, with its limits above and below the children                            |
| Is of a UML kind that holds others in a drawing of its own: a package, a node, a state | [Its kind's drawing](library-drawings.md#uml-kinds-that-hold-others)            |
| Has compartment lines                                                                  | A frame with them under its name (see [Compartments](compartments-and-ends.md)) |
| Has the shape `octagon` or `folder`, and one of its kinds gives it                     | That shape, which it keeps round the children                                   |
| Is a `table` whose children are all `row`s, or ports                                   | A table, with the children as rows under its name                               |

The kind that gives an `octagon` or a `folder` is a library's, such as `cmmn:stage` and
`cmmn:caseplan`, or the document's. A folder with a square tab writes its name in the tab.

An `octagon` or a `folder` that only a style block gives draws the boundary, as a `hexagon` or a
`cylinder` from a style block does.

## A table and its rows

A `table` whose children are all rows is an `er:entity` and its `er:attribute`s, say. Its table
places and sizes a row:

- A `pin`, `size` or `rotate` on a row, and a `route` for a line to one, is reported as ignored.
- Dragging a row on the canvas does nothing.

A port on a row makes the table an ordinary container, as a row has no edge of its own for it.

## A container's size

A view's `size` on an element with children is the least its box takes.

- It is never smaller than its children and their padding, or than
  [its title](#how-wide-a-boundary-is).
- The room it adds is on the right and at the bottom, so the children keep their place under its
  name.
- A `size` no larger than that both ways does nothing, and is reported as ignored.

A container pinned in a fixed view takes the size it is given exactly: the pin's, or else its
`size`, even one smaller than its children. Without either it is as large as its children ask
for.

## What is in the corner

| The boundary of                          | Shows                                                                        | Where                   |
| ---------------------------------------- | ---------------------------------------------------------------------------- | ----------------------- |
| A library kind with a drawing of its own | That drawing, with the name after it: an `aws:region`'s flag                 | In its top left corner  |
| An element without such a drawing        | The shape the element would have on its own in miniature, in its own colours | In its top right corner |

A library kind's drawing is left out when the element has compartment lines (see
[How a kind is drawn](../libraries/kind-looks.md#an-element-with-children)).

The miniature is a `database`'s cylinder, a `queue`'s cylinder on its side, a style block's
`hexagon` or `cloud`, or a UML class's box with its name compartment.

A plain box (a `system`, a `container`) shows none, as the boundary is one already. Nor does a
shape that frames, annotates or stands in for others: text, an image, a person, a table that holds
more than rows.

The miniature is left out where it does not fit: in a box too narrow or too short for it beside
the title, or when a child reaches into the header row.

## How wide a boundary is

A boundary without a library kind's drawing, and a UML kind's own drawing, is at least as wide as
its title, with its miniature or its corner icon (a `uml:component`'s) beside it when it has one.

The title is its name and keyword line, without the kind's text under `kindText false`.
