import { platform } from '@diadraw/web/canvas-help';
import { interactionGuide } from './interaction-guide';

/**
 * Shows the mouse and keyboard guide in a dialog. `openShortcuts` runs when the person asks for VS
 * Code's keyboard shortcuts. Does nothing while another dialog is open.
 */
export function showGuide(openShortcuts: () => void) {
  if (document.querySelector('dialog[open]')) {
    return;
  }
  const dialog = document.querySelector<HTMLDialogElement>('#guide-dialog')!;
  const body = dialog.querySelector('.gestures')!;
  body.replaceChildren();
  for (const { title, entries } of interactionGuide(platform())) {
    const heading = document.createElement('h3');
    heading.textContent = title;
    const rows = document.createElement('dl');
    for (const entry of entries) {
      const action = document.createElement('dt');
      action.textContent = entry.action;
      const keys = document.createElement('dd');
      keys.textContent = entry.keys;
      rows.append(action, keys);
    }
    body.append(heading, rows);
  }
  dialog.querySelector<HTMLButtonElement>('.shortcuts')!.onclick = () => {
    dialog.close();
    openShortcuts();
  };
  dialog.querySelector<HTMLButtonElement>('.close')!.onclick = () => dialog.close();
  dialog.showModal();
  body.scrollTop = 0;
}
