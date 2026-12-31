// @vitest-environment happy-dom
import { afterEach, describe, expect, it } from 'vitest';
import type { DocumentFields } from './style-fields';
import type { StylePanel } from './style-panel';
import './style-panel';
import type { ViewContents } from './view-contents';
import type { ViewLayout } from './view-layout';

const FIELDS: DocumentFields = {
  title: '',
  description: '',
  theme: '',
  viewTheme: '',
  viewNotation: '',
  styles: 'container: fill=#438dd5',
  declared: '',
  themeName: '',
  declaredIn: '',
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

  it('renames and removes the declared theme, unless another file declares it', async () => {
    const mine = { ...FIELDS, declared: 'mine', themeName: 'mine', extends: 'dark' };
    const { el, updates } = await panel(mine);
    const removed: unknown[] = [];
    el.addEventListener('dd-theme-remove', (e) => removed.push((e as CustomEvent).detail));
    const name = field(el, 'themeName') as HTMLInputElement;
    const remove = el.querySelector<HTMLButtonElement>('[data-action="remove-theme"]')!;
    expect(remove.title).toBe('What uses it takes dark in its place');
    name.value = 'house';
    name.dispatchEvent(new Event('change', { bubbles: true }));
    expect(updates).toEqual([{ ...mine, themeName: 'house' }]);
    remove.click();
    expect(removed).toEqual([{ name: 'mine' }]);

    el.fields = { ...mine, declaredIn: '/w/house.draw' };
    await el.updateComplete;
    expect(name.readOnly).toBe(true);
    expect(name.title).toBe('Declared in house.draw: rename it there');
    expect(remove.disabled).toBe(true);
    expect(remove.title).toBe('Declared in house.draw: remove it there');
  });

  it('keeps file renaming and theme suggestions available in the browser', async () => {
    const { el } = await panel();
    expect(el.querySelector('[data-action="rename-diagram"]')).not.toBeNull();
    expect(field(el, 'theme').getAttribute('list')).toBe('dd-themes');
    expect(el.querySelector('#dd-themes option[value="forest"]')).not.toBeNull();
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
      'Kinds',
      'Imports',
      'Advanced',
    ]);
    expect(el.querySelector('.subject')!.textContent).toContain('Checkout');
    expect(el.querySelector('[data-view-name]')).toBeNull();
    expect(el.querySelector<HTMLSelectElement>('[name=backdrop]')!.value).toBe('Dark');
    expect(el.querySelector('[data-action=export]')).not.toBeNull();
    expect(el.querySelector('[data-action=rename-diagram]')).not.toBeNull();
  });
});

