/** Keyboard equivalents shared by the menus, the shortcut editor and the app. */
export const bindings: Record<string, string> = {
  new: 'Ctrl+N',
  open: 'Ctrl+O',
  save: 'Ctrl+S',
  'save-as': 'Ctrl+Shift+S',
  undo: 'Ctrl+Z',
  redo: 'Ctrl+Shift+Z',
  cut: 'Ctrl+X',
  copy: 'Ctrl+C',
  paste: 'Ctrl+V',
  duplicate: 'Ctrl+D',
  delete: 'Delete',
  'select-all': 'Ctrl+A',
  group: 'Ctrl+G',
  ungroup: 'Ctrl+Shift+G',
  'move-up': 'Alt+ArrowUp',
  'move-down': 'Alt+ArrowDown',
  rename: 'F2',
  'add-shape': 'Shift+A',
  format: 'Alt+Shift+F',
  complete: 'Ctrl+Space',
  'quick-fix': 'Ctrl+.',
  'zoom-fit': 'Ctrl+Shift+H',
  'text-pane': 'Ctrl+B',
  fit: 'Ctrl+Alt+=',
  present: 'Ctrl+Enter',
  help: 'F1',
  'zoom-in': 'Ctrl+=',
  'zoom-out': 'Ctrl+-',
  'zoom-actual': 'Ctrl+0',
  'properties-panel': 'Ctrl+Alt+B',
  grid: "Ctrl+'",
  export: '',
  share: '',
  examples: '',
  import: '',
  'diagram-properties': '',
  'rename-diagram': '',
  'edit-label': '',
  connect: '',
  'add-port': '',
  'remove-from-view': '',
  reverse: '',
  style: '',
  'open-inside': '',
  check: '',
  appearance: '',
};
const key = 'diadraw.shortcuts';
/** How the menus show the arrow keys, by their names less the browser's `Arrow`. */
export const ARROW_KEYS: Readonly<Record<string, string>> = {
  Up: '↑',
  Down: '↓',
  Left: '←',
  Right: '→',
};
/** The shortcut of each command: the person's own, or else the default. */
export function shortcuts(): Record<string, string> {
  try {
    const saved: Record<string, string> = JSON.parse(localStorage.getItem(key) ?? '{}');
    return Object.fromEntries(
      Object.entries(bindings).map(([id, fallback]) => [
        id,
        typeof saved[id] === 'string' ? saved[id] : fallback,
      ]),
    );
  } catch {
    return { ...bindings };
  }
}
/** Remembers the person's shortcuts. */
export function saveShortcuts(keys: Record<string, string>): void {
  try {
    localStorage.setItem(key, JSON.stringify(keys));
  } catch {
    /* Storage is optional. */
  }
}
/**
 * The key pressed, with its modifiers, as shortcuts are written: `Ctrl+Shift+A`, where Ctrl also
 * stands for ⌘. Empty for a modifier key on its own and while AltGr is held.
 */
export function chord(e: KeyboardEvent): string {
  if (['Control', 'Alt', 'Shift', 'Meta'].includes(e.key) || e.getModifierState('AltGraph')) {
    return '';
  }
  const name = e.code === 'Space' ? 'Space' : e.key.length === 1 ? e.key.toUpperCase() : e.key;
  return [
    e.ctrlKey || e.metaKey ? 'Ctrl' : '',
    e.altKey ? 'Alt' : '',
    e.shiftKey ? 'Shift' : '',
    name,
  ]
    .filter(Boolean)
    .join('+');
}

/** A shortcut as the menus show it: `Alt+↑` for `Alt+ArrowUp`. */
export const shownKeys = (key: string): string =>
  key.replace(/Arrow(Up|Down|Left|Right)$/, (_, way: string) => ARROW_KEYS[way]!);

/** Whether a key pressed on `target` types text: in a field, the text pane or a canvas label. */
export const isTyping = (target: EventTarget | null | undefined): boolean =>
  target instanceof Element &&
  !!target.closest(
    'input, textarea, select, [contenteditable=""], [contenteditable="true"], dd-text',
  );

/** What has the focus: inside a component, such as the canvas, the part of it that does. */
export function focused(): Element | null {
  let at = document.activeElement;
  while (at?.shadowRoot?.activeElement) {
    at = at.shadowRoot.activeElement;
  }
  return at;
}
