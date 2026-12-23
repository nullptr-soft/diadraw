<p align="center">
  <img src="site/src/assets/logo.svg" alt="DiaDraw logo" width="96" height="96">
</p>

<h1 align="center">DiaDraw</h1>

<p align="center">
  <strong>Write diagrams as text, draw them on a canvas, and keep both in step.</strong><br>
  One model, many views, and a layout engine you can steer.
</p>

<p align="center">
  <a href="https://github.com/nullptr-soft/diadraw/releases"><img alt="Latest release" src="https://img.shields.io/github/v/release/nullptr-soft/diadraw?include_prereleases&sort=semver&label=release"></a>
  <a href="https://github.com/nullptr-soft/diadraw/actions/workflows/ci.yml"><img alt="CI" src="https://github.com/nullptr-soft/diadraw/actions/workflows/ci.yml/badge.svg"></a>
  <a href="https://github.com/nullptr-soft/diadraw/actions/workflows/cpp.yml"><img alt="C++ core and native apps" src="https://github.com/nullptr-soft/diadraw/actions/workflows/cpp.yml/badge.svg"></a>
  <a href="https://nullptr-soft.github.io/diadraw/"><img alt="Website" src="https://img.shields.io/badge/website-nullptr--soft.github.io%2Fdiadraw-1d4ed8"></a>
  <a href="LICENSE"><img alt="MIT License" src="https://img.shields.io/badge/license-MIT-1d4ed8"></a>
</p>

<p align="center">
  <a href="https://nullptr-soft.github.io/diadraw/"><b>Website</b></a> ·
  <a href="https://nullptr-soft.github.io/diadraw/app/"><b>Open the web app</b></a> ·
  <a href="https://nullptr-soft.github.io/diadraw/getting-started/">Getting started</a> ·
  <a href="https://nullptr-soft.github.io/diadraw/tutorial/">Tutorial</a> ·
  <a href="https://nullptr-soft.github.io/diadraw/reference/dsl/">DSL reference</a> ·
  <a href="https://github.com/nullptr-soft/diadraw/releases">Downloads</a> ·
  <a href="https://nullptr-soft.github.io/diadraw/feedback/">Feedback</a>
</p>

---

DiaDraw is a drawing and diagramming engine with a text DSL **and** a WYSIWYG editor on one
model. Type a few lines and get a tidy diagram; drag a box on the canvas and the text updates to
match. It runs in the browser, as native apps on macOS, Linux and Windows, in VS Code and
Confluence, and from the command line.

## ✨ Highlights

- ✏️ **One model, two editors.** Define elements and relationships once, then edit them as text or
  on the canvas. Every canvas edit is written back as a small text patch, so the text stays the
  source of truth and diffs cleanly in git.
- 🗺️ **Many views of one model.** A system context, its containers, a sequence of calls: each
  diagram is a view that picks and arranges parts of the same model.
- 📐 **Layout you can steer.** Layered, tree, grid, radial, force, fixed and sequence layouts.
  Dragging a box writes a hint such as `pin db below api`, not coordinates, so the layout stays
  tidy as the model grows.
- 🧩 **Diagrams of every kind.** C4 and architecture diagrams, flowcharts, UML (class, state,
  activity, sequence, use case, component), ER diagrams in crow's foot, Chen, IDEF1X or Barker
  notation, and BPMN, plus [shape libraries](docs/libraries.md) you can write and share.
- 🔁 **Bring your diagrams.** Import PlantUML, Mermaid, Structurizr, draw.io, BPMN, DMN and CMMN.
  Export SVG, PNG, PDF, draw.io and BPMN.
- 🤖 **Made for AI agents.** Diagrams are text, so agents can write them, render them, look at the
  picture and fix it, through the CLI's MCP server or the [Claude Code plugin](plugins/diadraw/README.md).

## 👀 What it looks like

```
model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
    db  = database "Orders DB" classifier "Postgres"
  }
  customer -> shop.web "places order"
  shop.web -> shop.db "writes"
}

view checkout of shop {
  include *
  layout layered direction right
  pin shop.db below shop.web
}
```

DiaDraw draws its own documentation, too. This is the engine at its heart, from
[`docs/architecture.draw`](docs/architecture.draw), rendered by the CLI:

<p align="center">
  <img src="docs/engine.svg" alt="The DiaDraw engine: editor logic, DSL, core model, layout and renderer, drawn by DiaDraw">
</p>

The full picture of the apps around it is in [docs/architecture.md](docs/architecture.md).

## 🚀 Get DiaDraw

