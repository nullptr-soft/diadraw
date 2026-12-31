// @vitest-environment happy-dom
import { describe, expect, it, vi } from 'vitest';
import { accelerator, DesktopMenu, nativeLabel, runsNow } from './desktop-menu';
import { layerEntries, type MenuModel } from './menu-bar';

/** What the app asked of the system's menus: the items by their text. */
const native = vi.hoisted(() => ({
  items: new Map<
    string,
    { action: () => void; checked?: boolean; setChecked: (on: boolean) => Promise<void> }
  >(),
}));

vi.mock('@tauri-apps/api/menu', () => {
  const make = async (options: { text: string; action: () => void; checked?: boolean }) => {
    const item = {
      ...options,
      setChecked: async (on: boolean) => {
        item.checked = on;
      },
      setEnabled: async () => {},
    };
    native.items.set(options.text, item);
    return item;
  };
  const menu = async () => ({ setAsAppMenu: async () => {}, setAsWindowMenu: async () => {} });
  return {
    Menu: { new: menu },
    Submenu: { new: menu },
    PredefinedMenuItem: { new: async () => ({}) },
    MenuItem: { new: make },
    CheckMenuItem: { new: make },
  };
});
vi.mock('@tauri-apps/api/window', () => ({ getCurrentWindow: () => ({}) }));

describe('the desktop menu bar', () => {
  it('binds the shortcuts with Ctrl, as Cmd on macOS, and leaves the rest to the page', () => {
    expect(accelerator('Ctrl+N')).toBe('CmdOrCtrl+N');
    expect(accelerator('Ctrl+Shift+Z')).toBe('CmdOrCtrl+Shift+Z');
    expect(accelerator('Ctrl+Alt+=')).toBe('CmdOrCtrl+Alt+Equal');
    expect(accelerator('Ctrl+-')).toBe('CmdOrCtrl+Minus');
    expect(accelerator("Ctrl+'")).toBe('CmdOrCtrl+Quote');
    expect(accelerator('Ctrl+.')).toBe('CmdOrCtrl+Period');
    expect(accelerator('Alt+Shift+F')).toBeUndefined();
    expect(accelerator('F1')).toBe('F1');
    expect(accelerator('Shift+A')).toBeUndefined();
    expect(accelerator('Delete')).toBeUndefined();
    expect(accelerator('Ctrl+Space')).toBeUndefined();
    expect(accelerator('')).toBeUndefined();
    expect(accelerator(undefined)).toBeUndefined();
  });

  it('says in an item’s words that it is ticked as done, and leaves the others as they are', () => {
    const item = (done?: boolean) =>
      ({
        kind: 'item',
        action: 'take-tutorial',
        label: 'Take the tour',
        options: { value: 'tour', ...(done !== undefined && { done }) },
      }) as const;
    expect(nativeLabel(item(true))).toBe('Take the tour ✓');
    expect(nativeLabel(item(false))).toBe('Take the tour');
    expect(nativeLabel(item())).toBe('Take the tour');
    expect(nativeLabel({ kind: 'item', action: 'about', label: 'About DiaDraw' })).toBe(
      'About DiaDraw',
    );
    // A switch and a choice have ticks of their own.
    expect(
      nativeLabel({ kind: 'check', action: 'grid', label: 'Show grid', on: true, key: '' }),
    ).toBe('Show grid');
    expect(
      nativeLabel({ kind: 'radio', action: 'view', value: 'main', label: 'main', on: true }),
    ).toBe('main');
  });

  it('gives each Layer item its own command, and unticks one that did nothing', async () => {
    const run = vi.fn();
    const menu = new DesktopMenu('linux', run);
    const layers = [
      { command: 'last', on: false },
      { command: 'last', tag: 'a&b', on: true },
    ] as const;
    const models = (choices: Parameters<typeof layerEntries>[0]): MenuModel[] => [
      {
        name: 'diagram',
        title: 'Diagram',
        entries: [{ kind: 'submenu', name: 'layer', label: 'Layer', current: '' }],
      },
      { name: 'layer', title: 'Layer', entries: layerEntries(choices) },
    ];
    menu.update(models(layers));
    await vi.waitFor(() => expect(native.items.size).toBe(2));
    const last = native.items.get('Last layer')!;
    await vi.waitFor(() => {
      last.checked = true; // as the system does
      last.action();
      expect(last.checked).toBe(false);
    });
    expect(run).toHaveBeenLastCalledWith('layer', 'last');
    // One that takes hold stays ticked, also when the menu is updated within the command.
    run.mockImplementationOnce(() => menu.update(models([{ ...layers[0], on: true }, layers[1]])));
    last.checked = true;
    last.action();
    await new Promise((done) => setTimeout(done));
    expect(last.checked).toBe(true);
    // A change that the system refused is asked for again with the next update.
    const logged = vi.spyOn(console, 'error').mockImplementation(() => {});
    const { setChecked } = last;
    last.setChecked = () => Promise.reject(new Error('refused'));
    menu.update(models(layers));
    await vi.waitFor(() => expect(logged).toHaveBeenCalled());
    logged.mockRestore();
    last.setChecked = setChecked;
    menu.update(models(layers));
    await vi.waitFor(() => expect(last.checked).toBe(false));
    native.items.get('Every “a&&b” in the last layer')!.action();
    expect(run).toHaveBeenLastCalledWith('layer', 'last a&b');
  });

  it('does not group or ungroup by a key typed in a field, also in one inside the canvas', () => {
    const host = document.createElement('div');
    const field = document.createElement('textarea');
    host.attachShadow({ mode: 'open' }).append(field);
    host.tabIndex = 0;
    document.body.append(host);
    host.focus();
    expect(runsNow('ungroup')).toBe(true);
    field.focus();
    expect(runsNow('ungroup')).toBe(false);
    expect(runsNow('group')).toBe(false);
    expect(runsNow('layer')).toBe(false);
    expect(runsNow('save')).toBe(true);
    host.remove();
    expect(runsNow('ungroup')).toBe(true);
  });
});
