import { execFileSync } from 'node:child_process';
import { createRequire } from 'node:module';
import { dirname, relative } from 'node:path';
import { fileURLToPath } from 'node:url';
import { applySpacing } from './spacing.mjs';

const root = dirname(dirname(dirname(fileURLToPath(import.meta.url))));
const biome = createRequire(import.meta.url).resolve('@biomejs/biome/bin/biome');

// Formats generated JavaScript, TypeScript or JSON as `npm run format` would, so `npm run check`
// passes on a freshly generated file. `path` names the file the text is written to.
export function formatCode(path, text) {
  const file = relative(root, path).replaceAll('\\', '/');
  const spaced = /\.[cm]?[jt]sx?$/.test(file) ? applySpacing(file, text).text : text;
  return execFileSync(process.execPath, [biome, 'format', '--stdin-file-path=' + file], {
    cwd: root,
    input: spaced,
    encoding: 'utf8',
    maxBuffer: 256 * 1024 * 1024,
  });
}
