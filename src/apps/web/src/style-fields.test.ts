import type { Element, Model } from '@diadraw/wasm';
import { describe, expect, it } from 'vitest';
import {
  documentFields,
  documentOperation,
  kindTextOperation,
  showsKindText,
  ownStyleOperation,
  parseStyleLines,
  printSelector,
  sharedStyles,
  sharedStylesOperation,
  styleOperation,
  stylesFor,
  wantedLook,
  withOwnLook,
} from './style-fields';

const web: Element = {
  id: 'shop.web',
  kind: 'container',
  name: 'Web app',
  parent: 'shop',
  tags: ['external'],
  properties: {},
};
const db: Element = { ...web, id: 'shop.db', kind: 'database', tags: [] };

const model: Model = {
  elements: { 'shop.web': web, 'shop.db': db },
  relationships: {},
  groups: {},
  views: {
    checkout: {
      id: 'checkout',
      scope: 'shop',
      include: ['*'],
      exclude: [],
      layout: { algorithm: 'layered', direction: 'down' },
      hints: [],
    },
  },
  theme: 'brand',
  themes: [
    {
      name: 'brand',
      extends: 'dark',
      background: '#101418',
      rules: [{ target: 'elements', kind: 'person', style: { fill: '#08427b' } }],
    },
  ],
  styles: [
    { target: 'elements', kind: 'container', style: { fill: '#438dd5' } },
    { target: 'elements', tag: 'external', style: { fill: '#999999', dashed: '1' } },
    { target: 'relationships', style: { dashed: '1' } },
  ],
};

describe('style lines', () => {
  it('show the blocks that apply to an element', () => {
    expect(sharedStyles(model, web)).toBe(
      'container: fill=#438dd5\ntag "external": fill=#999999;dashed=1',
    );
    expect(sharedStyles(model, db)).toBe('');
    // The element's own block is its Shape and Style fields, not a shared style.
    expect(
      stylesFor({ ...model, styles: [{ target: 'elements', kind: web.id, style: {} }] }, web),
    ).toEqual([]);
  });

  it('read selectors as the DSL writes them', () => {
    const rules = parseStyleLines(
      '*: fill=#fff\n\ncontainer tag "a:b": stroke=red\nrelationship tag async: dashed=1',
    );
    expect(rules).toEqual([
      { target: 'elements', style: { fill: '#fff' } },
      { target: 'elements', kind: 'container', tag: 'a:b', style: { stroke: 'red' } },
      { target: 'relationships', tag: 'async', style: { dashed: '1' } },
    ]);
    expect(() => parseStyleLines('container fill=red')).toThrow(/Line 1/);
    expect(() => parseStyleLines('relationship async container: fill=red')).toThrow(
      /not a selector/,
    );
    const [kind] = parseStyleLines('relationship uml:inherits tag "hot": stroke=red');
    expect(kind).toEqual({
      target: 'relationships',
      kind: 'uml:inherits',
      tag: 'hot',
      style: { stroke: 'red' },
    });
    expect(printSelector(kind!)).toBe('relationship uml:inherits tag "hot"');
  });

  it('refuse what adding the block would: a key, a kind or a shape that is not a name', () => {
    expect(() => parseStyleLines('container: fill=red\ncontainer: fill colour=red')).toThrow(
      /Line 2: Key "fill colour"/,
    );
    expect(() => parseStyleLines('web-app: fill=red')).toThrow(/Line 1: Kind "web-app"/);
    // An element's id, dotted, names one element.
    expect(parseStyleLines('shop.web: fill=red')).toEqual([
      { target: 'elements', kind: 'shop.web', style: { fill: 'red' } },
    ]);
    expect(() => parseStyleLines('shop..web: fill=red')).toThrow(/Kind "shop..web"/);
    expect(() => parseStyleLines('container: =red')).toThrow(/Key ""/);
    expect(() => parseStyleLines('container: shape=two words')).toThrow(
      /Line 1: Shape "two words"/,
    );
    expect(parseStyleLines('container: shape=acme:queue')).toEqual([
      { target: 'elements', kind: 'container', style: { shape: 'acme:queue' } },
    ]);
  });
});

