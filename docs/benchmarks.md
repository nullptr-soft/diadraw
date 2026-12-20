# Layout benchmark

`diadraw-bench` (in [`src/layout/bench/`](../src/layout/bench)) lays out views of real diagrams
and seeded synthetic flowcharts with the C++ layout engine and scores each layout. It replaces
the TypeScript `@diadraw/bench`, removed on 2026-11-19 with the TypeScript engine. The metrics
and the synthetic flows are the same, so the saved results below and in
[c4-vs-elk.json](../src/layout/bench/c4-vs-elk.json) still compare. The stability edit is the
same too, except that it never hangs the new node off a port or off an element only a notation
draws, and leaves ports out of the nodes it measures: they sit on their owner's edge and move
with it.

| metric        | meaning                                                                                                                                   |
| ------------- | ----------------------------------------------------------------------------------------------------------------------------------------- |
| crossings     | proper crossings between segments of different edges                                                                                      |
| bends         | bend points over all edges                                                                                                                |
| area          | bounding box of the drawing, px²                                                                                                          |
| edgeLength    | total length of all edge routes, px                                                                                                       |
| labelOverlaps | edge labels overlapping a node                                                                                                            |
| unmetHints    | layout hints (`pin`, `align`, `order`, `pin … at`) the result does not satisfy                                                            |
| drift         | after a small seeded edit (one new node, one new edge), the mean distance the unchanged nodes moved, after removing the overall shift, px |
| orderFlips    | after that edit, the share of node pairs whose left/right or above/below order flipped, %                                                 |
| timeMs        | time of a fresh layout, ms: the median of the timed samples (3 by default) after a warm-up                                                |
| timeEditMs    | time of the layout after that edit, starting from the one before it (what the editor does on every keystroke), ms                         |

A sample times a batch of layouts at least a millisecond long, so that a layout of a few
microseconds still times well. The saved reports also hold `nodeOverlaps`, pairs of leaf nodes
whose boxes overlap; it is not in the table yet (865 in the large corpus, 749 of them in BPMN,
not yet looked into). A case whose edit cannot be made, or whose view does not show the new
node, has no drift (`–`); `--verbose` lists them.

## Running it

Build it in release; a debug build warns that its times say little:

```bash
cmake --preset release && cmake --build --preset release --target diadraw-bench
../diadraw-build/release/bench/diadraw-bench --large --summary
```

It is built with the tests (`DIADRAW_BUILD_BENCH`, on with `DIADRAW_BUILD_TESTS`), in every
native preset. It lays out each view the way the apps do (`layout_nodes` and the view's notes,
measured with its theme and libraries, through `host::prepare_view`), so the numbers are what a
user sees.

| option                  | what it does                                                                                                       |
| ----------------------- | ------------------------------------------------------------------------------------------------------------------ |
| (none)                  | the small set: every `layered` view of the hand-written `corpus/*.draw`, and synthetic flows of 50, 100, 200 nodes |
| `--large`               | adds the real diagrams of the importers' corpora (below)                                                           |
| `--compare FILE[#KEY]`  | shows each value's change against a saved report; `c4-vs-elk.json#elk` is ELK, `#cpp` the engine in November 2026  |
| `--out FILE`            | saves the report as JSON                                                                                           |
| `--summary`             | prints the totals per set only                                                                                     |
| `--engine NAME`         | another engine (`--engines` lists them)                                                                            |
| `--filter TEXT`         | only the cases whose name contains `TEXT`                                                                          |
| `--runs N`, `--sizes …` | timed samples per case (0: no times), synthetic flow sizes                                                         |

With `--compare`, the per-set and overall totals add up only the cases both reports have, so a
run of the large corpus still compares with ELK's 13 cases. Times are compared only with a
report `diadraw-bench` saved from the same build (type, sanitizers, compiler, threads), and
should come from the same machine: not with ELK's (JavaScript) or the
November run's (WebAssembly), whose times came from other runtimes. Against such a report it
also prints the geometric mean of the cases' time ratios, which no single slow case can
dominate, unlike the totals. The tests run the small set once (`ctest -R bench`), so a layout
change that throws on a case fails them.

To try another layout engine or router, add it as one more entry in
[`engines.cpp`](../src/layout/bench/engines.cpp) and run it with `--engine`.
`layered-fresh` lays the edited view out without the previous layout, which shows what the
stability work buys.

