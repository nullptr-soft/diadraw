// @vitest-environment happy-dom
import { afterEach, describe, expect, it, vi } from 'vitest';
import type { StorageLocation, StoredFile } from './storage';
import type { StoragePanel } from './storage-panel';
import './storage-panel';

function browserLocation(files: StoredFile[]): StorageLocation {
  return {
    id: 'browser',
    label: 'This browser',
    removeHint: 'It is deleted from this browser.',
    list: () => Promise.resolve([...files]),
    read: () => Promise.resolve(undefined),
    create: (name) => Promise.resolve({ id: name, name, updated: 0 }),
    save: (id, _text, name) => Promise.resolve({ id, name, updated: 0 }),
    rename: (id, name) => {
      const file = files.find((f) => f.id === id)!;
      Object.assign(file, { name });
      return Promise.resolve(file);
    },
    remove: (id) => {
      files.splice(
        files.findIndex((f) => f.id === id),
        1,
      );
      return Promise.resolve();
    },
  };
}

const flush = async (el: StoragePanel) => {
  for (let i = 0; i < 3; i++) {
    await new Promise((resolve) => setTimeout(resolve));
    await el.updateComplete;
  }
};

async function panel(files: StoredFile[], mode: 'open' | 'save' = 'open') {
  const el = document.createElement('dd-storage');
  const events: [string, unknown][] = [];
  for (const type of [
    'dd-storage-open',
    'dd-storage-url',
    'dd-storage-save',
    'dd-storage-renamed',
    'dd-storage-removed',
  ]) {
    el.addEventListener(type, (e) => events.push([type, (e as CustomEvent).detail]));
  }
  document.body.append(el);
  el.locations = [browserLocation(files)];
  await el.show(mode, 'Untitled', 'browser');
  await flush(el);
  return { el, events };
}

const rows = (el: StoragePanel) =>
  [...el.querySelectorAll<HTMLElement>('.library-open')].map((b) => b.textContent!.trim());

afterEach(() => {
  document.body.replaceChildren();
  vi.restoreAllMocks();
});

