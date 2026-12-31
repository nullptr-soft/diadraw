import assert from 'node:assert/strict';
import { test } from 'node:test';
import { headings, shownHash } from './anchors.mjs';

const english =
  '# Moving\n\n## By hand\n\n```\n## not a heading\n```\n\n### With `pin`\n\n## By hand\n';
const polish = '# Przesuwanie\n\n## Ręcznie\n\n### Przez `pin`\n\n## Ręcznie\n';

test('headings have their level and anchor, a repeated one a number, and the title none', () => {
  assert.deepEqual(headings(english), [
    { level: 2, id: 'by-hand' },
    { level: 3, id: 'with-pin' },
    { level: 2, id: 'by-hand-1' },
  ]);
  assert.deepEqual(headings('## See [the *guide*](../guide.md)'), [
    { level: 2, id: 'see-the-guide' },
  ]);
});

test('an English anchor becomes the one of the heading at the same place in the translation', () => {
  assert.equal(shownHash('#with-pin', english, polish), '#przez-pin');
  assert.equal(shownHash('#by-hand-1', english, polish), '#ręcznie-1');
});

test('an anchor of the page that is shown stays, and so does a link to the page itself', () => {
  assert.equal(shownHash('#ręcznie', english, polish), '#ręcznie');
  assert.equal(shownHash('#by-hand', english, english), '#by-hand');
  assert.equal(shownHash('', english, polish), '');
});

test('a translation with other headings is opened at its top', () => {
  assert.equal(shownHash('#with-pin', english, '# Przesuwanie\n\n## Ręcznie\n'), '');
  assert.equal(shownHash('#with-pin', english, polish.replace('### ', '## ')), '');
});

test('an anchor that no page has gives nothing', () => {
  assert.equal(shownHash('#gone', english, polish), undefined);
});
