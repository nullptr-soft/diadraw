# The layered engine

Most diagrams have a direction: a request goes from a browser to a server to a database. The layered
engine draws them that way. It puts nodes in rows (**layers**), points the lines along the flow, and
keeps crossings and bends few. It is the default layout, and it is all in
[layered.cpp](../layout/src/layered.cpp).

The frame is Sugiyama's, from 1981: split one hard problem into steps, each of which has a good
known answer. This page walks through the steps on one small example.

```
a -> b
a -> c
b -> d
c -> d
d -> a "retry"
```

![The example, laid out by the engine](layered.svg)

## Before the steps: containers and direction

**One level at a time.** A diagram with containers is laid out from the inside out. The contents of
the innermost container are laid out first; that container is then one box of a known size in the
level around it, and so on up to the whole view. A line between two boxes of one level is that
level's to draw. A line that crosses a container's border is left for the router, once all levels
are placed (see [Routing](routing.md)).

**One direction.** The code always lays out as if the flow went down. _Along_ means down the flow
and _across_ means sideways. At the end the result is turned or mirrored to the direction asked for.
When you read the code, think of `layer` as a row and `x` as the position within the row.

## Step 1: break cycles

Rows need lines that all point one way, and our example has a loop: `d -> a`. A depth-first search
starts from the nodes nothing points at, in the order the document names them, and then takes any
left over. Nodes get positions in reverse postorder. A line whose source comes after its target
points backwards, and is treated as reversed until it is drawn.

Why this and not a method that reverses the fewest lines? Because the reader wrote the flow in an
order, and the line that closes the loop is the one they think of as "going back". In the example
that is `d -> a`, not `a -> b`.

Nodes that must share a row, because of an `align` hint across the flow, are searched as if they
were one node.

## Step 2: choose the rows

Each node gets a row number such that every line goes down by at least one row, and lines are as
short as possible in total. A line with a label must go down by at least two, so that the label has
a row of its own to sit in.

This is a linear programming problem, and the **network simplex** method of Gansner and others
solves it exactly:

1. Start with any valid rows: each node as high as the lines into it allow.
2. Build a _tight tree_: a spanning tree of lines that are as short as they may be.
3. Each line of the tree has a _cut value_. Removing the line splits the nodes in two, and the cut
   value says how the total length changes if one part moves away from the other.
4. If some cut value is negative, the total can shrink. Take that line out of the tree, put in the
   shortest other line that joins the two parts, and repeat.
5. When no cut value is negative, the rows are the best there are.

Each part of the graph that is not connected to the rest is solved on its own. A limit of 20n + 100
exchanges, for _n_ nodes, guards against a run that never ends.

Hints along the flow are simply more lines to respect: `pin c below b` adds a line from `b` to `c`
that is never drawn. If a hint contradicts the rows already implied, it is left for the constraint
pass.

## Step 3: fill in long lines

In a proper layered graph every line joins two rows next to each other. A line that jumps over rows
gets a **dummy node** in each row it passes, small and invisible. From here on, "avoid running a
line through a box" is the same problem as "keep two nodes of a row apart". Labels become nodes too,
as large as their text.

Some lines of the level cannot run through the rows, such as one that must leave by a port on the
side of its box. The router draws those later. Until then they are kept as **ghosts**: dummies that
take part in choosing the order, so that their ends still come close to each other, and are dropped
after it.

## Step 4: order each row

Now choose who stands left of whom, so that few lines cross. Finding the best order is NP-hard even
for two rows, so this step searches:

- **Sweep.** Go down the rows. Sort each row by the _barycentre_ of its nodes: the average position
  of their neighbours in the row above. Then go up and do the same with the row below. Repeat.
- **Transpose.** After sorting, swap two neighbours wherever that removes crossings.
- **Start again.** Sweeping finds a good order near where it starts, so it starts from several: the
  document's order, a depth-first order, and six shuffles made with a fixed seed. The best result
  wins, and a tie goes to the earlier start.

