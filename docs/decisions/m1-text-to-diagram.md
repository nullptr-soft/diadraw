# M1 · Text to diagram

- **The generated parser is committed** (`packages/dsl/src/parser.ts`), and a test fails when it
  is out of date with `diadraw.grammar`. Run `npm run generate -w @diadraw/dsl` after editing
  the grammar. This keeps installs and builds free of a generator step.
- **Keywords were reserved at first** (`left`, `right`, `order`, `layout`, …); M3 made them
  contextual (see there).
- **Element ids are dotted paths** (`shop.web`): the id of a nested element is its parent's id
  plus its local name. The printer relies on this to print local names.
- **References resolve innermost scope first**, then outwards to the top level, so `web -> db`
  inside `shop { … }` and `shop.web -> shop.db` anywhere both work.
- **Relationship ids come from their endpoints** (`a->b`, then `a->b#2` for parallel edges, with
  `.port` when an endpoint is a port). Ids stay stable while the endpoints do, which canvas edits
  and diffing rely on. `name = a -> b` gives an edge an explicit id instead, for when its
  identity must outlive its endpoints; derived ids are never names, so the two cannot collide.
- **Group ids are paths of group names** (`Clients/Mobile`, prefixed by the containing element
  when inside one). A group never crosses an element boundary.
- **Implied relationships** (as in C4): when a view hides a relationship's endpoint but shows an
  ancestor, the relationship is drawn between the visible ancestors. The first relationship for
  a pair wins; edges between an element and its own ancestor are dropped.
- **Parsing never throws.** Syntax errors come from Lezer's error recovery; model errors (unknown
  references, duplicates) come from the core operations themselves, so the DSL and the canvas
  report the same errors. Unknown element kinds are warnings, since plugins will add kinds.
- **How ELK honours hints.** A pin along the flow (`below` in a top-down view) becomes an
  invisible edge, so the element lands in a later layer. Ordering across the flow (`order`, or
  `right of` in a top-down view) sorts ELK's input and turns on model order: first the soft
  `PREFER_NODES` strategy, then `forceNodeModelOrder` only if a hint was still missed. ELK's
  `inLayerSuccOf` and `positionChoiceConstraint` options had no effect in elkjs 0.10, so they
  are not used.
- **Hints are checked after layout.** Whatever the engine did, each hint is checked against the
  final geometry and reported in `ignoredHints` if it does not hold. The CLI warns and the web
  app shows a count. `pinAt` and `align` are only checked for now (the M4 constraint pass will
  apply them).
- **ELK coordinates.** `elk.json.edgeCoords: ROOT` makes edge and label coordinates absolute, so
  compound nodes cannot shift them. Edge labels need a `text` field or ELK ignores them.
- **ELK in the browser runs in ELK's own worker** (`elk-api` on the main thread, `elk-worker.min.js`
  as a classic worker), created on the first layout. Running `elk.bundled.js` inside our own
  worker does not work: it detects the worker context and installs itself as the worker's
  message handler. In Node the bundled build is imported lazily.
- **Text is measured without a DOM**, using approximate per-glyph widths for a sans font, so the
  CLI, a future render server and the browser get the same layout. Real font metrics have since
  replaced the estimate ([Text is measured in Inter, which every app ships](text-is-measured-in-inter-which-every-app-ships.md)).
- **Share links keep the document in the URL hash** (`#v1:` + base64url of deflate-raw), using
  `CompressionStream`. No server is needed; very large documents make long URLs.
- **Benchmark metrics** are crossings, bends, area, edge length, node overlaps, label overlaps,
  unmet hints and median layout time over three runs after a warm-up. The corpus plus seeded
  synthetic flows (50, 100 and 200 nodes) make up the suite. The baseline is in
  `packages/bench/results/m1-baseline.json`.
