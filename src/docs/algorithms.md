# Algorithms at a glance

This is an index of the algorithms in the core, with the page that explains each one and the file
that holds it. In the cost column, _n_ is the number of nodes, _m_ the number of lines and _k_ the
size of whatever the row is about.

## Layout

| Problem                          | Algorithm                                                   | Cost                                                                           | Where                                        |
| -------------------------------- | ----------------------------------------------------------- | ------------------------------------------------------------------------------ | -------------------------------------------- |
| Which lines go "backwards"       | Depth-first search, reverse postorder                       | O(n + m)                                                                       | [Layered](layered.md), `layered.cpp`         |
| Which row each node is in        | Network simplex (Gansner and others, 1993)                  | Few pivots in practice, at most 20n + 100 for each connected part              | [Layered](layered.md), `layered.cpp`         |
| The order within a row           | Barycentre sweeps with transposition, from several starts   | Bounded: 32 rounds a start                                                     | [Layered](layered.md), `layered.cpp`         |
| Counting crossings               | Inversions by merge sort                                    | O(m log m) for a pair of rows                                                  | [Layered](layered.md), `layered.cpp`         |
| Coordinates within a row         | Brandes and Köpf (2001)                                     | 4 passes of O(m log m), and O(m²) in a channel to find the lines that give way | [Layered](layered.md), `layered.cpp`         |
| Lines between two rows           | Tracks in topological order                                 | O(k²) for k bent lines in a channel                                            | [Layered](layered.md), `layered.cpp`         |
| A line round obstacles           | A* on a sparse grid                                         | O(k²) states for k obstacles, O(k² log k) time, usually far less               | [Routing](routing.md), `route.cpp`           |
| Lines drawn on top of each other | Nudging (after Wybrow, Marriott and Stuckey, 2009)          | Per bundle of overlapping runs                                                 | [Routing](routing.md), `separate.cpp`        |
| Tree layout                      | Bottom-up bands, parents centred                            | O(n) apart from sorting                                                        | [Other layouts](layouts.md), `placement.cpp` |
| Radial layout                    | Rings, wedges by leaf count                                 | O(n) apart from sorting                                                        | [Other layouts](layouts.md), `placement.cpp` |
| Force layout                     | Fruchterman and Reingold (1991)                             | 300 rounds of O(n² + m)                                                        | [Other layouts](layouts.md), `placement.cpp` |
| Hints an engine missed           | A constraint pass in a fixed order, repeated while it helps | At most 5 passes, and 4 that place the boxes only                              | [Layout](layout.md), `constraints.cpp`       |

## Text

| Problem                              | Algorithm                                                                           | Where                                         |
| ------------------------------------ | ----------------------------------------------------------------------------------- | --------------------------------------------- |
| Reading the language                 | Hand-written lexer and recursive-descent parser that can try a rule and go back     | [The text](text.md), `syntax.cpp`             |
| Editing text without reformatting it | A patch per operation, checked by parsing again                                     | [The text](text.md), `patch.cpp`              |
| Formatting                           | Set the blanks between tokens, then parse again where that could change the meaning | [The text](text.md), `format.cpp`             |
| Regular expressions                  | Backtracking with first-byte and required-text filters                              | [Foundations](foundations.md), `js_regex.cpp` |
| Completion                           | Parse up to the cursor, look at the last statement, rank the names that fit         | [The text](text.md), `complete.cpp`           |

## Everything else

| Problem                       | Algorithm                                                          | Where                                                   |
| ----------------------------- | ------------------------------------------------------------------ | ------------------------------------------------------- |
| Undo                          | One list of operations, with the model kept once in 32 steps       | [The model](model.md), `history.cpp`                    |
| What a view shows             | Selectors, then lines lifted to the nearest drawn ancestor         | [The model](model.md), `views.cpp`                      |
| Which style rule wins         | Rules by specificity, found through an index                       | [The model](model.md), `model.cpp`                      |
| Hints that contradict an edit | Try without all suspects, then spare as many as possible by halves | [Editing](editing.md), `settle.cpp`                     |
| Alignment guides              | Sorted edges and centres, binary search                            | [Editing](editing.md), `guides.cpp`                     |
| Library version ranges        | npm's semantic version ranges                                      | [Libraries and formats](formats.md), `semver.cpp`       |
| Safe library drawings         | Tokenize, keep what is on an allowlist, write it out again         | [Libraries and formats](formats.md), `svg_sanitize.cpp` |
| Smaller PDFs                  | A copy of the font with only the glyphs used                       | [Rendering](rendering.md), `truetype.cpp`               |

## Papers and books

- K. Sugiyama, S. Tagawa, M. Toda. _Methods for Visual Understanding of Hierarchical System
  Structures._ IEEE Transactions on Systems, Man, and Cybernetics 11(2), 1981. The frame of the
  layered engine.
- E. R. Gansner, E. Koutsofios, S. C. North, K.-P. Vo. _A Technique for Drawing Directed Graphs._
  IEEE Transactions on Software Engineering 19(3), 1993. Network simplex layering, and
  transposition.
- U. Brandes, B. Köpf. _Fast and Simple Horizontal Coordinate Assignment._ Graph Drawing 2001.
- M. Wybrow, K. Marriott, P. J. Stuckey. _Orthogonal Connector Routing._ Graph Drawing 2009.
- T. M. J. Fruchterman, E. M. Reingold. _Graph Drawing by Force-directed Placement._ Software:
  Practice and Experience 21(11), 1991.
- P. E. Hart, N. J. Nilsson, B. Raphael. _A Formal Basis for the Heuristic Determination of Minimum
  Cost Paths._ IEEE Transactions on Systems Science and Cybernetics 4(2), 1968. The A* search.
