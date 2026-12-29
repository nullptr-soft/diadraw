// Checks the examples in the pages AI agents learn the language from (the plugin's skill, which
// scripts/sync-docs.mjs publishes under agents/) with the DiaDraw core. In those files a
// ```diadraw block is a whole document: it must parse with no diagnostic, error or warning, and
// each of its views must draw. A syntax template goes in a ```text block, which is not checked.
// An agent copies these examples, so one the engine does not accept fails the build.
//
// Needs the core built for WebAssembly (src/wasm/dist, `npx turbo run build --filter=@diadraw/wasm`);
// tools/pages/build.mjs runs it after that.

import { existsSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const site = fileURLToPath(new URL('..', import.meta.url));
const root = join(site, '..');
const core = join(site, '../src/wasm/dist/index.js');
if (!existsSync(core)) {
  console.error('check-examples: build @diadraw/wasm first (src/wasm/dist is missing).');
  process.exit(1);
}
const { loadDiaDraw } = await import(pathToFileURL(core).href);
const dd = await loadDiaDraw();

const skill = 'plugins/diadraw/skills/diadraw';
const files = [
  `${skill}/SKILL.md`,
  `${skill}/references/dsl.md`,
  `${skill}/references/patterns.md`,
];

let failed = false;
let documents = 0;
let views = 0;
for (const file of files) {
  const text = readFileSync(join(root, file), 'utf8');
  for (const block of text.matchAll(/^```diadraw\n([\s\S]*?)^```$/gm)) {
    // The line of the fence; the document's first line is the one after it.
    const fence = text.slice(0, block.index).split('\n').length;
    documents += 1;
    const { model, diagnostics } = dd.parse(block[1]);
    for (const d of diagnostics) {
      console.error(`${file}:${fence + d.line}:${d.column}: ${d.severity}: ${d.message}`);
      failed = true;
    }
    for (const view of Object.keys(model.views)) {
      try {
        dd.renderSvg(model, view);
        views += 1;
      } catch (error) {
        console.error(`${file}:${fence}: view ${view} is not drawn: ${error}`);
        failed = true;
      }
    }
  }
}
if (failed || documents === 0) {
  if (documents === 0) {
    console.error('check-examples: no ```diadraw block found');
  }
  process.exit(1);
}
console.log(`check-examples: ${documents} documents and ${views} views in the skill's files`);
