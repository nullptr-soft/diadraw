// @vitest-environment happy-dom
import { afterEach, describe, expect, it } from 'vitest';
import type { DiaDraw, PaletteItem, ShapeArt } from '@diadraw/wasm';
import type { AddDetail, InsertDetail, ShapePalette } from './palette';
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
  it('has a button for Basic and each library, in the ribbon order', async () => {
    const { el } = await palette();
    const buttons = [...el.querySelectorAll<HTMLElement>('.palette-libraries [data-gallery]')];
    expect(buttons.map((b) => b.querySelector('span:last-child')!.textContent)).toEqual([
      'Basic ▾',
      'Flowchart ▾',
      'UML ▾',
    ]);
    expect(gallery(el).hidden).toBe(true);
  });

  it("opens a library's gallery by category, and closes it on a second click", async () => {
    const { el } = await palette();
    const flowchart = el.querySelector<HTMLElement>('[data-gallery="flowchart"]')!;
    flowchart.click();
    await settle(el);
    expect(gallery(el).hidden).toBe(false);
    expect(gallery(el).querySelector('h2')!.textContent).toBe('Basic shapes');
    const labels = [...gallery(el).querySelectorAll('.palette-item span')].map(
      (s) => s.textContent,
    );
    // A label is text, never markup.
    expect(labels).toEqual(['Terminal', 'Decision <b>']);
    expect(gallery(el).querySelector('svg.palette-icon rect')).not.toBeNull();
    flowchart.click();
    expect(gallery(el).hidden).toBe(true);
  });

  it('fires dd-insert for a library item and dd-add for a Basic kind or a port', async () => {
    const { el, events } = await palette();
    el.querySelector<HTMLElement>('[data-gallery="uml"]')!.click();
    await settle(el);
    gallery(el).querySelector<HTMLElement>('[data-ref="kind:uml:class"]')!.click();
    el.querySelector<HTMLElement>('[data-gallery=":basic"]')!.click();
    await settle(el);
    gallery(el).querySelector<HTMLElement>('[data-add="process"]')!.click();
    el.querySelector<HTMLElement>('.rb-small[data-add]')!.click();
    expect(events).toEqual([
      ['insert', { ref: 'uml:class', library: 'uml' }],
      ['add', { kind: 'process' }],
      ['add', { kind: ':port' }],
    ]);
  });

  it('shows what matches the search, by library, and says when nothing does', async () => {
    const { el } = await palette();
    const search = el.querySelector<HTMLInputElement>('input[type="search"]')!;
    search.value = 'TERMIN';
    search.dispatchEvent(new Event('input', { bubbles: true }));
    await settle(el);
    expect(gallery(el).hidden).toBe(false);
    expect(gallery(el).querySelector('h2')!.textContent).toBe('Flowchart · Basic shapes');
    expect(gallery(el).querySelectorAll('.palette-item')).toHaveLength(1);
    search.value = 'zzz';
    search.dispatchEvent(new Event('input', { bubbles: true }));
    await settle(el);
    expect(gallery(el).querySelector('.palette-empty')!.textContent).toBe('Nothing matches.');
    search.value = '';
    search.dispatchEvent(new Event('input', { bubbles: true }));
    expect(gallery(el).hidden).toBe(true);
  });
});
