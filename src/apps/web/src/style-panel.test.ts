// @vitest-environment happy-dom
import { afterEach, describe, expect, it } from 'vitest';
import type { DocumentFields } from './style-fields';
import type { StylePanel } from './style-panel';
import './style-panel';

const FIELDS: DocumentFields = {
  theme: '',
  viewTheme: '',
  viewNotation: '',
  styles: 'container: fill=#438dd5',
  declared: '',
  extends: '',
  themeKeys: '',
  themeRules: '',
};

async function panel(fields: DocumentFields = FIELDS) {
  const el = document.createElement('dd-style-panel') as StylePanel;
  const updates: DocumentFields[] = [];
  el.addEventListener('dd-document-update', (e) =>
    updates.push((e as CustomEvent<{ fields: DocumentFields }>).detail.fields),
  );
  document.body.append(el);
  el.fields = fields;
  await el.updateComplete;
  return { el, updates };
}

const field = (el: Element, key: string) =>
  el.querySelector<HTMLElement & { value: string }>(`[data-field="${key}"]`)!;

afterEach(() => document.body.replaceChildren());

describe('<dd-style-panel>', () => {
  it('hides without fields, and shows the declared theme only when there is one', async () => {
    const { el } = await panel();
    expect(el.hidden).toBe(false);
    const declared = () => [...el.querySelectorAll<HTMLElement>('[data-declared]')];
    expect(declared().every((e) => e.hidden)).toBe(true);
    el.fields = { ...FIELDS, declared: 'mine', themeKeys: 'background=#ffffff' };
    await el.updateComplete;
    expect(declared().every((e) => !e.hidden)).toBe(true);
    expect(el.querySelector('.theme-title')!.textContent).toBe('Theme mine');
    expect(field(el, 'themeKeys').value).toBe('background=#ffffff');
    el.fields = undefined;
    expect(el.hidden).toBe(true);
  });

  it('fires the fields as typed when one is committed', async () => {
    const { el, updates } = await panel();
    const theme = field(el, 'theme') as HTMLInputElement;
    theme.value = 'dark';
    theme.dispatchEvent(new Event('change', { bubbles: true }));
    expect(updates).toEqual([{ ...FIELDS, theme: 'dark' }]);
  });

  it('suggests the built-in and the document themes, and passes the selectors on', async () => {
    const { el } = await panel();
    el.themes = ['corporate'];
    el.selectors = ['container'];
    await el.updateComplete;
    const themes = [...el.querySelectorAll('#dd-themes option')].map((o) =>
      o.getAttribute('value'),
    );
    expect(themes).toContain('dark');
    expect(themes).toContain('corporate');
    expect(
      el.querySelector<HTMLElement & { selectors: string[] }>('dd-style-blocks')!.selectors,
    ).toEqual(['container']);
  });
});
