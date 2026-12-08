# More layout algorithms

- **Unknown names warn, then run layered.** `layout <name>` keeps any name (a later version may
  know it), but the DSL reports a warning on it listing `kLayoutAlgorithms` (model.hpp), which the
  language server also completes from. Before, every unknown name fell back to layered silently.
- **`tree`, `grid`, `radial` and `force` share one frame** (`src/layout/src/placement.cpp`). Like
  the layered engine, each container is laid out on its own, innermost first, with edges lifted
  to the children that hold their ends, then sized around its children (padding 32 on top, 16
  elsewhere). An engine only places one level's boxes; the frame routes edges (orthogonal for
  tree and grid, straight for radial and force, orthogonal wherever an edge has ports or an
  orthogonal `edgeStyle`), clips them to outlines and runs the constraint pass for missed hints.
  Stability across edits (`previous`) stays a layered feature.
- **Deterministic everywhere.** No randomness: force starts from the grid with a fixed offset per
  node and runs 300 rounds with linear cooling; radial and force round coordinates to hundredths,
  so platform differences in `sin`/`cos` do not reach the SVG.
- **Choices that are deliberately simple.** The tree is a band-per-subtree tidy tree (not a
  contour-merging Reingold–Tilford), roots and children in view and edge order; grid uses
  ⌈√n⌉ per line in view order and ignores edges; radial roots at the best-connected node and
  gives each branch a wedge proportional to its leaves. Direction applies to tree and grid only.
- **Existing views are unchanged.** `layered`, `fixed` and `sequence` take the same code paths;
  every corpus view renders byte for byte as before.
