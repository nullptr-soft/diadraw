// Generates the built-in libraries (assets/builtin/<name>, each a library source folder) built by
// the core and compiled in as JSON text: src/library/src/builtin/<name>.inc for each library, and
// src/library/src/builtin_libraries.inc, which lists them with their names and versions. Only
// libraries whose licence lets them ship with DiaDraw are built in. Needs the WebAssembly build:
//   npm run build -w @diadraw/wasm && node tools/gen/builtin_libraries.mjs
//
// Each library has its own file, and its JSON is written one value per line in the order the core
// built it, so that two changes to different libraries, or to different kinds of one library,
// merge without conflicts.
import { writeBuiltinLibraries } from './builtin_libraries_inc.mjs';
import { readdirSync, readFileSync, realpathSync } from 'node:fs';
import { isAbsolute, join, relative, sep } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = fileURLToPath(new URL('../..', import.meta.url));
const { loadDiaDraw } = await import(join(root, 'src/wasm/dist/index.js'));
const dd = await loadDiaDraw();

const sources = join(root, 'assets/builtin');
const bundles = [];
let failed = false;
for (const name of readdirSync(sources).sort()) {
  const dir = realpathSync(join(sources, name));
  const manifest = readFileSync(join(dir, 'diadraw-library.json'), 'utf8');
  const built = dd.buildLibrary(manifest, (path) => {
    let file;
    try {
      file = realpathSync(join(dir, path));
    } catch {
      return undefined;
    }
    const rel = relative(dir, file);
    if (rel.split(sep)[0] === '..' || isAbsolute(rel)) {
      return undefined; // stay inside the library
    }
    return readFileSync(file, 'utf8');
  });
  for (const i of built.issues) {
    console.error(`${name}: ${i.severity}: ${i.path ? `${i.path}: ` : ''}${i.message}`);
    if (i.severity === 'error') {
      failed = true;
    }
  }
  if (!built.text) {
    continue;
  }
  if (built.license.status !== 'allowed') {
    console.error(`${name}: not built in: ${built.license.reason}`);
    continue;
  }
  bundles.push({ name: JSON.parse(built.text).name, text: built.text });
}
if (failed) {
  process.exit(1);
}

const bytes = writeBuiltinLibraries(join(root, 'src/library/src'), bundles);
console.log(
  `${bundles.length} built-in libraries (${bytes} bytes): ${bundles.map((b) => b.name).join(', ')}`,
);
