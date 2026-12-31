# Freeform diagrams

Diagrams drawn by hand (or imported from draw.io) keep their geometry in the text, and each
item's look is a `style` block that names it:

```
style a { fill "#dae8fc" stroke "#6c8ebf" rounded true }
style b { shape rhombus }
style check { endArrow open dashed true edgeStyle orthogonalEdgeStyle }

model {
  a = process "Billing" prop "owner" "Ann"
  b = decision "Paid?"
  check = a -> b "check"
}

view page1 {
  include *
  layout fixed
  pin a at 40, 40 size 120, 60
  pin b at 240, 30 size 100, 80
  route check via 200, 70 200, 70 from 1, 0.5 to 0, 0.5
}
```

| For                                                   | See                                                  |
| ----------------------------------------------------- | ---------------------------------------------------- |
| The keys of an element's look                         | [Style keys for elements](element-style-keys.md)     |
| The keys of a line's look, its ends and its label     | [Style keys for lines](line-style-keys.md)           |
| What `shape` takes                                    | [Base shapes](base-shapes.md)                        |
| A line's bend points and ends, and lines on one track | [Routes](routes.md)                                  |
| The `drawio` theme, and what an import writes         | [Diagrams imported from draw.io](drawio-diagrams.md) |

## A look goes in a style block

A look goes in a style block, never on the declaration:

| On a declaration                    | What it gets                                                                                |
| ----------------------------------- | ------------------------------------------------------------------------------------------- |
| `shape …` on an element             | An error that shows the block to write                                                      |
| `style "…"` on an element or a line | An error that shows the block to write, from the string's `key=value` or `key: value` parts |
| `shape …` on a line                 | A warning, and it is ignored                                                                |

The block has draw.io's `fillColor` as `fill`, and leaves out the keys DiaDraw does not draw.

- A block names an element by its id: `style shop.db { shape cylinder }`.
- A block names a line by its name, so a line needs one (`check = a -> b`) before it can have a
  look of its own.
- The canvas and the Properties panel write these blocks.
- Renaming or deleting the item takes its block along.

## Properties

`prop "key" "value"` stores any property, and can be repeated. Compartment lines and a line's ends
are clauses of their own (see [Compartments](compartments-and-ends.md) and
[A relationship's ends](relationship-ends.md)).

## A fixed view

`layout fixed` keeps every `pin … at X, Y size W, H` exactly.

- In a container the point counts from its corner (see
  [Pins inside a container](pins-inside-a-container.md)).
- Unpinned elements line up below, each in its own container.
- A container's name moves off a child pinned over it, along its header or below its children.

A `route` sets a line's bend points and where it leaves and enters its boxes: see
[Routes](routes.md).

On the canvas of a fixed view, moving or resizing a box rewrites its `pin … at … size`. Dragging a
line's bend points, or its ends along the borders of their boxes, rewrites its `route` (see
[Drawing by hand in fixed views](../guide/fixed-views.md)).
