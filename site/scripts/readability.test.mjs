import assert from 'node:assert/strict';
import { test } from 'node:test';
import { LIMITS, measure } from './readability.mjs';

/** A page as Starlight builds it, around its content. */
const page = (body) =>
  `<!doctype html><html lang="en"><body><nav><h2>On this page</h2></nav><main><h1>The title</h1>` +
  `<div class="sl-markdown-content">${body}</div></main></body></html>`;

const text = (count) => Array.from({ length: count }, () => 'word').join(' ');

test('a paragraph is over its limit by its words or by its sentences', () => {
  const measured = measure(
    page(
      `<p>${text(LIMITS.paragraphWords)}</p>` +
        `<h2>Long</h2><p>${text(LIMITS.paragraphWords + 1)}</p>` +
        '<h2>Many</h2><p>One here. Two <code>a.b</code> here. Three here! Four here?</p>' +
        '<p>One here. Two here, e.g. this. Three here.</p>',
    ),
  );
  assert.deepEqual(
    measured.paragraphs.map(({ section, words, sentences }) => ({ section, words, sentences })),
    [
      { section: 'Long', words: LIMITS.paragraphWords + 1, sentences: 1 },
      { section: 'Many', words: 9, sentences: 4 },
    ],
  );
  assert.equal(measured.title, 'The title');
});

test("a list item's words are its own, without the lists inside it", () => {
  const measured = measure(
    page(
      `<ul><li><p>${text(LIMITS.itemWords)}</p><ul><li>${text(LIMITS.itemWords + 5)}</li></ul></li>` +
        `<li>${text(3)}</li></ul>`,
    ),
  );
  assert.deepEqual(
    measured.items.map((item) => item.words),
    [LIMITS.itemWords + 5],
  );
  assert.equal(measured.words, LIMITS.itemWords * 2 + 5 + 3);
});

test('a list is over its limit by its items', () => {
  const items = (count) => `<ul>${'<li>One thing</li>'.repeat(count)}</ul>`;
  const measured = measure(page(items(LIMITS.listItems) + items(LIMITS.listItems + 1)));
  assert.deepEqual(
    measured.lists.map((list) => list.items),
    [LIMITS.listItems + 1],
  );
});

test('a list of terms with their explanations is one for a table', () => {
  const measured = measure(
    page(
      '<h2>Terms</h2><ul>' +
        '<li><strong>Model</strong> holds the elements.</li>' +
        '<li><code>view</code>: a picture of the model.</li>' +
        '<li><p><a href="/x/">Library</a> is a set of kinds.</p></li>' +
        '<li>And a closing remark.</li></ul>' +
        '<h2>Steps</h2><ol>' +
        '<li>Open the app.</li><li><code>model</code> comes first in the file.</li><li>Draw.</li></ol>',
    ),
  );
  assert.deepEqual(
    measured.termLists.map(({ section, items }) => ({ section, items })),
    [{ section: 'Terms', items: 4 }],
  );
});

test('code, diagrams and tables are not prose', () => {
  const measured = measure(
    page(
      `<p>${text(10)}</p>` +
        `<div class="expressive-code"><figure class="frame"><pre data-language="diadraw"><code>${text(50)}</code></pre></figure></div>` +
        `<div class="expressive-code"><figure class="frame"><pre data-language="bash"><code>${text(50)}</code></pre></figure></div>` +
        `<figure class="diadraw"><svg><text>${text(50)}</text></svg></figure>` +
        `<table><tr><td>${text(LIMITS.stretchWords)}</td></tr></table>` +
        `<p>${text(10)}</p>`,
    ),
  );
  assert.equal(measured.words, 20 + LIMITS.stretchWords);
  assert.equal(measured.examples, 1);
  assert.equal(measured.drawn, 1);
  assert.equal(measured.tables, 1);
  assert.deepEqual(measured.stretches, []);
});

test('a stretch is the prose between two headings', () => {
  const half = `<p>${text(LIMITS.stretchWords / 2)}</p>`;
  const measured = measure(
    page(
      `${half}<div class="sl-heading-wrapper"><h2>First</h2><a class="sl-anchor-link" href="#first">Section titled First</a></div>` +
        `${half}${half}<h3>Second</h3>${half}<ul><li>${text(1)}</li></ul>${half}`,
    ),
  );
  assert.deepEqual(measured.stretches, [{ section: 'Second', words: LIMITS.stretchWords + 1 }]);
});

test('a page that is not a page of the site measures as empty', () => {
  assert.equal(measure('<html><body><div id="app"></div></body></html>').words, 0);
});
