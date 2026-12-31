# @diadraw/wasm

The DiaDraw C++ core (`src/`) as one WebAssembly module, with a typed API for JavaScript hosts:
the web app, the VS Code extension and the Tauri desktop app. All diagram logic is the core's;
this package only converts values (JSON, UTF-16 offsets) and fans events out to listeners.

```bash
npm run build -w @diadraw/wasm   # needs Emscripten (EMSDK, or emsdk in ~/emsdk or ~/Software/emsdk)
```

The build runs the `wasm` CMake preset into `diadraw-build/wasm` next to the checkout (or
`$DIADRAW_BUILD_DIR/wasm`) and copies `diadraw.mjs` and `diadraw.wasm` into `dist/core/`.

## Calls and events

```ts
import { loadDiaDraw } from '@diadraw/wasm';

const dd = await loadDiaDraw();

// One-shot calls for pure work.
const { model, diagnostics } = dd.parse(text);
const svg = dd.renderSvg(model, 'default');
const { model: imported, report } = dd.importDiagram(mermaid, 'flow.mmd');

// Long-lived objects report what happens to them.
const session = dd.createSession(text);
session.on('change', ({ update, state }) => {
  // `update`: the text edits a gesture made (absent when the host set the text);
  // `state`: model, diagnostics and views after the change.
});
session.on('libraries', () => redraw());
session.setSource(edited); // emits change
session.connect('a', 'b', 'calls'); // emits change with the update
// An end can go to a line (`EndTarget`). The text says it by the line's name, so a line without
// one takes one, and `renamedLines` in the update has its id before and after.
session.connect('c', { relationship: 'a->b' });

const server = dd.createLanguageServer();
server.on('message', (message) => client.send(message)); // replies and diagnostics
server.send({ jsonrpc: '2.0', id: 1, method: 'initialize', params: {} });
```

`on` returns a function that removes the listener. `dispose()` frees a session or a server.

## PDF

`await dd.exportPdf(svgs, { inter, draw })` returns a PDF with a page for each SVG. `inter` is the
bytes of `assets/fonts/Inter.ttc`, whose glyphs it embeds. `draw(picture)` draws what the core
cannot (art with gradients or images, labels in other fonts) and resolves to its pixels, an
`ImageData` in a browser, or to undefined when it cannot (`src/apps/web/src/export-pdf.ts`).

## Gesture scripts

`dd.createScriptRun(shell)` runs a gesture script (`src/apps/shell-tests`) with the interpreter
the native apps use, one line at a time (`step(line)`, then `finish()` for the log). `shell` is
the app's side: a `ScriptShell`, whose methods are the C++ `ScriptShell`'s in camelCase. Only the
web app's test build uses it (`src/apps/web/src/script-shell.ts`).

## Libraries on disk

In Node, give the core the file system so sessions of saved files and the language server
resolve libraries like the native CLI: `diadraw-lock.json` next to the document, the library
cache and, when you point at a copy, draw.io's converted stencil sets (DiaDraw does not ship
them; see `assets/NOTICE`).

```ts
import { nodeFileSystem } from '@diadraw/wasm/node';

dd.setFileSystem(nodeFileSystem(), { drawio: '/path/to/diadraw/assets/drawio' });
const session = dd.createSession(text, { path: '/work/diagram.draw' });
```

In the browser there is no file system; documents use the built-in libraries and those added
with `addLibrary`.
