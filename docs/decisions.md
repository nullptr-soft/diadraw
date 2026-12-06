# Design decisions

Small decisions made while building, with the reason. Newest milestone last. Anything here can be
revisited; the entry says what it would take.

Entries before "One C++ core everywhere" were written for the TypeScript implementation; the
packages they name (`@diadraw/core`, `dsl`, `layout`, `render`, `import`, `library`, `markdown`,
`language-server`) have since been removed, and the C++ core carries the same decisions (see
[src/README.md](../src/README.md)).

## M0 · Foundations

- **npm workspaces.** `package.json` lists `packages/*` and `src/apps/*`; internal dependencies are
  `"*"`, which npm links to the workspace. (pnpm 12 until November 2026; npm needs no extra
  tool and runs the one dependency build script, `esbuild` for Vite, without an allow-list.)
- **Packages build to `dist/` with `tsc`; dependents use the built output.** Turborepo orders the
  builds. Simpler than TS project references or source-pointing export conditions; revisit if
  watch-mode across packages becomes painful.
- **Every package was `private` and `UNLICENSED` at first.** DiaDraw's own code is now under the
  MIT License (`LICENSE`); the packages stay `private` until they are published. Third-party code
  and assets keep their licences, listed in `docs/credits.md`, which `tools/gen/credits.mjs`
  generates from `tools/credits/components.json` and the npm lockfiles, so the website's Credits
  page and the apps' About dialogs (which read `src/host/data/credits.tsv`) come from one source.

## M1 · Text to diagram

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
  CLI, a future render server and the browser get the same layout. Real font metrics can replace
  `textWidth` later.
- **Share links keep the document in the URL hash** (`#v1:` + base64url of deflate-raw), using
  `CompressionStream`. No server is needed; very large documents make long URLs.
- **Benchmark metrics** are crossings, bends, area, edge length, node overlaps, label overlaps,
  unmet hints and median layout time over three runs after a warm-up. The corpus plus seeded
  synthetic flows (50, 100 and 200 nodes) make up the suite. The baseline is in
  `packages/bench/results/m1-baseline.json`.

## M2 · WYSIWYG and round-trip

- **Text stays the source of truth.** A canvas gesture becomes a typed operation;
  `updateSource(source, op)` turns it into text edits; the new text is parsed again and that
  parse is the model everyone sees. The canvas never holds a model of its own.
- **Patches are planned from the source map** (spans of declarations, labels, kinds, targets,
  view bodies, hints and selectors). Deleting a statement removes its line when nothing else is
  on it, a trailing `//` comment included; otherwise only the statement. Inserts go before the
  closing brace of the right body, at that body's indentation.
- **Every patch is verified**: the patched text must parse without new errors and print to the
  same canonical text as the expected model. If not, or if an operation has no local patch (for
  example adding a group, or a view whose only `include` would become empty), the file is
  reprinted from the model and the result says `minimal: false`. The web app tells the user when
  that happens. A property test runs 300 random five-step edit sequences over the corpus and
  requires at least 90% of edits to be local patches (in practice nearly all are).
- **Canonical print equality is the model equality for text.** Derived relationship ids can
  renumber (`a->b#2` becomes `a->b` when the first is deleted). The print writes explicit ids
  (`pay = a -> b`) but not derived ones, and the editor always continues from the re-parsed
  model.
- **One undo history for both panes: CodeMirror's.** Canvas edits are dispatched to the text
  editor as transactions (`userEvent: input.canvas`), so ⌘Z undoes the last change, whichever
  pane made it. The core `OperationLog` remains for hosts without a text editor.
- **Removing an element cleans up views**: hints and selectors that name it are removed and a
  view scoped to it is deleted, so the text never refers to something that is gone. The
  inverse restores them (`replaceView` / `addView`).
- **A drag drops the node where it is let go.** A plain drag writes `pin x at X, Y` in every
  view; auto layouts arrange the rest around it, as they do for `size` and `rotate`. Option/Alt
  asks for intent instead: if the node lines up (within 14 px) with another node, the drag
  writes `align a b horizontally|vertically`; otherwise `pin x below|above|left of|right of y`
  against the nearest node. A new drag replaces the hints that placed that node before.
  (Until November 2026 intent was the default and Alt wrote `pin … at`. The inferred hint was
  often already true, such as an `align` of two nodes the layout had already put in one row, so
  the node snapped back to where it started and moving looked broken.)
- **New elements go into the current view's scope** and get ids like `process1`. Connections
  get the id the text will give them, so the canvas and the text agree right away.
- **Reconnecting carries its id changes.** `reconnectRelationship { id, source, target,
renames }` moves a relationship's ends and renames relationship ids in one step, routes
  included. The model has no notion of derived ids, so the editor computes `renames` from the
  parse: it derives every unnamed id again in declaration order, as reading the text back will.
  The moved edge and any parallel edge whose `#n` shifts are renamed together, so each `route`
  stays with the edge it was drawn for instead of silently moving to the edge that inherits its
  old id. The alternatives were worse: dropping the routes loses hand-made geometry on edges
  that did not move, and naming the edge automatically writes ids the person did not ask for.
  The patch rewrites the moved endpoint (as the shortest reference that resolves from the
  declaration's scope) and the ends of each affected `route` (see "A route names its line"
  below); the verify step reprints when no reference reaches the element.

## M3 · Desktop and integrations

- **Contextual keywords.** Drawing DiaDraw's own architecture needed an element called
  `layout`, so keywords now use Lezer `@extend` (both readings are tried) and every
  keyword-led statement has `@dynamicPrecedence=1`, so the keyword reading wins when both
  parse. The importers still add `_` to keyword-like names, to stay safe in selector lists.
- **A scoped view shows the scope's direct children**, not all descendants, like a C4 container
  view. Relationships of deeper elements are lifted to them (implied relationships).
- **Importers go through core operations** and `print`, so imported files obey the same rules as
  edited ones. Element ids come from the source ids or, for draw.io, from labels.
  - Mermaid: stadium nodes become `start` or `end` depending on their links; undirected links
    become directed relationships (noted in the report); per-subgraph direction is dropped.
  - PlantUML: `node`/`cloud` bodies nest elements; `package`/`folder`/`frame`/`rectangle`
    bodies become groups. Aliases used only in relations become components.
  - Structurizr: context views list the subject and its neighbours (lifted to top-level);
    container and component views are scoped views plus the external neighbours. Only the
    `shape` of element styles carries over. Deployment and dynamic views are reported.
  - draw.io: swimlanes and containers with children become groups. Ellipses and terminators
    become `start`/`end` by their links. Each page becomes a view. The view direction is
    guessed from where connectors point in the drawing. Positions are not imported.
- **Export uses resvg and PDFKit** (prebuilt binaries and pure JS; no system dependencies).
  PDF text uses the standard Helvetica faces, so nothing is embedded.
- **The VS Code extension bundles everything with esbuild** into CommonJS (the extension and
  the language server). The preview renders in the extension host with in-process ELK.
  Publishing (`vsce`, a publisher id) is left for later.
- **Desktop: Tauri 2 scaffolded, native build pending.** This Mac has Rust 1.68 (via asdf); Tauri
  2 needs 1.77.2 or newer, and installing toolchains is Andriy's call. The config, Rust entry
  point, capabilities (dialogs; read, write and watch user files) and icons are in place; the
  `@tauri-apps/cli` npm package is installed, so `npm run dev:native -w @diadraw/desktop`
  should work once Rust is updated. Native scripts are named `dev:native`/`build:native` so
  Turborepo and CI never run them.
- **Files in the web app**: Tauri dialogs and `fs.watch` on desktop; the File System Access API
  in Chromium browsers (save in place); a file input and download elsewhere.

## M4 · Layout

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
  on every compound node when hierarchy handling is on.
- **Drift is measured after removing the overall shift** (median dx, dy), so a diagram that only
  moved as a whole counts as stable.
- **The M1 baseline was re-run** with the two new columns (drift, order flips). Every original
  number matched exactly; times differ by run.
- **The renderer frames everything drawn**, so `pin … at` with negative coordinates stays
  visible.
- **The web app keeps the last layout per view** and passes it to the next layout, so edits on
  either pane keep the diagram steady.

## draw.io import and export

- **Geometry is kept by default.** draw.io drawings are freeform, so each page becomes a view with
  `layout fixed`: every shape gets `pin … at X, Y size W, H` with its absolute position (container
  offsets added up), and every connector with bend points or fixed exit/entry points gets a
  `route` hint. A shape with relative geometry on its container (an icon on a component's corner)
  is an adornment instead: `anchor` and `anchorOffset` in its style and a `size`, so the fixed
  layout keeps it on that spot of its container through every move and resize, and the exporter
  writes it back as relative geometry. A UML message (`edgeStyle=sequenceEdgeStyle`) is routed
  once at import as draw.io routes it, horizontal at the y its fixed end or its one waypoint
  gives, a self-call as a loop out to the right, and kept as a `route` hint whose ends are
  fractions of the activation bars or lifelines; its label's spot on the line becomes `labelAt`. A labelled draw.io edge
  keeps its `align` and `verticalAlign` too; with either, or with a label spot off the middle, a
  fixed view puts its label where draw.io does (measured along the line by length) instead of on
  the longest segment. `--geometry drop` (CLI) or `{ geometry: 'drop' }` imports only the content and
  lets the layered layout redo it, in the direction the drawing's connectors mostly point.
- **The model grew three things for this**, all general: `style` and `prop` on elements and
  relationships, sizes on `pin … at`, and the `route` hint. The fixed engine is a layout
  algorithm like any other, so freeform views still render in the CLI, the web app, Markdown and
  VS Code. `layout()` uses it for `layout fixed` whatever engine the caller passes.
- **Shapes map to a small set of base shapes** the renderer draws (29 of them). A catalogue maps
  the general, flowchart, UML, ER, BPMN and basic names. Whole stencil families (AWS, Azure, GCP,
  Cisco, network, Kubernetes, P&ID, …, and any other `mxgraph.*` stencil) are drawn as icon boxes
  in the stencil's colour with the label where draw.io puts it. The `perimeter` style tells round
  and diamond shapes apart when the name alone does not. A name that matches nothing becomes a
  rectangle and is listed in the report's `unknownShapes`.
- **Passthrough for round trips.** Every imported cell keeps its draw.io id, original style
  string and (for HTML labels) the label HTML as `drawio.*` properties; custom data, tooltips and
  links from `object`/`UserObject` wrappers become plain properties. `exportDrawio` writes those
  back, so draw.io → DiaDraw → draw.io keeps everything DiaDraw does not understand. Elements
  that did not come from draw.io get a style made from their shape and style.
- **Structure:** containers, swimlanes, tables and `group` cells nest their children as child
  elements (groups are drawn invisible), except a class box's rows, which become its members (see
  below). Layers are recorded as a `drawio.layer` property when
  there is more than one. Shapes on hidden layers and inside collapsed containers are imported
  but left out of the page's view (and so not exported again). Labels on connectors (child
  cells) join the connector's label. HTML labels become text with line breaks; `%placeholders%`
  are filled from the cell's data.
- **Loose connector ends** (a `sourcePoint`/`targetPoint` instead of a shape) get an invisible
  zero-size anchor element, so the connector is still drawn where it was. With geometry dropped
  they are reported instead.
- **File forms:** `.drawio`/`.xml` with plain or compressed pages (base64 + raw deflate +
  URI-encoding), several pages, `.drawio.svg` (the `content` attribute, escaped or URL-encoded),
  `.drawio.png` (`tEXt`, `zTXt` or `iTXt` chunk named `mxfile`). Visio `.vsdx` is not cheap to
  support (a zip of a different XML vocabulary) and is reported as unsupported; draw.io shape
  libraries (`<mxlibrary>`) are reported as "not a diagram".
- **Label font styles as style keys.** An HTML label's `<b>`, `<i>`, `<u>` and `<s>`/`<strike>` become
  draw.io's own `fontStyle` bits (1, 2, 4, 8): the element's `fontStyle` when the whole label has
  one, `lineFontStyles` when each line has one, and `fontRuns` (code-point runs over the name)
  when they change within a line. The name stays plain text, so search, editing and every other
  reader of it are unaffected; runs that no longer add up to an edited name stay in the style but
  are ignored when drawing. The renderer writes the runs as `<tspan>`s, and the display list carries them to the native canvases
  and the PDF writer. lunasvg (native PNG export) draws bold and italic but no text-decoration.
