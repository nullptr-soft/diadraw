import assert from 'node:assert/strict';
import { test } from 'node:test';
import { bundles } from './markdown-copies.mjs';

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
