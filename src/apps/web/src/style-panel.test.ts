// @vitest-environment happy-dom
import { afterEach, describe, expect, it } from 'vitest';
import type { DocumentFields } from './style-fields';
import { layoutSummary, type StylePanel } from './style-panel';
import './style-panel';

const FIELDS: DocumentFields = {
  title: '',
  description: '',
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

  it("edits the model's title on a line and its description in an area", async () => {
    const { el, updates } = await panel({ ...FIELDS, title: 'Shop', description: 'One\nTwo' });
    const title = field(el, 'title') as HTMLInputElement;
    const description = field(el, 'description') as HTMLTextAreaElement;
    expect(title.tagName).toBe('INPUT');
    expect(title.value).toBe('Shop');
    expect(description.tagName).toBe('TEXTAREA');
    expect(description.value).toBe('One\nTwo');
    expect(el.querySelector('details')!.textContent).toContain('Title');
    description.value = 'One\nTwo\nThree';
    description.dispatchEvent(new Event('change', { bubbles: true }));
    expect(updates).toEqual([{ ...FIELDS, title: 'Shop', description: 'One\nTwo\nThree' }]);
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

  it('keeps diagram appearance inline and view management in Diagram', async () => {
    const { el } = await panel();
    el.diagram = 'Checkout';
    el.backdrop = 'Dark';
    await el.updateComplete;
    expect([...el.querySelectorAll('.panel-section > summary')].map((s) => s.textContent)).toEqual([
      'General',
      'Appearance',
      'Styles',
      'Advanced',
    ]);
    expect(el.querySelector('.subject')!.textContent).toContain('Checkout');
    expect(el.querySelector('[data-view-name]')).toBeNull();
    expect(el.querySelector<HTMLSelectElement>('[name=backdrop]')!.value).toBe('Dark');
    expect(el.querySelector('[data-action=export]')).not.toBeNull();
    expect(el.querySelector('[data-action=rename-diagram]')).not.toBeNull();
  });
});

describe('layoutSummary', () => {
  it('names the layout, and the direction of a layered one', () => {
    expect(layoutSummary({ id: 'v', layout: 'layered', direction: 'down' })).toBe(
      'Layered, top to bottom',
    );
    expect(layoutSummary({ id: 'v', layout: 'fixed', direction: 'down' })).toBe('Fixed');
    expect(layoutSummary({ id: 'v', layout: '', direction: 'down' })).toBe('Automatic');
  });
});
