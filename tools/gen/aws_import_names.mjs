// Generates src/io/src/aws_names.inc, the AWS names the PlantUML and Structurizr importers read
// as the aws library's kinds, from tools/gen/aws_import_names.json and the sets that use them:
//
//   node tools/gen/aws_import_names.mjs --plantuml <plantuml-stdlib>/stdlib \
//     --aws-icons <aws-icons-for-plantuml> --structurizr <themes>
//
// `--plantuml` is the stdlib folder of https://github.com/plantuml/plantuml-stdlib (its `awslib10`
// and `awslib14` sets; `awslib` is awslib14), `--aws-icons` a checkout of
// https://github.com/awslabs/aws-icons-for-plantuml (its `dist` folder, which the `AWSPuml` URLs
// name), `--structurizr` a checkout of https://github.com/structurizr/themes (its three
// `amazon-web-services-*` themes).
//
// aws_import_names.json gives each icon macro and each theme tag what it is in the aws library:
// a kind id; or a kind, or a built-in kind, with the aws shape that draws it (AWS's alternate
// icons, its user icons); or, for a category icon or a service the library does not list,
// aws:service's category and the service's name. A macro or tag the JSON does not place, an entry
// no set has, or a kind, shape or category the aws library does not have, stops the generator.
import { readdirSync, readFileSync, statSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';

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

// What an entry is: [kind, flags, shape, category, title, classifier]. `kind` is an aws kind id
// (`service` for aws:service), or the built-in kind when flags has kBuiltin; kGroup marks an aws
// group kind (one built on `group`). `title` is the name a classifier that only repeats it says;
// `classifier` is put first in the element's classifiers.
const kBuiltin = 1;
const kGroup = 2;
function target(where, entry) {
  if (typeof entry === 'string') entry = { kind: entry };
  const { kind, builtin, shape = '', category, label = '' } = entry;
  if (shape && !shapes[shape]) fail(`${where}: no aws shape ${shape}`);
  if (category !== undefined) {
    if (kind || builtin) fail(`${where}: a category is aws:service's`);
    if (!categories.has(category)) fail(`${where}: no category ${category}`);
    return ['service', 0, shape, category === 'other' ? '' : category, label, label];
  }
  if (builtin !== undefined) {
    if (!builtins.has(builtin)) fail(`${where}: no built-in kind ${builtin} here`);
    return [builtin, kBuiltin, shape, '', '', label];
  }
  if (!kinds[kind] || kind === 'service') fail(`${where}: no aws kind ${kind}`);
  return [kind, kinds[kind].kind === 'group' ? kGroup : 0, shape, '', kinds[kind].label, label];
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
    if (statSync(path).isDirectory()) walk(path);
    else if (f.endsWith('.puml') && !support.has(f.slice(0, -5)))
      for (const [, name] of readFileSync(path, 'utf8').matchAll(macro)) macros.add(name);
  }
}
const stdlib = arg('plantuml');
walk(join(stdlib, 'awslib10'));
walk(join(stdlib, 'awslib14'));
walk(join(arg('aws-icons'), 'dist'));
const plantuml = new Map();
for (const name of macros) {
  if (!(name in names.plantuml)) fail(`${name}: not in aws_import_names.json`);
  plantuml.set(name, target(name, names.plantuml[name]));
}
for (const name of Object.keys(names.plantuml))
  if (!macros.has(name)) fail(`${name}: no set defines it`);

// Structurizr: the themes' tags, `Amazon Web Services - X`, by X.
const themes = arg('structurizr');
const tags = new Set();
for (const dir of readdirSync(themes).sort()) {
  if (!dir.startsWith('amazon-web-services-')) continue;
  for (const e of JSON.parse(readFileSync(join(themes, dir, 'theme.json'), 'utf8')).elements)
    tags.add(e.tag.replace(/^Amazon Web Services - /, ''));
}
const structurizr = new Map();
for (const tag of tags) {
  if (!(tag in names.structurizr)) fail(`${tag}: not in aws_import_names.json`);
  structurizr.set(tag, target(tag, names.structurizr[tag]));
}
for (const tag of Object.keys(names.structurizr))
  if (!tags.has(tag)) fail(`${tag}: no theme has it`);

