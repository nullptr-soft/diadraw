// The desktop app's native menu bar, built from the same menus the page draws (menuModel in
// menu-bar.ts): on macOS the application's menu bar, with the DiaDraw and Window menus macOS
// expects, and elsewhere each window's own menu bar. Choosing an item runs the same action as
// the page's menu. Only the desktop app loads this module.

import type { MenuEntry, MenuModel } from './menu-bar';
import { MENU_TITLES } from './menu-bar';
import { focused, isTyping, shownKeys } from './shortcuts';

/** Tauri's menu API, which is loaded only in the desktop app. */
type Tauri = typeof import('@tauri-apps/api/menu');
/** A native menu item that the app updates. */
type Item =
  | Awaited<ReturnType<Tauri['MenuItem']['new']>>
  | Awaited<ReturnType<Tauri['CheckMenuItem']['new']>>;

/** Runs a menu's action with its value, as a click on the page's menu does. */
export type RunAction = (action: string, value: string) => void;

/** The platform, for what its menu bar holds and how it shows shortcuts. */
export type MenuPlatform = 'mac' | 'windows' | 'linux';

/** The commands for what the canvas has selected, which a field may be about. */
const ON_SELECTION: ReadonlySet<string> = new Set(['group', 'ungroup', 'layer', 'place-by-layout']);

/**
 * Whether `action`, chosen in the menu, is to run now. The menu also gets the keys that a field
 * leaves, and Ctrl+Shift+G typed in a group's title is not for the group.
 */
export const runsNow = (action: string): boolean =>
  !ON_SELECTION.has(action) || !isTyping(focused());

/** The commands whose text editing macOS does through its own Edit menu items. */
const MAC_EDITING: Readonly<Record<string, 'Cut' | 'Copy' | 'Paste' | 'SelectAll'>> = {
  cut: 'Cut',
  copy: 'Copy',
  paste: 'Paste',
  'select-all': 'SelectAll',
};

const KEY_NAMES: Readonly<Record<string, string>> = {
  '=': 'Equal',
  '-': 'Minus',
  "'": 'Quote',
  '.': 'Period',
  ',': 'Comma',
  '/': 'Slash',
};

/**
 * The accelerator a native menu binds for the page's shortcut (`Ctrl+Shift+Z` becomes
 * `CmdOrCtrl+Shift+Z`), or undefined for one it should leave to the page: a key without Ctrl
 * (Delete, Shift+A) would take that key from text fields, and Ctrl+Space is Spotlight's on macOS.
 */
export function accelerator(key: string | undefined): string | undefined {
  if (!key) {
    return undefined;
  }
  const parts = key.split('+');
  // `Ctrl++` splits into an empty part and an empty key.
  const name = parts.pop() || '+';
  const ctrl = parts.includes('Ctrl');
  if ((!ctrl && !/^F\d{1,2}$/.test(name)) || name === 'Space') {
    return undefined;
  }
  const keyName = KEY_NAMES[name] ?? (name === '+' ? 'Plus' : name);
  return [
    ctrl ? 'CmdOrCtrl' : '',
    parts.includes('Alt') ? 'Alt' : '',
    parts.includes('Shift') ? 'Shift' : '',
    keyName,
  ]
    .filter(Boolean)
    .join('+');
}

/**
 * What a native item says. An item ticked as done (a tutorial taken to its end) says so in its
 * words: a native item with a tick is a switch, which the system flips when it is chosen.
 */
export const nativeLabel = (entry: MenuEntry & { kind: 'item' | 'check' | 'radio' }): string =>
  entry.kind === 'item' && entry.options?.done ? `${entry.label} ✓` : entry.label;

/** What a model's shape is, leaving out what changes from one moment to the next (enabled, ticked). */
const shape = (models: readonly MenuModel[]): string =>
  JSON.stringify(
    models.map((m) =>
      m.entries.map((e) =>
        e.kind === 'item'
          ? [e.action, nativeLabel(e), e.options?.value, e.options?.key]
          : e.kind === 'check'
            ? [e.action, e.label, e.key, e.options?.value]
            : e.kind === 'radio'
              ? [e.action, e.value, e.label]
              : e.kind === 'submenu'
                ? [e.name, e.label]
                : '-',
      ),
    ),
  );

/** Whether an entry can be chosen. */
const enabledOf = (e: MenuEntry): boolean =>
  e.kind === 'item' ? !e.options?.disabled : e.kind === 'check' ? !e.disabled : true;

/** Whether an entry is ticked; undefined for one that can't be. */
const checkedOf = (e: MenuEntry): boolean | undefined =>
  e.kind === 'check' || e.kind === 'radio' ? e.on : undefined;

