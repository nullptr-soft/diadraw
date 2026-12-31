// Draws every element kind and line kind of the built-in libraries, for the libraries' pages: each
// to public/kinds/<library>/<kind>.svg (a line kind to …/line-<kind>.svg), and what a page says of
// them to public/kinds/kinds.json, which scripts/kind-catalogues.mjs reads. The kinds, their names
// and their groups come from the libraries' manifests (assets/builtin/<library>/), so a kind added
// to a library is on its page with the next build. A kind whose document the core reads
// with an error or a warning fails the build.
//
// Needs the core built for WebAssembly (src/wasm/dist, `npx turbo run build --filter=@diadraw/wasm`);
// tools/pages/build.mjs runs it after that and before the pages are copied (sync-docs.mjs). Without
// it a library's page has a link to the manifest in place of the pictures, as in the repository.

import { existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { drawnLibraries, kindSample, lineSample } from './kind-samples.mjs';

const site = fileURLToPath(new URL('..', import.meta.url));
const root = join(site, '..');
const core = join(root, 'src/wasm/dist/index.js');
if (!existsSync(core)) {
  console.error('render-kinds: build @diadraw/wasm first (src/wasm/dist is missing).');
  process.exit(1);
}
const { loadDiaDraw } = await import(pathToFileURL(core).href);
const dd = await loadDiaDraw();

const out = join(site, 'public/kinds');
rmSync(out, { recursive: true, force: true });

const problems = [];
/** Draws `source` to `file` and gives the picture's size, in CSS pixels. */
function draw(name, source, file) {
  const { model, diagnostics } = dd.parse(source);
  for (const { severity, message } of diagnostics) {
    problems.push(`${name}: ${severity}: ${message}`);
  }
  // The core leaves 20 round a picture and a layout 12 more, except a fixed one: 8 stay. What is
  // written under an icon is in that margin and goes with it: the page has the name.
  const cut = source.includes('layout fixed') ? 12 : 24;
  const { svg, width, height } = trimmed(dd.renderSvg(model, 'sample'), cut);
  writeFileSync(file, svg);
  return { width, height };
}

/**
 * The picture without most of the margin that a diagram has round it, which the page's grid has of
 * its own.
 */
function trimmed(svg, cut) {
  const size = / width="([\d.]+)" height="([\d.]+)" viewBox="(-?[\d.]+) (-?[\d.]+) [\d.]+ [\d.]+"/;
  const [found, w, h, x, y] = size.exec(svg) ?? [];
  if (!found) {
    throw new Error('render-kinds: a picture opens with no width, height and viewBox');
  }
  const width = Math.round(Number(w)) - 2 * cut;
  const height = Math.round(Number(h)) - 2 * cut;
  if (width < 16 || height < 16) {
    throw new Error('render-kinds: nothing is left of a picture without its margin');
  }
  const box = `${Number(x) + cut} ${Number(y) + cut} ${width} ${height}`;
  return {
    svg: svg.replace(found, ` width="${width}" height="${height}" viewBox="${box}"`),
    width,
    height,
  };
}

const catalogues = {};
let count = 0;
for (const library of drawnLibraries) {
  const manifest = JSON.parse(
    readFileSync(join(root, `assets/builtin/${library}/diadraw-library.json`), 'utf8'),
  );
  const folder = join(out, library);
  mkdirSync(folder, { recursive: true });
  const kinds = [];
  for (const [name, kind] of Object.entries(manifest.kinds ?? {})) {
    // An abstract kind is what others are built on; no document writes it.
    if (kind.abstract) {
      continue;
    }
    const file = `${name}.svg`;
    const size = draw(`${library}:${name}`, kindSample(library, name, kind), join(folder, file));
    kinds.push({ name, label: kind.label, category: kind.category ?? '', file, ...size });
  }
  const lines = [];
  for (const [name, line] of Object.entries(manifest.relationships ?? {})) {
    const file = `line-${name}.svg`;
    const size = draw(`-[${library}:${name}]->`, lineSample(library, name), join(folder, file));
    lines.push({ name, label: line.label ?? name, file, ...size });
  }
  catalogues[library] = { kinds, lines };
  count += kinds.length + lines.length;
}
if (problems.length) {
  console.error(`render-kinds:\n${problems.join('\n')}`);
  process.exit(1);
}
writeFileSync(join(out, 'kinds.json'), JSON.stringify(catalogues));
console.log(`render-kinds: ${count} kinds into public/kinds/`);