- **UML is read as the uml library's kinds, and drawn as draw.io drew it.** A page is a UML page
  when it has one of draw.io's UML shapes (`uml*`, `mxgraph.uml25.*`, start and end states,
  interface lollipops), a class box that is certainly a class, or a UML «keyword» on a shape
  (`«interface»`, `«device»`, `«precondition»`, …). A component, a list, a pool or a stray «x»
  alone does not make one, so architecture sketches, lists and kanban boards import as before;
  across the corpus only the UML files change. On a UML page:
  - A shape from the UML palettes becomes its kind (`uml.initial`, `uml.state`, `uml.package`,
    `uml.node`, `uml.comment`, …) and keeps draw.io's `shape` and style, so the drawing looks the
    same and exports back the same; generic shapes are read by what the page draws (a small dark
    ellipse is an initial node or a junction, an empty diamond on a state or activity page a
    decision or a merge, a thin dark bar a fork or a join). An id comes from the name, or from
    the kind when there is none (`initial`, not draw.io's `ellipse`).
  - A class box (draw.io's stacked swimlane) becomes a class: its rows above the first divider
    are `attribute`s and below it `method`s, an italic header the classifier `abstract`, an
    underlined one an object, and a header «keyword» the kind where the uml library has one for
    it (`«enumeration»` is `uml.enumeration`, `«dataType»` `uml.datatype`); `«interface»` stays a
    class's classifier, as the PlantUML importer writes it. A box whose only evidence is a divider
    or a `name: value` row could be a list, so it is a class only on a page that is UML by other
    evidence. Classes and objects are drawn by their kind. The keywords are the uml library's own
    table (`uml_keyword_kind`), shared with the PlantUML importer and the lowering.
  - A line's kind comes from its ends and its «keyword»: hollow triangle `inherits` (dashed
    `realizes`), dashed arrow `depends`, or what the keyword names (`includes`, `extends`,
    `imports`, `deploys`, `binds`, …), solid arrows `transition`, `controlflow` or `objectflow` by
    the page. Diamonds and crossed ends are an association's ends, read as relationship ends.
    Lines on a sequence page are messages and keep their own form.
  - A «keyword» is never lost. It leaves the name or label (with its line's font styles), and
    either is the kind, which draws it (`«device»` is `uml.device`, `«include»` is
    `uml.includes`), or stays a classifier, which the kind draws after its own (`«create»`,
    `«instanceOf»`, a second keyword). draw.io's boundary, entity and control icons are classes
    with that classifier.
  - The report notes how many shapes and connectors were read as uml kinds.
    The exporter writes a class's members back as class box rows under a header with its
    «keywords», italic when abstract and underlined when an object, so the import reads it back.
- **BPMN is read as the bpmn library's kinds and facts, and drawn by the kind.** A page is a
  BPMN page when it has one of draw.io's BPMN shapes (`mxgraph.bpmn.*`) other than a start or
  end event, and is neither a UML nor an entity relation page: draw.io's UML activity template borrows BPMN's end event for
  its final node and keeps its partitions. Those shapes become
  their kind wherever they are; on a BPMN page draw.io's pools and lanes (swimlanes), data
  stores, envelopes, annotations and dash-dot groups do too. The mapping follows the BPMN keys
  draw.io writes (`outline`, `symbol`, `taskMarker`, `bpmnShapeType`, `gwType`, the `isLoop*`
  flags, `bpmnTransferType`, `isCollection`, `bpmnConversationType`): each is a kind or a fact.
  - Unlike the UML importer, draw.io's `shape` is dropped: draw.io's BPMN shapes draw their
    notation from those keys, which DiaDraw reads as facts, and the bpmn kind draws the same
    notation from the facts. Keeping draw.io's shape would draw a generic box. The colours stay.
  - A lane's flow nodes are its pool's children and `in` the lane, as BPMN's own importer
    writes them, however draw.io nests them: as on a flowchart page, a swimlane in a swimlane
    on a BPMN page is a lane. On a pinned page a line crosses a lane it does not end in, as it
    crosses a container's outline, instead of going round it.
  - A boundary event drawn inside its activity, or over its edge, sits beside the activity
    (with the activity's parent) and is `on` it, as BPMN's own importer writes it. One that
    sits on no activity stays unattached, and the report lists it.
  - An event sub-process's corner marker is its start event: a child `bpmn.start` with that
    trigger, in the corner, marked `prop "drawio.derived" "1"` (spelled like `drawio.anchor`)
    so the draw.io export leaves it to the corner marker unless a line is drawn to it.
  - draw.io's choreography activity (a stack of participant bands around a task) is one
    element: the bands and the task are not elements, a line drawn to one of them is drawn to
    the activity, the task's label is its name and its markers its facts, and the bands are its
    `party` facts, the white band its `initiator`. A party is the page's pool of that name; one
    drawn only as a band is added as a pool that no view shows, and the report counts them.
  - A data object's `Name [state]` label is its name and its `state` fact.
  - Lines: a dashed line with an oval start is a `messageflow`, one with a data end a
    `dataassociation`, any other dashed one an `association` (`towards` from its arrows; drawn
    with its arrow at the start, it runs the other way), draw.io's `link` a
    `conversationlink`. Any other line from a bpmn kind is a sequence flow, a plain `->`: with
    a mini-diamond start it states `condition` (draw.io has no expression, so its label is the
    condition, and stays the line's label, which layout places and BPMN shows), with a slash
    start `default true`. Those ends are notation, drawn by the kind or the fact and so left out
    of the line's own style (an edit to `towards` or `default` shows), and none of these lines is
    written `<->`.
  - A gateway with a marker BPMN does not define is BPMN's plain diamond, `bpmn.exclusive`
    with `gatewayMarker 0`, and the report lists it; draw.io's plain diamond is the same gateway,
    as BPMN's own importer writes a hidden marker. The report notes how many shapes and
    lines were read as bpmn kinds.
- **Never fail.** Every problem becomes an entry in the report: dropped connectors, unknown
  shapes and unknown style keys (with counts), plus `stats` (pages, shapes, connectors,
  relationships, anchors, hidden, stencils).
- **Corpus:** `corpus/drawio` holds 308 real files (the jgraph/drawio templates, CC BY 4.0, and
  a quarter of jgraph/drawio-diagrams under 100 KB, Apache-2.0); see its README. Every file must
  import without throwing, match the shape and connector counts of the source XML, and render
  every page; three are snapshot-tested.
- **Limits:** stencil graphics are not drawn (icon boxes instead); an edge's `curved`, `rounded`
  and `dashPattern` are not imported (so imported pages keep rendering as they did; a flowchart
  line whose kind is dashed keeps its pattern), and curved edges are drawn straight through
  their bend points, though a relationship styled `curved=1` in DiaDraw is drawn curved and
  exported with it; rotation, gradients, shadows, sketch style, images' pixels
  and rich text other than bold, italic, underline and strike-through (colours, fonts and sizes
  of parts of a label) are kept only in the passthrough copy; edge label offsets are not
  applied (labels sit on the longest segment).
- **A UML frame keeps its tab and body** (`shape=umlFrame`): draw.io's `width` and `height` size
  the name tab, so they become the `tabWidth` and `tabHeight` a folder's tab already uses rather
  than a second pair (principle 2), and `swimlaneFillColor` becomes `bodyFill`, a name in the
  user's words that maps both ways (principle 6). draw.io's `default` body is white, so the
  importer writes `#ffffff`; in DiaDraw `default` means unset for every colour key (principle 3),
  and `bodyFill default` exports as `none`. Without a `width` or `height` the tab still fits the
  name, as before. Once every boxed back-layer item is in, a frame written in the DSL with a
  filled body goes just after the last item that encloses it (a container, group or box, whatever
  order they were written in), and the items it encloses that were before that move to just after
  it (an item with exactly the frame's box counts as enclosing it); every other item keeps its
  place, so a `bodyFill` line moves nothing it does not touch.
  Imported frames keep draw.io's stacking. The keys size the tab only, never past the frame: a
  container frame keeps the room layout gives every container above its children, and measuring
  does not read `tabWidth`, so a wider tab needs a `size` line on a frame without children.
  Connectors from notes are drawn over the back layer, so no filled frame or container hides them.

## PlantUML import

- **One model, a view per diagram.** Each `@start…`/`@end…` block of a file is imported into the
  same model as its own view. Element keys are prefixed per block, so two diagrams in a file do
  not merge their elements.
- **The preprocessor runs, the C4 library does not.** `!define`, `!definelong`, variables,
  `!function`/`!procedure` (defaults, named arguments), `!if`/`!ifdef`, `!include` (local files
  through a resolver), `!includesub` and the common builtins are executed, because real files
  build diagrams with them. C4-PlantUML macros are _not_ expanded: expanding them yields
  stereotyped rectangles and loses the meaning. Instead the C4 parser reads `Person(…)`,
  `Rel_D(…)` and the rest directly, using parameter names generated from a vendored copy of
  C4-PlantUML (MIT, commit recorded in `stdlib/C4-PlantUML/COMMIT`), so `$tags="…"` style named
  arguments land in the right place.
- **Nothing is fetched.** `!include <C4/…>` and the usual C4-PlantUML URLs resolve to the
  vendored copy. Icon libraries (AWS, Azure, GCP, Kubernetes, tupadr3, Office, …) are recognised
  by stdlib name, URL or relative path; their macro calls become elements with `icon` and
  `iconLibrary` properties and `shape image`. Any other remote include is reported as unresolved.
- **Diagram type is detected from content**, like PlantUML: C4 macros, activity syntax (new and
  legacy), state, class, object, use case, deployment and component keywords are scored, and
  sequence wins only when its own constructs dominate (since `actor` or `database` appear in
  several types). Timing, network (`nwdiag`), gantt, JSON, YAML, salt and other block kinds are
  reported as unsupported; mindmap and WBS become trees.
- **UML in the model:** classifiers are elements of kind `class` or `object`, with
  `stereotype`, `uml.attributes` and `uml.methods` properties (one member per line) drawn as
  compartment boxes (now `attribute` and `method` clauses, see
  [Members and references are language](#members-and-references-are-language)). Relationship kinds become arrowheads in the relationship style
  (generalisation hollow triangle, composition filled diamond, aggregation hollow diamond,
  dependency dashed open arrow); multiplicities are `uml.sourceMultiplicity` and
  `uml.targetMultiplicity` properties drawn at the ends (now a `multiplicity` clause). `class A extends B implements C` adds
  the relationships. Packages and namespaces become groups.
- **State and activity diagrams become flow graphs**: start and end dots, decisions, fork and
  join bars (a new `bar` base shape), with composite states as parent elements and partitions,
  swimlanes and groups as groups. Arrow labels, `then (yes)` and `is (no)` become relationship
  labels.
- **Directions become hints.** `-up->`/`-down->` arrows, C4 `Rel_U/D/L/R` and `Lay_*` become
  `pin` hints; `left to right direction` and `LAYOUT_LEFT_RIGHT()` set the view direction;
  `hide`/`remove` of an element leaves it out of the view. Hidden arrows (`-[hidden]->`) become
  pins without a relationship.
- **Styling is counted, not applied**, except C4 `AddElementTag` colours, border and shape,
  which become element styles. `skinparam`, `<style>` blocks, sprites, legends and themes are
  counted in the report (`unknownStyles`).
- **Never fail.** Every line that is not understood is reported with its line number and a
  `construct` name (for example `sequence:arrow`), which the coverage script counts.

## Structurizr import

- **A workspace IR, then one builder.** The DSL parser and the workspace JSON reader both produce
  the same intermediate workspace (elements, relationships, views, styles), and one function
  turns it into a DiaDraw model. Element keys follow Structurizr identifiers (hierarchical
  `a.b.c` keys, flat or hierarchical `!identifiers` for lookups, case-insensitive like
  Structurizr; canonical names such as `Container://S.C` also resolve).
- **The DSL as published, without running code.** Constants and variables, `!include` of files
  and directories, `workspace extends` (DSL or JSON), groups (nested, identified, and `group`
  inside an element), archetypes (named, chained and per-type defaults, for elements and
  relationships), `!element`/`!ref`/`!extend`, `!elements` bulk blocks, `instanceOf`, tags,
  properties, perspectives, url, `!docs`/`!adrs` (kept as properties) and text blocks are
  handled. `!script` and `!plugin` are reported, never run; `!relationships` bulk blocks and
  `-/>` are reported.
- **Nothing is fetched.** Remote `!include`, `workspace extends <url>` and themes are reported as
  unresolved. Local includes go through a resolver supplied by the caller (the CLI reads files
  relative to the including file; the web app has none).
- **Elements map by type**: person → `person`, softwareSystem → `system`, container →
  `container` (or `database` for a cylinder), component → `component`, deployment and
  infrastructure nodes → `system` with `shape cube`, instances → copies of what they instantiate
  with an `instanceOf` property, nested in their node. Instances inherit the relationships of
  what they are instances of within their environment (the DSL's default), marked
  `replicated`. Structurizr shapes map to DiaDraw shapes where one exists.
- **Implied relationships are not stored.** DiaDraw already lifts relationships of hidden
  descendants to their visible ancestors when it resolves a view, which is what Structurizr's
  default implied-relationship strategy produces. `!impliedRelationships false` is therefore not
  honoured: views still show lifted edges.
- **Every view type becomes a view.** systemLandscape and custom views cover the model;
  systemContext, container and component views are scoped to their subject; filtered views
  copy their base view with tag filtering applied; deployment views select their environment.
  `include`/`exclude` expressions cover `*`, identifiers, group identifiers,
  `element.tag==`/`element.type==` and `->x->`.
- **Dynamic views become sequence views.** Structurizr renders dynamic views as collaboration
  diagrams, but DiaDraw's sequence view is the closest view type that keeps the numbered,
  ordered steps: each step is a message, `autonumber` is on, and parallel blocks (or JSON orders
  such as `1.1`) become `par` frames. The relationships stay in the model.
- **Workspace JSON keeps its layout.** Element positions become a `layout fixed` view with
  `pinAt` hints (sizes from the style's width/height or Structurizr's defaults) and relationship
  vertices become `route` hints, unless the view uses automatic layout or the import is run with
  `geometry: 'drop'` (`--geometry drop`). `autoLayout` direction maps to the view direction and
  rank/node separation to spacing.
- **Styles apply by tag**, including the implicit type tags (`Element`, `Person`,
  `Software System`, …), in Structurizr's order: background, colour, stroke, border, opacity,
  font size, shape and icon for elements; colour, thickness, dashed/dotted style, routing and
  opacity for relationships. The raw style is kept as a `structurizr.style` property and every
  unmapped property is counted in the report. Light/dark colour-scheme styles merge with the
  default ones.
- **Never fail.** Anything not understood is reported with its line number and a `construct`
  name; image views, animation steps and themes are reported, not imported.

## Libraries

- **Documents name libraries; hosts resolve them.** `use "name@range" as alias` is part of the
  model (`Model.libraries`), so it prints, round-trips, patches in place and undoes like any
  other edit (`useLibrary`/`unuseLibrary` operations). `shape alias.id` stays a string on the
  element: the model does not depend on a library being present, and an unresolved reference
  draws as the element kind's shape.
- **Offline by construction.** Resolution reads the lockfile, the cache and the built-ins only;
  `@diadraw/library` keeps everything that touches the file system or network in its `./node`
  entry. `lib add` and `lib install` are the only network users, for URLs given to `add` or
  pinned in the lockfile, with sha256 integrity checks. No registry: a library is a folder, a
  `.ddlib` file or a URL, so nothing is published anywhere.
- **One bundle format.** A built library is one JSON object (SVG inline and sanitised, fragments
  inline); `.ddlib` is that JSON gzipped. Integrity hashes cover the canonical JSON, so a
  re-serialised bundle keeps its hash.
- **Semver subset written in-house** (caret, tilde, x-ranges, comparators, hyphen ranges, `||`,
  pre-releases) instead of a dependency: the package must also run in the browser.
- **Composites and fragments.** A composite is drawn, not modelled: one element whose drawing
  places other shapes in a box. A fragment is source text with `${param}` placeholders,
  expanded when inserted, so the document never depends on the fragment afterwards.
- **Licence checks gate shipping.** Libraries are `allowed` (permissive allow-list, or the
  project's own work), `restricted` (allowed licence plus extra terms), `disallowed` or
  `unknown`. Only `allowed` ones become built-in. draw.io's stencils (Apache-2.0 plus a
  restriction on Atlassian products, plus vendor trademark terms) are `restricted`: DiaDraw
  converts them on request (`lib build --drawio`) but does not ship them. (Superseded: they
  now ship as restricted built-ins; see "draw.io stencils as built-in libraries".)
- **Mappings live in libraries.** The PlantUML importer's icon-library recognition (include
  patterns, vendored paths) is read from the built-in `plantuml-*` libraries, and icon macros
  import as `shape <set>.<Macro>` with a `use`. The `c4` library maps the C4-PlantUML macros
  and Structurizr shapes to its shapes for tools; the C4 importers keep emitting C4 kinds
  (`person`, `system`, `container`, …) so imported C4 diagrams keep their box style.
- **Library drawings render as icons**: the drawing at the top of the node, the label
  underneath, sized from the library's width and height (at most 96×64). Base-shape library
  entries draw as that base shape with the label inside.

## draw.io stencils as built-in libraries

- **Shipped, restricted: Andriy's decision (2026-11-03).** All 204 of draw.io's stencil sets
  (9,088 shapes) ship as built-in `drawio-<set>` libraries, although the licence check marks them
  `restricted`: draw.io is Apache-2.0, but its stencils may not be used in, distributed for use
  with, or incorporated into Atlassian products or the Atlassian marketplace without written
  permission, and the vendor sets (AWS, Azure, GCP, Cisco, IBM, …) are subject to the vendors'
  trademark terms. Each manifest carries that text as `licenseNotes`; `assets/NOTICE`
  holds the attribution, the restriction, the vendor note and the Apache-2.0 text;
  `diadraw lib list`, the web palette and the import report say "restricted". DiaDraw itself is
  not an Atlassian product, so it may ship them; anyone building DiaDraw into one must not.
- **Pinned and reproducible.** `tools/gen/drawio_stencils.mjs` regenerates
  `assets/drawio/` from draw.io 32.6.9 (commit `3e707fd2`), checking the SHA-256 of
  `stencils.min.js`; downloading or reading a local checkout gives byte-identical output.
- **Compact and lazy.** Each set is a gzipped bundle (4.31 MB for all sets, the largest
  `drawio-aws4` at 703 KB) plus an 88 KB index of sets and draw.io style names. Nothing is
  loaded up front: hosts install a loader (`setDrawioLoader`: the file system in Node, asset URLs
  in the web app) and `preloadLibraries(model.libraries)` fetches the sets a document uses before
  the synchronous resolver runs. The web app's main chunk grew by 30 KB (6.5 KB gzipped) for the
  URL list, loader and palette; the sets are 205 separate assets, never inlined.
- **Drawn in the cell's colours.** The converter writes placeholder colours (`#fffffe` fill,
  `#000001` stroke, `#374152` glyph fill) and libraries declare them in `colors`; the renderer
  swaps them for the element's fill and stroke, as draw.io applies a cell's style to its
  stencil. Tile icons (AWS `resourceIcon`/`productIcon` with `resIcon`/`prIcon`, Cisco 2019
  `cisco19.rect` with `prIcon`) draw the glyph in the stroke colour on a tile of the fill colour
  (`iconBackground`). Styled elements draw the stencil filling the cell (`aspect=fixed` keeps
  proportions) with the label where the style puts it.
- **The draw.io importer maps stencils to the libraries** (adding the `use`) whenever the index
  is available; `stencils: false` keeps icon boxes. Over the draw.io corpus, 2,638 of 3,583
  stencil shapes now draw with their artwork; the other 945 are shapes draw.io draws in code
  (floor-plan walls and doors, AWS groups, arrows, mock-ups, 3D AWS servers), not stencils.

## BPMN import and export

- **BPMN elements become model elements of the `bpmn` library's kinds, one per BPMN element**
  (`bpmn.usertask`, `bpmn.boundary`, `bpmn.exclusive`, `bpmn.dataobject`, `bpmn.pool`…), and
  what BPMN states as markers and attributes become the kinds' facts: an event's `trigger` (from
  its event definitions; `multiple` or `parallelmultiple` for several) and `interrupting`, an
  activity's `loop` and `compensation`, a call activity's `calls` (the global task it calls), an
  event-based gateway's `instantiate` and `parallel`, data's `collection` and `state`, a pool's
  `multiple`, a choreography's `party`, `initiator` and `loop`. Only a fact that differs
  from its default is written. A fact says what the element is or does, so it survives a change
  of drawing (principle 1); the markers combine (`bpmn.usertask "Pay" loop parallel compensation
true` has no shape-kind of its own), and the editor checks and completes them (principle 4). A
  DI `isMarkerVisible="false"` is presentation, so it is the exclusive gateway's style
  `gatewayMarker false`, not a fact. The importer adds `use "bpmn@^1"`.
- **Containment is nesting**: pools contain their process's lanes and flow nodes, lanes their
  child lanes, sub-processes their contents; a flow node is `in` the innermost lane whose
  `flowNodeRef` lists it (see "A BPMN lane lists its flow nodes"). Boundary events are siblings of their activity, `on`
  it (once the `bpmn.attachedToRef` property), positioned by DI, rather than children (which would make every activity
  with a boundary event a container).
- **Each BPMN diagram plane is a fixed view**: shapes become `pin … at … size`, waypoints become
  `route` hints with exit/entry points relative to the shapes. A collapsed sub-process is a leaf
  (the shape with the + marker) in its parent's diagram and its contents are its own view, as
  bpmn-js does with drill-down planes. Label bounds are not kept: library drawings put labels
  under the shape. Without DI (or with `geometry: 'drop'`) one view is laid out left to right.
- **Round trip through properties.** What DiaDraw has no field or fact for is kept as `bpmn.*`
  properties: the BPMN id; which of its types an element was, only where the kind stands for
  several (`bpmn.element "implicitThrowEvent"` on a `bpmn.throw`); the other standard attributes;
  what a trigger names (`bpmn.timer`, `bpmn.messageRef`, a conditional event's `bpmn.condition`,
  `bpmn.link`); the triggers a `multiple` event combines (`bpmn.triggers`) and its definitions'
  ids (`bpmn.definitionIds`); a multi-instance pool's bounds other than 2..2
  (`bpmn.multiplicity "0..10"`); scripts; vendor attributes (`bpmn.attr.camunda:assignee`) with
  their namespaces (`bpmn.xmlns.camunda`); and extension elements as raw XML. The exporter
  writes all of it back. It reads the type from the kind and the markers from the facts, never
  from a property, so a diagram drawn in DiaDraw needs no `bpmn.*` property and an attribute is
  written once. `bpmn.triggers` and `bpmn.definitionIds` are stop-gaps until a trigger's details
  are facts (the design's later step); without `bpmn.triggers` a `multiple` event is written
  with a message and a signal definition.
- **The keys kinds and facts replaced are errors that show what to write** (principle 9): every
  standard attribute the old importer kept as a property and a kind or fact now says
  (`bpmn.type`, `bpmn.loop`, `bpmn.loopType`, `bpmn.eventDefinitions`, `bpmn.parallelMultiple`,
  `bpmn.isInterrupting`, `bpmn.cancelActivity`, `bpmn.isForCompensation`,
  `bpmn.triggeredByEvent`, `bpmn.instantiate`, `bpmn.eventGatewayType`, `bpmn.isCollection`,
  `bpmn.initiatingParticipantRef`, `bpmn.default`, and on a line `bpmn.isDefault`,
  `bpmn.condition`, `bpmn.associationDirection`), as `bpmn.attachedTo` became an error that
  shows `on`. Lowering names these keys, as it does the retired `uml.*` ones. The list of them,
  and the tables of types, kinds, loop types and event definitions that lowering shares with the
  importer and exporter, live with the built-in libraries (`library/builtin.hpp`), so the importer
  never writes a key lowering rejects: a standard attribute no fact holds on its type (an
  adHocSubProcess's `triggeredByEvent`) is kept as written, as `bpmn.attr.<name>`, like a
  vendor's, and goes back out the same.
- **One rule says which attribute a fact owns** (principle 2): `library::bpmn_fact_attribute`
  takes the BPMN type and the attribute (`isInterrupting` is a start's `interrupting`,
  `cancelActivity` a boundary's), and the importer, the exporter and lowering all use it. So a
  kept `bpmn.attr.<name>` that a fact of the item's bpmn kind says is an error with the fact to
  write, never a second spelling the export reads or drops; on a kind from no library, which has
  no facts, it goes back out as kept. A second rule, `library::bpmn_export_writes`, says which
  attributes the export writes itself on a BPMN type: from a property (an `id`; a pool's
  `processRef`, a call activity's `calledElement`, a data object reference's `dataObjectRef`, a
  message flow's `messageRef`) or from the item (a name, `attachedToRef`, a line's ends, a group's
  `categoryValueRef`). The exporter follows it, writing such a property back out as the
  attribute on the other types (a send task's `messageRef`, once dropped), the importer keeps no
  attribute the export writes from the item, and lowering makes a kept `bpmn.attr.<name>` of one
  an error that shows the property, the name or the label to write (and `bpmn.<name>` of one
  written from the item). A third, `library::bpmn_written_back`, says which attributes of the
  BPMN schema the export writes back out from the import's `bpmn.<name>`: those have that one
  spelling, so their `bpmn.attr.<name>` is an error too, while a vendor's attribute, a retired
  key's, and one the export reads for something else (an event's `messageRef`, `isExecutable`)
  stay kept. A kind from no library gets the type the export gives it
  (`library::bpmn_type_for_generic_kind`: a `group` is a group) for these rules, but no fact
  rule, as it has no facts. The export writes no attribute twice. Data associations write their
  kept attributes like every other line. A `bpmn.element` the kind cannot be, or on a kind from
  no library, warns, since the export writes the kind's own type.
- **What the facts cannot hold is reported**: a choreography participant or initiator the
  diagram does not draw (an element fact names a drawn element).
- **Flows** map to relationships: a sequence flow is a plain `->` with its `condition` and
  `default` facts; message flows are `bpmn.messageflow` (with the drawn `message` it carries),
  associations `bpmn.association` (with `towards` for `associationDirection`), data associations
  `bpmn.dataassociation` (input or output by which end is data) and conversation links
  `bpmn.conversationlink`. The library's notation draws them from the kind and facts. A plain
  `->` across pools is written as a message flow, and between data and an activity as a data
  association, which take no `condition` or `default`. The renderer gained `dashPattern` and a `dash` marker
  for this, horizontal swimlanes (`horizontal=0`: header down the left with the name turned) for
  pools and lanes, and library shapes whose label sits inside (task boxes).
- **Not imported**: associations to flows (a relationship cannot point at a relationship), data
  associations to process properties, DMN and CMMN (not cheap: separate metamodels and
  notations). Choreography activities import as their kinds, with `party` and `initiator`;
  the bands are drawn from those facts.

## Sequence view type

- **Steps live in a scenario, in the model.** `login = scenario "Log in" { … }` holds messages,
  activation, notes, frames with `else` sections, dividers, delays and refs; `view … of login`
  draws them. The steps used to live in the view's `sequence { … }` block, which made a view
  both say what happened and how to draw it, and an interaction could not be drawn twice without
  copying it. Now the scenario says what happens and the view only how it is drawn: the order of
  the lifelines (`include` order, then every element the steps name), `exclude`, and
  `autonumber`. A view of a scenario without `layout` gets `layout sequence`. A scenario no view
  draws gets a view of its own, so a document that tells one is never blank. Messages are not
  model relationships, so a reply (`-->`) inside a scenario needs no relationship back.
- **Its name is an element name.** A scenario shares the elements' namespace, so `view … of login`
  needs no keyword to say which kind of thing `login` is; naming it where an element is expected
  (`include login`, `a -> login`) is an error that says how to draw it. Notes and refs put their
  text first (`note "text" over a b`, `ref "text" over a b`), as view notes do.
- **Deterministic layout** (`sequenceLayout`): columns spaced so message labels fit, every step
  a fixed amount below the last, activation bars nested by depth, frames sized to the
  participants they involve. The geometry carries a `sequence` part that the renderer draws
  (lifelines, frames with their tag and guards, activations, messages styled by kind, notes,
  double-line dividers, delays and ref boxes).

## One C++ core everywhere

- **The TypeScript engine is gone.** Every host runs the C++ core: native shells and the CLI
  directly, JavaScript hosts (the web app, VS Code, the Tauri app) through one WebAssembly module,
  `@diadraw/wasm`. JavaScript keeps only glue: the typed wrapper, Node's file system and LSP
  framing for VS Code, and the apps' UI code.
- **An event-based WebAssembly interface.** Pure work stays as plain calls (`parse`, `print`,
  `importDiagram`, …). Long-lived objects report what happens instead of only returning it: a
  `Session` emits `change` and `libraries`, a `LanguageServer` emits `message`. The events come
  from the core (`dd::editor::Session`'s listener, `dd::lsp::Server`'s send callback), so native
  shells can use the same ones. One listener per object crosses the boundary; the wrapper fans
  out to `on(type, listener)` subscribers.
- **The language server has no transport.** `dd::lsp::Server` takes and sends JSON-RPC messages;
  `diadraw lsp` frames it over stdio, and VS Code runs it inside the WebAssembly module, so the
  extension ships no native binary.
- **Library resolution reads through the host.** `dd::library::DiskLibraries` (lockfile, cache,
  draw.io sets) moved from the native host into the core and reads through a `FileSystem` the
  host provides: `std::filesystem` natively, Node's `fs` from WebAssembly (`setFileSystem`).
  Documents resolve the same libraries in the CLI, the language server and VS Code previews.
- **Parity checks retired with the reference.** Their last results are recorded in
  `src/README.md`. What still guards behaviour: the googletest suites, snapshots of the SVG of
  every sample view in `src/wasm`, the highlighter check against the web editor's tokenizer
  (`parity-highlight.mjs`) and import coverage (`import-coverage.mjs`). The generated tables
  (built-in libraries, C4-PlantUML signatures, draw.io stencil sets) are regenerated by the core
  and came out byte for byte the same.
- **Not carried over:** the remark and rehype plugins of `@diadraw/markdown` (nothing in the
  repository used them; the VS Code preview renders through the core instead), and the
  TypeScript layout adapter for ELK.

## Element kinds from libraries

- **Plugins that add element kinds are libraries.** A manifest's `kinds` declares them, next to
  the shapes they draw with, and they travel the same way: `use`, the lockfile, the cache, the
  built-ins. No second extension mechanism, nothing executable, and the WebAssembly module and
  native hosts resolve them identically. A kind is data (a shape and colours), so code-defined
  kinds (custom layout or rendering) would need a different mechanism; nothing asks for one yet.
- **Library kinds are always qualified (`acme.service`).** It keeps parsing independent of
  library resolution (the parser never needs the libraries to know what a name means), and two
  libraries, or a library and a later built-in, cannot claim the same kind. Unqualified aliases
  for kinds could come later as an opt-in per `use`.
- **The model stores the qualified kind as written.** Like `shape alias.x`, the alias is
  document-local; tools that read the model JSON resolve it through `libraries`.
- **Checking a kind is the host's job.** The parser only checks that the alias is declared;
  whether the library has the kind is reported where libraries are resolved (language server,
  CLI), next to the unknown-shape warning (`library::unknown_references`).
- **Renderer: a `KindResolver` beside the `ShapeResolver`.** Kinds and shapes are separate
  namespaces in a library (`c4.person` may be both), so they resolve separately.
  `LibraryArt` carries both; it converts from a bare `ShapeResolver`, so existing session
  providers keep compiling.

## Styles and themes

- **Blocks restyle the theme, inline styles replace it.** A `style` block changes only the keys
  it sets, so a `container` block that sets `fill` keeps the theme's stroke, text colour and bold
  label. An inline `style "…"` keeps its meaning from draw.io imports: it switches the item to
  draw.io's defaults for what it leaves out. That way imported drawings render as before and a
  block never makes a model element look imported.
- **Specificity, not only order.** `*` < kind < tag < kind and tag, then document order within a
  step, then the inline style; close to CSS, and independent of where a block sits in the file.
- **Themes are built in and named.** `default`, `dark`, `mono` and fourteen more (light ones such as
  `ocean`, `pastel` and `contrast`, dark ones such as `blueprint` and `terminal`); a document picks
  one with `theme`, a view may override it. The theme travels with the resolved view, so every host
  (CLI, WebAssembly, the editor session, native shells) draws it without new render options.
  Documents without `theme` or `style` render byte for byte as before (checked on every corpus
  view). Each built-in has a background of its own, so it reads the same in a light or a dark app,
  and the ones after `mono` keep every label at 4.5:1 contrast or better against what it sits on (a
  test checks it). A library theme that extends a name its library also declares gets the library's
  theme, so a new built-in does not change libraries written before it. A new built-in name takes
  that name from documents, which then have to rename a theme they declared with it, so new ones are
  plain words unlikely to be someone's brand.
- **Values are words, numbers or strings.** `endArrow open`, `strokeWidth 2`, `fill "#438dd5"`;
  colours need quotes because `#` is not a token. `true`/`false` are stored as `1`/`0` so the
  renderer and the draw.io exporter read one form.
- **Themes users declare are data, not code.** `theme brand extends dark { … }` and a library's
  `themes` share one shape (keys plus `style` rules), stored in the model and in
  bundles and turned into a renderer theme only when drawing. Library themes resolve through the
  host, like library shapes, so documents stay offline-safe. Built-in names cannot be redeclared:
  a document that says `theme dark` always means the same thing.
- **Font sizes in a theme change layout.** Hosts measure a view with its theme, so a theme with
  a larger `fontSize` gets larger boxes, not overflowing labels.

## Resizing and bend points in fixed views

- **Bend points only in `layout fixed` views.** Elsewhere routes come from the layout. (Resizing
  now works in every view; see "Size and rotation in every view" below.) A fixed view ignores relative hints, so a drag there always
  writes `pin … at` (as Alt does elsewhere) and keeps the size the pin had.
- **A canvas edit rewrites its hint in place.** A new `replaceHint` operation (its inverse is
  another `replaceHint`) lets a resized or moved node's `pin … at` and a rerouted edge's `route`
  change where they stand, keeping the trailing comment and the subject as written (`pin web`
  in a scoped view, a route by its name or its ends); only the coordinates are reprinted. A drop
  that changes the sort of hint (a `pin … below` becoming an alignment) still removes the old one and appends.
- **The canvas reports all bend points.** A drag sends the edge's inner points with one moved,
  added or removed; the session writes them as `via`, keeps `from` and `to`, and removes a route
  left with nothing in it. The shared C++ canvas and the web canvas implement the same handles,
  so every shell behaves alike.

## More layout algorithms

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

## Size and rotation in every view

- **Per view, as hints.** `size a W, H` and `rotate a D` are view statements (`SizeHint` and
  `RotateHint`), like `pin` and `route`: positions, sizes and routes are geometry, and geometry
  belongs to a view, so the same element can be large in a detail view and small in a context
  view. The canvas writes them; dragging a node never touches them (they do not place it).
- **Auto layouts take a size as given.** `to_layout_graph` uses the `size` instead of the
  measured size, so every engine (layered, tree, grid, radial, force) arranges the view around
  it, and sequence views use it for the participant's head. A container's size still comes from
  its children. In a fixed view a `pin … at … size` wins over a `size`; resizing there keeps
  writing the pin, so a fixed view stays one line per box.
- **A turned node takes the room of its turned shape.** `Geometry.nodes` keeps the unturned box,
  and `Geometry.rotations` holds the turn (degrees clockwise about the box centre, in (-180, 180]).
  Before an auto layout the engine gets the turned shape's bounding box as the node size, and the
  box is centred in the slot afterwards; a `pin … at` on a turned node is moved by as much, so
  the box lands where the pin says. Lines meet the turned outline: `clip_to_outlines` and the
  fixed layout work in the node's own frame, and a fixed route's `from`/`to` turn with the box
  (as draw.io's constraints do).
- **Leaves only.** Containers are not turned (their children would have to turn with them), nor
  are sequence participants; such a `rotate` is reported in `ignored_hints`. Decorations (notes,
  text, boxes) are not turned either.
- **Rendering.** A turned node's `<g class="dd-node">` gets `transform="rotate(D cx cy)"`, so its
  label turns with it, as in draw.io, and the native display lists already apply SVG transforms.
- **Canvas.** The shared C++ canvas resizes in every view (leaves only outside fixed views, since
  layouts size containers) and has a rotate handle off the top-right corner; a turn snaps to
  15° steps within 5°, otherwise whole degrees. Resizing a turned node works in its own frame
  and keeps the opposite corner where it is on screen. Shift keeps the proportions: one factor for
  both sides (the larger the pointer asks for, so the box reaches it), not snapped to the grid,
  since grid steps rarely keep a ratio. The web canvas has the same handles; their geometry is in
  `src/apps/web/src/canvas-geometry.ts`, tested with the C++ canvas's cases, so both write the same.
  It also has the grid, snapping as the native shells do; the setting (shown, step) is kept in the
  browser's storage, as macOS keeps it in user defaults, never in the text. The grid is an SVG
  layer under the drawing, spread over the whole canvas, with the drawing's background moved
  under it.

## Selecting and moving several elements

- **A group move pins every box.** Dragging one of several selected boxes moves them all by the
  grabbed box's offset and writes `pin … at` for each, as one batch (one undo step), whatever the
  layout. Placing a whole group by its neighbours (Option/Alt) has no clear meaning, so a group
  always lands where it is let go. In a fixed view, lines whose two ends both move keep their
  bend points relative to them, and a container without its own `pin … at` is left unpinned when
  all its drawn children move (it wraps them where they land), or pinned at its drawn size when
  some stay.
- **One text pass per kind of change.** `move_operation` plans against the view as it stands:
  rewrites first (they keep every index), then removals last first, then appended hints.
  `update_source` patches each such run against one parse (rewrites of different hints, removals
  in falling order, hints appended to one view as one insertion), so a group move parses the text
  a few times, not once per box. A 1000-box move went from 12 s to under 100 ms (release build),
  whether the boxes were pinned, unpinned or placed by relative hints.
- **A move that rounds to nothing leaves existing pins alone.** A fraction of a unit at a high
  zoom does not rewrite an element's own `pin … at` or a route, so a group that is already pinned
  records no empty undo step; boxes placed by the layout still get their pins.
- **The band takes what it wholly encloses**, nodes by their turned bounds and explicit lines by
  every route point, so pressing inside a container never selects its siblings by accident.
  Shift or Command/Ctrl adds the band to the selection; a click on one of several selected
  boxes, without a drag, selects it alone.
- **Every canvas.** The shared C++ canvas and the web canvas (`src/apps/web/src/canvas.ts`,
  through the WebAssembly session's `move`) select and move several elements alike; WinUI lacks
  Ctrl-A and the scripted test.

## Website and GitHub Pages

- **Starlight on Astro** for the website (`site/`): documentation navigation, search (Pagefind),
  dark mode and code highlighting come with it, and pages are Markdown, like `docs/`.
- **`docs/` stays the one source.** The reference pages are copied from `docs/dsl.md`,
  `docs/diadraw.grammar`, `docs/libraries.md` and `docs/guide/` before every build, with links
  rewritten to the site's pages or to the repository on GitHub; only the getting started,
  tutorial, feedback and contact pages are written for the site.
- **The tutorial is checked by the engine.** Its documents are `.draw` files that the Pages build
  parses (any diagnostic fails it) and renders with the WebAssembly core, and each step opens in
  the app through a share link built at build time, so the tutorial cannot drift from the DSL.
- **One Pages deployment** holds the site at the root and the web app under `app/`, both built
  for the address Pages reports (custom domains included), by `tools/pages/build.mjs` in the
  `pages.yml` workflow; the build fails on any broken local link.
- **The site keeps its own dependencies.** Astro needs Node 22 and the workspaces support Node
  20, so `site/` has its own lockfile and is not an npm workspace.

## Google Drive and OneDrive

- **One dialog for every place a diagram can live.** The web app's browser library and the two
  clouds are tabs of one Storage dialog behind one `StorageLocation` interface; the native apps
  have the same dialog with the cloud tabs (they already keep diagrams in files).
- **The narrowest scopes.** Google's `drive.file` (files DiaDraw created) and OneDrive's
  `Files.ReadWrite.AppFolder` (Apps/DiaDraw): neither needs a security review, and DiaDraw never
  sees other files. Both the web and native apps use the same scopes and folders, so a diagram
  saved in one opens in the others.
- **Browser sign-in without libraries.** A popup and a static `oauth.html` that hands the redirect
  back through `postMessage` and a `BroadcastChannel` (providers' Cross-Origin-Opener-Policy can
  cut the popup off from its opener). Google uses the token flow, since a "Web application"
  client cannot redeem a code without its secret; Microsoft uses the code flow with PKCE as a
  single-page app. Tokens stay in the tab's sessionStorage.
- **Native sign-in in shared C++.** `host/cloud.hpp` follows RFC 8252: the system browser, a
  one-shot listener on 127.0.0.1 and PKCE, then plain REST over the platform's HTTPS client
  (libcurl on macOS and Linux, WinHTTP on Windows), so each shell only adds its dialog. Calls block
  on a background thread and post their result to the UI thread; tokens stay in memory.
- **Client IDs are configuration.** Whoever ships DiaDraw registers it with Google and Microsoft
  and builds the IDs in (`VITE_*` for the web app, CMake cache variables for the native apps); a
  build without them shows the service as not set up.

## Rust bindings

- **Over the C ABI, not the C++ API.** The Rust crates (`bindings/rust`) call `diadraw.h`, which
  grew to ABI 2 for them: parse, check, format, layout, render and import, each mirroring the
  `@diadraw/wasm` function and the CLI command of the same job. A C boundary needs no C++ binding
  generator, keeps exceptions out of Rust, and serves any other C caller too. ABI 2 lives in its
  own library, `diadraw_capi`, because it needs the host and export libraries that themselves
  depend on `diadraw`.
- **Built from source by Cargo.** `diadraw-sys`'s build script runs CMake on the checkout and
  links the static libraries the build lists in `diadraw_capi_libs-<config>.txt`, so it never
  hard-codes the core's dependencies. Release C++ with the release C runtime DLL on Windows,
  since Rust always links that one.
- **JSON for structured values**, in the TypeScript shapes, as the WASM module does; typed Rust
  structs can come later without changing the ABI.
- **One lock around the core.** The core keeps a few caches without locks, so the safe crate
  serializes every call; the core is fast enough that this costs little.

## Node.js bindings

- **Node-API over the C++ core, not the C ABI.** `@diadraw/node` (`bindings/node`) is a
  node-addon-api addon that calls the core and `host/` directly, like the WebAssembly bindings do, so it needs
  nothing added to `diadraw.h`; the C ABI grows for hosts that can only call C. Node-API version
  8 keeps one binary working across Node versions and in worker threads.
- **The same values as `@diadraw/wasm`.** Models, operations, diagnostics and import results
  cross as JSON in the shapes of `@diadraw/wasm`'s types, which the package re-exports, so code
  moves between the browser module and the addon; the addon throws where the module would.
- **Libraries resolve like the CLI's.** The addon works on files, so it goes through
  `host/diagram.hpp`: the lockfile next to the document, the cache, the built-ins and draw.io's
  sets, offline. That layer keeps process-wide state, so calls into it take one lock.
- **Built by cmake-js from the repository root** with tests, the CLI and the apps off, into
  `diadraw-build/node`; the static libraries are built position-independent when the addon is on.
  The package builds from the repository for now; prebuilt binaries come with publishing it.

## draw.io editor for Confluence

- **A second Forge app, not a second macro.** `src/apps/confluence-drawio` is its own app, so a
  site can install the draw.io editor without DiaDraw's WebAssembly core (and the `unsafe-eval`
  script policy it needs), and the DiaDraw app does not have to ask for an external frame.
- **draw.io bundled with the app, in a frame.** The editor is draw.io itself (Apache 2.0),
  unchanged, from the `draw.war` of a pinned release (checked by SHA-256), driven through its
  embed mode's JSON message protocol. Bundling keeps the diagram and the code that edits it on
  Atlassian's servers, with no external frame for administrators to approve; it costs about
  29 MB (zipped) per deploy and moving to new draw.io releases by hand. Leaving out the server
  side, sources, maps, the viewer and other integrations' bundles takes a third off. A build with
  `DRAWIO_URL` loads draw.io from embed.diagrams.net or a self-hosted copy instead. The app says
  "draw.io editor" to describe what it opens and does not use draw.io's logo or name as its own,
  since it is not a JGraph product.
- **One editable SVG stored with the macro.** Save asks draw.io for `xmlsvg`: the drawing with the
  whole `.drawio` file (every page) in its `content` attribute. The page shows that SVG as an
  image without loading draw.io, the editor opens the same SVG again, and the SVG download is a
  file draw.io can open. It is stored in the macro's configuration (deflated and Base64-encoded)
  rather than in Forge storage or an attachment, so it is copied, versioned and exported with the
  page like any other macro and the app needs no scopes. The image is pinned to the page's light
  or dark theme, since draw.io draws default colours with CSS `light-dark()`.

## Values in rendered SVG and the pages' script policy

- **The renderer escapes what a document gives it.** Style values (`fill`, `stroke`,
  `fontColor`, `dashPattern`), theme keys and library kinds' colours are text from documents,
  share links and libraries, and hosts put the SVG into a page as markup. `color()` escapes every
  style colour, and `render_scene` and `line_sample_svg` draw with a copy of the theme whose
  colours and font family are escaped, so no value can end its attribute. Values that are valid
  colours have nothing to escape, so the SVG of ordinary documents is unchanged. Draw.io stencil
  sets, whose drawings become library shapes, get the same escaping.
- **A Content Security Policy as a second line.** The web app (`src/apps/web/src/csp.ts`, put in
  `index.html` by `vite.config.ts`) and the website (`site/scripts/csp.mjs`) carry a policy in a
  `<meta>` tag, since GitHub Pages cannot send headers. Scripts run only from the site's own files
  (and, on the website, the inline scripts the build wrote, by hash); `'wasm-unsafe-eval'` lets
  the core and the site search compile. Inline event handlers never run, so markup that slipped
  into a page could not run script. Styles may be inline, since the app and Starlight use them.
  The web app may reach Google Drive and OneDrive. The desktop app keeps the policy in its Tauri
  configuration (the web build leaves the tag out when `TAURI_ENV_PLATFORM` is set), as Tauri
  adds to it for its own IPC. Astro's own `security.csp` was not used: it does not hash the inline
  scripts Starlight adds.

## DSL consistency fixes that break no file

A review of the DSL's consistency (November 2026) set two guiding principles: separate the model
from its presentation, and one construct for each purpose. Those two and seven more, with their
tests and standing, are in [dsl-principles.md](dsl-principles.md). These changes come first because every
existing file still parses and means the same. Two things draw differently: steps that were
silently dropped are now drawn, and the BPMN and notation kinds that drew as plain boxes now draw
their own shapes (see the last item).

- **Nothing fails silently.** A line that does nothing, or something else than it says, gets a
  warning: a style key one or two letters from a known one (unknown keys still pass through, as
  draw.io's must), a word where a style key takes a number, a style block for a kind nothing has,
  a clause or a view statement written twice, steps in a view with another layout, a participant
  the view excludes, and a scoped view that shows nothing.
- **Syntax errors say what was expected.** The parser's error nodes sit in the tree where the
  statement broke, so lowering reads the statement and the child it stopped at to say what was
  missing, and names the token it found once, quoted whole. One error per line: what follows a
  mistake on its line is a consequence of it. Hints cover the habits of Mermaid, PlantUML, D2,
  Structurizr and CSS users. A block ends at a line that starts a top-level statement, so a
  missing `}` is one message and the next block still parses; no valid file has such a line
  inside a block, except a view's own `theme`.
- **A view of a scenario implies `layout sequence`** (it was once a view's `sequence` block), and
  the lifelines include every participant the steps name, unless the view excludes it. Before, such steps were dropped without a message.
- **`route` names its line as other hints name elements:** by its ends in the view's scope, with
  `#n` for the n-th line between them in declaration order (D2 indexes parallel lines the same
  way), by a relationship's name, or by the quoted id. Canvas edits still write the quoted id;
  writing names there is a later step. A route by its ends follows element renames through the
  source map's references; a reconnect rewrites it to the new id.
- **`true` and `false` in inline styles** read as `1` and `0`, as style blocks read them. The
  one reader, `parse_style_text`, does it, so the inspectors and the parser agree.
- **`include` and `exclude` select as style blocks do:** a kind, `tag "…"`, or both. The model
  keeps selectors as strings (`kind:container tag:legacy`), which no element id can be, so JSON
  and hosts are unchanged. A name that resolves to an element stays an element.
- **Every built-in kind draws its own shape** (the table in docs/dsl.md), so `gateway "Valid?"`
  is a rhombus without `shape`. Before, `event`, `task`, `subprocess`, `gateway`, `data`,
  `annotation`, `pool`, `lane` and `conversation` drew as boxes unless a `shape` or a library said
  otherwise, so such files now draw (and lay out, and export to draw.io) with these shapes. The
  kind list and the base shapes now live once, in the renderer,
  for the parser, the language server, the inspectors and the MCP reference. A `shape` that gives
  a kind whose outline is its meaning (person, decision, start/end/event) another such outline is
  a warning; local kinds, which would let a document define its own, are a separate change.

## A renamed word's old spelling is an error

The consistency review's next steps rename words. The first rename (a theme's node colouring its
label with `fontColor`, where it said `text`) kept the old spelling readable with a warning. Later
renames did not (see "One classifier for tech and the stereotype" and "Relationships have
kinds"), and once a theme's body became style rules, the `node` blocks that held `text` went
too. Before 1.0 a rename replaces the word outright:

- **The old spelling is an error that shows the new one**, in the DSL and in library manifests,
  so a file written before the rename says what to change instead of drawing differently.
- **The printer, the model and model JSON hold only the new spelling.** Nothing downstream reads
  both.

## Kinds carry their notation

The samples used `shape` and inline styles to say what an element is: `process "Paid" shape
rounded` for a state, `process "Pay" shape ellipse` for a use case, a filled circle for an initial
node, `task "Check" shape bpmn.user_task` for a BPMN user task. The review decided that looks move
out of the model, so the kind has to say these things first.

- **Built-in kinds for UML's notation:** `state`, `usecase`, `actor`, `interface`, `initial`,
  `final`, `fork` and `join` each draw their shape. Their colours come from the theme: the
  initial node and the bars are solid in its text colour, so they follow a dark theme where a
  hard-coded fill did not. An interface's label sits under its lollipop by default, as an
  actor's does. The `bar` shape is solid in the element's stroke colour, so `process shape bar`,
  which was drawn in a fixed dark grey, now takes the theme's or its style's stroke.
- **A library shape that names its kind is a kind.** The BPMN library's 145 shapes each say which
  kind they draw, so `bpmn.user_task "Check"` needs no new manifest section, and the BPMN export
  reads the type from the kind as it read it from the shape. Such an element takes the theme's
  colours and the stereotype of the kind the shape names, as `task "Check" shape bpmn.user_task`
  does. Shapes that name no kind stay shapes only, so icon libraries do not flood the kind
  completions; the ones that do are offered with the kinds.
- **A document declares kinds:** `kind phase = process { shape ellipse fill "#fef3c7" }`. The
  model keeps elements under the kind as written; a resolved view draws them as the kind the
  chain comes down to (`kind`), with the declared kinds in `declared_kinds`. Drawing code that
  asks what an element is (a class's compartments, a C4 stereotype, the BPMN type) needs no
  change, and the exporters call the same `apply_declared_kind`.
- **A declared kind's look sits between the theme and the style blocks.** Its keys draw over the
  theme, including a theme's entry for the kind, and the document's style blocks draw over them.
  Style blocks picked the kind as written, so `style process` did not reach a kind based on
  `process`. That changed with "A kind's name is not an id": a kind now picks the kinds built
  on it.
- Nothing warns on `shape` yet: the review orders the warnings after style rules can say what
  `shape` and inline styles say today.

## Style rules can say everything

Before warning on `shape` and inline styles, style blocks have to be able to say what they say.

- **A style block takes `shape`,** a base shape or `alias.shape`, as a `kind` body does. It sits
  between the element's own `shape`, which wins, and its declared kind's. It is applied when a
  view is resolved and by the exporters, before the declared kind, so the drawing code sees one
  `shape` as before.
- **A selector can name one element** by its id, as `include` does. There is no new field: the
  rule's `kind` holds the name, and a rule matches when it is the element's kind as written or its
  id. Lowering records the name as a reference to the element, so renaming the element renames
  the selector, in the editor and through the model operation, while the name is not also a kind
  in use. A name that was both an element and a kind in use styled both, with a warning, until
  "A kind's name is not an id" made the clash an error. For the same reason a rename that undo could not
  reverse is refused: onto the name of a block when no element uses that name as a kind (the
  block would start naming the element), or onto a kind in use while a block names the element
  (the block would stay with the kind). A rule that names an element is more specific than any kind or tag rule, and one that
  also has a tag more still.
- **Pools and lanes are swimlanes by their kind**, with a header across the top. The samples
  wrote `shape swimlane style "horizontal=0"` on each; now `style pool { horizontal 0 }` turns the
  name down the left side for every pool. The side header is not the default because the
  automatic layouts pad a container at the top only.
- `style container { shape cylinder }` used to be ignored, since a block's keys were drawn but
  `shape` was not one of them; it now draws every container as a cylinder.

## One classifier for tech and the stereotype

`tech "…"` and `prop "stereotype" "…"` said the same kind of thing, a short line beside the name,
with different rules: one was drawn under a C4 box's name and nowhere on a class, the other above
a class's name and nowhere else. The review merged them into `classifier`.

- **The word stays, defined in the reference's word list.** In UML a classifier is the element
  type itself; here it is the line UML calls a stereotype and C4 a technology.
- **It repeats, as `tag` does**: `classifier "entity" classifier "Java"`. The model keeps a list,
  `classifiers`, on elements and relationships. A class no longer tells what it is from what it
  is built with, since both are classifiers.
- **The kind's notation draws it, on every kind**: several values share one line,
  `«entity, Java»` above a class's or an object's name, `[React, TypeScript]` under any other
  element's name and a relationship's label, and `Shop [Kubernetes]` on a boundary, where a
  kind's own stereotype (`[queue]`, `[container]`) is the default.
- **No old spelling is kept.** DiaDraw's few users know the DSL changes, so `tech` is an unknown
  clause that suggests `classifier`, `prop "stereotype"` is an ordinary property, and model JSON
  has `classifiers` only. The importers write classifiers: PlantUML stereotypes and C4
  technologies, and Structurizr technologies.
- **The inspectors** have a Classifiers field, comma-separated as Tags is, with the document's
  classifiers to pick from. Changing one classifier rewrites its clause where it is written.

## Relationships have kinds

A line's look came from three fixed spellings, `->`, `-->` and `<->`, and from tag style blocks,
so a UML inheritance, a BPMN message flow and an asynchronous call had no name of their own; a
`-->` meant "dashed" in the model and "reply" in a sequence. The review gave relationships kinds,
as elements have.

- **The kind is written in the arrow**: `a -[uml.inherits]-> b`, `a <-[kind]-> b`. `->>` is the
  built-in `async` kind, drawn dashed. `-->` is left to sequences and is an error in the model,
  which says to write `->>` or `->`; the line is kept, as async, so what names it still finds it.
- **Kinds are declared as element kinds are**: `kind weak = relationship { … }` or
  `kind event = async { … }`, and a library declares its own with their notation under
  `"relationships"` in its manifest. The new `uml` library has `inherits`, `realizes`, `composes`,
  `aggregates`, `depends`, `requires` and `provides`; `bpmn` has `message`, `association` and
  `data_association`.
- **A kind's notation goes over `style relationship` blocks** and under kind and tag blocks, so a
  block for every line leaves an inheritance's triangle alone.
  `style relationship uml.inherits { … }` restyles that kind.
- **No old spelling is kept.** Model JSON has `kind` in place of `line`, and the inspectors pick
  an arrow (`->` or `<->`) and a kind. The importers write kinds: PlantUML's class arrows, BPMN's
  message flows and associations, and Mermaid's dotted links.

## UML and BPMN kinds are their libraries'

The DSL built in thirty kinds, ten of them UML's and nine BPMN's, so a flowchart and a class
diagram shared one flat list of words, and nothing in a file said which notation it used. The
review decided that a small base set stays built in and every other kind is written with its
namespace, each namespace a library the file names with `use`.

- **Eleven kinds stay built in**: `person`, `system`, `container`, `component`, `database`,
  `process`, `decision`, `start`, `end`, `note` and `group`, the words no notation owns. The 17
  built-in themes colour nine kinds by name, and all nine are in this set.
- **UML's ten kinds are the `uml` library's** (`uml.class`, `uml.state`, `uml.initial`, …) and
  **BPMN's nine the `bpmn` library's** (`bpmn.task`, `bpmn.pool`, …). The short names stop
  working; an unknown `class` gets a warning that says which library has it and how to write it.
- **A library's kind carries its notation.** Its manifest entry takes `style` keys as a document's
  `kind` does (the interface's plain name, the final node's ring). What has no style key (a
  class's compartments, the solid activity nodes, the BPMN types) the renderer and the exporters
  draw by the kind's name in its library (`KindArt::notation`), not by the alias the document
  gives it, so `use "uml@^1" as u` with `u.class` draws a class.
- **The samples render as before**, byte for byte; they gained `use` lines and prefixes. The
  importers write the library kinds: BPMN writes `bpmn.user_task "Check"` for a shape that says
  its kind, and PlantUML writes `uml.class`, `uml.actor`, `uml.usecase`, `uml.state` and the
  activity nodes.

## A database and a queue are kinds

The review asked how a C4 database is written: the `database` kind, a tag with a style rule as in
Structurizr, or a local kind based on `container`. It decided on the kind.

- **`database` is the kind, and `queue` is a new built-in one** (drawn as a queue). Twelve kinds
  are built in. The C4 level comes from nesting, so a database inside a system is at the
  container level without being a `container`; the kind says what the element is. A tag with a
  rule would be the notation written out by hand in every file, which the looks decision
  removes.
- **`include container` and `style container { … }` no longer pick a database or a queue.**
  Select them by their own kind.
- **The C4-PlantUML importer writes `ContainerDb`, `SystemDb` and `ComponentDb` as `database`, and
  the `…Queue` macros as `queue`; the Structurizr importer does the same for its cylinder and
  pipe shapes (a bucket, drawn as a cylinder, is a data store too, so it is a `database`), but a
  person or a deployment or infrastructure node keeps its kind and the outline. Plain PlantUML `queue` is a
  `queue`, and a draw.io cylinder on its side comes back as one. The samples, the tutorial and
  the docs write `db = database "Orders DB"`.
- **The themes colour a queue as they colour a database**, so a C4 diagram's queue keeps its
  container look.

## Looks live in style rules

The review decided that an element's look moves out of its declaration: the declaration says
what the element is, and style rules say how it looks. With rules able to say everything
(above), `shape` and inline `style "…"` became errors rather than warnings, since there are no old
files to keep reading.

- **A `shape` or `style "…"` on a hand-written declaration is an error** that names the block to
  write (`style ID { shape X k v … }`), reported once per declaration. A line has no id of its
  own unless it is named, so on an unnamed line the error says to name it first. The look is
  not applied while the error stands, as nothing else in an erroneous statement is: the error is
  there to be fixed in the text.
- **A draw.io import keeps its look inline.** Its items carry `prop "drawio.id"`, and the style
  string is the drawing: round-tripping it through rules would reorder and re-spell draw.io's
  keys and lose what a rule cannot hold. The property is the marker because every draw.io item
  has it and nothing else writes it. Label placement (`labelAt`, `labelOffset`, `align`,
  `verticalAlign`), `anchor` and the other geometry keys are read only from that inline string,
  so they stay draw.io's; `edgeStyle` is read from rules too, so a hand-written line can be
  routed at right angles.
- **A rule can name a line** by its name, as it names an element by its id, and it is the most
  specific rule for that line. A line's name may not be an element's id or a kind's name (see
  "A kind's name is not an id").
- **The editors write rules.** The inspector's Shape and Style fields edit the element's own
  block (the one whose selector is its id and nothing else), creating it on the first change and
  removing it when both are cleared; the Shared styles field no longer lists it. A line's Style
  field does the same for a named line and refuses a style on an unnamed one. A new element from
  the palette with a library shape is an element and its block, in one undoable edit.
- **Renaming or deleting an item takes its block along**, in the model operation (so undo brings
  the block back where it was) and in the text patch. A block whose name is a kind in use stays.
- **The importers write rules** for what they used to write inline (Structurizr, PlantUML,
  Mermaid, BPMN). A styled line gets a name, `source_target`, made unique against the ids in
  use, so that its block can name it. Only an import's whole string is converted: a rule gets the
  keys the importer set and nothing more.
- **Library fragments** write library shapes as kinds (`${review} = ${alias}.user_task "Review
request"`), since a fragment cannot add a top-level block.

## A kind's name is not an id

The DSL consistency review found that one word could mean two things. With an element
`database` beside other databases, `include database` picked the element alone and
`style database` styled the element and every database, with a warning. A kind declared in the
file, a library's alias and the word `relationship` had the same clash, and a line could take an
element's id.

- **No element, line or scenario is named after a kind,** at any level of nesting, since a scoped
  view reads `shop.database` as `database`. A kind's name is a built-in kind, `relationship`,
  `async`, a kind the file declares, a kind an element or a line is written with, and the alias
  of a library the file uses. A library's own kinds need nothing more, because they are always
  written with the alias. Each clash is an error at the name that says the word is a kind and
  the item needs another name. A line named after an element is an error too, where it was a
  warning, so every name in a model belongs to one thing; such a line is read with the id its
  ends give it (`a->b`), so no model holds a line and an element of one id, `style x` and
  `route x` reach the element, and every operation's undo applies. `is_kind_name` holds the rule
  for the editor, which refuses such a rename (and a Kind field that names an element, a line or
  a scenario), and for the importers, which give such an element another id (`queue1`) where
  they used to leave its look out.
- **A kind's name picks that kind and every kind built on it,** in `include`, `exclude` and `style`
  alike: `kind store = container` is reached by `style container`, a library shape that names its
  kind (`bpmn.user_task`, built on `bpmn.task`) by its kind's block, and `kind ping = async` by
  `style relationship async`. Any other name picks the one element, line or scenario that has it.
  `kind_lineage` lists a kind and what it is built on, through the declared kinds and, where a
  caller has the libraries, through them. The earlier choice, that a block picks the kind as written
  only, kept a block's reach from depending on declarations elsewhere; one rule for every selector
  word is worth that.
- **Of two blocks for kinds in one chain, the nearer kind's wins:** `style store` over
  `style container` for a store, whatever their order. Blocks of the same rank keep the later one.
- **Two sample ids changed:** `queue` in the support ticket flow (now `triage`) and `decision` in
  the claim collaboration (now `verdict`). A word added to the built-in kinds later breaks every
  file that uses it as an id, which is one more reason to keep the base set small and add
  notations as libraries.

## Kinds carry the rest of their notation

After the looks moved into style rules, the samples still wrote four things by hand that belong
to a kind's notation: `style bpmn.pool { horizontal 0 }` to turn a pool's name down its side,
`"«include»"` typed as a relationship's label, a `size` line for every lollipop, actor and final
node, and `""` on each initial, final, fork and join node so that its id was not drawn as its
name.

- **A library kind can carry a default size and hide its name.** A manifest kind takes `width`
  and `height` (together) and `hideName`. The `uml` library's interface is 24 × 24, its actor
  48 × 64 and its final node 32 × 32; its initial, final, fork and join nodes hide their names.
  A view's `size` line still wins, and a name that is written is still drawn. A name counts as
  written when it differs from the last part of the id, the DSL's default, so
  `begin = uml.initial "begin"` draws no name either; the printer writes that as
  `begin = uml.initial` anyway.
- **Pools and lanes turn their name down the side through their kind's style,** as a final
  node's ring is drawn: the `bpmn` library's pool and lane have `horizontal 0`, and a style
  block or an element's own `horizontal 1` puts the name back across the top. The layouts now
  leave room on that side, where they used to pad every container at the top only, and the BPMN
  export writes `isHorizontal="true"` unless a style says `horizontal 1`. The BPMN import writes
  `horizontal 1` for a file's horizontal pool, which it used to leave out. The layout asks the
  measure how a container is drawn (`Measure::container`), so it reads the side as the renderer
  does.
- **A relationship's classifiers are drawn with or without a label,** in angle quotes for a kind
  that comes down to a `uml` one, as a class's stereotype is, and in brackets otherwise. Before,
  a classifier was drawn only under a label, so the samples typed `"«include»"` as the label. The
  draw.io export writes the same line under the label.
- The quotes go by the relationship kind's library, read through the document's `use` lines,
  which a resolved view now carries (`ResolvedView::libraries`).

## Two stars bring in a view's neighbours

A container view in Structurizr shows the system's containers and whatever they talk to. A
DiaDraw view of a system showed the containers only, and every sample listed the people and
systems around them by hand (`include * customer payments`), which goes stale as soon as a line
is added.

- **`include **` in `view … of x` adds the scope and its neighbours to `*`.** The scope is drawn
  as an outline round its children. A neighbour is an element outside the scope with a line to
  or from anything inside it, at any depth and in either direction. It is drawn as itself, inside
  an outline of its parent only (one level up), so a container of another system comes in that
  system's outline; a top-level neighbour is a plain box. The scope's parent appears only as
  some neighbour's parent. Lines that would reach only such an outline are not drawn, so the
  outline does not pull in the rest of its system's traffic.
- **`*` does not change.** It is the scope's children, and a view with no `include` reads as
  `*`. The second star means the neighbours, not a deeper level, which the reference's
  "Gotchas for Structurizr users" says next to the other differences.
- **`exclude` removes from whatever the view holds,** the neighbours included, and it is applied
  before the neighbours' parents are added: a parent the view excludes is not added, and one whose
  neighbours are all excluded is not either. `exclude **` is `exclude *`, with a warning.
- **A kind or a tag in `include` or `exclude` that picks nothing is a warning** (principle 4: a
  line that does nothing says so). A kind nobody has was already one; this covers a known kind
  that the view does not hold, and a library kind its built-in library lacks.
- The Structurizr importer keeps writing `include *` and the names, since that is what the
  workspace says.

## A decoration's look is a block

A note, text or box in a view was the last place a hand-written file wrote a look as a string,
`text "Checkout" style "fontSize=18;fontStyle=1"`, after looks left the declarations.

- **A decoration takes its look as a block of style keys,** as a style block does:
  `text "Checkout" { fontSize 18 bold true }`. A decoration is presentation already, so its look
  can sit on it; a long look takes one key to a line, and a decoration with no look stays one
  line. The printer writes the block where it wrote `style "…"`, with `true` and `false` for the
  on-off keys.
- **`style "…"` on a decoration is an error that shows the block,** with fontStyle's bold and
  italic bits as `bold` and `italic`. No importer writes a decoration, so no string has to stay
  for imports, as one does on an imported element.
- **The look of every note at once stays with the theme.** The option not taken was a style rule
  that names the decoration (`style legacy { fill "#fee2e2" }`): each styled decoration would then
  need a name, and that name belongs to one view while the rule belongs to none.
- **The owner chose this spelling** in the consistency review. It serves principle 1 (a
  decoration is presentation, so its look may sit on it), principle 2 (one block form for a look,
  in place of the string) and principle 6 (`bold true` rather than `fontStyle=1`).
- **A decoration's keys are checked against what it draws.** A style block passes unknown keys
  through because draw.io's styles land there; nothing imports a decoration, so a key it does not
  draw (`shape`, `endArrow`, `html`) is a warning and is left out. A `fontStyle` with the bold or
  italic bit warns, since a decoration writes `bold true`, and is read as `bold` and `italic`
  with any other bits kept, so the text still looks as written.
- **On-off keys are `true` and `false` in every block,** which is what the printer writes, so `1`
  and `0` there are a warning that shows the word (principles 2 and 4). An imported item's inline
  `style "…"` keeps draw.io's `1` and `0`.

## A relationship kind's rule starts with `relationship`

`style async { … }` and `style uml.inherits { … }` restyled a relationship kind with the same bare
word an element kind or an element's id takes, so the reader of a style block had to know which
kinds were relationships to tell what a rule reached.

- **A rule for a relationship kind is `style relationship <kind> { … }`.** It reaches the kinds
  built on it, as an element kind's rule does, and it can take a tag
  (`style relationship async tag "legacy"`). The selector says what it styles (principle 3) and a
  relationship's rules all start with the same word (principle 2).
- **The bare spelling is an error that shows the new one.** No old spelling is kept: the files
  are few and the error says what to write.
- **A line's name stays a bare selector** (`style calls { … }`), as an element's id does: a name
  picks one item, and `relationship` before a name that is not a kind is a warning.
- **A library's relationship kind is checked against the library,** as its element kinds are: a
  kind the library does not have is a warning with the closest one, and an element kind after
  `relationship` is a warning too. The core checks the built-in libraries; the command line, the
  language server, MCP and the C interface check a library on disk once it is resolved, with the
  same checks and the bare spelling an error too. The desktop apps show no library warnings yet.
- **No kind, element, line or scenario may be called `tag`,** as none may be called
  `relationship`: both words are keywords in a selector, so no rule could name it. Nor may a
  library's alias, or no rule could name the library's kinds.

## A theme's body is style rules

A theme coloured kinds with `node kind { fill stroke fontColor }`, the lines with `edge` and
`edgeText`, and tagged elements only through `node external`: a second language for what `style`
rules already say, with three keys, one tag and no relationship kinds.

- **A theme's body is its keys and `style` rules,** written as the document's are:
  `style *`, `style person`, `style tag "external"`, `style relationship`,
  `style relationship uml.inherits`, a kind with a tag. One selector language reads the same in a
  theme and in a document (principles 2 and 3), and a theme can now colour a library's kind
  (`style uml.class`), which a `node` name could not. The library manifest's `"nodes"` became
  `"rules"`, objects as model JSON writes a rule, a kind there being built in, the library's own
  (read under its alias) or `dep.kind`.
- **The theme keys are what no rule says:** `background`, `fontFamily`, `fontSize`,
  `smallFontSize`, `boundary`, `boundaryText`, `surface`, `dividerFill` and `labelText`.
- **A theme's rule names kinds and tags, never an element or a line, and sets no `shape`.** A
  theme serves any document and cannot know its ids, and the shape is what the document draws;
  each is an error. A kind nothing has is a warning, as in the document, and the host checks a
  library's kind against the library.
- **The theme is the lowest layer.** An element's look is, from the bottom: the theme's rules,
  its declared kind's look, then the document's rules (`*`, kind, tag, kind and tag, id, id and
  tag). A theme's `fill`, `stroke` and `fontColor` are the element's colours, as the `node` colours
  were, so a person's stick-figure label stays in `labelText` unless the document sets a colour.
- **`style note` in a theme also colours the note decorations,** as `node note` did; there is no
  other place a theme could say it.
- **`node`, `edge` and `edgeText` are errors that show the rule to write** (principle 9, before
  1.0): `node default` is `style *`, `node external` is `style tag "external"`.
- **The inspectors show a theme's rules as the style blocks are shown**, one list with a selector
  and the style editor per rule, in every app, in place of the node colour rows.

## A route names its line

A `route` was written with the line's id in quotes (`route "a->b#2"`), and later also by the
line's name (`route pay`) or its ends (`route a -> b #2`). The printer and the canvas still wrote
the id, so every route in the samples had the quoted form, a second spelling of the same thing.

- **The printer and the canvas write the name, or else the ends:** `route pay` for a named line;
  `route a -> b`, with `#n` when more than one line joins the two ends, for any other. The id
  that a derived id would have is never written: it is the model's, not the reader's
  (principle 2, one spelling; principle 6, the user's words, not an id the model makes up).
- **The id in quotes is an error** that shows the route to write (`route a -> b #3`), as the
  other old spellings are (principle 9 before 1.0.0). The parser still reads it, so the error
  can say what to write.
- **`#n` counts as a route finds its line**: every line from `a` to `b` in declaration order,
  named or not, and a two-way line back from `b`. It differs from a derived id's `#n`, which
  counts only the unnamed lines; the reader never needs that one.
- **Edits keep routes on their lines.** Naming a routed line writes its name into the route;
  clearing a name writes the ends. A patch that cannot place a route falls back to printing the
  document, whose routes the printer writes the same way.
- **Routes by their ends stay right after a canvas edit.** Reconnecting, deleting, or making a
  line one-way or two-way renumbers, in place, the routes by their ends whose `#n` it shifts. A
  route whose ends still find its line keeps them as written: short in a scoped view, and from
  the far end of a two-way line. A route that no longer does (a reconnected line's, or one from
  the far end of a line made one-way) is written as the printer writes it: by the line's name,
  or by its ends from its source. Routes by their ends are found, printed and renumbered through
  an index of the lines, so a file of many routes stays linear to read, print and patch.

## Small consistency fixes

Seven small fixes from the DSL consistency review, each for a principle the language broke in a
corner.

- **A list of names ends with its line** (principle 5): after `include`, `exclude`, `align`,
  `order` and `around`, a name on the next line starts a statement of its own, so a mistyped
  `pinn a below b` is not read as three names. Names written on as if the list went on get an
  error that says so. On its line, the first name after `include` or `exclude` is always a
  name, so an element called `layout` can be listed (principle 3).
- **A note named after an element warns** (principle 4): `note customer "VIP"` is a free note
  named `customer`, and the warning shows `note "VIP" below customer`.
- **A label outside its shape is drawn on the canvas colour** (principle 4): an actor's, a stick
  figure's or an icon's label takes the theme's `labelText`, since a theme's `fontColor` is
  picked for the fill it no longer sits on; the document's `fontColor` still wins.
- **The look-on-declaration error suggests text that parses** (principle 6): the string's
  `key: value` parts are read as well as `key=value`, `true` stays `true`, draw.io's `fillColor`
  and `strokeColor` become `fill` and `stroke`, an on/off key alone (`rounded;`) is on, a base
  shape's name (`ellipse;`, `shape=cylinder`) becomes `shape`, and what DiaDraw does not draw
  (`html`, a draw.io stencil) is left out of the rule it shows, with a note that names it.
- **A note or a ref in the old order gets one error** (principle 4): `note over a b "…"` is read
  whole and the error shows the step to write, not a second error for a name `over`.
- **A built-in library's kind has an outline family of its own** (principle 3): `shape person`
  on a `uml.state` is a warning, as on a `decision`. Libraries on disk are not checked yet: the
  core does not read them, and the host has no such check.

## Members and references are language

A class's members, a line's multiplicities and a boundary event's task were property strings
(`prop "uml.attributes" "a\nb"`, `prop "bpmn.attachedTo" "ship"`) that the core read by name.
They are clauses now: `attribute "…"` and `method "…"`, one member each and repeatable, on any
element; `multiplicity "src" "tgt"` on a line, `""` for a bare end; and `on <element>`, the element
this one is attached to.

- **Why** (principles 1, 2 and 6): a key in a string is invisible to the language. The editor
  could not complete it, check it or follow a rename, and a typo (`uml.atributes`) drew nothing
  without a word. A member written one per clause is a line the inspector and a patch can change
  alone, where a `\n`-joined value was rewritten whole.
- **`on` is a reference**: it resolves as a line's end does, from the innermost scope out and
  declared before or after, and a rename rewrites it. It cannot name the element itself, what it
  contains, or an element attached to it in turn. Removing an element removes what is attached
  to it,
  as it removes what it contains, since a boundary event without its task means nothing.
- **The old keys are errors** that show the clause to write, rather than warnings that keep
  reading them: two spellings of one thing is what principle 1 rules out. The key is dropped.
- **Importers and the export** write and read the clauses: the PlantUML importer's members and
  multiplicities, the BPMN importer's `attachedToRef` as `on`, and the BPMN export's
  `attachedToRef` from `on`.
- **Not done**: `on` draws nothing yet. A boundary event is still placed by its pin; placing it
  on its task's edge from `on` alone is left for later.

## The flowchart library

Flowcharts get a `flowchart` library (`use "flowchart@^1" as fc`) with 27 element kinds and 5 line
kinds, from Ecma-4 (which agrees with ISO R1028), ISO 5807's additions and draw.io's palette.
`process`, `decision`, `start` and `end` stay built in, so existing flowcharts and the themes that
colour them keep working. The library's alias is `fc` in the docs and in the hint: a flowchart kind
written without its library gets a hint with `use "flowchart@^1" as fc` and `fc.tape` (`fc2`, `fc3`…
when the document already has the name, numbered as the apps' Add numbers it), as the docs write it, until a
manifest key can give a library's preferred alias.

- **A library kind can be built on another kind** (principle 2: no new syntax, the manifest's
  `kind` key, which a shape already has). The operations (`fc.merge`, `fc.sort`, …) are built on
  the built-in `process` and the media (`fc.tape`, `fc.document`, …) on the library's own
  `fc.data`, so `style process { … }` and `include fc.data` reach the whole family, and a tape is
  still data. A medium is a kind, not a property of one data kind: the kind already carries its
  outline and its size. As a declared kind does, it also takes the compartments of the kinds it
  is built on (theirs first), and their size and `hideName` when it gives none.
- **Eighteen new base shapes**, each named as the flowchart kind that draws it (principle 3: a
  word is one symbol whether it is a kind or a shape), so `fc.tape` draws `tape` and
  `fc.papertape` draws `papertape`; the one exception is `bracket`, `fc.comment`'s outline, as
  a comment's look is the bracket beside its text. They are outlines anyone can give an element
  with `shape`. The draw.io export writes each as draw.io's nearest flowchart stencil, and the
  importer reads those stencils back as the kinds that draw them (see "A draw.io flowchart imports
  as the flowchart library's kinds"). The loop limit's outline comes with the change that draws a
  loop around its body.
- **By name in the core** (principle 8): a communication link's zig-zag is drawn by its kind's
  notation name (`flowchart.link`), since no line style key says it. It is listed with the other
  exceptions.
- **Not kinds**: connectors (a view draws them), crossings and junctions (routing), the ellipsis
  (a view that leaves steps out), and interpreted or reproduced cards (a classifier on
  `fc.card`). `fc.comment` with `fc.annotates` follows `bpmn.annotation` and its association.
- **A base kind's `shape` rule reaches the family**: `style process { shape hexagon }` reshapes
  the flowchart's operations too, as a rule for `bpmn.task` already reshapes the BPMN shapes
  built on it. A document's declared kind with a `shape` of its own keeps it, since that shape
  is the nearer kind's.

## Kinds declare their compartments

A class's `attribute` and `method` were two fixed clauses on any element, and the core drew a box
of compartments for `uml.class`, `uml.object` and any element that had one. UML has more
compartments than those two: an enumeration's literals, an object's slots, a state's behaviours, a
use case's extension points, a class's template parameters. A kind now declares the compartments
its elements draw, and a line in one is written with the compartment's name: `attribute "id:
UUID"`, `slot "id = 42"`, `behavior "entry / notify()"`.

- **The word is the compartment's name** (principles 1 and 3): `literal "RED"` reads as UML
  writes it, and `attribute` and `method` keep their spelling, so no document changes. One
  generic clause (`compartment literal "RED"`) would add a word every line repeats.
- **Kinds declare them, as data** (principle 8): a library manifest's kind lists
  `compartments`, each a name or `{ name, title?, keepEmpty?, placement: "corner"? }`; a kind
  in a document writes `compartment name` in its body, after those of its base. The renderer
  draws whatever the kind declares, in its order, so a new UML kind needs no code. The DSL
  declares names only for now: a title, an always-shown empty compartment and the corner
  placement are a library's, and a document's kind could say them later as it says its shape.
- **A word the kind lacks is an error, and the line is dropped** (principle 4): with any word
  accepted, `tech "Go"` would draw a stray compartment. The message names the kind's
  compartments, or the clause that was meant (`classifier`). Where the core cannot know the kind
  (a library on disk, an unknown kind) the lines are kept; the apps and `diadraw check` report a
  library kind's stray lines as errors too. A style key written as a line keeps its own error,
  that an element's look goes in a style block.
- **A document's kind draws its compartments in its order**, after its library base's, as a
  library kind's do. Redeclaring a compartment its base has is a warning.
- **The model stores compartments in the order first written**, each `{ name, lines }`; the
  inspector edits them all in one field, a line each, its word first (`attribute + id: UUID`).
- **Reserved names**: a compartment cannot be called after another clause, an end's fact, a word
  that starts a statement (`group`, `use`, `model`, `view`, `theme`, `kind`), `compartment` or an element style
  key, since its word would read as that clause, as that statement on a line of its own, or as a
  look written on the declaration. One predicate, `is_compartment_name`, holds them all.
- **The uml library's classifiers say which compartments always show**: a class, a data type, a
  signal and a stereotype keep an empty attribute compartment, an enumeration its literals and an
  object its slots (`keepEmpty`), where the core had listed those kinds by name.
- **Importers write the compartments a kind has**, read from the manifest: a classifier's
  attributes (values, slots) go in the kind's first compartment not drawn at its corner, and its
  operations in `method` when it has one, else with them. So the PlantUML and draw.io importers
  put an enumeration's values in `literal` and an object's in `slot`; members of a kind with no
  compartments (a `«device»` class in PlantUML) are dropped with a note. The draw.io export
  writes those two compartments back as a class box's rows, for a kind that always draws its box
  (`keepEmpty`) or whose first compartment is `attribute`.
- **Not done**: draw.io's class box has two sections, so the export leaves out a kind's other
  compartments (an enumeration's attributes, a class's template parameters, a state's
  behaviours, a document kind's own).

## The uml library covers UML's notation

The uml library grew from classes, use cases and a few state and activity nodes to 55 element
kinds and 25 relationship kinds: classifiers (data type, enumeration, signal, component, part,
collaboration), packages, models and profiles, comments and constraints, deployment (node,
device, execution environment, artifact, deployment specification), every state machine
pseudostate, and the activity nodes, pins and regions. Each draws its UML notation in the shared
renderer, so every platform draws it.

- **No new syntax** (principle 2): a kind is `uml.<kind>`, as before. What UML spells as a
  keyword is a kind when UML gives it a notation or a meaning of its own (`uml.enumeration`,
  `-[uml.includes]->`), and a classifier otherwise.
- **One spelling** (principles 2 and 9): `uml.class … classifier "enumeration"` and
  `-[uml.depends]-> … classifier "include"` still draw, but warn and show the kind to write, as
  does any classifier that is a uml kind's keyword (`uml.node … classifier "device"`) or repeats
  its own, and a kind declared on a uml kind is checked as that kind (the warning says to declare
  it on the other one). The corpus and the PlantUML importer write the kinds (`enum`,
  `<<dataType>>` on a plain class, `..> : <<include>>` and the plural `<<includes>>`).
- **A keyword is the kind's `stereotype`** in the library manifest (`«device»`), drawn over the
  name with the element's classifiers after it (`«device, iOS»`); a line's keyword comes from
  its notation (`«include»`) with its classifiers after it as well.
- **The ids keep the spellings of the approved vocabulary** (`shallowhistory`,
  `executionenvironment`), which the draw.io importer maps to.
- **A person's label position from a style block** still does not change it from a stick figure
  with its name underneath, as on `main`: layout measures the figure without the style blocks,
  so render decides it the same way. Other shapes now take a label position from style blocks
  and kinds too. Giving layout the style blocks' look is a change of its own.
- **An activity partition** is a swimlane whose kind sets `verticalAlign top`, so an empty one
  has its name in its header (a classifier line goes over the name, so with one the name sits lower);
  lanes and pools draw as before.
- **Left out**: an edge connector, which is how a view draws a line across pages rather than a
  model element; named compartments, which are their own change. Relationship ends and ports
  have their own entries below. Pins, entry and exit points and expansion nodes are free-standing
  shapes for now, not kinds built on `port`: the port check follows a built-in library's kind to
  its base only through the library's shapes, which `uml` has none of, so a pin built on `port`
  would still not be a port. Making them ports, and giving a port the circle and strip outlines
  the points and nodes need, is the next step.
- **By name in the core** (principle 8): the marks, outlines and containers are drawn by the
  kind's notation name, since a manifest cannot say them yet. They are listed with the other
  exceptions.

## A line says what it means at each end

A line's ends had one fact each, the text of `multiplicity "src" "tgt"`. UML gives an association
end more: a role, a multiplicity, navigability, aggregation, the ownership dot and qualifiers
(the "Semantic UML model" design, construct 7). They are clauses now, one per end:
`source "order" multiplicity "1" composite qualifier "id: UUID"` and
`target "lines" multiplicity "1..*" navigable`, each fact a word, on the keyword's line.

- **Why** (principles 1 and 2): composition, aggregation and navigability are facts of the end,
  not of the line's look. As `startArrow diamond` in a kind's style they could not be read by an
  exporter or set from the inspector, and nothing told a composition from a line someone drew a
  diamond on. One clause for an end replaces `multiplicity`, which said one of its facts.
- **The end's words are the reader's** (principle 6): `composite` and `shared` go on the whole's
  end, where the diamond is drawn, though UML's metamodel keeps aggregation on the other end's
  property. An importer or exporter for a UML tool translates.
- **`uml.composes` and `uml.aggregates` stay** (principle 7) as associations with a preset
  source end. The library's manifest says so (`ends`), the model keeps only what the line writes,
  and the renderer and the draw.io export read the kind's ends under the line's. The new
  `uml.associates` is the plain association.
- **An end's symbol is drawn as a kind's notation is** (principle 1): the diamond, arrowhead or
  cross goes over the kind's look and the theme, under the style blocks that name the line. The
  fact says what the end means; how it is drawn stays a style's to change, so
  `style pay { startArrow none }` still works.
- **`not navigable`** (principle 2): an end's navigability has three states, unsaid (the line's
  look decides), navigable and not, and UML draws the third with a cross of its own.
  `navigable true|false` would need a third spelling for unsaid; `not` is UML's own word and takes
  nothing else, so it does not open a negation for every fact.
- **An end ends with its line** (principle 5): a fact on the next line is not swallowed by the end
  above; it is a clause or a statement of its own. `source` and `target` stay names where a name
  is written (`source = queue`), as `attribute` and `on` do.
- **The old `multiplicity "src" "tgt"` is an error** that shows the ends to write (principle 9,
  before 1.0.0). Its values are still read, so the drawing stays until the file is fixed.
- **The draw.io importer** reads a diamond, a cross, or a multiplicity in a label at an end of a
  line with no arrowhead but an open one, as a `uml.associates` with those ends, and its role from
  the other label there. A line with none of them keeps its end labels in its label, as before,
  so a flowchart's "yes", or its numbered steps, stay labels. An association's arrowheads are its
  ends, so it is never made two-way. The arrowheads its ends read leave the line's own style; one
  no end reads stays there, draw.io's default classic end written out, so it is still drawn. The
  draw.io export writes the arrowheads of a line with a kind or ends from its kind, ends and rules
  over an imported line's draw.io style (principle 4): an end edited after an import draws, and
  exports, as it reads, and where the line's own style still sets an arrowhead or fill over the
  end, lowering warns. The PlantUML importer reads `*--`, `o--`, `x--`, and `-->` or `--` between
  class boxes (classes, objects, data types, enumerations, signals and stereotypes), the same way,
  so both write one form.
- **A line that contradicts its kind's preset** gets a warning when the kind is a built-in
  library's, which lowering can read. A library on disk is resolved by the host, so its kinds'
  presets still apply when drawing but get no such warning yet.
- **Not done**: a declared kind presets no ends of its own (`kind owns = uml.associates
{ source composite }`); only a library's kind can. The inspector has fields for an end's role
  and multiplicity; its other facts are edited in the text. A library relationship kind has no
  base, so `style relationship uml.associates` does not reach `uml.composes`.

## A port is a child of kind `port`

A port was a clause of its own, `port http north` in an element's body, stored beside the
element's children in `Element::ports` with an `Endpoint::port` to reach it. It is a child element
now, of the built-in kind `port`: `http = port` in the body, `a.http` as a line's end as before, and
its side a style key, `style a.http { side north }`.

- **Why** (principles 2, 3 and 6): a port is something a diagram has, with a name, a label, tags,
  a style and its own lines, which is what an element is. As a clause it could carry none of that,
  needed a second path through every reference, rename, patch and importer, and a UML port could
  not be a kind built on it. A child is declared, renamed, styled and removed as every other.
- **Its side is presentation**, so it is a style key rather than a word in the declaration. Without
  one a port goes to the side its first line arrives from. A `pin … at` (a drag on the canvas)
  slides it along its `side`, or without one moves it to the nearest side, so the two never
  disagree. A `side` on something that is not a port is a warning.
- **A port sits on its owner's edge and holds nothing.** A top-level port and a port with
  children are errors, in the language and in the model's operations. An owner with ports is not
  drawn as a container because of them, and a view that draws the owner draws its ports, unless
  it excludes them. A port is never drawn without its owner: a view that names one, or reaches
  one as a neighbour, draws the owner with it, and one whose owner is excluded is left out. A
  sequence has a lifeline only for a port a step names.
- **The old clause is an error** that shows the child and the style rule to write, as the member
  keys were (principle 2 rules out two spellings, and principle 9 allows an error before 1.0.0, which
  is honest here since the port and its lines are gone). The file still opens, without the port.
- **Layout** places ports after the engines (`place_ports`): it spreads them on each side, ends
  their lines at the port's outer edge, and reroutes a line that would cross the owner to get
  there. The port's name is drawn outside, beside it, away from where its line turns. These
  names are not yet checked against line labels.
- **Importers**: PlantUML's `port`, `portin` and `portout` in a component become children of kind
  `port`. `port`, `north`, `south`, `east` and `west` are no longer keywords.

## A line can be named where an element is

A UML association class belongs to its association, and a note can be about a line, not about the
classes it joins. So a line declared with a name can be one end of another line, and what an
element's `on` names.

- **The model** gives an endpoint a `relationship` instead of an element, and an element an
  `on_relationship` beside `on`; never both. A line cannot end on itself or on a line that ends on
  it, which the operations refuse as they refuse any bad end.
- **Why** (principles 2 and 3): what the reader means, "this class is the association", "this
  note is about that line", is said by naming the line, not by drawing a box near it.
- **Only a named line can be named** (`enrol = a -> b`): a derived id such as `a->b` is not a name
  a reader wrote, and changes when the line is reconnected (principles 5 and 6). The operations
  refuse an end or an `on` that names a line without a name, and refuse taking the name off a line
  that something names, so the text can always write what the model holds. An element's name wins
  over a line's, so adding the feature changes no file that worked before (principle 5: an edit
  elsewhere never changes what a name means).
- **`on` for what sits on a line, `->` for a line to it**: a note about a line or an association
  class is `on` the line and drawn as UML's dashed anchor; a line that ends on a line (a
  dependency on an association) is a line of its own, with its arrowhead. The draw.io importer
  tells them apart by the edge: dashed, arrowless and unlabelled is an anchor.
- **Removing a line removes the lines on it** and takes elements off it, as removing an element
  removes the lines that touch it; undo restores them, lines after the lines they end on. An
  element on a line is not removed with it, unlike one `on` an element: a boundary event has no
  meaning without its task, but a class or a note keeps its members and text, which removing a line
  by a click should not take. The text patch writes these as steps (take each element off, remove
  the lines on the line, then the line), so the rest of the file stays as it was.
- **Drawing**: a line on a line is routed after the layout, to the middle of the line it ends on,
  and an association class gets a dashed link from its edge to that middle, kept as
  `Geometry.attachments` so the SVG, the canvas and the exports draw the same thing. A layout
  engine places the class like any element; it does not yet sit it beside its line.
- **draw.io** keeps both as edges, as its own UML shapes draw them: a dashed, arrowless,
  unlabelled edge from a shape to an edge becomes `on`, and any other edge whose end is an edge a
  line on that line.
- **The editor** completes a line's name where an end or an `on` writes it, and the language
  server renames, finds and describes it there. The apps' own text editors rename a line through
  its inspector's Name field, as they always have; the inspector's `on` field takes a line's name
  on every platform.

## Belonging to a group is `in`, and a swimlane group is a lane

UML has groups that cut across the tree of elements: an activity's partitions, an interruptible
region, a generalization set. An action belongs to its partition and to its region at once, and
an activity's partitions can run in two dimensions. Nesting cannot say that, since an element has
one parent. `in finance europe` on an element or a line names the groups it belongs to, and the
element stays where it is declared.

- **Why a clause and not nesting** (principles 1 and 2): the tree is where an element is declared
  and what its id is; `in` is what it belongs to besides. `group "Build" { … }` stays what it was,
  a way to group declarations, and is not used for this: it nests, and it gives one group each.
- **A reference, as `on` is**: it resolves from the innermost scope out, declared before or
  after, and a rename rewrites it. Unlike `on`, it names elements only, never a line, and never a
  port, which holds nothing; a port is in no group either (its owner can be). It cannot name the
  element itself, what contains it or what it contains. On a line it is printed on the head,
  above the `source` and `target` lines, since it is about the whole line. Removing a group takes
  it off its members rather than removing them: a partition's actions still mean something
  without it.
- **The text reads back** (principles 4 and 5): after the first group, another clause's word or
  an end's fact (`tag`, `source`, `shared`) ends the list, as everywhere else in a declaration. So
  a top-level group named like that is written first. A nested one has a longer path with a `.`,
  which no clause goes on with, so after the first group the printer writes it by the shortest
  such path that reads back to it there (`g.source` from `p`), a rename by its full id, and it
  keeps its place. When an element in the member's scope takes every such path (`p.s.p.source`
  hides `p.source`), the model refuses the group after the first one and says to write it first:
  only one group can be first, so it is not moved there silently. Beside a top-level group named
  like a clause, which takes the first place, such a group cannot be written at all, and the model
  says to rename one of them. An edit elsewhere that would make an element's text read another
  group or another `on` (a rename or an added element that hides it) is refused when the text is
  written, rather than the text and the model silently disagreeing. A line needs no such check: a
  line the patch cannot keep is reprinted at the top level, where its groups are written by their
  full ids and read back. Only a message end reads `lost` and `found` as keywords (and `new`
  before a name), so an `in` list and `on` write such a name bare. When no name at all reads back
  to a group from the member's scope, the model refuses it in any place and says to rename it or
  what takes its name; an `on` the text could no longer write is refused when the text is
  written, the same way. The model refuses two top-level groups named like that, of which only
  one could be written, and a rename that would put a top-level one after the first group, which
  the text could not keep without rewriting the clause. The model keeps a top-level such
  group first, where the text writes it, so the model agrees with the text; undo keeps that order,
  so it may differ from the order a JSON model gave. Writing such a group second is an error that
  says to write it first when an element has that name; otherwise the clause's own message
  stands.
- **The group's shape decides how it is drawn**, not a new keyword: in a `layered` view a group
  drawn as `swimlane` is a lane, any other is a box around its members. So `kind partition = group
{ shape swimlane }` makes partitions lanes, and the uml library's kinds can say the same.
- **Lanes in the layered engine**: lanes sharing a member cross, and the lanes are 2-coloured: one
  colour runs across the flow (each lane a band of positions), the other along it (each lane a band
  of layers, kept apart by separator nodes in the layering). A lane's band is shifted whole, so
  the order the crossing minimisation found stays inside each lane. Lanes that cannot be
  2-coloured (three lanes that each share a member with the other two) cannot all be lanes: of
  two crossing lanes of one colour, the one declared later is drawn as a box round its members.
  The rule depends on the order the groups are declared, never on how a member lists them, and
  every member still sits inside each of its groups (principles 4 and 5).
- **Scenario steps**: a sequence diagram's remaining constructs are steps of the scenario, each a
  keyword of its own: `destroy`, `-> new`, `lost` and `found`, `[` and `]` gates, `coregion`,
  `continuation`, `invariant`, `time`, `duration`, `sent before got`, and the `seq`, `strict`,
  `neg`, `assert`, `ignore` and `consider` frames. Constraints name messages, so a message can be
  named (`sent = a -> b`); a name not found in the scenario, or an element's or a scenario's
  name, is an error.
  - **Why keywords of their own** (principle 2): each is a construct UML gives its own meaning,
    and none had a way to be written. `coregion` is not `par`: `par` frees whole messages on every
    lifeline they touch, and a coregion frees only the events on its one lifeline, so in
    `coregion over b { a -> b "1"  a -> b "2" }` a's sends keep their order, which `par` cannot
    say.
  - **A general ordering is `sent before got`**, not `order sent before got` as the proposal
    sketched: `order a b` is a view's placement hint, and one word for an order in space and one
    in time is what principle 3 rules out.
  - **`seq` beside `group`**: `group` is PlantUML's unlabelled frame with no operator; `seq` is
    UML's weak sequencing operator, which says the default out loud. Both stay, for import and
    for what a reader of a UML diagram expects; the owner is asked to confirm this in the pull
    request.
  - **Steps are checked in the order they are written** (principle 4), a frame's branches
    included: a step on a participant before `new` creates it or after `destroy`, a second
    `destroy`, a coregion message off its lifeline, and an `else` on `neg`, `assert`, `ignore` or
    `consider` are each an error, since each would otherwise draw something other than what was
    written. The model operations refuse the same, so what the canvas or a tool adds always
    prints and reads back.
  - **A message is not named after a word that starts a step** (principle 3): `activate before
got` would otherwise read as an activation or as an ordering, by which way the parser tries
    first. The words that start a step are reserved as message names, so each line has one
    reading, and an element cannot take a message's name in its scope either, since a
    constraint naming the message would read as the element.
  - **A step that ends in a single name has it on the line of the word before it** (principle
    5), as `new` does: `activate`, `deactivate`, `destroy`, `time … at`, `duration … from … to`
    and `sent before` with nothing after them are a syntax error, rather than taking the first
    word of the next line as the name and reporting a wrong message there. The error is placed
    where the name is missing, at the start of the next line, as every missing piece is. The
    steps that end in a list of participants (`note … over`, `ref … over`, `continuation`,
    `invariant`, `coregion over`) are not covered yet and are left for a follow-up.
  - **The PlantUML importer** writes `create`, `destroy`, `[-> a`, `a ->]`, `-> a` and `a ->` as
    `new`, `destroy`, gates, and found and lost messages, instead of the activation and
    self-message it wrote before. A step the language would refuse, such as a message after
    `destroy`, is dropped with a warning.

## Connectors are drawn by the view

A flowchart connector (Ecma-4's circle, draw.io's on-page and off-page references) is a way of
drawing a line, not a step: `connector "A" err -> read` in a view draws that line as a pair of
circles labelled A, and a line to a step the view leaves out as an off-page pentagon at the end
it shows.

- **Why** (principle 1): the flow from `err` to `read` is one fact. An `fc.connector` kind would
  have cut it in two in the model, so a view that shows both ends could not draw the line whole,
  and every other view would inherit the cut. As a view hint the model keeps one line and each
  view decides how to draw it.
- **One statement for both shapes** (principle 2): whether the view shows both ends or one is a
  fact about the view, so one `connector` draws a pair or an off-page connector as the view's
  members decide, rather than two statements that must agree with `include` and `exclude`.
- **The label is required**: it is what ties a pair together, and a generated one would shift
  when another connector is added (principle 5).
- **The line is named as a route names it** (by its name, or its ends and `#n`), and the patcher
  keeps a connector in step with its line as it does a route: removed with it, rewritten when it
  is renamed or reconnected.
- **Not done**: off-page connectors are opt-in, one statement per line. Drawing them for every
  line that leaves a view is left. The draw.io importer joins same-labelled references into one
  line with a `connector` (see the importer's section below).
- **With line ends, ports and lines on lines**: each short line draws the end it touches (its role,
  multiplicity, qualifiers and marks) and none of the other's, so a diamond is never drawn at a
  connector (principle 1: the line's meaning stays at its elements). That holds for marks from a
  style or the kind too. Only the direction shows at a connector: a part repeats the arrowhead the
  line has at the other end (a classic, open or filled block one, the same test in the SVG and the
  draw.io export), so an off-page connector still says which way the line goes, both ways for `<->`.
  A hollow triangle is UML's generalization, a mark of its own, and is not repeated. The test is by
  shape, so a kind that draws its direction as some other mark (BPMN's `message` and its hollow
  head, an `async` half arrowhead) is not repeated either; a kind saying which of its ends is a
  direction is left for later. An automatic layout puts connectors in their end's container and
  lanes; a fixed one leaves those as drawn. A line to a port leaves from the port. A line or a link
  `on` a line drawn as connectors ends on its short line at the source, in the SVG and the draw.io
  export alike. A connector on a line that ends on a line has no end to stand at: the view draws the
  line whole and says so (principle 4).

## A flowchart's loop and predefined process own their children

Ecma-4 and ISO 5807 draw a loop as two loop-limit symbols that share a name, and a predefined
process as a box with bars whose steps are charted elsewhere. In the model both are ownership: a
`fc.loop` element whose children are its body, and a `fc.predefined` element whose children are
its definition. The pair of limits can then never mismatch, and a call can never drift from what
it calls. ("Semantic flowchart model for DiaDraw", decisions 4 and 5.)

- **A loop is drawn by its shape, `looplimit`.** The base shape is the limit, a box with its top
  corners cut. An element of that shape with children is drawn round them as the loop: the begin
  limit above them and the end limit, flipped, below, each with the loop's name, and the layout
  leaves room for both. The flow lines from the begin limit into the body and from the body to
  the end limit are drawn too, to each child no line inside the loop enters or leaves: they are
  what ownership already says, so writing them as relationships would say it twice. Lines into
  the loop reach its begin limit and lines out of it leave from its end limit, since they reach
  the loop's box. draw.io gets the loop as draw.io users draw one: an unpainted group with a
  loop limit at its top and a flipped one at its bottom, and the lines go into and out of those.
- **A kind can be closed** (`closed: true` in a library's manifest; principle 8: any library can
  say it). A closed element's children are its definition: a view of everything leaves them out,
  `*` and the kind and tag selectors alike, so the main chart draws the element as itself and the
  lines into its definition reach it; `view … of` the element draws the definition, and a view
  that names a step shows it. Without this, `view main { include * }` would draw every subroutine
  open inside its call. A kind built on a closed kind is closed. A kind or tag selector that picks
  only elements inside a closed one is idle and gets the usual warning (principle 4).
- **What would go unseen gets a warning** (principle 4): a closed element with children that no
  view draws inside (neither `view … of` it nor a view that names a step in it), whose definition would then be drawn nowhere, and a line between a loop
  and a step inside it, which says again the flow the loop draws already (and would be drawn
  beside it). The line still counts, so a step it reaches gets no second flow line from the limit.
- **Lines into and out of a loop land on its limits**, on the top and the bottom, from whatever
  side the layout brings them: the loop's box is not painted. The layout gives a loop two ports,
  its begin limit on the north side and its end limit on the south, and its lines go to them, so
  every engine routes them once, round the loop and the other shapes, as it routes any line on a
  port: a loop-back from a decision below goes up beside the loop and comes into the begin limit
  from above. One function, `route_line`, routes every line an engine does not route itself (the
  layered fallback, placement, a fixed layout and the reroute after a pin), so each goes round the
  loop the same way; a fixed layout draws a loop's lines orthogonal, where it draws others
  straight. Lines that share a limit spread over its narrowest width, so each lands on it. Where shapes stand so close that a stub of a line held to a side (a port's) falls in another shape's margin, the router also tries narrower margins, each at a bend's cost, rather than going round far away or through them; every other line keeps the full margin, so diagrams without such lines route as before.
- **Not done**: a document with no view of its own gets no view of a closed element's
  definition, as it gets one for each scenario (the warning says what to add); a document cannot
  yet declare a closed kind of its own, only inherit one (a kind built on `fc.predefined`); the
  warning about a line between a loop and its body knows a loop by its built-in library kind, not
  an element given `shape looplimit` or a kind on disk drawn as one, which lowering cannot see;
  a loop limit the draw.io importer cannot pair (see the importer's section below) is read as
  `looplimit`, so an end limit (`flipV=1`) on its own is drawn with its top corners cut; and
  lines that share a limit outside the
  layered engine's own routing come in at its middle together, as lines routed round shapes may
  run together anywhere.

## A draw.io flowchart imports as the flowchart library's kinds

The design in "Semantic flowchart model for DiaDraw" (December 2026) gave Ecma-4's and ISO 5807's
flowchart symbols a `flowchart` library of 27 element kinds and 5 line kinds ("The flowchart
library" above). A draw.io flowchart
came in as `process` with a `shape` on every symbol, so the import kept the drawing and lost what
each symbol says. Reading the symbol as its kind puts the meaning in the model and leaves the look
to the presentation (principle 1), in the flowchart's own words, not draw.io's stencil names
(principle 6).

- **A symbol from draw.io's Flowchart palette is a kind.** The palette's symbols map to the
  library's kinds (`data` → `fc.data`, `sequential_data` → `fc.tape`, `multi-document` →
  `fc.documents`, `delay` → `fc.delay`, the annotations → `fc.comment`, …), and the import writes
  `use "flowchart@^1" as fc` (`fc2` when the drawing already has an element called `fc`). A library
  kind draws its own symbol, so the element gets no `shape` and none of the shape's style keys;
  draw.io's style stays in `drawio.style` for the export. The palette's connectors, loop limits,
  logic junctions and block arrow are not mapped here (below).
- **The four flowchart words stay built in.** Process and decision symbols are `process` and
  `decision`, and keep draw.io's shape as their look. A terminator is `start` when flow lines only
  leave it, `end` when they only arrive at it (a comment's line is no flow), and otherwise its
  English label says (`End`, `Stop`, …), the palette's language.
- **Generic shapes are read only on a flowchart page.** The palette also draws with draw.io's
  plain shapes (a parallelogram for data, `shape=process` for a predefined process, a hexagon, a
  card, a tape, an upside-down trapezoid). They mean a flowchart symbol only on a page that has a
  shape no other palette draws, or a decision diamond beside a parallelogram, a predefined process
  or a hexagon, and that is neither a UML nor an entity relation page. Of the 304 files in the
  draw.io corpus, 5 change, 4 of them flowchart templates.
- **Lines:** a line between a comment and any other element is `fc.annotates` and runs from the
  comment, whichever way it was drawn; a double arrowhead is `fc.transport`; and a dashed flow with
  an arrowhead between two steps (Ecma-4's "beyond the time scale") is `fc.deferred`. A plain flow
  line, and a line between two comments, keeps no kind.
- **Drawn as draw.io drew it**: a kind's own look (`fc.annotates` dashed without arrowheads,
  `fc.deferred` dotted, `fc.comment`'s label to the left) would redraw a symbol or a line that
  draw.io drew otherwise. Where a kind's look sets a key, the import writes what draw.io drew:
  the cell's own value when it sets the key (its `dashPattern` too, and an empty arrowhead as
  `none`), else, when it is unset or empty, draw.io's default (`dashed=0`, `endArrow=classic`, `align=center`), as the UML
  import writes out draw.io's classic end. A pattern is written only on a dashed line.
- **Beside the UML import**: a page the UML import reads as UML reads no flowchart kinds, even
  with flowchart stencils on it (they keep their shapes, as before). On any other page a line's
  flowchart kind comes first, and a line with a flowchart kind, or from or to a flowchart step,
  reads no UML ends: the labels at its ends join its label, and its arrowheads stay as drawn.
- **Connectors are the line they stand for**: connectors (draw.io's on-page reference, or an ellipse
  with `aspect=fixed`, and its off-page connector) with one label are joined when lines go into one
  or more of them and out of exactly one, by exactly one line. Then they are not imported as shapes:
  each line in and the line out become one flow from the step before to the step after, and each
  page's view draws it with `connector "label"`, a pair of circles on one page, an off-page
  connector on each of two pages (off-page ones pair across the file by their label). One line out
  per label keeps the joined lines as many as the lines drawn; connectors with several ways out
  stand for no one line and stay shapes, as an unpaired connector does. The flow keeps the first
  half's label and look, and takes the flowchart kind the two steps and that look give an unbroken
  line (`fc.deferred`, `fc.transport`). The report names what is not kept: a second half's different
  label or look (its arrowheads, where it meets its shapes and draw.io's `html`, `jettySize`,
  `orthogonalLoop` and `rounded=0` aside, which differ on each half as the export or draw.io draws
  them), a half whose other half's step was not imported, and a line to a joined connector that is
  not a flow (a comment's, or one between two connectors). Several lines into one label each keep
  their own `connector` line, so the page after draws a connector for each. Only a line between
  two shapes joins: one drawn from a line's label leaves no step, and its connector stays a shape.
  Connectors are joined only on a page read as a flowchart, not as UML, and the connectors and the
  shapes of a page always agree on which it is.
- **Loop limits are one loop**: a loop limit and a flipped one (`flipV=1`) with the same label and
  the same parent, the only two on the page with that label, are one `fc.loop`. Its body is the
  steps on a flow from the begin limit to the end limit that lie between the two (a flow back to a
  step before the loop does not take that step in, and the search does not go on from it, so it
  covers the loop's own area); it owns them as its children, and its pin takes in both limits and
  the body. Lines into the end limit or out of it are the loop's. The loop draws a flow from its
  begin limit to each step of its body that no flow in the body reaches, and to its end limit from
  each that no flow in the body leaves, so an unlabelled line drawn there is dropped, and the note
  counts it; any other line between the loop and its body (a labelled one, a break from a step that
  goes on in the loop) cannot be drawn by the loop, and the report says it is not kept. Loops in
  each other's bodies own steps by the inner one, and two that would own each other are not both
  loops. The export's loop, an unlabelled group holding both limits, no other limits, and the body,
  reads back as the loop: the export draws a line into the loop to its begin limit and one out of it
  from its end limit, and a line between the loop and its body from its begin limit or to its end
  limit, which is read as above. A group a user drew round a chart has lines from its steps into the
  begin limit or from the end limit to its steps, and is read by its flows; a group drawn round just
  the loop reads as the export's. A loop keeps no `drawio.style`, so the export writes both limits
  again.
- **Lanes are groups**: on a page not read as UML, a swimlane inside a swimlane (a pool) is a lane
  when it does not stack its children (a stacked one is a list), holds no unstacked swimlane itself
  (then it is a pool), and either the page draws a flowchart or the lane has draw.io's lane look:
  the lane or its pool titled at the side (`horizontal=0`), or the pool stacking its lanes, as
  draw.io's pool and lane shapes draw them. Elsewhere a swimlane in a swimlane is draw.io's titled
  container in another (an architecture diagram's boxes), and stays a container of its children. A
  lane is a `group` drawn as a swimlane, and its steps are the pool's children and `in` the lane (a
  loop's steps are in its lane through the loop, and one over another lane is in that one). A step
  of a pool that lies inside a lane but is drawn as the pool's child is in that lane too. The BPMN
  importer nests a lane's nodes in a `bpmn.lane` instead, since BPMN's lanes are its own kind and
  its nodes belong to one lane each; draw.io's lanes are plain swimlanes a step can sit in or over.
  The export writes a lane's steps inside the lane's cell, whether the swimlane look is on the
  group, in a style block or the group's kind's, so the lanes come back from a round trip. It does
  so only where the import reads a lane, by the same rule: for a lane in a swimlane pool that holds
  no unstacked swimlane, with the lane look or on a page it writes with flowchart symbols, and not
  on a page with a kind of the uml library or one built on it (the import reads that page as UML,
  where a partition holds its steps). Elsewhere the lane comes back as an empty container, and its
  steps as the pool's children without their `in`. draw.io's lanes are one level inside their
  pool, so a lane is never written inside another lane: a lane that is `in` a lane is written as
  its pool's child, holds its own steps, and comes back without that `in`. A partition drawn at the
  top, in no pool, holds no cells: its steps stay at the top and come back without their `in`. A
  loop's step over another lane than the loop's is written in the loop's group, and comes back
  without that `in`.
- **Not yet**: a comment attached to a line rather than a step is not read; a lane keeps its
  `horizontal=0` only in its `drawio.style` (DiaDraw draws its title at the top, as before), so off
  a flowchart page a lane whose `drawio.style` is removed loses the lane look, and with it the lane
  on the next round trip. Or, summing junction and the
  block-arrow transfer are not flowchart symbols and import as before.

## ER entities are tables of their attributes

The `er` library draws Chen's and crow's foot ER from one model (the "Semantic ER model" design,
decisions approved by the owner). An entity is a `table`, its attributes are child elements drawn
as its `row`s, and a line written to an attribute leaves the table from that row.

- **Attributes are children** (the owner approved this exception to principle 2 for the design):
  an attribute has a key, a type, facts and lines of its own, which a compartment line cannot
  carry. The er kinds declare no compartments, so an `attribute "…"` line on an entity is the
  compartment check's error, as on any kind that does not declare it.
- **What an attribute is, is a kind fact** (principles 1 and 3): `key`, `partial`, `foreign`,
  `alternate "AK1"`, `multivalued`, `derived`, `optional`, and `identifying` on a relationship,
  in the kind-facts construct. A category states `complete` and `overlap`; whether it is a union
  is read from its lines (they share their source), not written. `foreign` is a bool, not a
  reference, because the line from the attribute already says what it refers to. A document
  writes them as kind facts (`key true`, `alternate "AK1"`), which the library declares and
  draws. `er.attribute` keeps the name the design
  gave it, although UML's `attribute` clause has the same word: one is a kind behind a library's
  alias, the other a clause.
- **The notation is the library's data** (principle 8): a kind's `marks` (PK, FK, AK in the row),
  `factStyles` (a key underlined, an identifying line solid) and a relationship kind's
  `endArrows` (each multiplicity drawn as a crow's foot). Another notation for the same model is
  another library or theme, not new syntax. Style blocks still win over all of it.
- **A weak entity is derived, not written**: it is the dependent end of an `identifying`
  relationship, so the model cannot say it twice and disagree.
- **Multiplicities are PR #122's end multiplicities**: `1`, `0..1`, `1..*` and `0..*` draw
  their crow's feet; `*`, `N` and `M` mean many with the optionality unstated, and draw the
  plain many foot. Any other text (`3`, `2..5`) stays text at the end.
- **Rows belong to their table**: no engine lays them out, the table is sized to them and places
  them; a `pin`, `size` or `rotate` on a row, and a `route` for a line to one, is reported as
  ignored, and the canvas does not move or size one. A port on the table sits on its edge as on
  any element; a table holding anything else but rows, a port on a row included (a row has no
  edge of its own), is an ordinary container. A line to a row drawn as connectors leaves from the
  row's side too.
- **A table or a row takes no compartment lines** (principle 4: nothing written is dropped
  silently), whatever its kind declares: its rows, and the rows set in under a row, are elements
  inside it. A compartment declared on such a kind is a warning (in a
  document and in a manifest), and a line in one is an error, the same in the text, the inspector
  and `diadraw check`.
- **Not done**: Chen's notation (diamonds and ovals), and an ER importer or exporter beyond
  draw.io's (see the next entry). Categories and arcs were placeholders here; they are drawn from
  their lines since (see "A category set and an exclusive arc are shapes drawn from the lines `in`
  them").

## draw.io's Entity Relation palette is read as the er library

The draw.io importer reads what draw.io's Entity Relation palette draws as the `er` library's
kinds and facts, and keeps each cell's draw.io look (`drawio.id`, `drawio.style`, pins).

- **Only on an entity relation page** (principle 3): a box, an ellipse, a diamond, a stacked list
  and a table are drawn in flowcharts, class diagrams and kanban boards too, so they are read as
  ER only on a page with something only ER draws: a crow's foot, a weak or associative entity, an
  identifying relationship, the stacked Entity, a table row whose key column says `PK`, `FK` or
  `AK`, or a key or multivalued attribute (an underlined or double ellipse) tied as one: by plain
  lines, one to a labelled box or a diamond. A flowchart's double-ellipse end is not one.
- **One order for pages with marks of two kinds** (principle 3): a page is read by the first of
  UML, entity relation and flowchart whose marks it has. UML's marks are certain (its shapes, a
  class box with members, a «keyword»), so a crow's foot does not turn a class diagram into ER;
  the import says how many such pages it read as UML. ER's marks are certain too, so a Chen
  diagram with a parallelogram stays ER and its double diamond is a relationship, not a decision.
  A double diamond is the one ER mark flowcharts may draw too (a decision drawn double): beside a
  symbol only flowcharts draw (a terminator, a manual input), it makes a page ER only with another
  mark only ER draws.
- **What it is goes in the model, how it looked stays draw.io's** (principle 1, with draw.io's
  exception): an attribute's facts are kind facts, its owner its parent; the look stays on the
  declaration. A crow's foot that says its end's multiplicity is left to the kind, so editing the
  multiplicity redraws the foot; draw.io's own arrowheads stay in `drawio.style`, and the draw.io
  export redraws there a crow's foot whose end was edited since (or writes `none` and a label
  when no foot draws the new multiplicity), so an edit survives both paths.
- **Facts print, and the kind draws them** (principles 4 and 7): an imported row or attribute prints
  its facts (`key true`, `foreign true`, `alternate "AK1"`), and the kind gives them their marks and
  the looks its `factStyles` say: a key's underline (fontStyle 4), a partial key's dotted one (20)
  and a derived attribute's dashes. The canvas draws a key or partial key underlined and neither the
  dotted underline nor the dashes. The draw.io export writes them back only on cells imported from
  draw.io, and the import reads them back as the same facts: on a Chen ellipse and on a text cell (a
  List item, a one-line Entity cell, a cell nested in a table) the underline, dotted underline and
  dashes, on a table row the underlines (no dashes); the lines of a multi-line Entity cell become
  attributes without kept looks, and an attribute written by hand exports as a plain text cell,
  without them. A text cell with no stroke keeps its dashes for the fact, though draw.io does not
  show them. An element's own style beats a fact's look, so where it sets that key the look no
  longer shows the fact (a `dashed=0` attribute that is derived is drawn solid). On the canvas a
  style rule beats a fact's look too, but the export of an imported cell keeps its own
  `drawio.style` and does not apply style rules. A style key that only restates a holding fact's
  look is not kept; on a table row that look is draw.io's ER palette's key row, bold and underlined
  (5, or 21 for a partial key), which the export writes back, so a row's plain underline (4) stays
  its own. What draw.io drew beyond the facts stays: bold on a row that is no key, the key and name
  cell widths (`drawio.keyWidth`, `drawio.nameWidth`), and the key column's text where it says more
  than the facts' marks (`drawio.key` `FK1`). The export writes that text while it says the same
  key, partial, foreign and alternate facts as the row (`FK1,FK2`, `pk, fk1`), and the facts' marks
  once they are edited, keeping its numbered foreign keys while the row is still one, so a removed
  fact does not come back. A Chen shape keeps draw.io's style, but each part of it that restates a
  fact is made to say the element on export, as a crow's foot follows its multiplicity: its
  underline, dotted underline and dashes say its own style's fontStyle and `dashed` where it states
  them and its facts otherwise (key, partial key, derived), its double ellipse multivalued, a double
  rhombus identifying. A weak entity's double box is no fact (an entity is weak by its identifying
  relationship) and stays as drawn. Chen's labels go to the end they count, by the library's
  definition (an end's multiplicity is how many of its element take part for one of the other end):
  a ratio (`1`, `N`, `M`) is the entity's end, a `(min,max)` pair and a double line's total
  participation the relationship's, and a written range (`1..N`) stays at the end it is written at,
  as written in [libraries](libraries.md#built-in-libraries); a label that is neither a multiplicity
  nor a role joins the line's label, and one at a relationship's end that is no multiplicity is
  noted. The export writes the end the line kind's `participationEnd` names (er.participates'
  relationship end) back as a pair (`1` as `(1,1)`), by the same grammar the import reads, so it
  comes back at that end, in its normal spelling (`1..N` as `1..*`, `1..1` as `1`); a many alone
  (`*`, `N`, `M`) has no pair of its own and goes as `(0,N)`, so it comes back as `0..*` and draws
  the zero-or-many foot. Text that is no multiplicity goes as written and comes back as the entity
  end's role, which the import notes; the note covers a role at the relationship's end too, which
  comes back as the entity end's. A double line whose relationship end no longer has a lower bound
  of 1 or more goes back single.
- **A diamond stays an element** (principle 2, and the ER design's decision 5): a binary Chen
  relationship could be a line, but the importer does not guess which diamonds are only a line;
  one construct, `er.relationship`, says what the drawing says.
- **Attributes are nested, not tied**: a tree of Chen ellipses tied by one plain line to its owner
  becomes the owner's children, and the tie lines are dropped; a tie whose attribute could not be
  nested stays a line. A table row's cells and an Entity's text cell become no elements; a line on
  one ends on its attribute, and draw.io's route for a line on a row is not kept, as its table
  places it.
- **Nothing is guessed that draw.io does not store**: a solid crow's foot line is not
  `identifying` (draw.io's are solid by default), so the line keeps `dashed=0` as its own look. A
  `participates` line runs from the entity, as the library says; one drawn the other way is
  turned round with its draw.io style's ends.
- **Not done**: IDEF1X's composed dots and P/Z labels, EER's specialization circles, Barker's
  nested subtypes, categories and arcs; a Chen attribute's tie line in the draw.io export.

## Library kinds declare facts

What a BPMN event is triggered by, whether a task loops or which flow is the default one are
`prop "bpmn.*"` strings the core reads by name. A library kind can now declare them as `facts` in
its manifest (a list of `values`, or a type: `bool`, `text`, `element`, `elements`; an optional
`default`), and a declaration states each as a clause: `trigger message`, `condition "paid"`,
`party buyer party seller`.

- **Why** (principles 1, 2 and 6): as for members, a key in a string is invisible to the language.
  A fact is a clause the editor completes, checks against the kind and patches alone, and an
  element fact is a reference a rename follows. The library, not the core, says which facts a
  kind has, so a library on disk adds its own without a change to the grammar.
- **One value a clause; an `elements` fact repeats** (principle 5): `party buyer party seller`,
  as `tag` and `classifier` repeat. An edit of one value touches one clause. The parser reads a
  bare `name value` as a fact without a manifest; `name "text"` it cannot tell from a
  compartment's line, which lowering decides by the kind (below).
  A fact's name is any identifier that is not a clause
  keyword or a style key. On a line of its own facts are read as long as the line
  goes on with clauses, as other clauses are, so a wrapped `party a party b` and a clause the
  editor appends after it both parse; a line that reads as a statement is one (`b person "B"`,
  and `b person` when no fact is close to `b`, are a declaration missing its `=`). A name that
  ends its line after a head is a fact cut short, which says what value it needs.
- **Facts are not looks** (principles 1 and 3): a style key is never a fact name (`lib build`
  refuses one), and a style key written as a clause is always the error that points to a style
  rule, whichever library the kind is from. That is why the BPMN choreography's participants are
  `party`, not `participant`, the lifeline head's style key. Every style key is reserved for
  every item, an element's and a line's alike, as a style rule takes the keys of both lists: a
  line fact `bold` would be a fact in `r = a -> b bold true` and a look in `style r { bold true }`.
  The cost: a style key the core adds later makes a
  library fact of that name invalid, so a new style key checks the libraries in use first.
- **Unknown facts and values are warnings, missing elements errors** (principle 4): the warning
  lists the facts or the values the kind takes, with the closest one, and the element still
  lowers. Lowering checks the facts of the built-in libraries and of the libraries a host passes
  it (`ParseOptions`, in the next section). A `prop` whose key is a fact of such a kind warns with
  the clause to write (principle 2). Lowering
  looks for `prop` clauses only when a library the document uses declares facts, so a kind that
  takes its facts from a dependency's kind misses this hint; it is only a hint, and checking
  every item's `prop` clauses cost BPMN imports a tenth of their parse time.
- **A plain line's facts** come from the manifest's `plainRelationship`, of the library its source
  element's kind is from: `review -> done default true` is a default flow without a kind on the
  line. Requiring a kind on every line that states a fact would make `-[bpmn.flow]->` a second
  spelling of the plain sequence flow (principle 2) and cost words (principle 7). Taking the
  source's library means reversing a line between two libraries can change its facts; the
  message for an unknown fact on a plain line says where its facts come from.
- **Not done**: the BPMN importer and export writing and
  reading them, and the `prop "bpmn.*"` keys becoming errors that show the clause are separate
  changes that build on this one. The WinUI app's inspector got its Facts field with the
  inspector itself.

## `name "text"` is a fact or a compartment's line by the kind

Main's compartments made `name "text"` a compartment's line, and kind facts made it a text fact
(`condition "paid"`, `alternate "AK1"`). The grammar cannot tell them apart, as it knows no
kinds, so both parse as one node and lowering decides with the kind's manifest.

- **Which one** (principles 2 and 4): on an element it is the fact when the kind (with the kinds
  it is built on) declares a fact of that name; otherwise the compartment's line when the kind
  has such a compartment, a document's kind's or one of a library lowering knows (built in or
  passed by the host); otherwise a fact when the kind declares facts, so a misspelt
  `alternat "AK1"` is the unknown-fact warning with `did you mean alternate?` and the kind's
  compartments, not a compartment error. A kind of a library lowering was not given keeps the
  compartment's line, as before facts: a binding that parses without its host's libraries does
  not turn a library's compartment lines into facts. A line has no compartments, so there it is a fact, unless the word is a
  compartment's and no fact of the line, which says it belongs on an element.
- **The manifest makes it one or the other**: `lib build` refuses a kind that declares a fact and
  a compartment of one name, with the kinds it is built on; a document's `kind` that declares a
  compartment named as a fact of its base is warned about, as `name "…"` would state the fact.
- **Hosts parse with their libraries**: `ParseOptions` carries the manifests a host resolved
  (`library::parse_options`), and the CLI, the editors' sessions, the language server, MCP and
  the web module pass them, so a library on disk's facts are read, resolved to ids and followed
  by a rename as a built-in library's are. A patch is parsed with the options its text was.
- **Reserved words**: an end's fact words (`navigable`, `not`, `composite`, `shared`, `owned`,
  `qualifier`) and `compartment` are clause keywords, so no fact takes their name; `attribute`
  and `method` are reserved for compatibility.
- **Facts go before `in`** (principle 5): `in` takes the names after it on its line, and an end's
  clause the end facts after it, so a fact with a word or a name written after either would be
  read as a group or an end fact (a text fact ends the list, as a compartment's line does). It is
  an error that says where to write it:
  `` `key` is a fact of er.attribute: write it before `in` ``. The printer and the patcher write
  facts before `in`, and completion offers none after it.

## A view picks a library's notation

An ER model can be drawn with crow's feet, the Chen way, in IDEF1X or the Barker way, and the
same model should be drawable all four ways (the Semantic ER model, decision 2). A library now
declares `notations` beside its kinds, each a set of drawings for its own kinds and relationship
kinds, and a view picks one with `notation alias.name`.

- **In the view** (principle 1): the notation changes how a kind is drawn, never what the model
  says, so it belongs with the presentation. Its own statement rather than a theme's key, because
  a theme sets colours and fonts, not shapes, and the two are chosen independently: a dark Chen
  view and a light IDEF1X view of one model should not need a theme for each pair. One library per notation
  (`er-chen`, `er-idef1x`) was turned down: it would put the drawing into the model.
- **Qualified** (principles 3 and 8): `notation er.chen`, as a library's kinds and themes are
  written, so two libraries' notations never clash and the core knows no notation by name. The
  design sketch wrote `notation chen`; a bare name is an error that shows the qualified spelling.
- **Without one, the library's own drawing**: a library's `kinds` are its default notation, so
  there is no second name for it (`notation er.crowsfoot` would be a second spelling of nothing,
  principle 2).
- **Data, laid over the kind** (principle 7): a notation lists only what it draws differently,
  with the keys a kind's drawing takes; the kind's label, stereotype, what it is built on
  (`kind`), its facts, compartments and `closed` stay its own, as do a relationship kind's ends
  and facts. A relationship kind's drawing includes what its line notation draws (`endArrows`,
  `factStyles`), so a notation can write multiplicities as text where the library draws crow's
  feet. A kind built on one the notation draws takes that drawing. The renderer, the layout's
  sizes, the editor's canvas and the draw.io export take a view's art through `notation_art`.
- **Not done here**: the `er` library has landed with crow's feet as its own drawing; its other
  notations (Chen's ovals and diamonds, IDEF1X's dots, Barker's nested subtypes) are a follow-up,
  since they need layout work beyond shapes.

## A category set and an exclusive arc are shapes drawn from the lines `in` them

ER's specialization (an EER circle, an IDEF1X category cluster) and Barker's exclusive arc group
lines, not elements: a category set holds the lines between its subtypes and their supertype, an
arc the lines of which one holds for each instance. Both use `in` on the lines, as a UML
generalization set does, and each is an element (`er.category`, `er.arc`), so it has a name,
facts and an id that the lines name.

- **Two base shapes, not two kinds the core knows by name** (principle 8): `category` and `arc`
  say how such an element is drawn, and a library kind (the er library's) or a document's kind
  picks them, as `swimlane` makes a group a lane.
- **The element the set's lines share decides how it is drawn** (`shared_end` in the model): the
  end most of them have in common, a target before a source, the first written before a later
  one, so the same lines always give the same drawing whatever a view shows (principle 5). Lines
  that share their target are a specialization, the supertype above; lines that share their
  source are a union (EER's category), several supertypes above one subtype, and the circle shows
  a cup. A union is read from the lines, not stored as a fact, so the two cannot disagree.
- **A category set is a node of the layout.** Each line runs from its other end to the circle,
  and one more edge, the stem, joins the circle to the shared element, so the layered engine puts
  the set between them and the lines merge there. These edges are laid out reversed, so the
  supertypes rank above the set, as ER draws them, and turned back after layout. The stem is not a
  relationship of the model: it comes back in `Geometry::stems` under the set's id, and the canvas
  never sees it as a line. Its end at the shared element is laid out as any line's end: a row's at
  its table, from the row's side, and a port's at its owner, on the port. A line in the set drawn
  with `connector` keeps its connectors, and the one at the shared end stands beside the circle,
  so the line still reaches it.
- **What the circle shows comes from the facts the set's kind declares** (`overlap`,
  `complete`): `d` or `o`, and a double stem for a complete set, each as written or as the kind's
  default (`fact_value` over `LibrarySet::kind_facts`, which reaches the renderer as
  `RenderOptions::kind_facts`). This is the core reading two facts by name, listed as an exception
  under principle 8. A fact the kind does not declare draws nothing, as the check already says it
  means nothing: a document's kind on `group` with `shape category` declares no facts, so it draws
  `d` and a single stem, and gets the marks by being built on `er.category`. The discriminator is
  the set's name, drawn beside the circle (unless the kind hides a name not written); a subtype's
  line label is its value.
- **An arc takes no room.** It is left out of the layout graph and drawn afterwards across its
  lines, on a circle round the element all of them end at, just past that element's box, with a
  dot on each line. Its box in the geometry is round the arc, so the canvas can select it.
- **What cannot be drawn as written is a warning** (principle 4), at the element or the line,
  with what to write instead: an element `in` a set or an arc, a line in a set that does not end
  on the shared element, an arc with one line or whose lines share no element, a line that ends
  on an arc, a line `in` the set it ends on, and a set or an arc with elements inside it, which is
  drawn as their container instead. The check needs the libraries (an `er.category` is a set
  through its library's base), so it runs where the other library-aware checks do (`unknown_references`). It reads the
  library kinds as their libraries draw them, not through a view's `notation`: it checks the model,
  which has no view. A notation that draws a set's kind on another shape is not seen by it; no
  library declares one yet.
- **Only elements something is `in` are looked at**, so a view without `in` pays nothing for
  this in its layout.
- **The er library's kinds draw them**: `er.category` is built on `category` and `er.arc` on
  `arc`, which replaced the placeholder circle and square they were drawn as before this landed.
- **Not done here**: the notations (crow's foot's half circle, IDEF1X's circle over one or two
  lines, Barker's subtypes nested in their supertype) belong to the er library's notations, which
  a view picks with `notation`, and the library declares none yet; this draws the EER circle in
  every view. The draw.io export writes a set as a circle and an arc as its name, and its lines
  as written.

## One BPMN kind per BPMN element, its markers as facts

The bpmn library had 145 shape-kinds, one per drawing: `bpmn.intermediate_catch_event_timer`,
`bpmn.user_task_mi_parallel`, `bpmn.exclusive_gateway_plain`. It has 38 kinds now, one per BPMN
element (`bpmn.usertask`, `bpmn.boundary`, `bpmn.exclusive`, …), and what BPMN draws as a marker
is a fact the element states: `late = bpmn.boundary "2 days" on ship trigger timer interrupting
false`, `review = bpmn.usertask "Review" loop parallel`, `ok -> pay "yes" condition "approved"`.

- **Why** (principles 1, 2 and 3): a name that spells out every combination of what an element
  is grows with each one, and says nothing a tool can read: an importer had to pick the drawing
  by a table, the export had to read the type back out of the name, and the inspector could not
  offer "loop: parallel" as a choice. One kind per element is what BPMN itself has, and its
  facts are values the editor completes and checks.
- **Built on abstract bases**: events, gateways and data are built on `bpmn.event`,
  `bpmn.gateway` and `bpmn.data`, and the typed tasks on `bpmn.task`, so `style bpmn.event { … }`
  and `include bpmn.gateway` keep reaching them all. An abstract kind (`"abstract": true`) is
  only built on: an element of it is an error that lists the kinds to write.
- **The notation is drawn from the facts**: a kind's `drawing` puts its look together from the
  library's `parts` (an event's ring by its kind and `interrupting`, its marker by `trigger`, a
  task's icon by its kind, the loop and compensation markers in a row along the bottom), so the
  library ships 65 parts instead of 145 drawings, and a library on disk can do the same. What no
  part can draw (a choreography's participant bands, a multi-instance pool's bars, a sequence
  flow's default slash and conditional diamond) the renderer draws from the facts.
- **The old names are errors** that show what to write (`"bpmn.user_task" was renamed: write
bpmn.usertask`), from the manifest's `renamed`, rather than aliases that keep working: two
  spellings of one thing is what principle 2 rules out. `-[bpmn.message]->` is
  `-[bpmn.messageflow]->` now, since `bpmn.message` is the envelope a message flow carries.
- **A catch event on an activity is a boundary event**: `bpmn.boundary` says `"on": true` in the
  manifest, so one without `on` gets a warning, and a `bpmn.catch` (or any other event) with `on`
  gets a warning that says to write `bpmn.boundary`, rather than the export guessing.
- **An exclusive gateway's X is a look**: BPMN's `isMarkerVisible` is diagram interchange, not
  semantics, so it is the style key `gatewayMarker false`, not a fact.
- **An association's direction is a fact, `towards`** (`none`, `target` or `both`), not
  `direction`, which is already a style key, and not `<-[bpmn.association]->`: the manifest's
  `twoWay` names `towards both` as the one way to write it, so `<-` on that kind warns and points
  there, and a line to both ends is still drawn as one.
- **A call activity's `calls` names what it calls**: `process` or one of the task kinds
  (`task`, `usertask`, …), so its icon is the called task's and the export writes the callee's
  type.
- **An old name where no facts can be written shows the kind alone**: a style rule, a kind
  declaration and a view selector take no facts, so `style bpmn.start_event_timer` is an error
  that says to write `bpmn.start` and what its elements are written as now
  (`bpmn.start trigger timer`); a kind declaration's `shape` says to give the kind as its base,
  and a style block's `shape` says to write its elements as the kind.

## A BPMN lane lists its flow nodes; it does not own them

In BPMN a flow node belongs to its process, which a pool shows, and a lane only lists it
(`flowNodeRef`); a group shows a category value that flow elements name (`categoryValueRef`).
DiaDraw nested a flow node in its lane, so moving it to another lane changed its id and every
reference to it. A flow node is now declared in its pool and says `in <lane>`, and a group's
members say `in <group>` (the "Semantic BPMN model for DiaDraw" decisions, approved 2026-12-02).

- **One construct** (principle 2): nesting in a lane is not kept beside `in`. A flow node
  declared inside a `bpmn.lane` is an error that shows the `in` to write (principle 4). Nested
  lanes stay children of their lane, because a lane does own its child lane set.
- **Said by the library, not the core** (principle 8): a manifest kind's `owns` lists the kinds
  of its library its elements may have inside them, and the bpmn lane has `"owns": ["lane"]`.
  The language checks it for built-in libraries, as it checks their kinds' outlines; that limit
  is listed under principle 8.
- **Import and export**: a lane's members are its `flowNodeRef`s (a parent lane lists its child
  lanes' nodes too) and a group's are the flow elements and sequence flows whose `categoryValueRef`
  names its value. A boundary event is in a lane only when the file lists it.
- **Orientation is the layout's**: a lane an automatic layout places is a band across the flow,
  so the BPMN export's `isHorizontal` and the draw.io export's `horizontal` follow the layout
  (`Geometry::lanes`, carried on each export page) rather than the kind's style.
- **What BPMN cannot say is a warning**: an element `in` a lane of another process than the one it
  is declared directly in (another pool, the pool around its sub-process, or a top-level lane), in
  two lanes of one lane set, or in a lane and the lane holding it. The export lists a node once per
  lane.
- **Not done**: an automatic layout does not lay out nested lanes yet (the outer lane is not a
  band of its child lanes); imported files keep their own positions, so this only affects views
  laid out automatically.

## A notation may draw the model's elements in other places

Chen's notation draws an attribute as an oval outside its entity and a binary relationship as a
diamond, IDEF1X's puts an entity's key attributes first, above a line, and Barker's draws a subtype
inside its supertype. In the model an attribute is inside its entity and a binary relationship is
one line, as crow's foot notation draws them, and a notation never changes the model.

- **A drawing of the view, not a second model**: after the view is resolved and its notation's
  art is chosen, `draw_in_notation` rewrites the resolved view for drawing. Elements and lines it
  adds have ids and kinds starting with `~`, which no document can write: `~<attribute>` for an
  attribute's join line, `~<line>` for a line's diamond and `~<line>:source` and `~<line>:target`
  for its halves. The document, the outline, the inspector and the patcher keep the model.
- **Said by the library, not the core** (principle 8): the manifest says what moves, with kind
  keys `attached`, `hidden` and `keyArea` and relationship keys `node`, `nest`, `participation`,
  `sourceArrows` and `targetFacts`. The core knows no notation by name.
- **One spelling for an end's drawing**: `endArrows` and `sourceArrows` take an object for each
  multiplicity, `{ "arrow", "fill", "text" }`, as `marks` take `{ "text" }`; the bare arrowhead
  name `endArrows` took before is an error that shows the object (principle 9, before 1.0). A
  line drawn as a node names a kind of the library (`"node": "relationship"`), so the diamond is
  drawn once, as the notation draws that kind. The element style key `double` draws a second
  outline inside the first (Chen's weak entity, multivalued attribute and identifying
  relationship), as `double` already draws a line twice.
- **Notation-only** (principles 1 and 2): `attached`, `hidden`, `keyArea`, `node`, `nest` and
  `participation` are set in a notation; on a kind or relationship kind itself they are errors,
  since the library's own drawing draws the model as written.
- **Weak from identifying**: a relationship kind's `targetFacts` gives the target of an
  identifying line the fact `weak` while drawing, so a notation's `factStyles` draw it (Chen's
  double box, IDEF1X's rounded corners). It is not written in the document, since the line says
  it.
- **draw.io keeps the model**: draw.io's cells are the model's elements and lines, and its
  importer reads Chen's ovals and diamonds back as attributes and relationships. A page drawn in a
  notation that uses these keys is exported in the library's own drawing, laid out without the
  notation, and `diadraw render` says so in a note; one that only changes looks keeps them. The
  choice goes by the notation, not by what a view holds, so adding one subtype line does not
  change how a whole page exports.
- **Nothing shown is lost** (principle 4): a hidden kind's element that a drawn line ends on or is
  `in` is drawn after all, so Barker keeps the category set of subtypes it could not nest (into a
  supertype whose attribute rows make it a table). A line drawn as a node keeps its look: a
  style block naming it draws both its halves, and the node, which carries the label, draws the
  label's look the line resolves to (its kind's, the rules' in their usual order, its own) and
  its classifiers; what ends on the line, or is `on` it, goes to the node. A subtype line that
  shows something of its own (a label, a classifier, a tag, its own style, an end clause, a style
  block naming it, a note `on` it or a line to it) or is in a set something else needs (a note
  `on` the set, or another of its lines kept drawn) is not nested, and its category set is drawn
  with all its lines. Any tag keeps a line drawn, whether or not a rule picks it: which rules
  reach a line is the view's business, and a tag is the model's.
- **Not done**: IDEF1X's entity name above its box, Barker's half-dashed optional lines and the
  `n-m` cardinality text, Chen's associative entity as a diamond in a box, and selecting the
  model line from a Chen diamond on the canvas; Barker's nesting of subtypes into a supertype
  with attributes (the table layout holds rows alone); and the export's note in the editors,
  which only `diadraw render` and the Python and Node bindings give so far.

## Flowchart editor controls

Every app (GTK, macOS, Windows and the web) can now add the flowchart library's symbols and reach
what loops and predefined processes own:

- **Add lists the flowchart kinds**, in a Flowchart submenu grouped by the library's categories
  (`dd::host::add_choices`), and the first one writes `use "flowchart@^1" as fc` with it, as one
  change on the native apps. The alias is `fc`, as the docs write it, or `fc2`, `fc3`… when a
  `use` or a declared kind has that name, or an element, a named line or a scenario has it as its
  last name: the names the unknown-kind hint counts. The web's Add and palette write the same, and
  MCP's `reference` gives the library as `use "flowchart@^1" as fc` with `fc.<kind>`; one core
  function, `library::preferred_library_alias`, says the alias for the hint, Add and MCP.
  Add offered only the flowchart library at first (the uml library joined it, below); other libraries' kinds stay in the web palette
  and the inspector. Both are by the library's name (principle 8 exceptions, listed there) until
  the manifest can say a short alias and that Add offers a library.
- **Open Inside** shows the `view … of` the selected element, and writes one named after it
  when there is none, so Add makes steps of a loop or a subroutine there. It is not tied to
  flowcharts: it opens any element.
- **A line drawn to or from an `fc.comment` (or a kind built on it) is `-[fc.annotates]->` from
  the comment**, as the library's description of the comment says to attach it and the
  reference writes it. This is done by the kind's notation name in the core (a
  principle 8 exception, listed there) until a manifest key can say which line kind attaches a
  kind; `bpmn.annotation` would then get its association the same way. (Replaced by the
  manifest's `connects`: see [ER editor controls](#er-editor-controls).)

## UML editor controls

Every app's Add lists the uml library's 55 kinds in a UML submenu, as it lists the flowchart's
(`kAddLibraries`, `ADD_LIBRARIES`), and the first one writes `use "uml@^1"` with it.

- **The uml kinds have categories** in the manifest, as the flowchart's do, so Add and the web
  palette group them: Classifiers, Use cases, States, Control nodes (initial, final, fork, join,
  decision, merge and flow final, which state machines and activities share), Packages,
  Annotation, Deployment and Activities.
- **A category is one section** of Add even where the manifest writes its kinds apart (the uml
  manifest keeps the order its kinds were added in, so `initial` comes long before `merge`).
  Sections come in the order the manifest first names them.
- **A new element is named from the manifest** (principle 7, a kind carries its notation): "New"
  and the kind's label as a sentence writes it ("New accept event action"), and no name at all for
  a kind with `hideName`, so an initial node, a final node or a fork draws no label it should not
  have. Add, the session's create (the web app's Add) and a kind dropped from the web palette name
  it the same way, from the label a document's libraries resolve (`library::builtin_kind_name`
  for Add's new `use`). This names flowchart elements from their labels too ("New predefined
  process"), and `fc.parallel`, which hides its name, gets none.
- **Which libraries Add offers is still by name** (`kAddLibraries`, `ADD_LIBRARIES`), now two of
  them: a principle 8 exception, listed with the others, until a manifest key says that Add
  offers a library.

## The Steps panel edits a scenario line by line

Every app shows the steps of the scenario its view draws as rows, one line of the language each,
and adds, changes, moves and removes them. The panel has no forms of its own: a row is the step's
text, an edit changes the lines of the printed scenario and the parser reads them back, so every
step form, and every form added later, can be edited, and a typed step is refused with the
language's own message.

- **Why rows of text and not a form per step** (principle 2): a form per step would be a
  second grammar to keep in step with the language, and would lag each new step form.
- **Only the lines the edit is about change** (principle 5): the edit is made to the text's own
  lines of the scenario, matched one to one with the printed lines, so comments, blank lines and
  how the other steps are spelt stay. A comment above a step moves with it. When the block does
  not put each step on a line of its own (for example a frame written on one line, `else` on a
  line of its own, or a block comment), the lines cannot be matched, and the declaration is
  printed afresh, without the comments inside it: the update says so and the apps show the note
  they show for any reformat. Matching those layouts too is left for later.
- **A scenario whose text has an error is not edited** from the panel: a step the language
  refuses is not in the model and has no row, so an edit would drop its line. The panel says to
  fix the text first.
- **A row keeps what it is**: a frame's row starts with its operator, a section's with `else`, a
  coregion's with `coregion over`. A word is read as an operator only as the parser reads it, so
  a step of an element named `loop` (`loop -> web "x"`) is a step.
- **The Add menu offers only steps that read back**: Create names an element that takes no part
  yet, a named message a fresh name, and time and duration constraints and general orderings
  appear once the scenario has the named messages they need.

## ER editor controls

Every app gets editor controls for the er library, as the flowchart got them: its kinds in Add,
attributes added where they belong, the line kind a line drawn between two ER elements takes,
and each end's cardinality from a list.

- **Add > ER** lists the library's kinds by the `category` its manifest gives each (Entities and
  relationships, Attributes, Subtypes), with the `use` line written in the same change. It is one
  more library in the principle 8 exception for Add's libraries (listed there).
- **An attribute goes into the selected entity**, and beside the selected attribute, because it
  is drawn as its table's row: a kind drawn as a `row` goes into the one selected element drawn as
  a `table`, or into the parent of one drawn as a `row` (`Session::row_parent`). It is the drawing
  that decides, not the kinds' names, so a library of tables and rows gets the same. Adding into
  a row instead would nest attributes on every second Add; a composite attribute is written in
  the text.
- **A line drawn on the canvas takes its library's line kind for the two ends' kinds** (principles
  7 and 8): a relationship kind's `connects` in the manifest lists pairs of the library's kinds,
  `er.relates` between two entities, two associative entities or two attributes, and
  `er.participates` from an entity or an associative entity to a relationship, and from an entity
  to an associative entity. The first pair that takes the ends wins, and one that takes them only the other
  way round turns the line round. This replaces the flowchart comment's line, done by the kind's
  name until now: `fc.annotates` says `"connects": [{ "source": ["comment"] }]`, and that
  principle 8 exception is gone. `er.subtype` declares none: a line between two entities cannot
  say whether it is a subtype, so it is picked in the inspector.
- **An end's multiplicity offers what the line's kind draws** (its `endArrows`: `1`, `0..1`,
  `1..*`, `0..*`, `*`, `N`, `M`, each with what it says), for a library's kind and a declared kind
  standing for one; the field still takes any text. No new key: what the library draws is what it
  offers.
- **Done elsewhere:** an attribute's or a relationship's facts (`key`, `identifying`, a
  category's `complete` and `overlap`) are edited in the inspector's Facts field (#138), and a
  view's notation with its picker (#132). A set's or an arc's member lines are written with `in`.
