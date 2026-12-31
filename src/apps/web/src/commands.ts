import text from '../../../host/data/commands.txt?raw';
import { ARROW_KEYS } from './shortcuts';

// The commands of the app's menus, described once (src/host/data/commands.txt): what each is
// called, where it goes, its shortcut and when it can run
// (docs/decisions/menus-and-commands-are-described-once.md).

/** What choosing the command does: runs it, turns something on or off, opens a submenu, or puts a list's entries in the menu. */
export type CommandKind = 'run' | 'toggle' | 'submenu' | 'list';

/** When the command can run; the menu disables it otherwise. */
export type CommandWhen =
  'always' | 'one-element' | 'elements' | 'shapes' | 'groups' | 'one-line' | 'views';

/** The apps. */
export type App = 'mac' | 'gtk' | 'windows' | 'web';

/** One command of the menus. */
export interface Command {
  /** `add-port`: the app's action for it, and its control's automation id (`action.<id>`). */
  readonly id: string;
  readonly kind: CommandKind;
  /** `Add Port`, in Title Case. */
  readonly label: string;
  /** `Primary+Shift+Z`, or empty for none. */
  readonly shortcut: string;
  /** The Mac's when it differs (`Primary+?`, `-` for none), else empty. */
  readonly macShortcut: string;
  /** Windows's when it differs (`Primary+Y`, `-` for none), else empty. */
  readonly windowsShortcut: string;
  readonly when: CommandWhen;
  readonly apps: readonly App[];
  /** The tooltip, or empty. */
  readonly tip: string;
}

/** A menu: its title and its groups of commands, a separator between each two. */
export interface CommandMenu {
  readonly title: string;
  readonly groups: readonly (readonly Command[])[];
}

const KINDS: Readonly<Record<string, CommandKind>> = {
  do: 'run',
  switch: 'toggle',
  menu: 'submenu',
  items: 'list',
};
const WHENS: readonly CommandWhen[] = [
  'always',
  'one-element',
  'elements',
  'shapes',
  'groups',
  'one-line',
  'views',
];
const APPS: readonly App[] = ['mac', 'gtk', 'windows', 'web'];
const MODIFIERS = ['Primary', 'Shift', 'Alt', 'Ctrl'];
const NAMED_KEYS = ['=', "'", 'Plus', 'Minus', '?', 'Up', 'Down'];

/** `s` without ASCII blanks at either end, as the C++ reader trims. */
const trimAscii = (s: string): string => s.replace(/^[ \t\r\n]+|[ \t\r\n]+$/g, '');

/** Whether a shortcut can use this key: a letter, a digit, a named key or F1 to F12. */
const validKey = (key: string): boolean =>
  /^[A-Z0-9]$/.test(key) || NAMED_KEYS.includes(key) || /^F([1-9]|1[0-2])$/.test(key);

/** Whether `shortcut` is `-` (none) or modifiers and one key joined by `+`. */
function validShortcut(shortcut: string): boolean {
  if (shortcut === '-') {
    return true;
  }
  if (!shortcut) {
    return false;
  }
  const parts = shortcut.split('+');
  const key = parts.pop()!;
  return parts.every((m) => MODIFIERS.includes(m)) && validKey(key);
}

/**
 * The shortcut field: the shortcut, then ` | mac <keys>` and ` | windows <keys>` for the apps whose
 * own differs, each at most once (`-` there for none). Undefined when the field is malformed.
 */
function parseShortcut(field: string): { all: string; mac: string; windows: string } | undefined {
  const [first, ...rest] = field.split(' | ').map(trimAscii);
  if (first === undefined || !validShortcut(first)) {
    return undefined;
  }
  const out = { all: first === '-' ? '' : first, mac: '', windows: '' };
  for (const part of rest) {
    const space = part.indexOf(' ');
    const app = space < 0 ? part : part.slice(0, space);
    const keys = space < 0 ? '' : trimAscii(part.slice(space + 1));
    // A known app, once, with keys of its own: `-` (none there) only where the others have one.
    if (
      (app !== 'mac' && app !== 'windows') ||
      out[app] ||
      !validShortcut(keys) ||
      (keys === '-' && !out.all)
    ) {
      return undefined;
    }
    out[app] = keys;
  }
  return out;
}

/** The apps in a field of the command table, `all` or a list. Undefined when one is unknown. */
function parseApps(field: string): App[] | undefined {
  if (field === 'all') {
    return [...APPS];
  }
  const apps = field.split(',').map(trimAscii);
  if (!apps.every((a) => (APPS as readonly string[]).includes(a))) {
    return undefined;
  }
  return APPS.filter((a) => apps.includes(a));
}

/** One line of the command table. Undefined when a field is missing or wrong. */
function parseLine(line: string): Command | undefined {
  const fields = line.split('\t').map(trimAscii);
  if (fields.length !== 7) {
    return undefined;
  }
  const [id, kindName, label, shortcutField, whenName, appsField, tip] = fields as [
    string,
    string,
    string,
    string,
    string,
    string,
    string,
  ];
  const kind = Object.hasOwn(KINDS, kindName) ? KINDS[kindName] : undefined;
  const when = WHENS.find((w) => w === whenName);
  const apps = parseApps(appsField);
  const shortcut = parseShortcut(shortcutField);
  if (!id || !label || !kind || !when || !apps || !shortcut) {
    return undefined;
  }
  return {
    id,
    kind,
    label,
    shortcut: shortcut.all,
    macShortcut: shortcut.mac,
    windowsShortcut: shortcut.windows,
    when,
    apps,
    tip: tip === '-' ? '' : tip,
  };
}