A sweep stops after 32 rounds, after 6 rounds without progress, or as soon as nothing crosses.

**Counting crossings** is the inner loop, so it must be fast. Sort the lines between two rows by
their upper end; two lines cross exactly when their lower ends are in the opposite order. Counting
such pairs is counting _inversions_, which a merge sort does in O(m log m) instead of comparing
every pair.

`order` hints, and pins across the flow, are rules the order must keep: after each sort the row is
put back into an order that obeys them. Where a node's side has several ports, the order of the
ports counts as well, so that lines arrive in the order the ports are declared.

## Step 5: coordinates within a row

The order is fixed; now choose the actual positions. **Brandes and Köpf's** method wants long lines
to be straight and nodes to be centred over their neighbours:

1. Line up each node with the middle one of its neighbours in the row above, making vertical
   _blocks_. Where a long line's inner part crosses another line, the long line wins, because a
   straight long line is worth more than a short one.
2. Push the blocks together as far as the gaps allow.
3. Do this four times: aligned up or down, packed from the left or from the right.
4. Shift the four results to agree with the narrowest, and give each node the average of the two
   middle values.

Two clean-ups follow. `straighten_chains` puts the dummies of one line in a single column where
there is room. `band_lanes` gives each lane, when the view has swimlanes, a band of its own.

## Step 6: positions along the flow

First each line gets its **attach points**: where on the box it leaves and arrives. They are spread
over the side in the order of the boxes at the other end, so lines do not cross right at the border.

Then `straighten_segments` looks for bends that can go. It tries small moves of dummies and boxes,
never changing the order in a row, and keeps a move only when it removes bends without adding
crossings or longer sideways runs.

What is still bent needs room between the rows, the **channel**. Every bent line has one sideways
run there, on a _track_. For two runs that overlap, the code asks which of them should be above so
that the lines cross less, and then sorts the runs topologically by the answers. Runs that do not
overlap share a track. A channel with _k_ tracks is `2 × 20 + (k − 1) × 10` pixels high, or more if
the view asks for more spacing.

## Step 7: draw the lines

With tracks known, a route is a list of points: down from the box, sideways on its track, down
again, row by row through its dummies. Lines reversed in step 1 are turned back. A line from a node
to itself gets a small loop at its side.

## Staying calm while someone edits

If one new line could reshuffle the whole diagram, the reader would be lost. When the engine is
given the previous layout, it holds on to it in three places:

- **Rows** (`anchor_previous_layers`). Each node is tied to its old row by a weak extra cost inside
  the network simplex, so nodes move only if that makes the lines shorter by more. If the lines did
  not change at all, the old rows are taken as they are.
- **Order** (`still_order`). The old order is kept if it crosses at most 10% more than the best one
  found, plus two crossings.
- **Ties.** Equal choices go to the old position.

The reasons and measurements are in
[the decision record](../../docs/decisions/laying-a-view-out-again-keeps-its-layers.md).

## Reading the code

The names of the functions follow the steps. `Engine` in `layered.cpp` handles containers, lanes,
ports and hints, and calls `Level` for one level at a time; `Level::run` is the list of steps above.

| Step            | Function                                                            |
| --------------- | ------------------------------------------------------------------- |
| 1               | `break_cycles`, `order_rows`                                        |
| 2               | `rank_nodes`, `network_simplex`, `close_empty_layers`               |
| 3               | `build_proper_graph`                                                |
| 4               | `order_layers`, `sweep`, `transpose`, `crossings_between`           |
| 5               | `place_across`, `bk_pass`, `straighten_chains`, `band_lanes`        |
| 6               | `attach_points`, `straighten_segments`, `place_along_and_route`     |
| 7               | `place_along_and_route`                                             |
| Previous layout | `anchor_previous_layers`, `try_keep_previous_layers`, `still_order` |
