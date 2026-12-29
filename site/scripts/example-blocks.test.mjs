import assert from 'node:assert/strict';
import { mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { test } from 'node:test';
import { pathToFileURL } from 'node:url';
import { inflateRawSync } from 'node:zlib';
import { createSatteriMarkdownProcessor } from '@astrojs/markdown-satteri';
import exampleBlocks, { exampleMeta, examplesIn, shareToken } from './example-blocks.mjs';

const svg = '<svg width="10" height="10">\n<g>\n\n<rect/>\n</g>\n</svg>';

/** The plugin over a core that reports `diagnostics` and a renderer that draws `svg`. */
function plugin({ diagnostics = [], drawn = {} } = {}) {
  const calls = [];
  const instance = exampleBlocks({
    load: async () => ({ parse: () => ({ diagnostics }) }),
    renderBlock: (_core, text, options) => {
      calls.push({ text, ...options });
      return { ok: true, svg, view: options.view ?? 'default', ...drawn };
    },
    hashText: () => 'hash',
    base: '/diadraw',
    labels: {
      en: { open: 'Open this diagram', alt: 'The diagram' },
      pl: { open: 'Otwórz ten diagram', alt: 'Diagram' },
    },
    root: '/repo',
  });
  return { instance, calls };
}

async function render(markdown, instance, file = '/repo/site/src/content/docs/page.md') {
  const processor = await createSatteriMarkdownProcessor({
    mdastPlugins: [instance],
    syntaxHighlight: false,
  });
  return (await processor.render(markdown, { fileURL: pathToFileURL(file) })).code;
}

const example = 'Before.\n\n```diadraw example\nmodel {\n  a = person "A"\n}\n```\n\nAfter.\n';

test('an example keeps its text and gets the diagram and the link under it', async () => {
  const { instance, calls } = plugin();
  const html = await render(example, instance);
  const token = await shareToken('model {\n  a = person "A"\n}');
  assert.match(
    html,
    /<pre[^>]*><code[^>]*>model \{\n {2}a = person "A"\n\}\n<\/code><\/pre>\s*<figure/,
  );
  assert.ok(html.includes(`<a href="/diadraw/app/#${token}">Open this diagram</a>`), html);
  assert.ok(html.includes('role="img" aria-label="The diagram"'));
  assert.ok(html.includes('data-view="default"'));
  assert.deepEqual(examplesIn(html), { count: 1, problems: [] });
  assert.deepEqual(calls, [
    { text: 'model {\n  a = person "A"\n}', view: undefined, idPrefix: 'exhash0-' },
  ]);
  // A blank line would end the HTML block and leave the rest of the diagram as text.
  assert.ok(!/<svg[\s\S]*\n\s*\n[\s\S]*<\/svg>/.test(html));
  assert.match(html, /<\/figure>\s*<p>After\.<\/p>/);
});

test('the view and the language of the page are taken', async () => {
  const { instance, calls } = plugin();
  const html = await render(
    '```draw example view=people\nmodel {}\n```\n',
    instance,
    '/repo/site/src/content/docs/pl/reference/guide/page.md',
  );
  assert.equal(calls[0].view, 'people');
  assert.ok(html.includes('data-view="people"'));
  assert.ok(html.includes('>Otwórz ten diagram</a>'));
  assert.ok(html.includes('aria-label="Diagram"'));
});

test('other blocks stay as they are', async () => {
  const { instance, calls } = plugin();
  const html = await render(
    '```diadraw\nmodel {}\n```\n\n```diadraw render\nmodel {}\n```\n\n```js example\nlet a;\n```\n',
    instance,
  );
  assert.equal(calls.length, 0);
  assert.ok(!html.includes('<figure'));
});

test('an example the core does not accept fails with its page and line', async () => {
  const warning = { line: 2, column: 7, severity: 'warning', message: 'unknown kind "persn"' };
  await assert.rejects(
    render(example, plugin({ diagnostics: [warning] }).instance),
    /site\/src\/content\/docs\/page\.md:5: DiaDraw example: warning: unknown kind "persn" \(column 7\)/,
  );
  await assert.rejects(
    render(example, plugin({ drawn: { ok: false, message: 'no view "x"' } }).instance),
    /page\.md:3: DiaDraw example: no view "x"/,
  );
});

test("the line of an error is the file's, frontmatter counted", async () => {
  const folder = mkdtempSync(join(tmpdir(), 'example-blocks-'));
  const file = join(folder, 'page.md');
  writeFileSync(file, `---\ntitle: A page\n---\n\n${example}`);
  const error = { line: 1, column: 1, severity: 'error', message: 'expected "model"' };
  try {
    // The processor is given the page without its frontmatter, as Astro gives it.
    await assert.rejects(
      render(example, plugin({ diagnostics: [error] }).instance, file),
      /page\.md:8: DiaDraw example: error: expected "model"/,
    );
  } finally {
    rmSync(folder, { recursive: true });
  }
});

test('the words of an info string', () => {
  assert.deepEqual(exampleMeta('example'), { example: true, view: undefined });
  assert.deepEqual(exampleMeta('  example   view="team" '), {
    example: true,
    view: 'team',
  });
  assert.deepEqual(exampleMeta('render'), { example: false, view: undefined });
  assert.deepEqual(exampleMeta(null), { example: false, view: undefined });
});

test('a share token is the text deflated, as the web app reads it', async () => {
  const text = 'model {\n  café = person "Café ☕"\n}\n';
  const token = await shareToken(text);
  assert.match(token, /^v1:[A-Za-z0-9_-]+$/);
  assert.equal(inflateRawSync(Buffer.from(token.slice(3), 'base64url')).toString('utf8'), text);
});

test('a figure whose caption is not beside its picture is reported', () => {
  const figure = (inner) => `<figure class="dd-diagram dd-example" data-view="v">${inner}</figure>`;
  const link = '<figcaption><a href="/app/#v1:abc">Open</a></figcaption>';
  const whole = figure(`<div class="dd-example-picture"><svg></svg></div>${link}`);
  const nested = figure(`<div class="dd-example-picture"><svg></svg>${link}</div>`);
  assert.deepEqual(examplesIn(whole + whole), { count: 2, problems: [] });
  assert.equal(examplesIn(whole + nested).problems.length, 1);
  assert.equal(examplesIn(figure('<div><svg></svg></div>')).problems.length, 1);
  assert.deepEqual(examplesIn('<p>No example.</p>'), { count: 0, problems: [] });
});
