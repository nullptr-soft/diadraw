import { importFormats, type ImportFormat } from './import-plan';

/** Only the choice crosses the webview boundary. VS Code owns file selection and reads. */
export function showImport(keep: boolean, choose: (format: ImportFormat, keep: boolean) => void) {
  if (document.querySelector('dialog[open]')) {
    return;
  }
  const dialog = document.createElement('dialog');
  dialog.id = 'import-diagram';
  dialog.setAttribute('aria-labelledby', 'import-title');
  dialog.innerHTML = `<header>
    <strong id="import-title">Import diagram</strong>
    <button aria-label="Close Import">×</button>
  </header>
  <div class="import-formats" role="group" aria-label="Import format"></div>
  <div class="import-options" hidden>
    <label><input type="checkbox">Keep draw.io properties</label>
    <p>Keep cell ids, styles and layers as <code>drawio.*</code> properties for a trip back to draw.io.</p>
  </div>
  <footer>
    <button class="cancel">Cancel</button>
    <button class="choose" disabled>Choose File…</button>
  </footer>`;
  const options = dialog.querySelector<HTMLElement>('.import-options')!;
  const checkbox = dialog.querySelector('input')!;
  checkbox.checked = keep;
  const submit = dialog.querySelector<HTMLButtonElement>('.choose')!;
  const tiles = dialog.querySelector('.import-formats')!;
  let selected: ImportFormat | undefined;
  for (const name of Object.keys(importFormats) as ImportFormat[]) {
    const tile = document.createElement('button');
    tile.textContent = name;
    const hint = document.createElement('span');
    hint.textContent = importFormats[name].join(' ');
    tile.append(hint);
    tile.setAttribute('aria-pressed', 'false');
    tile.onclick = () => {
      selected = name;
      for (const button of tiles.children) {
        button.setAttribute('aria-pressed', String(button === tile));
      }
      options.hidden = name !== 'draw.io';
      submit.disabled = false;
    };
    tiles.append(tile);
  }
  for (const cancel of dialog.querySelectorAll<HTMLButtonElement>('header button,.cancel')) {
    cancel.onclick = () => dialog.close();
  }
  submit.onclick = () => {
    if (!selected) {
      return;
    }
    dialog.close();
    choose(selected, checkbox.checked);
  };
  dialog.onclose = () => dialog.remove();
  document.body.append(dialog);
  dialog.showModal();
  tiles.querySelector('button')?.focus();
}
