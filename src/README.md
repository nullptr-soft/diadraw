# DiaDraw C++ core (`libdiadraw`)

The platform-independent C++20 core of DiaDraw. It is built five ways from this one CMake tree:

- a native static library with a stable C ABI (`capi/include/diadraw/diadraw.h`) for native shells
  and language bindings (the Rust crates in [`bindings/rust`](../bindings/rust/README.md));
- a WebAssembly module (`diadraw-build/wasm/diadraw.mjs` + `.wasm` + `.d.ts`) for the web app and VS Code;
- the native `diadraw` command-line tool;
- a Python extension module (`bindings/python`, nanobind) for the `diadraw` Python package, built
  by `pip install .` from the repository root (see
  [bindings/python/README.md](../bindings/python/README.md));
- a Node.js addon (`bindings/node`, `@diadraw/node`), built by cmake-js with
  `DIADRAW_BUILD_NODE=ON` (see [bindings/node/README.md](../bindings/node/README.md)).

It began as a port of a TypeScript implementation, checked against it on the corpus module by
module; the TypeScript engine has since been removed, and every JavaScript host (the web app, the
VS Code extension) runs this core as one WebAssembly module (`@diadraw/wasm`). The architecture
proposal and milestones are in the project doc "DiaDraw C++ core: architecture proposal".

## Decisions

- Native UIs: AppKit (macOS), gtkmm (Linux) and WinUI (Windows) apps called the core directly; the
  desktop app, the web app in Tauri (`apps/desktop`), replaced them. The web UI is built with Web
  Components over the WASM module.
- Layout: an in-house layered engine in C++ (no ELK, Graphviz or OGDF).
- SVG output stayed byte-identical to the TypeScript renderer while both existed; snapshots in
  `src/wasm` now pin it.
- Tests use googletest. DiaDraw is under the MIT License; `docs/credits.md` lists third-party code.

## Status

| Milestone | Module | State |
| --- | --- | --- |
| C0 | CMake presets, native + WASM builds, C ABI, CLI stub | done |
| C1 | `model`: model, operations, history, `resolve_view`, JSON | done: TS core tests ported, corpus parity clean |
| C2 | `dsl`: lossless parser, lowering, print, patch | done: TS DSL tests ported, corpus + random-edit parity clean |
| C3 | `render` + fixed/sequence `layout`: theme, shapes, measure, SVG, router | done: render parity byte-identical on all 916 fixed/sequence corpus views |
| C4 | `layout`: in-house layered engine, constraint pass, stability | done: beats ELK on the benchmark except bends (+0.8%), see below |
| C5 | ship: `@diadraw/wasm`, Web Components front end, native CLI | done |
| C6 | `io`, `library`, `lsp`, `export`: importers, exporters, libraries, language server, PNG/PDF | done: import, export, library, CLI and language-server parity clean (see below) |
| C7 | native shells: macOS (AppKit), Linux (gtkmm), Windows (WinUI) | done, then retired: the apps were removed for the desktop app (Tauri) |

## Build

Needs CMake 3.25+, Ninja and a C++20 compiler; the WASM preset also needs emsdk. Third-party code
comes through `FetchContent`, so nothing else has to be installed. Run presets from the repository
root. [src/CMakeLists.txt](CMakeLists.txt) registers the source modules; the dependency modules
live in [cmake/](../cmake/).
Each core module declares its implementation files and public build include path in its
`CMakeLists.txt`. They all share the same `diadraw` static library.

Numbers parse with `std::from_chars` where the standard library has it for `double`, and with
`strtod_l` in the C locale where it does not (Apple's libc++ for macOS before the Python wheels'
13.3 target); CMake checks once (`DD_HAVE_FROM_CHARS_DOUBLE`), and `-DDD_HAVE_FROM_CHARS_DOUBLE=0`
forces the fallback to test it. Reconfigure with `--fresh` after changing the macOS deployment
target.

Each workflow preset runs configure, build and test in one command:

