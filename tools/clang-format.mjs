// Formats the C++ and Objective-C++ sources with clang-format, by the root .clang-format, at the
// version pinned in .clang-format-version (another version formats some lines differently):
//
//   node tools/clang-format.mjs                 the lines changed since the merge base with
//                                               origin/main, uncommitted work and new files included
//   node tools/clang-format.mjs --base REV      the lines changed since the merge base with REV
//   node tools/clang-format.mjs --all           every file
//   node tools/clang-format.mjs --check [...]   only report what is not formatted, and fail
//
// Install the pinned version with `pipx install clang-format==$(cat .clang-format-version)` (or
// pip); CLANG_FORMAT names another binary. Files in .clang-format-ignore are left alone.
import { spawnSync } from 'node:child_process';
import { existsSync, readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

const root = new URL('../', import.meta.url);
process.chdir(fileURLToPath(root));

const usage =
  'usage: node tools/clang-format.mjs [--check] [--all | --base REV] [file...]\n' +
  '  formats the C++ lines changed since the merge base with origin/main by default';
const args = process.argv.slice(2);
let check = false;
let all = false;
let base = 'origin/main';
const only = [];
for (let i = 0; i < args.length; i++) {
  const a = args[i];
  if (a === '--check') {
    check = true;
  } else if (a === '--all') {
    all = true;
  } else if (a === '--base' && i + 1 < args.length) {
    base = args[++i];
  } else if (a === '-h' || a === '--help') {
    console.log(usage);
    process.exit(0);
  } else if (a.startsWith('-')) {
    console.error(usage);
    process.exit(2);
  } else {
    only.push(a.replaceAll('\\', '/'));
  }
}

const extensions = /\.(c|cc|cpp|cxx|h|hh|hpp|mm)$/;
const patterns = ['*.c', '*.cc', '*.cpp', '*.cxx', '*.h', '*.hh', '*.hpp', '*.mm'];

function run(cmd, argv, options = {}) {
  const r = spawnSync(cmd, argv, { encoding: 'utf8', maxBuffer: 1 << 28, ...options });
  if (r.error) {
    if (r.error.code === 'ENOENT') {
      console.error(`${cmd} is not installed.`);
      if (cmd !== 'git') {
        const pinned = readFileSync('.clang-format-version', 'utf8').trim();
        console.error(`Install it with: pipx install clang-format==${pinned}`);
      }
      process.exit(2);
    }
    throw r.error;
  }
  return r;
}

// Paths unquoted (core.quotePath), and diffs without colour (color.diff, which overrides color.ui)
// or an external diff tool (--no-ext-diff below), whatever the user's git configuration says.
function git(...argv) {
  const r = run('git', ['-c', 'core.quotePath=false', '-c', 'color.diff=false', ...argv]);
  if (r.status !== 0) {
    process.stderr.write(r.stderr);
    process.exit(2);
  }
  return r.stdout;
}

const lines = (text) => text.split('\n').filter(Boolean);

// The patterns of .clang-format-ignore, as regular expressions over repository paths. clang-format
// skips these itself only when it finds the file next to the source or above it, and only for the
// files it is given: the list is read here so that every version, and a file passed by name, agree.
const ignored = existsSync('.clang-format-ignore')
  ? lines(readFileSync('.clang-format-ignore', 'utf8'))
      .map((l) => l.trim())
      .filter((l) => l && !l.startsWith('#'))
      .map(
        (glob) =>
          new RegExp(
            '^' +
              glob
                .replace(/[.+^${}()|[\]\\]/g, '\\$&')
                .replace(/\*\*/g, '\0')
                .replace(/\*/g, '[^/]*')
                .replace(/\?/g, '[^/]')
                .replace(/\0/g, '.*') +
              '$',
          ),
      )
  : [];
const formatted = (path) => extensions.test(path) && !ignored.some((re) => re.test(path));

const clangFormat = process.env.CLANG_FORMAT || 'clang-format';
const pinned = readFileSync('.clang-format-version', 'utf8').trim();
const version = /version (\d+(?:\.\d+)*)/.exec(run(clangFormat, ['--version']).stdout)?.[1];
if (version !== pinned) {
  console.warn(
    `warning: ${clangFormat} is ${version ?? 'of an unknown version'}, the pinned version is ` +
      `${pinned}: pipx install clang-format==${pinned}`,
  );
}

/** [path, ["first:last", ...] or null for the whole file] */
let jobs = [];
for (const file of only) {
  if (!formatted(file)) {
    console.warn(`${file}: not a C++ source, or in .clang-format-ignore`);
  }
}
if (all) {
  const files = only.length ? only : lines(git('ls-files', '--', ...patterns));
  jobs = files.filter(formatted).map((f) => [f, null]);
} else {
  const mergeBase = git('merge-base', base, 'HEAD').trim();
  const changed = new Set([
    ...lines(git('diff', '--name-only', '--diff-filter=AMR', mergeBase, '--', ...patterns)),
    ...lines(git('ls-files', '--others', '--exclude-standard', '--', ...patterns)),
  ]);
  // The old path of each file renamed since the merge base.
  const renamedFrom = new Map(
    lines(git('diff', '-M', '--name-status', '--diff-filter=R', mergeBase))
      .map((l) => l.split('\t'))
      .map(([, from, to]) => [to, from]),
  );
  for (const file of only) {
    if (formatted(file) && !changed.has(file)) {
      console.warn(`${file}: no lines changed since ${base}`);
    }
  }
  for (const file of changed) {
    if (!existsSync(file) || !formatted(file)) {
      continue;
    }
    if (only.length && !only.includes(file)) {
      continue;
    }
    // A renamed file is formatted by its lines that differ from the old file's; a new one, whole.
    const old = renamedFrom.get(file);
    const atBase = run('git', ['cat-file', '-e', `${mergeBase}:${file}`]).status === 0;
    if (!old && !atBase) {
      jobs.push([file, null]);
      continue;
    }
    const diff = old
      ? git('diff', '--no-color', '--no-ext-diff', '-U0', '-M', mergeBase, '--', old, file)
      : git('diff', '--no-color', '--no-ext-diff', '-U0', mergeBase, '--', file);
    const ranges = [];
    for (const m of diff.matchAll(/^@@ [^+]*\+(\d+)(?:,(\d+))? @@/gm)) {
      const start = Number(m[1]);
      const count = m[2] === undefined ? 1 : Number(m[2]);
      if (count > 0) {
        ranges.push(`${start}:${start + count - 1}`);
      }
    }
    if (ranges.length) {
      jobs.push([file, ranges]);
    }
  }
}

// Whole files go to clang-format in batches; a file with line ranges goes on its own.
const batches = [];
const whole = jobs.filter(([, ranges]) => !ranges).map(([file]) => file);
for (let i = 0; i < whole.length; i += 64) {
  batches.push([whole.slice(i, i + 64), []]);
}
for (const [file, ranges] of jobs) {
  if (ranges) {
    batches.push([[file], ranges.map((r) => `--lines=${r}`)]);
  }
}

const unformatted = new Set();
let errors = 0;
for (const [files, lineArgs] of batches) {
  const argv = ['--style=file', ...lineArgs, ...(check ? ['--dry-run'] : ['-i']), ...files];
  const r = run(clangFormat, argv);
  // Without --Werror, a dry run exits with 0 unless clang-format itself fails; the unformatted
  // files are the ones its warnings name.
  if (r.status !== 0) {
    process.stderr.write(r.stderr);
    errors++;
  }
  const violation = /^(.+?):\d+:\d+: warning: code should be clang-formatted/gm;
  if (check) {
    for (const [, file] of r.stderr.matchAll(violation)) {
      unformatted.add(file.replaceAll('\\', '/'));
    }
  }
}
const failed = unformatted.size;
for (const file of [...unformatted].sort()) {
  console.error(`not formatted: ${file}`);
}
if (errors) {
  console.error('clang-format failed');
  process.exit(2);
}

const scope = all ? 'all files' : `the lines changed since ${base}`;
if (failed) {
  const fix = all
    ? 'node tools/clang-format.mjs --all'
    : `node tools/clang-format.mjs --base ${base}`;
  console.error(`${failed} of ${jobs.length} files are not formatted (${scope}): run ${fix}`);
  process.exit(1);
}
console.log(`clang-format: ${jobs.length} files ${check ? 'checked' : 'formatted'} (${scope})`);
