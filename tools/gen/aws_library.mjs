// Generates the built-in aws library (assets/builtin/aws) from AWS's own icon package at
// https://aws.amazon.com/architecture/icons/ and the lists in tools/gen/aws_catalog.json:
//
//   node tools/gen/aws_library.mjs --package Icon-package_07312026.zip
//
// The argument is the ZIP as AWS serves it, or the folder it unpacks to. The icons are kept as AWS
// drew them: only the XML declaration, titles, ids, a clip path that clips nothing (the icon's own
// box) and the groups left empty go, and numbers are rounded to two decimals (on an icon 48 to 90
// units wide, a thousandth of its size or less), so that the library is about a quarter smaller.
// Then run tools/gen/builtin_libraries.mjs to build the library into the core.
import { execFileSync } from 'node:child_process';
import {
  existsSync,
  mkdirSync,
  mkdtempSync,
  readFileSync,
  readdirSync,
  rmSync,
  writeFileSync,
} from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { formatCode } from '../lib/format.mjs';

const root = fileURLToPath(new URL('../..', import.meta.url));
const out = join(root, 'assets/builtin/aws');
const catalog = JSON.parse(readFileSync(join(root, 'tools/gen/aws_catalog.json'), 'utf8'));

function arg(name) {
  const i = process.argv.indexOf(`--${name}`);
  if (i < 0 || !process.argv[i + 1]) {
    console.error('usage: node tools/gen/aws_library.mjs --package <Icon-package_*.zip|dir>');
    process.exit(2);
  }
  return process.argv[i + 1];
}

const temps = [];
// The package's four sets, each a top folder named with the release date
// ("Architecture-Service-Icons_07312026"), so a new release needs no change here.
function sets(path) {
  let dir = path;
  if (path.toLowerCase().endsWith('.zip')) {
    dir = mkdtempSync(join(tmpdir(), 'aws-icons-'));
    temps.push(dir);
    execFileSync('unzip', ['-q', '-o', path, '-d', dir]);
  }
  const find = (prefix) => {
    const hit = readdirSync(dir).find((f) => f.startsWith(prefix));
    if (!hit) {
      throw new Error(`${path}: no ${prefix}* folder`);
    }
    return join(dir, hit);
  };
  return {
    services: find('Architecture-Service-Icons_'),
    resources: find('Resource-Icons_'),
    categories: join(find('Category-Icons_'), 'Arch-Category_64'),
    groups: find('Architecture-Group-Icons_'),
  };
}

// Numbers to two decimals, without the zeros that leaves at the end.
const round = (s) =>
  s.replace(/-?\d*\.\d+/g, (n) => {
    const r = Number(n)
      .toFixed(2)
      .replace(/\.?0+$/, '');
    return r === '-0' ? '0' : r;
  });

