import assert from 'node:assert/strict';
import { test } from 'node:test';
import { bundles, pageToMarkdown, sectionsOf } from './markdown-copies.mjs';

const root = '/diadraw/';
const page = (path, title) => ({ url: `https://example.org${root}${path}`, title });
const pages = [
  page('', 'Home'),
  page('agents/', 'Agents'),
  page('agents/dsl/', 'Cheat sheet'),
  page('credits/', 'Credits'),
];
const english = new Map(pages.map((p) => [new URL(p.url).pathname, p]));

test('llms-full.txt leaves out the pages notInFull names, and llms-small.txt holds small in order', () => {
  const { inFull, leftOut, small } = bundles(pages, english, root, {
    small: ['agents/dsl/', 'agents/'],
    notInFull: ['credits/'],
  });
  assert.deepEqual(
    inFull.map(({ title }) => title),
    ['Home', 'Agents', 'Cheat sheet'],
  );
  assert.deepEqual(
    leftOut.map(({ title }) => title),
    ['Credits'],
  );
  assert.deepEqual(
    small.map(({ title }) => title),
    ['Cheat sheet', 'Agents'],
  );
});

test('a page is left out of llms-full.txt by its address, whichever object holds it', () => {
  const copies = pages.map((p) => ({ ...p }));
  const { inFull } = bundles(copies, english, root, {
    small: ['agents/'],
    notInFull: ['credits/'],
  });
  assert.equal(
    inFull.some(({ title }) => title === 'Credits'),
    false,
  );
});

test('the build stops when an option names no English page, or a page twice', () => {
  assert.throws(
    () => bundles(pages, english, root, { small: ['agents/gone/'], notInFull: [] }),
    /small names agents\/gone\/, which is no English page/,
  );
  assert.throws(
    () => bundles(pages, english, root, { small: ['agents/'], notInFull: ['gone/'] }),
    /notInFull names gone\/, which is no English page/,
  );
  assert.throws(
    () => bundles(pages, english, root, { small: ['agents/', 'agents/'], notInFull: [] }),
    /small names a page twice/,
  );
});

test('a copy leaves out the footer and the note under it', () => {
  const html = `<html><head><meta name="description" content="About help"></head><body><main>
    <h1>Finding help</h1>
    <p>The Help menu has a way in for each kind of question.</p>
    <footer><a href="/diadraw/reference/guide/examples/">Next</a></footer>
    <p class="written-with-ai">The text of this site was written with AI.
      <a href="https://example.org/feedback">Found a mistake? Tell us.</a></p>
  </main></body></html>`;
  const copy = pageToMarkdown(html, '/diadraw/reference/guide/help/', new Map(), 'https://x.org');
  assert.equal(copy.title, 'Finding help');
  assert.equal(
    copy.markdown,
    '# Finding help\n\nThe Help menu has a way in for each kind of question.',
  );
});

test("a copy keeps an example's text and leaves out what is around it", () => {
  const html = `<html><head><meta name="description" content="Examples"></head><body><main>
    <h1>Examples</h1>
    <figure class="dd-diagram dd-example"><svg></svg><figcaption><a href="/app/">Open</a></figcaption></figure>
    <details class="dd-example-text"><summary class="dd-example-summary">Show the text</summary>
      <pre data-language="diadraw"><code>model {}</code></pre></details>
  </main></body></html>`;
  const copy = pageToMarkdown(html, '/diadraw/learn/examples/', new Map(), 'https://x.org');
  assert.ok(copy.markdown.includes('model {}'));
  assert.ok(!/Show the text|Open/.test(copy.markdown), copy.markdown);
});

test('a group of the sidebar is a section of llms.txt, and so is a group inside it', () => {
  const sidebar = [
    { label: 'Learn', items: [{ label: 'Tutorial', href: '/tutorial/' }] },
    {
      label: 'Integrations',
      items: [
        { label: 'Markdown', href: '/markdown/' },
        {
          label: 'AI agents',
          items: [
            { label: 'Setting up', href: '/setup/' },
            { label: 'Tutorial', href: '/tutorial/' },
          ],
        },
      ],
    },
  ];
  assert.deepEqual(
    sectionsOf(sidebar).map(({ title, links }) => [title, links.map(({ href }) => href)]),
    [
      ['Learn', ['/tutorial/']],
      ['Integrations', ['/markdown/']],
      ['Integrations: AI agents', ['/setup/']],
    ],
  );
});

test('the build stops at a sidebar link outside every section', () => {
  assert.throws(
    () => sectionsOf([{ label: 'Contact', href: '/contact/' }]),
    /has \/contact\/ outside every section/,
  );
});
