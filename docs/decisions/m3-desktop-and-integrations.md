# M3 · Desktop and integrations

- **Contextual keywords.** Drawing DiaDraw's own architecture needed an element called
  `layout`, so keywords now use Lezer `@extend` (both readings are tried) and every
  keyword-led statement has `@dynamicPrecedence=1`, so the keyword reading wins when both
  parse. The importers still add `_` to keyword-like names, to stay safe in selector lists.
- **A scoped view shows the scope's direct children**, not all descendants, like a C4 container
  view. Relationships of deeper elements are lifted to them (implied relationships).
- **Importers go through core operations** and `print`, so imported files obey the same rules as
  edited ones. Element ids come from the source ids or, for draw.io, from labels.
  - Mermaid: stadium nodes become `start` or `end` depending on their links; undirected links
    become directed relationships (noted in the report); per-subgraph direction was dropped
    until [a container could flow its own way](a-container-can-flow-its-own-way.md).
  - PlantUML: `node`/`cloud` bodies nest elements; `package`/`folder`/`frame`/`rectangle`
    bodies become groups. Aliases used only in relations become components.
  - Structurizr: context views list the subject and its neighbours (lifted to top-level);
    container and component views are scoped views plus the external neighbours. Only the
    `shape` of element styles carries over. Deployment and dynamic views are reported.
  - draw.io: swimlanes and containers with children become groups. Ellipses and terminators
    become `start`/`end` by their links. Each page becomes a view. The view direction is
    guessed from where connectors point in the drawing. Positions are not imported.
- **Export uses resvg and PDFKit** (prebuilt binaries and pure JS; no system dependencies).
  PDF text uses the standard Helvetica faces, so nothing is embedded.
- **The VS Code extension bundles everything with esbuild** into CommonJS (the extension and
  the language server). The preview renders in the extension host with in-process ELK.
  Publishing (`vsce`, a publisher id) is left for later.
- **Desktop: Tauri 2 scaffolded, native build pending.** This Mac has Rust 1.68 (via asdf); Tauri
  2 needs 1.77.2 or newer, and installing toolchains is Andriy's call. The config, Rust entry
  point, capabilities (dialogs; read, write and watch user files) and icons are in place; the
  `@tauri-apps/cli` npm package is installed, so `npm run dev:native -w @diadraw/desktop`
  should work once Rust is updated. Native scripts are named `dev:native`/`build:native` so
  Turborepo and CI never run them.
- **Files in the web app**: Tauri dialogs and `fs.watch` on desktop; the File System Access API
  in Chromium browsers (save in place); a file input and download elsewhere.
