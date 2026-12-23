import { execFileSync } from 'node:child_process';
import { lstatSync, readFileSync, writeFileSync } from 'node:fs';
import { applySpacing } from './lib/spacing.mjs';

const write = process.argv.includes('--write');
const files = execFileSync(
  'git',
  ['ls-files', '-z', '--cached', '--others', '--exclude-standard'],
  { encoding: 'utf8' },
).split('\0');
let changed = 0;
for (const path of files) {
  if (!/\.[cm]?[jt]sx?$/.test(path) || /^(corpus|third_party)\//.test(path)) {
    continue;
  }
  if (!lstatSync(path, { throwIfNoEntry: false })?.isFile()) {
    continue;
  }
  const { text, edits } = applySpacing(path, readFileSync(path, 'utf8'));
  if (!edits.length) {
    continue;
  }
  changed++;
  if (write) {
    writeFileSync(path, text);
  } else {
    for (const { line, reason } of edits) {
      console.error(path + ':' + line + ' Expected ' + reason + '.');
    }
  }
}
if (changed) {
  const count = changed + (changed === 1 ? ' file' : ' files');
  if (write) {
    console.log('Updated spacing in ' + count + '.');
  } else {
    console.error('Run npm run format to fix spacing in ' + count + '.');
    process.exitCode = 1;
  }
}