// Sorted by name in bytes, as the importers look them up. Every string is in one pool and a row
// holds offsets into it, so the rows hold no pointers for the loader to relocate. MSVC refuses a
// string literal over 65,535 bytes, even one joined from adjacent literals, so the pool is cut
// into chunks of kChunk bytes, each its own literal. A string never spans two chunks: one that
// does not fit in what is left of a chunk starts the next, and its offset counts from the start
// of the pool as if every earlier chunk were full.
const kChunk = 32768;
const bytes = (a, b) => Buffer.compare(Buffer.from(a), Buffer.from(b));
const chunks = [''];
const at = new Map();
function str(text) {
  const size = Buffer.byteLength(text);
  if (size > 255) fail(`${text}: longer than 255 bytes`);
  if (!at.has(text)) {
    const used = Buffer.byteLength(chunks.at(-1));
    if (used + size > kChunk || used === kChunk) chunks.push('');
    at.set(text, (chunks.length - 1) * kChunk + Buffer.byteLength(chunks.at(-1)));
    chunks[chunks.length - 1] += text;
  }
  return `{${at.get(text)}, ${size}}`;
}
const rows = (map) =>
  [...map.entries()]
    .sort(([a], [b]) => bytes(a, b))
    .map(
      ([name, [kind, flags, shape, category, title, classifier]]) =>
        `    {${[name, kind, shape, category, title, classifier].map(str).join(', ')}, ${flags}},`,
    )
    .join('\n');
const plantumlRows = rows(plantuml);
const structurizrRows = rows(structurizr);
if (chunks.length * kChunk >= 1 << 24) fail('the string pool is over 16 MB');
// Each chunk as C++ literal lines of about 100 characters; the names are ASCII.
if (chunks.some((c) => /[^ -~]/.test(c))) fail('a name is not printable ASCII');
const poolLines = chunks
  .map((c) => (c.match(/.{1,96}/g) ?? []).map((l) => `    ${JSON.stringify(l)}`).join('\n'))
  .join(',\n    // A new chunk.\n');
const poolBytes = chunks.reduce((n, c) => n + Buffer.byteLength(c), 0);
writeFileSync(
  join(root, 'src/io/src/aws_names.inc'),
  `// Generated by tools/gen/aws_import_names.mjs from tools/gen/aws_import_names.json, PlantUML's AWS
// sets and Structurizr's AWS themes. Do not edit.

/// Every string of the tables below, each once, without separators, in chunks of kAwsChunk bytes
/// at most: MSVC refuses one string literal over 65,535 bytes. No string spans two chunks.
constexpr std::uint32_t kAwsChunk = ${kChunk};
constexpr const char* kAwsStrings[] = {
${poolLines},
};

/// A string of kAwsStrings, by its offset (kAwsChunk for each chunk before its own, then the
/// offset within that chunk) and size.
struct AwsStr {
  std::uint32_t offset : 24;
  std::uint32_t size : 8;
  [[nodiscard]] constexpr std::string_view view() const {
    return {kAwsStrings[offset / kAwsChunk] + offset % kAwsChunk, size};
  }
};

/// What an AwsName's kind is.
enum AwsFlags : std::uint8_t {
  /// A built-in kind (person, database, group), not an aws one.
  kAwsBuiltin = ${kBuiltin},
  /// An aws group kind (one built on \`group\`).
  kAwsGroup = ${kGroup},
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

constexpr AwsName kPlantUmlNames[] = {
${plantumlRows}
};

constexpr AwsName kStructurizrNames[] = {
${structurizrRows}
};
`,
);
console.log(
  `${plantuml.size} PlantUML macros, ${structurizr.size} Structurizr tags, ${poolBytes} bytes of names in ${chunks.length} chunks`,
);
