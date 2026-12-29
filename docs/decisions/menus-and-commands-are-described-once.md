# Menus and commands are described once

**Approved by Andriy on 2026-12-22 (the first choice below); being built.** The steps at the end
are separate pull requests.

(Note, December 2026: the native apps are retired for the desktop app ([the desktop app
decision](the-desktop-app-is-the-web-app-in-tauri.md)), and the table's C++ reader went with them.
The web app reads `commands.txt` and the desktop app builds its native menu bar from the same list;
the `apps` column still names the retired apps.)

The goal: a menu command such as Add Port or Zoom to Fit is described once, with its label,
place, shortcut and when it is enabled, and every app (macOS, GTK, Windows and the web) draws its
menus from that one description. Adding a command then takes one edit, plus a handler in each
app. A command that an app does not handle becomes a failing test, which turns the platform
parity rule into something checked.

## What exists

- **Each app writes out its menus by hand.** The web app has `menu-bar.ts`, the GTK app has
  `build()` in `window_build.cpp`, the WinUI app has `build_toolbar` in `window_toolbar.cpp`,
  and the macOS app builds its menus in `main.mm`. Each of these lists the same 40 or so
  commands, in its own words, with its own separators and shortcuts.
- **These are the files that every feature touches.** Of the 77 pull requests that touched a
  native app between 2 Nov and 22 Dec 2026, 43 touched all three, and 35 of those also touched
  the web app's `app.ts`. In the GTK app, 46 pull requests edited `build()`, more than any other
  function. Splitting the files (#340 to #343) made each change smaller, but a new command still
  means four edits that have to agree.
- **They no longer agree.** Some examples from `main` today:
  - The same command has different labels. The native apps say "Size to Fit Content", "Zoom to
    Fit" and "Cloud Storage…", while the web app says "Fit to content", "Fit view" and
    "Storage…".
  - Some commands exist on only some platforms:
    - Presentation mode is in the web app only.
    - Export as PDF is in the native apps but not in the web app.
    - Rename Element…, Draw as Line, Format Document, Check Notation and Group Statements are
      in the native menus but not in the web app's.
    - The web app's Add shape… has no menu item in the native apps.
  - The same command sits in different menus. The GTK app puts the zoom commands and Show Grid
    in Edit, while macOS and WinUI put them in View.
- **Each command already has a name.** `host/automation_ids.hpp` names every command's control
  as `action.<command>` (`action.undo`, `action.format`), and the end-to-end tests find controls
  by those names. So a command has an id everywhere already; only its description is repeated.

## Decisions

- **A command table in `host`.** `src/host/data/commands.txt` lists every document command as
  data, and `host/commands.hpp` reads it, as `canvas-help.txt` and `host/canvas_help.hpp` do for
  the Help dialog:
  - its id, which is the `action.<id>` automation id (`add-port`, `zoom-fit`);
  - its label;
  - its menu and its group within the menu (a separator goes between groups);
  - its shortcut, written once in neutral form ("Primary+Shift+Z") and shown the way each
    platform shows it (⇧⌘Z on macOS, Ctrl+Shift+Z elsewhere);
  - when it is enabled, as a condition over what the app knows (one element selected or named at
    the text cursor, at least one element, one line, more than one view), evaluated by
    `host::command_enabled`. Undo and Redo stay with each app, whose text view keeps the history,
    and so do the zoom limits (the web app's Zoom In and Zoom Out), which its canvas knows;
  - its kind: a command, a switch with a tick (Show Grid, Check Notation), or a submenu or inline
    list whose entries come from the host's list for it (the examples, the export formats, the
    indent sizes, Help's pages).

  The order of the table is the order of the menus.

- **Each app draws its menus from the table and maps ids to handlers.**
  - The GTK, WinUI and macOS apps read the table directly.
  - The web app reads the same file, as `canvas-help.ts` reads the Help dialog's, and
    `menu-bar.ts` renders it. This keeps it out of the WASM module's interface.
  - Each app keeps one map from a command id to its handler, plus the menus that belong only to
    its platform: the macOS application and Window menus, Cut, Copy and Paste, Quit.
- **Labels follow one wording, with each platform's capitalisation.** The table holds one label
  per command, in Title Case. The web app shows it in sentence case, as it does today. Where the
  apps disagree now, the table picks one wording and the others change: "Size to Fit Content",
  "Zoom to Fit" and "Cloud Storage…" stay; the web app's "Fit view" and "Storage…" go.
- **A command that no app handles fails a test.**
  - A host test lists the ids.
  - The GTK gesture tests and the web unit tests check that each id has a handler.
  - The macOS and WinUI apps check the same at startup in debug builds.
  - The table names the apps that have each command today (`mac,gtk,windows`), so a gap is
    written down instead of accidental, and closing it is a one-word edit.
- **The toolbar and context menus come later.** They follow once the menus have moved, because
  the toolbars differ more on purpose (the web app's quick buttons, macOS's centred editing
  items).

## Choices

These are the options, from most to least change:

1. **The table drives the menus (proposed).** One edit per new command, labels that agree, and
   parity checked by tests. The cost is a few days of work spread over five pull requests, and
   each native app needs a local build on its own platform (macOS and Windows on your machines).
2. **Only a shared list of ids and a parity test.** The menus stay hand-written, but a test fails
   when an app lacks a command that the list names. This catches missing commands, but not
   drifting labels, and a new command still takes four edits.
3. **Leave the menus as they are.** The splits in #340 to #343 already keep each edit small.

## Steps

Each step is its own pull request.

1. **`host/commands.hpp` and its host tests.** This step decides the wording where the apps
   differ.
2. **The GTK app draws its menus from the table.** This app comes first because it builds and
   runs its gesture tests in the cloud.
3. **The web app**, reading `commands.txt` in `menu-bar.ts`.
4. **The WinUI app**, which needs a Windows build.
5. **The macOS app**, which needs a Mac build.
