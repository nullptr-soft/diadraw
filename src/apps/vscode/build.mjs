import { copyFileSync, mkdirSync, readdirSync, readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { dirname, join } from 'node:path';
import { build } from 'esbuild';

// VS Code loads CommonJS; everything except the `vscode` module is bundled. The C++ core stays
// a separate ES module with its .wasm file (dist/core/), which @diadraw/wasm imports on first use.
const core = {
  name: 'diadraw-core',
  setup(b) {
    b.onResolve({ filter: /\/core\/diadraw\.mjs$/ }, () => ({
      path: './core/diadraw.mjs',
      external: true,
    }));
  },
};
const common = {
  bundle: true,
  platform: 'node',
  target: 'node20',
  format: 'cjs',
  sourcemap: true,
  external: ['vscode'],
  plugins: [core],
  logLevel: 'warning',
};

// Vite reads the playground corpus via import.meta.glob. Embed those same files in
// the extension bundle so installed extensions work offline without the repository.
const corpus = '../../../corpus';
const examples = Object.fromEntries(
  readdirSync(corpus)
    .filter((name) => name.endsWith('.draw'))
    .map((name) => [name, readFileSync(join(corpus, name), 'utf8')]),
);
await build({
  ...common,
  entryPoints: ['src/extension.ts'],
  outfile: 'dist/extension.cjs',
  loader: { '.txt': 'text' },
  define: {
    DIADRAW_EXAMPLES: JSON.stringify(examples),
    DIADRAW_CHECKOUT: JSON.stringify(readFileSync('../web/src/checkout.draw', 'utf8')),
  },
});
await build({ ...common, entryPoints: ['src/server.ts'], outfile: 'dist/server.cjs' });

await build({
  entryPoints: [
    'src/webview.ts',
    'src/preview.css',
    'src/presentation-webview.ts',
    'src/presentation.css',
    'src/sidebar-webview.ts',
    'src/sidebar.css',
  ],
  outdir: 'dist/preview',
  platform: 'browser',
  // Emscripten uses locateFile in the webview. Its Node-only branch is never run.
  external: ['node:module'],
  define: { 'import.meta.url': 'document.baseURI' },
  loader: { '.txt': 'text' },
  target: 'chrome120',
  bundle: true,
});

const wasm = join(dirname(createRequire(import.meta.url).resolve('@diadraw/wasm')), 'core');
mkdirSync('dist/core', { recursive: true });
for (const file of ['diadraw.mjs', 'diadraw.wasm']) {
  copyFileSync(join(wasm, file), join('dist/core', file));
}
