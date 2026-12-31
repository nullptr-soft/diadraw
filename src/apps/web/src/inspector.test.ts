// @vitest-environment happy-dom
import { afterEach, describe, expect, it } from 'vitest';
import type { Element, Relationship } from '@diadraw/wasm';
import type { ElementInspector } from './inspector';
import './inspector';

const db: Element = {
  id: 'shop.db',
  kind: 'container',
  name: 'Orders',
  parent: 'shop',
  classifiers: ['Postgres'],
  tags: ['a'],
  properties: { owner: 'Ann' },
  style: { fill: '#eee' },
};

const writes: Relationship = {
  id: 'shop.web->shop.db',
  source: { element: 'shop.web' },
  target: { element: 'shop.db' },
  label: 'writes',
  classifiers: [],
  bidirectional: false,
  tags: [],
  properties: {},
};

type Field = HTMLElement & { value: string };

async function inspector() {
  const el = document.createElement('dd-inspector') as ElementInspector;
  const updates: unknown[] = [];
  el.addEventListener('dd-update', (e) => updates.push((e as CustomEvent).detail));
  el.addEventListener('dd-update-relationship', (e) => updates.push((e as CustomEvent).detail));
  document.body.append(el);
  await el.updateComplete;
  return { el, updates };
}

const field = (el: ElementInspector, key: string, panel = 'element') =>
  el.querySelector<Field>(`[data-panel="${panel}"] [data-field="${key}"]`)!;

const commit = (input: HTMLElement) => input.dispatchEvent(new Event('change', { bubbles: true }));

afterEach(() => document.body.replaceChildren());