## The large corpus

`--large` imports every diagram under `corpus/bpmn`, `corpus/drawio`, `corpus/plantuml`,
`corpus/structurizr` and `corpus/fixtures` without its positions (each folder's README names its
sources and licences), so the layered engine places every one, and keeps each `layered` view
that draws at least 5 lines (`--min-lines`). Smaller views are mostly test fragments with
nothing for a layout to get wrong, and a file that imports to the same text as an earlier one is
counted once. That gives 373 real diagrams besides the 19 hand-written views and the 3 synthetic
flows. `corpus/local-only` is left out: its licence is unclear.

## Current results

[`results/layered.json`](../src/layout/bench/results/layered.json) is the engine on `main` on
2026-12-18, with `--large --runs 5`, run in a release build (GCC 13.3) on a 4-core cloud
container. Compare a layout change's quality with it:
`diadraw-bench --large --compare src/layout/bench/results/layered.json`. Its times are only good
on the machine that saved it: for a speed claim, save `main` with `--out base.json` and compare
the branch with that, back to back on one machine (run to run, the geometric mean moves by about
0.5% and single cases by up to 7%).

| set         | cases | nodes | edges | crossings | bends |        area | edgeLength | labelOverlaps | unmetHints |   drift | orderFlips | timeMs | timeEditMs |
| ----------- | ----: | ----: | ----: | --------: | ----: | ----------: | ---------: | ------------: | ---------: | ------: | ---------: | -----: | ---------: |
| corpus      |    19 |   206 |   162 |         3 |   188 |   6,240,723 |     28,756 |             0 |          0 |  1222.2 |      144.3 |    1.9 |       2.95 |
| synthetic   |     3 |   350 |   424 |       428 |   678 |  31,442,207 |    356,695 |             0 |          0 |  1476.9 |       15.3 |  20.56 |       26.5 |
| bpmn        |    77 | 2,105 | 1,706 |       441 | 1,607 | 234,626,028 |    650,358 |           134 |          0 |  7899.9 |      375.2 | 760.02 |     871.46 |
| drawio      |   182 | 5,817 | 3,615 |       292 | 4,502 | 317,950,328 |    921,066 |            33 |          0 |   21074 |      857.6 |  87.73 |     116.36 |
| fixtures    |     8 |    73 |    67 |         2 |    67 |   2,216,012 |     12,960 |             0 |          0 |   342.4 |       24.1 |   0.75 |       0.87 |
| plantuml    |    65 |   755 |   660 |       126 |   932 |  44,577,003 |    200,237 |            63 |         15 |  6255.5 |      362.7 |  36.93 |      38.82 |
| structurizr |    41 |   501 |   416 |        63 |   753 |  39,984,540 |    140,727 |            14 |          0 |  3046.3 |      182.2 |  11.78 |      12.09 |
| **total**   |   395 | 9,807 | 7,050 |     1,355 | 8,727 | 677,036,841 |  2,310,799 |           244 |         15 | 41317.2 |     1961.4 | 919.67 |    1069.05 |

10 Structurizr container and component views have no drift: the new node goes beside an element
outside the view's scope, so the view does not show it.

