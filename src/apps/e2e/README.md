# End-to-end tests

Runs the shared scenarios in [`src/apps/shell-tests`](../shell-tests) against a DiaDraw app the
way a person uses it: real mouse moves, presses and drags, key presses and typing. Every app has
to write the same log as the `.expected` file, which the shared interpreter writes in process.
The design is in
[docs/decisions/end-to-end-tests-drive-every-app-as-a-person-does.md](../../../docs/decisions/end-to-end-tests-drive-every-app-as-a-person-does.md).

Today it drives the web app in Chromium through Playwright, in two ways: with real input
(`--platform web`), and in process (`--platform web-in-process`, below), where the app's test
build runs each script with the shared interpreter; and the desktop app, the web app in Tauri,
in process through tauri-driver (`--platform tauri-in-process`, below). The retired native apps'
interpreters and the GTK app's adapter went with them.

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
no settings, and the tour offered already, so the offer to a newcomer takes no room from the
canvas) on a share link that holds the scenario's document, and prints one line per scenario.
Each log goes to `src/apps/e2e/results/web/<name>.log`, and where it differs from the expected
one, the difference to `<name>.diff` (`-` expected, `+` written). The exit status is 1 when a
scenario failed.

A scenario whose commands the adapter cannot perform yet is reported as **not runnable yet**,
apart from the failures, and is not run: skipping a step would change everything after it.

## In-process runs

```bash
npm run build:e2e -w @diadraw/web            # the test build, in src/apps/web/dist-e2e
npm run e2e -- --platform web-in-process     # every scenario, in about a minute
```

The web app's test build (`vite build --mode e2e`) has a hook the other builds leave out:
`window.diadrawRunScript(script)` runs a script on the page and resolves to its log. It runs the
shared interpreter (`diadraw/canvas/script.hpp`, through the WebAssembly module) against a shell written for the web app
([`src/apps/web/src/script-shell.ts`](../web/src/script-shell.ts)), which performs each gesture as
synthetic events on the app's controls, found by the same automation ids, and lets the app draw
between steps. It takes no focus and no real mouse, so it is the quick check of a change; the
real-input run is the one that proves a person can do it. Both write their logs to
`results/<platform>/`, and the web app's differences below show in both.

## The desktop app (Tauri)

```bash
npm run build:e2e -w @diadraw/desktop               # the app on the web's test build (debug)
cargo install tauri-driver --locked                 # once
npm run e2e -- --platform tauri-in-process          # every scenario
```

