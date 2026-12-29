// @vitest-environment happy-dom
import { afterEach, describe, expect, it } from 'vitest';
import type { DiaDraw, PaletteItem, ShapeArt } from '@diadraw/wasm';
import type { AddDetail, AnnotateDetail, InsertDetail, ShapePalette } from './palette';
import { matchesQuery } from './palette';
import './palette';

const ART = { body: '<rect width="48" height="24"/>', viewBox: '0 0 48 24' } as ShapeArt;

const item = (over: Partial<PaletteItem>, art: ShapeArt | undefined = ART): PaletteItem => ({
  type: 'shape',
  alias: 'flowchart',
  library: 'flowchart',
  id: 'terminal',
  ref: 'flowchart:terminal',
  label: 'Terminal',
  category: 'Basic shapes',
  keywords: ['start'],
  ...(art && { art }),
  ...over,
});

const ITEMS = [
  item({}),
  item({ id: 'decision', ref: 'flowchart:decision', label: 'Decision <b>', keywords: [] }),
  item(
    {
      type: 'kind',
      alias: 'uml',
      library: 'uml',
      id: 'class',
      ref: 'uml:class',
      label: 'Class',
      category: 'Structure',
    },
    undefined,
  ),
];

/** The core as the palette asks it: built-in libraries, their items, and no pictures. */
const dd = {
  libraries: () => [
    { name: 'flowchart', version: '1.0.0', builtin: true },
    { name: 'uml', version: '2.1.0', builtin: true },
  ],
  palette: () => ({ items: ITEMS, relationshipKinds: [] }),
  createSession: () => ({
    state: () => {
      throw new Error('no layout');
    },
    dispose: () => {},
  }),
} as unknown as DiaDraw;

async function palette() {
  const el = document.createElement('dd-palette');
  const events: [string, unknown][] = [];
  el.addEventListener('dd-add', (e) => events.push(['add', (e as CustomEvent<AddDetail>).detail]));
  el.addEventListener('dd-annotate', (e) =>
    events.push(['annotate', (e as CustomEvent<AnnotateDetail>).detail]),
  );
  el.addEventListener('dd-insert', (e) => {
    const { item, library } = (e as CustomEvent<InsertDetail>).detail;
    events.push(['insert', { ref: item.ref, library: library.name }]);
  });
  document.body.append(el);
  el.dd = dd;
  await el.updateComplete;
  return { el, events };
}

const gallery = (el: ShapePalette) => el.querySelector<HTMLElement>('.palette-gallery')!;
const settle = (el: ShapePalette) =>
  new Promise((r) => setTimeout(r)).then(() => el.updateComplete);

afterEach(() => document.body.replaceChildren());

