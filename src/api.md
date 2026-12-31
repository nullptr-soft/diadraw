# DiaDraw's C++ code

DiaDraw turns text into diagrams, and canvas gestures back into text. This is the guide to its C++20
core, `libdiadraw`: first how it works, then every type and function, private ones included.

New here? Read [Architecture](docs/architecture.md), then the page about the part you want to change.

| Page | What it explains |
| --- | --- |
| [Architecture](docs/architecture.md) | The parts, how a document travels through them, and the rules that hold everywhere |
| [Algorithms at a glance](docs/algorithms.md) | Every algorithm, its cost, where it is, and the papers behind it |
| [Foundations](docs/foundations.md) | Results, ordered maps, regular expressions, measuring text |
| [The model](docs/model.md) | Elements and lines, operations and undo, what a view shows, which style wins |
| [The text](docs/text.md) | Parsing, patching, printing, formatting, completion |
| [Layout](docs/layout.md) | The stages most layouts share, hints, the constraint pass |
| [The layered engine](docs/layered.md) | The default layout, step by step |
| [Routing lines](docs/routing.md) | Finding a way round boxes, and keeping lines apart |
| [The other layouts](docs/layouts.md) | Grid, tree, radial, force, sequence, fixed |
| [Rendering](docs/rendering.md) | SVG, themes, PDF and PNG |
| [Editing](docs/editing.md) | From a gesture on the canvas to a patch of the text |
| [Libraries and formats](docs/formats.md) | Shape libraries, importers and exporters |
| [Hosts](docs/hosts.md) | The apps, the servers and the packages for other languages |

## The public headers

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
- dd::apply_operation applies a dd::Operation to a copy of a model and returns the copy.
- dd::editor::Session keeps text, model and layouts in step for a user interface.
- diadraw.h is the entry point from C and every language that calls C.

Errors are dd::Result values; the C ABI never throws.

What a source file keeps to itself is listed on that file's page, under Files, and in a namespace
named after the file, such as `anonymous_namespace{route.cpp}`.
