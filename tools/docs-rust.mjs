// Writes the documentation of the Rust code with rustdoc, private items included, to
// ../diadraw-build/rust/doc (diadraw/index.html):
//
//   node tools/docs-rust.mjs             the bindings (bindings/rust), without building the core
//   node tools/docs-rust.mjs --desktop   the desktop app's shell too, which needs what Tauri needs
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';

const root = new URL('../', import.meta.url);
const { values } = parseArgs({ options: { desktop: { type: 'boolean', default: false } } });
const manifests = ['bindings/rust/Cargo.toml'];
if (values.desktop) {
  manifests.push('src/apps/desktop/src-tauri/Cargo.toml');
}

for (const manifest of manifests) {
  const { error, status } = spawnSync(
    'cargo',
    ['doc', '--workspace', '--no-deps', '--document-private-items', '--manifest-path', manifest],
    {
      cwd: fileURLToPath(root),
      stdio: 'inherit',
      env: {
        ...process.env,
        CARGO_TARGET_DIR: fileURLToPath(new URL('../diadraw-build/rust', root)),
        DOCS_RS: '1', // bindings/rust/diadraw-sys/build.rs builds nothing
      },
    },
  );
  if (error) {
    console.error(`cannot run cargo: ${error.message}`);
  }
  if (status !== 0) {
    process.exit(status ?? 1);
  }
}
