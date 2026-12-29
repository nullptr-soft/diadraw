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
    const text = `${MODEL}\nview v {\n  include *\n  size shop   20, 20 // too small\n  rotate shop 30\n}\n`;
    const hints = listed(text);
    expect(hints.map((h) => [h.at?.line, h.text])).toEqual([
      [11, 'size shop 20, 20'],
      [12, 'rotate shop 30'],
    ]);
    const { from, to } = hints[0]!.at!;
    expect(text.slice(from, to)).toBe('size shop   20, 20');
  });

  it('lists nothing when every hint holds', () => {
    expect(listed(`${MODEL}\nview v {\n  include *\n  size shop 900, 900\n}\n`)).toEqual([]);
  });

  it('describes a hint that is not in the text', () => {
    const parsed = dd.parse(MODEL);
    const hints: LayoutHint[] = [
      { kind: 'pin', element: 'web', placement: 'left-of', reference: 'db' },
      { kind: 'align', elements: ['web', 'db'], axis: 'vertical' },
    ];
    expect(ignoredHintsIn(MODEL, parsed, 'v', hints)).toEqual([
      { text: 'pin web left of db' },
      { text: 'align web db vertically' },
    ]);
  });

  it('finds a hint written twice at both its lines', () => {
    const text = `${MODEL}\nview v {\n  include *\n  order shop.web shop.db\n  order shop.web shop.db\n}\n`;
    const order: LayoutHint = { kind: 'order', elements: ['shop.web', 'shop.db'] };
    const hints = ignoredHintsIn(text, dd.parse(text), 'v', [order, order]);
    expect(hints.map((h) => h.at?.line)).toEqual([11, 12]);
  });
});
