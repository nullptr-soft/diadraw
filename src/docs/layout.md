# Layout

Layout answers one question: given what a view shows, where does everything go? This page explains
the stages most layouts share. [The layered engine](layered.md), [routing](routing.md) and
[the other layouts](layouts.md) have their own pages.

## In and out

The entry point is dd::layout. It takes a dd::ResolvedView and a dd::Measure, and returns a
dd::Geometry.

**dd::Measure** is how layout learns sizes without knowing about fonts or shapes. The renderer
supplies it (dd::create_measure), so a box is measured by the same code that later draws it, and the
text fits.

**dd::LayoutGraph** is what the engines see: nodes with a size and perhaps a parent, edges with
perhaps a label and ports, and options such as direction and spacing. dd::to_layout_graph builds it.
It has no kinds and no styles, which is why adding a kind of diagram seldom touches an engine.

Its nodes refer to each other by id. A stage that looks them up builds a dd::NodeIndex, which numbers
the nodes and knows what is in what: the parent and the children of each, how deep it is, and whether
one is inside another. It also takes a hand-written model with parents in a cycle, so a stage never
has to guard its own walk up the parents.

**dd::Geometry** has a box for each node, a dd::EdgeRoute for each line, places for decorations, and
`ignored_hints`: the hints that could not be met. An editor shows those as warnings. It also
remembers what the next layout needs to stay calm, such as the row of each node.

## The stages

1. **Sizes and graph.** Measure the elements and labels, turn groups and parents into containers.
2. **Turned elements.** If the view rotates an element that has others inside, split the view: each
   turned element is laid out upright on its own and is then a single turned box in what surrounds
   it (`turned.cpp`). Eight levels of this are allowed (dd::kMaxTurnedDepth).
3. **The engine.** The view's `layout` picks one:

   | `layout`                          | Engine                           | File            |
   | --------------------------------- | -------------------------------- | --------------- |
   | `layered`, and any other name     | Rows along a direction           | `layered.cpp`   |
   | `tree`, `grid`, `radial`, `force` | See [Other layouts](layouts.md)  | `placement.cpp` |
   | `sequence`                        | Lifelines and messages           | `sequence.cpp`  |
   | `fixed`                           | Boxes where `pin … at` puts them | `fixed.cpp`     |

4. **The constraint pass**, for the hints the engine did not meet (below). A `sequence` or `fixed`
   view has none, and a `sequence` skips the finishing steps too.
5. **Finishing steps** (`LayoutFinish` in `layout_steps.hpp`), in this order: lines drawn in their
   edge style, line ends moved onto the real outline of a shape, rows inside tables, ports on the
   edges of their owners, category sets and arcs, lines drawn side by side, the points of lines laid
   out backwards put in order from source to target, lines that end on other lines, and labels asked
   for at a spot on a line. A tree skips the drawing side by side. A `fixed` view skips the first
   two: it draws its lines in their style itself, and ends them on the box.
6. **Decorations.** Notes, texts, boxes and legends go last, beside what they refer to.

The order of the finishing steps matters. Ports must stand still before lines are spread apart, and
labels come after everything that moves a line.

## Hints

A hint is the author's wish about place. Hints are part of the view, so they are text:

| Hint                 | Meaning                                                      |
| -------------------- | ------------------------------------------------------------ |
| `pin a below b`      | `a` goes on that side of `b`                                 |
| `pin a at 40, 120`   | `a` goes exactly there, measured from its container's corner |
| `align a b c`        | their centres are on one line                                |
| `order a b c`        | they stand in this order within their row                    |
| `size a 160, 80`     | how large `a` is                                             |
| `rotate a 30`        | how far `a` is turned                                        |
| `route a -> b via …` | the bends of a line, in a fixed view                         |

Each engine meets the hints it can by itself, since it can then plan around them. For the layered
engine, a pin along the flow is one more rule about rows, and `order` is one more rule about the
order in a row.

## The constraint pass

What an engine missed is fixed afterwards, by moving boxes (`constraints.cpp`). It does not search
for the best answer. It takes the hints in a fixed order, so that the result is easy to predict:

1. `pin … at`: move the box to its point, outer containers first.
2. `pin … beside`: put the box 40 pixels from its reference. If the reference is pinned to something
   too, place that one first. A ring of such pins is cut at the point where it closes.
3. `align` and `order`, in the order written. An `order` leaves a box pinned at a point where it is:
   the boxes listed before it go before it, and the rest after it.
4. The pins beside a box again, for those whose reference an `align` or `order` has just moved.
5. **Push apart.** Where a moved box landed on another, one of them gives way sideways to the flow,
   or along it where an `align` or a pin beside a box would otherwise break. A box pinned at a point
   never does. At most 8 passes.
6. **Refit** each container around its children, innermost first.
7. **Reroute** the lines that touch anything that moved, and grow containers around lines that no
   longer fit inside.
8. Work out again which hints are met. The rest go into `ignored_hints`.

Making room for one hint can undo another, so the pass repeats, up to four more times, as long as
fewer hints are left unmet. Before each repeat it places the boxes alone, which is cheap, to see
whether routing all the lines again would be worth it.

## Keeping still

`dd::layout_nodes` can be given the previous geometry. The layered engine then prefers the old rows
and order (see [Staying calm](layered.md)). The other engines need no memory: each depends on the
order of the document, which a small edit hardly changes.

## Numbers

Much of the arithmetic began as TypeScript, and the comments in the files that say it "follows the
TypeScript expression by expression" mean it: floating-point addition gives different last digits in
a different order, and the last digit can decide a tie. Please keep the order of such expressions
when you tidy them.

## Measuring

`diadraw-bench` scores the engines on a corpus: crossings, bends, area, line length, overlapping
labels, unmet hints, how far things drift after an edit, and time. See
[docs/benchmarks.md](../../docs/benchmarks.md).
