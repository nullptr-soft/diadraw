# The other layouts

Besides [the layered engine](layered.md), a view can ask for a tree, a grid, a radial or force
layout, a sequence diagram, or fixed places.

## The frame they share

`tree`, `grid`, `radial` and `force` are in [placement.cpp](../layout/src/placement.cpp). Each
engine there is one function: given sizes and lines, it returns a corner for each box of **one
level**. The class `Frame` does the rest. It lays out containers from the inside out, lifts a line
that goes deeper to the box of this level that holds its end, sizes each container around its
contents, and routes the lines. That keeps an engine to little more than its own idea.

## Grid

The simplest. _n_ boxes go into lines of ⌈√n⌉, in the order of the document: rows when the direction
is down or up, columns when it is sideways. A column is as wide as its widest box and a row as tall
as its tallest.

## Tree

1. Choose the tree. Boxes nothing points at are roots, and a breadth-first walk gives each box one
   parent. In a ring, the first box not yet reached becomes a root. Lines that are not part of the
   tree are routed at the end.
2. From the leaves up, work out how wide a band each subtree needs: the larger of its own box and
   its children side by side.
3. From the top down, centre each parent over its children.

Tree lines look like an organisation chart: down from the parent to a shared bus, along it, and down
to the child.

## Radial

A tree bent into circles. The box with the most lines goes in the middle, its neighbours on the
first ring, theirs on the second. Each subtree gets a wedge of the circle as large as its share of
the leaves. A ring is as large as it must be for its boxes not to touch. Parts of the graph that are
not connected stand side by side.

Sines and cosines may differ in the last digit from one computer to another, so coordinates are
rounded to hundredths.

## Force

For graphs with no direction. The method of **Fruchterman and Reingold** treats the diagram as a
physical thing: boxes push each other away, lines pull like springs, and everything is let go.

- Boxes push with a force that falls with the distance between their outlines, not their centres, so
  large boxes keep further apart.
- A line pulls with the square of its length, divided by the length that would suit its two boxes
  and its label.
- A weak pull to the middle keeps separate parts from drifting away.
- A _temperature_ limits how far a box may move in one round. It falls evenly to zero over 300
  rounds, so the picture settles instead of shaking.

The start is the grid with a small fixed offset for each box. Without the offset, a perfectly
symmetric start would have nothing to make it move. Boxes that still overlap are pushed apart, along
whichever direction is shorter, at most 200 times.

Each round looks at every pair of boxes. That is fine for the size of diagram a person reads.

## Sequence

A sequence diagram is a table more than a graph: participants are columns, steps are rows
([sequence.cpp](../layout/src/sequence.cpp)).

1. **Columns.** Participants stand in the order the steps first name them. An `order` hint pulls one
   forward.
2. **Widths.** Each message needs room for its text between its two lifelines, so columns are moved
   apart until every label fits.
3. **Rows.** Walk down the steps with one number, `y`, that only grows. A message takes a row, a
   note as much as its text needs, and a frame (`alt`, `loop`) opens, holds its steps and closes.
4. **Bars.** An activation runs from the step that starts it to the one that ends it. One inside
   another is drawn a little to the side.

## Fixed

Every box is at the point its `pin … at` gives, measured from its container's corner
([fixed.cpp](../layout/src/fixed.cpp)). This is what an imported draw.io page uses. Lines follow
their `route` hint, or bend at right angles the way draw.io draws them. Boxes with no pin are still
drawn, in a row under everything else, so that nothing disappears.
