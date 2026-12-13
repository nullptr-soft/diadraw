# End-to-end tests

Runs the shared scenarios in [`src/apps/shell-tests`](../shell-tests) against a DiaDraw app the
way a person uses it: real mouse moves, presses and drags, key presses and typing. Every app has
to write the same log as the `.expected` file, which the native shells' interpreters already
write. The design is in
[docs/decisions/end-to-end-tests-drive-every-app-as-a-person-does.md](../../../docs/decisions/end-to-end-tests-drive-every-app-as-a-person-does.md).

Today it drives the web app in Chromium through Playwright, in two ways: with real input
(`--platform web`), and in process (`--platform web-in-process`, below), where the app's test
build runs each script with the interpreter the native apps use. The native apps' adapters
(AT-SPI for GTK, Appium Mac2 for macOS, NovaWindows for Windows) come in later steps.

## Running it

The web app has to be built first (it needs the core as WebAssembly):

```bash
npm run build -w @diadraw/wasm      # needs emsdk (see src/README.md)
npm run build -w @diadraw/web
npm run e2e                         # every scenario
npm run e2e -- gestures undo        # some of them
npm run e2e -- --headed --slow-mo 300 gestures   # watch it
npm run e2e -- --url http://localhost:5173/      # an app already served (npm run dev:web)
```

It serves `src/apps/web/dist` itself, opens each scenario in a fresh browser context (no drafts,
no settings) on a share link that holds the scenario's document, and prints one line per
scenario. Each log goes to `src/apps/e2e/results/web/<name>.log`, and where it differs from the
expected one, the difference to `<name>.diff` (`-` expected, `+` written). The exit status is 1
when a scenario failed.

A scenario whose commands the adapter cannot perform yet is reported as **not runnable yet**,
apart from the failures, and is not run: skipping a step would change everything after it.

## In-process runs

```bash
npm run build:e2e -w @diadraw/web            # the test build, in src/apps/web/dist-e2e
npm run e2e -- --platform web-in-process     # every scenario, in about a minute
```

The web app's test build (`vite build --mode e2e`) has a hook the other builds leave out:
`window.diadrawRunScript(script)` runs a script on the page and resolves to its log. It runs the
shared interpreter (`diadraw/canvas/script.hpp`, the one the native apps run, through the
WebAssembly module) against a shell written for the web app
([`src/apps/web/src/script-shell.ts`](../web/src/script-shell.ts)), which performs each gesture as
synthetic events on the app's controls, found by the same automation ids, and lets the app draw
between steps. It takes no focus and no real mouse, so it is the quick check of a change; the
real-input run is the one that proves a person can do it. Both write their logs to
`results/<platform>/`, and the web app's differences below show in both.

## How the web adapter performs each command

It finds things by the shared automation ids ([tools/automation/ids.json](../../../tools/automation/ids.json))
and by the canvas's accessible items: every element and line is a `treeitem` with the id
`item.<id>`, its name as its label, and `aria-selected`.

| Command                                                                             | What it does                                                                                                                                        |
| ----------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------- |
| `select`, `add-select`                                                              | clicks the element's middle (for a container, the point nearest it where the container itself shows) or the line's label (with Ctrl, or ⌘ on a Mac) |
| `drag`, `resize`, `band`                                                            | presses, moves in five steps and lets go (Alt for `option`, Shift for a band's fifth word); a corner is `corner.2`                                  |
| `fit`                                                                               | selects, then double-clicks `corner.0`                                                                                                              |
| `connect`, `reconnect`                                                              | drags `connect-handle`, `source-end` or `target-end` to the other element                                                                           |
| `rename`, `relabel`                                                                 | double-clicks, types over the name, commits with Ctrl+Enter (a name) or Enter (a label)                                                             |
| `delete`, `delete-selection`, `select-all`                                          | the Delete key and Ctrl+A on the canvas                                                                                                             |
| `set`, `enter`                                                                      | types into `element.<f>`, `relationship.<f>` or `style.<f>`, whichever shows; `set` commits with Enter (or Tab)                                     |
| `add`                                                                               | types the kind's name into Find (`add-search`) and clicks `add.<kind>`                                                                              |
| `connectors`, `draw-line`, `open-inside`                                            | selects the item and clicks the command, answering its question                                                                                     |
| `new-view`, `rename-view`, `remove-view`                                            | the View actions picker (`view-actions`)                                                                                                            |
| `rename-at`, `rename-selected`                                                      | F2 in the text or on the canvas, answering its question                                                                                             |
| `type`, `caret`                                                                     | Ctrl+End and typing, or Ctrl+Home and the arrow keys, in the text pane                                                                              |
| `fold`, `folds`                                                                     | the text pane's fold markers, by the line number beside them                                                                                        |
| `steps` and the step commands                                                       | the Steps panel: its rows are a tree (`aria-level`, `aria-selected`), and its buttons                                                               |
| `undo`, `redo`, `format`, `grid`, `indent`, `wrap`, `text-pane`, `properties-panel` | their buttons and pickers, bringing their ribbon tab to the front first                                                                             |

The richer fields are used through their parts: tags as chips (removed with their ×, added by
pasting and Enter), properties as rows of a key and a value, a style as Clear style and then
Other, style blocks one by one, and a colour through Custom…, whose system colour picker is
filled in as a person would type the colour.

Three things the native interpreters do that a person cannot do quite the same way in the web
app:

- **The status bar.** The native apps keep a message until the text changes; the web app shows
  it for 2.5 s. The adapter writes the native line: the last message shown since the text last
  changed, else what the diagnostics say.
- **`enter`** types into a field without committing it. In the web app leaving a field commits
  it, so before the next step the adapter abandons what it typed with Escape, unless the field
  is outlined as invalid (then the app refuses the commit and keeps the text, as the native
  shells keep it).
- **A point beyond the canvas** (`band -1000 -1000 5000 5000`) is taken to the nearest edge of
  the drawing, where a person's mouse would stop.

## What the web app does differently today

On 2026-12-12, 23 of the 32 scenarios pass. The others show where the web app and the native
apps part, which is what these tests are for:

| Scenarios                       | Difference                                                                                                                                                               |
| ------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| fit, grid, multi-select, panels | Positions and sizes come from each platform's text measurement (the GTK app fails these four in the cloud container too)                                                 |
| format                          | The diagnostics say `1 error, first on line …`; the native apps say `1 error(s), …`                                                                                      |
| invalid-fields                  | The Compartments field's own check says `"tag" cannot name a compartment: …` where the native apps show the core's message                                               |
| rename                          | Rename Element with nothing at the cursor says why in the status bar; the native apps say nothing                                                                        |
| steps                           | A refused step keeps the text typed in its row; the native apps put the step's text back                                                                                 |
| styles                          | Style and theme blocks are written on one line and an emptied `style relationship {}` stays; theme keys for a theme that is not declared are ignored rather than refused |
