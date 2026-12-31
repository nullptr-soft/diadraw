// @vitest-environment happy-dom
import { afterEach, describe, expect, it } from 'vitest';
import type { StyleEditor } from './controls';
import type { KindEdit, KindFields } from './kind-fields';
import type { KindsControl } from './kinds-control';
import './kinds-control';

const PHASE: KindFields = {
  name: 'phase',
  base: 'process',
  shape: '',
  style: 'fill=#ffffff',
  compartments: [{ name: 'risk' }, { name: 'owner', title: 'Owned by' }],
  lines: false,
  declaredIn: '',
};
const FLOW: KindFields = {
  ...PHASE,
  name: 'flow',
  base: 'relationship',
  style: '',
  compartments: [],
  lines: true,
};

/** The control with these kinds, and the edits it asks for. */
async function control(...kinds: KindFields[]) {
  const el = document.createElement('dd-kinds') as KindsControl;
  const asked: KindEdit[] = [];
  const changes: Event[] = [];
  el.addEventListener('dd-kind-update', (e) => asked.push((e as CustomEvent<KindEdit>).detail));
  document.body.append(el);
  document.body.addEventListener('change', (e) => changes.push(e));
  el.choices = {
    bases: ['process', 'system', 'relationship'],
    lineBases: ['relationship'],
    shapes: ['hexagon'],
  };
  el.kinds = kinds;
  await el.updateComplete;
  const part = <T extends HTMLElement = HTMLInputElement>(id: string) =>
    el.querySelector<T>(`[id="${id}"]`);
  const click = async (id: string) => {
    part(id)!.click();
    await el.updateComplete;
    await Promise.resolve();
  };
  const set = async (id: string, value: string) => {
    const input = part(id)!;
    input.value = value;
    input.dispatchEvent(new Event('change', { bubbles: true }));
    await el.updateComplete;
  };
  return { el, asked, changes, part, click, set };
}

afterEach(() => document.body.replaceChildren());

