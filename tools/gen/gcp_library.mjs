// Generates the built-in gcp library (assets/builtin/gcp) from Google's own icon downloads at
// https://cloud.google.com/icons and the product list in tools/gen/gcp_catalog.json:
//
//   node tools/gen/gcp_library.mjs --core core-products-icons.zip --category category-icons.zip
//
// Each argument is the ZIP as Google serves it, or the folder it unpacks to. The icons are kept as
// Google drew them: only the Illustrator comments, metadata, ids and the empty bounding box go,
// and CSS classes become fill attributes, so that every renderer DiaDraw uses draws them the same.
// Then run tools/gen/builtin_libraries.mjs to build the library into the core.
import { execFileSync } from 'node:child_process';
import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { formatCode } from '../lib/format.mjs';

const root = fileURLToPath(new URL('../..', import.meta.url));
const out = join(root, 'assets/builtin/gcp');
const catalog = JSON.parse(readFileSync(join(root, 'tools/gen/gcp_catalog.json'), 'utf8'));

function arg(name) {
  const i = process.argv.indexOf(`--${name}`);
  if (i < 0 || !process.argv[i + 1]) {
    console.error(
      'usage: node tools/gen/gcp_library.mjs --core <core-products-icons.zip|dir> --category <category-icons.zip|dir>',
    );
    process.exit(2);
  }
  return process.argv[i + 1];
}

const temps = [];
// The folder a download unpacks to: Google's ZIPs hold one top folder ("Unique Icons",
// "Category Icons") with a folder per icon.
function unpacked(path, top) {
  let dir = path;
  if (path.toLowerCase().endsWith('.zip')) {
    dir = mkdtempSync(join(tmpdir(), 'gcp-icons-'));
    temps.push(dir);
    execFileSync('unzip', ['-q', '-o', path, '-d', dir]);
  }
  return existsSync(join(dir, top)) ? join(dir, top) : dir;
}

// One icon, as Google drew it, in the SVG subset DiaDraw sanitises and draws everywhere. Anything
// the cleaning would lose (a class with more than a fill, a group with attributes, a reference to
// a removed definition) stops the generator, so that a new download is never drawn wrong.
function cleanIcon(text, name) {
  const fail = (why) => {
    throw new Error(`${name}: ${why}`);
  };
  const classes = new Map();
  for (const [, body] of text.matchAll(/<style[^>]*>([\s\S]*?)<\/style>/g)) {
    for (const [, selectors, decls] of body.matchAll(/([^{}]+)\{([^}]*)\}/g)) {
      const props = decls
        .split(';')
        .map((d) => d.trim())
        .filter(Boolean)
        .map((d) => d.split(':').map((x) => x.trim()));
      if (props.length !== 1 || props[0][0] !== 'fill') {
        fail(`a style other than one fill: ${decls.trim()}`);
      }
      for (const sel of selectors.split(',')) {
        const m = /^\.([\w-]+)$/.exec(sel.trim());
        if (!m) {
          fail(`a selector other than a class: ${sel.trim()}`);
        }
        classes.set(m[1], props[0][1]);
      }
    }
  }
  const svg = text
    .replace(/<\?xml[^>]*\?>/g, '')
    .replace(/<!--[\s\S]*?-->/g, '')
    .replace(/<metadata[\s\S]*?<\/metadata>/g, '')
    .replace(/<defs>\s*<style[^>]*>[\s\S]*?<\/style>\s*<\/defs>/g, '')
    .replace(/ class="([\w-]+)"/g, (_, c) => {
      if (!classes.has(c)) {
        fail(`no fill for class ${c}`);
      }
      return ` fill="${classes.get(c)}"`;
    })
    .replace(/<svg[^>]*>/, (open) => {
      const box = /viewBox="([^"]+)"/.exec(open);
      if (!box) {
        fail('no viewBox');
      }
      return `<svg xmlns="http://www.w3.org/2000/svg" viewBox="${box[1]}">`;
    })
    .replace(/ (id|data-name)="[^"]*"/g, '')
    // The empty bounding box Google's icons are drawn in, and the groups that carry nothing once
    // their ids are gone.
    .replace(/<rect([^>]*)\/>/g, (rect, attrs) => {
      const a = Object.fromEntries(
        [...attrs.matchAll(/([\w-]+)="([^"]*)"/g)].map((m) => [m[1], m[2]]),
      );
      const box = a.width === '512' && a.height === '512' && a.fill === 'none';
      const only = Object.keys(a).every((k) => ['x', 'y', 'width', 'height', 'fill'].includes(k));
      return box && only && (a.x ?? '0') === '0' && (a.y ?? '0') === '0' ? '' : rect;
    })
    .replace(/<\/?g>/g, '')
    .replace(/>\s+</g, '><')
    .trim();
  if (/<(style|image|text|use|g|defs)\b|class=|url\(|clip-path=|mask=|href=/.test(svg)) {
    fail('something DiaDraw cannot draw as is');
  }
  return svg + '\n';
}

