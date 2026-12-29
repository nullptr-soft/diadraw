# Backlog

Everything the plan in `docs/` promises that `main` does not do yet, plus a few natural next steps
marked _beyond plan_. This is the single list of open work: other documents link here instead of
keeping their own open-point lists. A copy is kept in a Claude Doc; this file is the source.

Checked against `main` at `79863b0` (2026-12-28, after PR #532). When an item lands on `main`, take it
off this list; the history of done work is in the git log and the pull requests. Items marked
_In progress_ have an open pull request or a design under way.

## DSL

- [ ] **Compartments for `uml:component`**: its provided and required interfaces as `provided` and
      `required` lines, drawn for a component with children too (a component that holds others is
      drawn as a container today, which shows no compartments). Left out of #126 for that reason.
      The ball-and-socket notation for the same interfaces is done (#324, #329 to #331).
- [ ] **Stereotype tagged values** in a compartment of their own (from #126).
- [ ] **Compartment lines on an element a style rule draws as a container or a table** are dropped
      without a message: `style t { shape table }` on an element with compartment lines and
      children, or any styled container with them. The table rule (#128) follows the kind's
      `shape` only. Either draw the lines, or check against the shape after style rules and report
      them (principle 4).
- [ ] **Decide on principle 8 for the cloud imports**: the PlantUML and Structurizr imports read
      AWS and Google Cloud names into the `aws` and `gcp` kinds from hard-coded tables, because a
      manifest mapping cannot carry a kind, shape, category and classifier yet. Either name this
      as an exception in [dsl-principles.md](dsl-principles.md) or add such a mapping (from #194
      and #205). Also open: whether the retired `plantuml-aws` and `plantuml-gcp` libraries stay
      a warning or become an error.
- [ ] **A DSL kind's compartment options**: `compartment` declares a name only; a title, an
      always-shown empty compartment and the corner placement are manifest-only (from #126).

## Canvas editing

- [ ] **Real-time collaboration** on the operation log (planned for later). _In progress:_ a
      design is waiting on Andriy's answers.
- [ ] **Equal spacing for the alignment guides.** Variant A, the span guides, is merged (#314),
      and B and C (#315, #316) are closed. Variant D (#320) adds snapping to even gaps with the
      neighbours, and is still open against #314's branch: retarget it to `main` and merge it, or
      close it.
- [ ] **Turn a box into a group, and a group into a box** (_beyond plan_). A view's `box` frames
      elements in one picture, and a group puts them together in the model. An inspector command
      on each would swap one for the other when the first pick was wrong: Make It a Group writes
      the framed elements into a group and removes the box, and Make It a Box does the reverse in
      the current view. Noted while redesigning how the palette offers decorations (2026-12-26);
      not planned yet.

## Layout

- [ ] **The overlapping lines that are left.** #323 draws lines that share a track side by side,
      which took the overlapping pairs in 99 showcase and corpus views from 116 to 9. Most of the
      9 end on round BPMN shapes, whose ends the pass does not move. Crossings that the overlaps
      used to hide now show (`diadraw-bench --large`: 1,368 to 1,506).
- [ ] **Put elements in one layer, or the first or the last, from the view.** _In progress:_
      #360, open since 2026-12-23. It changes what `align a b` with no axis means (from
      `horizontally` to "in one layer"), which Andriy has to confirm.
- [ ] **A bounded grid for the lines between containers**: in a layered view whose containers
      flow different ways (`layout of`), the lines routed afterwards cost four to eight times as
      much, as `shortest_orthogonal_by`'s grid takes every box's sides (see
      [the decision](decisions/a-container-can-flow-its-own-way.md)). Keep its obstacles to the
      boxes between a line's ends, and time a nested mixed-direction view.
- [ ] **Arrows between decorations round what they cross**: `memo -> db` is drawn straight
      between the two outlines, over any box in between. Route it round the boxes (after the
      layout, without moving them), and end it on an ellipse's or a cylinder's outline rather than
      its box ([the decision](decisions/an-arrow-joins-a-decoration-in-its-view.md)).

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
      `required`, …) are not drawn on containers; Add lists neither library (nor `bpmn`). Lowering does not warn about `encapsulated` on a decision in no decision service:
      it needs a manifest key for a fact that holds only `in` a group of a given kind.
- [ ] **A command that strips import fields from a diagram** that is already open, for a file
      that will be edited as DiaDraw text and not sent back: draw.io's `drawio.*` properties
      (`id`, `style`, `label`, `key`, `keyWidth`, `nameWidth`, `anchor`, `attachment`, `layer`,
      `derived`) and Structurizr's `structurizr.style`. Today only the draw.io import can leave
      them out, and only at import time (File › Import Without draw.io Properties…,
      `--drawio-properties drop`; see [the draw.io decision](decisions/drawio-import-and-export.md)).
      PlantUML writes no prefixed field, so decide whether its plain C4 ones (`sprite`, `type`,
      `order`, `tags`) count. Per the platform parity rule: the CLI, MCP, the web app and the desktop
      app.

## Language server

The planned set (diagnostics, outline, go to definition, hover, completion) is done.

- [ ] _Beyond plan:_ find references and code actions. (Formatting, rename and folding are
      done.)
- [ ] _Beyond plan:_ **completion, after its first version** ([the guide](guide/completion.md)):
      kinds of libraries the document does not use yet (accepting one adds its `import` line too),
      statement templates and ranking by what the person picks. (The Confluence macro's editor has
      completion since #247.)

## Apps and distribution

- [ ] **Try the interface controls in the web app** with the WASM build: Edit › Add Provided
      Interface, Add Required Interface and Provided ⇄ Required (#329), dropping a socket on a ball
      (#330), and the `interfaces` and `interface-join` gesture tests.
- [ ] **Drop the retired apps' columns from the data files**: the `apps` column of
      `src/host/data/commands.txt` ([the decision](decisions/menus-and-commands-are-described-once.md))
      and the Windows column of `canvas-help.txt` still name the macOS, GTK and Windows apps. The
      web app parses both, so change the files and their readers (`commands.ts`, `canvas-help.ts`)
      together.
- [ ] **Sign the release packages before 0.1.0.** 0.1.0 must ship with every app signed. The
      first release (v0.0.16, built by the Release workflow of #224, #280 and #283) is unsigned: macOS asks to allow the app in Privacy & Security, and
      Windows gets the portable ZIP only, with no MSIX. In one pass, add the secrets of the
      `release` environment on nullptr-soft/diadraw ([releasing.md](releasing.md#signing)):
      the Developer ID Application certificate and its identity, an App Store Connect API key for
      notarization, and a Windows code-signing certificate with the `DIADRAW_MSIX_PUBLISHER`
      variable. Then run the workflow by hand and check that the DMG is notarized and stapled and
      that the MSIX installs.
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
#219) are done, and so is step 3: the Tauri app builds on the Mac and on Windows (#478).

- [ ] **Step 4**: Linux real input in the desktop app (the AT-SPI helper and its adapter, under
      Xvfb, which WebKitGTK serves the HTML ids to). The GTK adapter it began with went with the GTK
      app.
- [ ] **Step 5**: macOS real input in the desktop app (the Mac2 adapter). Needs the Mac.
- [ ] **Step 6**: Windows real input in the desktop app (the NovaWindows adapter, WebView2 under
      UI Automation). Needs a Windows machine.
- [ ] **Step 7**: the release gate and the CI matrix, with an in-process job that expects the
      known web differences (from #218). Waits on Actions billing.

## Documentation and website

- [ ] **A keyword reference**: one page that lists every DSL keyword with what it means and a
      link to where [the DSL reference](dsl/README.md) explains it, including the contextual keywords (`note`,
      `text`, `box`, `legend`, `around`) and the words that are keywords only in a selector or
      after another word. Today they are spread over the DSL reference's chapters and the guides. English page only;
      the translations follow in their own pull request.
- [ ] **Bring the guides and the website up to date** with the current editor and DSL.
      _In progress:_ #392, open since 2026-12-24.
- [ ] **Explain containers, parents and group membership** in a DSL reference chapter
      (`docs/dsl/containers.md`). _In progress:_ #514, open since 2026-12-27.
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
      on `79863b0` (2026-12-28), so neither CI nor the GitHub Pages site (#32) is built.
- [ ] **Let the cloud build the C++ core and the WASM module without workarounds.** The
      e2e work (#214 to #219) built the core and the WASM module in the cloud with
      emsdk 6.0.10, but the pinned dependency tarballs still could not be downloaded through the
      proxy, so builds used git checkouts of the same tags (`FETCHCONTENT_SOURCE_DIR_*`). Make
      `cmake --workflow --preset core` (#74) fetch on its own, and install emsdk in the
      environment's setup script.
