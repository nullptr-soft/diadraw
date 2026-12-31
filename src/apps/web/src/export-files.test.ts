// @vitest-environment happy-dom
import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
import { exportBaseName, exportNames, saveExport } from './export-files';

const dialog = vi.hoisted(() => ({ save: vi.fn(), open: vi.fn(), ask: vi.fn() }));
const fs = vi.hoisted(() => ({ writeFile: vi.fn(), exists: vi.fn() }));
vi.mock('@tauri-apps/plugin-dialog', () => dialog);
vi.mock('@tauri-apps/plugin-fs', () => fs);
vi.mock('@tauri-apps/api/path', () => ({
  join: (...parts: string[]) => Promise.resolve(parts.join('/')),
}));

const file = (name: string, text = name) => ({ name, blob: new Blob([text]) });
const bytes = (text: string) => new TextEncoder().encode(text);

afterEach(() => {
  vi.restoreAllMocks();
  vi.unstubAllGlobals();
  vi.resetAllMocks();
  document.body.replaceChildren();
});

describe('export names', () => {
  it('takes the typed name with or without an extension', () => {
    expect(exportBaseName(' Shop ')).toBe('Shop');
    expect(exportBaseName('shop.SVG')).toBe('shop');
    expect(exportBaseName('shop.v2')).toBe('shop.v2');
    expect(exportBaseName('Замовлення')).toBe('Замовлення');
  });

  it('never makes a path or an empty name', () => {
    expect(exportBaseName('../a\\b:c')).toBe('.._a_b_c');
    expect(exportBaseName('..')).toBe('diagram');
    expect(exportBaseName('.svg')).toBe('diagram');
  });

  it('writes one file, or one per view for images', () => {
    expect(exportNames('shop', ['One'], 'svg')).toEqual(['shop.svg']);
    expect(exportNames('shop', ['One', 'Two'], 'drawio')).toEqual(['shop.drawio']);
    expect(exportNames('shop', ['One', 'Two', 'one'], 'png')).toEqual([
      'shop-One.png',
      'shop-Two.png',
      'shop-one-2.png',
    ]);
  });
});

describe('saving an export in a browser', () => {
  it('downloads each file under its name', async () => {
    const names: string[] = [];
    vi.spyOn(HTMLAnchorElement.prototype, 'click').mockImplementation(function (
      this: HTMLAnchorElement,
    ) {
      names.push(this.download);
    });
    expect(await saveExport([file('a.svg'), file('b.svg')], 'svg')).toBeUndefined();
    expect(names).toEqual(['a.svg', 'b.svg']);
    expect(dialog.save).not.toHaveBeenCalled();
  });
});

describe('saving an export in the desktop app', () => {
  beforeEach(() => vi.stubGlobal('__TAURI_INTERNALS__', {}));

  it('asks where to save one file, suggesting its name', async () => {
    dialog.save.mockResolvedValue('C:\\out\\other.drawio');
    expect(await saveExport([file('shop.drawio', 'xml')], 'drawio')).toBe('other.drawio');
    expect(dialog.save).toHaveBeenCalledWith({
      defaultPath: 'shop.drawio',
      filters: [{ name: 'draw.io', extensions: ['drawio'] }],
    });
    expect(fs.writeFile).toHaveBeenCalledWith('C:\\out\\other.drawio', bytes('xml'));
  });

  it('writes nothing when cancelled', async () => {
    dialog.save.mockResolvedValue(null);
    dialog.open.mockResolvedValue(null);
    expect(await saveExport([file('a.svg')], 'svg')).toBeUndefined();
    expect(await saveExport([file('a.svg'), file('b.svg')], 'svg')).toBeUndefined();
    expect(fs.writeFile).not.toHaveBeenCalled();
  });

  it('asks for a folder for several files, and before replacing any there', async () => {
    dialog.open.mockResolvedValue('/out');
    fs.exists.mockImplementation((path: string) => Promise.resolve(path === '/out/b.svg'));
    dialog.ask.mockResolvedValueOnce(false);
    const files = [file('a.svg'), file('b.svg')];
    expect(await saveExport(files, 'svg')).toBeUndefined();
    expect(dialog.ask.mock.calls[0]![0]).toBe('Replace b.svg?');
    expect(fs.writeFile).not.toHaveBeenCalled();
    dialog.ask.mockResolvedValueOnce(true);
    expect(await saveExport(files, 'svg')).toBe('2 files');
    expect(fs.writeFile.mock.calls.map(([path]) => path)).toEqual(['/out/a.svg', '/out/b.svg']);
  });
});
