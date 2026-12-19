# @diadraw/desktop

The DiaDraw desktop app: the web app (`src/apps/web`, on the C++ core) inside [Tauri 2](https://v2.tauri.app), with
native open and save dialogs, a file watcher (edits from another editor refresh the diagram when
there are no unsaved changes) and `.draw` file associations.

## Status

Builds and runs on Linux (Ubuntu 24.04, Rust 1.97, Tauri 2.12; see `src-tauri/Cargo.lock`), into a
`.deb`, an `.rpm` and an AppImage. Not built on macOS or Windows yet: the Mac needs Rust 1.77.2 or
newer (it has 1.68), and the Windows build needs a Windows machine.

- `src-tauri/tauri.conf.json`: window, Content Security Policy, bundle settings, file
  association, icons. The policy is the web app's (`src/apps/web/src/csp.ts`), copied, because
  Tauri sends its own and ignores the page's; `csp.test.ts` in the web app fails when the two
  differ. Without `'wasm-unsafe-eval'` the webview refuses to compile the C++ core.
- `src-tauri/capabilities/default.json`: dialogs; read, write and watch files under home,
  Documents and Desktop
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
the accessible object's `id` attribute, the canvas's items (`item.shop.web`) included, which is
what the end-to-end tests' GTK adapter will look for.

### macOS

1. Update Rust to 1.77.2 or newer: `rustup update`, or with asdf `asdf install rust latest &&
asdf set -u rust latest` (`asdf global` in asdf before 0.16). `rustc --version` should say so.
2. The Xcode command line tools (`xcode-select --install`) and emsdk, as above.
3. Build:

   ```bash
   npm ci
   npm run build:native -w @diadraw/desktop
   ```

   This makes `src-tauri/target/release/bundle/macos/DiaDraw.app` and a `.dmg` beside it, both
   unsigned. `open src-tauri/target/release/bundle/macos/DiaDraw.app` runs it.

### Windows

The [Tauri prerequisites](https://v2.tauri.app/start/prerequisites/) (the MSVC build tools and
WebView2, which Windows 11 has), Rust, emsdk and Node, then the same two commands. It makes an MSI
and an NSIS installer under `src-tauri/target/release/bundle/`.

## Running it against the web dev server

```bash
npm run dev:native -w @diadraw/desktop
```

The native scripts are deliberately not called `dev`/`build`, so Turborepo and CI (which have
no Rust toolchain) skip them.
