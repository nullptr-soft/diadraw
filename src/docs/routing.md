# Routing lines

The layered engine draws most of its own lines, in the channels between rows. Every other line is
routed afterwards: lines that cross a container's border, lines to ports on an awkward side, lines a
hint has disturbed, and the lines of the other layouts. This page is about those, and about what
happens to all lines at the end.

## Finding a way round the boxes

[route.cpp](../layout/src/route.cpp) finds a route made of level and upright pieces. A good route is
short, has few bends and keeps 16 pixels away from boxes.

**The grid.** The best route between boxes can always be slid until each piece touches the margin of
a box or lines up with an end. So only a few coordinates matter: the edges of each box, moved out by
the margin, and the two ends. Those make a sparse grid whose size depends on the number of boxes,
not on pixels.

**The search.** A* explores the grid from one end. A state is a crossing of the grid _and_ the
direction the route arrived in, because the direction decides whether the next step is a bend. The
cost of a route is its length plus 40 for each bend. The estimate of what is left is the distance to
the goal without bends or boxes, which is never too high, so the first route to arrive is the best
one.

**Which steps are blocked** is worked out for a whole grid line the first time the search asks about
it (`BlockedSteps`), and then answered from a bit. Most searches look at a small part of the grid,
so most of it is never worked out.

**Ties** are common, as many routes have the same cost. The heap breaks them the same way every
time, so the same diagram always gets the same route.

dd::route_edge puts this together for two boxes: it tries the sides that face each other, routes
from a short stub outside each, and takes the cheapest. When a line is held to a port that has
another box right next to it, narrower margins (8, then 4) are tried as well, each at the price of a
bend.

## Where the label goes

A label sits on the longest straight piece of the line that has room for it and does not cover a box
(dd::label_on_route). `labelAt start`, `middle` or `end` on a line overrules that, as the very last
step.

## Lines on top of each other

Lines are routed one at a time, so two of them can choose the same track. The reader then cannot
tell which goes where. dd::separate_parallel_lines finds such places and draws the lines side by
side, 4 pixels apart. It is the "nudging" step from the work of Wybrow, Marriott and Stuckey,
without their constraint solver:

1. **Collect runs.** Every straight piece of every line, level ones and upright ones separately.
2. **Bundle.** Runs on the same track that overlap belong together.
3. **Order.** For two runs in a bundle, look at where each line goes at both ends. If one turns left
   and the other goes on, there is an order in which they need not cross. Collect these as "this one
   is left of that one".
4. **Give out slots.** Take the runs in an order that respects step 3, and give each the first slot
   that is free of the runs it overlaps.
5. **Fit.** The bundle is centred on the old track. If it is too wide for the space between boxes,
   the gap shrinks in 4 steps from 4 pixels to 2. If it still does not fit in this order, the runs
   take whatever slot is free, which needs the least width.

Only the bends at the two ends of a run move, so lines stay straight. The decision to do this, with
pictures, is [here](../../docs/decisions/lines-on-one-track-are-drawn-side-by-side.md). Tree layouts
are left out because their shared stems are intended, and sequence diagrams have no such lines.

## Reaching the real outline

Engines treat every node as a rectangle. A line to a circle or a diamond would end in the air beside
it, so dd::clip_to_outlines extends the last piece of the line to where it meets the drawn shape.

## Lines that end on lines

A line may end on another line: an association class in UML, or a note on a flow. The other line
must exist first, so these are routed after all others, in order of what depends on what
(`line_routes.cpp`).