/**
 * Reads the file's format: `# Menu` starts a menu, `---` a group, and every other line is
 * `id<TAB>kind<TAB>label<TAB>shortcut<TAB>when<TAB>apps<TAB>tip`. Blank lines, `//` comments,
 * malformed lines (a field missing or unknown, a duplicate id) and empty groups and menus are
 * skipped.
 */
export function parseCommands(source: string): CommandMenu[] {
  const menus: { title: string; groups: Command[][] }[] = [];
  const ids = new Set<string>();
  for (const raw of source.split('\n')) {
    const line = trimAscii(raw);
    if (!line || line.startsWith('//')) {
      continue;
    }
    if (line.startsWith('#')) {
      const title = trimAscii(line.slice(1));
      if (title) {
        menus.push({ title, groups: [[]] });
      }
      continue;
    }
    const menu = menus[menus.length - 1];
    if (!menu) {
      continue;
    }
    if (line === '---') {
      menu.groups.push([]);
      continue;
    }
    const command = parseLine(line);
    if (!command || ids.has(command.id)) {
      continue;
    }
    ids.add(command.id);
    menu.groups[menu.groups.length - 1]!.push(command);
  }
  return menus
    .map((m) => ({ title: m.title, groups: m.groups.filter((g) => g.length > 0) }))
    .filter((m) => m.groups.length > 0);
}

/** Every app's menus, from the table. */
export const commandMenus: readonly CommandMenu[] = parseCommands(text);

/** The menus as `app` shows them: its commands only, without the groups and menus left empty. */
export const menusOf = (app: App, menus: readonly CommandMenu[] = commandMenus): CommandMenu[] =>
  menus
    .map((m) => ({
      title: m.title,
      groups: m.groups
        .map((g) => g.filter((c) => c.apps.includes(app)))
        .filter((g) => g.length > 0),
    }))
    .filter((m) => m.groups.length > 0);

/**
 * The ids of `app`'s commands that run something (not a submenu or a list) for which `has` is
 * false: the commands the app has no action for.
 */
export const commandsWithout = (
  app: App,
  has: (id: string) => boolean,
  menus: readonly CommandMenu[] = commandMenus,
): string[] =>
  menusOf(app, menus)
    .flatMap((m) => m.groups.flat())
    .filter((c) => (c.kind === 'run' || c.kind === 'toggle') && !has(c.id))
    .map((c) => c.id);

/** What the app knows when it enables its menu items. */
export interface CommandState {
  /** Elements selected. */
  readonly elements: number;
  /** Lines selected. */
  readonly lines: number;
  /** Groups selected. */
  readonly groups?: number;
  /** The text cursor is on an element's name. */
  readonly elementAtCursor?: boolean;
  /** Views in the model. */
  readonly views?: number;
}

/** Whether `when` holds in `state`. */
export function commandEnabled(when: CommandWhen, state: CommandState): boolean {
  switch (when) {
    case 'always':
      return true;
    case 'one-element':
      return (
        (state.elements === 1 && state.lines === 0) ||
        (state.elements === 0 && (state.elementAtCursor ?? false))
      );
    case 'elements':
      return state.elements > 0;
    case 'shapes':
      return state.elements > 0 || (state.groups ?? 0) > 0;
    case 'groups':
      return (state.groups ?? 0) > 0;
    case 'one-line':
      return state.lines === 1 && state.elements === 0;
    case 'views':
      return (state.views ?? 1) > 1;
  }
}

/** `command`'s shortcut as a Mac (`⇧⌘Z`, from the Mac's shortcut when there is one) or a PC (`Ctrl+Shift+Z`) shows it; empty for none. */
export function shortcutText(command: Command, style: 'mac' | 'pc'): string {
  const shortcut = style === 'mac' && command.macShortcut ? command.macShortcut : command.shortcut;
  if (!shortcut || shortcut === '-') {
    return '';
  }
  const parts = shortcut.split('+');
  const key = parts.pop()!;
  const has = (m: string) => parts.includes(m);
  if (style === 'mac') {
    // The order macOS's menus show: ⌃⌥⇧⌘.
    const keyText = key === 'Plus' ? '+' : key === 'Minus' ? '−' : (ARROW_KEYS[key] ?? key);
    return (
      (has('Ctrl') ? '⌃' : '') +
      (has('Alt') ? '⌥' : '') +
      (has('Shift') ? '⇧' : '') +
      (has('Primary') ? '⌘' : '') +
      keyText
    );
  }
  const keyText = key === 'Plus' ? '+' : key === 'Minus' ? '-' : (ARROW_KEYS[key] ?? key);
  return (
    (has('Primary') || has('Ctrl') ? 'Ctrl+' : '') +
    (has('Shift') ? 'Shift+' : '') +
    (has('Alt') ? 'Alt+' : '') +
    keyText
  );
}

/**
 * `label` in sentence case, as the web app shows it: each word after the first that is in Title
 * Case (a capital, then no other) starts with a small letter instead. Words with no capital
 * (`draw.io`) or more than one (`DiaDraw`, `SVG`) stay.
 */
export const sentenceCase = (label: string): string =>
  label
    .split(' ')
    .map((word, i) =>
      i > 0 && /^[A-Z][^A-Z]*$/.test(word) ? word[0]!.toLowerCase() + word.slice(1) : word,
    )
    .join(' ');