describe('own looks', () => {
  const own: Model = {
    ...model,
    styles: [{ target: 'elements', kind: 'shop.db', style: { shape: 'cylinder', fill: '#fff' } }],
  };

  it('show the block that names an element as its shape and style', () => {
    expect(withOwnLook(own, db)).toMatchObject({ shape: 'cylinder', style: { fill: '#fff' } });
    expect(withOwnLook(own, web).shape).toBeUndefined();
    // So in a draw.io import too: its theme and its properties change nothing.
    const imported = { ...db, properties: { 'drawio.id': '3' } };
    expect(withOwnLook({ ...own, theme: 'drawio' }, imported)).toMatchObject({
      shape: 'cylinder',
      style: { fill: '#fff' },
    });
  });

  it('add, update and remove the own block', () => {
    expect(ownStyleOperation(model, 'shop.web', wantedLook('cloud', undefined))).toEqual({
      type: 'addStyleRule',
      rule: { target: 'elements', kind: 'shop.web', style: { shape: 'cloud' } },
    });
    expect(ownStyleOperation(own, 'shop.db', wantedLook('cylinder', { fill: '#000' }))).toEqual({
      type: 'updateStyleRule',
      index: 0,
      rule: { target: 'elements', kind: 'shop.db', style: { shape: 'cylinder', fill: '#000' } },
    });
    expect(
      ownStyleOperation(own, 'shop.db', wantedLook('cylinder', { fill: '#fff' })),
    ).toBeUndefined();
    expect(ownStyleOperation(own, 'shop.db', {})).toEqual({ type: 'removeStyleRule', index: 0 });
  });

  it('never take a block that styles a kind', () => {
    // `database` is shop.db's kind, so `style database { … }` styles every database.
    const { parent: _, ...top } = web;
    const named: Element = { ...top, id: 'database' };
    const kinds: Model = {
      ...model,
      elements: { ...model.elements, database: named },
      styles: [{ target: 'elements', kind: 'database', style: { fill: '#111' } }],
    };
    expect(withOwnLook(kinds, named).style).toBeUndefined();
    expect(ownStyleOperation(kinds, 'database', {})).toBeUndefined();
    expect(() => ownStyleOperation(kinds, 'database', { shape: 'cylinder' })).toThrow(
      /also a kind/,
    );
  });
});

describe('style operations', () => {
  it('update a changed block in place, keeping its key order', () => {
    const op = sharedStylesOperation(
      model,
      web,
      'container: fill=#438dd5\ntag "external": opacity=50;dashed=1;fill=#999999',
    );
    expect(op).toEqual({
      type: 'updateStyleRule',
      index: 1,
      rule: {
        target: 'elements',
        tag: 'external',
        style: { fill: '#999999', dashed: '1', opacity: '50' },
      },
    });
  });

  it('add new blocks after the shown ones and remove dropped ones', () => {
    expect(sharedStylesOperation(model, db, 'database: fill=#ffcc00')).toEqual({
      type: 'addStyleRule',
      rule: { target: 'elements', kind: 'database', style: { fill: '#ffcc00' } },
      index: 3,
    });
    expect(
      sharedStylesOperation(
        model,
        web,
        'container: fill=#438dd5\ncontainer tag "external": stroke=#000\ntag "external": fill=#999999;dashed=1',
      ),
    ).toEqual({
      type: 'addStyleRule',
      rule: { target: 'elements', kind: 'container', tag: 'external', style: { stroke: '#000' } },
      index: 1,
    });
    expect(sharedStylesOperation(model, web, 'tag "external": fill=#999999;dashed=1')).toEqual({
      type: 'removeStyleRule',
      index: 0,
    });
  });

  it('keep a block whose selector changed', () => {
    expect(
      styleOperation(
        model.styles!,
        [0, 1],
        parseStyleLines('container: fill=#438dd5\ncontainer tag "external": fill=#999999;dashed=1'),
      ),
    ).toEqual({
      type: 'updateStyleRule',
      index: 1,
      rule: {
        target: 'elements',
        kind: 'container',
        tag: 'external',
        style: { fill: '#999999', dashed: '1' },
      },
    });
  });

  it('change nothing when nothing changed, and refuse blocks that do not apply', () => {
    expect(sharedStylesOperation(model, web, sharedStyles(model, web))).toBeUndefined();
    expect(() => sharedStylesOperation(model, db, 'container: fill=red')).toThrow(
      /does not apply to shop.db/,
    );
  });
});

