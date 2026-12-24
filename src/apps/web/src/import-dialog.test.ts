// @vitest-environment happy-dom
import { afterEach, describe, expect, it } from 'vitest';
import { type ImportDialog, readKeepDrawio, writeKeepDrawio } from './import-dialog';

function memory(): Pick<Storage, 'getItem' | 'setItem'> {
  const items = new Map<string, string>();
  return { getItem: (k) => items.get(k) ?? null, setItem: (k, v) => void items.set(k, v) };
}

afterEach(() => {
  document.body.replaceChildren();
  localStorage.clear();
});

describe('the draw.io properties choice', () => {
  it('keeps them until the person turns it off, and works without storage', () => {
    const store = memory();
    expect(readKeepDrawio(store)).toBe(true);
    writeKeepDrawio(false, store);
    expect(readKeepDrawio(store)).toBe(false);
    writeKeepDrawio(true, store);
    expect(readKeepDrawio(store)).toBe(true);
    expect(readKeepDrawio(undefined)).toBe(true);
  });
});

describe('<dd-import>', () => {
  it('fires the choice when Choose file is clicked, and remembers it', async () => {
    const el = document.createElement('dd-import') as ImportDialog;
    document.body.append(el);
    await el.updateComplete;
    const chosen: string[] = [];
    el.addEventListener('dd-import-choose', (e) =>
      chosen.push((e as CustomEvent<{ drawioProperties: string }>).detail.drawioProperties),
    );
    const tiles = el.querySelectorAll<HTMLButtonElement>('.tiles button');
    expect([...tiles].map((tile) => tile.value)).toEqual([
      'Mermaid',
      'PlantUML',
      'Structurizr',
      'draw.io',
      'BPMN',
      'DMN',
      'CMMN',
    ]);
    expect(el.querySelector<HTMLButtonElement>('#import-choose')!.disabled).toBe(true);
    expect(el.querySelector<HTMLElement>('.import-option')!.hidden).toBe(true);
    el.querySelector<HTMLButtonElement>('[value="draw.io"]')!.click();
    await el.updateComplete;
    expect(el.querySelector<HTMLElement>('.import-option')!.hidden).toBe(false);
    const keep = el.querySelector<HTMLInputElement>('#import-keep-drawio')!;
    expect(keep.checked).toBe(true);
    keep.checked = false;
    keep.dispatchEvent(new Event('change'));
    await el.updateComplete;
    el.querySelector<HTMLButtonElement>('#import-choose')!.click();
    expect(chosen).toEqual(['drop']);
    expect(readKeepDrawio()).toBe(false);
  });
});
