import { describe, expect, it } from 'vitest';
import type { Box, Decoration, Model } from '@diadraw/wasm';
import { loadDiaDraw } from '@diadraw/wasm';
import type { DecorationField, ShownDecoration } from './decoration-fields';
import {
  aroundLines,
  aroundSuggestions,
  editedDecoration,
  lookText,
  placeOf,
  PLACES,
  referenceChoices,
} from './decoration-fields';
import type { StyleKey } from './field-editors';
import { styleKeys, withStyleSetting } from './field-editors';

const element = (id: string, name: string, parent?: string) => ({
  id,
  kind: 'process',
  name,
  tags: [],
  ...(parent !== undefined && { parent }),
});

const MODEL = {
  elements: {
    shop: element('shop', 'Shop'),
    'shop.web': element('shop.web', 'Web', 'shop'),
    'shop.db': element('shop.db', 'Orders', 'shop'),
    db: element('db', 'Orders'),
    away: element('away', 'Away'),
  },
  relationships: {},
  views: {
    v: { id: 'v', scope: 'shop', include: ['*'], exclude: [], layout: {}, hints: [] },
  },
} as unknown as Model;

const NODES: Record<string, Box> = {
  'shop.web': { x: 0, y: 0, width: 100, height: 50 },
  'shop.db': { x: 0, y: 200, width: 100, height: 50 },
  db: { x: 300, y: 200, width: 100, height: 50 },
  'group:x': { x: 0, y: 0, width: 10, height: 10 }, // a group's box is no element's
};

const NOTE: Decoration = {
  kind: 'note',
  text: 'Note',
  reference: 'shop.web',
  placement: 'right-of',
  style: { fill: 'red' },
};
const BOX: Decoration = { kind: 'box', text: 'Box', around: ['shop.web', 'shop.db'] };

const shown = (
  decoration: Decoration,
  box: Box | undefined = { x: 310.4, y: 139.6, width: 80.2, height: 40.4 },
  nodes = NODES,
): ShownDecoration => ({
  index: 0,
  model: MODEL,
  view: MODEL.views.v!,
  decoration,
  drawn: { ...(box && { box }), look: {}, nodes },
});

const edit = (decoration: Decoration, field: DecorationField, value: string) =>
  editedDecoration(shown(decoration), field, value);

describe('the text and the name', () => {
  it('sets the text, and leaves a legend, which has none, as it is', () => {
    expect(edit(NOTE, 'text', 'Retries twice')).toEqual({ ...NOTE, text: 'Retries twice' });
    expect(edit(NOTE, 'text', 'Note')).toBe(NOTE);
    const legend: Decoration = { kind: 'legend' };
    expect(edit(legend, 'text', 'x')).toBe(legend);
  });

  it("drops a box's blank label and keeps a note's text", () => {
    expect(edit(BOX, 'text', '  ')).toEqual({ kind: 'box', around: BOX.around });
    expect(edit(NOTE, 'text', '')).toBe(NOTE);
  });

  it('names it, and takes the name away', () => {
    const named = edit(NOTE, 'name', ' memo ');
    expect(named).toEqual({ ...NOTE, name: 'memo' });
    expect(edit(named, 'name', 'memo')).toBe(named);
    expect(edit(named, 'name', '')).toEqual(NOTE);
    expect(edit(NOTE, 'name', '')).toBe(NOTE);
  });
});

describe('the look', () => {
  it('is the text of a style editor, and an empty one goes away', () => {
    expect(lookText(NOTE)).toBe('fill=red');
    expect(edit(NOTE, 'style', 'fill=red')).toBe(NOTE);
    expect(edit(NOTE, 'style', 'fill=red;bold=1').style).toEqual({ fill: 'red', bold: '1' });
    const { style: _style, ...plain } = NOTE;
    expect(edit(NOTE, 'style', '')).toEqual(plain);
  });
});

describe('the look the properties offer', () => {
  /** Values for a control, its default left out. */
  const values = (key: StyleKey): readonly string[] => {
    switch (key.control) {
      case 'color':
        return ['#123456'];
      case 'number':
        return [key.key === 'opacity' ? '50' : key.key === 'fontSize' ? '21' : '3'];
      case 'flag':
        return [key.fallback === '1' ? '0' : '1'];
      case 'choice':
        return key.choices!.slice(1).map((c) => c.value);
      case 'fontStyle':
        return [1, 2, 4].filter((bit) => (key.bits ?? 7) & bit).map(String);
    }
  };

  it('is drawn, and the text takes it without a warning', async () => {
    const session = (await loadDiaDraw()).createSession(`model {
  a = process
}
view v {
  include *
  note n "A note" at 0, 300 { stroke "#aabbcc" fill "#ffffff" }
  text "A text" at 0, 0 size 200, 100 { stroke "#aabbcc" fill "#ffffff" }
  box "A box" around a { stroke "#aabbcc" fill "#ffffff" }
  legend { stroke "#aabbcc" fill "#ffffff" }
  n -> a
}
`);
    const plain = session.render('v').content;
    const decorations = session.state().model.views.v!.decorations!;
    expect(decorations.map((d) => d.kind)).toEqual(['note', 'text', 'box', 'legend', 'arrow']);
    decorations.forEach((decoration, index) => {
      for (const key of styleKeys(decoration.kind)) {
        const drawn = values(key).map((value) => {
          const look = withStyleSetting(lookText(decoration), key, value);
          const styled = edit(decoration, 'style', look);
          session.apply({ type: 'replaceDecoration', view: 'v', index, decoration: styled });
          const state = session.state();
          expect(state.diagnostics, `${decoration.kind} ${look}`).toEqual([]);
          expect(state.model.views.v!.decorations![index]!.style).toEqual(styled.style);
          const { content } = session.render('v');
          session.apply({ type: 'replaceDecoration', view: 'v', index, decoration });
          return content !== plain;
        });
        // A choice may name the default, as `dashed` does a box's.
        const what = `${decoration.kind} ${key.key}: ${drawn.join()}`;
        expect(drawn.filter((d) => !d).length, what).toBeLessThanOrEqual(
          key.control === 'choice' ? 1 : 0,
        );
      }
    });
    session.dispose();
  });
});