describe('document fields', () => {
  it('show the themes, every block and the declared theme', () => {
    const f = documentFields(model, 'checkout');
    expect(f).toEqual({
      title: '',
      description: '',
      theme: 'brand',
      viewTheme: '',
      viewNotation: '',
      styles:
        'container: fill=#438dd5\ntag "external": fill=#999999;dashed=1\nrelationship: dashed=1',
      declared: 'brand',
      extends: 'dark',
      themeKeys: 'background=#101418',
      themeRules: 'person: fill=#08427b',
    });
    expect(documentOperation(model, 'checkout', f)).toBeUndefined();
  });

  it('pick a theme for the view, or start a new one from the old', () => {
    const f = documentFields(model, 'checkout');
    expect(documentOperation(model, 'checkout', { ...f, viewTheme: 'mono' })).toEqual({
      type: 'setTheme',
      view: 'checkout',
      theme: 'mono',
    });
    expect(documentOperation(model, 'checkout', { ...f, theme: 'night' })).toEqual({
      type: 'batch',
      operations: [
        { type: 'addTheme', theme: { name: 'night', extends: 'brand' } },
        { type: 'setTheme', theme: 'night' },
      ],
    });
    expect(documentOperation(model, 'checkout', { ...f, theme: '' })).toEqual({ type: 'setTheme' });
  });

  it('give the model a title and a description, or clear them', () => {
    const f = documentFields(model, 'checkout');
    expect(
      documentOperation(model, 'checkout', { ...f, title: ' Shop ', description: 'About\n' }),
    ).toEqual({ type: 'describeModel', title: 'Shop', description: 'About' });
    const described = { ...model, title: 'Shop', description: 'About' };
    const g = documentFields(described, 'checkout');
    expect(g.title).toBe('Shop');
    expect(g.description).toBe('About');
    expect(documentOperation(described, 'checkout', { ...g, title: 'Shop ' })).toBeUndefined();
    expect(documentOperation(described, 'checkout', { ...g, title: '', description: ' ' })).toEqual(
      {
        type: 'describeModel',
      },
    );
    // A field not typed in keeps the model's own value, blanks and all.
    const spaced = { ...model, title: ' Shop ' };
    const h = documentFields(spaced, 'checkout');
    expect(documentOperation(spaced, 'checkout', { ...h, theme: 'dark' })).toEqual({
      type: 'setTheme',
      theme: 'dark',
    });
    expect(documentOperation(spaced, 'checkout', { ...h, description: 'About' })).toEqual({
      type: 'describeModel',
      title: ' Shop ',
      description: 'About',
    });
  });

  it("pick or clear the view's notation", () => {
    const f = documentFields(model, 'checkout');
    expect(documentOperation(model, 'checkout', { ...f, viewNotation: ' er:chen ' })).toEqual({
      type: 'setNotation',
      view: 'checkout',
      notation: 'er:chen',
    });
    const drawn: Model = {
      ...model,
      views: { ...model.views, checkout: { ...model.views.checkout!, notation: 'er:chen' } },
    };
    const g = documentFields(drawn, 'checkout');
    expect(g.viewNotation).toBe('er:chen');
    expect(documentOperation(drawn, 'checkout', { ...g, viewNotation: '' })).toEqual({
      type: 'setNotation',
      view: 'checkout',
    });
    expect(() => documentOperation(model, 'checkout', { ...f, viewNotation: 'chen' })).toThrow(
      /write alias:name, such as er:chen/,
    );
    expect(() => documentOperation(model, 'checkout', { ...f, theme: 'acme.corporate' })).toThrow(
      /a library's alias:name, such as acme:corporate/,
    );
  });

  it("edit the declared theme's keys and rules", () => {
    const f = documentFields(model, 'checkout');
    const op = documentOperation(model, 'checkout', {
      ...f,
      extends: 'mono',
      themeKeys: 'fontSize=14\nbackground=#000000',
      themeRules: 'container: fill=#1168bd\nperson: fontColor=#ffffff;fill=#08427b',
    });
    expect(op).toEqual({
      type: 'updateTheme',
      theme: {
        name: 'brand',
        extends: 'mono',
        background: '#000000',
        fontSize: '14',
        rules: [
          { target: 'elements', kind: 'container', style: { fill: '#1168bd' } },
          // A rule that keeps its selector keeps its key order.
          { target: 'elements', kind: 'person', style: { fill: '#08427b', fontColor: '#ffffff' } },
        ],
      },
    });
    // A rule's mistake says which line.
    expect(() =>
      documentOperation(model, 'checkout', { ...f, themeRules: 'person: fill=#08427b\nnope' }),
    ).toThrow(/^Rules, line 2: /);
  });
});

describe('kind text', () => {
  const every = (style: Record<string, string>) => ({ target: 'elements' as const, style });

  it('is shown unless a * block says kindText false', () => {
    expect(showsKindText(model)).toBe(true);
    expect(showsKindText({ ...model, styles: [every({ kindText: '0' })] })).toBe(false);
    // A kind's block does not count: it hides the text for that kind only.
    expect(
      showsKindText({
        ...model,
        styles: [{ target: 'elements', kind: 'container', style: { kindText: '0' } }],
      }),
    ).toBe(true);
    expect(
      showsKindText({ ...model, styles: [every({ kindText: '0' }), every({ kindText: '1' })] }),
    ).toBe(true);
  });

  it('hides it with a * block, or in the last one there is', () => {
    expect(kindTextOperation(model, true)).toBeUndefined();
    expect(kindTextOperation(model, false)).toEqual({
      type: 'addStyleRule',
      index: (model.styles ?? []).length,
      rule: every({ kindText: '0' }),
    });
    const styled = { ...model, styles: [every({ fill: '#ffffff' })] };
    expect(kindTextOperation(styled, false)).toEqual({
      type: 'updateStyleRule',
      index: 0,
      rule: every({ fill: '#ffffff', kindText: '0' }),
    });
  });

  it('shows it again by taking the key out, and a block that only said it', () => {
    const only = { ...model, styles: [every({ kindText: '0' })] };
    expect(kindTextOperation(only, true)).toEqual({ type: 'removeStyleRule', index: 0 });
    const styled = { ...model, styles: [every({ fill: '#ffffff', kindText: '0' })] };
    expect(kindTextOperation(styled, true)).toEqual({
      type: 'updateStyleRule',
      index: 0,
      rule: every({ fill: '#ffffff' }),
    });
  });
});
