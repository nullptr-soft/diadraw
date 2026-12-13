# Backlog

Everything the plan in `docs/` promises that `main` does not do yet, plus a few natural next steps
marked _beyond plan_. This is the single list of open work: other documents link here instead of
keeping their own open-point lists. A copy is kept in a Claude Doc; this file is the source.

Checked against `main` at `3a94661` (2026-12-12, after PRs #214 to #219). When an item lands on `main`, take it
off this list; the history of done work is in the git log and the pull requests.

## DSL

- [ ] **Multi-file models** (`import`). Today `use` only loads libraries.
- [ ] **Lines and arrows between decorations** (notes, text, boxes).
- [ ] **Root-anchored references**, so an edit can always name an element. When a reconnected
      end's target is hidden by a nested name (inside `shop { … }`, a top-level `db` is hidden by
      `shop.db`), the file is reprinted instead of patched. A root-anchored form would keep that
      edit a minimal patch (from the reconnect work, `c840ea5`).
- [ ] **Compartments for `uml:component`**: its provided and required interfaces as `provided` and
      `required` lines, drawn for a component with children too (a component that holds others is
      drawn as a container today, which shows no compartments). Left out of #126 for that reason.
- [ ] **Stereotype tagged values** in a compartment of their own (from #126).
- [ ] **Compartment lines on an element a style rule draws as a container or a table** are dropped
      without a message: `style t { shape table }` on an element with compartment lines and
      children, or any styled container with them. The table rule (#128) follows the kind's
      `shape` only. Either draw the lines, or check against the shape after style rules and report
      them (principle 4).
- [ ] **Steps that end in a list of participants** (`note over a b`, `ref over a b`): the
      same-line rule the parser checks for single-name steps is not checked for them yet (left for
      a follow-up in #130 and #133).
- [ ] **Fix the dotted kind in `docs/dsl.md`**: the Libraries section still writes
      `db = team.store "Orders"` and `shape team.store`, missed when #208 moved library names to
      the colon (`team:store`). English page only; the translations follow in their own pull
      request.
- [ ] **Decide on principle 8 for the cloud imports**: the PlantUML and Structurizr imports read
      AWS and Google Cloud names into the `aws` and `gcp` kinds from hard-coded tables, because a
      manifest mapping cannot carry a kind, shape, category and classifier yet. Either name this
      as an exception in [dsl-principles.md](dsl-principles.md) or add such a mapping (from #194
      and #205). Also open: whether the retired `plantuml-aws` and `plantuml-gcp` libraries stay
      a warning or become an error.
- [ ] **A DSL kind's compartment options**: `compartment` declares a name only; a title, an
      always-shown empty compartment and the corner placement are manifest-only (from #126).

## Canvas editing

- [ ] **Drag decorations**: moving a note, text or box on the canvas does not write its new `at`
      back to the text.
- [ ] **Sequence views on the canvas** (messages, frames, activations). A scenario's steps are
      edited from a panel in every app (#143), but not by dragging on the diagram itself.
- [ ] **`order` hints from drags**. Today drags write only `pin` and `align`.
- [ ] **Real-time collaboration** on the operation log (planned for later).

## Layout

- [ ] **Incremental layering** that keeps unchanged nodes in their layers, for stability on large
      graphs. Today the previous layout only seeds the order (200 nodes: no gain, see
      [benchmarks.md](benchmarks.md)).
- [ ] **Fewer bends**: the one benchmark metric still worse than ELK (+0.8%).
- [ ] **Real font metrics** instead of approximate glyph widths.
- [ ] **A runnable benchmark** again (`@diadraw/bench` was removed; only saved results remain),
      and a larger corpus (planned: a few hundred real diagrams).
- [ ] **Route all edges with the orthogonal router** and compare with ELK's routing
      (from [benchmarks.md](benchmarks.md)).

## Rendering and export

- [ ] **PDF writer**: gradients, filters and images in library art.
- [ ] **PDF export in the web app.**
- [ ] **Export the `double` line style to draw.io** (#20 draws it but does not export it).
- [ ] **The 945 draw.io shapes drawn in code** (floor-plan walls and doors, arrows, mock-ups,
      3D servers). draw.io's AWS groups now import as the `aws` kinds (#207); count again what is
      left. Since #182 draw.io's stencil sets ship in no app or package, so any new shape must be
      drawn by DiaDraw itself, not copied from draw.io.
  - [ ] **The iOS push pin** (`mxgraph.ios.iPin`), first: draw.io's kanban template pins its
        cards with it, and an import draws each pin as a plain icon box. draw.io draws a round
        head in a gradient from `fillColor2` to `fillColor3` over a needle in `strokeColor`. It
        needs a new base shape, so it is a DSL change too (from #162).
- [ ] **Size a cloud boundary to its title**: an `aws` or `gcp` group frame is sized to what it
      holds, so a long title runs past it (from #192; see [libraries.md](libraries.md)).
- [ ] **Every compartment in the draw.io export**: draw.io's class box has two sections, so a class's
      `parameter`, an enumeration's `attribute`, a state's `behavior` and a document kind's own
      compartments are not exported (from #126).

## Import

- [ ] **Mermaid beyond flowcharts**: sequence, class, state, ER and the other diagram types.
- [ ] **Mermaid per-subgraph direction.**
- [ ] **BPMN**: associations to flows, data associations to process properties, choreography
      participant bands.
- [ ] **PlantUML's AWS gaps** (from #205): the stdlib's older `aws` set (capital-letter macros
      like `LAMBDAFUNCTION`) is not mapped and stays `shape image` icon boxes, and AWS's coloured
      generic groups lose their colour.
- [ ] **Share more between the `aws` and `gcp` imports** (from #205): only the test helpers are
      shared. `gcp_names.inc` should move to the string pool, as the aws table did,
      and the draw.io import should stop parsing `gcp` for every page.
      The native Add panels still parse all six Add libraries when they open (from #209).
- [ ] **DMN and CMMN** (separate metamodels; judged expensive).
- [ ] **draw.io edge styles on import**: `curved` and `rounded` come over since #160, but a
      line's `dashPattern` is still left out on purpose (see
      [the draw.io decision](decisions/drawio-import-and-export.md)), and draw.io's double line
      (`shape=link`) is read only on ER lines. Decide whether to import both. Then update
      [line-styles.md](guide/line-styles.md), which still says curves and rounded corners are not
      imported.

## Language server

The planned set (diagnostics, outline, go to definition, hover, completion) is done.

- [ ] _Beyond plan:_ find references and code actions. (Formatting, rename and folding are
      done.)
- [ ] **A context-aware completion engine in every editor** (required). While typing, the editor
      offers only what fits where the cursor is: the statements valid there, an element's clauses,
      the allowed values of the property being written (`kind`, `shape`, `layout`, `theme`, style
      keys and their values), the element and relationship names in scope, and library aliases
      and their kinds. The engine lives in the core and every editor uses it: the web, GTK, macOS
      and WinUI editors have no completion today. The language server's completion
      (`src/lsp/src/features.cpp`) is already context-aware, mostly by reading the text before
      the cursor, and works only in VS Code. Move it into the core and base it on the parse tree,
      so that it keeps up with the grammar and works in files that do not parse. The design is
      waiting on Andriy's answers to its open questions.

## Apps and distribution

- [ ] **Build the macOS and WinUI apps on the shared script interpreter** (#219, merged without
      being compiled on either): run `ctest -L gui` on the Mac and on Windows, `winui_multi-select`
      especially, since it is new on Windows, and check WinUI's new Ctrl+A. The macOS AppKit,
      WinUI and GTK apps also still need a local look at the colon kind names (#208), the port
      drop (#206) and the shared automation ids (#214: Accessibility Inspector on the Mac,
      Accessibility Insights on Windows), and `diadraw_tests` in the Xcode build (#209).
- [ ] **Update the WinUI README.** Its "Not yet built" section says the app has not been run, but
      the Windows thread reported that it runs and its two GUI tests pass. Confirm, then rewrite
      that section, and the WinUI rows of `src/README.md`, which still say "not yet built" and
      "not yet compiled".
- [ ] **Windows ZIP and MSIX packages** (written, not built).
- [ ] **Build the WinUI app with the latest changes.** Since #4, many changes reached WinUI code
      or the shared canvas (among them rotate #9, the grid #17 and #19, views #31, splitters #37,
      multi-line names #60, the Help dialog #82, folding #83 and formatting #84), and CI, which
      would build it with the `windows-headless` preset, has not run since 2026-11-20 (see
      below). Build it on Windows and run its GUI tests.
- [ ] **Run the web app with the latest changes.** The web inspector and theme panel (#11, #12)
      and the Add drop-down (#4) were not run, because the web app needs the WASM module and the
      cloud has no emsdk (`npm run dev:web`).
- [ ] **Look over the new macOS panels by hand.** The inspector controls (#7, #8), the theme and
      styles panel (#10) and the End pop-up previews (#21, light and dark mode) were tested by
      script only, because the snapshot hook does not draw these controls.
- [ ] **Tauri on macOS**: needs Rust 1.77.2 or newer (the Mac has 1.68).
- [ ] **Publish the VS Code extension** (`vsce`, a publisher id).
- [ ] **Publish `@diadraw/wasm`** as an npm library (every package is private today).
- [ ] **Markdown outside the bundled plugins**: the GitHub Action that draws each `diadraw` block
      into an SVG for GitHub and GitLab, and the MkDocs / Python-Markdown extension. Both are
      "planned" in [the Markdown guide](guide/markdown.md#not-yet-supported).
- [ ] **Decide on the render server** that the README's vision still promises ("a render server
      later"): build it or take it out. (The Markdown plugins are done, #48.)

## End-to-end tests

The plan is [the end-to-end decision](decisions/end-to-end-tests-drive-every-app-as-a-person-does.md).
Steps 1 (shared automation ids, #214) and 2 (the shared interpreter and the web runs, #215 to
#219) are done.

- [ ] **The web app's 9 differing scenarios** (listed in the
      [e2e README](../src/apps/e2e/README.md#what-the-web-app-does-differently-today)): 4 depend on
      text measurement (fit, grid, multi-select, panels; the GTK app fails these in the cloud too),
      and 5 are wording or behaviour differences from the native apps (format, invalid-fields,
      rename, steps, styles). Make the apps agree, or decide which side is right.
- [ ] **GTK ids need GTK 4.22**: GTK shows the buildable id to AT-SPI only from 4.22, so
      Ubuntu 24.04's GTK 4.14 shows none (from #214; needed for step 4).
- [ ] **Step 3**: build the Tauri app, on Linux in the cloud first, then on the Mac.
- [ ] **Step 4**: GTK and Linux Tauri real input (the GTK canvas's accessible children, the
      dogtail helper and its adapter, under Xvfb).
- [ ] **Step 5**: macOS real input (the AppKit canvas's accessible children and the Mac2
      adapter). Needs the Mac.
- [ ] **Step 6**: Windows real input (the WinUI canvas's accessible children and the
      NovaWindows adapter). Needs a Windows machine. The decision doc still lists "the five
      steps the WinUI interpreter lacks", which #219 added; update it then.
- [ ] **Step 7**: the release gate and the CI matrix, with an in-process job that expects the
      known web differences (from #218). Waits on Actions billing.

## Documentation and website

- [ ] **Say that the docs and the website copy were written with AI**, in a short note that readers
      see on the site, in `docs/` and in the in-app guide.
- [ ] **Rate the text on each page.** A small widget on every docs and site page (for example
      "Was this page clear?" with a thumbs up or down and an optional comment) for feedback on
      the text quality. Today the only route is the general Give feedback form (a GitHub issue,
      `site/src/components/SocialIcons.astro`). Decide where the ratings go first: GitHub issues
      need an account, and a hosted form or endpoint is a new service.

## Development workflow

- [ ] **Fix GitHub Actions billing.** Since 2026-11-20 every CI job fails without starting
      ("recent account payments have failed or your spending limit needs to be increased"), still
      on `3a94661` (2026-12-12), so neither CI nor the GitHub Pages site (#32) is built.
- [ ] **Let the cloud build the C++ core and the WASM module without workarounds.** The
      e2e work (#214 to #219) built the core, the GTK app and the WASM module in the cloud with
      emsdk 6.0.10, but the pinned dependency tarballs still could not be downloaded through the
      proxy, so builds used git checkouts of the same tags (`FETCHCONTENT_SOURCE_DIR_*`). Make
      `cmake --workflow --preset core` (#74) fetch on its own, and install emsdk in the
      environment's setup script.
