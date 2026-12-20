# Backlog

Everything the plan in `docs/` promises that `main` does not do yet, plus a few natural next steps
marked _beyond plan_. This is the single list of open work: other documents link here instead of
keeping their own open-point lists. A copy is kept in a Claude Doc; this file is the source.

Checked against `main` at `9dec11b` (2026-12-17, after PR #247). When an item lands on `main`, take it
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
- [ ] **`order` hints from drags**. Today drags write only `pin` and `align`.
- [ ] **Real-time collaboration** on the operation log (planned for later).

## Layout

- [ ] **A runnable benchmark** again (`@diadraw/bench` was removed; only saved results remain),
      and a larger corpus (planned: a few hundred real diagrams).
- [ ] **A bounded grid for the lines between containers**: in a layered view whose containers
      flow different ways (`layout of`), the lines routed afterwards cost four to eight times as
      much, as `shortest_orthogonal_by`'s grid takes every box's sides (see
      [the decision](decisions/a-container-can-flow-its-own-way.md)). Keep its obstacles to the
      boxes between a line's ends, and time a nested mixed-direction view.

## Rendering and export

- [ ] **PDF writer**: gradients, filters and images in library art.
- [ ] **Inter in exported SVG and PNG.** Layout measures text in Inter and the apps ship it (#259),
      but an exported SVG only names the font, so a viewer without Inter draws a fallback, and
      PNG export (lunasvg) draws in the system's fonts. Embed a subset of Inter in exported SVG,
      and hand lunasvg the bundled file (`lunasvg_add_font_face_from_file`).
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

- [ ] **PlantUML state diagrams in the uml kinds' lines**: a transition is still a plain line with
      an open arrow and a choice a `decision`, where the Mermaid import writes `uml:transition` and
      `uml:decision` (see [the Mermaid decision](decisions/mermaid-import.md)).
- [ ] **DMN and CMMN beyond import**: export back to DMN and CMMN; DMN decision logic
      (decision tables, literal expressions) is reported, not drawn; a decision service's
      divider line is not drawn; a stage's and the case plan's decorators (`autocomplete`,
      `required`, …) are not drawn on containers; the native Add panels list neither library (nor
      `bpmn`). Lowering does not warn about `encapsulated` on a decision in no decision service:
      it needs a manifest key for a fact that holds only `in` a group of a given kind.
- [ ] **A command that strips import fields from a diagram** that is already open, for a file
      that will be edited as DiaDraw text and not sent back: draw.io's `drawio.*` properties
      (`id`, `style`, `label`, `key`, `keyWidth`, `nameWidth`, `anchor`, `attachment`, `layer`,
      `derived`) and Structurizr's `structurizr.style`. Today only the draw.io import can leave
      them out, and only at import time (File › Import Without draw.io Properties…,
      `--drawio-properties drop`; see [the draw.io decision](decisions/drawio-import-and-export.md)).
      PlantUML writes no prefixed field, so decide whether its plain C4 ones (`sprite`, `type`,
      `order`, `tags`) count. Also decide on `drawio.id`, which the import keeps because it holds
      the draw.io look. Per the platform parity rule: the CLI, MCP, and every app (macOS, GTK,
      WinUI, web).

## Language server

The planned set (diagnostics, outline, go to definition, hover, completion) is done.

- [ ] _Beyond plan:_ find references and code actions. (Formatting, rename and folding are
      done.)
- [ ] _Beyond plan:_ **completion, after its first version** ([the guide](guide/completion.md)):
      kinds of libraries the document does not use yet (accepting one adds its `use` line too),
      statement templates and ranking by what the person picks. (The Confluence macro's editor has
      completion since #247.)

## Apps and distribution

- [ ] **Build the macOS app on the shared script interpreter** (#219, merged without being
      compiled on the Mac): run `ctest -L gui` there. On Windows, #239 fixed the start-up crash
      that failed all 33 WinUI gesture tests; confirm they pass, `winui_multi-select` especially,
      and check WinUI's new Ctrl+A. The macOS AppKit,
      WinUI and GTK apps also still need a local look at the colon kind names (#208), the port
      drop (#206) and the shared automation ids (#214: Accessibility Inspector on the Mac,
      Accessibility Insights on Windows), and `diadraw_tests` in the Xcode build (#209).
- [ ] **Update the WinUI README.** Its "Not yet built" section says the app has not been run, but
      it builds by default on Windows since #238 and its gesture tests ran there for #239. Rewrite
      that section, and the WinUI rows of `src/README.md`, which still say "not yet built" and
      "not yet compiled".
- [ ] **Sign the release packages before 0.1.0.** 0.1.0 must ship with every app signed. The
      first release (v0.0.16, built by the Release workflow of #224, #280 and #283) is unsigned: macOS asks to allow the app in Privacy & Security, and
      Windows gets the portable ZIP only, with no MSIX. In one pass, add the secrets of the
      `release` environment on nullptr-soft/diadraw ([releasing.md](releasing.md#signing)):
      the Developer ID Application certificate and its identity, an App Store Connect API key for
      notarization, and a Windows code-signing certificate with the `DIADRAW_MSIX_PUBLISHER`
      variable. Then run the workflow by hand and check that the DMG is notarized and stapled and
      that the MSIX installs.
- [ ] **Look over the new macOS panels by hand.** The inspector controls (#7, #8), the theme and
      styles panel (#10) and the End pop-up previews (#21, light and dark mode) were tested by
      script only, because the snapshot hook does not draw these controls.
- [ ] **Publish the VS Code extension** (`vsce`, a publisher id).
- [ ] **Publish `@diadraw/wasm`** as an npm library (every package is private today).
- [ ] **Markdown outside the bundled plugins**: the GitHub Action that draws each `diadraw` block
      into an SVG for GitHub and GitLab, and the MkDocs / Python-Markdown extension. Both are
      "planned" in [the Markdown guide](guide/markdown.md#not-yet-supported).
- [ ] **Help, after its first step** ([the Help design](design/help.md)): #229 opens the
      website's pages from every app's Help. Still to come: the Help pane with an offline bundle
      in each package (phase 2), search and F1 on a word (3), a tutorial that checks (4), "Learn
      more" on diagnostics (5), and answers to the design's open questions 1 and 3 to 9.
- [ ] **Decide on the render server** that the README's vision still promises ("a render server
      later"): build it or take it out. (The Markdown plugins are done, #48.)

## End-to-end tests

The plan is [the end-to-end decision](decisions/end-to-end-tests-drive-every-app-as-a-person-does.md).
Steps 1 (shared automation ids, #214) and 2 (the shared interpreter and the web runs, #215 to
#219) are done.

- [ ] **Step 3**: build the Tauri app on the Mac (after a Rust update; the steps are in the
      [desktop README](../src/apps/desktop/README.md#macos)). It builds and runs on Linux since
      #265, where WebKitGTK shows the HTML ids to AT-SPI.
- [ ] **Step 4**: GTK and Linux Tauri real input (the GTK canvas's accessible children, the
      AT-SPI helper and its adapter, under Xvfb). Begun: the canvas items, the helper and the GTK
      adapter for the canvas commands, Add, undo and typing (11 scenarios pass). Still to do: the
      properties and style panels, views, Steps, folding and the menus' dialogs on GTK, and the
      Linux Tauri app once step 3 builds it.
- [ ] **Step 5**: macOS real input (the AppKit canvas's accessible children and the Mac2
      adapter). Needs the Mac.
- [ ] **Step 6**: Windows real input (the WinUI canvas's accessible children and the
      NovaWindows adapter). Needs a Windows machine. The decision doc still lists "the five
      steps the WinUI interpreter lacks", which #219 added; update it then.
- [ ] **Step 7**: the release gate and the CI matrix, with an in-process job that expects the
      known web differences (from #218). Waits on Actions billing.

## Documentation and website

- [ ] **A keyword reference**: one page that lists every DSL keyword with what it means and a
      link to where [dsl.md](dsl.md) explains it, including the contextual keywords (`note`,
      `text`, `box`, `legend`, `around`) and the words that are keywords only in a selector or
      after another word. Today they are spread over `dsl.md` and the guides. English page only;
      the translations follow in their own pull request.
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
      on `9dec11b` (2026-12-15), so neither CI nor the GitHub Pages site (#32) is built.
- [ ] **Let the cloud build the C++ core and the WASM module without workarounds.** The
      e2e work (#214 to #219) built the core, the GTK app and the WASM module in the cloud with
      emsdk 6.0.10, but the pinned dependency tarballs still could not be downloaded through the
      proxy, so builds used git checkouts of the same tags (`FETCHCONTENT_SOURCE_DIR_*`). Make
      `cmake --workflow --preset core` (#74) fetch on its own, and install emsdk in the
      environment's setup script.
