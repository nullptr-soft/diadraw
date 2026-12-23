// Lists the translations under docs/i18n/, and the plugin's DSL cheat sheet, whose English page
// changed after the commit they were last brought up to date with (docs/i18n/synced.json).
// Feature pull requests change only the English pages; a separate translation pull request
// brings these up to date and moves their syncedAt to the commit it translated from.
//   node tools/i18n-status.mjs           list what is behind, with the English commits since
//   node tools/i18n-status.mjs --write   after translating: set every syncedAt to HEAD
// It always exits 0: being behind is expected between translation pull requests.
import { execFileSync } from 'node:child_process';
import { readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = fileURLToPath(new URL('..', import.meta.url));
const manifestPath = join(root, 'docs/i18n/synced.json');
const manifest = JSON.parse(readFileSync(manifestPath, 'utf8'));
const git = (...args) => execFileSync('git', args, { cwd: root, encoding: 'utf8' }).trim();

if (process.argv.includes('--write')) {
  const head = git('rev-parse', 'HEAD');
  for (const entry of Object.values(manifest.files)) {
    entry.syncedAt = head;
  }
  writeFileSync(manifestPath, `${JSON.stringify(manifest, null, 2)}\n`);
  console.log(`Every translation marked as synced with ${head.slice(0, 10)}.`);
  process.exit(0);
}

let behind = 0;
for (const [file, { source, syncedAt }] of Object.entries(manifest.files)) {
  let log;
  try {
    // A source can be several paths: the reference was docs/dsl.md before it became docs/dsl/.
    log = git('log', '--format=%h %s', `${syncedAt}..HEAD`, '--', ...[source].flat());
  } catch {
    console.log(`${file}: its syncedAt ${syncedAt.slice(0, 10)} is not in this clone's history`);
    behind++;
    continue;
  }
  if (!log) {
    continue;
  }
  behind++;
  console.log(`${file} is behind ${[source].flat().join(' and ')}:`);
  for (const line of log.split('\n')) {
    console.log(`  ${line}`);
  }
}
console.log(behind ? `${behind} file(s) to bring up to date.` : 'Every translation is up to date.');