describe('the View section of <dd-style-panel>', () => {
  const LAYOUT: ViewLayout = {
    view: 'main',
    options: { algorithm: 'layered', direction: 'right' },
    scenario: false,
  };

  async function view(layout: Partial<ViewLayout> = {}) {
    const { el, updates } = await panel();
    const edits: { field: string; value: string }[] = [];
    el.addEventListener('dd-layout-update', (e) => edits.push((e as CustomEvent).detail));
    el.layout = { ...LAYOUT, ...layout };
    await el.updateComplete;
    return { el, updates, edits };
  }

  const part = (el: Element, name: string) =>
    el.querySelector<HTMLInputElement | HTMLSelectElement>(`[data-layout="${name}"]`);
  const choices = (el: Element) =>
    [...el.querySelectorAll<HTMLOptionElement>('[data-layout="algorithm"] option')].map(
      (o) => o.value,
    );

  function type(control: HTMLElement | null, value: string) {
    (control as HTMLInputElement).value = value;
    control!.dispatchEvent(new Event('change', { bubbles: true }));
  }

  it('comes first and open, and is there only while a view is shown', async () => {
    const { el } = await view();
    const first = el.querySelector<HTMLDetailsElement>('.panel-section')!;
    expect(first.querySelector('summary')!.textContent).toBe('View');
    expect(first.open).toBe(true);
    el.layout = undefined;
    await el.updateComplete;
    expect(el.querySelector('[data-section="document.view"]')).toBeNull();
  });

  it('shows the layout, and only the parts that layout reads', async () => {
    const { el } = await view();
    expect(part(el, 'algorithm')!.value).toBe('layered');
    expect(part(el, 'direction')!.value).toBe('right');
    expect(part(el, 'spacing')!.value).toBe('');
    el.layout = { ...LAYOUT, options: { algorithm: 'force', direction: 'down', spacing: 25 } };
    await el.updateComplete;
    expect(part(el, 'algorithm')!.value).toBe('force');
    expect(part(el, 'direction')).toBeNull();
    expect(part(el, 'spacing')!.value).toBe('25');
    el.layout = { ...LAYOUT, options: { algorithm: 'fixed', direction: 'down' } };
    await el.updateComplete;
    expect(part(el, 'direction')).toBeNull();
    expect(part(el, 'spacing')).toBeNull();
  });

  it("offers a sequence to a scenario's view, or where the text has it", async () => {
    const { el } = await view();
    expect(choices(el)).toEqual(['layered', 'tree', 'grid', 'radial', 'force', 'fixed']);
    const sequence = { algorithm: 'sequence', direction: 'down' } as const;
    el.layout = { ...LAYOUT, options: sequence };
    await el.updateComplete;
    expect(choices(el)).toContain('sequence');
    expect(part(el, 'algorithm')!.value).toBe('sequence');
    el.layout = { ...LAYOUT, scenario: true };
    await el.updateComplete;
    expect(choices(el)).toContain('sequence');
  });

  it('fires the part changed, and no document update', async () => {
    const { el, updates, edits } = await view();
    type(part(el, 'algorithm'), 'tree');
    type(part(el, 'direction'), 'left');
    type(part(el, 'spacing'), '45');
    expect(edits).toEqual([
      { field: 'algorithm', value: 'tree' },
      { field: 'direction', value: 'left' },
      { field: 'spacing', value: '45' },
    ]);
    expect(updates).toEqual([]);
  });

  it('writes a spacing on Enter once, and puts it back on Escape', async () => {
    const { el, edits } = await view({
      options: { algorithm: 'tree', direction: 'down', spacing: 30 },
    });
    const spacing = part(el, 'spacing') as HTMLInputElement;
    const press = (key: string) =>
      spacing.dispatchEvent(new KeyboardEvent('keydown', { key, bubbles: true, cancelable: true }));
    spacing.focus();
    spacing.value = '60';
    press('Enter');
    expect(edits).toEqual([{ field: 'spacing', value: '60' }]);
    el.layout = { ...LAYOUT, options: { algorithm: 'tree', direction: 'down', spacing: 60 } };
    await el.updateComplete;
    spacing.dispatchEvent(new Event('change', { bubbles: true }));
    expect(edits).toHaveLength(1);
    spacing.value = '90';
    press('Escape');
    await el.updateComplete;
    expect(spacing.value).toBe('60');
    expect(edits).toHaveLength(1);
  });

  it('puts back a spacing that is not one', async () => {
    const { el, edits } = await view({
      options: { algorithm: 'tree', direction: 'down', spacing: 30 },
    });
    type(part(el, 'spacing'), '-5');
    expect(part(el, 'spacing')!.value).toBe('30');
    expect(edits).toEqual([]);
  });
});

