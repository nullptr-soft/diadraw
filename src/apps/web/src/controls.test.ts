// @vitest-environment happy-dom
import { afterEach, describe, expect, it } from 'vitest';
import type { ColorControl, StyleBlocksControl, StyleEditor, ThemeKeysControl } from './controls';
import './controls';
import { setNamedColors } from './field-editors';

async function make<T extends HTMLElement & { value: string; updateComplete: Promise<boolean> }>(
  tag: string,
  value: string,
  attributes: Record<string, string> = {},
): Promise<{ el: T; changes: string[] }> {
  const el = document.createElement(tag) as T;
  for (const [k, v] of Object.entries(attributes)) {
    el.setAttribute(k, v);
  }
  const changes: string[] = [];
  el.addEventListener('change', (e) => {
    if (e.target === el) {
      changes.push(el.value);
    }
  });
  document.body.append(el);
  el.value = value;
  await el.updateComplete;
  return { el, changes };
}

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

// A few of the core's named colours (DiaDraw.namedColors), as the app gives them at start.
setNamedColors({ aliceblue: '#f0f8ff', forestgreen: '#228b22' });

// happy-dom has no popovers: closing one does nothing here.
for (const name of ['showPopover', 'hidePopover', 'togglePopover'] as const) {
  (HTMLElement.prototype as unknown as Record<string, () => void>)[name] ??= () => {};
}

describe('<dd-color>', () => {
  it('shows the colour, and clears it to the default', async () => {
    const { el, changes } = await make<ColorControl>('dd-color', '#438dd5', {
      'aria-label': 'Fill',
    });
    const well = el.querySelector<HTMLElement>('.dd-well')!;
    expect(well.style.getPropertyValue('--swatch')).toBe('#438dd5');
    expect(well.getAttribute('aria-label')).toBe('Fill: #438dd5');
    expect(el.hasAttribute('data-unset')).toBe(false);
    el.querySelector<HTMLButtonElement>('.dd-clear')!.click();
    await el.updateComplete;
    expect(changes).toEqual(['']);
    expect(el.hasAttribute('data-unset')).toBe(true);
    expect(el.querySelector<HTMLButtonElement>('.dd-clear')!.hidden).toBe(true);
    expect(el.querySelector<HTMLButtonElement>('.dd-default')!.disabled).toBe(true);
  });

  it('picks a custom colour in the pop-up, and keeps its events inside', async () => {
    const { el, changes } = await make<ColorControl>('dd-color', '#ff0000');
    let heard = 0;
    document.body.addEventListener('input', () => heard++);
    el.querySelector<HTMLButtonElement>('.dd-custom')!.click();
    await el.updateComplete;
    // The swatches give way to the picker, at the colour; no browser picker is involved.
    expect(el.querySelector('.dd-swatch')).toBeNull();
    expect(el.querySelector('input[type="color"]')).toBeNull();
    const hex = el.querySelector<HTMLInputElement>('.dd-hex')!;
    expect(hex.value).toBe('#ff0000');
    // The hue slider turns it, the square darkens it, and Use writes it.
    type(el.querySelector<HTMLInputElement>('.dd-hue')!, '120');
    await el.updateComplete;
    expect(hex.value).toBe('#00ff00');
    const square = el.querySelector<HTMLElement>('.dd-sv')!;
    for (let k = 0; k < 50; k++) {
      key(square, 'ArrowDown');
    }
    await el.updateComplete;
    expect(square.getAttribute('aria-valuetext')).toBe('Saturation 100%, brightness 50%');
    expect(changes).toEqual([]);
    el.querySelector<HTMLButtonElement>('.dd-use')!.click();
    expect(changes).toEqual(['#008000']);
    expect(heard).toBe(0);
  });

  it('takes a typed hex colour on Enter, and goes back to the swatches without writing', async () => {
    const { el, changes } = await make<ColorControl>('dd-color', '');
    el.querySelector<HTMLButtonElement>('.dd-custom')!.click();
    await el.updateComplete;
    el.querySelector<HTMLButtonElement>('.dd-back')!.click();
    await el.updateComplete;
    expect(el.querySelector('.dd-swatch')).not.toBeNull();
    el.querySelector<HTMLButtonElement>('.dd-custom')!.click();
    await el.updateComplete;
    const hex = el.querySelector<HTMLInputElement>('.dd-hex')!;
    type(hex, 'not a colour');
    await el.updateComplete;
    expect(hex.value).toBe('#ffffff');
    hex.value = '3a7';
    key(hex, 'Enter');
    expect(changes).toEqual(['#33aa77']);
  });
});

