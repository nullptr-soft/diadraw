# M4 · Layout

- **Constraint pass after the engine** (`packages/layout/src/constraints.ts`). Hints the engine
  missed are applied directly, in source order (a later hint wins):
  - `pin x at X, Y` moves x there.
  - `pin x below y` (and the other placements) puts x next to y, 40 px away, centred on it.
  - `align` lines nodes up on the first node's centre line.
  - `order` reassigns the nodes' own slots across the flow in the listed order.

  Then nodes the moves landed on are pushed aside across the flow, containers refit around their
  children, and the edges touching moved nodes are rerouted. ELK's own layout is untouched
  everywhere else.

- **Orthogonal router** (`route.ts`): A* over the grid of lines through obstacle edges (inflated
  by a 12 px margin) and the end points, costing length plus 40 px per bend. It tries the two
  most facing sides of each end and keeps the cheapest route. Labels go on the longest segment
  that keeps them clear of nodes. It is used for rerouted edges only; ELK still routes the rest.
- **Stability: three candidates, keep the stillest that is no worse.** With a previous layout the
  engine lays out fresh, "hybrid" (ELK's interactive layering and placement plus its normal
  crossing minimisation, fed in the previous order) and "interactive" (all of ELK's phases
  interactive). It keeps the candidate with the lowest drift among those with no more
  crossings and no more unmet hints than the fresh one. Interactive phases need the same options
  on every compound node when hierarchy handling is on. (Superseded in part for edited views: see
  [Laying a view out again keeps its layers](laying-a-view-out-again-keeps-its-layers.md).)
- **Drift is measured after removing the overall shift** (median dx, dy), so a diagram that only
  moved as a whole counts as stable.
- **The M1 baseline was re-run** with the two new columns (drift, order flips). Every original
  number matched exactly; times differ by run.
- **The renderer frames everything drawn**, so `pin … at` with negative coordinates stays
  visible.
- **The web app keeps the last layout per view** and passes it to the next layout, so edits on
  either pane keep the diagram steady.
