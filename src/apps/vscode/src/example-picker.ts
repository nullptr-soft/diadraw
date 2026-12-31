import type { ExampleGroup } from './examples';

/**
 * Shows the examples in a dialog, by group. `open` gets the name of the one chosen. Does nothing
 * while another dialog is open.
 */
export function showExamples(groups: ExampleGroup[], open: (name: string) => void) {
  if (document.querySelector('dialog[open]')) {
    return;
  }
  const dialog = document.querySelector<HTMLDialogElement>('#examples')!;
  const list = dialog.querySelector<HTMLElement>('.example-list')!;
  list.replaceChildren();
  for (const group of groups) {
    const section = document.createElement('section');
    const heading = document.createElement('h3');
    heading.textContent = group.label;
    section.append(heading);
    for (const entry of group.entries) {
      const button = document.createElement('button');
      button.textContent = entry.title;
      button.onclick = () => {
        dialog.close();
        open(entry.name);
      };
      section.append(button);
    }
    list.append(section);
  }
  dialog.querySelector<HTMLButtonElement>('header button')!.onclick = () => dialog.close();
  dialog.showModal();
  list.querySelector('button')?.focus();
}