```bash
cmake --workflow --preset dev               # Debug with ASan/UBSan: core, CLI and tests
cmake --workflow --preset core              # the same, the name the docs and CI's unity jobs use
cmake --workflow --preset release           # Release: build and test
cmake --workflow --preset windows           # Windows (MSVC): build and test the core and CLI
cmake --workflow --preset docs              # the C++ guide and API reference; needs Doxygen (see below)
source "$EMSDK/emsdk_env.sh" && cmake --workflow --preset wasm  # configure and build; tests run with npm test
```

| Platform | App | Day to day | Package |
| --- | --- | --- | --- |
| macOS | the desktop app (Tauri, `apps/desktop`) | `dev` for the core and CLI | `npm run build:native -w @diadraw/desktop` |
| Linux | the desktop app (Tauri, `apps/desktop`) | `dev` for the core and CLI | `npm run build:native -w @diadraw/desktop` |
| Windows | the desktop app (Tauri, `apps/desktop`) | `windows` for the core and CLI | `npm run build:native -w @diadraw/desktop` |
| Web | WebAssembly core | `wasm`, or `npm run build -w @diadraw/wasm` | `npm run build` |

On Windows MSVC gets no sanitizers, and `windows` builds the core and CLI with debug information.
The workflows run the tests, so they need them built (the default `DIADRAW_BUILD_TESTS=ON`).

On Windows the presets use Ninja, which finds MSVC only in a Visual Studio developer
environment. From a plain PowerShell or Command Prompt window, `cmake/MSVCEnvironment.cmake` sets
that up before `project()`: it finds the newest Visual Studio 2022 17.5 or later with the C++ tools
(any edition, or the Build Tools) with `vswhere`, runs its `VsDevCmd.bat` for this machine's
architecture (x64 or ARM64), and uses the compiler, Windows SDK and Ninja it sets up. It caches what
it found, and passes the include and library paths to the build, so `cmake --build` and `ctest`
work from the same plain shell. `cmake --fresh` looks for Visual Studio again.

In an x64 (or ARM64) Native Tools Command Prompt CMake uses that prompt's compiler instead. A build
folder configured there can move to a plain shell: configure it again from there (a `--workflow` or
`--preset` run does), and it gets the environment of the same Visual Studio, toolset and
architecture. The stock Developer Command Prompt and Developer PowerShell target 32-bit x86, which
the build refuses. A build folder left with empty compiler flags (`CMAKE_<LANG>_FLAGS*`,
`CMAKE_*_LINKER_FLAGS*`) by an earlier configure that found no compiler is repaired on the next one;
for anything else, `cmake --fresh`. To build with MinGW or clang instead, set `CXX` and `CC`, or use
a MinGW generator.

The individual presets still work on their own. For a release build without testing, use
`cmake --preset release && cmake --build --preset release`.

Every preset builds outside the repository, in `diadraw-build/<preset>` next to the checkout
(for `~/Developer/diadraw` that is `~/Developer/diadraw-build/dev`, `.../release` and so on).
If a preset directory was configured before the move to the repository root, reconfigure it
with `cmake --fresh --preset <name>` from the root so its cache uses the new source directory.

## The code's documentation (Doxygen)

