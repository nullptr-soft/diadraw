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

- Native UIs: AppKit with Objective-C++ (macOS), WinUI with C++/WinRT (Windows), gtkmm (Linux),
  each calling the core directly. The web UI is built with Web Components over the WASM module.
- Layout: an in-house layered engine in C++ (no ELK, Graphviz or OGDF).
- SVG output stayed byte-identical to the TypeScript renderer while both existed; snapshots in
  `src/wasm` now pin it.
- Tests use googletest. DiaDraw is under the MIT License; `docs/credits.md` lists third-party code.

## Status

| Milestone | Module | State |
| --- | --- | --- |
| C0 | CMake presets, native + WASM builds, C ABI, CLI stub | done |
| C1 | `model`: model, operations with inverses, history, `resolve_view`, JSON | done: TS core tests ported, corpus parity clean |
| C2 | `dsl`: lossless parser, lowering, print, patch | done: TS DSL tests ported, corpus + random-edit parity clean |
| C3 | `render` + fixed/sequence `layout`: theme, shapes, measure, SVG, router | done: render parity byte-identical on all 916 fixed/sequence corpus views |
| C4 | `layout`: in-house layered engine, constraint pass, stability | done: beats ELK on the benchmark except bends (+0.8%), see below |
| C5 | ship: `@diadraw/wasm`, Web Components front end, native CLI | done |
| C6 | `io`, `library`, `lsp`, `export`: importers, exporters, libraries, language server, PNG/PDF | done: import, export, library, CLI and language-server parity clean (see below) |
| C7 | native shells: macOS (AppKit), Linux (gtkmm), Windows (WinUI) | done: all three build; WinUI builds by default on Windows and runs its gesture tests there |

## Build

Needs CMake 3.25+, Ninja and a C++20 compiler; the WASM preset also needs emsdk. Third-party code
comes through `FetchContent`, so nothing else has to be installed. Run presets from the repository
root. [src/CMakeLists.txt](CMakeLists.txt) registers the source modules; the dependency and
packaging modules live in [cmake/](../cmake/).
Each core module declares its implementation files and public build include path in its
`CMakeLists.txt`. They all share the same `diadraw` static library.

Numbers parse with `std::from_chars` where the standard library has it for `double`, and with
`strtod_l` in the C locale where it does not (Apple's libc++ for macOS before the Python wheels'
13.3 target); CMake checks once (`DD_HAVE_FROM_CHARS_DOUBLE`), and `-DDD_HAVE_FROM_CHARS_DOUBLE=0`
forces the fallback to test it. Reconfigure with `--fresh` after changing the macOS deployment
target.

Each workflow preset runs configure, build and test (and package, where it says so) in one
command:

```bash
cmake --workflow --preset dev               # Debug with ASan/UBSan: core, CLI, the macOS or Linux app, all tests
cmake --workflow --preset dev-headless      # the same without the app's gesture tests (label gui), which open a window
cmake --workflow --preset core              # core, CLI and tests only: no AppKit, gtkmm or WinUI needed
cmake --workflow --preset release           # Release: build, test (without gesture tests) and package the app
cmake --workflow --preset windows           # Windows: build, test and package the WinUI app
cmake --workflow --preset windows-headless  # the same without gesture tests or packaging, as CI runs it
source "$EMSDK/emsdk_env.sh" && cmake --workflow --preset wasm  # configure and build; tests run with npm test
```

| Platform | App | Day to day | Package |
| --- | --- | --- | --- |
| macOS | AppKit | `dev` | `release` (DMG) |
| Linux | gtkmm 4 | `dev` (`xvfb-run -a cmake --workflow --preset dev` without a display) | `release` (tarball, plus DEB and RPM where their tools are installed) |
| Windows | WinUI 3 | `windows` or `dev` | `release` or `windows` (ZIP) |
| Web | WebAssembly core | `wasm`, or `npm run build -w @diadraw/wasm` | `npm run build` |

On a fresh build tree, `dev` and `release` build the app of the platform they run on
(`DIADRAW_BUILD_MACOS` on macOS, `DIADRAW_BUILD_GTK` on Linux, which needs gtkmm 4 and libcurl,
and `DIADRAW_BUILD_WINUI` on Windows with MSVC). They follow the option's cached value, so a tree
configured earlier with `-DDIADRAW_BUILD_GTK=OFF` keeps it until `cmake --fresh --preset dev`. On
Windows MSVC gets no sanitizers, and `windows` builds the same app as `release` with debug
information. Where no GUI toolkit is installed, as in a cloud container, use `core`. The `release`
workflow runs the tests before packaging, so it needs them built (the default
`DIADRAW_BUILD_TESTS=ON`). The gesture tests also run on their own with
`ctest --preset dev-gui` (or `windows-gui`).

On Windows the presets use Ninja, which finds MSVC only in a Visual Studio developer
environment. From a plain PowerShell or Command Prompt window, `cmake/MSVCEnvironment.cmake` sets
that up before `project()`: it finds the newest Visual Studio 2022 17.5 or later with the C++ tools
(any edition, or the Build Tools) with `vswhere`, runs its `VsDevCmd.bat` for this machine's
architecture (x64 or ARM64), and uses the compiler, Windows SDK and Ninja it sets up. It caches what
it found, and passes the include and library paths to the build, so `cmake --build`, `ctest` and
`cpack` work from the same plain shell. `cmake --fresh` looks for Visual Studio again.

