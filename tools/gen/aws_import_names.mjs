// Generates src/io/src/aws_names.inc, the AWS names the PlantUML and Structurizr importers read
// as the aws library's kinds, from tools/gen/aws_import_names.json and the sets that use them:
//
//   node tools/gen/aws_import_names.mjs --plantuml <plantuml-stdlib>/stdlib \
//     --aws-icons <aws-icons-for-plantuml> --structurizr <themes>
//
// `--plantuml` is the stdlib folder of https://github.com/plantuml/plantuml-stdlib (its `awslib10`
// and `awslib14` sets, `awslib` being awslib14, and its older `aws` set of capital-letter
// macros), `--aws-icons` a checkout of https://github.com/awslabs/aws-icons-for-plantuml (its
// `dist` folder, which the `AWSPuml` URLs name), `--structurizr` a checkout of
// https://github.com/structurizr/themes (its three `amazon-web-services-*` themes).
//
// aws_import_names.json gives each icon macro, each icon file of the older `aws` set (whose macros,
// `LAMBDAFUNCTION` and `LAMBDAFUNCTION_LARGE`, are named after it) and each theme tag what it is in
// the aws library: a kind id; or a kind, or a built-in kind, with the aws shape that draws it
// (AWS's alternate icons, its user icons); or, for a category icon or a service the library does
// not list, aws:service's category and the service's name; a built-in group can have an outline
// colour (AWS's coloured generic groups). A macro or tag the JSON does not place, an entry
// no set has, or a kind, shape or category the aws library does not have, stops the generator. A
// macro that two files of the older set define for different things means what the file
// `plantumlAwsShared` names for it places.
import { readdirSync, readFileSync, statSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { StringPool } from './string_pool.mjs';

const root = fileURLToPath(new URL('../..', import.meta.url));
const names = JSON.parse(readFileSync(join(root, 'tools/gen/aws_import_names.json'), 'utf8'));
const manifest = JSON.parse(
  readFileSync(join(root, 'assets/builtin/aws/diadraw-library.json'), 'utf8'),
);

function arg(name) {
  const i = process.argv.indexOf(`--${name}`);
  if (i < 0 || !process.argv[i + 1]) {
    console.error(
      'usage: node tools/gen/aws_import_names.mjs --plantuml <plantuml-stdlib>/stdlib ' +
        '--aws-icons <aws-icons-for-plantuml> --structurizr <themes>',
    );
    process.exit(2);
  }
  return process.argv[i + 1];
}
const fail = (why) => {
  console.error(why);
  process.exit(1);
};

const kinds = manifest.kinds;
const shapes = manifest.shapes;
const categories = new Set(kinds.service.facts.category.values);
const builtins = new Set(['person', 'database', 'group']);

// What an entry is: [kind, flags, shape, category, title, classifier, stroke, solid]. `kind` is
// an aws kind id (`service` for aws:service), or the built-in kind when flags has kBuiltin; kGroup
// marks an aws group kind (one built on `group`). `title` is the name a classifier that only
// repeats it says; `classifier` is put first in the element's classifiers. `stroke` is a built-in
// group's outline colour, drawn solid when `solid` (AWS's coloured generic groups); the two go in
// a table of their own (kAwsGroupLooks), not in every row.
const kBuiltin = 1;
const kGroup = 2;
const kCapitals = 4;
const kShared = 8;
function target(where, entry) {
  if (typeof entry === 'string') {
    entry = { kind: entry };
  }
  const { kind, builtin, shape = '', category, label = '', stroke = '', dashed } = entry;
  if (shape && !shapes[shape]) {
    fail(`${where}: no aws shape ${shape}`);
  }
  if ((stroke || dashed !== undefined) && builtin !== 'group') {
    fail(`${where}: only a group has a stroke`);
  }
  if (stroke && !/^#[0-9A-F]{6}$/.test(stroke)) {
    fail(`${where}: ${stroke} is no #RRGGBB colour`);
  }
  if (dashed !== undefined && (dashed !== false || !stroke)) {
    fail(`${where}: dashed is only false, with a stroke`);
  }
  if (category !== undefined) {
    if (kind || builtin) {
      fail(`${where}: a category is aws:service's`);
    }
    if (!categories.has(category)) {
      fail(`${where}: no category ${category}`);
    }
    return ['service', 0, shape, category === 'other' ? '' : category, label, label, ''];
  }
  if (builtin !== undefined) {
    if (!builtins.has(builtin)) {
      fail(`${where}: no built-in kind ${builtin} here`);
    }
    return [builtin, kBuiltin, shape, '', '', label, stroke, dashed === false];
  }
  if (!kinds[kind] || kind === 'service') {
    fail(`${where}: no aws kind ${kind}`);
  }
  return [kind, kinds[kind].kind === 'group' ? kGroup : 0, shape, '', kinds[kind].label, label, ''];
}

// The PlantUML sets: every macro that draws an icon (`Lambda(e_alias, …)`, `VPCGroup(g_alias, …)`).
const support = new Set([
  'AWSC4Integration',
  'AWSCommon',
  'AWSExperimental',
  'AWSRaw',
  'AWSSimplified',
  'all',
]);
const macro = /^!define\s+(\w+)\((?:e|g)_alias\b/gm;
const macros = new Set();
function walk(dir) {
  for (const f of readdirSync(dir).sort()) {
    const path = join(dir, f);
    if (statSync(path).isDirectory()) {
      walk(path);
    } else if (f.endsWith('.puml') && !support.has(f.slice(0, -5))) {
      for (const [, name] of readFileSync(path, 'utf8').matchAll(macro)) {
        macros.add(name);
      }
    }
  }
}
const stdlib = arg('plantuml');
walk(join(stdlib, 'awslib10'));
walk(join(stdlib, 'awslib14'));
walk(join(arg('aws-icons'), 'dist'));
const plantuml = new Map();
for (const name of macros) {
  if (!(name in names.plantuml)) {
    fail(`${name}: not in aws_import_names.json`);
  }
  plantuml.set(name, target(name, names.plantuml[name]));
}
for (const name of Object.keys(names.plantuml)) {
  if (!macros.has(name)) {
    fail(`${name}: no set defines it`);
  }
}

// The older `aws` set: an icon file `Compute/AWSLambda/AWSLambda.puml` defines `AWSLAMBDA(alias)`
// (`Messaging/AmazonPinpoint` defines `MESSAGING_AMAZONPINPOINT` too), with a label and the
// PlantUML element type after the alias, and the file beside it, `AWSLambda_LARGE.puml`, the large
// icon's macros (`AWSLAMBDA_LARGE`). A file is named by its folder, `Compute/AWSLambda`.
const capital = /^!define\s+(\w+)\(alias\)/gm;
const older = new Map(); // macro -> Set of files
const files = new Set();
function walkOlder(dir, rel) {
  for (const f of readdirSync(dir).sort()) {
    const path = join(dir, f);
    if (statSync(path).isDirectory()) {
      walkOlder(path, rel ? `${rel}/${f}` : f);
      continue;
    }
    if (!f.endsWith('.puml') || f === 'common.puml' || f.endsWith('-sprite.puml')) {
      continue;
    }
    const large = f.endsWith('_LARGE.puml');
    if (f.slice(0, large ? -11 : -5) !== rel.split('/').at(-1)) {
      fail(`aws/${rel}/${f}: not named after its folder`);
    }
    for (const [, name] of readFileSync(path, 'utf8').matchAll(capital)) {
      if (large) {
        if (!name.endsWith('_LARGE')) {
          fail(`aws/${rel}/${f}: ${name} does not end in _LARGE`);
        }
      } else if (name.endsWith('_LARGE')) {
        fail(`aws/${rel}/${f}: ${name} ends in _LARGE`);
      }
      files.add(rel);
      if (!older.has(name)) {
        older.set(name, new Set());
      }
      older.get(name).add(rel);
    }
  }
}
walkOlder(join(stdlib, 'aws'), '');
for (const file of files) {
  if (!(file in names.plantumlAws)) {
    fail(`aws/${file}: not in aws_import_names.json`);
  }
}
for (const file of Object.keys(names.plantumlAws)) {
  if (!files.has(file)) {
    fail(`aws/${file}: no such icon file`);
  }
}
const shared = names.plantumlAwsShared;
// A macro two files define for different things: what it is by the file the diagram includes,
// as `MACRO@folder`; plantumlAwsShared's file when it includes neither (for `X_LARGE` too, by `X`).
const alternatives = new Map();
for (const [name, where] of older) {
  if (plantuml.has(name)) {
    fail(`${name}: in both the aws set and another`);
  }
  const targets = new Map(
    [...where].map((file) => [JSON.stringify(names.plantumlAws[file]), file]),
  );
  let file = [...where][0];
  if (targets.size > 1) {
    file = shared[name.replace(/_LARGE$/, '')];
    if (!where.has(file)) {
      fail(`${name}: ${[...where].join(', ')} define it; plantumlAwsShared names none`);
    }
    for (const f of where) {
      const alt = target(`aws/${f}`, names.plantumlAws[f]);
      alt[1] |= kCapitals;
      alternatives.set(`${name}@${f}`, alt);
    }
  } else if (name.replace(/_LARGE$/, '') in shared) {
    fail(`${name}: plantumlAwsShared names it, but its files agree`);
  }
  const t = target(`aws/${file}`, names.plantumlAws[file]);
  t[1] |= kCapitals | (targets.size > 1 ? kShared : 0);
  plantuml.set(name, t);
}
for (const name of Object.keys(shared)) {
  if (!older.has(name)) {
    fail(`${name}: no file of the aws set defines it`);
  }
}

// Structurizr: the themes' tags, `Amazon Web Services - X`, by X.
const themes = arg('structurizr');
const tags = new Set();
for (const dir of readdirSync(themes).sort()) {
  if (!dir.startsWith('amazon-web-services-')) {
    continue;
  }
  for (const e of JSON.parse(readFileSync(join(themes, dir, 'theme.json'), 'utf8')).elements) {
    tags.add(e.tag.replace(/^Amazon Web Services - /, ''));
  }
}
const structurizr = new Map();
for (const tag of tags) {
  if (!(tag in names.structurizr)) {
    fail(`${tag}: not in aws_import_names.json`);
  }
  structurizr.set(tag, target(tag, names.structurizr[tag]));
}
for (const tag of Object.keys(names.structurizr)) {
  if (!tags.has(tag)) {
    fail(`${tag}: no theme has it`);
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
      ([name, [kind, flags, shape, category, title, classifier]]) =>
        `    {${[name, kind, shape, category, title, classifier].map((t) => pool.str(t)).join(', ')}, ${flags}},`,
    )
    .join('\n');
const plantumlRows = rows(plantuml);
const alternativeRows = rows(alternatives);
const structurizrRows = rows(structurizr);
// The groups' looks, by macro: only PlantUML's generic groups have one.
const lookRows = [...plantuml.entries()]
  .filter(([, t]) => t[6])
  .sort(([a], [b]) => bytes(a, b))
  .map(([name, t]) => `    {${pool.str(name)}, ${pool.str(t[6])}, ${t[7] ? 'true' : 'false'}},`)
  .join('\n');
writeFileSync(
  join(root, 'src/io/src/aws_names.inc'),
  `// Generated by tools/gen/aws_import_names.mjs from tools/gen/aws_import_names.json, PlantUML's AWS
// sets and Structurizr's AWS themes. Do not edit.

${pool.cpp('kAwsStrings')}

using AwsStr = PoolStr<kAwsStrings>;

/// What an AwsName's kind is.
enum AwsFlags : std::uint8_t {
  /// A built-in kind (person, database, group), not an aws one.
  kAwsBuiltin = ${kBuiltin},
  /// An aws group kind (one built on \`group\`).
  kAwsGroup = ${kGroup},
  /// A macro of the stdlib's older \`aws\` set (\`LAMBDAFUNCTION\`), whose arguments after the label
  /// are PlantUML's: the element type, colour, stereotype and sprite.
  kAwsCapitals = ${kCapitals},
  /// A macro of the older set that two of its files define for different things: what it is
  /// depends on the file included (kAwsPlantUmlAlternatives).
  kAwsShared = ${kShared},
};

/// A name another tool gives an AWS icon, and what it is in the aws library.
struct AwsName {
  AwsStr name;
  /// The aws kind's id (\`service\` for \`aws:service\`), or the built-in kind's with kAwsBuiltin.
  AwsStr kind;
  /// The aws shape that draws it, when it is another look of the kind; else empty.
  AwsStr shape;
  /// \`aws:service\`'s category; empty for its default and for any other kind.
  AwsStr category;
  /// The kind's name, which a classifier that only repeats it says; empty for none.
  AwsStr title;
  /// The element's first classifier (a retired service's name, an EC2 instance type); else empty.
  AwsStr classifier;
  std::uint8_t flags;
};

constexpr AwsName kAwsPlantUmlNames[] = {
${plantumlRows}
};

/// The look AWS gives a generic group (\`GenericBlueGroup\`), by its macro: its outline colour, and
/// whether it is drawn solid instead of the group's dashes.
struct AwsGroupLook {
  AwsStr name;
  AwsStr stroke;
  bool solid;
};

constexpr AwsGroupLook kAwsGroupLooks[] = {
${lookRows}
};

/// What a kAwsShared macro is by the file that defines it: \`TOPIC@Messaging/AmazonSNS/topic\`.
constexpr AwsName kAwsPlantUmlAlternatives[] = {
${alternativeRows}
};

constexpr AwsName kAwsStructurizrNames[] = {
${structurizrRows}
};
`,
);
console.log(
  `${plantuml.size} PlantUML macros (${older.size} of the aws set), ${structurizr.size} Structurizr tags, ${pool.bytes} bytes of names in ${pool.chunks.length} chunks`,
);
