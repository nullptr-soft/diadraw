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
export function saveShortcuts(keys: Record<string, string>): void {
  try {
    localStorage.setItem(key, JSON.stringify(keys));
  } catch {
    /* Storage is optional. */
  }
}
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
