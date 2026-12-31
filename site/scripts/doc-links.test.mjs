import assert from 'node:assert/strict';
import { mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { after, test } from 'node:test';
import { linkRewriter, pageLink } from './doc-links.mjs';

// A repository with one picture, and a site beside it.
const root = mkdtempSync(join(tmpdir(), 'doc-links-'));
after(() => rmSync(root, { recursive: true, force: true }));
mkdirSync(join(root, 'docs/guide/images'), { recursive: true });
writeFileSync(join(root, 'docs/guide/images/add-shape.png'), 'a picture');

const content = join(root, 'site/src/content/docs');
/** What the rewriting warned of. */
const warnings = [];
const rewrite = linkRewriter({
  warn: (message) => warnings.push(message),
  root,
  pages: new Map([
    ['docs/guide/flowcharts.md', 'reference/guide/flowcharts'],
    ['docs/guide/README.md', 'reference/guide'],
    ['docs/dsl/views.md', 'reference/dsl/views'],
  ]),
  blob: 'https://github.com/owner/repo/blob/main/',
  pictures: 'docs/guide/images',
  assets: join(root, 'site/src/assets/docs'),
  splitDsl: (hash) => ({ source: 'docs/dsl/views.md', hash }),
});
/**
 * The guide's flowchart page: the English one, an untranslated one under a locale's folder, or
 * with `translated` the locale's own translation.
 */
const flowcharts = (text, locale = '', translated = false) =>
  rewrite(
    text,
    'docs/guide/flowcharts.md',
    'reference/guide/flowcharts',
    join(content, locale, 'reference/guide/flowcharts.md'),
    translated ? `docs/i18n/${locale}/guide/flowcharts.md` : undefined,
  );

test('a link to another page goes to that page, relative to this one', () => {
  assert.equal(
    flowcharts('the [views](../dsl/views.md#filters)'),
    'the [views](../../dsl/views/#filters)',
  );
  assert.equal(flowcharts('the [guide](README.md)'), 'the [guide](../)');
  assert.equal(pageLink('reference/guide', 'reference/guide', '#top'), './#top');
});

test('a link to the reference as one page goes to the chapter with its heading', () => {
  assert.equal(
    flowcharts('see [filters](../dsl.md#filters)'),
    'see [filters](../../dsl/views/#filters)',
  );
});

test('a link to another file of the repository goes to it on GitHub', () => {
  assert.equal(
    flowcharts('the [parser](../../src/core/parser.cpp)'),
    'the [parser](https://github.com/owner/repo/blob/main/src/core/parser.cpp)',
  );
});

test('an address and a link within the page stay as they are', () => {
  const text = 'a [site](https://example.org/a), [mail](mailto:a@example.org), [below](#edges)';
  assert.equal(flowcharts(text), text);
  const picture = '![Elsewhere](https://example.org/a.png)';
  assert.equal(flowcharts(picture), picture);
});

test("a guide's picture goes to its copy among the site's assets", () => {
  assert.equal(
    flowcharts('![Add shape: the kinds](images/add-shape.png)'),
    '![Add shape: the kinds](../../../../assets/docs/guide/images/add-shape.png)',
  );
});

test("a locale's page is one folder further from the copy", () => {
  assert.equal(
    flowcharts('![Dodaj kształt](images/add-shape.png)', 'pl'),
    '![Dodaj kształt](../../../../../assets/docs/guide/images/add-shape.png)',
  );
});

test("a book's index, a file in its folder, reaches the copy from there", () => {
  assert.equal(
    rewrite(
      '![Add shape](images/add-shape.png)',
      'docs/guide/README.md',
      'reference/guide',
      join(content, 'reference/guide/index.md'),
    ),
    '![Add shape](../../../../assets/docs/guide/images/add-shape.png)',
  );
});

test('a picture that is not there stops the build with the page', () => {
  assert.throws(
    () => flowcharts('![Inspector](images/inspector.png)'),
    /^Error: docs\/guide\/flowcharts\.md: no picture at docs\/guide\/images\/inspector\.png$/,
  );
});

test('a picture kept elsewhere stops the build with the folder to use', () => {
  assert.throws(
    () => flowcharts('![Ports](ports.svg)'),
    /^Error: docs\/guide\/flowcharts\.md: a page's pictures are kept in docs\/guide\/images\/, but ports\.svg is docs\/guide\/ports\.svg$/,
  );
});

test("a translation's mistake is reported for the translation's file", () => {
  assert.throws(
    () => flowcharts('![Dodaj kształt](../../../guide/images/add-shape.png)', 'pl', true),
    /^Error: docs\/i18n\/pl\/guide\/flowcharts\.md: a page's pictures are kept in docs\/guide\/images\/, but \.\.\/\.\.\/\.\.\/guide\/images\/add-shape\.png is \.\.\/guide\/images\/add-shape\.png \(a translation's links are read from docs\/guide\/flowcharts\.md\)$/,
  );
});