In an x64 (or ARM64) Native Tools Command Prompt CMake uses that prompt's compiler instead. A build
folder configured there can move to a plain shell: configure it again from there (a `--workflow` or
`--preset` run does), and it gets the environment of the same Visual Studio, toolset and
architecture. The stock Developer Command Prompt and Developer PowerShell target 32-bit x86, which
the build refuses. A build folder left with empty compiler flags (`CMAKE_<LANG>_FLAGS*`,
`CMAKE_*_LINKER_FLAGS*`) by an earlier configure that found no compiler is repaired on the next one;
for anything else, `cmake --fresh`. To build with MinGW or clang instead, set `CXX` and `CC`, or use
a MinGW generator.

The individual presets still work on their own. For a release build without testing or
packaging, use `cmake --preset release && cmake --build --preset release`.

Every preset builds outside the repository, in `diadraw-build/<preset>` next to the checkout
(for `~/Developer/diadraw` that is `~/Developer/diadraw-build/dev`, `.../release` and so on).
If a preset directory was configured before the move to the repository root, reconfigure it
with `cmake --fresh --preset <name>` from the root so its cache uses the new source directory.

## Native shells

The shells only hold widgets. What they share lives in C++: `canvas/canvas.hpp` (hit-testing,
selection, drag-to-place with hint preview, connecting, inline-edit requests and the overlay, as
a display list), `host/include/host/document.hpp` (the session, views, status line, gestures turned into
text edits, exports, importing from disk), `dsl/highlight.hpp` (syntax colouring) and
`canvas/script.hpp` (the gesture scripts' interpreter, through a `ScriptShell` each shell
implements: the macOS, GTK and WinUI apps', and the web app's test build through the
WebAssembly module). `canvas/guides.hpp` snaps a dragged box to the alignment guides, and the
overlay draws them. Each shell adds a painter for the display list and its own text view.

The menu commands are described once, in `host/data/commands.txt`: each command's id, label,
shortcuts, when it is enabled and which apps have it. `host/include/host/commands.hpp` reads it
for the native apps, and the web app reads the same file (`src/apps/web/src/commands.ts`). The GTK
and web apps draw their menus and shortcuts from it; the WinUI and macOS apps follow (see
[the decision](../docs/decisions/menus-and-commands-are-described-once.md)). A command the table
gives an app that has no handler for it fails that app's gesture tests.

| Shell | Where | Build |
| --- | --- | --- |
| macOS, AppKit + Objective-C++ | `apps/macos` | on by default on macOS: `diadraw-build/dev/apps/macos/DiaDraw.app` |
| Linux, gtkmm 4 | `apps/gtk` | on by default on Linux; on macOS `brew install gtkmm4` and `-DDIADRAW_BUILD_GTK=ON` |
| Windows, WinUI 3 + C++/WinRT | `apps/winui` | on by default with MSVC: `diadraw-build/windows/apps/winui/DiaDraw.exe`; see `apps/winui/README.md` |

File › Cloud Storage (Google Drive and OneDrive) is shared too: `host/include/host/cloud.hpp`
signs in through the system browser and a loopback redirect (OAuth with PKCE), and reads and
writes files over each service's REST API with the platform's HTTPS client (libcurl on macOS and
Linux, WinHTTP on Windows), off the UI thread. Its OAuth client IDs are CMake cache variables;
see [docs/guide/cloud-storage.md](../docs/guide/cloud-storage.md). Without libcurl the
`diadraw_cloud` library and its tests are left out, and the macOS and GTK apps refuse to configure.

Both run the same gesture scripts (`apps/shell-tests`, `ctest -L gui`) and must leave the same
text. `DIADRAW_SCRIPT=<file>` and `DIADRAW_SNAPSHOT=<png>` drive an app from the environment; such
runs never take focus and ignore real input.

## PNG and PDF export

`diadraw render file.draw -o out.png|out.pdf` goes through the interfaces in
`export/include/diadraw/export/export.hpp`. Each backend is one source file, picked at configure time, so
replacing one means adding `export/src/png_<name>.cpp` or `pdf_<name>.cpp` and setting the option:

| Option | Values | Default |
| --- | --- | --- |
| `DIADRAW_PNG_BACKEND` | `lunasvg` (MIT, fetched by CMake, system fonts), `none` | `lunasvg` |
| `DIADRAW_PDF_BACKEND` | `builtin` (vector, standard Helvetica, nothing embedded), `none` | `builtin` |

The built-in PDF writer covers the SVG DiaDraw renders (shapes, paths, markers, nested drawings,
opacity, dashes, text); gradients, filters and images in library art are left out.

## Checks beyond the unit tests

```bash
node tools/parity-highlight.mjs     # syntax tokens against the web editor's CodeMirror tokenizer
```

```bash
node tools/import-coverage.mjs corpus/plantuml corpus/structurizr   # what the importers drop
```

Both run from the repo root after `npm run build -w @diadraw/wasm`. `parity-highlight` tokenizes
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
  namespace named after the file (`namespace io_test {`, or `dd::host::feedback_test` for one
  written inside `dd::host`), with the module in front when two test files of one target share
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
