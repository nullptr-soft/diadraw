import assert from 'node:assert/strict';
import { mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { after, before, test } from 'node:test';
import { withDrawnFiles } from './drawn-files.mjs';

let root;

before(() => {
  root = mkdtempSync(join(tmpdir(), 'drawn-files-'));
  mkdirSync(join(root, 'corpus'));
  writeFileSync(join(root, 'corpus/a.draw'), 'model {\n\n  a = person "A"\n}\n');
  writeFileSync(join(root, 'corpus/ticks.draw'), 'model {}\n// ```\n');
});

after(() => rmSync(root, { recursive: true }));

const draw = (markdown, page = {}) =>
  withDrawnFiles(markdown, { root, canonical: 'docs/guide/examples.md', ...page });

test('a link to a file that is a paragraph becomes the block of that file', () => {
  const block = '```diadraw example picture title="A name"\nmodel {\n\n  a = person "A"\n}\n```';
  const link = '[A name](../../corpus/a.draw)';
  assert.equal(draw(`Before.\n\n${link}\n\nAfter.\n`), `Before.\n\n${block}\n\nAfter.\n`);
  // Two in a row, the first and the last thing in a page, and Windows line endings.
  assert.equal(draw(`${link}\n\n${link}\n`), `${block}\n\n${block}\n`);
  assert.equal(draw(`One.\r\n\r\n${link}\r\n\r\nTwo.`), `One.\r\n\r\n${block}\r\n\r\nTwo.`);
});

test('any other link stays a link', () => {
  for (const text of [
    'See [A name](../../corpus/a.draw).\n',
    '- [A name](../../corpus/a.draw)\n',
    'A line\n[A name](../../corpus/a.draw)\nand the next.\n',
    '[A name](https://example.com/a.draw)\n',
    '[A page](moving.md)\n',
  ]) {
    assert.equal(draw(text), text);
  }
});

test('the fence is longer than the backticks in the file', () => {
  const text = draw('[Ticks](../../corpus/ticks.draw)\n');
  assert.equal(text, '````diadraw example picture title="Ticks"\nmodel {}\n// ```\n````\n');
});

test('a file that is not there, or a name that cannot be written, stops the build', () => {
  assert.throws(
    () => draw('[B](../../corpus/b.draw)\n', { source: 'docs/i18n/pl/guide/examples.md' }),
    /docs\/i18n\/pl\/guide\/examples\.md: \.\.\/\.\.\/corpus\/b\.draw is not in the repository/,
  );
  assert.throws(() => draw('[B](../../../b.draw)\n'), /is not in the repository/);
  assert.throws(() => draw('[A "b"](../../corpus/a.draw)\n'), /holds a quotation mark/);
  assert.throws(() => draw('[The `a` file](../../corpus/a.draw)\n'), /or a backtick/);
});