test('a translation that shows a picture that is not there goes without it', () => {
  warnings.length = 0;
  assert.equal(
    flowcharts('Przed.\n\n![Inspektor](images/inspector.png)\n\nPo.', 'pl', true),
    'Przed.\n\n\n\nPo.',
  );
  assert.deepEqual(warnings, [
    'sync-docs: docs/i18n/pl/guide/flowcharts.md shows docs/guide/images/inspector.png, which is not there; the picture is left out',
  ]);
});

test('alt text may hold brackets in pairs', () => {
  assert.equal(
    flowcharts('![Add shape [beta]](images/add-shape.png)'),
    '![Add shape [beta]](../../../../assets/docs/guide/images/add-shape.png)',
  );
});

test('an image in a code block or a code span is an example, and stays as it is written', () => {
  const fenced = 'An image:\n\n```md\n![Orders](orders.svg)\n```\n';
  assert.equal(flowcharts(fenced), fenced);
  const span = 'write `![Orders](images/orders.png)` for a picture';
  assert.equal(flowcharts(span), span);
  const longer = 'write ``![a `kind`](images/orders.png)`` for a picture';
  assert.equal(flowcharts(longer), longer);
});

test('a code span that wraps onto the next line does not hide the picture after it', () => {
  assert.equal(
    flowcharts('the edge `order ->\nstock`, then ![Add shape](images/add-shape.png) and `ship`'),
    'the edge `order ->\nstock`, then ![Add shape](../../../../assets/docs/guide/images/add-shape.png) and `ship`',
  );
});

test('a picture that is not read as an image stops the build', () => {
  assert.throws(
    () => flowcharts('![Add [shape [beta]]](images/add-shape.png)'),
    /^Error: docs\/guide\/flowcharts\.md: images\/add-shape\.png is a picture, but it is not read as an image here; /,
  );
  assert.throws(
    () => flowcharts('the [picture](images/add-shape.png) itself'),
    /^Error: docs\/guide\/flowcharts\.md: images\/add-shape\.png is a picture, but it is not read as an image here; /,
  );
});

test('a stray `![` before a link takes nothing from the text', () => {
  assert.equal(
    flowcharts('write `![` first, then the [views](../dsl/views.md) follow'),
    'write `![` first, then the [views](../../dsl/views/) follow',
  );
  assert.equal(
    flowcharts('write ![ first, then the [views](../dsl/views.md) follow'),
    'write ![ first, then the [views](../../dsl/views/) follow',
  );
});

test("a link's section is the one of the page that is shown", () => {
  const asked = [];
  const said = [];
  const rewriteShown = linkRewriter({
    warn: (message) => said.push(message),
    root,
    pages: new Map([['docs/dsl/views.md', 'reference/dsl/views']]),
    blob: 'https://github.com/owner/repo/blob/main/',
    pictures: 'docs/guide/images',
    assets: join(root, 'site/src/assets/docs'),
    splitDsl: () => ({ source: 'docs/dsl/views.md', hash: '#filters' }),
    shownHash: (page, hash) => {
      asked.push(`${page}${hash}`);
      return { '#filters': '#filtry', '': '' }[hash];
    },
  });
  const at = (text, source) =>
    rewriteShown(text, 'docs/guide/grid.md', 'guide/grid', join(content, 'guide/grid.md'), source);
  assert.equal(at('[a](../dsl/views.md#filters)'), '[a](../../reference/dsl/views/#filtry)');
  // The reference as one page: asked about the chapter that has the section now.
  assert.equal(at('[a](../dsl.md#old)'), '[a](../../reference/dsl/views/#filtry)');
  assert.deepEqual(asked, ['docs/dsl/views.md#filters', 'docs/dsl/views.md#filters']);
  // A link within the page, and one to a file that is no page, have no other page to ask about.
  assert.equal(at('[a](#gone)'), '[a](#gone)');
  assert.equal(asked.length, 2);
  // A section that is gone: the build's check reports the English page, a translation goes on.
  assert.equal(at('[a](../dsl/views.md#gone)'), '[a](../../reference/dsl/views/#gone)');
  assert.deepEqual(said, []);
  const pl = 'docs/i18n/pl/guide/grid.md';
  assert.equal(at('[a](../dsl/views.md#gone)', pl), '[a](../../reference/dsl/views/)');
  assert.equal(said.length, 1);
  assert.match(said[0], /docs\/i18n\/pl\/guide\/grid\.md links to docs\/dsl\/views\.md#gone/);
});
