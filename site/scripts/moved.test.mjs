import assert from 'node:assert/strict';
import { test } from 'node:test';
import { inlineScriptHashes } from './csp.mjs';
import { checkMoved, movedPage, readMoved } from './moved.mjs';

test('the list is read as old and new addresses, without its comments', () => {
  const moved = readMoved('# Moved\n\nreference/guide guide\nreference/guide/grid   guide/grid\n');
  assert.deepEqual(
    [...moved],
    [
      ['reference/guide', 'guide'],
      ['reference/guide/grid', 'guide/grid'],
    ],
  );
});

test('a line that is no pair of addresses stops the build with its number', () => {
  for (const line of [
    'reference/guide',
    '/reference/guide/ guide',
    'reference/guide guide/',
    'reference/guide guide and more',
    'reference/guide https://example.org',
    '../guide guide',
    'reference/"guide guide',
  ]) {
    assert.throws(() => readMoved(`# Moved\n${line}\n`), /line 2 is not/, line);
  }
  assert.throws(() => readMoved('a b\na c\n'), /line 2 lists a a second time/);
});

test('a line that leads to no page, or from a page, stops the build', () => {
  const pages = new Set(['', 'guide', 'guide/grid']);
  checkMoved(new Map([['reference/guide', 'guide']]), pages);
  assert.throws(
    () => checkMoved(new Map([['reference/guide/gone', 'guide/gone']]), pages),
    /reference\/guide\/gone leads to guide\/gone, which is no page/,
  );
  assert.throws(
    () => checkMoved(new Map([['guide/grid', 'guide']]), pages),
    /guide\/grid is a page, so it cannot lead to guide/,
  );
  assert.throws(
    () =>
      checkMoved(new Map([['old', 'guide']]), new Set(['guide', 'pl/old']), { locales: ['pl'] }),
    /pl\/old is a page, so it cannot lead to guide/,
  );
});

test('an address that the apps open stays a page, or leads to one', () => {
  const pages = new Set(['guide', 'language']);
  const list = new Map([['reference/dsl', 'language']]);
  checkMoved(list, pages, { opened: ['guide', 'reference/dsl'] });
  assert.throws(
    () => checkMoved(list, pages, { opened: ['reference/guide'] }),
    /the apps open reference\/guide, which is no page/,
  );
});

test('an old address keeps what follows the path, and links to the new page', () => {
  const html = movedPage('/diadraw/guide/grid/', {
    url: 'https://example.org/diadraw/guide/grid/',
    lang: 'pl',
  });
  assert.match(html, /<html lang="pl">/);
  assert.match(
    html,
    /<link rel="canonical" href="https:\/\/example\.org\/diadraw\/guide\/grid\/">/,
  );
  assert.match(html, /<a href="\/diadraw\/guide\/grid\/">/);
  assert.match(
    html,
    /<noscript><meta http-equiv="refresh" content="0; url=\/diadraw\/guide\/grid\/">/,
  );
  // The policy that scripts/csp.mjs adds to the page allows its one script.
  assert.equal(inlineScriptHashes(html).length, 1);
  const [, script] = /<script>(.*)<\/script>/.exec(html);
  let opened;
  const location = {
    search: '?q=1',
    hash: '#snapping',
    replace(url) {
      opened = url;
    },
  };
  new Function('location', script)(location);
  assert.equal(opened, '/diadraw/guide/grid/?q=1#snapping');
});
