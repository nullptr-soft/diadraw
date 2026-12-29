# DiaDraw C++ API

The public headers of `libdiadraw`, the C++20 core of DiaDraw. The core parses the DSL into a
model, lays its views out, renders them and turns canvas gestures back into text edits.

| Module | Namespace | Headers | What it does |
| --- | --- | --- | --- |
| `base` | `dd`, `dd::js` | `diadraw/base/` | Results, JSON, text, geometry, colours, regular expressions |
| `model` | `dd`, `dd::op` | `diadraw/model/` | The model, the operations that change it, history, what a view shows |
| `dsl` | `dd::dsl` | `diadraw/dsl/` | Parsing, printing, formatting and patching the text |
| `layout` | `dd` | `diadraw/layout/` | Positions and routes for a view |
| `render` | `dd`, `dd::draw` | `diadraw/render/` | SVG, and a display list for other painters |
| `library` | `dd::library` | `diadraw/library/` | Shape libraries, built in and on disk |
| `io` | `dd::io` | `diadraw/io/` | Importers and exporters for other formats |
| `editor` | `dd::editor` | `diadraw/editor/` | Editing sessions: canvas gestures as text patches |
| `canvas` | `dd::canvas` | `diadraw/canvas/` | Alignment guides and gesture scripts |
| `complete` | `dd::complete` | `diadraw/complete/` | Completion for every editor |
| `lsp` | `dd::lsp` | `diadraw/lsp/` | The language server |
| `export` | `dd::exporting` | `diadraw/export/` | PNG and PDF |
| `host` | `dd::host` | `host/` | Files, libraries on disk and the MCP server, for native programs |
| `capi` | none (C) | `diadraw/diadraw.h` | The stable C ABI for other languages |

Good places to start:

- dd::dsl::parse reads DSL text into a dd::Model.
- dd::resolve_view says what one of its views shows, dd::layout places it and dd::render_svg draws it.
- dd::apply_operation applies a dd::Operation to a copy of a model and returns it with the inverse that undoes it.
- dd::editor::Session keeps text, model and layouts in step for a user interface.
- diadraw.h is the entry point from C and every language that calls C.

Errors are dd::Result values; the C ABI never throws.
