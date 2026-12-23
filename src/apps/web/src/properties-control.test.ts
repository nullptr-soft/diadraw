// @vitest-environment happy-dom
import { afterEach, describe, expect, it } from 'vitest';
import type { PropertiesControl } from './properties-control';
import './properties-control';

async function props(value: string): Promise<{ el: PropertiesControl; changes: string[] }> {
  const el = document.createElement('dd-props') as PropertiesControl;
  const changes: string[] = [];
  el.addEventListener('change', () => changes.push(el.value));
  document.body.append(el);
  el.value = value;
  await el.updateComplete;
  return { el, changes };
}

const rows = (el: PropertiesControl) =>
  [...el.querySelectorAll('.dd-row')].map((r) =>
    [...r.querySelectorAll('input')].map((i) => i.value),
  );

/** Types `text` into `input` as the person would: an input event, then a change. */
function type(input: HTMLInputElement, text: string, leave = true): void {
  input.value = text;
  input.dispatchEvent(new Event('input', { bubbles: true }));
  if (leave) {
    input.dispatchEvent(new Event('change', { bubbles: true }));
  }
}

const key = (target: Element, k: string) =>
  target.dispatchEvent(new KeyboardEvent('keydown', { key: k, bubbles: true, cancelable: true }));

afterEach(() => document.body.replaceChildren());

describe('<dd-props>', () => {
  it('shows the value as rows, and does not fire when it is set', async () => {
    const { el, changes } = await props('owner=team a\nsla="<99.9%>"');
    expect(rows(el)).toEqual([
      ['owner', 'team a'],
      ['sla', '"<99.9%>"'],
    ]);
    el.value = 'owner=team b';
    await el.updateComplete;
    expect(rows(el)).toEqual([['owner', 'team b']]);
    expect(changes).toEqual([]);
  });

  it('writes a cell when it is left', async () => {
    const { el, changes } = await props('owner=team a');
    type(el.querySelector('.dd-prop-value')!, 'team b');
    expect(changes).toEqual(['owner=team b']);
  });

  it('adds a row that counts once its key is typed', async () => {
    const { el, changes } = await props('owner=team a');
    el.querySelector<HTMLButtonElement>('.dd-add')!.click();
    await el.updateComplete;
    expect(rows(el)).toEqual([
      ['owner', 'team a'],
      ['', ''],
    ]);
    const [, added] = el.querySelectorAll('.dd-row');
    type(added!.querySelector('.dd-prop-value')!, 'gold');
    expect(changes).toEqual([]);
    type(added!.querySelector('.dd-prop-key')!, 'tier');
    expect(changes).toEqual(['owner=team a\ntier=gold']);
  });

  it('keeps its rows when the panel hands back what was just written', async () => {
    const { el, changes } = await props('owner=team a');
    el.querySelector<HTMLButtonElement>('.dd-add')!.click();
    await el.updateComplete;
    const added = el.querySelectorAll('.dd-row')[1]!;
    type(added.querySelector('.dd-prop-key')!, 'tier');
    // As Tab does: the change comes after the focus has left the cell.
    (document.activeElement as HTMLElement | null)?.blur();
    el.value = changes.at(-1)!;
    await el.updateComplete;
    expect(el.querySelectorAll('.dd-row')[1]).toBe(added);
    el.value = 'owner=team b';
    await el.updateComplete;
    expect(rows(el)).toEqual([['owner', 'team b']]);
  });

  it('removes a row from its button', async () => {
    const { el, changes } = await props('a=1\nb=2');
    el.querySelectorAll<HTMLButtonElement>('.dd-remove')[0]!.click();
    await el.updateComplete;
    expect(rows(el)).toEqual([['b', '2']]);
    expect(changes).toEqual(['b=2']);
  });

  it('writes on Enter and puts the table back on Escape', async () => {
    const { el, changes } = await props('a=1');
    const value = el.querySelector<HTMLInputElement>('.dd-prop-value')!;
    type(value, '2', false);
    key(value, 'Enter');
    expect(changes).toEqual(['a=2']);
    type(value, '3', false);
    key(value, 'Escape');
    await el.updateComplete;
    expect(rows(el)).toEqual([['a', '2']]);
    expect(changes).toEqual(['a=2']);
  });

  it('keeps its own input and change events inside', async () => {
    const { el } = await props('a=1');
    const heard: string[] = [];
    document.body.addEventListener('input', (e) =>
      heard.push(`input:${(e.target as Element).tagName}`),
    );
    document.body.addEventListener('change', (e) =>
      heard.push(`change:${(e.target as Element).tagName}`),
    );
    type(el.querySelector('.dd-prop-value')!, '2');
    expect(heard).toEqual(['change:DD-PROPS']);
  });
});