describe('<dd-kinds>', () => {
  it('lists the kinds, and shows the fields of an open one', async () => {
    const { el, part, click } = await control(PHASE, FLOW);
    expect([...el.querySelectorAll('.dd-block-summary')].map((s) => s.textContent)).toEqual([
      'process · fill=#ffffff',
      'relationship',
    ]);
    await click('kind.phase.open');
    expect(part('kind.phase.base')!.value).toBe('process');
    expect(part('kind.phase.compartment.1.title')!.value).toBe('Owned by');
    expect(part<StyleEditor>('kind.phase.style')!.value).toBe('fill=#ffffff');
    await click('kind.flow.open');
    expect(part('kind.flow.base')).not.toBeNull();
    expect(part('kind.flow.shape')).toBeNull();
    expect(part('kind.flow.add-compartment')).toBeNull();
    expect(part('kind.flow.style')!.getAttribute('target')).toBe('relationships');
  });

  it('asks for a change with all the fields, and lets no change event out', async () => {
    const { asked, changes, part, click, set } = await control(PHASE);
    await click('kind.phase.open');
    await set('kind.phase.shape', 'hexagon');
    expect(asked.pop()).toEqual({ name: 'phase', fields: { ...PHASE, shape: 'hexagon' } });
    // The app did not take it: the field shows what the document says.
    expect(part('kind.phase.shape')!.value).toBe('');
    part<StyleEditor>('kind.phase.style')!.setKey('stroke', '#000000');
    expect(asked.pop()!.fields!.style).toBe('fill=#ffffff;stroke=#000000');
    await click('kind.phase.remove');
    expect(asked.pop()).toEqual({ name: 'phase', fields: undefined });
    expect(changes).toEqual([]);
  });

  it('leaves out what a line has none of, once a kind is for lines', async () => {
    const { asked, part, click, set } = await control(PHASE, { ...FLOW, shape: 'hexagon' });
    await click('kind.phase.open');
    await set('kind.phase.base', 'relationship');
    expect(asked.pop()!.fields).toMatchObject({ base: 'relationship', compartments: [] });
    // One that the text gave a shape can lose it.
    await click('kind.flow.open');
    expect(part('kind.flow.shape')!.value).toBe('hexagon');
  });

  it('keeps a kind open under its new name', async () => {
    const { el, asked, part, click, set } = await control(PHASE);
    await click('kind.phase.open');
    await set('kind.phase.name', 'stage');
    expect(asked).toEqual([{ name: 'phase', fields: { ...PHASE, name: 'stage' } }]);
    el.kinds = [{ ...PHASE, name: 'stage' }];
    await el.updateComplete;
    expect(part('kind.stage.base')).not.toBeNull();
  });

  it('edits, adds and removes compartments', async () => {
    const { el, asked, part, click, set } = await control(PHASE);
    const [risk, owner] = PHASE.compartments;
    const last = () => asked.pop()!.fields!.compartments;
    await click('kind.phase.open');
    await set('kind.phase.compartment.0.title', 'Risks');
    expect(last()).toEqual([{ name: 'risk', title: 'Risks' }, owner]);
    await set('kind.phase.compartment.1.title', '');
    expect(last()).toEqual([risk, { name: 'owner' }]);
    await set('kind.phase.compartment.0.empty', 'false');
    expect(last()).toEqual([{ name: 'risk', keepEmpty: false }, owner]);
    await click('kind.phase.compartment.0.corner');
    expect(last()).toEqual([{ name: 'risk', placement: 'corner' }, owner]);
    await click('kind.phase.compartment.0.remove');
    expect(last()).toEqual([owner]);

    await click('kind.phase.add-compartment');
    expect(part('kind.phase.compartment.2.title')).toBeNull();
    await set('kind.phase.compartment.2.name', '');
    expect(asked).toEqual([]);
    await set('kind.phase.compartment.2.name', 'cost');
    const added = last();
    expect(added).toEqual([risk, owner, { name: 'cost' }]);
    // Refused, it waits for another name; taken, its row goes on.
    const row = part('kind.phase.compartment.2.name')!;
    expect(row.value).toBe('cost');
    expect(part('kind.phase.compartment.2.title')).toBeNull();
    el.kinds = [{ ...PHASE, compartments: added }];
    await el.updateComplete;
    expect(part('kind.phase.compartment.2.name')).toBe(row);
    expect(part('kind.phase.compartment.2.title')).not.toBeNull();
    expect(part('kind.phase.compartment.3.name')).toBeNull();
  });

  it('adds a kind once it has a name, and opens it', async () => {
    const { el, asked, part, click, set } = await control();
    await click('action.add-kind');
    expect(part('style.new-kind-base')!.value).toBe('process');
    await set('style.new-kind-base', 'system');
    await set('style.new-kind-name', '');
    expect(asked).toEqual([]);
    await set('style.new-kind-name', 'app');
    const app = { ...PHASE, name: 'app', base: 'system', style: '', compartments: [] };
    expect(asked).toEqual([{ name: undefined, fields: app }]);
    // The app refused it, so it is still being added.
    expect(part('style.new-kind-name')!.value).toBe('app');
    el.kinds = [app];
    await el.updateComplete;
    expect(part('style.new-kind-name')).toBeNull();
    expect(part('kind.app.base')!.value).toBe('system');
  });

  it('shows a kind of another file without letting it be changed', async () => {
    const { part } = await control({ ...PHASE, declaredIn: '/w/house.draw' });
    expect(part('kind.phase.name')!.readOnly).toBe(true);
    expect(part('kind.phase.name')!.title).toBe('Declared in house.draw: change it there');
    expect(part<HTMLButtonElement>('kind.phase.open')!.disabled).toBe(true);
    expect(part<HTMLButtonElement>('kind.phase.remove')!.disabled).toBe(true);
  });

  it('keeps what is typed in its own row when the kinds change around it', async () => {
    const { el, part, click } = await control(PHASE);
    await click('kind.phase.open');
    const heading = part('kind.phase.compartment.1.title')!;
    heading.focus();
    heading.value = 'Who';
    const other = { ...FLOW, name: 'other' };
    el.kinds = [other, { ...PHASE, compartments: PHASE.compartments.slice(1) }];
    await el.updateComplete;
    expect(document.activeElement).toBe(heading);
    expect(part('kind.phase.compartment.0.title')).toBe(heading);
    expect(heading.value).toBe('Who');
    expect(part('kind.other.name')!.value).toBe('other');
  });

  it('keeps the row and its focus under a new name', async () => {
    const { el, part, click, set } = await control(PHASE);
    await click('kind.phase.open');
    await set('kind.phase.name', 'stage');
    const base = part('kind.phase.base')!;
    base.focus();
    el.kinds = [{ ...PHASE, name: 'stage' }];
    await el.updateComplete;
    expect(part('kind.stage.base')).toBe(base);
    expect(document.activeElement).toBe(base);
  });

  it('keeps a half-typed new kind, and Tab goes on to what it is built on', async () => {
    const { el, asked, part, click, set } = await control();
    await click('action.add-kind');
    const name = part('style.new-kind-name')!;
    name.focus();
    name.value = 'late';
    el.kinds = [PHASE];
    await el.updateComplete;
    expect(name.value).toBe('late');
    await set('style.new-kind-name', 'late');
    name.dispatchEvent(
      new KeyboardEvent('keydown', { key: 'Tab', bubbles: true, cancelable: true }),
    );
    await el.updateComplete;
    await Promise.resolve();
    // Not there yet: the field of the one being added.
    expect(document.activeElement).toBe(part('style.new-kind-base'));
    part('style.new-kind-base')!.value = 'system';
    el.kinds = [PHASE, { ...PHASE, name: 'late' }];
    await el.updateComplete;
    const base = part('kind.late.base')!;
    expect(document.activeElement).toBe(base);
    expect(base.value).toBe('system');
    base.blur();
    expect(asked.at(-1)).toMatchObject({ name: 'late', fields: { base: 'system' } });
  });

  it('drops an empty new kind on Escape', async () => {
    const { el, part, click } = await control();
    await click('action.add-kind');
    part('style.new-kind-name')!.dispatchEvent(
      new KeyboardEvent('keydown', { key: 'Escape', bubbles: true }),
    );
    await el.updateComplete;
    expect(part('style.new-kind-name')).toBeNull();
    await Promise.resolve();
    expect(document.activeElement).toBe(part('action.add-kind'));
  });

  it('drops an empty new compartment on Escape, also after a new name for its kind', async () => {
    const { el, part, click, set } = await control(PHASE);
    await click('kind.phase.open');
    await click('kind.phase.add-compartment');
    await set('kind.phase.name', 'stage');
    el.kinds = [{ ...PHASE, name: 'stage' }];
    await el.updateComplete;
    part('kind.stage.compartment.2.name')!.dispatchEvent(
      new KeyboardEvent('keydown', { key: 'Escape', bubbles: true }),
    );
    await el.updateComplete;
    expect(part('kind.stage.compartment.2.name')).toBeNull();
  });

  it('puts back what a field had on Escape', async () => {
    const { asked, part, el } = await control(PHASE);
    const name = part('kind.phase.name')!;
    name.focus();
    name.value = 'sta';
    name.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape', bubbles: true }));
    await el.updateComplete;
    expect(name.value).toBe('phase');
    expect(asked).toEqual([]);
  });
});
