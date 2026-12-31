import { type DiaDraw, type LayoutHint, loadDiaDraw } from '@diadraw/wasm';
import { beforeAll, describe, expect, it } from 'vitest';
import { ignoredHintsIn } from './ignored-hints';

let dd: DiaDraw;
beforeAll(async () => {
  dd = await loadDiaDraw();
});

const MODEL =
  'model {\n  shop = system "Shop" {\n    web = app "Web"\n    db = app "DB"\n    web -> db\n  }\n}\n';

const listed = (text: string) => {
  const session = dd.createSession(text);
  return ignoredHintsIn(text, dd.parse(text), 'v', session.render('v').ignoredHints);
};

describe('ignoredHintsIn', () => {
  it('names each hint as the text writes it, with its line', () => {
    const text = `${MODEL}\nview v {\n  include *\n  size shop   20, 20 // too small\n  align shop.web shop horizontally\n  rotate shop 30\n}\n`;
    const hints = listed(text);
    expect(hints.map((h) => [h.at?.line, h.text])).toEqual([
      [11, 'size shop 20, 20'],
      [12, 'align shop.web shop horizontally'],
    ]);
    const { from, to } = hints[0]!.at!;
    expect(text.slice(from, to)).toBe('size shop   20, 20');
  });

  it('finds a line that picks by tag as it is written', () => {
    const text = `${MODEL.replace(/^(\s*web = .*?)$/m, '$1 tag "t"')}\nview v {\n  include *\n  align tag "t" shop.db horizontally\n  align tag "t" shop.db vertically\n}\n`;
    const hints = listed(text);
    expect(hints).toHaveLength(1);
    expect(hints[0]?.text).toMatch(/^align tag "t" shop\.db (horizontally|vertically)$/);
    expect(hints[0]?.at?.line).toBeGreaterThan(9);
  });

  it('lists nothing when every hint holds', () => {
    expect(listed(`${MODEL}\nview v {\n  include *\n  size shop 900, 900\n}\n`)).toEqual([]);
  });

  it('describes a hint that is not in the text', () => {
    const parsed = dd.parse(MODEL);
    const hints: LayoutHint[] = [
      { kind: 'pin', element: 'web', placement: 'left-of', reference: 'db' },
      { kind: 'align', elements: ['web', 'db'], axis: 'vertical' },
      { kind: 'align', elements: ['tag:data store', 'web'], axis: 'across' },
      { kind: 'align', elements: ['kind:a b', ' tag:x'], axis: 'across' },
      { kind: 'pinEnd', elements: ['web', 'kind:database tag:say "hi"'], end: 'last' },
    ];
    expect(ignoredHintsIn(MODEL, parsed, 'v', hints)).toEqual([
      { text: 'pin web left of db' },
      { text: 'align web db vertically' },
      { text: 'align tag "data store" web' },
      { text: 'align kind:a b  tag:x' },
      { text: 'pin web database tag "say \\"hi\\"" last' },
    ]);
  });

  it('finds a hint written twice at both its lines', () => {
    const text = `${MODEL}\nview v {\n  include *\n  order shop.web shop.db\n  order shop.web shop.db\n}\n`;
    const order: LayoutHint = { kind: 'order', elements: ['shop.web', 'shop.db'] };
    const hints = ignoredHintsIn(text, dd.parse(text), 'v', [order, order]);
    expect(hints.map((h) => h.at?.line)).toEqual([11, 12]);
  });
});