describe('<dd-storage>', () => {
  it('lists the diagrams, marks the one being edited, and opens one', async () => {
    const files = [
      { id: '1', name: 'shop', updated: 0 },
      { id: '2', name: 'bank', updated: 0 },
    ];
    const { el: shown, events } = await panel(files);
    expect(shown.isOpen).toBe(true);
    expect(rows(shown)).toEqual(['shop', 'bank']);
    shown.editing = { location: 'browser', id: '2' };
    await shown.refresh();
    await flush(shown);
    expect(shown.querySelector('[aria-current="true"]')!.getAttribute('data-id')).toBe('2');
    shown.querySelector<HTMLElement>('.library-open')!.click();
    expect(events).toEqual([['dd-storage-open', { location: 'browser', id: '1' }]]);
  });

  it('shows the address field only when the fifth Open tile is selected', async () => {
    const { el, events } = await panel([]);
    expect(el.querySelector<HTMLElement>('.library-empty')!.hidden).toBe(false);
    const tiles = el.querySelectorAll<HTMLButtonElement>('.tiles button');
    expect(tiles).toHaveLength(5);
    expect([...tiles].map((t) => t.value)).toEqual([
      'browser',
      'device',
      'gdrive',
      'onedrive',
      'url',
    ]);
    expect(tiles[1]!.textContent!.trim()).toBe('This computer');
    expect(el.querySelector('form.address')).toBeNull();
    tiles[4]!.click();
    await flush(el);
    expect(tiles[4]!.getAttribute('aria-pressed')).toBe('true');
    expect(el.querySelector('.library-empty')).toBeNull();
    expect(document.activeElement).toBe(el.querySelector('input[type=url]'));
    el.querySelector<HTMLButtonElement>('[value=browser]')!.click();
    await flush(el);
    expect(el.querySelector('form.address')).toBeNull();
    expect(el.querySelector('.library-empty')).not.toBeNull();
    expect(el.querySelector('[role=tablist]')).toBeNull();
    expect(events).toEqual([]);
  });

  it('opens a valid web address from the URL tile', async () => {
    const { el, events } = await panel([]);
    el.querySelector<HTMLButtonElement>('.tiles [value=url]')!.click();
    await flush(el);
    const input = el.querySelector<HTMLInputElement>('input[type=url]')!;
    const open = el.querySelector<HTMLButtonElement>('.address button')!;
    expect(open.disabled).toBe(true);
    input.value = 'file:///local.draw';
    input.dispatchEvent(new Event('input'));
    expect(open.disabled).toBe(true);
    input.value = 'https://example.com/diagram.draw';
    input.dispatchEvent(new Event('input'));
    expect(open.disabled).toBe(false);
    open.click();
    expect(events).toEqual([['dd-storage-url', input.value]]);
    expect(el.isOpen).toBe(false);
  });

  it('switches drives in place and opens a diagram from the selected drive', async () => {
    const { el, events } = await panel([{ id: 'a', name: 'Local', updated: 0 }]);
    const dialog = el.querySelector('dialog');
    el.locations = [
      ...el.locations,
      {
        ...browserLocation([{ id: 'b', name: 'Shared.draw', updated: 0 }]),
        id: 'gdrive',
        label: 'Google Drive',
      },
    ];
    await el.updateComplete;
    el.querySelector<HTMLButtonElement>('[value=gdrive]')!.click();
    await flush(el);
    expect(el.querySelector('dialog')).toBe(dialog);
    expect(el.isOpen).toBe(true);
    expect(rows(el)).toEqual(['Shared']);
    el.querySelector<HTMLButtonElement>('.library-open')!.click();
    expect(events).toEqual([['dd-storage-open', { location: 'gdrive', id: 'b' }]]);
  });

  it('keeps the name when switching Save as from device to browser', async () => {
    const { el, events } = await panel([], 'save');
    await el.show('save', 'Untitled');
    const dialog = el.querySelector('dialog');
    expect(el.querySelectorAll('.tiles button')).toHaveLength(4);
    expect(el.querySelector('input[type=url]')).toBeNull();
    const name = el.querySelector<HTMLInputElement>('input[name="name"]')!;
    expect(name.value).toBe('Untitled');
    name.value = ' Orders ';
    name.dispatchEvent(new Event('input'));
    el.querySelector<HTMLButtonElement>('[value=browser]')!.click();
    await flush(el);
    expect(el.querySelector('dialog')).toBe(dialog);
    expect(name.value).toBe(' Orders ');
    el.querySelector('form.library-save')!.dispatchEvent(
      new Event('submit', { bubbles: true, cancelable: true }),
    );
    await flush(el);
    expect(events).toEqual([['dd-storage-save', { location: 'browser', name: 'Orders' }]]);
  });

  const submit = async (el: StoragePanel, value: string) => {
    el.querySelector<HTMLInputElement>('input[name="name"]')!.value = value;
    el.querySelector('form.library-save')!.dispatchEvent(
      new Event('submit', { bubbles: true, cancelable: true }),
    );
    await flush(el);
  };

  it('asks before saving over a diagram with the same name, and replaces it when told to', async () => {
    const { el, events } = await panel([{ id: '1', name: 'Orders', updated: 0 }], 'save');
    const confirm = vi.spyOn(window, 'confirm').mockReturnValue(false);
    await submit(el, 'orders');
    expect(confirm).toHaveBeenCalledWith(
      'A diagram named “Orders” already exists in this browser. Replace it?',
    );
    expect(events).toEqual([]);
    confirm.mockReturnValue(true);
    await submit(el, 'Orders ');
    expect(events).toEqual([
      ['dd-storage-save', { location: 'browser', name: 'Orders', replace: '1' }],
    ]);
  });

  it('does not ask when saving the diagram being edited under its own name', async () => {
    const { el, events } = await panel([{ id: '1', name: 'Orders', updated: 0 }], 'save');
    el.editing = { location: 'browser', id: '1' };
    const confirm = vi.spyOn(window, 'confirm');
    await submit(el, 'Orders');
    expect(confirm).not.toHaveBeenCalled();
    expect(events).toEqual([
      ['dd-storage-save', { location: 'browser', name: 'Orders', replace: '1' }],
    ]);
  });

  it('asks before renaming onto another diagram’s name, and replaces it when told to', async () => {
    const files = [
      { id: '1', name: 'shop', updated: 0 },
      { id: '2', name: 'store', updated: 0 },
    ];
    const { el, events } = await panel(files);
    const confirm = vi.spyOn(window, 'confirm').mockReturnValue(false);
    const rename = async () => {
      el.querySelector<HTMLElement>('[data-op="rename"]')!.click();
      await el.updateComplete;
      const input = el.querySelector<HTMLInputElement>('.library-rename')!;
      input.value = 'Store';
      input.dispatchEvent(new KeyboardEvent('keydown', { key: 'Enter', bubbles: true }));
      await flush(el);
    };
    await rename();
    expect(confirm).toHaveBeenCalledWith(
      'A diagram named “store” already exists in this browser. Replace it?',
    );
    expect(events).toEqual([]);
    expect(rows(el).sort()).toEqual(['shop', 'store']);
    confirm.mockReturnValue(true);
    await rename();
    expect(events).toEqual([
      ['dd-storage-removed', { location: 'browser', id: '2' }],
      ['dd-storage-renamed', { location: 'browser', id: '1', name: 'Store' }],
    ]);
    expect(rows(el)).toEqual(['Store']);
  });

  it('renames in place on Enter, and cancels on Escape', async () => {
    const { el, events } = await panel([{ id: '1', name: 'shop', updated: 0 }]);
    el.querySelector<HTMLElement>('[data-op="rename"]')!.click();
    await el.updateComplete;
    let input = el.querySelector<HTMLInputElement>('.library-rename')!;
    expect(input.value).toBe('shop');
    input.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape', bubbles: true }));
    await flush(el);
    expect(el.querySelector('.library-rename')).toBeNull();
    expect(events).toEqual([]);
    el.querySelector<HTMLElement>('[data-op="rename"]')!.click();
    await el.updateComplete;
    input = el.querySelector<HTMLInputElement>('.library-rename')!;
    input.value = 'store';
    input.dispatchEvent(new KeyboardEvent('keydown', { key: 'Enter', bubbles: true }));
    await flush(el);
    expect(events).toEqual([
      ['dd-storage-renamed', { location: 'browser', id: '1', name: 'store' }],
    ]);
    expect(rows(el)).toEqual(['store']);
  });

  it('deletes a diagram once confirmed', async () => {
    const { el, events } = await panel([{ id: '1', name: 'shop', updated: 0 }]);
    const confirm = vi.spyOn(window, 'confirm').mockReturnValue(true);
    el.querySelector<HTMLElement>('[data-op="remove"]')!.click();
    await flush(el);
    expect(confirm).toHaveBeenCalled();
    expect(events).toEqual([['dd-storage-removed', { location: 'browser', id: '1' }]]);
    expect(rows(el)).toEqual([]);
  });
});
