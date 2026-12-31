// @vitest-environment happy-dom
import { afterEach, describe, expect, it } from 'vitest';
import type { Decoration, Model } from '@diadraw/wasm';
import type { StyleEditor } from './controls';
import type { ShownDecoration } from './decoration-fields';
import type { DecorationEditDetail, DecorationInspector } from './decoration-inspector';
import './decoration-inspector';

const NOTE: Decoration = { kind: 'note', text: 'Note', reference: 'a', placement: 'right-of' };

const element = (id: string) => ({ id, kind: 'process', name: id.toUpperCase(), tags: [] });
const MODEL = {
  elements: { a: element('a'), b: element('b') },
  relationships: {},
  views: { overview: { id: 'overview', include: ['*'], exclude: [], layout: {}, hints: [] } },
} as unknown as Model;

const shown = (decoration: Decoration, index = 2): ShownDecoration => ({
  index,
  model: MODEL,
  view: MODEL.views.overview!,
  decoration,
  drawn: {
    box: { x: 1, y: 2, width: 30, height: 40 },
    look: { fill: '#ffffcc' },
    nodes: {
      a: { x: 0, y: 0, width: 10, height: 10 },
      b: { x: 50, y: 0, width: 10, height: 10 },
    },
  },
});

async function inspector(decoration: Decoration) {
  const el = document.createElement('dd-decoration-inspector');
  document.body.append(el);
  el.decoration = shown(decoration);
  await el.updateComplete;
  const edits: DecorationEditDetail[] = [];
  el.addEventListener('dd-decoration-edit', (e) =>
    edits.push((e as CustomEvent<DecorationEditDetail>).detail),
  );
  return { el, edits };
}

const field = <T extends HTMLElement = HTMLInputElement>(el: DecorationInspector, name: string) =>
  el.querySelector<T>(`[data-field="${name}"]`);

afterEach(() => document.body.replaceChildren());

