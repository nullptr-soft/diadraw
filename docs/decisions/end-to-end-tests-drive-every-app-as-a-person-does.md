# End-to-end tests drive every app as a person does

**Approved by Andriy on 2026-12-12; being built.** The steps at the end are separate pull
requests; step 1 (the shared automation ids) is done, and so is step 2: the runner in
`src/apps/e2e` drives the web app through Playwright with real input (`npm run e2e`), and runs
the scenarios in the web app's test build with the shared C++ interpreter, which the macOS, GTK
and WinUI apps run too (`npm run e2e -- --platform web-in-process`). Step 4 has begun: the GTK
app's canvas items are accessible, and `--platform gtk` drives the GTK app with real input under
Xvfb (the Linux Tauri app follows once step 3 builds it). Andriy chose three things on
2026-12-12: the runner is written in TypeScript, the Tauri desktop app is covered from the start,
and the macOS and Windows real-input runs happen before each release.

(Note, December 2026: the native macOS, GTK and Windows apps are retired for the desktop app ([the
desktop app decision](the-desktop-app-is-the-web-app-in-tauri.md)). Their interpreters, the C++
automation ids and the GTK adapter are gone; the steps for the native apps' real input now drive the
desktop app on each system instead ([the backlog](../backlog.md#end-to-end-tests)).)

The goal: one suite of scenarios, written once, that every app (macOS, GTK, Windows, the web
and the Tauri desktop app) passes the way a person would use it, with real clicks, drags and keystrokes, so that the
platform parity rule ("every feature on every platform") is something a test checks.

## What exists

- **A shared suite already exists, for the native apps.** `src/apps/shell-tests` holds 32
  scenarios: a `.script` of steps (`select shop`, `drag db 300 0`, `connect shop db`,
  `set tags orders, pii`, `add aws:lambda`, `undo`…), an optional `.draw` to start from, and an
  `.expected` log that ends with the document's text and the status line. All three native apps
  run every script (`DIADRAW_SCRIPT=<file>`, `ctest -L gui`) and must leave the same text. This
  is already "one suite, one adapter per platform", and its assertions are already on the text,
  not on pixels.
- **But it runs inside the app, below the toolkit.** Each app has its own interpreter of the
  steps (`run_script` in `apps/gtk/src/window.cpp` and `apps/winui/src/window.cpp`, `runScript:`
  in `apps/macos/src/DDDocument.mm`, 250 to 360 lines each). A drag calls the canvas view's
  `press`, `drag_to` and `release` directly, `set` writes into the inspector's field object,
  `add` calls `add_element`, and the run ignores real input and never takes the focus. So the
  scripts check the shared C++ and most of each shell's handlers, but not the toolkit's event
  dispatch, hit-testing of widgets, menus, keyboard shortcuts, focus or accessibility.
- **The three interpreters have drifted.** The WinUI one lacks `add-select`, `band`,
  `select-all`, `delete-selection` and `styles`, so `multi-select.script` cannot pass on
  Windows.
- **The web app runs none of the scenarios.** Its tests are vitest units under happy-dom; there
  is no browser test. It is the one platform the shared suite does not reach.
- **Only Linux runs the scenarios in CI** (`xvfb-run ctest --preset dev-gui`). The macOS and
  Windows jobs use the `*-headless` presets, and GitHub Actions billing is failing at the moment,
  so no CI runs at all.
- **Accessibility is thin.** WinUI sets `AutomationProperties::SetName` on a handful of
  buttons, macOS and GTK on a few each; nothing has a stable automation id. The web app has
  about 90 `aria-*` and `role` attributes. The canvas is one opaque widget on every native platform:
  its elements and lines are not in the accessibility tree. On the web they are SVG groups with
  a `data-id`.

## Decisions

- **The scenarios stay the suite, and stay in their own small language.** A new scenario is
  still a `.script` and an `.expected` in `src/apps/shell-tests`, read the same way by every
  runner. The steps already say what the person does, never how one platform does it, and the
  32 that exist carry over unchanged. Writing them again in TypeScript or Python would split the
  suite in two. The steps fall into two groups, and a runner treats them differently:
  **actions** (`select`, `drag`, `connect`, `reconnect`, `rename`, `set`, `add`, `undo`, `type`,
  `fold`, menu commands…) and **observations** (`selection`, `views`, `folds`, `steps`,
  `panels`, `invalid`, and the text and status at the end).

- **Two ways to run the same scenario.**
  - **In-process** (what exists): fast, never takes the focus, runs on every change. It stays,
    for every platform, and gains a web runner (below).
  - **Real input** (new): a runner outside the app launches it, finds its controls through the
    platform's accessibility API, and performs each action with real mouse and keyboard events
    through the OS, so they pass through the toolkit's hit-testing, focus, menus and shortcuts
    exactly as a person's would. Observations are read back through accessibility. The run
    passes when its log equals the same `.expected`. It takes the focus, so it runs on CI
    runners, in a VM or under a virtual display, not on a Mac in use.

- **One runner, in TypeScript, with one adapter per platform** (Andriy's choice). The runner
  reads a script, keeps the log, and asks its adapter to perform each step. An adapter
  implements one small interface: `launch(drawFile)`, `find(automationId)`, `click`,
  `doubleClick`, `drag(from, to, modifiers)`, `type`, `key`, `menu(path)`, `read(automationId)`,
  `canvasItems()`, `screenshot()`, `quit()`. Each step is written once, in the runner, against
  that interface (`drag db 300 0` is "find the canvas item `db`, drag from its centre by 300 by 0
  diagram units"), so an adapter only knows its platform, not the scenarios. TypeScript matches
  the rest of the repository's tooling (Node 22, vitest, the web app), and it is a workspace
  package, `src/apps/e2e`:

  | Platform | Driver                                                   | Real input through                 |
  | -------- | -------------------------------------------------------- | ---------------------------------- |
  | macOS    | Appium's Mac2 driver (XCTest), through WebdriverIO       | XCTest's event synthesis           |
  | Windows  | Appium's NovaWindows driver (UI Automation), WebdriverIO | the driver's W3C pointer and keys  |
  | GTK      | AT-SPI (libatspi), through a small Python helper         | XTest (xdotool) under Xvfb         |
  | Web      | Playwright, Chromium (and WebKit and Firefox later)      | the browser's trusted input events |

  The checked versions, December 2026: Appium 4.1, Mac2 driver 5.3, NovaWindows driver 1.5,
  WebdriverIO 10.2, Playwright 1.66, dogtail 2.x. Appium's own `windows` driver is a bridge to
  WinAppDriver, which Microsoft has not updated since 2021, so NovaWindows is the Windows driver.
  There is no maintained Appium driver for Linux, and dogtail, the maintained AT-SPI driver, is
  Python only. So the GTK adapter starts `src/apps/e2e/gtk/helper.py` as a child process and sends it one
  JSON request per line on stdin (`{"op": "drag", …}`), reading one JSON answer per line from
  stdout: a couple of hundred lines of Python that only map the adapter interface onto AT-SPI and
  XTest. In step 4 dogtail itself turned out not to be needed, and not to work for input: its
  input goes through AT-SPI's device event controller, which in Ubuntu 26.04's at-spi2-core answers
  but moves nothing on X11. So the helper reads the tree with libatspi through PyGObject (what
  dogtail's tree wraps) and sends input with xdotool, which synthesizes it through XTest as
  dogtail used to. It needs no Python packaging, only `python3`, PyGObject's Atspi and xdotool,
  all from apt.

- **Controls are found by automation ids that every app shares.** One list,
  `tools/automation/ids.json`, names the window's controls (`canvas`, `text-pane`, `status`,
  `views`, `add`, `add-search`, `inspector`, `styles`, `steps`, `steps-add`…) and the prefixes of
  the ids made from a key (`element.tags`, `relationship.source-role`, `style.view-notation`,
  `add.aws:lambda`). `tools/gen/automation_ids.mjs` writes it into
  `src/host/include/host/automation_ids.hpp` for the native apps and
  `src/apps/web/src/automation-ids.ts` for the web, and the lint checks both are current. Each
  app sets them where its toolkit keeps them: `accessibilityIdentifier` on macOS (not the view's
  `identifier`, which the panels use for their field keys), `AutomationProperties::SetAutomationId`
  on Windows, the widget's buildable id on GTK (with its name, for GTK Inspector), and the HTML
  `id` attribute on the web. GTK shows a widget's buildable id to AT-SPI as its accessible id
  from GTK 4.22; older GTK, such as Ubuntu 24.04's 4.14, answers every AccessibleId with an
  empty string, and its only other per-widget AT-SPI attributes (placeholder text, row and column
  index text) are read out by screen readers, so the app has no clean way to show an id there.
  The GTK runs therefore happen in an Ubuntu 26.04 container with GTK 4.22
  (`src/apps/e2e/gtk/Dockerfile`, run through `src/apps/e2e/gtk/run.sh`): in Claude's cloud
  sessions now, and on CI's Ubuntu 24.04 runners from step 7, until the runners ship GTK 4.22.
  The app sets the buildable id
  through the widget's `set_id`, which the public `GtkBuildableIface` declares, since only
  GtkBuilder calls `gtk_buildable_set_buildable_id`.
  The web uses `id` rather than a `data-testid` because the webviews hand it on to the OS:
  WebKit shows it to macOS accessibility as `AXDOMIdentifier`, WebView2 to UI Automation as the
  `AutomationId`, and WebKitGTK to AT-SPI as the `id` attribute (the WebView2 one to be confirmed
  in step 6; the WebKitGTK one was seen in step 3, canvas items included), which is what lets the native
  adapters drive the Tauri app (below). Ids never come from labels, so translating the UI or
  rewording a menu breaks no test.

- **The canvas's elements become accessible objects**, children of the canvas with a role, the
  element's or line's name as their label, its id as their automation id and their bounds. The
  selection's handles (connect handle, resize corners, the ends of a selected line, ports) are
  children too. This is how a runner knows where to press for `drag db` without a test-only
  back door, and it is also what a screen reader needs, which the canvas does not offer today.
  The list comes from shared C++ (`Canvas::accessible_items` in `canvas/canvas.hpp`, since step 4:
  each element's turned box, a small square on each line's `label_point`, and the handles, so a
  press in an item's middle lands where the in-process scripts press); each shell only wraps it
  in its toolkit's type: `NSAccessibilityElement` on macOS, a UI
  Automation fragment provider on Windows, a custom `GtkAccessible` (GTK 4.10 or later; Ubuntu
  24.04 ships 4.14) on Linux. On the web the core's SVG groups get a `role` and `aria-label`
  beside their `data-id`, and the overlay's handles get the same treatment.

- **The Tauri desktop app is driven like the native apps, from the start** (Andriy's choice).
  It is the web app in the system's webview (WKWebView on macOS, WebView2 on Windows, WebKitGTK
  on Linux), and each of those puts the page into the OS accessibility tree. So the Tauri app
  needs no adapter of its own: the macOS, Windows and GTK adapters launch the Tauri binary
  instead of the native app (`--app tauri`), find the same ids, and send the same OS input. This
  also checks what only the packaged app has (its native menus, file dialogs and the file
  watcher), which the browser runs cannot. The Tauri app builds and runs on Linux since step 3
  (Rust 1.97 in the cloud container); the Mac needs a Rust update first (Tauri 2 needs 1.77.2 or
  newer; Andriy's Mac has 1.68). If a webview's accessibility tree turns out too thin to drive the canvas,
  the fallback is `tauri-driver` (WebDriver over the webview, Linux and Windows); on macOS that
  needs CrabNebula's driver and a paid API key, which is why it is not the first choice.

- **Assertions stay on the text.** At the end the runner reads the text pane and the status line
  through accessibility and writes them into the log, as the in-process runs do, so the same
  `.expected` passes both. A failed run also saves a screenshot and the app's accessibility tree
  beside the log. Pixels are compared only by the existing snapshot tests
  (`DIADRAW_SNAPSHOT`, the SVG snapshots in `src/wasm`), not by this suite.

- **A step one platform cannot do is a failure, not a skip.** That is the parity rule: if the
  web has no way to `fold` a block, the web fails `folding.script` until it has one. A scenario
  that is meant for some platforms only (cloud storage sign-in, a native file dialog) says so in
  a first line, `# platforms: macos gtk windows`, which needs Andriy's agreement, as an exception
  to the parity rule does.

- **The in-process interpreters move into shared C++.** The step-to-gesture translation is the
  same in all three apps (they all call the same `Canvas` methods), so it moves into one
  interpreter, `diadraw/canvas/script.hpp` in the core (so the WebAssembly module has it too),
  with a small interface each shell implements (`ScriptShell`: press, drag, release, set a field,
  run a menu command, read a panel). That ends the drift above. The GTK app runs on it first. The web
  gets the same interpreter through the WebAssembly module, behind a hook that only its test
  build includes (`window.diadrawRunScript`), so the 32 scenarios run in-process on the web too.

- **Where each run happens.**

  | Run                           | Where                                        | When                                   |
  | ----------------------------- | -------------------------------------------- | -------------------------------------- |
  | In-process, native            | `ctest -L gui`, all three CI runners         | every pull request (as now on Linux)   |
  | In-process, web               | Playwright in the `ci.yml` job, cloud too    | every pull request                     |
  | Real input, web, GTK, Tauri   | Ubuntu runner, Xvfb; Claude's cloud sessions | every pull request that touches an app |
  | Real input, macOS and Tauri   | `macos-15` runner, or Andriy's Mac           | before each release; on demand         |
  | Real input, Windows and Tauri | `windows-2022` runner, or a Windows machine  | before each release; on demand         |

  The macOS and Windows real-input runs are a release gate (Andriy's choice), not a per-change
  check: each takes several minutes and holds the machine, and on the Mac it takes the focus.
  `npm run version:bump` prints the command to run on each, and a release is not tagged until
  both logs pass; once CI works, a `workflow_dispatch` job runs them and the release waits for
  it.

  One command runs a platform: `npm run e2e -- --platform web|gtk|macos|windows [--app
native|tauri] [scenario…]`. CI is a matrix of the same command. On a macOS runner the job
  enables UI automation without a password (`automationmodetool
enable-automationmode-without-authentication`) before Appium starts. Until Actions billing
  works again, the web, GTK and Linux Tauri runs work in Claude's cloud sessions and the macOS and
  Windows runs on Andriy's machines.

## Why not the alternatives

- **Writing the scenarios in TypeScript or pytest** (the page-object pattern): it gives
  loops, variables and an IDE, but the existing suite is plain steps that a reviewer reads at a
  glance, and a second suite would drift from the first. A scenario that needs more than steps
  is a sign a step is missing.
- **Screenshots as the assertion**: fonts, antialiasing and DPI differ on every platform, so one
  `.expected` image per platform would be needed, and a pixel diff says less than a text diff.
- **A test-only socket that reports the canvas geometry**: less work than accessible canvas
  items, but it is code that exists only for tests, and it leaves the canvas closed to screen
  readers. It remains the fallback for a platform where the accessible children turn out too
  hard (GTK's custom accessibles are the least proven), behind the same `canvas_items()` call.
- **A Python runner**: Python has a first-class client for every driver (dogtail included), so
  it would need no helper process for GTK, but it would be the only Python test code outside
  the Python bindings, beside a TypeScript web app and tooling. Andriy chose TypeScript; the GTK
  helper is the price, and it stays small because it only maps calls.
- **Image-based automation** (finding controls by their picture, as SikuliX does): slow and
  brittle across themes, DPI and platforms.

## Steps, each its own pull request

1. **Shared automation ids** in every app, with the generator and the lint check. No test runs
   yet; Accessibility Inspector, Accessibility Insights and Accerciser show the ids. On Windows
   the properties and Steps panels and the Tags, Properties and Style fields are rooted in a
   `StackPanel` subclass whose automation peer is a Group, as macOS gives them the group role: a
   plain `StackPanel` or `Border` has no peer, so UI Automation would not show their ids.
2. **The web, in-process and real input**: the shared interpreter in C++ and the web's test
   hook, the TypeScript runner, and the Playwright adapter. This gives the web the 32 scenarios
   for the first time, and it all runs in the cloud. The web's accessible canvas items come here.
   Done in three pull requests: the runner, the web's accessible canvas and the Playwright
   adapter with real input (the runner's README lists what the web app does differently); the
   shared interpreter, with the GTK app on it; and the web's in-process runs. A fourth moved
   the macOS and WinUI apps onto the shared interpreter.
3. **The Tauri app builds**: on Linux in the cloud first (done: its Content Security Policy
   lacked `'wasm-unsafe-eval'`, so the webview refused the core; it is now the web app's policy,
   and a test keeps the two equal), then on the Mac after a Rust update.
4. **GTK and Linux Tauri real input**: the GTK canvas's accessible children, the AT-SPI helper
   and its adapter, under Xvfb, driving both the GTK app and the Tauri app. The GTK part is done
   for the canvas commands, Add, undo and typing (11 of the 32 scenarios); the panels, views,
   Steps, folding and the menus' dialogs, and the Tauri app, follow.
5. **macOS real input**: the AppKit canvas's accessible children and the Mac2 adapter, for the
   AppKit app and the Tauri app. Needs Andriy's Mac to build and run.
6. **Windows real input**: the WinUI canvas's accessible children, the NovaWindows adapter, and
   the five steps the WinUI interpreter lacks today, for the WinUI app and the Tauri app. Needs
   a Windows machine.
7. **The release gate and the CI matrix**, the matrix once Actions billing works again.

Steps 1, 2 and 4 to 6 change C++ in the shells, so each gets the `/cpp-review` round the
repository's rules ask for.

Revisit if driving the apps through accessibility turns out too slow or flaky to run on pull
requests: the in-process runs would then stay the per-change gate, and the real-input runs
move to the release gate on every platform.
