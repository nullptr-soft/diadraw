import assert from 'node:assert/strict';
import { mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { test } from 'node:test';
import { fileURLToPath } from 'node:url';
import { bookSidebar, books } from './sections.mjs';

const readme = `# The guide

## Chapters

### Lines

- [Line styles](line-styles.md): how a line looks.
- [Renaming](renaming.md): what follows the new name.

### Examples

- [Examples](examples.md): in another section of the site.
`;

/** A repository with this guide and a page for each of the `chapters`. */
function guide(t, chapters) {
  const root = mkdtempSync(join(tmpdir(), 'sections-'));
  t.after(() => rmSync(root, { recursive: true, force: true }));
  mkdirSync(join(root, 'docs/guide'), { recursive: true });
  writeFileSync(join(root, 'docs/guide/README.md'), readme);
  for (const name of chapters) {
    writeFileSync(join(root, `docs/guide/${name}.md`), `# ${name}\n`);
  }
  return root;
}

test("a book's section has its first page and a closed group for each heading", (t) => {
  const root = guide(t, ['line-styles', 'renaming', 'examples']);
  assert.deepEqual(bookSidebar(root, 'guide', { Lines: { pl: 'Linie' } }), [
    'guide',
    {
      label: 'Lines',
      translations: { pl: 'Linie' },
      collapsed: true,
      items: ['guide/line-styles', 'guide/renaming'],
    },
  ]);
});

test('a heading with no translations stays in English, and a chapter outside the list goes last', (t) => {
  const warn = t.mock.method(console, 'warn', () => {});
  const root = guide(t, ['line-styles', 'renaming', 'examples', 'new']);
  const items = bookSidebar(root, 'guide', {});
  assert.deepEqual(items.at(-1), 'guide/new');
  assert.deepEqual(items[1].translations, {});
  assert.deepEqual(
    warn.mock.calls.map(({ arguments: [message] }) => message),
    [
      'sidebar: "Lines" (docs/guide/README.md) has no translations; it stays in English',
      'sidebar: docs/guide/new.md is not in the list of docs/guide/README.md; it goes last',
    ],
  );
});

test("every heading of the repository's books has its translations, and every chapter is listed", async (t) => {
  const warn = t.mock.method(console, 'warn', () => {});
  const { default: labels } = await import('../src/chapter-groups.json', {
    with: { type: 'json' },
  });
  const root = fileURLToPath(new URL('../..', import.meta.url));
  const used = new Set();
  for (const book of books.keys()) {
    for (const item of bookSidebar(root, book, labels)) {
      if (typeof item !== 'string') {
        used.add(item.label);
        for (const code of ['pl', 'uk', 'fr', 'de']) {
          assert.ok(item.translations[code], `${item.label}: ${code}`);
        }
      }
    }
  }
  assert.deepEqual(
    warn.mock.calls.map(({ arguments: [message] }) => message),
    [],
  );
  // A heading that is gone leaves no translation behind.
  assert.deepEqual(
    Object.keys(labels).filter((heading) => !used.has(heading)),
    [],
  );
});