describe('<dd-decoration-inspector>', () => {
  it('says the decoration is of this view only, and fires what changes', async () => {
    const empty = document.createElement('dd-decoration-inspector');
    document.body.append(empty);
    expect(empty.hidden).toBe(true);
    const { el, edits } = await inspector(NOTE);
    expect(el.hidden).toBe(false);
    expect(el.textContent).toContain('In this view only');
    expect(el.textContent).toContain('overview');
    const text = field<HTMLTextAreaElement>(el, 'text')!;
    text.value = 'Retries twice';
    text.dispatchEvent(new Event('change', { bubbles: true }));
    expect(edits).toEqual([{ field: 'text', value: 'Retries twice' }]);
    el.decoration = undefined;
    expect(el.hidden).toBe(true);
  });

  it('shows the place of a note and what it is attached to', async () => {
    const { el, edits } = await inspector(NOTE);
    const place = field<HTMLSelectElement>(el, 'place')!;
    const reference = field<HTMLSelectElement>(el, 'reference')!;
    expect([place.value, reference.value]).toEqual(['right-of', 'a']);
    expect([...reference.options].map((o) => o.textContent)).toEqual(['A', 'B']);
    place.value = 'below';
    place.dispatchEvent(new Event('change', { bubbles: true }));
    expect(edits).toEqual([{ field: 'place', value: 'below' }]);
    // Nothing wrote it: the picker goes back.
    await el.updateComplete;
    expect(place.value).toBe('right-of');
    el.decoration = shown({ kind: 'note', text: 'Note' });
    await el.updateComplete;
    expect(field(el, 'place')!.value).toBe('');
    expect(field(el, 'reference')).toBeNull();
  });

  it('shows what a box goes around, and takes one away', async () => {
    const { el, edits } = await inspector({ kind: 'box', around: ['a', 'b'] });
    expect(field(el, 'place')).toBeNull();
    const chips = [...el.querySelectorAll('.dd-chip')];
    expect(chips.map((c) => c.textContent?.replace('×', '').trim())).toEqual(['a', 'b']);
    chips[0]!.querySelector('button')!.click();
    expect(edits).toEqual([{ field: 'around', value: 'b' }]);
  });

  it('marks a name it cannot have while it is typed, and keeps it', async () => {
    const { el, edits } = await inspector({ ...NOTE, name: 'memo' });
    el.nameProblem = (_shown, name) => (name === 'taken' ? 'Another has it' : undefined);
    const name = field(el, 'name')!;
    expect(name.value).toBe('memo');
    name.value = 'taken';
    name.dispatchEvent(new Event('input', { bubbles: true }));
    await el.updateComplete;
    expect(name.getAttribute('aria-invalid')).toBe('true');
    expect(name.title).toBe('Another has it');
    name.dispatchEvent(new Event('change', { bubbles: true }));
    expect(edits).toEqual([{ field: 'name', value: 'taken' }]);
    // Asked for once: leaving the field after Enter does not ask for it again.
    name.dispatchEvent(new Event('change', { bubbles: true }));
    expect(edits).toHaveLength(1);
    name.dispatchEvent(new KeyboardEvent('keydown', { key: 'Enter', bubbles: true }));
    expect(edits).toHaveLength(2);
    // Typed again, it is asked for again.
    name.dispatchEvent(new Event('input', { bubbles: true }));
    name.dispatchEvent(new Event('change', { bubbles: true }));
    expect(edits).toHaveLength(3);
    // Refused: the app shows the same decoration again, and the field keeps what was typed.
    el.decoration = shown({ ...NOTE, name: 'memo' });
    await el.updateComplete;
    expect(name.value).toBe('taken');
    name.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape', bubbles: true }));
    await el.updateComplete;
    expect(name.value).toBe('memo');
    expect(name.getAttribute('aria-invalid')).toBeNull();
    // The name it has is not asked for.
    name.dispatchEvent(new Event('change', { bubbles: true }));
    expect(edits).toHaveLength(3);
    // Another decoration has a name of its own.
    name.value = 'x';
    name.dispatchEvent(new Event('input', { bubbles: true }));
    el.decoration = shown(NOTE, 3);
    await el.updateComplete;
    expect(field(el, 'name')!.value).toBe('');
  });

  it('shows the look of each kind of decoration, by what is drawn of it', async () => {
    const { el, edits } = await inspector({ ...NOTE, style: { stroke: '#112233' } });
    const editor = field<StyleEditor>(el, 'style')!;
    await editor.updateComplete;
    const keys = async (decoration: Decoration) => {
      el.decoration = shown(decoration);
      await el.updateComplete;
      await editor.updateComplete;
      return [...editor.querySelectorAll<HTMLElement>('[data-key]')].map((k) => k.dataset.key);
    };
    expect(editor.value).toBe('stroke=#112233');
    expect(editor.setKey('opacity', '50')).toBe(true);
    expect(edits).toEqual([{ field: 'style', value: 'stroke=#112233;opacity=50' }]);
    const frame = ['fill', 'stroke', 'strokeWidth', 'lineStyle'];
    const text = ['fontColor', 'fontSize', 'textStyle'];
    expect(await keys(NOTE)).toEqual([...frame, 'opacity', ...text, 'align', 'verticalAlign']);
    expect(await keys({ kind: 'text', text: 'T' })).toEqual([
      ...frame,
      'rounded',
      'opacity',
      ...text,
      'align',
      'verticalAlign',
    ]);
    expect(await keys({ kind: 'box', around: ['a'] })).toEqual([
      ...frame,
      'rounded',
      'opacity',
      ...text,
    ]);
    expect(await keys({ kind: 'legend' })).toEqual([...frame, 'rounded', 'opacity', ...text]);
    expect(
      await keys({ kind: 'arrow', from: { id: 'n', decoration: true }, to: { id: 'a' } }),
    ).toEqual(['stroke', 'strokeWidth', 'lineStyle', 'opacity', 'startArrow', 'endArrow']);
    expect(field(el, 'text')).toBeNull();
    expect(field(el, 'place')).toBeNull();
  });
});
