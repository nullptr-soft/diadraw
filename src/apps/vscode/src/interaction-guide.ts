import { canvasHelp, isApple } from '@diadraw/web/canvas-help';

// VS Code owns panel and workbench shortcuts. Keep the shared canvas gestures
// and replace the web app's shell bindings with the actual preview controls.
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
