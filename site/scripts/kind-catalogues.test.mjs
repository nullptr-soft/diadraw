import assert from 'node:assert/strict';
import { existsSync, readdirSync, readFileSync } from 'node:fs';
import { test } from 'node:test';
import { withKindCatalogues } from './kind-catalogues.mjs';
import { drawnLibraries, kindSample, lineSample } from './kind-samples.mjs';

const kind = (name, category) => ({
  name,
  label: `The ${name} <kind>`,
  category,
  file: `${name}.svg`,
  width: 100,
  height: 60,
});

const catalogues = {
  uml: {
    kinds: [kind('class', 'Structure'), kind('state', 'Behavior'), kind('part', 'Structure')],
    lines: [
      { name: 'inherits', label: 'inherits', file: 'line-inherits.svg', width: 9, height: 8 },
    ],
  },
  aws: { kinds: Array.from({ length: 101 }, (_, at) => kind(`k${at}`, 'Compute')), lines: [] },
};

const link = (library, part = '') =>
  `[Every kind](../../assets/builtin/${library}/diadraw-library.json${part})`;

const place = (markdown, page = {}) =>
  withKindCatalogues(markdown, {
    catalogues,
    canonical: 'docs/libraries/uml.md',
    toRoot: '../../',
    ...page,
  });

test("a link to a manifest that is a paragraph becomes the library's kinds, by group", () => {
  const page = place(`Before.\n\n${link('uml')}\n\nAfter.\n`);
  assert.match(page, /^Before\.\n\n<div class="dd-kinds">\n[\s\S]*\n<\/div>\n\nAfter\.\n$/);
  assert.deepEqual(
    [...page.matchAll(/<p>(\w+)<\/p>|<code>([\w:]+)<\/code>/g)].map((m) => m[1] ?? m[2]),
    ['Structure', 'uml:class', 'uml:part', 'Behavior', 'uml:state'],
  );
  assert.ok(
    page.includes('<img class="dd-kind" src="../../kinds/uml/class.svg" width="100" height="60" '),
  );
  assert.ok(page.includes('<span>The class &lt;kind&gt;</span>'));
  // An HTML block of Markdown ends at an empty line.
  assert.doesNotMatch(page.slice(page.indexOf('<div'), page.indexOf('</div>')), /\n\s*\n/);
});

test('the lines are apart, as a document writes them', () => {
  const page = place(link('uml', '#relationships'));
  assert.ok(page.includes('<code>-[uml:inherits]-&gt;</code>'));
  assert.ok(!page.includes('uml:class'));
});

test('the groups of a library with more than a hundred kinds are folded', () => {
  const page = place(link('aws'));
  assert.ok(page.includes('<details>\n<summary>Compute (101)</summary>\n<ul>'));
  assert.ok(!place(link('uml')).includes('<details>'));
});

test('a link in a sentence stays, and so does every link when nothing is drawn', () => {
  const sentence = `See ${link('uml')}.\n`;
  assert.equal(place(sentence), sentence);
  assert.equal(place(link('uml'), { catalogues: undefined }), link('uml'));
});

test('a link to a manifest elsewhere stays', () => {
  const elsewhere = '[Kinds](https://example.org/uml/diadraw-library.json)';
  assert.equal(place(elsewhere), elsewhere);
});

test('a library that is not drawn stops the build, by the file that names it', () => {
  const source = 'docs/i18n/pl/libraries/uml.md';
  assert.throws(() => place(link('plantuml-office'), { source }), /^Error: docs\/i18n\/pl\//);
  assert.throws(() => place(link('plantuml-office')), /plantuml-office\/ is no built-in library/);
});

test('every library of kinds is drawn and has its kinds on its page', () => {
  const root = new URL('../../', import.meta.url);
  const read = (path) => readFileSync(new URL(path, root), 'utf8');
  const manifestOf = (name) => new URL(`assets/builtin/${name}/diadraw-library.json`, root);
  const withKinds = readdirSync(new URL('assets/builtin/', root))
    .filter((name) => existsSync(manifestOf(name)))
    .filter((name) => JSON.parse(readFileSync(manifestOf(name), 'utf8')).kinds);
  assert.deepEqual(withKinds.sort(), [...drawnLibraries].sort());
  for (const library of drawnLibraries) {
    const manifest = JSON.parse(read(`assets/builtin/${library}/diadraw-library.json`));
    const page = read(`docs/libraries/${library}.md`);
    const paragraph = (part) => `](../../assets/builtin/${library}/diadraw-library.json${part})\n`;
    assert.ok(page.includes(paragraph('')), library);
    assert.equal(page.includes(paragraph('#relationships')), !!manifest.relationships, library);
  }
});

test('a sample writes the kind as a document does', () => {
  assert.match(
    kindSample('uml', 'node', { label: 'Node' }),
    /^import "uml"\n[\s\S]*x = uml:node "Node"/,
  );
  // A cloud icon and a kind that hides its name have none in the picture: the page has it.
  const icon = { label: 'Lambda', kindLabel: 'Lambda', drawing: { width: 48 } };
  assert.match(kindSample('aws', 'lambda', icon), /x = aws:lambda ""\n/);
  // What sits on another element has one, and what is drawn otherwise when it holds something, too.
  const boundary = { label: 'Boundary', on: true, drawing: { width: 40, height: 40 } };
  assert.match(
    kindSample('bpmn', 'boundary', boundary),
    / "" on owner\n[\s\S]*pin x at 50, 60 size 40, 40\n/,
  );
  assert.match(
    kindSample('aws', 'cloud', { label: 'AWS Cloud', kind: 'group' }),
    /\{\n {4}part = /,
  );
  assert.match(lineSample('uml', 'provides'), /b = uml:interface ""/);
});
