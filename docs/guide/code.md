# DiaDraw's code

For people who change DiaDraw, or who call it from a program of their own. To draw diagrams you need
nothing on this page.

The code is in [DiaDraw's repository](https://github.com/nullptr-soft/diadraw), under the
[MIT licence](../../README.md#licensing).

## Where to start

| You want to                                       | Read                                                                                                                     |
| ------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------ |
| Check or draw diagrams from a program             | The packages for [Python](python.md), [Node.js](../../bindings/node/README.md) and [Rust](../../bindings/rust/README.md) |
| Draw diagrams in a web page                       | [Diagrams in Markdown](markdown.md)                                                                                      |
| Understand how the parts fit                      | [Architecture](../architecture.md)                                                                                       |
| Know why something is as it is                    | [The decisions](../decisions/README.md), one short page each                                                             |
| Change the language                               | [The principles of the DSL](../dsl-principles.md)                                                                        |
| Correct a page of this website                    | The **Edit page** link at the foot of the page                                                                           |
| Offer Google Drive and OneDrive in your own build | [Setting up Google Drive and OneDrive](../cloud-storage-setup.md)                                                        |
| Release a version                                 | [Releasing](../releasing.md)                                                                                             |
| Report a bug, or suggest something                | [Reporting bugs and giving feedback](feedback.md)                                                                        |

## How it is built

Every app and package runs one core, written in C++. The web app, the desktop
app and VS Code load it as WebAssembly.

```diadraw example title="From the text to the picture, and back"
model {
  text = process "The text"
  document = process "The model"
  geometry = process "A view, laid out"
  picture = process "The picture"

  text -> document "parse"
  document -> geometry "lay out"
  geometry -> picture "render"
  picture -> text "an edit on the canvas"
}

view main {
  include *
  layout direction right
}
```

| Folder            | What it holds                                                              |
| ----------------- | -------------------------------------------------------------------------- |
| `src/`            | The core: [how to build and test it](../../src/README.md)                  |
| `src/apps/`       | The web app, the desktop app, the VS Code extension and the Confluence app |
| `bindings/`       | The packages for Python, Node.js and Rust                                  |
| `assets/builtin/` | The sources of the built-in libraries                                      |
| `corpus/`         | Diagrams that the tests read                                               |
| `docs/`           | The text of these pages                                                    |
| `site/`           | [The website](../../site/README.md)                                        |

[The repository's README](../../README.md#repository-map) has the whole map.

## Building and testing

You need CMake 3.25 or newer, Ninja, a C++20 compiler and Node 20 or newer; the website needs Node
22.23.4 or newer. The commands marked with a star also need [Emscripten](../../src/README.md#build),
to build the core as WebAssembly.

| To                                                       | Run                                                       |
| -------------------------------------------------------- | --------------------------------------------------------- |
| Build the core and the command line, and run their tests | `cmake --workflow --preset core`                          |
| Install what the JavaScript code needs                   | `npm ci`                                                  |
| Build what draws the website's diagrams                  | `npx turbo run build --filter=@diadraw/markdown` ★        |
| Run the web app while you change it                      | `npm run dev:web` ★                                       |
| Run the website while you change it                      | `npm ci --prefix site`, once, and then `npm run dev:site` |
| Check the format and the rules                           | `npm run check`                                           |
| Test the JavaScript code                                 | `npm test` ★                                              |

## How the text is read

| Part                                     | What it does                                                                                                           |
| ---------------------------------------- | ---------------------------------------------------------------------------------------------------------------------- |
| [`diadraw.grammar`](../diadraw.grammar)  | Specifies the grammar in Lezer notation, as a reference. Nothing compiles it                                           |
| The parser, `src/dsl/src/syntax.cpp`     | Is written by hand and goes on after an error. It builds the tree that the grammar describes, with the same node names |
| `parse(source)`, `src/dsl/src/lower.cpp` | Turns the tree into the model. It also returns the errors and warnings, and where each thing is in the text            |
| `print(model)`                           | Writes the model as text. Every file of the corpus reads back the same                                                 |

Open work on the language is in the [backlog](../backlog.md#dsl).

## Names in the model

`parse` gives a program the document as a model, an object that you can also write as JSON.
[`src/wasm/src/types.ts`](../../src/wasm/src/types.ts) describes every part of it. Most names are
the words of the language. The main ones that are not:

| In the text                                              | In the model                                                                          |
| -------------------------------------------------------- | ------------------------------------------------------------------------------------- |
| The label of an element, a group or a scenario           | `name`                                                                                |
| `classifier`, `tag`                                      | `classifiers` and `tags`, two lists                                                   |
| `model "Shop"`                                           | `title`                                                                               |
| `attribute "x"` under an element                         | `compartments`, each with a `name` and its `lines`                                    |
| `scenario`, `theme … extends`, `kind`, `style`           | `scenarios`, `themes`, `kinds` and `styles`, lists of the model                       |
| `extends` of a theme, the kind that a `kind` is built on | `extends`, and `base`                                                                 |
| `view v of shop`, of an element                          | `scope` of the view                                                                   |
| `view v of login`, of a scenario                         | `scenario` of the view                                                                |
| `include container tag "x"`, `align tag "db"`            | `kind:container tag:x` in the view's `include`, and `tag:db` in the hint's `elements` |
| `prop "k" "v"`                                           | `properties`                                                                          |
| `group "Build" { … }`                                    | `groups` of the model, and `group` of each element directly inside                    |
| `a <-> b`                                                | `bidirectional` of the relationship                                                   |
| `on` a line with a name                                  | `onRelationship` of the element                                                       |
| `style container tag "x" { … }`                          | `target` (`elements` or `relationships`), `kind`, `tag` and `style`                   |
| `import "uml"`, a library                                | `libraries` of the model                                                              |

A view's layout hints are the list `hints`. Each has a `kind`:

| In the text                     | `kind`      | What else it holds                                             |
| ------------------------------- | ----------- | -------------------------------------------------------------- |
| `pin a below b`                 | `pin`       | `element`, `placement`, `reference`                            |
| `pin a b first`                 | `pinEnd`    | `elements`, and `end`: `first` or `last`                       |
| `pin a at 10, 20 size 120, 60`  | `pinAt`     | `element`, `x`, `y`, and `width` and `height` if it has a size |
| `route a -> b via 1, 2`         | `route`     | `relationship`, `points`, `exit`, `entry`                      |
| `size a 200, 80`                | `size`      | `element`, `width`, `height`                                   |
| `rotate a 30`                   | `rotate`    | `element`, `degrees`                                           |
| `connector "A" a -> b`          | `connector` | `relationship`, `label`                                        |
| `align a b`                     | `align`     | `elements`, and `axis`: `across`, `horizontal` or `vertical`   |
| `order a b`                     | `order`     | `elements`                                                     |
| `layout of api direction right` | `direction` | `element`, `direction`                                         |

A view's notes, texts, boxes, legends and arrows are the list `decorations`. Each has a `kind`, such
as `note`, and what it needs of these:

| In the text           | In the decoration                                                                        |
| --------------------- | ---------------------------------------------------------------------------------------- |
| Its name and its text | `name`, `text`                                                                           |
| `right of a`          | `placement`, here `right-of`, and `reference`                                            |
| `around a b`          | `around`                                                                                 |
| `at 10, 20`           | `at`, a point                                                                            |
| `size 200, 80`        | `width`, `height`                                                                        |
| `memo -> a`           | `from` and `to`, each with an `id`, and `decoration: true` where the end is a decoration |

## Libraries in C++

`LibrarySet` holds the libraries that a document imports. These are its calls:

| Call                 | What it gives                                                                                                             |
| -------------------- | ------------------------------------------------------------------------------------------------------------------------- |
| `renderer()`         | What a drawing needs of the libraries: their shapes, kinds, relationship kinds, themes and notations, as one `LibraryArt` |
| `theme_resolver()`   | The themes alone                                                                                                          |
| `notations()`        | The notations of every library, for a picker                                                                              |
| `notation_problem()` | Why a view's `notation` cannot be drawn                                                                                   |

Two functions of the renderer take them further. `notation_art()` gives the `LibraryArt` for one
view, drawn in its notation. `create_measure(theme, shapes, kinds)` gives sizes of elements that
match the drawing.

`RenderOptions` takes the parts of a `LibraryArt` under the same names, such as `shapes` and
`kinds`. It has no `notations`: a notation reaches the drawing through `notation_art()`.

## How the built-in libraries are built

Each library's source folder is `assets/builtin/<name>/`. After a change, build the libraries into
the core, which needs Emscripten:

```bash
npm run build -w @diadraw/wasm
node tools/gen/builtin_libraries.mjs
```

It writes two kinds of file, which the core compiles in:

| File, in `src/library/src/` | What it holds                                                                                    |
| --------------------------- | ------------------------------------------------------------------------------------------------ |
| `builtin/<name>.inc`        | One built library, its JSON one value per line                                                   |
| `builtin_libraries.inc`     | The list: each library's version and description, and its kinds with their labels and categories |

- Changes to different libraries, or to different kinds of one library, merge without conflicts.
- The core reads a built-in library only when a document or a host first asks for it.
- Listing the libraries, or the kinds that **Add shape** offers, reads only the list.

### Libraries that a script writes

Five source folders are generated. Change the script in `tools/gen/`, not the folder, and run
`builtin_libraries.mjs` after it:

| Script                                                    | It writes the folder from                                                  |
| --------------------------------------------------------- | -------------------------------------------------------------------------- |
| `bpmn_library.mjs`, `cmmn_library.mjs`, `dmn_library.mjs` | The script itself                                                          |
| `aws_library.mjs`                                         | AWS's icon package (`--package`) and `aws_catalog.json`                    |
| `gcp_library.mjs`                                         | Google's two ZIPs of icons (`--core`, `--category`) and `gcp_catalog.json` |

Two more write the names that the importers read, from files that you download first:

- `aws_import_names.mjs` reads PlantUML's standard library (`--plantuml`), aws-icons-for-plantuml
  (`--aws-icons`), Structurizr's themes (`--structurizr`) and `aws_import_names.json`.
- `gcp_import_names.mjs` reads PlantUML's standard library (`--plantuml`), Structurizr's themes
  (`--structurizr`) and `gcp_import_names.json`.

A third, `drawio_aws_names.mjs`, writes the names of draw.io's AWS shapes. It downloads nothing. Run
it and `aws_import_names.mjs` after `aws_library.mjs`, since they read that library.

### draw.io's stencils

`assets/drawio/` holds draw.io's sets of shapes, for building and testing alone
([draw.io stencils](../libraries/drawio-stencils.md)). A script makes the folder from the draw.io
version that it names. The first command needs Emscripten too:

```bash
npm run build -w @diadraw/wasm
node tools/gen/drawio_stencils.mjs                   # downloads draw.io's files
node tools/gen/drawio_stencils.mjs --from ../drawio  # or reads a copy at that version
```

`diadraw lib build --drawio` makes separate libraries, not such a folder.
