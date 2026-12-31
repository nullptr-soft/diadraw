// @vitest-environment happy-dom
import { afterEach, describe, expect, it } from 'vitest';
import type { GroupEditDetail } from './group-inspector';
import './group-inspector';

/** The panel with the group `Backend` shown, its title field and the edits it fires. */
async function inspector() {
  const el = document.createElement('dd-group-inspector');
  document.body.append(el);
  el.group = { id: 'shop/Backend', name: 'Backend' };
  await el.updateComplete;
  const edits: GroupEditDetail[] = [];
  el.addEventListener('dd-group-edit', (e) =>
    edits.push((e as CustomEvent<GroupEditDetail>).detail),
  );
  const title = el.querySelector<HTMLInputElement>('[data-field="title"]')!;
  const type = (text: string) => {
    title.value = text;
    title.dispatchEvent(new Event('change', { bubbles: true }));
  };
  return { el, title, type, edits };
}

afterEach(() => document.body.replaceChildren());

describe('<dd-group-inspector>', () => {
  it('shows the title of the group, and hides without one', async () => {
    const empty = document.createElement('dd-group-inspector');
    document.body.append(empty);
    expect(empty.hidden).toBe(true);
    const { el, title } = await inspector();
    expect(el.hidden).toBe(false);
    expect(title.value).toBe('Backend');
    expect(title.id).toBe('grouping.title');
    el.group = undefined;
    expect(el.hidden).toBe(true);
  });

  it('fires the title typed, without the spaces around it', async () => {
    const { type, edits } = await inspector();
    type(' Data stores ');
    type('Backend');
    expect(edits).toEqual([{ id: 'shop/Backend', name: 'Data stores' }]);
  });

  it('puts back the title when the app does not take the new one', async () => {
    const { el, title, type, edits } = await inspector();
    type('');
    expect(edits).toEqual([{ id: 'shop/Backend', name: '' }]);
    await el.updateComplete;
    expect(title.value).toBe('Backend');
  });

  it('leaves the field on Enter, and puts back the title on Escape', async () => {
    const { title } = await inspector();
    const press = (init: KeyboardEventInit) =>
      title.dispatchEvent(new KeyboardEvent('keydown', { bubbles: true, ...init }));
    title.focus();
    title.value = 'Dat';
    press({ key: 'Enter', isComposing: true });
    expect(document.activeElement).toBe(title);
    press({ key: 'Enter' });
    expect(document.activeElement).not.toBe(title);
    title.focus();
    title.value = 'Dat';
    press({ key: 'Escape' });
    expect(title.value).toBe('Backend');
    expect(document.activeElement).not.toBe(title);
  });
});