async function main() {
  const core = unpacked(arg('core'), 'Unique Icons');
  const category = unpacked(arg('category'), 'Category Icons');
  // Every icon is cleaned before any is written, so a bad download leaves the old icons as they were.
  const icons = new Map();
  const clean = (part, file) => icons.set(part, cleanIcon(readFileSync(file, 'utf8'), file));
  const categories = new Map(catalog.categories.map((c) => [c.id, c]));
  for (const c of catalog.categories) {
    clean(`icon_${c.id}`, join(category, c.icon));
  }
  for (const p of catalog.products) {
    if (p.icon) {
      clean(`product_${p.id}`, join(core, p.icon));
    }
  }
  rmSync(join(out, 'icons'), { recursive: true, force: true });
  mkdirSync(join(out, 'icons'), { recursive: true });
  const parts = {};
  for (const [part, svg] of icons) {
    writeFileSync(join(out, 'icons', `${part}.svg`), svg);
    parts[part] = { svg: `icons/${part}.svg` };
  }

  // Google's icons are drawn on 512 × 512; an element is 48 × 48 unless a view sizes it.
  const drawing = (part) => ({ width: 512, height: 512, layers: [{ part }] });
  const kinds = {};
  const add = (id, kind) => {
    if (kinds[id]) {
      throw new Error(`two kinds named ${id}`);
    }
    kinds[id] = kind;
  };
  for (const p of catalog.products) {
    const c = categories.get(p.category);
    if (!c) {
      throw new Error(`${p.id}: no category ${p.category}`);
    }
    add(p.id, {
      kind: p.kind,
      label: p.label,
      // Drawn under the name, "Orders" over "[Cloud SQL]", and after the name of a product with
      // children, a VPC network or a GKE cluster drawn as a boundary: "Prod [Google Kubernetes
      // Engine]".
      kindLabel: true,
      category: c.label,
      keywords: ['google cloud', c.label.toLowerCase(), ...(p.keywords ?? [])],
      width: 48,
      height: 48,
      drawing: drawing(p.icon ? `product_${p.id}` : `icon_${p.category}`),
    });
  }
  // A product with no category draws DiaDraw's own plain tile (parts/other.svg), not Google's art.
  parts.icon_other = { svg: 'parts/other.svg' };
  add('product', {
    kind: 'component',
    label: 'Google Cloud product',
    stereotype: 'Google Cloud product',
    description:
      'A Google Cloud product the library does not list: its category picks the icon, and its classifier names it.',
    category: 'Other',
    keywords: ['google cloud'],
    facts: {
      category: {
        values: [...catalog.categories.map((c) => c.id), 'other'],
        default: 'other',
        description: 'The product category in Google Cloud, whose icon it draws',
      },
    },
    width: 48,
    height: 48,
    drawing: drawing('icon_{category}'),
  });
  // Google Cloud's boundaries, with the fills of Google's zone palette.
  const boundaries = [
    ['cloud', 'Google Cloud', '#F6F6F6', 'Everything that runs on Google Cloud.'],
    ['project', 'Project', '#F6F6F6', 'The resources of one Google Cloud project.'],
    ['region', 'Region', '#ECEFF1', 'A region: its zones and regional resources.'],
    ['zone', 'Zone', '#FFF3E0', 'A zone in a region: its zonal resources.'],
    ['subnet', 'Subnetwork', '#EDE7F6', 'A subnetwork of a VPC network: the resources on it.'],
    [
      'instancegroup',
      'Instance group',
      '#F9FBE7',
      'The virtual machines of one managed instance group.',
    ],
    ['pod', 'Pod', '#E8F5E9', 'The containers of one Kubernetes pod.'],
  ];
  for (const [id, label, fill, description] of boundaries) {
    add(id, {
      kind: 'group',
      label,
      description,
      category: 'Boundaries',
      keywords: ['google cloud', 'zone', 'boundary'],
      fill,
      stroke: 'none',
    });
  }

  const line = (tag, style) => ({ target: 'relationships', tag, style });
  const manifest = {
    name: 'gcp',
    version: '1.0.0',
    description:
      "Google Cloud's products as kinds, drawn with Google's product and category icons, its boundaries (project, region, zone, subnetwork, instance group, pod) and a theme with Google's line and zone colours.",
    license: 'LicenseRef-Google-Cloud-Icons',
    author: 'DiaDraw; icons by Google',
    source: { kind: 'other', url: 'https://cloud.google.com/icons' },
    kinds,
    parts,
    themes: {
      google: {
        extends: 'default',
        rules: [
          { target: 'relationships', style: { stroke: '#4284F3', strokeWidth: '2' } },
          line('secondary', { stroke: '#9E9E9E' }),
          line('optional', { dashed: '1', dashPattern: '1 3' }),
          line('success', { stroke: '#34A853' }),
          line('failure', { stroke: '#EA4335' }),
          { tag: 'external', style: { fill: '#FFEBEE', stroke: '#FFEBEE', fontColor: '#212121' } },
        ],
      },
    },
    // How the PlantUML importer knows a diagram uses Google Cloud's icons: the stdlib's gcp1 and
    // gcp2026 sets (`gcp` is gcp1), and the gcp-icons set they came from, by URL or as a local
    // copy. Its macros are then the products (src/io/src/gcp_import.cpp).
    mappings: {
      'plantuml-include': {
        '^<?gcp(1|2026)?\\b': '*',
        'gcp-icons': '*',
        GCPPuml: '*',
        'PlantUML-icons-GCP': '*',
      },
      'plantuml-local': { GCPCommon: '*', 'gcp-icons': '*' },
    },
  };
  // Written as Biome formats it, so `npm run check` passes on a freshly generated manifest.
  const manifestPath = join(out, 'diadraw-library.json');
  writeFileSync(manifestPath, formatCode(manifestPath, JSON.stringify(manifest)));
  console.log(
    `gcp: ${catalog.products.length} products, ${boundaries.length} boundaries, ${Object.keys(parts).length} icons`,
  );
}

try {
  await main();
} finally {
  for (const t of temps) {
    rmSync(t, { recursive: true, force: true });
  }
}
