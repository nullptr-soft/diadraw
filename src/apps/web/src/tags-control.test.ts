// @vitest-environment happy-dom
import { afterEach, describe, expect, it } from 'vitest';
import type { TagsControl } from './tags-control';
import './tags-control';

async function tags(value: string): Promise<{ el: TagsControl; changes: string[] }> {
  const el = document.createElement('dd-tags') as TagsControl;
  const changes: string[] = [];
  el.addEventListener('change', () => changes.push(el.value));
  document.body.append(el);
  el.value = value;
  await el.updateComplete;
  return { el, changes };
}

const chips = (el: TagsControl) =>
  [...el.querySelectorAll('.dd-chip')].map((c) =>
    [...c.childNodes]
      .filter((n) => n.nodeType === Node.TEXT_NODE)
      .map((n) => n.textContent)
      .join(''),
  );

const key = (target: Element, k: string) =>
  target.dispatchEvent(new KeyboardEvent('keydown', { key: k, bubbles: true, cancelable: true }));

afterEach(() => document.body.replaceChildren());

describe('<dd-tags>', () => {
  it('shows the value as chips, escaped', async () => {
    const { el, changes } = await tags('external, <b>legacy</b>');
    expect(chips(el)).toEqual(['external', '<b>legacy</b>']);
    expect(el.querySelector('b')).toBeNull();
    expect(changes).toEqual([]);
  });

  it('adds what is typed on Enter, without repeats', async () => {
    const { el, changes } = await tags('external');
    const input = el.querySelector('input')!;
    input.value = 'legacy, external';
    key(input, 'Enter');
    await el.updateComplete;
    expect(changes).toEqual(['external, legacy']);
    expect(chips(el)).toEqual(['external', 'legacy']);
    expect(input.value).toBe('');
  });

  it('removes a chip from its button and the last one on Backspace', async () => {
    const { el, changes } = await tags('a, b, c');
    el.querySelector<HTMLButtonElement>('[aria-label="Remove b"]')!.click();
    await el.updateComplete;
    key(el.querySelector('input')!, 'Backspace');
    await el.updateComplete;
    expect(changes).toEqual(['a, c', 'a']);
    expect(chips(el)).toEqual(['a']);
  });

  it('suggests what it is given, and keeps its own input events inside', async () => {
    const { el } = await tags('');
    let heard = 0;
    document.body.addEventListener('input', () => heard++);
    el.suggestions = ['external', 'legacy'];
    await el.updateComplete;
    const list = el.querySelector('datalist')!;
    expect(el.querySelector('input')!.getAttribute('list')).toBe(list.id);
    expect([...list.querySelectorAll('option')].map((o) => o.value)).toEqual([
      'external',
      'legacy',
    ]);
    el.querySelector('input')!.dispatchEvent(new Event('input', { bubbles: true }));
    expect(heard).toBe(0);
  });

  it('does not fire when the value is set', async () => {
    const { el, changes } = await tags('a');
    el.value = 'b';
    await el.updateComplete;
    expect(chips(el)).toEqual(['b']);
    expect(changes).toEqual([]);
  });
});