describe('the place', () => {
  const { reference: _reference, placement: _placement, ...free } = NOTE;

  it('is a side of an element, a place of its own, or where it fits', () => {
    const places = PLACES.map((p) => p.value);
    expect(placeOf(NOTE)).toBe('right-of');
    expect(placeOf({ ...free, at: { x: 1, y: 2 } })).toBe('at');
    expect(placeOf(free)).toBe('');
    expect(places).toEqual(['', 'below', 'above', 'left-of', 'right-of', 'at']);
    expect(edit(NOTE, 'place', 'right-of')).toBe(NOTE);
    expect(edit(NOTE, 'place', 'below')).toEqual({ ...NOTE, placement: 'below' });
    expect(edit(NOTE, 'place', '')).toEqual(free);
  });

  it('pins it where it is drawn, in whole numbers', () => {
    expect(edit(NOTE, 'place', 'at')).toEqual({ ...free, at: { x: 310, y: 140 } });
    expect(() =>
      editedDecoration({ ...shown(NOTE), drawn: { look: {}, nodes: NODES } }, 'place', 'at'),
    ).toThrow('does not draw it');
  });

  it('puts one without an element beside the nearest, and keeps its size', () => {
    const size = { width: 80, height: 40 };
    const sized: Decoration = { ...free, at: { x: 310, y: 140 }, ...size };
    const above: Decoration = { ...free, placement: 'above', reference: 'db', ...size };
    expect(edit(sized, 'place', 'above')).toEqual(above);
    expect(edit(above, 'place', '')).toEqual({ ...free, ...size });
    expect(edit(above, 'place', 'at')).toEqual(sized);
    expect(() => editedDecoration(shown(free, undefined, {}), 'place', 'above')).toThrow(
      'no element to put it beside',
    );
  });

  it('offers the elements the view draws, two of one name with their ids', () => {
    expect(referenceChoices(shown(NOTE)).map((c) => [c.value, c.label])).toEqual([
      ['shop.web', 'Shop › Web'],
      ['shop.db', 'Shop › Orders'],
      ['db', 'Orders'],
    ]);
    // One it is beside is offered while the view does not draw it.
    const beside = shown({ ...NOTE, reference: 'away' });
    expect(referenceChoices(beside).map((c) => c.value)).toContain('away');
    expect(edit(NOTE, 'reference', 'db')).toEqual({ ...NOTE, reference: 'db' });
    expect(edit(NOTE, 'reference', 'shop.web')).toBe(NOTE);
  });
});

describe('what a box goes around', () => {
  it('is a line an element, as the view calls it', () => {
    expect(aroundLines(shown(BOX))).toBe('shop.web\nshop.db');
    // `db` in a view of the shop is the shop's own.
    expect(aroundLines(shown({ ...BOX, around: ['db'] }))).toBe('.db');
    expect(aroundSuggestions(shown(BOX)).map((c) => [c.value, c.label])).toEqual([
      ['.db', 'Orders'],
    ]);
  });

  it('gains and loses elements', () => {
    expect(edit(BOX, 'around', 'shop.web\nshop.db')).toBe(BOX);
    expect(edit(BOX, 'around', 'shop.db')).toEqual({ ...BOX, around: ['shop.db'] });
    const web: Decoration = { ...BOX, around: ['shop.web'] };
    expect(edit(web, 'around', 'shop.web\ndb, .db').around).toEqual(['shop.web', 'shop.db', 'db']);
    expect(() => edit(web, 'around', 'shop.web\nweb')).toThrow('goes around "web" already');
    expect(() => edit(web, 'around', 'shop.web\naway')).toThrow(
      '"away" is not an element that this view draws',
    );
    expect(() => edit(web, 'around', 'shop.web\nnope')).toThrow('"nope" is not an element');
  });

  it('stays where it is drawn once it goes around nothing, and leaves that place for an element', () => {
    const { around: _around, ...rest } = BOX;
    const pinned = edit(BOX, 'around', '');
    expect(pinned).toEqual({ ...rest, at: { x: 310, y: 140 }, width: 80, height: 40 });
    expect(edit(pinned, 'around', 'web')).toEqual({ ...rest, around: ['shop.web'] });
  });
});