Against ELK on the 13 cases it was measured on (`--compare src/layout/bench/c4-vs-elk.json#elk`),
four metrics are better: crossings 428 (−188), area −2.0 M px², edge length −106,707 px and drift
−4,461 px. Two are worse: bends 767 (+8) and order flips (+7.2 points). The flips are one case:
`c4-02-banking/containers` goes from 0 to 100, but it has two more nodes than when ELK ran; the
other 9 hand-written cases flip 23.9 points less than ELK, and the synthetic flows 68.9 less.
Against the November run of the C++ engine (`#cpp`, which laid out the graph alone, through the
WebAssembly module), the synthetic flows have the same crossings, bends and area, edge length
+0.4%, and since layering keeps unchanged nodes in their layers (#267) drift −2,265 px and order
flips −34.2 points. On the corpus, crossings are the same, bends +2, edge length +4.7%, drift
+29.9 px, order flips +60 points, and the C4 views take 1 to 15% more area. Part of that is the
corpus itself: `c4-02-banking/containers` has two more nodes than it had then, and its ports are
no longer measured as nodes.

What the large corpus shows that the small one did not:

- **Time is dominated by one BPMN diagram.** Four near-copies of one 153-node BPMN process
  (`complex.bpmn` in bpmn-js and bpmn-moddle) take 119 to 306 ms each, against 13 ms for the
  200-node synthetic flow: 72% of the summed `timeMs`. Use the geometric mean of the ratios to
  judge a speed change, not the totals.
- **Label overlaps happen on real diagrams** (244, none on the small set), most in BPMN and
  PlantUML.
- **Unmet hints**: 15 in PlantUML diagrams, the only ones in the run.

## Routing every line with the orthogonal router

The layered engine routes its lines in the channels between layers, one track per line. The
engine `layered-ortho` keeps its placement and routes every line instead with the orthogonal
router (`route_line`, which routes the lines no layer can, the constraint pass's moved lines and
the other engines' lines) round the placed nodes, one line at a time
(`LayeredRouting::AroundNodes`). Run on 2026-12-18, release build, 4-core cloud container:

| set                       | engine        | crossings | bends | edgeLength | labelOverlaps | timeMs |
| ------------------------- | ------------- | --------: | ----: | ---------: | ------------: | -----: |
| ELK's 13 cases            | ELK           |       616 |   759 |    474,019 |             0 |      — |
|                           | layered       |       428 |   767 |    367,312 |             0 |   20.8 |
|                           | layered-ortho |       470 |   744 |    376,259 |             0 |  312.1 |
| all 395 cases (`--large`) | layered       |     1,355 | 8,727 |  2,310,799 |           244 |  934.3 |
|                           | layered-ortho |     1,430 | 9,374 |  2,408,348 |           261 | 1638.7 |

The placement is the same, so area, drift and order flips do not change. ELK's time is
left out: it was taken by the TypeScript benchmark, which does not compare, and the `layered`
times come from a run apart from the one under Current results.

- **Against ELK, on its 13 cases**, the router alone beats ELK on every routing metric: 146 fewer
  crossings, 15 fewer bends (−2%) and 97,760 px less edge length. It is the only way the engine
  has beaten ELK on bends. The bends are all won on the synthetic flows of 100 and 200 nodes (37
  fewer); on the 10 hand-written views it has 15 more bends than ELK (90 against 75).
- **Against the channels it loses almost everywhere.** On the 395 cases it adds 75 crossings
  (+6%), 647 bends (+7%), 4% edge length and 17 label overlaps; only Structurizr (−35 crossings,
  −51 bends) and PlantUML (−22 crossings) gain. The channels know the whole layer, so long lines
  run straight past the nodes they skip; the router sees one line at a time and turns round them.
- **It also draws worse than the numbers say.** Lines routed one at a time may run on top of each
  other and end at the same point on a side, which no metric counts, while the channels give each
  line a track of its own.
- **It is slow on large graphs**: 233 ms for the 200-node flow against 13 ms, since every line is
  a search of the grid of all the nodes.

So the channels stay the router of the layered engine. The one thing worth taking from the router
is on large graphs, where it bends less than the channels (flow-100 −24, flow-200 −17): choosing,
per line, the route with fewer bends when it adds no crossing is a lead for the
[fewer bends](backlog.md#layout) item.

## History

The sections below are the TypeScript benchmark's runs, kept as a record; their commands no longer
exist.

### M4 against M1

`packages/bench/results/m1-baseline.json` is the M1 engine, re-run when the stability columns were
added (every other number matched the original M1 run exactly). `results/m4.json` is the current
engine. Deltas are M4 minus M1.

| case                                | nodes | edges | crossings |    bends |               area |    edgeLength | labelOverlaps | unmetHints |            drift |     orderFlips |         timeMs |
| ----------------------------------- | ----: | ----: | --------: | -------: | -----------------: | ------------: | ------------: | ---------: | ---------------: | -------------: | -------------: |
| c4-01-shop-checkout/checkout        |     2 |     1 |         0 |        0 |     70149 (+34551) |      40 (-45) |             0 |     0 (-1) |                0 |              0 |   29.6 (+19.7) |
| c4-02-banking/context               |     5 |     5 |         0 |        8 |             179292 |           860 |             0 |          0 |     91.4 (-29.8) |    5.6 (-16.6) |   30.3 (+22.1) |
| c4-02-banking/containers            |     4 |     3 |         0 |        2 |             220038 |           629 |             0 |          0 |      16 (-115.6) |      0 (-45.5) |     38.3 (+33) |
| c4-03-event-platform/services       |     7 |     8 |         2 |       10 |             246595 |    1501 (-57) |             0 |     0 (-1) |             11.9 |              0 |   48.9 (+33.8) |
| c4-03-event-platform/everything     |     8 |     9 |         0 |       10 |             246937 |          1609 |             0 |          0 |            108.2 |           18.8 |    12.5 (+6.3) |
| c4-04-freeform-notes/pipeline       |     5 |     4 |         0 |        4 |             172333 |           799 |             0 |     0 (-1) |             21.6 |              0 |     6.8 (+1.7) |
| flow-01-login/login                 |     7 |     7 |         0 |        8 |             189630 |          1187 |             0 |          0 |               64 |           12.8 |     6.7 (+1.4) |
| flow-02-order-fulfilment/fulfilment |     9 |    10 |         0 |   7 (-1) |             323960 |    1894 (+67) |             0 |     0 (-1) |        30 (-9.5) |       0 (-9.7) |     8.1 (+2.1) |
| flow-03-ci-pipeline/pipeline        |    10 |    12 |         0 |       12 |             336876 |          1262 |             0 |          0 |             74.5 |              0 |    15.2 (+6.2) |
| flow-04-support-ticket/triage       |     9 |    11 |         0 |  14 (+2) |    359800 (+91467) |   1811 (+198) |             0 |     0 (-1) |    37.1 (-204.7) |      0 (-32.8) |   26.6 (+12.6) |
| synthetic/flow-50                   |    50 |    58 |        11 |       78 |            2471963 |         31263 |             0 |          0 |   996.4 (-117.8) |    32.5 (-1.9) |   34.9 (+11.9) |
| synthetic/flow-100                  |   100 |   127 |       125 |      210 |            8273360 |         90537 |             0 |          0 |  2024.6 (-563.4) |      30.8 (-2) | 226.9 (+185.4) |
| synthetic/flow-200                  |   200 |   239 |       478 |      396 |           22992437 |        340627 |             0 |          0 |           3088.9 |           20.9 | 197.5 (+117.1) |
| **total**                           |   416 |   494 |       616 | 759 (+1) | 36083370 (+126018) | 474019 (+163) |             0 |     0 (-5) | 6564.6 (-1040.8) | 121.4 (-108.5) | 682.3 (+453.3) |

**Times are not comparable in this table**: the M4 run happened while the machine was under load
(load average around 9). Run back to back under the same load, the M1 engine took 613 ms in
total and the M4 engine 514 ms, with the 200-node flow at 225 ms and 199 ms. Both are inside the
M1 gate of 500 ms for 200 nodes.

#### What changed

- **Hints: 5 unmet → 0.** The constraint pass applies the hints ELK cannot express: `pin … at`,
  `align`, pins across layers, and `order` when model order is not enough. Moved nodes push
  overlapping nodes aside across the flow, containers refit, and the touched edges are rerouted by
  the new orthogonal router.
- **Stability: drift −14%, order flips −47%** in total, with no case worse than M1 and no crossings
  added. The big wins are on hand-written diagrams (triage −85% drift, banking containers −88%).
- **Quality otherwise unchanged.** Crossings are identical. The pinned and aligned cases trade a
  little area, length or one or two bends for honouring the user's intent (for example
  `c4-01`, where `pin db below web` turns a horizontal pair into a vertical one).

#### What did not work, and what is next

- **ELK's interactive mode alone is not a good basis for stability.** Fed the previous coordinates
  it keeps nodes very still (drift −90% on the 50-node flow) but adds many crossings (256 instead
  of 23). Model order alone barely moves drift. The engine therefore lays out three ways (fresh,
  hybrid, interactive) and keeps the stillest one that adds no crossings and leaves no extra hint
  unmet. That guarantees "never worse than a fresh layout" but leaves stability on large graphs
  (200 nodes: no gain) to future work.
- **Next for layout** (tracked in the [backlog](backlog.md#layout)): our own incremental layering that keeps unchanged nodes in their layers,
  then ELK (or our own passes) for ordering within layers; routing all edges with the
  orthogonal router to compare with ELK's; and growing the corpus towards the planned few hundred
  real diagrams. A Rust/WASM core is still not justified by run time.