/** A native menu bar that follows the page's menus. */
export class DesktopMenu {
  readonly #platform: MenuPlatform;
  readonly #run: RunAction;
  #shape = '';
  /** Each native item with the entry it was last given, to update only what changed. */
  #items: { item: Item; entry: MenuEntry }[] = [];
  #menu: Awaited<ReturnType<Tauri['Menu']['new']>> | undefined;
  #pending: readonly MenuModel[] | undefined;
  #busy = false;

  constructor(platform: MenuPlatform, run: RunAction) {
    this.#platform = platform;
    this.#run = run;
  }

  /** Brings the native menus up to `models`; calls made while one runs fold into the next. */
  update(models: readonly MenuModel[]): void {
    this.#pending = models;
    if (!this.#busy) {
      void this.#drain();
    }
  }

  /** On macOS, makes this window's menus the application's again (when the window comes to the front). */
  async activate(): Promise<void> {
    if (this.#platform === 'mac') {
      await this.#menu?.setAsAppMenu();
    }
  }

  /**
   * Applies the newest menus until none are waiting, one update at a time. A failure goes to the
   * console and ends the run; the next `update` starts another.
   */
  async #drain(): Promise<void> {
    this.#busy = true;
    try {
      while (this.#pending) {
        const models = this.#pending;
        this.#pending = undefined;
        await this.#apply(models);
      }
    } catch (error) {
      console.error('DiaDraw: cannot update the menu bar', error);
    } finally {
      this.#busy = false;
    }
  }

  /**
   * Brings the native menus up to `models`. When the entries are the same, only what is enabled and
   * ticked changes; otherwise the menus are built again.
   */
  async #apply(models: readonly MenuModel[]): Promise<void> {
    const next = shape(models);
    if (next !== this.#shape || !this.#menu) {
      await this.#build(models);
      this.#shape = next;
      return;
    }
    // The same entries #build made items for, in the same order.
    const entries = models.flatMap((m) =>
      m.entries.filter((e) => e.kind !== 'separator' && e.kind !== 'submenu'),
    );
    await Promise.all(
      this.#items.map(async (slot, n) => {
        const entry = entries[n];
        if (!entry) {
          return;
        }
        // Noted before the waits: an item chosen meanwhile is set back to what was last asked.
        const was = slot.entry;
        slot.entry = entry;
        try {
          const enabled = enabledOf(entry);
          if (enabled !== enabledOf(was)) {
            await slot.item.setEnabled(enabled);
          }
          const checked = checkedOf(entry);
          if (checked !== undefined && checked !== checkedOf(was) && 'setChecked' in slot.item) {
            await slot.item.setChecked(checked);
          }
        } catch (error) {
          if (slot.entry === entry) {
            slot.entry = was; // the next update asks again
          }
          throw error;
        }
      }),
    );
  }

  /**
   * Builds the native menus and installs them. macOS also gets its own DiaDraw and Window menus,
   * and its own items for Cut, Copy, Paste and Select All.
   */
  async #build(models: readonly MenuModel[]): Promise<void> {
    const tauri = await import('@tauri-apps/api/menu');
    const mac = this.#platform === 'mac';
    const byName = new Map(models.map((m) => [m.name, m]));
    const items: { item: Item; entry: MenuEntry }[] = [];
    // Native items for every entry, in the order of `models`, so that #apply finds them again.
    const made = new Map<
      MenuModel,
      (Item | Awaited<ReturnType<Tauri['PredefinedMenuItem']['new']>>)[]
    >();
    for (const model of models) {
      const list: (Item | Awaited<ReturnType<Tauri['PredefinedMenuItem']['new']>>)[] = [];
      for (const entry of model.entries) {
        if (entry.kind === 'separator') {
          list.push(await tauri.PredefinedMenuItem.new({ item: 'Separator' }));
          continue;
        }
        if (entry.kind === 'submenu') {
          // Placed when the parent menu is assembled below; a slot keeps the order.
          continue;
        }
        const native = await this.#item(tauri, entry);
        items.push({ item: native, entry });
        list.push(native);
      }
      made.set(model, list);
    }
    const submenu = async (
      model: MenuModel,
      title: string,
    ): Promise<Awaited<ReturnType<Tauri['Submenu']['new']>>> => {
      const list = made.get(model) ?? [];
      const children: NonNullable<Parameters<Tauri['Submenu']['new']>[0]['items']> = [];
      let n = 0;
      for (const entry of model.entries) {
        if (entry.kind === 'submenu') {
          const inner = byName.get(entry.name);
          if (inner) {
            children.push(await submenu(inner, entry.label));
          }
          continue;
        }
        const native = list[n++]!;
        // On macOS, Cut, Copy, Paste and Select All are macOS's own items, so that they work in
        // every text field; a key the page handles (the canvas's Copy) still goes to the page.
        if (mac && entry.kind === 'item' && MAC_EDITING[entry.action]) {
          children.push(await tauri.PredefinedMenuItem.new({ item: MAC_EDITING[entry.action]! }));
          continue;
        }
        children.push(native);
      }
      return tauri.Submenu.new({ text: title, items: children });
    };
    const top: Awaited<ReturnType<Tauri['Submenu']['new']>>[] = [];
    if (mac) {
      top.push(
        await tauri.Submenu.new({
          text: 'DiaDraw',
          items: [
            await tauri.MenuItem.new({
              text: 'About DiaDraw',
              action: () => this.#run('about', ''),
            }),
            await tauri.PredefinedMenuItem.new({ item: 'Separator' }),
            await tauri.PredefinedMenuItem.new({ item: 'Services' }),
            await tauri.PredefinedMenuItem.new({ item: 'Separator' }),
            await tauri.PredefinedMenuItem.new({ item: 'Hide' }),
            await tauri.PredefinedMenuItem.new({ item: 'HideOthers' }),
            await tauri.PredefinedMenuItem.new({ item: 'ShowAll' }),
            await tauri.PredefinedMenuItem.new({ item: 'Separator' }),
            await tauri.PredefinedMenuItem.new({ item: 'Quit' }),
          ],
        }),
      );
    }
    for (const title of MENU_TITLES) {
      const model = byName.get(title.toLowerCase());
      if (model) {
        top.push(await submenu(model, title));
      }
    }
    if (mac) {
      // macOS's Window menu, before Help as macOS orders them.
      const window = await tauri.Submenu.new({
        text: 'Window',
        items: [
          await tauri.PredefinedMenuItem.new({ item: 'Minimize' }),
          await tauri.PredefinedMenuItem.new({ item: 'Maximize' }),
          await tauri.PredefinedMenuItem.new({ item: 'Separator' }),
          await tauri.PredefinedMenuItem.new({ item: 'CloseWindow' }),
        ],
      });
      top.splice(top.length - 1, 0, window);
    }
    const menu = await tauri.Menu.new({ items: top });
    if (mac) {
      await menu.setAsAppMenu();
    } else {
      const { getCurrentWindow } = await import('@tauri-apps/api/window');
      await menu.setAsWindowMenu(getCurrentWindow());
    }
    this.#menu = menu;
    this.#items = items;
  }

  /**
   * The native item for an entry. macOS and Linux get its shortcut to act on; Windows only shows
   * it. Throws for a separator or a submenu.
   */
  async #item(tauri: Tauri, entry: MenuEntry): Promise<Item> {
    if (entry.kind === 'separator' || entry.kind === 'submenu') {
      throw new Error('not an item');
    }
    let made: Item | undefined;
    const value =
      entry.kind === 'radio'
        ? entry.value
        : // A switch has one too when it is one of several of a command (the Layer menu).
          (entry.options?.value ?? '');
    const action = () => {
      // The system ticks a switch as it is chosen. That is taken back first: when the command
      // changes nothing, no update would set it right, and an update of its own comes after
      // (the system takes the calls in the order they are made).
      const slot = this.#items.find((i) => i.item === made);
      const checked = slot && checkedOf(slot.entry);
      if (slot && checked !== undefined && 'setChecked' in slot.item) {
        void slot.item.setChecked(checked);
      }
      this.#run(entry.action, value);
    };
    const key =
      entry.kind === 'item' ? entry.options?.key : entry.kind === 'check' ? entry.key : undefined;
    // Windows shows the shortcut after a tab and leaves the key to the page, which handles it
    // already: a bound accelerator there would run some commands twice. macOS and Linux send a
    // key to the page first and to the menu only when the page leaves it.
    const windows = this.#platform === 'windows';
    const label = nativeLabel(entry);
    // `&` marks the letter that picks the item, and `&&` is one to read: a tag can hold it.
    const shown = label.replaceAll('&', '&&');
    const text = windows && key ? `${shown}\t${shownKeys(key)}` : shown;
    const bound = windows ? undefined : accelerator(key);
    const options = {
      text,
      action,
      enabled: enabledOf(entry),
      ...(bound && { accelerator: bound }),
    };
    if (entry.kind === 'check' || entry.kind === 'radio') {
      made = await tauri.CheckMenuItem.new({ ...options, checked: entry.on });
    } else {
      made = await tauri.MenuItem.new(options);
    }
    return made;
  }
}
