// @vitest-environment happy-dom
import { afterEach, describe, expect, it } from 'vitest';
import type { SelectorsControl } from './selectors-control';
import './selectors-control';

const SUGGESTIONS = [
  { value: 'container', label: 'Every one', group: 'Kinds' },
  { value: 'tag "old"', label: 'Every one', group: 'Tags' },
  { value: 'shop.web', label: 'Web <app>', group: 'Elements' },
];

/** The control, and what it asks for; `take` is what the app makes of that, or it refuses. */
async function control(value: string, take: (asked: string) => string | undefined = (v) => v) {
  const el = document.createElement('dd-selectors') as SelectorsControl;
  const asked: string[] = [];
  el.addEventListener('change', () => {
    asked.push(el.value);
    const now = take(el.value);
    if (now !== undefined) {
      queueMicrotask(() => {
        el.value = now;
      });
    }
  });
  document.body.append(el);
  el.suggestions = SUGGESTIONS;
  el.value = value;
  await el.updateComplete;
  const input = el.querySelector('input')!;
  const type = async (text: string, end: 'Enter' | 'leave' = 'Enter') => {
    input.value = text;
    input.dispatchEvent(new InputEvent('input', { inputType: 'insertText', bubbles: true }));
    if (end === 'Enter') {
      key(input, 'Enter');
    } else {
      input.dispatchEvent(new Event('change', { bubbles: true }));
    }
    await Promise.resolve();
    await el.updateComplete;
  };
  return { el, asked, input, type };
}

const chips = (el: Element) =>
  [...el.querySelectorAll('.dd-chip')].map((c) => c.textContent!.replace('×', '').trim());

const key = (target: Element, k: string) =>
  target.dispatchEvent(new KeyboardEvent('keydown', { key: k, bubbles: true, cancelable: true }));

afterEach(() => document.body.replaceChildren());

describe('<dd-selectors>', () => {
  it('shows a chip a line, with the name of an element', async () => {
    const { el, asked } = await control('shop.web\ntag "a, b"');
    expect(chips(el)).toEqual(['shop.web', 'tag "a, b"']);
    expect(el.querySelector('.dd-chip')!.getAttribute('title')).toBe('Web <app>');
    expect(asked).toEqual([]);
  });

  it('adds what is typed on Enter or when the field is left, and empties the field', async () => {
    const { el, asked, input, type } = await control('shop.web');
    await type('container');
    expect(asked).toEqual(['shop.web\ncontainer']);
    expect(chips(el)).toEqual(['shop.web', 'container']);
    expect(input.value).toBe('');
    await type('tag "old"', 'leave');
    expect(chips(el)).toEqual(['shop.web', 'container', 'tag "old"']);
    // One that is there already changes nothing.
    await type('container');
    expect(asked).toHaveLength(2);
    expect(input.value).toBe('');
  });

  it('keeps what the app refuses in the field, and does not ask twice', async () => {
    const { el, asked, input, type } = await control('shop.web', () => undefined);
    await type('ghost');
    expect(input.value).toBe('ghost');
    expect(chips(el)).toEqual(['shop.web']);
    expect(el.value).toBe('shop.web');
    input.dispatchEvent(new Event('change', { bubbles: true }));
    expect(asked).toEqual(['shop.web\nghost']);
    key(input, 'Enter');
    expect(asked).toHaveLength(2);
    key(input, 'Escape');
    expect(input.value).toBe('');
    // Typed again it is asked for again: the diagram may have it by now.
    await type('ghost', 'leave');
    expect(asked).toHaveLength(3);
  });

  it('removes a chip from its button, and the last one on Backspace', async () => {
    const { el, asked, input } = await control('a\nb\nc');
    el.querySelector<HTMLButtonElement>('[aria-label="Remove b"]')!.click();
    await Promise.resolve();
    await el.updateComplete;
    expect(chips(el)).toEqual(['a', 'c']);
    key(input, 'Backspace');
    expect(asked).toEqual(['a\nc', 'a']);
  });

  it('asks for nothing on Backspace when nothing is listed', async () => {
    const { asked, input } = await control('');
    key(input, 'Backspace');
    expect(asked).toEqual([]);
  });

  it('suggests what is not listed yet, only while the field is used', async () => {
    const { el, asked, input } = await control('container');
    const offered = () => [...el.querySelectorAll('option')].map((o) => o.getAttribute('value'));
    expect(offered()).toEqual([]);
    input.dispatchEvent(new Event('focusin', { bubbles: true }));
    await el.updateComplete;
    expect(offered()).toEqual(['tag "old"', 'shop.web']);
    input.value = 'shop.web';
    input.dispatchEvent(
      new InputEvent('input', { inputType: 'insertReplacementText', bubbles: true }),
    );
    expect(asked).toEqual(['container\nshop.web']);
    input.dispatchEvent(new Event('focusout', { bubbles: true }));
    await el.updateComplete;
    expect(offered()).toEqual([]);
  });

  it('empties the field when another value comes', async () => {
    const { el, input } = await control('a');
    input.value = 'half';
    el.value = 'a';
    expect(input.value).toBe('half');
    el.value = 'b';
    expect(input.value).toBe('');
  });
});
