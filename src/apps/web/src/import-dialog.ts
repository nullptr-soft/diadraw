import { html } from 'lit';
import type { PropertyDeclarations } from 'lit';
import { createRef, ref } from 'lit/directives/ref.js';
import { closeOnBackdrop } from './help';
import { LightElement } from './lit-field';

// File › Import… in the web app: what it reads, and whether a draw.io file keeps its drawio.*
// properties, then the file picker. The choice is the person's preference, kept in the browser.

const KEY = 'diadraw.import.drawioProperties';

/** Storage that may be missing or throw (private windows, blocked site data). */
type Store = Pick<Storage, 'getItem' | 'setItem'> | undefined;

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
  };

  declare private keep: boolean;
  readonly #dialog = createRef<HTMLDialogElement>();

  constructor() {
    super();
    this.keep = readKeepDrawio();
  }

  protected override render() {
    return html`<dialog
      ${ref(this.#dialog)}
      aria-labelledby="dd-import-title"
      @click=${closeOnBackdrop}
    >
      <form method="dialog" class="import-head">
        <h2 id="dd-import-title">Import</h2>
        <button type="submit" aria-label="Close">✕</button>
      </form>
      <p>
        Opens a Mermaid, PlantUML, Structurizr, draw.io, BPMN, DMN or CMMN file as a new DiaDraw
        diagram. Nothing is written back to the file.
      </p>
      <label class="import-option">
        <input
          type="checkbox"
          id="import-keep-drawio"
          .checked=${this.keep}
          @change=${(e: Event) => {
            this.keep = (e.target as HTMLInputElement).checked;
            writeKeepDrawio(this.keep);
          }}
        />
        <span>
          Keep draw.io properties
          <small
            >draw.io's style string, layers and the like, as <code>drawio.*</code> properties.
            <code>drawio.id</code> stays either way.</small
          >
        </span>
      </label>
      <div class="import-actions">
        <button type="button" class="tool" @click=${() => this.#dialog.value?.close()}>
          Cancel
        </button>
        <button type="button" class="tool primary" id="import-choose" @click=${this.#choose}>
          Choose file…
        </button>
      </div>
    </dialog>`;
  }

  /** Opens the dialog. */
  show(): void {
    this.keep = readKeepDrawio();
    const dialog = this.#dialog.value;
    if (dialog && !dialog.open) {
      dialog.showModal();
    }
  }

  #choose(): void {
    this.#dialog.value?.close();
    this.dispatchEvent(
      new CustomEvent('dd-import-choose', {
        detail: { drawioProperties: this.keep ? 'keep' : 'drop' },
        bubbles: true,
      }),
    );
  }
}

customElements.define('dd-import', ImportDialog);
