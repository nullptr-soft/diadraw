import assert from 'node:assert/strict';
import { mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { test } from 'node:test';
import { chapterGroups, chapterLines, chapterOrder, firstPage } from './books.mjs';

const readme = `# The language

See [Views](views.md) first.

## Chapters

### Writing

- [Syntax](syntax.md): the document, comments and
  identifiers.
- [Line ends](line-ends.md): what ends with its line.

### Drawing

- [Views](views.md): what a view shows.
- [No line](no-line.md)
`;

const beside = `# Shape libraries

- \`<id> = <alias>:<kind>\` declares an element (see [Kinds](libraries/kinds.md)).

## Chapters

- [The manifest](libraries/manifest.md): \`diadraw-library.json\` and its fields.
- [Kinds](libraries/kinds.md): what each key of a kind gives its elements.
- [Models in several files](dsl/models-in-several-files.md): a chapter of another book.
`;

test('the first page of a folder with a README is the README', (t) => {
  const root = mkdtempSync(join(tmpdir(), 'books-'));
  t.after(() => rmSync(root, { recursive: true, force: true }));
  mkdirSync(join(root, 'docs/dsl'), { recursive: true });
  writeFileSync(join(root, 'docs/dsl/README.md'), '# The language\n');
  assert.equal(firstPage(root, 'docs/dsl'), 'docs/dsl/README.md');
});

test('the first page of a folder without a README is the page beside it', (t) => {
  const root = mkdtempSync(join(tmpdir(), 'books-'));
  t.after(() => rmSync(root, { recursive: true, force: true }));
  mkdirSync(join(root, 'docs/libraries'), { recursive: true });
  assert.equal(firstPage(root, 'docs/libraries'), 'docs/libraries.md');
  // A translation that has no first page yet gets the same answer, and the page is then missing.
  assert.equal(firstPage(root, 'docs/i18n/pl/libraries'), 'docs/i18n/pl/libraries.md');
});

test("a README's list gives the chapters in its order, under every heading", () => {
  assert.deepEqual(chapterOrder(readme, 'docs/dsl/README.md', 'docs/dsl'), [
    'syntax',
    'line-ends',
    'views',
    'no-line',
  ]);
});

test('a link to a chapter outside the list does not move the chapter', () => {
  // "See [Views](views.md) first" stands before the list in one page, and a link to kinds.md
  // before the manifest's item in the other.
  assert.equal(chapterOrder(readme, 'docs/dsl/README.md', 'docs/dsl').indexOf('views'), 2);
  assert.deepEqual(chapterOrder(beside, 'docs/libraries.md', 'docs/libraries'), [
    'manifest',
    'kinds',
  ]);
});

test('a page beside its folder lists its chapters with the folder, and only those', () => {
  const order = chapterOrder(beside, 'docs/libraries.md', 'docs/libraries');
  assert.ok(!order.includes('models-in-several-files'));
  // Read as a README's, the same page has no chapters: none of its links is a bare name.
  assert.deepEqual(chapterOrder(beside, 'docs/libraries/README.md', 'docs/libraries'), []);
});

test("the headings over a list's parts group its chapters", () => {
  assert.deepEqual(chapterGroups(readme, 'docs/dsl/README.md', 'docs/dsl'), [
    { heading: 'Writing', names: ['syntax', 'line-ends'] },
    { heading: 'Drawing', names: ['views', 'no-line'] },
  ]);
});

test('a chapter in the list under no ### heading stops the build', () => {
  const groups = (text) => () => chapterGroups(text, 'docs/dsl/README.md', 'docs/dsl');
  assert.throws(groups('# The language\n\n- [Views](views.md): a view.\n'), /no ### heading/);
  assert.throws(
    groups(`${readme}\n## More\n\n- [Pins](pins.md): a pin.\n`),
    /chapter pins .*no ###/,
  );
  // A page beside its folder names its chapters with the folder.
  assert.throws(
    () => chapterGroups(beside, 'docs/libraries.md', 'docs/libraries'),
    /docs\/libraries\.md: the chapter manifest is in the list under no ### heading/,
  );
});

test('a chapter in the list twice stops the build', () => {
  const groups = (text) => () => chapterGroups(text, 'docs/dsl/README.md', 'docs/dsl');
  const views = '- [Views](views.md): a view.\n';
  assert.throws(groups(`${readme}\n### Again\n\n${views}`), /the chapter views .*twice/);
  assert.throws(groups(`### Once\n\n${views}${views}`), /the chapter views .*twice/);
});

test("a chapter's line is what its item says after the colon, to the end of the item", () => {
  const lines = chapterLines(readme, 'docs/dsl/README.md', 'docs/dsl');
  assert.equal(lines.get('syntax'), 'the document, comments and\n  identifiers.');
  assert.equal(lines.get('line-ends'), 'what ends with its line.');
  assert.equal(lines.get('views'), 'what a view shows.');
  assert.equal(lines.has('no-line'), false);
});

test('the lines of a page beside its folder are read the same way', () => {
  const lines = chapterLines(beside, 'docs/libraries.md', 'docs/libraries');
  assert.equal(lines.get('manifest'), '`diadraw-library.json` and its fields.');
  assert.equal(lines.get('kinds'), 'what each key of a kind gives its elements.');
  assert.equal(lines.size, 2);
});

test('a folder name is read as text, not as a pattern', () => {
  const page = '- [One](a.b/one.md): the first.\n- [Two](axb/two.md): not in this folder.\n';
  assert.deepEqual(chapterOrder(page, 'docs/a.b.md', 'docs/a.b'), ['one']);
});