| Where                    | How                                                                                                                                             |
| ------------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------- |
| 🌐 **Browser**           | [Open the web app](https://nullptr-soft.github.io/diadraw/app/): nothing to install, text and canvas side by side                               |
| 🍎 🐧 🪟 **Desktop**     | Native apps for macOS (AppKit), Linux (GTK) and Windows (WinUI) from [GitHub Releases](https://github.com/nullptr-soft/diadraw/releases)        |
| ⌨️ **Command line**      | The `diadraw` CLI to check, format, render and import diagrams ([Using the CLI](#using-the-cli))                                                |
| 🧑‍💻 **Editors and wikis** | A [VS Code extension](src/apps/vscode/README.md), a [Confluence macro](docs/guide/confluence.md) and [Markdown plugins](docs/guide/markdown.md) |
| 📦 **Your own code**     | Bindings for [Python](bindings/python/README.md), [Node.js](bindings/node/README.md) and [Rust](bindings/rust/README.md)                        |

New to DiaDraw? Start with [Getting started](https://nullptr-soft.github.io/diadraw/getting-started/)
and the [tutorial](https://nullptr-soft.github.io/diadraw/tutorial/), then the
[user guide](docs/guide/README.md) and the [DSL reference](docs/dsl/README.md).

## 💬 Feedback and help

Found a bug or have an idea? [Open an issue](https://github.com/nullptr-soft/diadraw/issues/new)
or use the forms on the [feedback page](https://nullptr-soft.github.io/diadraw/feedback/). The web
app has **Report a bug** and **Give feedback** in its toolbar, and the desktop apps have **Report a
Bug…** in their Help menu.

---

The rest of this page is for people working on DiaDraw itself: how the repository is laid out,
how to build it, and how it is released.

## Repository map

| Path                                               | Package               | What it does                                                                                                                                                                                                                                    |
| -------------------------------------------------- | --------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `src/`                                             | —                     | The C++ core (`libdiadraw`): model, DSL, layout, render, editor, importers, libraries, language server; native CLI, C ABI and WebAssembly. See [src/README.md](src/README.md)                                                                   |
| `src/wasm`                                         | `@diadraw/wasm`       | The core as one WebAssembly module with a typed, event-based API: parse, print, patch, render, import and export, editing sessions and a language server that report to listeners                                                               |
| `src/markdown`                                     | `@diadraw/markdown`   | Draws ` ```diadraw ` blocks in Markdown: Sätteri (Astro), remark and markdown-it plugins for build time, and `diadraw.js` for the browser. See [the guide](docs/guide/markdown.md)                                                              |
| `src/apps/web`                                     | `@diadraw/web`        | The web app: Web Components on `@diadraw/wasm`; text and canvas side by side, shared undo, files, import, export, libraries, share links                                                                                                        |
| `src/apps/vscode`                                  | `diadraw-vscode`      | VS Code extension on `@diadraw/wasm`: the core's language server, grammar, live preview, SVG export                                                                                                                                             |
| `src/apps/confluence`                              | `@diadraw/confluence` | Confluence Cloud app (Atlassian Forge): a DiaDraw diagram macro with an editor, live preview, themes and import, drawn in the page by `@diadraw/wasm`. See [the guide](docs/guide/confluence.md)                                                |
| `src/apps/desktop`                                 | `@diadraw/desktop`    | Tauri 2 desktop app around the web app (builds on Linux; macOS pending a newer Rust)                                                                                                                                                            |
| `src/apps/macos`, `src/apps/gtk`, `src/apps/winui` | —                     | Native shells (AppKit, gtkmm, WinUI) on the C++ core                                                                                                                                                                                            |
| `src/apps/e2e`                                     | `@diadraw/e2e`        | End-to-end tests: runs the shared scenarios (`src/apps/shell-tests`) against an app with real clicks, drags and keystrokes, the web app first (`npm run e2e`). See [its README](src/apps/e2e/README.md)                                         |
| `bindings/python`                                  | `diadraw` (Python)    | The core as a Python package (nanobind): check, format, render, import and edit diagrams from Python. See [bindings/python/README.md](bindings/python/README.md)                                                                                |
| `bindings/node`                                    | `@diadraw/node`       | The core as a native Node.js addon (Node-API) for scripts and servers: parse, check, render SVG, PNG and PDF, import and export. See [bindings/node/README.md](bindings/node/README.md)                                                         |
| `bindings/rust`                                    | `diadraw` (crate)     | Rust bindings over the C ABI: check, format, lay out, render, import and edit documents from Rust. See [bindings/rust/README.md](bindings/rust/README.md)                                                                                       |
| `assets/`                                          | —                     | Built-in library sources (`builtin/`, compiled into the core) and draw.io's converted stencil sets (`drawio/`), restricted: build and tests only ([Licensing](#licensing))                                                                      |
| `corpus/`                                          | —                     | Sample `.draw` files and diagrams in other formats, used by tests, benchmarks and import coverage                                                                                                                                               |
| `docs/`                                            | —                     | [User guide](docs/guide/README.md), [architecture](docs/architecture.md), [DSL](docs/dsl/README.md), [DSL principles](docs/dsl-principles.md), [libraries](docs/libraries.md), [decisions](./docs/decisions/), [benchmarks](docs/benchmarks.md) |
| `site/`                                            | `@diadraw/site`       | The website (Astro + Starlight): getting started, tutorial, reference generated from `docs/`, feedback, contact. See [site/README.md](site/README.md)                                                                                           |

## Using the CLI

The CLI is the native `diadraw` binary, built from the repository root (see [src/README.md](src/README.md)) into
`diadraw-build/<preset>` next to the checkout:

```bash
cmake --preset release && cmake --build --preset release
```

```bash
../diadraw-build/release/diadraw render corpus/c4-02-banking.draw --view containers -o banking.svg
```

```bash
../diadraw-build/release/diadraw import diagram.mmd -o diagram.draw
```

`render` writes SVG, PNG or PDF by the output extension. `check` reports errors as
`file:line:column`, `format` prints canonical source, and `import` converts Mermaid, PlantUML,
Structurizr and draw.io files (reporting anything it could not carry over). PlantUML covers
class, object, component, deployment, use case, state, activity, sequence, C4-PlantUML, mindmap
and WBS diagrams, with the preprocessor and a vendored C4-PlantUML. BPMN 2.0 files import with every diagram as a fixed view, and `render -o out.bpmn` writes BPMN back. DMN (1.1 to 1.5) and CMMN 1.1
files import as the `dmn` and `cmmn` libraries' kinds, their diagrams as fixed views. Structurizr covers the DSL
(local `!include`s and `workspace extends`, archetypes, groups, deployment, every view type, with
dynamic views as sequence views) and workspace JSON, whose positions become fixed views. draw.io files
(`.drawio`, `.xml`, `.drawio.svg`, `.drawio.png`) keep their positions, sizes and routes unless
you pass `--geometry drop` (a page of only a sequence diagram becomes a scenario either way), and `render -o out.drawio` exports views back to draw.io.
`--drawio-properties drop` leaves out the `drawio.*` bookkeeping but `drawio.id`, and every
import writes its style blocks last.

`diadraw mcp` serves the same commands to AI agents over the Model Context Protocol: Claude Code,
Claude Desktop and other agents can check a diagram, render it, look at the image and fix it
(`claude mcp add diadraw -- /path/to/diadraw mcp`). See
[Drawing with AI agents](docs/guide/agents.md).

Documents can use shape libraries (`use "c4@^1"`, then `shape c4:database`). `diadraw lib`
creates, builds, packs and installs them, pinning versions in `diadraw-lock.json`; rendering
never fetches. See [docs/libraries.md](docs/libraries.md).

## Drawing with Claude Code

Because diagrams are text, coding agents can draw them. The [DiaDraw plugin](plugins/diadraw/README.md)
gives Claude Code a skill that writes the DSL, runs `diadraw check` and `diadraw render`, looks at
the picture and fixes it:

```
/plugin marketplace add mykulyak/diadraw
/plugin install diadraw@diadraw
```

It needs the `diadraw` CLI on `PATH` (or `DIADRAW` set to it).

## Development

Requires Node 20+ and npm (npm workspaces; `packageManager` in `package.json` names the version).

```bash
npm install
```

```bash
npm run check     # lint, formatting and the repository checks, as CI runs them
```

```bash
npm run lint      # Biome's lint rules and the repository checks (the version check below)
```

```bash
npm run typecheck # tsc in every package
```

```bash
npm test          # Vitest in every package
```

```bash
npm run build     # tsc builds + Vite build of the web app
```

```bash
npm run dev:web   # web app on http://localhost:5173
```

```bash
npm run format    # format with Biome (adding missing braces) and the blank-line rules; Markdown and YAML with Prettier
```

`npm run lint:fix` applies Biome's safe lint fixes and `npm run format:check` checks the
formatting without changing files.

[Biome](biome.json) lints and formats the JavaScript, TypeScript, JSON, CSS and HTML: the
workspace packages, the website's scripts and the tools. It skips build output, lockfiles, the
test corpus and generated files. Use two spaces, LF line endings, single quotes in JavaScript,
semicolons and trailing commas, at a line width of 100. Always put braces around the bodies of
`if`, `else`, `for`, `while` and `do`, even for one statement. Biome's recommended rules apply,
allowing TypeScript non-null assertions, string concatenation and CSS selectors of descending
specificity; type-only imports use `import type`. Warnings fail the check, and import order is
left to the author. Prettier still formats the Markdown, MDX and YAML, which Biome does not.

`npm run format` also runs [tools/spacing.mjs](tools/spacing.mjs), which uses the TypeScript
parser to keep blank lines consistent:

- Keep consecutive imports together and consecutive export clauses together, with exactly one
  blank line between the groups and around each group where it meets other code. This includes
  re-exports and default export assignments; declarations such as `export class` and
  `export function` follow the usual declaration rules.
- Leave exactly one blank line between runtime code and type declarations (`declare global`,
  other `declare` statements, interfaces and type aliases), in either order.
- In classes, group consecutive static fields and consecutive instance fields separately. Give
  each method its own block, including constructors, accessors and class callbacks. Leave exactly
  one blank line between blocks and none just inside the class braces.
- Leave exactly one blank line between adjacent test cases and setup or teardown hooks in
  `*.test.*` and `*.spec.*` files, including inside suites.

Turborepo runs tasks in dependency order and caches them; packages build to `dist/` and
dependents consume the built output.

### Version

The `VERSION` file holds DiaDraw's version (now `0.0.1`). CMake reads it for the core
(`dd_version()`, which the CLI's `--version`, the language server, BPMN export, the WASM module
and the web app report), the macOS bundle and the Windows package; the website reads it at build
time and shows it beside its title. Each app shows it in Help › About (macOS: DiaDraw › About;
the web app: beside its title). The package manifests and a few other files keep a copy:
`npm run lint` checks them against `VERSION`, and `npm run version:sync` updates them.

To release a new version, run `npm run version:bump -- patch` (or `minor`, `major`, or an explicit
`X.Y.Z` later than the current one). It writes `VERSION`, adds the release with today's date to
the GTK app's AppStream metadata, updates every copy, and commits exactly those files as "Bump
the version to X.Y.Z", leaving any other change in the working tree or the index out of the
commit. It stops before changing anything when one of those files already has uncommitted changes.
Pass `--no-commit` to only update the files. It does not tag.

The release itself, from the tag to the packages on GitHub Releases, is in
[docs/releasing.md](docs/releasing.md).

## Website and GitHub Pages

The website (`site/`) and the web app are published together on GitHub Pages: the site at the
root, the app under `app/`. Every push to `main` builds and deploys both
(`.github/workflows/pages.yml`); pull requests that touch them build them as a check.

```bash
npm run dev:site      # the website on http://localhost:4321 (npm ci --prefix site first)
npm run pages:build   # site + app into ../diadraw-build/pages (needs Emscripten, like the web app)
npm run pages:preview # serve that folder on http://localhost:4321
npm run pages:deploy  # run the Pages workflow on main now (GitHub CLI)
```

`pages:build -- --url https://<owner>.github.io/<repo>/` builds for that address instead, as the
workflow does. Pages must be set to deploy from GitHub Actions once, in the repository's
Settings → Pages.

### Publishing without GitHub Actions

When the workflow cannot run, publish from your own machine to a `gh-pages` branch instead:

```bash
npm run pages:publish                # build for https://<owner>.github.io/<repo>/ and push gh-pages
npm run pages:publish -- --dry-run   # build and commit, but do not push
npm run pages:publish -- --no-build  # push the last pages:build as it is
```

It builds as `pages:build` does (Emscripten needed), adds `.nojekyll`, and force-pushes the
folder as the only commit of `gh-pages`, so the branch never holds anything but the latest
build. Set Settings → Pages → Source to **Deploy from a branch**, `gh-pages`, `/ (root)`, once.
`--url`, `--remote` and `--branch` change where it goes; it refuses `main` and `master`.

## Licensing

DiaDraw's own code, documentation and assets are under the [MIT License](LICENSE), except:

- `assets/drawio/`: draw.io's stencil sets, converted. Apache-2.0, with draw.io's restriction on
  using them in Atlassian products. They are used only to build and test DiaDraw: no app, package
  or binding ships or fetches them, and they are read at run time only from a copy the user points
  at with `$DIADRAW_DRAWIO`. See [assets/NOTICE](assets/NOTICE).
- `third_party/`: vendored code under its own licence (C4-PlantUML, MIT).
- `corpus/` other than its own `*.draw` examples: diagrams from other projects, used only as test
  data, each folder under the licence of its source (see the READMEs there).

[docs/credits.md](docs/credits.md) lists every third-party library and asset the apps ship, with
its licence; it is the website's Credits page, and the apps show their part of it in their About
dialogs. It is generated: edit [tools/credits/components.json](tools/credits/components.json), or
change a dependency, and run `node tools/gen/credits.mjs` (`npm run lint` fails when it is stale).
