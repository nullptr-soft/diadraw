# @diadraw/desktop

The DiaDraw desktop app: the web app (`src/apps/web`, on the C++ core) inside [Tauri 2](https://v2.tauri.app), with
native open and save dialogs, a file watcher (edits from another editor refresh the diagram when
there are no unsaved changes) and `.draw` file associations.

## Status

Builds and runs on Linux, macOS and Windows with Tauri 2.12 (see `src-tauri/Cargo.lock`), checked
on 2026-12-26 from a fresh clone of `main` with no changes:

| System                  | Toolchain                     | Packages (unsigned)                      | Cold build    |
| ----------------------- | ----------------------------- | ---------------------------------------- | ------------- |
| Ubuntu 24.04 (cloud)    | Rust 1.100                    | `.deb` (6.5 MB), `.rpm`, AppImage        | about 4 min   |
| macOS 27, Apple Silicon | Rust 1.100, Xcode             | `DiaDraw.app` (14.5 MB), `.dmg` (6.2 MB) | about 3 min   |
| Windows 11 x64          | Rust 1.99, Visual Studio 2026 | `.msi` (6.3 MB), NSIS installer (5.2 MB) | about 8.5 min |

The `Desktop app (Tauri)` workflow (`.github/workflows/desktop.yml`) builds all three.

Every system needs Node 22, as `.nvmrc` says. With a newer default Node, put 22 first on `PATH`
for the build: npm 11 skips the packages' install scripts (esbuild's among them) until they are
approved.

- `src-tauri/tauri.conf.json`: window, Content Security Policy, bundle settings, file
  association, icons. The policy is the web app's (`src/apps/web/src/csp.ts`), copied, because
  Tauri sends its own and ignores the page's; `csp.test.ts` in the web app fails when the two
  differ. Without `'wasm-unsafe-eval'` the webview refuses to compile the C++ core.
- `src-tauri/capabilities/default.json`: dialogs; read, write and watch files under home,
  Documents and Desktop, and those the user picks in a dialog
- `src-tauri/src`: the Rust entry point (plugins only; app logic lives in the web UI)
- `src-tauri/icons`: generated from `icon.svg` with `npm run tauri -- icon app-icon.png` (in `src/apps/desktop`)

## Building it

The app bundles the web app's build, which needs the WebAssembly core, so every platform needs
[emsdk](https://emscripten.org/docs/getting_started/downloads.html) besides Rust and Node 22.
`build:native` runs `npx turbo run build --filter=@diadraw/web...` first, which builds the core
(with `EMSDK` set, or emsdk in `~/emsdk`) and the web app.

### Linux

```bash
sudo apt-get install -y libwebkit2gtk-4.1-dev build-essential curl wget file libxdo-dev \
  libssl-dev libayatana-appindicator3-dev librsvg2-dev
npm ci
npm run build:native -w @diadraw/desktop
```

The binary is `src-tauri/target/release/diadraw-desktop` and the packages are under
`src-tauri/target/release/bundle/` (`deb`, `rpm`, `appimage`). The first build compiles about 400
crates and takes about three minutes; `npx tauri build --bundles deb` (in `src/apps/desktop`)
skips the slower AppImage. Without a display, `xvfb-run -a` runs the app. Under an AT-SPI bus
(`dbus-run-session` and `/usr/libexec/at-spi-bus-launcher`), WebKitGTK shows each HTML `id` as
the accessible object's `id` attribute, the canvas's items (`item.shop.web`) included.

### macOS

1. Rust 1.77.2 or newer: `rustc --version` should say so (the Mac has 1.100). Otherwise
   `rustup update`, or with asdf `asdf install rust latest && asdf set -u rust latest`.
2. The Xcode command line tools (`xcode-select --install`) and emsdk, as above.
3. Build:

   ```bash
   npm ci
   npm run build:native -w @diadraw/desktop
   ```

   This makes `src-tauri/target/release/bundle/macos/DiaDraw.app` and a `.dmg` beside it, both
   unsigned. `open src-tauri/target/release/bundle/macos/DiaDraw.app` runs it.

   The `.dmg` step lays out its Finder window through AppleScript, so the first build from a
   Terminal asks for Finder automation access, and a process without it (an agent, an SSH
   session) fails with "Not authorised to send Apple events to Finder (-1743)". `CI=true` skips
   that layout, as the workflow does. `npx tauri bundle --bundles dmg` alone removes the `.app`;
   build both together.

### Windows

The [Tauri prerequisites](https://v2.tauri.app/start/prerequisites/) (the MSVC build tools of
Visual Studio 2022 or 2026, and WebView2, which Windows 11 has), Rust, emsdk 6.0.10 and Node 22,
then the same two commands. Set `DIADRAW_BUILD_DIR` to keep the WebAssembly build away from
another checkout's `../diadraw-build`. It makes an MSI
and an NSIS installer under `src-tauri/target/release/bundle/`.

## Running it against the web dev server

```bash
npm run dev:native -w @diadraw/desktop
```

The native scripts are deliberately not called `dev`/`build`, so Turborepo and the main CI
workflow (which has no Rust toolchain) skip them; `desktop.yml` runs `build:native` itself.
