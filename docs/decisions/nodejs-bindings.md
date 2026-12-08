# Node.js bindings

- **Node-API over the C++ core, not the C ABI.** `@diadraw/node` (`bindings/node`) is a
  node-addon-api addon that calls the core and `host/` directly, like the WebAssembly bindings do, so it needs
  nothing added to `diadraw.h`; the C ABI grows for hosts that can only call C. Node-API version
  8 keeps one binary working across Node versions and in worker threads.
- **The same values as `@diadraw/wasm`.** Models, operations, diagnostics and import results
  cross as JSON in the shapes of `@diadraw/wasm`'s types, which the package re-exports, so code
  moves between the browser module and the addon; the addon throws where the module would.
- **Libraries resolve like the CLI's.** The addon works on files, so it goes through
  `host/diagram.hpp`: the lockfile next to the document, the cache, the built-ins and draw.io's
  sets, offline. That layer keeps process-wide state, so calls into it take one lock.
- **Built by cmake-js from the repository root** with tests, the CLI and the apps off, into
  `diadraw-build/node`; the static libraries are built position-independent when the addon is on.
  The package builds from the repository for now; prebuilt binaries come with publishing it.
