# End-to-end tests

Runs the shared scenarios in [`src/apps/shell-tests`](../shell-tests) against a DiaDraw app the
way a person uses it: real mouse moves, presses and drags, key presses and typing. Every app has
to write the same log as the `.expected` file, which the native shells' interpreters already
write. The design is in
[docs/decisions/end-to-end-tests-drive-every-app-as-a-person-does.md](../../../docs/decisions/end-to-end-tests-drive-every-app-as-a-person-does.md).

Today it drives the web app in Chromium through Playwright, in two ways: with real input
(`--platform web`), and in process (`--platform web-in-process`, below), where the app's test
build runs each script with the interpreter the native apps use; and the GTK app with real input
under a virtual display (`--platform gtk`, below). The macOS and Windows adapters (Appium Mac2,
NovaWindows) come in later steps.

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

## The GTK runs' Linux system

GTK shows a widget's buildable id, which the app sets to its automation id, to AT-SPI only from
GTK 4.22; Ubuntu 24.04's GTK 4.14 answers every `AccessibleId` with an empty string. So the GTK
runs happen in an Ubuntu 26.04 image (GTK 4.22, gtkmm, Xvfb, the AT-SPI bus, PyGObject's
libatspi, xdotool and Node 22 from nodejs.org) that [`gtk/run.sh`](gtk/run.sh) builds from [`gtk/Dockerfile`](gtk/Dockerfile) and
runs with this checkout at `/src/diadraw`. Every command runs under Xvfb with a D-Bus session and
the accessibility bus, which [`gtk/session.sh`](gtk/session.sh) starts.

```bash
src/apps/e2e/gtk/run.sh check-ids   # build the app in the image, start it, check AT-SPI shows its ids
src/apps/e2e/gtk/run.sh build       # only build it (the dev preset, without the unit tests)
src/apps/e2e/gtk/run.sh             # a shell in the image
src/apps/e2e/gtk/run.sh <command…>  # any command
```

It needs Docker with BuildKit (buildx). The build goes to `../diadraw-build/gtk-e2e` beside the
checkout (in the image, `/src/diadraw-build`), apart from a build against the host's GTK; on
Linux the container runs as the caller, so the files stay theirs. A proxy's variables and its CA
bundle (`$SSL_CERT_FILE`, a path without spaces) are passed on to the image's build and to the
container. On Docker Desktop for macOS a proxy at `127.0.0.1` is the Linux VM's, not the Mac's:
use `host.docker.internal` there. `$DIADRAW_CMAKE_ARGS` adds CMake options, such as
`-DFETCHCONTENT_SOURCE_DIR_MINIZ=/src/diadraw-build/deps/miniz-src` for a dependency the network
cannot download; its paths are the image's, under the two mounts. Ids that
are not in `tools/automation/ids.json` (`button`, `button_stack`) come from GTK's own widget
templates, so the GTK adapter matches ids exactly.

## Real input on the GTK app

```bash
src/apps/e2e/gtk/run.sh build                                          # the app, in the image
src/apps/e2e/gtk/run.sh node src/apps/e2e/src/cli.ts --platform gtk    # every scenario it can run
src/apps/e2e/gtk/run.sh node src/apps/e2e/src/cli.ts --platform gtk gestures fit
```

The adapter ([`src/gtk/adapter.ts`](src/gtk/adapter.ts)) starts the app for each scenario on a copy
of its document, with settings and data folders of its own, and talks to a helper,
[`gtk/helper.py`](gtk/helper.py), one JSON request and answer per line. The helper finds controls
and canvas items through AT-SPI by their automation ids (libatspi through PyGObject, which is what
dogtail's tree wraps) and performs the input with xdotool, which synthesizes it through XTest, so
every press, drag and key goes through the X server and GTK's own event handling. dogtail's own
input goes through AT-SPI's device event controller instead, which in Ubuntu 26.04's at-spi2-core
answers but moves nothing on X11, so the helper does not use dogtail. Under Xvfb there is no
window manager: the helper makes the window as big as the screen (1600 × 1000), as a person would
to see the canvas beside the open panels.

The canvas's elements, lines and the selection's handles are accessible children of the drawing,
each with its automation id (`item.<id>`, `connect-handle`, `corner.<n>`, `source-end`,
`target-end`, `rotate-handle`), its name, whether it is selected, and its bounds: the shared canvas
lists them (`Canvas::accessible_items`) and the GTK app wraps each in a `GtkAccessible`. An
element's middle and a line's bounds are where the in-process scripts press, so a real press
lands where theirs does. Two things about GTK's positions: it answers only window coordinates
(its screen coordinates are always 0, 0), so the helper adds the X window's position; and it counts
them from the window's own bounds, which start at minus the window's CSS margin (-5, -5), while
the content starts that margin inside the X window, so the helper moves every point in by twice it.

| Command                                    | What it does                                                                               |
| ------------------------------------------ | ------------------------------------------------------------------------------------------ |
| `select`, `add-select`                     | clicks the item's middle (with Ctrl for `add-select`)                                      |
| `drag`, `resize`, `band`                   | presses, moves in five steps and lets go (Alt for `option`, Shift for a band's fifth word) |
| `fit`                                      | selects, then double-clicks `corner.0`                                                     |
| `connect`, `reconnect`                     | drags `connect-handle`, `source-end` or `target-end` to the other element                  |
| `rename`, `relabel`                        | double-clicks, types over the text, commits with Ctrl+Enter (a name) or Enter (a label)    |
| `delete`, `delete-selection`, `select-all` | the Delete key and Ctrl+A on the canvas                                                    |
| `add`                                      | opens Add, types the kind into its search and clicks `add.<kind>`                          |
| `undo`, `redo`                             | Ctrl+Z and Ctrl+Shift+Z                                                                    |
| `type`                                     | clicks the text pane, Ctrl+End, types the line and Enter                                   |
| `selection`                                | reads which canvas items are selected                                                      |

An item the canvas's scroll view does not show is scrolled into sight with the mouse wheel first.
The other commands (the properties and style panels, views, the Steps panel, folding, the menus'
dialogs) are not done yet, so 23 of the 32 scenarios are reported as not runnable yet; on
2026-12-18 the other 11 pass. A run takes about ten minutes: the app is the dev preset's build,
with the sanitizers, and the helper reads the accessibility tree afresh at every step.

The Tauri desktop app on Linux is the next to drive the same way, once it builds: WebKitGTK shows
the web app's HTML ids to AT-SPI as an `id` attribute, which the helper already reads inside a web
page.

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

Nothing, on 2026-12-18: all 34 scenarios pass in process, and with real input all of them but
`completion`, which the adapter cannot run yet. The four that depend on text measurement (fit,
grid, multi-select, panels) pass in Chromium in the cloud container.