To learn how the core works, start with [the guide](docs/architecture.md): the architecture, then a
page about each part and its algorithms, in [docs/](docs/). [Doxygen](https://www.doxygen.nl/) 1.9.8
or later writes the guide and a browsable reference of all the C++ code, public and private, from
its comments. It is a local tool: nothing publishes it, and CI does not run it. Install it (`brew install doxygen graphviz`,
`apt install doxygen graphviz` on Ubuntu 24.04 or Debian 13, or `winget install DimitriVanHeesch.Doxygen Graphviz.Graphviz`;
Graphviz is optional and adds the include and inheritance graphs), then:

```bash
cmake --workflow --preset docs   # writes ../diadraw-build/docs/cpp-api/index.html
```

[cmake/Doxygen.cmake](../cmake/Doxygen.cmake) holds the settings and [api.md](api.md) is the front
page. A new page of the guide goes in `docs/`, in the list in `Doxygen.cmake` and in the table in
`api.md`; its links are relative, and its pictures are views of
[docs/diagrams.draw](docs/diagrams.draw), which `npm run docs:diagrams` draws. When you change how
something works, change its page in the same pull request. Write comments as before: `///` with Markdown, `/** */` in the C header, no `\brief` or
`\param`. The first sentence is the summary in lists, so keep it whole:

- Doxygen ends it at a `.` followed by anything but a letter, a digit, `_`, `)`, `,`, `:`, `;` or
  another dot, even inside backticks, and newer versions at a `?` too: write "such as", not "e.g.",
  and "a dot", not `` `.` ``, and keep `` `bpmn.<name>` `` or `` `{ label?: … }` `` for a later
  sentence.
- Put HTML tags and escapes such as `\n` in backticks, and code holding a `'` in double backticks.
  Write a lone backslash, a lone dot or `"""` in words, and end no code span with a dot.

The build prints a warning for most comments it cannot read; there are none now, so fix any it
shows. A raw string holding quotes in a header makes 1.9.8 leave out the whole file without one.

## The documentation of the TypeScript and Rust code (TypeDoc, rustdoc)

[TypeDoc](https://typedoc.org/) and rustdoc do the same for the rest of the code, from its comments.
They are local tools too. TypeDoc comes with `npm ci`, and rustdoc with Rust:

```bash
npm run docs:ts                  # writes ../diadraw-build/docs/ts-api/index.html
npm run docs:rust                # writes ../diadraw-build/rust/doc/diadraw/index.html
npm run docs:rust -- --desktop   # the desktop app's shell too: .../doc/diadraw_desktop_lib/index.html
```

[typedoc.json](../typedoc.json) lists the packages and apps, each source file a module with what it
exports; [tsconfig.docs.json](../tsconfig.docs.json) reads them all from source, so nothing has to be
built first. In TypeScript a comment is a `/** */` right above what it is about: a `//` comment
does not show. In Rust it is `///`, or `//!` at the top of a file, and rustdoc warns about a
public item of the bindings' crates without one. Neither tool prints a warning now, so fix any it
shows.

## The retired native shells

The native apps (AppKit on macOS, gtkmm on Linux, WinUI on Windows) are retired for the desktop
app, the web app in Tauri
([the decision](../docs/decisions/the-desktop-app-is-the-web-app-in-tauri.md)).
The C++ only they used (the windowless canvas and the document, menus, inspector and panels in
`host/`) is gone. Two parts outlive them: `canvas/script.hpp`, the gesture scripts' interpreter,
which the web app's test build runs through the WebAssembly module (`src/apps/e2e`), and the data
files in `host/data/` (the menu commands, the canvas help, the colour swatches and the credits),
which the web app reads (`src/apps/web/src/commands.ts`, see
[the decision](../docs/decisions/menus-and-commands-are-described-once.md)). `host/` keeps what the
CLI, the language server, the MCP server and the bindings share: files, libraries on disk,
exporting a diagram and the corpus examples.

## PNG and PDF export

`diadraw render file.draw -o out.png|out.pdf` goes through the interfaces in
`export/include/diadraw/export/export.hpp`. Each backend is one source file, picked at configure time, so
replacing one means adding `export/src/png_<name>.cpp` or `pdf_<name>.cpp` and setting the option:

| Option | Values | Default |
| --- | --- | --- |
| `DIADRAW_PNG_BACKEND` | `lunasvg` (MIT, fetched by CMake, system fonts), `none` | `lunasvg` |
| `DIADRAW_PDF_BACKEND` | `builtin` (vector; embeds Inter when the host gives it, else standard Helvetica), `none` | `builtin` |

The built-in PDF writer covers the SVG DiaDraw renders (shapes, paths, markers, nested drawings,
opacity, dashes, text). What it cannot draw (gradients, filters and images in library art, labels in
a font it has not) it offers to the host as `PdfPicture`s; without them it draws the nearest it can.
The WebAssembly module has the PDF writer too, with `DIADRAW_PNG_BACKEND` always `none`.

## Checks beyond the unit tests

clang-tidy, with the checks in [.clang-tidy](../.clang-tidy). It needs a build that compiles each
source on its own, and takes about an hour on four cores. The tests run without the static
analyzer, which takes longest and does not follow `ASSERT_TRUE`, and without the check for a missing
comma, which their wrapped expected messages set off:

```bash
cmake --preset core -B ../diadraw-build/tidy -DCMAKE_UNITY_BUILD=OFF -DDIADRAW_SANITIZE=OFF \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
run-clang-tidy -quiet -p ../diadraw-build/tidy "$PWD"'/src/(?!.*/tests/).*\.cpp$'
run-clang-tidy -quiet -checks='-clang-analyzer-*,-bugprone-suspicious-missing-comma' \
  -p ../diadraw-build/tidy "$PWD"'/src/.*/tests/.*\.cpp$'
```

There are no findings now, so fix any it shows, or explain a false one with a `NOLINT` comment.

```bash
node tools/parity-highlight.mjs     # syntax tokens against the web editor's CodeMirror tokenizer
```

```bash
node tools/import-coverage.mjs corpus/plantuml corpus/structurizr   # what the importers drop
```

The two Node.js scripts run from the repo root after `npm run build -w @diadraw/wasm`. `parity-highlight` tokenizes
every corpus file, and the DSL each importable file turns into, with the core and with the web
app's stream tokenizer (2,853 texts, 1.48M tokens, 0 differences). `import-coverage` reports, per
format and PlantUML diagram type, how many files import cleanly and what is dropped most.
`src/wasm` pins the SVG of every view of the sample documents as a snapshot.

### The TypeScript reference, retired

The core began as a port of a TypeScript implementation (`@diadraw/core`, `dsl`, `layout`,
`render`, `import`, `library`, `language-server`). Parity tools compared the two over the corpus
until the TypeScript packages were removed; their last results:

| Tool | Compared | Last result |
| --- | --- | --- |
| `parity-model` | model JSON and `resolveView` of every corpus file | 1,343 files, 0 differences |
| `parity-dsl` | parse, print, source maps, 5,943 random `updateSource` edits | 0 differences |
| `parity-render` | SVG of every `fixed` and `sequence` view, byte for byte | 916 views, 0 differences |
| `parity-import [--stencils]` | every importer, model and report | 1,381 files, 0 differences |
| `parity-export [--format bpmn]` | draw.io and BPMN XML, byte for byte | 1,345 models, 0 differences |
| `parity-regex` | `dd::js::Regex` against V8 on the importers' own calls | 1.5M calls, 0 differences |
| `parity-library [--drawio 1000]` | library builds, semver, palettes with art | 0 differences |
| `parity-lsp`, `parity-lsp-server` | language features and the server (native and WebAssembly) | 681 requests, 0 differences |

The generated tables the core compiles in ([tools/gen/](../tools/gen/)) come from the same sources as
before and were regenerated byte for byte by the C++ generators: built-in libraries
(`builtin_libraries.mjs`, from `assets/builtin/`), C4-PlantUML signatures (`c4_signatures.mjs`,
from [third_party/C4-PlantUML/](../third_party/C4-PlantUML/)) and draw.io's stencil sets
(`drawio_stencils.mjs`, into `assets/drawio/`). Those sets are restricted: they are for building
and testing only, no build ships them, and hosts read them only from `$DIADRAW_DRAWIO` (see
[assets/NOTICE](../assets/NOTICE)).

## The layered engine (C4)

`layout/src/layered.cpp` replaces ELK: depth-first cycle breaking, network-simplex layering (pins
along the flow become layering constraints, labelled edges get a label layer), dummy nodes,
layer sweeps with transposition from several starts (order hints and pins across the flow are
kept), Brandes–Köpf coordinates, channel routing with crossing-aware tracks, and recursive layout
of containers. Edges between containers and ports on sides the flow cannot reach are routed
around the nodes afterwards; hints still unmet go through the constraint pass
(`constraints.cpp`, a port of the TypeScript one). With a previous layout, its order seeds the
ordering and wins ties.

`@diadraw/bench` (corpus views plus synthetic flows of 50, 100 and 200 nodes, since removed) ran
on both engines. `diadraw-bench` (`layout/bench`, see [docs/benchmarks.md](../docs/benchmarks.md))
now scores the C++ engine the same way, on a larger corpus. Totals, C++ against ELK
([full table](layout/bench/c4-vs-elk.md)):

| metric | ELK | C++ | change |
| --- | ---: | ---: | ---: |
| crossings | 616 | 428 | −31% |
| bends | 759 | 765 | +0.8% |
| area (px²) | 36.1 M | 34.0 M | −6% |
| edge length (px) | 474,020 | 365,512 | −23% |
| label overlaps | 0 | 0 | |
| unmet hints | 0 | 0 | |
| drift after an edit (px) | 6,565 | 4,339 | −34% |
| order flips after an edit (%) | 121.4 | 102.8 | −15% |
| time (ms) | 226 | 34 | 6.6× faster |

Since then the engine moves bend points and nodes in line with where their lines attach, where
there is room: 633 bends on the same cases, 17% fewer than ELK, with no more crossings.

Every layered view in the corpus (588, from all importers) lays out and renders without error,
in 360 ms in total.

## Layout

```
src/                   CMake project and presets
  <module>/
    include/           public headers, with their existing include paths
    src/               implementation and private headers
    tests/             module tests, where applicable
    bench/             benchmarks, where applicable (layout/bench/)
  apps/                native CLI, app shells, icons and shared shell tests
  wasm/                JavaScript package and C++ embind bindings
  tests/               shared googletest helpers
  tools/               generators, highlighter check and import coverage
assets/                built-in libraries, draw.io stencil sets (build and tests only) and notices
bindings/              Python (nanobind), Node.js (Node-API) and Rust (C ABI) bindings
```

## Conventions

- Format C++ and Objective-C++ with clang-format by the root `.clang-format`, at the version in
  `.clang-format-version` (`pipx install clang-format==$(cat .clang-format-version)`; another
  version formats some lines differently). `npm run format:cpp` formats the lines changed since
  the merge base with `origin/main`, and `npm run lint:cpp` checks them;
  `node tools/clang-format.mjs --all` formats every file, and CI checks every file with
  `--all --check`. Files listed in `.clang-format-ignore` (generated code compared byte for
  byte, `third_party/`) are left alone.
- Never move an object in one argument of a call and read it in another
  (`map.set(e.id, std::move(e))`): GCC on x86-64 and MSVC evaluate arguments right to left, so
  the read sees a moved-from object. Take what you need first. `python3 tools/check-move-order.py`
  finds these.
- No I/O, threads, clocks or platform headers in the core; hosts pass those in.
- Regular expressions use `dd::js::Regex` (`base/js_regex.hpp`), never `std::regex`, which differs
  between the three standard libraries, works on bytes, is several times slower on libc++ and
  overflows the stack on long input with libstdc++. `python3 tools/check-no-std-regex.py` finds
  an `#include <regex>` outside tests.
- The presets build each target in batches of sources compiled as one file (CMake unity builds).
  A name private to one source (in an anonymous namespace, or `static`) must not clash with a
  private name of another source of the same target in the same namespace, nor hide a name its
  namespace already has (`trim`, `split_lines`): share a helper two sources need instead of
  copying it, and give a private one a name of its own. Each test file puts its contents in a
  namespace named after the file (`namespace io_test {`, or `dd::io::mermaid_test` for one
  written inside `dd::io`), with the module in front when two test files of one target share
  a name (`layout_json_test`). A `using namespace` at namespace scope reaches the sources after
  it too: in a new source, prefer a namespace alias, using-declarations, or a directive inside a
  function. A CI job builds the core without unity builds, and with each target
  as a single unit.
- Lists that features add to (keywords, shapes, style keys, test lists) have one entry per line,
  in byte (ASCII) order where the order shows nowhere, so that two pull requests adding
  different entries touch different lines. Where the order shows (an enum, an inspector's
  fields, the shapes a menu offers), add an entry beside the one it is most like, not at the end.
- Errors are `dd::Result<T>` values; nothing throws across the public API.
- Models are values: collections share their items between snapshots, so copying a `Model` is
  cheap and an operation only copies what it changes.
- JSON keeps the shapes the TypeScript implementation used; `src/wasm/src/types.ts` describes them.