The desktop app is the web app in Tauri, so it runs the same in-process scripts, in the webview it
ships on each system and with its own Tauri code (files, windows, native menus, the system's
dialogs) around them. `build:e2e` builds it in debug, on `dist-e2e`, with
[`tauri.e2e.conf.json`](../desktop/src-tauri/tauri.e2e.conf.json); the adapter
([`src/tauri/adapter.ts`](src/tauri/adapter.ts)) starts
[tauri-driver](https://v2.tauri.app/develop/tests/webdriver/), which starts the app and passes
WebDriver commands to the webview's own driver, and runs each scenario in the app's window, on a
share link holding its document, after clearing the window's storage.

- **Linux**: tauri-driver uses `WebKitWebDriver` (`sudo apt-get install webkit2gtk-driver`). Under
  a virtual display, `xvfb-run -a npm run e2e -- --platform tauri-in-process`. On 2026-12-26 all 44
  scenarios pass (WebKitGTK 2.52, Ubuntu 24.04).
- **Windows**: tauri-driver uses `msedgedriver.exe` of the WebView2 version installed; give its
  path with `--native-driver`. The CI job fetches the matching one with
  [msedgedriver-tool](https://github.com/chippers/msedgedriver-tool). On 2026-12-26 all 44
  scenarios pass (WebView2 on Windows 11, a 1536 × 864 screen at 125 %).
- The app starts with the properties panel open only in a window at least 1400 CSS pixels wide, and
  the scenarios expect it open. The in-process runs open and pin it before each script, so they
  pass in a narrower window too, such as on a small screen.
- **macOS** has no WebDriver for WKWebView. The web app's runs cover the code there, Safari (the
  same WebKit) covers the engine, and the desktop app's own parts are checked by hand.

The system's dialogs are not the page's, so a script could not answer the desktop app's questions
(Clear canvas, replace an unsaved diagram): the test build answers them yes, as it does
`window.confirm` in the browser (`answers` in `files.ts`). Real input in the desktop app (through
tauri-driver's actions, or AT-SPI on Linux) is a later step.

## How the web adapter performs each command

It finds things by the shared automation ids ([tools/automation/ids.json](../../../tools/automation/ids.json))
and by the canvas's accessible items: every element and line is a `treeitem` with the id
`item.<id>`, its name as its label, and `aria-selected`.

| Command                                                                                       | What it does                                                                                                                                        |
| --------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------- |
| `select`, `add-select`                                                                        | clicks the element's middle (for a container, the point nearest it where the container itself shows) or the line's label (with Ctrl, or ⌘ on a Mac) |
| `drag`, `resize`, `band`                                                                      | presses, moves in five steps and lets go (Alt for `option`, Ctrl for `command`, Shift for a band's fifth word); a corner is `corner.2`              |
| `rotate`                                                                                      | selects, then drags `rotate-handle` that many degrees round the middle of the box                                                                   |
| `fit`                                                                                         | selects, then double-clicks `corner.0`                                                                                                              |
| `connect`, `reconnect`                                                                        | drags `connect-handle`, `source-end` or `target-end` to the other element or line                                                                   |
| `drag-end`                                                                                    | drags `source-end` or `target-end` by a distance in diagram units, to a place on its box or into it                                                 |
| `rename`, `relabel`                                                                           | double-clicks, types over the name, commits with Ctrl+Enter (a name) or Enter (a label)                                                             |
| `select-group`, `rename-group`                                                                | clicks or double-clicks a group's frame just inside a corner; the title is typed and committed with Enter                                           |
| `group-selection`, `type-title`, `ungroup`                                                    | the Edit menu's commands, and the title field that the first opens                                                                                  |
| `layer`                                                                                       | the Diagram menu's `layer first`, `last` or `same`, with a tag after it for all that have it; `layer release` is Let the layout place it            |
| `reorder up`, `down`, `in`, `out`                                                             | the command of Edit › Order that moves what is selected in the text                                                                                 |
| `delete`, `delete-selection`, `select-all`                                                    | the Delete key and Ctrl+A on the canvas                                                                                                             |
| `set`, `enter`                                                                                | types into `element.<f>`, `relationship.<f>` or `style.<f>`, whichever shows; `set` commits with Enter (or Tab)                                     |
| `add`                                                                                         | types the kind's name into Find (`add-search`) and clicks `add.<kind>`                                                                              |
| `connectors`, `draw-line`, `open-inside`                                                      | selects the item and clicks the command, answering its question                                                                                     |
| `new-view`, `new-sequence-diagram`, `rename-view`, `remove-view`                              | the View actions picker (`view-actions`)                                                                                                            |
| `move-view up`, `down`                                                                        | the same picker's commands that move the view shown among the views                                                                                 |
| `remove-scenario`                                                                             | the same picker's command for the scenario that the view shown draws, answering its question                                                        |
| `remove-theme`                                                                                | the button **Remove theme** under Advanced in the diagram's properties                                                                              |
| `add-kind`, `remove-kind`                                                                     | **Add kind** under Kinds in the diagram's properties, with a name and what it is built on, and the − beside a kind                                  |
| `add-import`, `remove-import`                                                                 | **Add import** under Imports in the diagram's properties, with a library's or a file's name, and the − beside an import                             |
| `scenario-title`                                                                              | types into the Steps panel's `scenario-title` field and presses Enter                                                                               |
| `clear-canvas`, `remove-import-properties`                                                    | the Diagram menu's items                                                                                                                            |
| `rename-at`, `rename-selected`                                                                | F2 in the text or on the canvas, answering its question                                                                                             |
| `type`, `caret`                                                                               | Ctrl+End and typing, or Ctrl+Home and the arrow keys, in the text pane                                                                              |
| `fold`, `folds`                                                                               | the text pane's fold markers, by the line number beside them                                                                                        |
| `steps` and the step commands                                                                 | the Steps panel: its rows are a tree (`aria-level`, `aria-selected`), and its buttons                                                               |
| `undo`, `redo`, `format`, `grid`, `guides`, `indent`, `wrap`, `text-pane`, `properties-panel` | their buttons and pickers, opening their menu first                                                                                                 |

The richer fields are used through their parts: tags as chips (removed with their ×, added by
pasting and Enter), properties as rows of a key and a value, a style as Clear style and then
Other, style blocks one by one, and a colour through Custom…, whose system colour picker is
filled in as a person would type the colour.

Three things the scripts' logs expect (written first by the retired native apps) that a person
cannot do quite the same way in the web app:

- **The status bar.** The logs keep a message until the text changes; the web app shows it for
  2.5 s. The adapter writes the logged line: the last message shown since the text last changed,
  else what the diagnostics say.
- **`enter`** types into a field without committing it. In the web app leaving a field commits
  it, so before the next step the adapter abandons what it typed with Escape, unless the field
  is outlined as invalid (then the app refuses the commit and keeps the text).
- **A point beyond the canvas** (`band -1000 -1000 5000 5000`) is taken to the nearest edge of
  the drawing, where a person's mouse would stop.

## What the web app does differently today

Nothing, on 2026-12-18: all 34 scenarios pass in process, and with real input all of them but
`completion`, which the adapter cannot run yet. The four that depend on text measurement (fit,
grid, multi-select, panels) pass in Chromium in the cloud container.