describe('<dd-inspector>', () => {
  it("gives each field the native apps' automation id", async () => {
    const { el } = await inspector();
    el.element = db;
    await el.updateComplete;
    expect(field(el, 'name').id).toBe('element.name');
    expect(field(el, 'tags').id).toBe('element.tags');
    expect(field(el, 'sharedStyles').id).toBe('element.shared-styles');
    el.relationship = writes;
    await el.updateComplete;
    expect(field(el, 'label', 'relationship').id).toBe('relationship.label');
    expect(field(el, 'sourceRole', 'relationship').id).toBe('relationship.source-role');
  });

  it('is hidden until it has an item, and hides at once without one', async () => {
    const { el } = await inspector();
    expect(el.hidden).toBe(true);
    el.element = db;
    expect(el.hidden).toBe(false);
    await el.updateComplete;
    expect(el.querySelector('.inspector-id')!.textContent).toBe('shop.db');
    expect(field(el, 'name').value).toBe('Orders');
    expect(
      [...el.querySelectorAll('[data-panel="element"] .panel-section > summary')].map(
        (s) => s.textContent,
      ),
    ).toEqual(['General', 'Appearance', 'Layout', 'Advanced']);
    el.element = undefined;
    expect(el.hidden).toBe(true);
  });

  it('shows the predefined styles as swatches and fires the tag of the one clicked', async () => {
    const { el } = await inspector();
    const tags: string[] = [];
    el.addEventListener('dd-style-tag', (e) =>
      tags.push((e as CustomEvent<{ tag: string }>).detail.tag),
    );
    el.swatches = [
      { tag: 'red', fill: '#fee2e2', stroke: '#dc2626', text: '#7f1d1d', on: false },
      { tag: 'blue', fill: '#dbeafe', stroke: '#2563eb', text: '#1e3a8a', on: true },
    ];
    el.element = db;
    await el.updateComplete;
    const swatches = [...el.querySelectorAll<HTMLButtonElement>('.dd-style-swatch')];
    expect(swatches.map((b) => b.id)).toEqual(['look.red', 'look.blue']);
    expect(swatches.map((b) => b.getAttribute('aria-pressed'))).toEqual(['false', 'true']);
    expect(swatches[0]!.style.getPropertyValue('--look-fill')).toBe('#fee2e2');
    swatches[1]!.click();
    expect(tags).toEqual(['blue']);
    el.element = undefined;
    await el.updateComplete;
    expect(el.querySelector('.dd-style-swatch')).toBeNull();
  });

  it('fires the updated element when a field is committed, and nothing when it is not changed', async () => {
    const { el, updates } = await inspector();
    el.sharedStyles = '';
    el.element = db;
    await el.updateComplete;
    commit(field(el, 'name'));
    expect(updates).toEqual([]);
    field(el, 'name').value = 'Orders DB';
    commit(field(el, 'name'));
    expect(updates).toEqual([
      { element: { ...db, name: 'Orders DB' }, sharedStyles: '', rename: undefined },
    ]);
    field(el, 'id').value = 'store';
    commit(field(el, 'id'));
    expect((updates[1] as { rename: string }).rename).toBe('store');
  });

  it('keeps what is typed when the same element comes back, and replaces it for another', async () => {
    const { el } = await inspector();
    el.element = db;
    await el.updateComplete;
    const name = field(el, 'name') as HTMLInputElement;
    name.focus();
    name.value = 'Ord';
    el.element = { ...db, tags: ['a', 'b'] };
    await el.updateComplete;
    expect(field(el, 'name').value).toBe('Ord');
    expect(field(el, 'tags').value).toBe('a, b');
    el.element = { ...db, id: 'shop.web', name: 'Web' };
    await el.updateComplete;
    expect(field(el, 'name').value).toBe('Web');
  });

  it('puts a field back on Escape without writing it', async () => {
    const { el, updates } = await inspector();
    el.element = db;
    await el.updateComplete;
    const name = field(el, 'name') as HTMLInputElement;
    name.focus();
    name.value = 'Oops';
    // A browser fires change when the edited field loses the focus.
    name.addEventListener('blur', () => commit(name), { once: true });
    name.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape', bubbles: true }));
    await el.updateComplete;
    expect(updates).toEqual([]);
    expect(name.value).toBe('Orders');
  });

  it('marks the fields the edit would refuse', async () => {
    const { el } = await inspector();
    el.checkElement = (element) => (element.name === 'x' ? { name: 'Not x.' } : {});
    el.element = db;
    await el.updateComplete;
    expect(field(el, 'name').hasAttribute('aria-invalid')).toBe(false);
    const name = field(el, 'name');
    name.value = 'x';
    name.dispatchEvent(new Event('input', { bubbles: true }));
    await el.updateComplete;
    expect(field(el, 'name').getAttribute('aria-invalid')).toBe('true');
    expect(field(el, 'name').title).toBe('Not x.');
  });

  it('keeps a refused edit as typed when the panel updates for another reason', async () => {
    const { el } = await inspector();
    el.checkElement = (element) => (element.name === 'x' ? { name: 'Not x.' } : {});
    el.element = db;
    await el.updateComplete;
    const name = field(el, 'name');
    name.value = 'x';
    commit(name);
    el.choices = { ...el.choices, kinds: [{ value: 'system', label: 'system', group: '' }] };
    await el.updateComplete;
    expect(field(el, 'name').value).toBe('x');
    expect(field(el, 'name').getAttribute('aria-invalid')).toBe('true');
  });

  it('sets a fact from its picker, and shows the hint under Facts', async () => {
    const { el, updates } = await inspector();
    el.factsHint = 'owner: an element';
    el.factPickers = [
      {
        fact: 'owner',
        description: 'Who owns it',
        choices: [
          { value: 'ann', label: 'Ann' },
          { value: 'bob', label: 'Bob' },
        ],
      },
    ];
    el.element = { ...db, facts: [{ name: 'owner', values: ['bob'], valueKind: 'element' }] };
    await el.updateComplete;
    expect(el.querySelector<HTMLElement>('.facts-hint')!.textContent).toBe('owner: an element');
    const picker = el.querySelector<HTMLSelectElement>('select[data-fact="owner"]')!;
    expect(picker.value).toBe('bob');
    picker.value = 'ann';
    commit(picker);
    expect(field(el, 'facts').value).toContain('owner');
    expect(field(el, 'facts').value).toContain('ann');
    expect(updates).toHaveLength(1);
  });

  it('shows a relationship, its derived id as the name placeholder, and fires its update', async () => {
    const { el, updates } = await inspector();
    el.relationship = writes;
    await el.updateComplete;
    expect(el.querySelector<HTMLElement>('[data-panel="element"]')!.hidden).toBe(true);
    const name = field(el, 'name', 'relationship') as HTMLInputElement;
    expect(name.placeholder).toBe('shop.web->shop.db');
    const label = field(el, 'label', 'relationship');
    label.value = 'reads';
    commit(label);
    expect(updates).toHaveLength(1);
    expect((updates[0] as { relationship: Relationship }).relationship.label).toBe('reads');
  });

  it('keeps the lines of a label, and of an end’s role, when another field changes', async () => {
    const { el, updates } = await inspector();
    const line = { ...writes, label: 'reads\nand writes\n', sourceEnd: { role: 'the\n shop' } };
    el.relationship = line;
    await el.updateComplete;
    expect(field(el, 'label', 'relationship').value).toBe('reads\nand writes\n');
    expect(field(el, 'sourceRole', 'relationship').value).toBe('the shop'); // drawn on one line
    const arrow = field(el, 'arrow', 'relationship');
    arrow.value = '<->';
    commit(arrow);
    expect(updates).toEqual([{ relationship: { ...line, bidirectional: true }, name: undefined }]);
    const box = { ...db, name: 'Orders\nand carts\n' };
    el.element = box;
    await el.updateComplete;
    const kind = field(el, 'kind');
    kind.value = 'component';
    commit(kind);
    expect((updates[1] as { element: Element }).element).toEqual({ ...box, kind: 'component' });
  });

  it('applies a label on Enter and starts a new line in it on Shift+Enter', async () => {
    const { el, updates } = await inspector();
    for (const [panel, key] of [
      ['element', 'name'],
      ['relationship', 'label'],
    ] as const) {
      if (panel === 'element') {
        el.element = db;
      } else {
        el.relationship = writes;
      }
      await el.updateComplete;
      updates.length = 0;
      const label = field(el, key, panel);
      expect(label.title).toBe('Enter applies it, Shift+Enter starts a new line');
      const press = (init: KeyboardEventInit) =>
        label.dispatchEvent(
          new KeyboardEvent('keydown', { key: 'Enter', bubbles: true, cancelable: true, ...init }),
        );
      label.value = 'reads\nand writes';
      expect(press({ shiftKey: true })).toBe(true); // the browser's own line break
      expect(press({ isComposing: true })).toBe(true);
      expect(updates).toEqual([]);
      expect(press({})).toBe(false);
      expect(updates).toHaveLength(1);
    }
    // In a longer text Enter is a line break.
    const facts = field(el, 'facts', 'relationship');
    updates.length = 0;
    facts.value = 'condition "paid"';
    facts.dispatchEvent(new KeyboardEvent('keydown', { key: 'Enter', bubbles: true }));
    expect(updates).toEqual([]);
  });

  it("makes a line go both ways, and says when its style hides the source's arrowhead", async () => {
    const { el, updates } = await inspector();
    el.relationship = writes;
    await el.updateComplete;
    const arrow = field(el, 'arrow', 'relationship') as HTMLSelectElement;
    expect(arrow.id).toBe('relationship.arrow');
    expect([...arrow.options].map((o) => o.textContent)).toEqual(['One way', 'Both ways']);
    expect(arrow.value).toBe('->');
    arrow.value = '<->';
    commit(arrow);
    expect(updates).toEqual([
      { relationship: { ...writes, bidirectional: true }, name: undefined },
    ]);
    const note = () => el.querySelector('.panel-section .marker-warning');
    el.relationship = { ...writes, bidirectional: true };
    await el.updateComplete;
    expect(arrow.value).toBe('<->');
    expect(note()).toBeNull();
    el.relationship = { ...writes, bidirectional: true, style: { startArrow: 'none' } };
    await el.updateComplete;
    expect(note()!.textContent).toContain('hides the arrowhead');
    note()!.querySelector('button')!.click();
    expect((updates.at(-1) as { relationship: Relationship }).relationship).toEqual({
      ...writes,
      bidirectional: true,
    });
  });

  it('hides a relationship when nothing is shown instead', async () => {
    const { el } = await inspector();
    el.relationship = writes;
    await el.updateComplete;
    expect(el.hidden).toBe(false);
    el.element = undefined;
    await el.updateComplete;
    expect(el.hidden).toBe(true);
    expect(el.relationship).toBeUndefined();
  });

  it("sets a container's own direction, and has no control for what flows nothing", async () => {
    const { el, updates } = await inspector();
    const flows: unknown[] = [];
    el.addEventListener('dd-flow-update', (e) => flows.push((e as CustomEvent).detail));
    const picker = () => el.querySelector<HTMLSelectElement>('[id="element.direction"]');
    el.element = db;
    await el.updateComplete;
    expect(picker()).toBeNull();
    el.flow = { around: 'right', read: true };
    await el.updateComplete;
    expect(picker()!.value).toBe('');
    expect(picker()!.options[0]!.textContent).toBe('Inherited (Right)');
    expect(el.querySelector<HTMLElement>('.layout-note')!.hidden).toBe(true);
    picker()!.value = 'up';
    commit(picker()!);
    el.flow = { own: 'up', around: 'right', read: false };
    await el.updateComplete;
    expect(picker()!.value).toBe('up');
    expect(el.querySelector<HTMLElement>('.layout-note')!.hidden).toBe(false);
    picker()!.value = '';
    commit(picker()!);
    expect(flows).toEqual([
      { element: 'shop.db', direction: 'up' },
      { element: 'shop.db', direction: '' },
    ]);
    expect(updates).toEqual([]);
  });
});
