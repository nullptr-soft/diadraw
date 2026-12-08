# Rust bindings

- **Over the C ABI, not the C++ API.** The Rust crates (`bindings/rust`) call `diadraw.h`, which
  grew to ABI 2 for them: parse, check, format, layout, render and import, each mirroring the
  `@diadraw/wasm` function and the CLI command of the same job. A C boundary needs no C++ binding
  generator, keeps exceptions out of Rust, and serves any other C caller too. ABI 2 lives in its
  own library, `diadraw_capi`, because it needs the host and export libraries that themselves
  depend on `diadraw`.
- **Built from source by Cargo.** `diadraw-sys`'s build script runs CMake on the checkout and
  links the static libraries the build lists in `diadraw_capi_libs-<config>.txt`, so it never
  hard-codes the core's dependencies. Release C++ with the release C runtime DLL on Windows,
  since Rust always links that one.
- **JSON for structured values**, in the TypeScript shapes, as the WASM module does; typed Rust
  structs can come later without changing the ABI.
- **One lock around the core.** The core keeps a few caches without locks, so the safe crate
  serializes every call; the core is fast enough that this costs little.
