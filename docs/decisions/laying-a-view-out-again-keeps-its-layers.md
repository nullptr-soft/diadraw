# Laying a view out again keeps its layers

- **Each node keeps its layer.** The layered engine records every node's layer, within its
  container, in `Geometry::layers`, and the next layout of the view (the editor passes the last
  one as `previous`) holds the nodes there: a soft hold in network simplex, `|layer − previous|`
  per node at the cost of one edge made one layer longer, measured from one anchor per connected
  part of the level. A node leaves its layer only when the edges force it out or when that
  shortens its edges by more than the hold costs. The ends of a new line, or of one that gained
  or lost its label, are not held: the edit is about them, and a layer a label no longer needs
  does not stay behind. A part an edit cuts off, or a node left without
  lines, starts at the top again, and a layer the edit leaves empty closes up, as in a fresh
  layout. Before, the previous layout only seeded the order within layers, and on a 200-node flow
  an edit moved about one node in nine to another layer.
- **The previous order wins unless it crosses clearly more.** The order within each layer starts
  from the previous one (a new node between its neighbours, a long edge's dummies on the straight
  line between its ends), with neighbours swapped only where that removes crossings. It is kept
  when it crosses at most 10% (and 2) more than the best of the fresh starts; otherwise the sweeps
  from it are tried with the same bound, and only then the best fresh order. This replaces "no
  more crossings than the fresh layout" from [M4](m4-layout.md) for edited views: with that rule,
  any edit that let a reshuffle remove one crossing reshuffled the whole diagram. In
  `diadraw-bench`, the 200-node synthetic flow drifts about a quarter as far after the seeded
  edit (2042 → 497 px, order flips 11.6% → 2.6%), and over all 394 cases drift falls by 36% and
  order flips by 41%. The price is crossings: on the 200-node flows of
  `tests/stability_test.cpp` the edited layout crosses about 13% more than a fresh layout of the
  edited flow. Revisit the bound (`kStillCrossings`, `kStillSlack` in `layered.cpp`) if crossings
  matter more than stillness.
- **Nodes that change places in the text do so in their layer.** `Geometry::layers` also has each
  node's place among those of its level in the text. In the next layout, the fewest nodes whose move
  explains the new order go in front of those they now precede, or after those they now follow, in
  the order that the sweeps start from. The others keep the order they had, whatever theirs is in
  the text. Before, a declaration moved in the text left the picture as it was until the document
  was opened again.
- **A level the edit did not change keeps its layers outright.** When the view has the same lines
  as the previous layout and a container's level has the same nodes, its nodes keep their
  previous layers as they are, provided every line still fits them (a line given other ends, or
  a label that needs another layer, may not; then the hold decides). The previous order is the
  first start and is kept unless another removes crossings, as M4 did. So a layout the hold made
  keeps its layers on the next keystroke that changes no structure, an unchanged view comes out as
  it was as often as on `main` (363 of the benchmark's 394 views), and that commonest relayout
  costs nothing to rank.
- **The hold costs time on large edited graphs.** Each held node adds a helper node and two
  edges to network simplex. The ranking starts from the previous layers (where several layerings
  are as good, the solver then tends to keep the previous one), but the solver still needs many
  degenerate pivots to confirm the optimum the previous layering already is. Laying an edited
  flow out again takes about as long as on `main` at 50 to 200 nodes (the pivots themselves got
  cheaper), less from 400 nodes up, and 1.1–2× as long as without the hold; some edited
  mid-size real views take up to about a quarter longer than on `main`. A starting tree built
  from the previous layering, so that an optimal one needs no pivots, is the next thing to try.
