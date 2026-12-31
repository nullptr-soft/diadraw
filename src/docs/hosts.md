# Hosts

A host is a program people use, or a package for another language. The core does the thinking, and
the host opens files, shows windows and passes events.

```
C++ core
  +-- diadraw (command line), MCP server, language server
  +-- C interface ---- Rust
  +-- Python package, Node.js package
  +-- WebAssembly module (@diadraw/wasm)
        +-- web app ---- desktop app (the web app in Tauri)
        +-- VS Code extension
        +-- Confluence app
```

The rule: **if it is about diagrams, it belongs in the core.** Then it is written once, and behaves
the same everywhere. A host that computes where a line bends, or edits the text with a regular
expression, is a mistake waiting to differ from the next host.

## Native programs

- **The command line** (`src/apps/cli`) renders, checks, formats, imports and manages libraries.
  dd::host::render_view and its neighbours do the work, and the Python and Node.js packages use the
  same functions.
- **The language server** (dd::lsp::Server) takes JSON messages in one function and gives answers
  through a callback. It does not know how messages travel, so it runs behind standard input in
  `diadraw lsp`, and inside WebAssembly in VS Code. Positions are lines and UTF-16 units there, and
  are converted at the border.
- **The MCP server** (dd::host::McpServer) lets a coding agent check and render diagrams.

## The C interface

[diadraw.h](../capi/include/diadraw/diadraw.h) is for languages that can call C. Documents are
opaque handles, structured data is JSON, and the caller frees the strings it gets. No exception
crosses this border: each function catches everything and returns a status. The interface only
grows. The [Rust package](../../bindings/rust/README.md) is built on it.

## WebAssembly

The `wasm` module exposes the core to JavaScript through Emscripten's _embind_. `bindings.cpp` has
calls that take something and return something, such as `parse` and `renderView`.
`session_bindings.cpp` wraps dd::editor::Session as an object that lives on and reports events.
Structured values cross as JSON.

On top is a small TypeScript layer (`src/wasm/src/index.ts`) with types, events and one important
conversion: JavaScript counts text in UTF-16 units and the core in bytes.

A C++ object made from JavaScript is not freed by itself, so sessions and servers have a `dispose`
function.

## The web app

`src/apps/web` is TypeScript with web components and no large framework. Two panes share one
session: a CodeMirror editor and a canvas. The canvas shows the SVG that the core drew, with a layer
on top for the selection, handles and guides. Because each drawn thing carries its id, a click is
matched to an element by asking the browser what was hit.

A gesture goes `canvas.ts` → session → text update → the editor's own transaction. The editor's undo
therefore covers both panes.

Menus come from one list of commands ([commands.txt](../host/data/commands.txt)), so that names and
shortcuts agree everywhere.

## The desktop app

`src/apps/desktop` is the web app inside [Tauri](https://tauri.app/): the system's own web view with
a small program in Rust round it. The Rust side adds what a web page lacks, such as opening files, a
native menu, and noticing when a file changes on disk.

## VS Code and Confluence

The [VS Code extension](../apps/vscode/README.md) runs the language server and the preview from the
same WebAssembly module. The [Confluence app](../apps/confluence/README.md) shows and edits diagrams
on wiki pages.

## Reference documentation for the other languages

Doxygen covers the C++ code only. For the rest, start at the README of each package, listed in the
[repository map](../../README.md).
