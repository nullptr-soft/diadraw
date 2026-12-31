// @vitest-environment happy-dom
import type { StepEdit, StepRow } from '@diadraw/wasm';
import { afterEach, describe, expect, it } from 'vitest';
import type { StepsPanel } from './steps-panel';
import './steps-panel';

const row = (text: string, i: number, n: number): StepRow => ({
  kind: 'step',
  depth: 0,
  text,
  canMoveUp: i > 0,
  canMoveDown: i < n - 1,
});

/** A panel over a list of steps that `editor` edits as Session.editSteps would. */
async function panel(texts: string[]) {
  const el = document.createElement('dd-steps') as StepsPanel;
  const edits: [StepEdit, number | undefined, string][] = [];
  const show = () => (el.rows = texts.map((t, i) => row(t, i, texts.length)));
  el.editor = (edit, at, text) => {
    edits.push([edit, at, text]);
    if (text.includes('bad')) {
      return 'That is not a step';
    }
    if (edit === 'replace') {
      texts[at!] = text;
    }
    if (edit === 'insert') {
      texts.splice(at === undefined ? texts.length : at + 1, 0, text);
    }
    if (edit === 'remove') {
      texts.splice(at!, 1);
    }
    if (edit === 'moveDown') {
      [texts[at! + 1], texts[at!]] = [texts[at!]!, texts[at! + 1]!];
    }
    show();
    return undefined;
  };
  document.body.append(el);
  el.templates = [{ label: 'Note', text: 'note "n"' }];
  show();
  await el.updateComplete;
  return { el, edits, texts };
}

const inputs = (el: Element) => [...el.querySelectorAll<HTMLInputElement>('.steps-list input')];
const button = (el: Element, name: string) =>
  el.querySelector<HTMLButtonElement>(`[data-steps="${name}"]`)!;

afterEach(() => document.body.replaceChildren());

describe('<dd-steps>', () => {
  it('shows the rows, and hides without any', async () => {
    const { el } = await panel(['a -> b', 'b -> c']);
    expect(el.hidden).toBe(false);
    expect(inputs(el).map((i) => i.value)).toEqual(['a -> b', 'b -> c']);
    el.rows = undefined;
    expect(el.hidden).toBe(true);
  });

  it('enables the buttons that work with the selected row', async () => {
    const { el } = await panel(['a -> b', 'b -> c']);
    expect(
      [button(el, 'up'), button(el, 'down'), button(el, 'remove')].map((b) => b.disabled),
    ).toEqual([true, true, true]);
    el.selected = 0;
    await el.updateComplete;
    expect(
      [button(el, 'up'), button(el, 'down'), button(el, 'remove')].map((b) => b.disabled),
    ).toEqual([true, false, false]);
    expect(el.querySelector('li.selected input')).toBe(inputs(el)[0]);
  });

  it('moves, adds and removes through the editor', async () => {
    const { el, edits, texts } = await panel(['a -> b', 'b -> c']);
    el.selected = 0;
    await el.updateComplete;
    button(el, 'down').click();
    const add = el.querySelector<HTMLSelectElement>('[data-steps="add"]')!;
    add.value = '0';
    add.dispatchEvent(new Event('change'));
    expect(add.value).toBe('');
    expect(edits).toEqual([
      ['moveDown', 0, ''],
      ['insert', 0, 'note "n"'],
    ]);
    expect(texts).toEqual(['b -> c', 'note "n"', 'a -> b']);
  });

  it('keeps a refused row as typed, marked, until Escape', async () => {
    const { el } = await panel(['a -> b']);
    const input = inputs(el)[0]!;
    input.value = 'bad';
    input.dispatchEvent(new Event('change'));
    await el.updateComplete;
    expect(input.value).toBe('bad');
    expect(input.getAttribute('aria-invalid')).toBe('true');
    expect(el.querySelector<HTMLElement>('.steps-error')!.hidden).toBe(false);
    input.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape' }));
    await el.updateComplete;
    expect(input.value).toBe('a -> b');
    expect(input.getAttribute('aria-invalid')).toBe('false');
    expect(el.querySelector<HTMLElement>('.steps-error')!.hidden).toBe(true);
  });

  it('asks for the title typed, and shows the one the scenario has', async () => {
    const { el } = await panel(['a -> b']);
    const field = () => el.querySelector<HTMLTextAreaElement>('#scenario-title');
    expect(field()).toBeNull();
    const asked: unknown[] = [];
    el.addEventListener('dd-scenario-title', (e) => asked.push((e as CustomEvent).detail));
    el.scenario = { id: 'shop.login', name: 'Log in' };
    await el.updateComplete;
    expect(field()!.value).toBe('Log in');
    const type = async (text: string) => {
      field()!.value = text;
      field()!.dispatchEvent(new Event('change', { bubbles: true }));
      await el.updateComplete;
    };
    await type(' Log in ');
    expect(asked).toEqual([]);
    await type('Sign in');
    await type('');
    expect(asked).toEqual([
      { id: 'shop.login', title: 'Sign in' },
      { id: 'shop.login', title: '' },
    ]);
    // What was sent shows until the owner answers; it wrote neither.
    expect(field()!.value).toBe('');
    el.scenario = { id: 'shop.login', name: 'Log in' };
    await el.updateComplete;
    expect(field()!.value).toBe('Log in');
    field()!.focus();
    field()!.value = 'Nope';
    field()!.dispatchEvent(new Event('input', { bubbles: true }));
    // The panel is drawn again meanwhile.
    el.selected = 0;
    await el.updateComplete;
    expect(field()!.value).toBe('Nope');
    field()!.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape', bubbles: true }));
    expect(field()!.value).toBe('Log in');
    expect(asked).toHaveLength(2);
    // Typed over and put back, which changes nothing: the title written elsewhere shows.
    field()!.focus();
    field()!.dispatchEvent(new Event('input', { bubbles: true }));
    field()!.blur();
    el.scenario = { id: 'shop.login', name: 'Elsewhere' };
    await el.updateComplete;
    expect(field()!.value).toBe('Elsewhere');
    expect(field()!.readOnly).toBe(false);
    el.scenario = { id: 'shop.login', name: 'Elsewhere', importedFrom: 'shop.draw' };
    await el.updateComplete;
    expect(field()!.readOnly).toBe(true);
  });
});