// One icon, as AWS drew it, in the SVG subset DiaDraw sanitises and draws everywhere. Anything the
// cleaning would lose (a style sheet, an image, a reference to another file) stops the generator, so
// that a new release is never drawn wrong. Returns the markup and its view box.
function cleanIcon(text, name) {
  const fail = (why) => {
    throw new Error(`${name}: ${why}`);
  };
  let viewBox;
  let svg = text
    .replace(/<\?xml[^>]*\?>/g, '')
    .replace(/<!--[\s\S]*?-->/g, '')
    .replace(/<title>[\s\S]*?<\/title>/g, '')
    .replace(/<svg[^>]*>/, (open) => {
      const box = /viewBox="([^"]+)"/.exec(open);
      if (!box) {
        fail('no viewBox');
      }
      viewBox = box[1]
        .trim()
        .split(/[\s,]+/)
        .map(Number);
      // The root's own paint reaches every shape that sets none: keep it.
      const paint = [...open.matchAll(/ (fill|fill-rule|stroke)="([^"]*)"/g)]
        .map((m) => ` ${m[1]}="${m[2]}"`)
        .join('');
      return `<svg xmlns="http://www.w3.org/2000/svg" viewBox="${box[1]}"${paint}>`;
    });
  // A clip path that is the icon's own box clips nothing (Figma writes one round every icon).
  const unclipped = [];
  svg = svg.replace(
    /<defs>\s*<clipPath id="([^"]+)">\s*<rect([^>]*)\/>\s*<\/clipPath>\s*<\/defs>/g,
    (all, id, attrs) => {
      const a = Object.fromEntries(
        [...attrs.matchAll(/([\w-]+)="([^"]*)"/g)].map((m) => [m[1], m[2]]),
      );
      const whole =
        Number(a.x ?? 0) === viewBox[0] &&
        Number(a.y ?? 0) === viewBox[1] &&
        Number(a.width) === viewBox[2] &&
        Number(a.height) === viewBox[3] &&
        !a.transform;
      // One that clips is kept: the sanitiser gives its id the icon's own prefix.
      if (!whole) {
        return all;
      }
      unclipped.push(id);
      return '';
    },
  );
  for (const id of unclipped) {
    svg = svg.replaceAll(` clip-path="url(#${id})"`, '');
  }
  svg = svg.replace(/ (id|data-name|version|xmlns:xlink)="[^"]*"/g, '');
  // Numbers in geometry and transforms only: colours and ids are left as they are.
  svg = svg.replace(
    / (d|points|transform|x|y|width|height|rx|ry|cx|cy|r|x1|y1|x2|y2|stroke-width)="([^"]*)"/g,
    (_, k, v) => ` ${k}="${round(v)}"`,
  );
  // Groups that carry nothing once their ids are gone; nested ones go innermost first.
  for (let before = ''; before !== svg; ) {
    before = svg;
    svg = svg.replace(/<g>((?:(?!<g[\s>])[\s\S])*?)<\/g>/, '$1');
  }
  svg = svg.replace(/>\s+</g, '><').replace(/\s+/g, ' ').trim();
  if (/<(style|image|text|use|mask)\b|class=|url\((?!#)|href=/.test(svg)) {
    fail('something DiaDraw cannot draw as is');
  }
  return { svg: svg + '\n', width: viewBox[2], height: viewBox[3] };
}

async function main() {
  const dirs = sets(arg('package'));
  // Every icon is cleaned before any is written, so a bad package leaves the old icons as they were.
  const icons = new Map();
  const clean = (part, file) => {
    if (!existsSync(file)) {
      throw new Error(`no icon ${file}`);
    }
    const icon = cleanIcon(readFileSync(file, 'utf8'), file);
    icons.set(part, icon);
    return icon;
  };
  const categories = new Map(catalog.categories.map((c) => [c.id, c]));
  const drawing = (part, icon) => ({ width: icon.width, height: icon.height, layers: [{ part }] });

  const kinds = {};
  const add = (id, kind) => {
    if (kinds[id]) {
      throw new Error(`two kinds named ${id}`);
    }
    kinds[id] = kind;
  };
  const categoryIcons = {};
  for (const c of catalog.categories) {
    if (c.icon) {
      categoryIcons[c.id] = clean(`category_${c.id}`, join(dirs.categories, c.icon));
    }
  }

  const services = new Map();
  for (const s of catalog.services) {
    const c = categories.get(s.category);
    if (!c) {
      throw new Error(`${s.id}: no category ${s.category}`);
    }
    const icon = clean(`service_${s.id}`, join(dirs.services, s.icon));
    const stroke = catalog.serviceGroups[s.id];
    services.set(s.id, s);
    add(s.id, {
      kind: s.kind,
      label: s.label,
      // Drawn under the name, "Orders" over "[Amazon DynamoDB]", and after the name of a service
      // with children, a VPC drawn as AWS's group: "Shop [Amazon Virtual Private Cloud]".
      kindLabel: true,
      category: c.label,
      keywords: ['aws', c.label.toLowerCase()],
      width: 48,
      height: 48,
      // A service that is also one of AWS's groups has the group's outline when it has children.
      ...(stroke ? { stroke, fontColor: '#232F3E', style: { dashed: '0', rounded: '0' } } : {}),
      drawing: drawing(`service_${s.id}`, icon),
    });
  }
  for (const r of catalog.resources) {
    const s = r.service ? services.get(r.service) : undefined;
    if (r.service && !s) {
      throw new Error(`${r.id}: no service ${r.service}`);
    }
    // A resource's id starts with its service's (IoT Core's are iot…), and no other service's id
    // that starts the resource's is longer: iotgreengrasscomponent is Greengrass's, not IoT Core's.
    if (s) {
      const own = r.service === 'iotcore' ? 'iot' : r.service;
      if (!r.id.startsWith(own)) {
        throw new Error(`${r.id}: does not start with ${own}`);
      }
      // S3's Glacier storage classes are S3's, as AWS files them, though S3 Glacier is a service too.
      const s3Class = r.service === 's3' && r.id.startsWith('s3glacier');
      for (const other of services.keys()) {
        if (
          !s3Class &&
          other.length > own.length &&
          other !== r.service &&
          r.id.startsWith(other)
        ) {
          throw new Error(`${r.id}: linked to ${r.service}, but its id starts with ${other}`);
        }
      }
    }
    const c = categories.get(r.category);
    if (!c) {
      throw new Error(`${r.id}: no category ${r.category}`);
    }
    const icon = clean(`resource_${r.id}`, join(dirs.resources, r.icon));
    add(r.id, {
      kind: r.kind,
      label: r.label,
      kindLabel: true,
      category: c.label,
      keywords: ['aws', 'resource', c.label.toLowerCase(), ...(s ? [s.label.toLowerCase()] : [])],
      width: 48,
      height: 48,
      drawing: drawing(`resource_${r.id}`, icon),
    });
  }
  // Another look of something that is a kind already (an alternate icon, a service's resource icon
  // that draws the service again, the general Database icon, the person icons): a shape a style block picks,
  // `style db { shape aws:aurorainstancealternate }`, not a kind of its own.
  const shapes = {};
  for (const sh of catalog.shapes) {
    const c = categories.get(sh.category);
    if (!c) {
      throw new Error(`${sh.id}: no category ${sh.category}`);
    }
    if (kinds[sh.id] || shapes[sh.id]) {
      throw new Error(`a shape and a kind named ${sh.id}`);
    }
    const file = join(dirs.resources, sh.icon);
    if (!existsSync(file)) {
      throw new Error(`no icon ${file}`);
    }
    const { svg, width, height } = cleanIcon(readFileSync(file, 'utf8'), file);
    icons.set(`shape_${sh.id}`, { svg, width, height });
    shapes[sh.id] = {
      svg: `icons/shape_${sh.id}.svg`,
      label: sh.label,
      category: c.label,
      keywords: ['aws', c.label.toLowerCase()],
      width: 48,
      height: 48,
    };
  }
  // A service the library does not list: its category's icon, or DiaDraw's own plain tile.
  const withIcon = catalog.categories.filter((c) => c.icon);
  add('service', {
    kind: 'component',
    label: 'AWS service',
    stereotype: 'AWS service',
    description:
      'An AWS service the library does not list: its category picks the icon, and its classifier names it.',
    category: 'Other',
    keywords: ['aws'],
    facts: {
      category: {
        values: [...withIcon.map((c) => c.id), 'other'],
        default: 'other',
        description: 'The service category in AWS, whose icon it draws',
      },
    },
    width: 48,
    height: 48,
    drawing: { width: 90, height: 90, layers: [{ part: 'category_{category}' }] },
  });
  // AWS's groups: an outline in the group's colour, dashed where AWS dashes it, and its icon in
  // the top left corner.
  for (const g of catalog.groups) {
    const icon = g.icon ? clean(`group_${g.id}`, join(dirs.groups, g.icon)) : undefined;
    add(g.id, {
      kind: 'group',
      label: g.label,
      description: g.description,
      category: 'Groups',
      keywords: ['aws', 'group', 'boundary'],
      fill: g.fill ?? 'none',
      stroke: g.stroke,
      fontColor: '#232F3E',
      style: { dashed: g.dashed ? '1' : '0', rounded: '0' },
      ...(icon ? { drawing: drawing(`group_${g.id}`, icon) } : {}),
    });
  }

  rmSync(join(out, 'icons'), { recursive: true, force: true });
  mkdirSync(join(out, 'icons'), { recursive: true });
  const parts = {};
  for (const [part, { svg }] of [...icons].sort(([a], [b]) => a.localeCompare(b))) {
    writeFileSync(join(out, 'icons', `${part}.svg`), svg);
    parts[part] = { svg: `icons/${part}.svg` };
  }
  parts.category_other = { svg: 'parts/other.svg' };

  // The kinds in the order Add lists them, in every app: the groups first, then the services by
  // category, each followed by its resources, then the category's resources of no service (AWS's
  // general icons), and the generic service last.
  const ordered = {};
  for (const g of catalog.groups) {
    ordered[g.id] = kinds[g.id];
  }
  const serviceCategories = [...new Set(catalog.services.map((s) => s.category))];
  for (const c of serviceCategories) {
    for (const s of catalog.services.filter((x) => x.category === c)) {
      ordered[s.id] = kinds[s.id];
      for (const r of catalog.resources) {
        if (r.service === s.id) {
          ordered[r.id] = kinds[r.id];
        }
      }
    }
    for (const r of catalog.resources) {
      if (!r.service && r.category === c) {
        ordered[r.id] = kinds[r.id];
      }
    }
  }
  for (const r of catalog.resources) {
    if (!r.service && !ordered[r.id]) {
      ordered[r.id] = kinds[r.id];
    }
  }
  ordered.service = kinds.service;
  if (Object.keys(ordered).length !== Object.keys(kinds).length) {
    throw new Error('a kind that Add would not list');
  }
  const runs = Object.values(ordered).filter(
    (k, i, all) => i === 0 || all[i - 1].category !== k.category,
  );
  if (runs.length !== new Set(runs.map((k) => k.category)).size) {
    throw new Error('a category that the kinds come in twice');
  }

  const manifest = {
    name: 'aws',
    version: '1.0.0',
    description:
      "AWS's services and resources as kinds, drawn with AWS's architecture icons, its groups (AWS Cloud, Region, Availability Zone, account, VPC, subnets, security group, Auto Scaling group and more) and a theme with AWS's line and text colours.",
    license: 'LicenseRef-AWS-Architecture-Icons',
    author: 'DiaDraw; icons by Amazon Web Services',
    source: { kind: 'other', url: 'https://aws.amazon.com/architecture/icons/' },
    shapes,
    kinds: ordered,
    parts,
    themes: {
      amazon: {
        extends: 'default',
        // Any other frame is AWS's generic group: grey, dashed, with square corners.
        boundary: '#7D8998',
        boundaryText: '#232F3E',
        rules: [
          { target: 'relationships', style: { stroke: '#232F3E', fontColor: '#232F3E' } },
          { kind: 'group', style: { dashed: '1', rounded: '0' } },
        ],
      },
    },
    // How the PlantUML importer knows a diagram uses AWS's icons: the stdlib's awslib sets (and the
    // older aws set), and aws-icons-for-plantuml by URL or as a local copy. Its macros are then the
    // kinds (src/io/src/aws_import.cpp).
    mappings: {
      'plantuml-include': {
        '^<?(awslib\\d*|aws)\\b': '*',
        'aws-icons-for-plantuml': '*',
        AWSPuml: '*',
      },
      'plantuml-local': {
        '(^|/)(AWSCommon|AWSC4Integration|AWSSimplified)\\.puml$': '*',
        AWSPuml: '*',
        awslib: '*',
      },
    },
  };
  // Written as Biome formats it, so `npm run check` passes on a freshly generated manifest.
  const manifestPath = join(out, 'diadraw-library.json');
  writeFileSync(manifestPath, formatCode(manifestPath, JSON.stringify(manifest)));
  console.log(
    `aws: ${catalog.services.length} services, ${catalog.resources.length} resources, ${catalog.shapes.length} shapes, ${catalog.groups.length} groups, ${icons.size} icons`,
  );
}

try {
  await main();
} finally {
  for (const t of temps) {
    rmSync(t, { recursive: true, force: true });
  }
}
