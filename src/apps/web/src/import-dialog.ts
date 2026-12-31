import { formats } from './import-formats';
import { html } from 'lit';
import type { PropertyDeclarations } from 'lit';
import { createRef, ref } from 'lit/directives/ref.js';
import { fileTile } from './file-tile';
import { i } from './menu-bar';
import { closeOnBackdrop } from './help';
import { LightElement } from './lit-field';

// File › Import… in the web app: what it reads, and whether a draw.io file keeps its drawio.*
// properties, then the file picker. The choice is the person's preference, kept in the browser.

export { formats } from './import-formats';

/** A format that can be imported. */
type Format = keyof typeof formats;

const KEY = 'diadraw.import.drawioProperties';

/** Storage that may be missing or throw (private windows, blocked site data). */
type Store = Pick<Storage, 'getItem' | 'setItem'> | undefined;

/** The browser's storage, or undefined where it is blocked. */
function store(): Store {
  try {
    return globalThis.localStorage;
  } catch {
    return undefined;
  }
}

/** Whether imports keep draw.io's properties: yes unless the person turned it off. */
export function readKeepDrawio(from: Store = store()): boolean {
  try {
    return from?.getItem(KEY) !== 'drop';
  } catch {
    return true;
  }
}

/** Records whether imports keep draw.io's properties. */
export function writeKeepDrawio(keep: boolean, to: Store = store()): void {
  try {
    to?.setItem(KEY, keep ? 'keep' : 'drop');
  } catch {
    // Not kept: the next import keeps them, the default.
  }
}

/**
 * `<dd-import>`: the Import dialog. `show()` opens it; **Choose file…** closes it and fires
 * `dd-import-choose` with `drawioProperties` (`keep` or `drop`), for the app to open the picker
 * (the click is the user activation the picker needs).
 */
export class ImportDialog extends LightElement {
  static override properties: PropertyDeclarations = {
    keep: { state: true },
    format: { state: true },
  };

  declare private format: Format | undefined;
  declare private keep: boolean;
  readonly #dialog = createRef<HTMLDialogElement>();

  constructor() {
    super();
    this.keep = readKeepDrawio();
  }

  /**
   * Draws the dialog: the formats, the choice for draw.io's properties, and the button that asks
   * for the file.
   */
  protected override render() {
    return html`<dialog
      ${ref(this.#dialog)}
      class="editor-dialog file-dialog"
      aria-labelledby="dd-import-title"
      @click=${closeOnBackdrop}
    >
      <form method="dialog" class="modal-head">
        <h2 id="dd-import-title">Import diagram</h2>
        <button type="submit" class="tool" aria-label="Close">${i('close')}</button>
      </form>
      <div class="modal-body">
        <div class="tiles" role="group" aria-label="Import format">
          ${(Object.keys(formats) as Format[]).map((format) =>
            fileTile(format, format, this.format === format, () => {
              this.format = format;
            }),
          )}
        </div>
        <div class="import-option" ?hidden=${this.format !== 'draw.io'}>
          <label>
            <input
              type="checkbox"
              id="import-keep-drawio"
              .checked=${this.keep}
              @change=${(e: Event) => {
                this.keep = (e.target as HTMLInputElement).checked;
                writeKeepDrawio(this.keep);
              }}
            />
            Keep draw.io properties
          </label>
          <p>
            Keep cell ids, styles and layers as <code>drawio.*</code> properties for a
            trip back to draw.io.
          </p>
        </div>
        <div class="file-actions">
          <button type="button" class="tool" @click=${() => this.#dialog.value?.close()}>
            Cancel
          </button>
          <button
            type="button"
            class="tool primary"
            id="import-choose"
            ?disabled=${!this.format}
            @click=${this.#choose}
          >
            Choose file…
          </button>
        </div>
      </div>
    </dialog>`;
  }

  /** Opens the dialog. */
  show(): void {
    this.format = undefined;
    this.keep = readKeepDrawio();
    const dialog = this.#dialog.value;
    if (dialog && !dialog.open) {
      dialog.showModal();
    }
  }

  /** Closes the dialog and asks the app for a file of the chosen format. */
  #choose(): void {
    if (!this.format) {
      return;
    }
    this.#dialog.value?.close();
    this.dispatchEvent(
      new CustomEvent('dd-import-choose', {
        detail: {
          extensions: formats[this.format],
          drawioProperties: this.keep ? 'keep' : 'drop',
        },
        bubbles: true,
      }),
    );
  }
}

customElements.define('dd-import', ImportDialog);
