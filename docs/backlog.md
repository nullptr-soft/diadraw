# Backlog

Everything the plan in `docs/` promises that `main` does not do yet, plus a few natural next steps
marked _beyond plan_. This is the single list of open work: other documents link here instead of
keeping their own open-point lists. A copy is kept in a Claude Doc; this file is the source.

Checked against `main` at `a46feb8` (2026-11-26, after PR #87). When an item lands on `main`, take it
off this list; the history of done work is in the git log and the pull requests.

## DSL

- [ ] **Multi-file models** (`import`). Today `use` only loads libraries.
- [ ] **Lines and arrows between decorations** (notes, text, boxes).
- [ ] **Root-anchored references**, so an edit can always name an element. When a reconnected
      end's target is hidden by a nested name (inside `shop { … }`, a top-level `db` is hidden by
      `shop.db`), the file is reprinted instead of patched. A root-anchored form would keep that
      edit a minimal patch (from the reconnect work, `c840ea5`).
- [ ] **Compartments for `uml.component`**: its provided and required interfaces as `provided` and
      `required` lines, drawn for a component with children too (a component that holds others is
      drawn as a container today, which shows no compartments). Left out of #126 for that reason.
- [ ] **Stereotype tagged values** in a compartment of their own (from #126).
- [ ] **Compartment lines on an element a style rule draws as a container or a table** are dropped
      without a message: `style t { shape table }` on an element with compartment lines and
      children, or any styled container with them. The table rule (#128) follows the kind's
      `shape` only. Either draw the lines, or check against the shape after style rules and report
      them (principle 4).
- [ ] **A DSL kind's compartment options**: `compartment` declares a name only; a title, an
      always-shown empty compartment and the corner placement are manifest-only (from #126).

## Canvas editing

- [ ] **Drop an edge end onto a port.** Reconnecting on the canvas attaches the end to the element;
      ports can still be set only in the text.
- [ ] **Reparent**: move an element into another container.
- [ ] **Theme and styles panel in the Windows (WinUI) app.** It has the side panel and the
      inspector with its controls now (not yet built on Windows), but not the document's theme and
      `style` blocks panel the other apps show while nothing is selected, so the `styles` and
      `invalid-fields` gesture scripts do not run there yet.
- [ ] **Drag decorations**: moving a note, text or box on the canvas does not write its new `at`
      back to the text.
- [ ] **Sequence views on the canvas** (messages, frames, activations). Today they are text-only.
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
- [ ] **The 945 draw.io shapes drawn in code** (floor-plan walls and doors, AWS groups, arrows,
      mock-ups, 3D servers).
  - [ ] **The iOS push pin** (`mxgraph.ios.iPin`), first: draw.io's kanban template pins its
        cards with it, and an import draws each pin as a plain icon box. draw.io draws a round
        head in a gradient from `fillColor2` to `fillColor3` over a needle in `strokeColor`. It
        needs a new base shape, so it is a DSL change too (from #162).
- [ ] **Every compartment in the draw.io export**: draw.io's class box has two sections, so a class's
      `parameter`, an enumeration's `attribute`, a state's `behavior` and a document kind's own
      compartments are not exported (from #126).

## Import

- [ ] **Mermaid beyond flowcharts**: sequence, class, state, ER and the other diagram types.
- [ ] **Mermaid per-subgraph direction.**
- [ ] **BPMN**: associations to flows, data associations to process properties, choreography
      participant bands.
- [ ] **DMN and CMMN** (separate metamodels; judged expensive).
- [ ] **draw.io edge styles on import**: an edge's `curved`, `rounded` and `dashPattern` (and
      draw.io's double line, `shape=link`) are dropped, so imported pages draw curves straight,
      corners sharp and every dash plain. DiaDraw draws and exports these keys since the line-ends
      work (#20); importing them changes how existing imported pages render, so it needs a decision
      and new corpus snapshots.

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
      so that it keeps up with the grammar and works in files that do not parse.

## Apps and distribution

- [ ] **Update the WinUI README.** Its "Not yet built" section says the app has not been run, but
      the Windows thread reported that it runs and its two GUI tests pass. Confirm, then rewrite
      that section.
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
- [ ] **Decide on the render server** that the README's vision still promises ("a render server
      later"): build it or take it out. (The Markdown plugins are done, #48.)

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
      on `a46feb8`, so neither CI nor the GitHub Pages site (#32) is built.
- [ ] **Let the cloud build the C++ core and the WASM module.** This session's cloud
      environment is still refused downloads from github.com and codeload.github.com (403), so
      `cmake --workflow --preset core` (#74) cannot fetch its dependencies; allow both hosts in the
      environment's network policy. There is no emsdk either, so `npm run typecheck`, `npm test`
      and the web app cannot run.