describe('<dd-palette>', () => {
  it('lists Common shapes and each library, in the menu order, in a closed dialog', async () => {
    const { el } = await palette();
    const tabs = [...el.querySelectorAll<HTMLElement>('.palette-libraries [data-gallery]')];
    expect(tabs.map((b) => b.textContent!.trim())).toEqual(['Common shapes', 'Flowchart', 'UML']);
    expect(el.querySelector('dialog')!.open).toBe(false);
    // Common shapes shows first.
    expect(tabs[0]!.getAttribute('aria-selected')).toBe('true');
    expect(gallery(el).querySelector('h2')!.textContent).toContain('Common shapes');
  });

  it("shows a library's items by category when its tab is chosen", async () => {
    const { el } = await palette();
    el.querySelector<HTMLButtonElement>('.add-shape')!.click();
    expect(el.querySelector('dialog')!.open).toBe(true);
    const flowchart = el.querySelector<HTMLElement>('[data-gallery="flowchart"]')!;
    flowchart.click();
    await settle(el);
    expect(flowchart.getAttribute('aria-selected')).toBe('true');
    expect(gallery(el).querySelector('h2')!.textContent).toBe('Basic shapes 2');
    expect(gallery(el).querySelector('h2 span')!.textContent).toBe('2');
    const labels = [...gallery(el).querySelectorAll('.palette-item span')].map(
      (s) => s.textContent,
    );
    // A label is text, never markup.
    expect(labels).toEqual(['Terminal', 'Decision <b>']);
    expect(gallery(el).querySelector('svg.palette-icon rect')).not.toBeNull();
  });

  it('fires dd-insert for a library item and dd-add for a Basic kind', async () => {
    const { el, events } = await palette();
    el.open();
    el.querySelector<HTMLElement>('[data-gallery="uml"]')!.click();
    await settle(el);
    expect(gallery(el).querySelector('svg.palette-icon path')).not.toBeNull();
    gallery(el).querySelector<HTMLElement>('[data-ref="kind:uml:class"]')!.click();
    expect(el.querySelector('dialog')!.open).toBe(false);
    el.open();
    el.querySelector<HTMLElement>('[data-gallery=":basic"]')!.click();
    await settle(el);
    gallery(el).querySelector<HTMLElement>('[data-add="process"]')!.click();
    expect(events).toEqual([
      ['insert', { ref: 'uml:class', library: 'uml' }],
      ['add', { kind: 'process' }],
    ]);
  });

  it("lists Annotate after Common shapes, and fires dd-annotate for the view's note, text, box or legend", async () => {
    const { el, events } = await palette();
    el.open();
    const headings = [...gallery(el).querySelectorAll('h2')].map((h) => h.textContent);
    expect(headings).toEqual([expect.stringContaining('Common shapes'), 'Annotate 4']);
    const entries = [...gallery(el).querySelectorAll<HTMLElement>('[data-annotate]')];
    expect(entries.map((b) => b.querySelector('span:last-child')!.textContent)).toEqual([
      'Note',
      'Text',
      'Box',
      'Legend',
    ]);
    expect(entries[0]!.title).toContain('in this view only');
    entries[2]!.click();
    expect(el.querySelector('dialog')!.open).toBe(false);
    expect(events).toEqual([['annotate', { kind: 'box' }]]);
    // Search finds them too.
    el.open();
    const search = el.querySelector<HTMLInputElement>('#add-search')!;
    search.value = 'note';
    search.dispatchEvent(new Event('input'));
    await settle(el);
    expect([...gallery(el).querySelectorAll('h2')].map((h) => h.textContent)).toEqual([
      'Annotate 1',
    ]);
  });

  it('searches every library at once, Common shapes first, and Enter adds the first match', async () => {
    const { el, events } = await palette();
    el.open();
    const search = el.querySelector<HTMLInputElement>('#add-search')!;
    search.value = 'CLASS';
    search.dispatchEvent(new Event('input'));
    await settle(el);
    expect([...gallery(el).querySelectorAll('h2')].map((h) => h.textContent)).toEqual(['UML 1']);
    search.value = 'process';
    search.dispatchEvent(new Event('input'));
    await settle(el);
    expect(gallery(el).querySelector('h2')!.textContent).toContain('Common shapes');
    search.dispatchEvent(new KeyboardEvent('keydown', { key: 'Enter' }));
    expect(events).toEqual([['add', { kind: 'process' }]]);
    expect(el.querySelector('dialog')!.open).toBe(false);
    el.open();
    search.value = 'nothing like it';
    search.dispatchEvent(new Event('input'));
    await settle(el);
    expect(gallery(el).querySelector('.palette-empty')).not.toBeNull();
    search.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape' }));
    expect(el.querySelector('dialog')!.open).toBe(false);
  });
});

describe('matchesQuery', () => {
  const entry = {
    label: 'Terminal',
    ref: 'flowchart:terminal',
    library: 'flowchart',
    category: 'Basic shapes',
    keywords: ['start', 'stop'],
  };

  it('matches the label, the kind, the library, the category or a keyword, in any case', () => {
    for (const q of ['term', 'FLOWCHART:', 'flowchart', 'basic', 'stop', '  Terminal  ', '']) {
      expect(matchesQuery(entry, q)).toBe(true);
    }
    expect(matchesQuery(entry, 'decision')).toBe(false);
  });
});
