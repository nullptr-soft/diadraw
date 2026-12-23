// Checks docs/decisions/: every decision file is linked from its README, once, and every link
// there names a file that exists.
import { existsSync, readdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';

const dir = fileURLToPath(new URL('../docs/decisions', import.meta.url));
const readme = readFileSync(join(dir, 'README.md'), 'utf8');
const linked = [...readme.matchAll(/\]\(([^)#]+\.md)\)/g)]
  .map((m) => m[1])
  .filter((l) => !l.includes('/'));
const problems = [];
const seen = new Set();
for (const l of linked) {
  if (seen.has(l)) {
    problems.push(`${l} is listed twice`);
  }
  seen.add(l);
  if (!existsSync(join(dir, l))) {
    problems.push(`${l} is listed but does not exist`);
  }
}
for (const f of readdirSync(dir)) {
  if (f.endsWith('.md') && f !== 'README.md' && !seen.has(f)) {
    problems.push(`${f} is not listed in docs/decisions/README.md`);
  }
}
for (const p of problems) {
  console.error(`docs/decisions: ${p}`);
}
if (problems.length) {
  process.exit(1);
}