describe('<dd-color> with a colour name', () => {
  it('shows a named colour in its colour, under its name', async () => {
    const { el } = await make<ColorControl>('dd-color', 'forestgreen', { 'aria-label': 'Fill' });
    const well = el.querySelector<HTMLElement>('.dd-well')!;
    expect(well.style.getPropertyValue('--swatch')).toBe('#228b22');
    expect(well.getAttribute('aria-label')).toBe('Fill: forestgreen');
  });

  it('keeps the name in the custom picker until the colour is moved', async () => {
    const { el, changes } = await make<ColorControl>('dd-color', 'AliceBlue');
    el.querySelector<HTMLButtonElement>('.dd-custom')!.click();
    await el.updateComplete;
    const hex = el.querySelector<HTMLInputElement>('.dd-hex')!;
    expect(hex.value).toBe('AliceBlue');
    type(el.querySelector<HTMLInputElement>('.dd-hue')!, '0');
    await el.updateComplete;
    expect(hex.value).toMatch(/^#[0-9a-f]{6}$/);
    el.querySelector<HTMLButtonElement>('.dd-use')!.click();
    expect(changes).toEqual([hex.value]);
  });

  it('takes a typed colour name on Enter', async () => {
    const { el, changes } = await make<ColorControl>('dd-color', '');
    el.querySelector<HTMLButtonElement>('.dd-custom')!.click();
    await el.updateComplete;
    const hex = el.querySelector<HTMLInputElement>('.dd-hex')!;
    hex.value = ' ForestGreen ';
    key(hex, 'Enter');
    expect(changes).toEqual(['forestgreen']);
  });
});

describe('<dd-style-editor>', () => {
  const field = (el: Element, k: string) =>
    el.querySelector<HTMLInputElement>(`[data-key="${k}"]`)!;

  it("shows a style's keys in their controls and the rest under Other", async () => {
    const { el } = await make<StyleEditor>(
      'dd-style-editor',
      'fill=#438dd5;strokeWidth=2;rounded=1;fontStyle=1;shadow=1',
    );
    expect(field(el, 'fill').value).toBe('#438dd5');
    expect(field(el, 'strokeWidth').value).toBe('2');
    expect(field(el, 'rounded').checked).toBe(true);
    expect(
      [...field(el, 'fontStyle').querySelectorAll('button')].map((b) =>
        b.getAttribute('aria-pressed'),
      ),
    ).toEqual(['true', 'false', 'false']);
    expect(el.querySelector<HTMLInputElement>('.dd-other')!.value).toBe('shadow=1');
  });

  it('writes one key per control and leaves the rest', async () => {
    const { el, changes } = await make<StyleEditor>('dd-style-editor', 'fill=#438dd5');
    type(field(el, 'strokeWidth'), '3');
    const rounded = field(el, 'rounded');
    rounded.checked = true;
    rounded.dispatchEvent(new Event('change', { bubbles: true }));
    await el.updateComplete;
    field(el, 'fontStyle').querySelector<HTMLButtonElement>('[aria-label="Italic"]')!.click();
    await el.updateComplete;
    type(el.querySelector<HTMLInputElement>('.dd-other')!, 'shadow=1');
    expect(changes).toEqual([
      'fill=#438dd5;strokeWidth=3',
      'fill=#438dd5;strokeWidth=3;rounded=1',
      'fill=#438dd5;strokeWidth=3;rounded=1;fontStyle=2',
      'fill=#438dd5;strokeWidth=3;rounded=1;fontStyle=2;shadow=1',
    ]);
  });

  it('puts a field back on Escape without writing it', async () => {
    const { el, changes } = await make<StyleEditor>('dd-style-editor', 'strokeWidth=2');
    const width = field(el, 'strokeWidth');
    // As a browser does: leaving a changed field fires its change.
    width.addEventListener('blur', () =>
      width.dispatchEvent(new Event('change', { bubbles: true })),
    );
    width.focus();
    type(width, '9', false);
    key(width, 'Escape');
    await el.updateComplete;
    expect(changes).toEqual([]);
    expect(width.value).toBe('2');
  });

  it('hints the size drawn in an empty number field, and its arrows step from it', async () => {
    const { el } = await make<StyleEditor>('dd-style-editor', '');
    el.inherited = { fontSize: '13', strokeWidth: '1.5' };
    await el.updateComplete;
    const size = field(el, 'fontSize');
    expect(size.placeholder).toBe('13');
    expect(field(el, 'strokeWidth').placeholder).toBe('1.5');
    // Typing a letter leaves the field as it was; an arrow starts from the size drawn.
    key(size, 'a');
    expect(size.value).toBe('');
    key(size, 'ArrowUp');
    expect(size.value).toBe('13');
    // A field with a value steps from it, as a browser does.
    size.value = '20';
    key(size, 'ArrowDown');
    expect(size.value).toBe('20');
  });

  it("keeps a value the pop-up doesn't list as an extra entry", async () => {
    const { el } = await make<StyleEditor>('dd-style-editor', '');
    // Line style stands for two keys; the others are one key each.
    const k = [...el.querySelectorAll('select')].find((s) => s.dataset.key !== 'lineStyle')!.dataset
      .key!;
    el.value = `${k}=madeUp`;
    await el.updateComplete;
    const extra = el.querySelector<HTMLOptionElement>(`[data-key="${k}"] option[value="madeUp"]`);
    expect(extra?.hasAttribute('selected')).toBe(true);
    el.value = '';
    await el.updateComplete;
    expect(el.querySelector(`[data-key="${k}"] option[value="madeUp"]`)).toBeNull();
  });

  it('hides the body keys off a shape without a body', async () => {
    const { el } = await make<StyleEditor>('dd-style-editor', 'fill=#ffffff');
    const bodyOnly = () => [...el.querySelectorAll<HTMLElement>('[data-body-only]')];
    expect(bodyOnly().length).toBe(2); // its caption and its control
    expect(bodyOnly().some((e) => e.hidden)).toBe(false);
    el.showBodyKeys(false);
    await el.updateComplete;
    expect(bodyOnly().every((e) => e.hidden)).toBe(true);
    // The section it is in stays.
    expect(el.querySelector<HTMLElement>('.dd-section')!.hidden).toBe(false);
  });

  it('hides the port keys off a port, and clears the style', async () => {
    const { el, changes } = await make<StyleEditor>('dd-style-editor', 'fill=#ffffff');
    const portOnly = () => [...el.querySelectorAll<HTMLElement>('[data-port-only]')];
    expect(portOnly().length).toBeGreaterThan(0);
    el.showPortKeys(false);
    await el.updateComplete;
    expect(portOnly().every((e) => e.hidden)).toBe(true);
    el.querySelector<HTMLButtonElement>('.dd-clear-style')!.click();
    await el.updateComplete;
    expect(changes).toEqual(['']);
    expect(el.querySelector<HTMLButtonElement>('.dd-clear-style')!.disabled).toBe(true);
  });
});

describe('<dd-style-blocks>', () => {
  const selectors = (el: Element) =>
    [...el.querySelectorAll<HTMLInputElement>('.dd-selector')].map((i) => i.value);

  it('shows the blocks, with their style as a summary until opened', async () => {
    const { el } = await make<StyleBlocksControl>(
      'dd-style-blocks',
      'container: fill=#438dd5\nrelationship: stroke=#555555',
    );
    expect(selectors(el)).toEqual(['container', 'relationship']);
    expect([...el.querySelectorAll('.dd-block-summary')].map((s) => s.textContent)).toEqual([
      'fill=#438dd5',
      'stroke=#555555',
    ]);
    el.querySelectorAll<HTMLButtonElement>('.dd-toggle')[1]!.click();
    await el.updateComplete;
    const editor = el.querySelector<StyleEditor>('dd-style-editor')!;
    expect(editor.getAttribute('target')).toBe('relationships');
    expect(editor.value).toBe('stroke=#555555');
  });

  it("writes a block's selector and its style", async () => {
    const { el, changes } = await make<StyleBlocksControl>(
      'dd-style-blocks',
      'container: fill=#fff',
    );
    type(el.querySelector<HTMLInputElement>('.dd-selector')!, 'component');
    el.querySelector<HTMLButtonElement>('.dd-toggle')!.click();
    await el.updateComplete;
    const editor = el.querySelector<StyleEditor>('dd-style-editor')!;
    await editor.updateComplete;
    type(editor.querySelector<HTMLInputElement>('[data-key="strokeWidth"]')!, '2');
    expect(changes).toEqual(['component: fill=#fff', 'component: fill=#fff;strokeWidth=2']);
  });

  it('keeps a block just added while the value is its own, and removes a block', async () => {
    const { el, changes } = await make<StyleBlocksControl>(
      'dd-style-blocks',
      'container: fill=#fff',
    );
    el.querySelector<HTMLButtonElement>('.dd-add-block')!.click();
    await el.updateComplete;
    (document.activeElement as HTMLElement | null)?.blur();
    el.value = 'container: fill=#fff';
    await el.updateComplete;
    expect(selectors(el)).toEqual(['container', '']);
    el.querySelector<HTMLButtonElement>('.dd-remove')!.click();
    await el.updateComplete;
    expect(selectors(el)).toEqual(['']);
    expect(changes).toEqual(['']);
    // Text from elsewhere (an undo) replaces a block being added.
    el.value = 'node: fill=#000';
    await el.updateComplete;
    expect(selectors(el)).toEqual(['node']);
  });

  it('writes a block just added once it has a selector and a key, not before', async () => {
    const { el, changes } = await make<StyleBlocksControl>(
      'dd-style-blocks',
      'container: fill=#fff',
    );
    el.querySelector<HTMLButtonElement>('.dd-add-block')!.click();
    await el.updateComplete;
    type(el.querySelectorAll<HTMLInputElement>('.dd-selector')[1]!, 'relationship');
    await el.updateComplete;
    expect(changes).toEqual([]);
    // Another block's change leaves it in place, still unwritten.
    type(el.querySelectorAll<HTMLInputElement>('.dd-selector')[0]!, 'component');
    el.value = 'component: fill=#fff';
    await el.updateComplete;
    expect(selectors(el)).toEqual(['component', 'relationship']);
    const editor = el.querySelector<StyleEditor>('dd-style-editor')!;
    await editor.updateComplete;
    type(editor.querySelector<HTMLInputElement>('[data-key="strokeWidth"]')!, '2');
    expect(changes).toEqual([
      'component: fill=#fff',
      'component: fill=#fff\nrelationship: strokeWidth=2',
    ]);
  });

  it('suggests the selectors it is given', async () => {
    const { el } = await make<StyleBlocksControl>('dd-style-blocks', '');
    el.selectors = ['container', 'relationship'];
    await el.updateComplete;
    expect([...el.querySelectorAll('datalist option')].map((o) => o.getAttribute('value'))).toEqual(
      ['container', 'relationship'],
    );
  });
});

describe('<dd-theme-keys>', () => {
  it('shows the keys, writes one, removes an emptied one and keeps unknown ones', async () => {
    const { el, changes } = await make<ThemeKeysControl>(
      'dd-theme-keys',
      'background=#ffffff\nfontFamily=Inter\ncustom=1',
    );
    const field = (k: string) => el.querySelector<HTMLInputElement>(`[data-key="${k}"]`)!;
    expect(field('background').value).toBe('#ffffff');
    expect(field('fontFamily').value).toBe('Inter');
    type(field('fontSize'), '14');
    type(field('fontFamily'), '');
    expect(changes).toEqual([
      'background=#ffffff\nfontFamily=Inter\ncustom=1\nfontSize=14',
      'background=#ffffff\ncustom=1\nfontSize=14',
    ]);
  });
});
