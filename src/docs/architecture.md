# Architecture

DiaDraw turns text into diagrams and lets people edit the same diagram on a canvas. This page
explains how the code is put together: what the parts are, how a document travels through them, and
the few rules that hold everywhere. The pages after it go into each part. A shorter overview for
users is in [docs/architecture.md](../../docs/architecture.md).

## The idea in one paragraph

The text is the document. Everything else is worked out from it: the **model** (what exists and how
it is connected), the **views** (which of it a diagram shows), the **geometry** (where things go)
and the **picture**. Nothing computed is saved. When someone drags a box, DiaDraw does not store the
new picture. It works out what the drag means, such as `pin web below api`, writes that into the
text as a small patch, and runs the same path again.

## One document, step by step

Take this file:

```
model {
  shop = system "Shop" {
    web = container "Web app"
    db = database "Orders"
    web -> db "reads"
  }
}

view main of shop {
  include web db
  pin db below web
}
```

![The way from text to a picture and back](pipeline.svg)

| Step               | Function                                            | What comes out                                                                                                                   |
| ------------------ | --------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------- |
| 1. Parse           | dd::dsl::parse                                      | A syntax tree that keeps every comment and blank, a dd::Model, a map from each element to its place in the text, and diagnostics |
| 2. Resolve         | dd::resolve_view                                    | A dd::ResolvedView: the elements and lines this one view draws                                                                   |
| 3. Build the graph | dd::to_layout_graph                                 | A dd::LayoutGraph: nodes with sizes, edges, containers. No names of kinds, no styles                                             |
| 4. Lay out         | dd::layout                                          | A dd::Geometry: a box for each node, points for each line, and the hints that could not be met                                   |
| 5. Draw            | dd::render_svg                                      | An SVG string                                                                                                                    |
| 6. Export          | dd::exporting::PdfWriter, dd::exporting::Rasterizer | A PDF or PNG made from that SVG                                                                                                  |

Editing on the canvas goes the other way. A gesture reaches dd::editor::Session, which turns it into
a dd::Operation. dd::dsl::update_source writes the operation into the text as the smallest edit that
says it, parses the result, and checks that the new text means what was asked. Then steps 2 to 5 run
again, starting from the previous geometry so that the diagram stays where the reader left it.

## The modules

The core is one C++20 library, `libdiadraw`, split into modules. `export`, `host` and `wasm`, and
the diagram calls of `capi`, are built on top of it as separate targets. Each module is a folder of
`src/` with its public headers in `include/` and its private code in `src/`. An arrow in the picture
means "uses". Only the main uses are drawn: every module uses `model` and `base`, and since the core
is one library, a few small uses go the other way, such as `layout` asking `render` for the outline
of a shape.

![The modules of the core and what uses what](modules.svg)

| Module     | Job                                                                             | Read more                           |
| ---------- | ------------------------------------------------------------------------------- | ----------------------------------- |
| `base`     | Results, JSON, text and its measurement, geometry, colours, regular expressions | [Foundations](foundations.md)       |
| `model`    | The model, the operations that change it, undo, and what a view shows           | [The model](model.md)               |
| `dsl`      | Reading, printing, formatting and patching the text                             | [The text](text.md)                 |
| `layout`   | Positions and routes                                                            | [Layout](layout.md)                 |
| `render`   | SVG, themes, and a list of drawing commands for other painters                  | [Rendering](rendering.md)           |
| `library`  | Shape libraries: built in, on disk, and the checks they must pass               | [Libraries and formats](formats.md) |
| `io`       | Importers and exporters                                                         | [Libraries and formats](formats.md) |
| `editor`   | Gestures as text patches                                                        | [Editing](editing.md)               |
| `canvas`   | Alignment guides, and the scripts that test gestures                            | [Editing](editing.md)               |
| `complete` | Completion                                                                      | [The text](text.md)                 |
| `lsp`      | The language server                                                             | [Hosts](hosts.md)                   |
| `export`   | PNG and PDF                                                                     | [Rendering](rendering.md)           |
| `host`     | Files, libraries on disk and the MCP server, for native programs                | [Hosts](hosts.md)                   |
| `capi`     | The C interface other languages call                                            | [Hosts](hosts.md)                   |
| `wasm`     | The same core as a WebAssembly module, for JavaScript                           | [Hosts](hosts.md)                   |

Around the core are the **hosts**: the web app, the desktop app (the web app inside Tauri), the VS
Code and Confluence extensions, the command line, and the Python, Node.js and Rust packages. They
open files, show windows and pass events. They hold no diagram logic, so every host behaves the
same.

## Rules that hold everywhere

**The model has no coordinates.** Positions come from layout, steered by hints in the text (`pin`,
`align`, `order`). A coordinate appears in the text only when the author pins something at a point.

**Models are values.** Changing a model gives a new one. The two share everything that did not
change, so copying is cheap and an old copy never changes under its reader. See dd::OrderedMap and
dd::SharedVector.

**Every change is an operation.** The text pane, the canvas and the importers all change a model
through the same typed operations. Undo goes back to an earlier model and applies them again.

**The same input gives the same picture.** No clock, no random numbers, no order that depends on
addresses or hashing. Algorithms that want randomness use a fixed seed. So a picture kept in version
control changes only when its text or DiaDraw does.

**Errors are values.** A function that can fail returns dd::Result. Nothing throws across a module's
public functions. (dd::js::Regex does throw for a malformed pattern, but patterns are written in the
code, so that is a mistake by a programmer and not bad input.)

**The core does no input or output.** `libdiadraw` never opens a file, reads a clock or starts a
thread. Hosts hand it text, libraries and callbacks. The `host` module does open files, which is why
it is not part of the core.

**Input is not trusted.** A document, a library or an imported file may come from a stranger. The
parser limits nesting, importers limit what includes may read, loops over parent links stop even if
the parents form a ring, and library drawings pass a sanitizer before they reach a page.

**One thread at a time.** Some caches have locks and some do not, so call the core from one thread
at a time.

## Where to look when you want to change something

| You want to                         | Start at                                                                                                                               |
| ----------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------- |
| Add a word to the language          | [The text](text.md), then `dsl/src/syntax.cpp` and `dsl/src/lower_*.cpp`; [the principles](../../docs/dsl-principles.md) say what fits |
| Change where things go              | [Layout](layout.md)                                                                                                                    |
| Draw a new shape                    | [Rendering](rendering.md), then dd::shape_svg                                                                                          |
| Add a canvas gesture                | [Editing](editing.md), then dd::editor::Session                                                                                        |
| Read another file format            | [Libraries and formats](formats.md), then dd::io::import_diagram                                                                       |
| Know why something is the way it is | [The decision records](../../docs/decisions/README.md)                                                                                 |
