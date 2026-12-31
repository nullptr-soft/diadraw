import { canvasHelp, isApple } from '@diadraw/web/canvas-help';

/**
 * The web app's canvas guide for `platform`, as it applies to the preview: the canvas gestures
 * stay, and the shortcuts for panels and the rest of the window, which VS Code owns, become the
 * preview's own controls.
 */
export function interactionGuide(platform: string) {
  const modifier = isApple(platform) ? '⌘' : 'Ctrl+';
  return canvasHelp(platform).map(({ title, entries }) => {
    if (title === 'Panels') {
      return {
        title,
        entries: [
          { action: 'Add a shape', keys: 'Shift+A' },
          { action: 'Open the text editor', keys: 'Show source' },
          { action: 'Show or hide properties', keys: 'Properties' },
        ],
      };
    }
    const rows = entries.map((entry) => {
      switch (entry.action) {
        case 'Show the grid: drags line up with it':
          return { action: 'Snap to the grid', keys: 'Grid button' };
        case 'Size to fit the content':
          return { ...entry, keys: 'Double-click a corner' };
        // Ctrl+G is Go to Line in VS Code.
        case 'Group what is selected':
        case 'Dissolve the selected groups':
          return { ...entry, keys: 'Right-click' };
        // Alt+↑ and Alt+↓ move lines in the text editor.
        case 'Move an element up or down in the text':
        case 'Put a table row in the one above it, or take it out':
          return { ...entry, keys: 'Right-click' };
        case 'Edit properties':
          return { ...entry, keys: 'Select, then choose Properties' };
        default:
          return entry;
      }
    });
    if (title === 'Edit') {
      rows.push(
        { action: 'Copy, cut or paste shapes', keys: `${modifier}C / ${modifier}X / ${modifier}V` },
        { action: 'Duplicate shapes', keys: `${modifier}D` },
      );
    }
    return { title, entries: rows };
  });
}
