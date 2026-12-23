// Generates src/io/src/gcp_names.inc, the Google Cloud names the PlantUML and Structurizr
// importers read as the gcp library's kinds, from tools/gen/gcp_import_names.json and the sets
// that use them:
//
//   node tools/gen/gcp_import_names.mjs --plantuml <plantuml-stdlib>/stdlib --structurizr <themes>
//
// `--plantuml` is the stdlib folder of https://github.com/plantuml/plantuml-stdlib (its `gcp1` and
// `gcp2026` sets; the older gcp-icons set, https://github.com/Crashedmind/PlantUML-icons-GCP, has
// gcp1's names), `--structurizr` a checkout of https://github.com/structurizr/themes (its
// `google-cloud-platform-v1.5` and `google-cloud-v1.5` themes).
//
// gcp_import_names.json gives each icon file of a set what it is: a product's kind id, or, for a
// category icon or a product Google has retired, `gcp:product`'s category and the product's name.
// Every macro a file defines (`CloudRun` and its alias `Cloud_Run`) is that file's. A file the
// JSON does not place, or a kind or category the gcp library does not have, stops the generator.
import { readdirSync, readFileSync, statSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { StringPool } from './string_pool.mjs';

const root = fileURLToPath(new URL('../..', import.meta.url));
const names = JSON.parse(readFileSync(join(root, 'tools/gen/gcp_import_names.json'), 'utf8'));
const catalog = JSON.parse(readFileSync(join(root, 'tools/gen/gcp_catalog.json'), 'utf8'));

function arg(name) {
  const i = process.argv.indexOf(`--${name}`);
  if (i < 0 || !process.argv[i + 1]) {
    console.error(
      'usage: node tools/gen/gcp_import_names.mjs --plantuml <plantuml-stdlib>/stdlib --structurizr <themes>',
    );
    process.exit(2);
  }
  return process.argv[i + 1];
}
const fail = (why) => {
  console.error(why);
  process.exit(1);
};

const products = new Map(catalog.products.map((p) => [p.id, p.label]));
const categories = new Set([...catalog.categories.map((c) => c.id), 'other']);

// What a file is: [product id, category, label]; a product has no category.
function target(set, file) {
  const entry = names[set][file];
  if (entry === undefined) {
    fail(`${set}/${file}: not in gcp_import_names.json`);
  }
  if (typeof entry === 'string') {
    if (!products.has(entry)) {
      fail(`${set}/${file}: no gcp kind ${entry}`);
    }
    return [entry, '', products.get(entry)];
  }
  if (!categories.has(entry.category)) {
    fail(`${set}/${file}: no category ${entry.category}`);
  }
  // A category icon is gcp:product with that category and no name; a retired product has one.
  return ['', entry.category, entry.label ?? ''];
}

// Macro name → target, over both PlantUML sets; one name means one thing.
const plantuml = new Map();
function addMacro(name, t, where) {
  const had = plantuml.get(name);
  if (had && had.join() !== t.join()) {
    fail(`${name} (${where}) is ${had} and ${t}`);
  }
  plantuml.set(name, t);
}
const stdlib = arg('plantuml');
const macro = /^!define\s+(\w+)\(e_alias\b/gm;
const support = new Set(['GCPCommon', 'GCPC4Integration', 'GCPRaw', 'GCPSimplified', 'all']);
// gcp2026: one folder of files.
for (const f of readdirSync(join(stdlib, 'gcp2026')).sort()) {
  const file = f.replace(/\.puml$/, '');
  if (file === f || support.has(file)) {
    continue;
  }
  const t = target('gcp2026', file);
  for (const [, name] of readFileSync(join(stdlib, 'gcp2026', f), 'utf8').matchAll(macro)) {
    addMacro(name, t, `gcp2026/${f}`);
  }
}
// gcp1: a folder per category.
const gcp1 = new Map(); // file → target, for the Structurizr themes
for (const dir of readdirSync(join(stdlib, 'gcp1')).sort()) {
  if (dir.startsWith('_') || !statSync(join(stdlib, 'gcp1', dir)).isDirectory()) {
    continue;
  }
  for (const f of readdirSync(join(stdlib, 'gcp1', dir)).sort()) {
    const file = f.replace(/\.puml$/, '');
    if (file === f || support.has(file)) {
      continue;
    }
    const t = target('gcp1', file);
    gcp1.set(file, t);
    for (const [, name] of readFileSync(join(stdlib, 'gcp1', dir, f), 'utf8').matchAll(macro)) {
      addMacro(name, t, `gcp1/${dir}/${f}`);
    }
  }
}
// An entry for a file the sets no longer have is a mistake too.
for (const file of Object.keys(names.gcp1)) {
  if (!gcp1.has(file)) {
    fail(`gcp1/${file}: no such file`);
  }
}
for (const file of Object.keys(names.gcp2026)) {
  if (!readdirSync(join(stdlib, 'gcp2026')).includes(`${file}.puml`)) {
    fail(`gcp2026/${file}: no such file`);
  }
}

// Structurizr: the two Google Cloud themes tag the same products, `Google Cloud Platform - X`
// and `Google Cloud - X`; the first's icon is gcp1's file for X.
const themes = arg('structurizr');
const structurizr = new Map();
const platform = JSON.parse(
  readFileSync(join(themes, 'google-cloud-platform-v1.5/theme.json'), 'utf8'),
);
for (const e of platform.elements) {
  const name = e.tag.replace(/^Google Cloud Platform - /, '');
  const file = e.icon.replace(/\.png$/, '').replaceAll('-', '_');
  if (!gcp1.has(file)) {
    fail(`${e.tag}: no gcp1 file ${file}`);
  }
  structurizr.set(name, gcp1.get(file));
}
const cloud = JSON.parse(readFileSync(join(themes, 'google-cloud-v1.5/theme.json'), 'utf8'));
for (const e of cloud.elements) {
  const name = e.tag.replace(/^Google Cloud - /, '');
  if (!structurizr.has(name)) {
    fail(`${e.tag}: not in the Google Cloud Platform theme`);
  }
}

// Sorted by name in bytes, as the importers look them up, with every string in one pool
// (string_pool.mjs).
const pool = new StringPool(fail);
const bytes = (a, b) => Buffer.compare(Buffer.from(a), Buffer.from(b));
const rows = (map) =>
  [...map.entries()]
    .sort(([a], [b]) => bytes(a, b))
    .map(
      ([name, [product, category, label]]) =>
        `    {${[name, product, category, label].map((t) => pool.str(t)).join(', ')}},`,
    )
    .join('\n');
const plantumlRows = rows(plantuml);
const structurizrRows = rows(structurizr);
writeFileSync(
  join(root, 'src/io/src/gcp_names.inc'),
  `// Generated by tools/gen/gcp_import_names.mjs from tools/gen/gcp_import_names.json, PlantUML's gcp1 and
// gcp2026 sets and Structurizr's Google Cloud themes. Do not edit.

${pool.cpp('kGcpStrings')}

using GcpStr = PoolStr<kGcpStrings>;

/// A name another tool gives a Google Cloud icon, and what it is in the gcp library.
struct GcpName {
  GcpStr name;
  /// The product's kind id; empty for \`gcp:product\`.
  GcpStr product;
  /// \`gcp:product\`'s category; empty for a product.
  GcpStr category;
  /// The product's name; empty for a category icon, which names no product.
  GcpStr label;
};

constexpr GcpName kGcpPlantUmlNames[] = {
${plantumlRows}
};

constexpr GcpName kGcpStructurizrNames[] = {
${structurizrRows}
};
`,
);
console.log(
  `${plantuml.size} PlantUML macros, ${structurizr.size} Structurizr tags, ${pool.bytes} bytes of names in ${pool.chunks.length} chunks`,
);
