# The desktop app is the web app in Tauri

**Approved by Andriy on 2026-12-26; done.** The macOS (AppKit), Linux (GTK) and Windows (WinUI)
apps are replaced by one desktop app, the web app inside [Tauri 2](https://v2.tauri.app)
(`src/apps/desktop`). The steps below were separate pull requests, and all three are built: the
desktop app is released, and the native apps, their cloud client, the host and canvas code only
they used and their build notes are removed.

## Why

- **Four UIs for one feature.** Every feature was built four times: in the web app and in each
  native shell. Between 1 November and 26 December 2026, 229 of the 663 commits on `main` changed
  a native app, 76 changed all three, and 113 changed a native app without touching the web app,
  mostly to catch one platform up with another. The three shells hold about 35,000 lines, more
  than the web app's 22,000.
- **The web app already does what the native apps do.** It has every command of the native menus
  (the apps column of `src/host/data/commands.txt` lagged behind it), and the Confluence app needs
  it anyway.
- **Speed is not the obstacle.** Measured on 2026-12-26 in the cloud (no GPU): an edit reaches the
  canvas in 140 to 270 ms in Chromium and 250 to 520 ms in the Tauri app on WebKitGTK for views of
  100 to 300 elements, the 60 ms typing pause included. Above 1,000 elements the C++ editing
  session itself is the cost (705 ms natively, 920 ms as WebAssembly), so the native apps were
  slow there too. What the native apps did better: memory (about 0.6 GB for the web view against
  tens of megabytes for the core), startup (about 1 s to the first diagram) and zoom and scrolling
  on Linux without a GPU.

## The parity rule

A feature is done when it works in **the web app and in the desktop (Tauri) app on macOS, Linux
and Windows**, unless Andriy says otherwise for that feature. The CLI and MCP server keep their
own commands where a feature has one, as before. New UI work goes into the web app only; the
native apps get no new features and are fixed only where a release needs it before they go.

## Steps

1. **Bring the Tauri app up to the native apps:** build it on macOS and Windows; open the file it
   is given (double-click, `open`, the command line); cloud sign-in through the system browser
   with a loopback redirect; one window per document; native menus built from `commands.txt`;
   Open Recent and a wider file scope; the end-to-end tests on it (through `tauri-driver` on
   Linux and Windows; Safari through `safaridriver` plus a manual check on macOS, which
   `tauri-driver` does not support).
2. **Switch releases:** ship the Tauri packages (`.dmg`, `.deb`, `.rpm`, AppImage, MSI or NSIS)
   instead of the native DMG, DEB, RPM, Flatpak and MSIX, and point the docs and website at them.
   One release goes out this way before anything is deleted. The CLI keeps its native binaries.
3. **Remove** the WinUI, GTK and macOS apps (with the GTK end-to-end adapter, the Flatpak and the
   MSIX), then the cloud client (`host/cloud.hpp`, libcurl, WinHTTP), then the host and canvas
   code only the shells use (`host/document`, `commands`, `presentation` and the other headers no
   CLI, binding or benchmark includes; `canvas/canvas.hpp` and `CanvasScriptShell`), moving any
   behaviour test the web suite lacks into it first; then the native build notes in `CLAUDE.md`,
   the presets and `src/README.md`.

What stays: the core, `canvas/guides` and `canvas/script` (the WebAssembly module uses them), the
host code the CLI, MCP server, C ABI, bindings and layout benchmark use, `host/data/*.txt` (the web
app imports them), `src/apps/shell-tests`, the CLI and the bindings.

## Earlier decisions

Decisions written for the native apps (the menus table's C++ reader, the native gesture tests,
the end-to-end adapters for AppKit, GTK and WinUI) stay as the record of what was built. Where
they say "every app (macOS, GTK, Windows and the web)", read the web app and the Tauri app.

Revisiting this would take a measurement showing the web view cannot keep up on a platform, or a
feature the web platform cannot offer there.