describe('what the view shows, in <dd-style-panel>', () => {
  const ways = [
    { value: 'all', label: 'What is inside', about: 'Inside it' },
    { value: 'neighbours', label: 'And neighbours', about: 'With its frame' },
    { value: 'list', label: 'Only these', about: 'By name' },
  ] as const;
  const CONTENTS: ViewContents = {
    view: 'main',
    of: 'shop',
    subjects: [
      { value: 'shop', label: 'Shop', group: 'Elements' },
      { value: 'login', label: 'Log in', group: 'Scenarios' },
    ],
    shows: 'all',
    ways,
    include: '*',
    exclude: '',
    suggestions: [],
  };

  async function view(contents: Partial<ViewContents> = {}) {
    const { el, updates } = await panel();
    const edits: { field: string; value: string }[] = [];
    el.addEventListener('dd-contents-update', (e) => edits.push((e as CustomEvent).detail));
    const show = async (now: Partial<ViewContents>) => {
      el.contents = { ...CONTENTS, ...now };
      await el.updateComplete;
    };
    await show(contents);
    return { el, updates, edits, show };
  }

  const part = (el: Element, name: string) =>
    el.querySelector<HTMLElement & { value: string }>(`[data-contents="${name}"]`);
  const note = (el: Element) => el.querySelector('.layout-note')!.textContent;

  async function pick(el: StylePanel, name: string, value: string) {
    const control = part(el, name)!;
    control.value = value;
    control.dispatchEvent(new Event('change', { bubbles: true }));
    await el.updateComplete;
  }

  it('comes before the layout, in the same section', async () => {
    const { el, show } = await view();
    el.layout = {
      view: 'main',
      options: { algorithm: 'layered', direction: 'down' },
      scenario: false,
    };
    await el.updateComplete;
    const sections = [...el.querySelectorAll('.panel-section > summary')].map((s) => s.textContent);
    expect(sections.filter((s) => s === 'View')).toHaveLength(1);
    const parts = [...el.querySelectorAll('[data-contents], [data-layout]')].map(
      (c) => (c as HTMLElement).dataset.contents ?? (c as HTMLElement).dataset.layout,
    );
    expect(parts).toEqual(['of', 'shows', 'exclude', 'algorithm', 'direction', 'spacing']);
    await show({ shows: 'list', include: 'shop.web', autonumber: true });
    expect(part(el, 'include')!.value).toBe('shop.web');
    expect((part(el, 'autonumber') as unknown as HTMLInputElement).checked).toBe(true);
  });

  it('shows what the view is of, and what it can be of', async () => {
    const { el, show } = await view();
    expect(part(el, 'of')!.value).toBe('shop');
    const groups = [...el.querySelectorAll('[data-contents="of"] optgroup')];
    expect(groups.map((g) => g.getAttribute('label'))).toEqual(['Elements', 'Scenarios']);
    expect(note(el)).toBe('Inside it');
    await show({ of: '', shows: 'neighbours' });
    expect(part(el, 'of')!.value).toBe('');
    expect(part(el, 'shows')!.value).toBe('neighbours');
    expect(note(el)).toBe('With its frame');
  });

  it('fires the part changed, and no document update', async () => {
    const { el, updates, edits } = await view({ autonumber: false });
    await pick(el, 'of', 'login');
    await pick(el, 'shows', 'neighbours');
    await pick(el, 'exclude', 'tag "old"');
    const numbers = part(el, 'autonumber') as unknown as HTMLInputElement;
    numbers.click();
    expect(edits).toEqual([
      { field: 'of', value: 'login' },
      { field: 'shows', value: 'neighbours' },
      { field: 'exclude', value: 'tag "old"' },
      { field: 'autonumber', value: 'true' },
    ]);
    expect(updates).toEqual([]);
  });

  it('writes nothing for a list until there is something on it', async () => {
    const { el, edits, show } = await view();
    await pick(el, 'shows', 'list');
    expect(edits).toEqual([]);
    expect(part(el, 'shows')!.value).toBe('list');
    expect(part(el, 'include')!.value).toBe('');
    expect(note(el)).toContain('until then the view stays as it is');
    expect(document.activeElement).toBe(part(el, 'include')!.querySelector('input'));
    // An edit elsewhere leaves it open.
    await show({ exclude: 'shop.db' });
    expect(part(el, 'shows')!.value).toBe('list');
    await pick(el, 'include', 'shop.web');
    expect(edits).toEqual([{ field: 'include', value: 'shop.web' }]);
    await show({ shows: 'list', include: 'shop.web' });
    expect(part(el, 'include')!.value).toBe('shop.web');
    expect(note(el)).toBe('By name');
    // Undone, it shows everything again.
    await show({});
    expect(part(el, 'shows')!.value).toBe('all');
    expect(part(el, 'include')).toBeNull();
  });

  it('keeps the list open when the last thing leaves it', async () => {
    const { el, edits, show } = await view({ shows: 'list', include: 'shop.web' });
    await pick(el, 'include', '');
    expect(edits).toEqual([{ field: 'include', value: '' }]);
    await show({});
    expect(part(el, 'shows')!.value).toBe('list');
    expect(part(el, 'include')!.value).toBe('');
    // Another view has its own.
    await show({ view: 'other' });
    expect(part(el, 'shows')!.value).toBe('all');
    await show({});
    expect(part(el, 'shows')!.value).toBe('all');
  });

  it('leaves an empty list for another choice', async () => {
    const { el, edits } = await view();
    await pick(el, 'shows', 'list');
    await pick(el, 'shows', 'all');
    expect(part(el, 'include')).toBeNull();
    // The app changes nothing for what it shows already.
    expect(edits).toEqual([{ field: 'shows', value: 'all' }]);
  });
});
