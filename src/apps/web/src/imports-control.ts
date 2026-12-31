import { html, nothing } from 'lit';
import type { PropertyDeclarations, PropertyValues } from 'lit';
import { live } from 'lit/directives/live.js';
import { repeat } from 'lit/directives/repeat.js';
import { actionId, importId, styleId } from './automation-ids';
import { parseImport } from './import-fields';
import type { ImportEdit, ImportFields } from './import-fields';
import { LightElement, typingIn } from './lit-field';
import { fileName } from './view-removal';

let lists = 0;

/** Whether nothing on the page has the focus. */
const noFocus = (): boolean => !document.activeElement || document.activeElement === document.body;

/**
 * `<dd-imports>`: the libraries and files a document imports as a list, each with a remove button,
 * a library with its alias and, when it does not come with DiaDraw, its versions. Every change
 * fires a bubbling `dd-import-update` whose detail is an ImportEdit; the app applies it and sets
 * `imports` again, so an edit it refuses leaves the fields as they were. A new import is written
 * once it has a name; `dd-import-cancel` says that the one sent is not wanted after all.
 */
export class ImportsControl extends LightElement {
  static override properties: PropertyDeclarations = {
    imports: { attribute: false },
    choices: { attribute: false },
    draft: { state: true },
  };

  /** What the document imports. */
  declare imports: readonly ImportFields[];
  /** The libraries the field for a new import suggests. */
  declare choices: readonly string[];
  /** The name of the import being added, which the text does not have yet. */
  declare private draft: string | undefined;
  /** The name of the import that was sent to the app, and how many had it already. */
  #sent: { readonly name: string; readonly had: number } | undefined;
  /** Where in the list an import was that the app was asked to remove, of how many. */
  #removed: { readonly at: number; readonly of: number } | undefined;
  /** Whether the import being added was written, so that its button gets the focus. */
  #added = false;
  /** Set while Escape takes the focus away, so that leaving the field does not write it. */
  #reverting = false;
  readonly #list = `dd-imports-${++lists}`;

  constructor() {
    super();
    this.imports = [];
    this.choices = [];
    this.draft = undefined;
  }

  override connectedCallback(): void {
    super.connectedCallback();
    this.classList.add('dd-blocks', 'dd-imports');
  }

  /** Once the document has the import being added, that is no draft. */
  protected override willUpdate(changed: PropertyValues<this>): void {
    const sent = this.#sent;
    if (changed.has('imports') && sent && this.#count(sent.name) > sent.had) {
      this.#sent = undefined;
      this.#added = this.draft !== undefined;
      this.draft = undefined;
    }
  }

  /**
   * After a draw: the button that started an import gets the focus back, and the button of the next
   * import that of a removed one, unless it went on.
   */
  protected override updated(changed: PropertyValues<this>): void {
    const removed = this.#removed;
    if (this.#added) {
      this.#added = false;
      if (noFocus()) {
        this.#button?.focus();
      }
    } else if (removed && changed.has('imports')) {
      this.#removed = undefined;
      if (this.#own.length < removed.of && noFocus()) {
        const rows = [
          ...this.querySelectorAll<HTMLButtonElement>('[data-import] .dd-remove:not(:disabled)'),
        ];
        // While an import is being added, its button is off and its name is there to go on in.
        const last = this.draft === undefined ? this.#button : this.#name;
        (rows[Math.min(removed.at, rows.length - 1)] ?? last)?.focus();
      }
    }
  }

  /** The imports that the document writes itself. */
  get #own(): readonly ImportFields[] {
    return this.imports.filter((i) => i.declaredIn === '');
  }

  /** How many imports of the document's own have this name. */
  #count(name: string): number {
    return this.#own.filter((i) => i.name === name).length;
  }

  /** The button that starts an import. */
  get #button(): HTMLButtonElement | null {
    return this.querySelector<HTMLButtonElement>(`[id="${actionId('add-import')}"]`);
  }

  /** The field for the name of the import being added. */
  get #name(): HTMLInputElement | null {
    return this.querySelector<HTMLInputElement>(`[id="${styleId('newImportName')}"]`);
  }

  /** Draws each import and the one being added. */
  protected override render() {
    const { draft } = this;
    // A library keeps its row under a new alias, so the field with the focus stays.
    const seen = new Map<string, number>();
    const rows = this.imports.map((i) => {
      const n = seen.get(i.name) ?? 0;
      seen.set(i.name, n + 1);
      return { import: i, key: `${i.name}#${n}` };
    });
    return html`<datalist id=${this.#list}>
        ${this.choices.map((name) => html`<option value=${name}></option>`)}
      </datalist>
      <div class="dd-block-list" @change=${(e: Event) => e.stopPropagation()}>
        ${repeat(
          rows,
          (row) => row.key,
          (row) => this.#row(row.import),
        )}
        ${draft === undefined ? nothing : this.#draft(draft)}
      </div>
      <button
        type="button"
        class="dd-add-block"
        id=${actionId('add-import')}
        ?disabled=${draft !== undefined}
        @click=${this.#add}
      >
        Add import
      </button>`;
  }

  /** One import: its name, and a library's alias and versions. */
  #row(item: ImportFields) {
    const inherited = item.declaredIn !== '';
    const where = inherited ? `Imported in ${fileName(item.declaredIn)}: change it there` : nothing;
    // A built-in library comes in one version, but the text can still ask for some.
    const versions = !item.file && (!item.builtin || item.version !== '');
    return html`<div class="dd-block" data-import=${item.id}>
      <div class="dd-block-head">
        <code class="dd-import-name" title=${item.file ? 'A file of the model' : 'A library'}
          >${item.name}</code
        ><button
          type="button"
          class="dd-remove"
          id=${importId(`${item.id}.remove`)}
          title=${inherited ? where : 'Remove this import'}
          aria-label="Remove the import of ${item.name}"
          ?disabled=${inherited}
          @click=${() => this.#remove(item)}
        >
          −
        </button>
      </div>
      ${
        inherited || !item.found
          ? html`<span class="dd-block-summary"
              >${inherited ? `from ${fileName(item.declaredIn)}` : 'not installed here'}</span
            >`
          : nothing
      }
      ${
        item.file
          ? nothing
          : html`<div class="dd-kind-fields">
              ${this.#field(item, 'alias', 'Alias', 'as …, in the import', '')}
              ${
                versions
                  ? this.#field(item, 'version', 'Versions', `"${item.name}@…"`, 'any, or ^1.2')
                  : nothing
              }
            </div>`
      }
    </div>`;
  }

  /** Asks for an import to go. */
  #remove(item: ImportFields): void {
    const own = this.#own;
    this.#removed = { at: own.indexOf(item), of: own.length };
    this.#send({ type: 'remove', id: item.id, file: item.file });
  }

  /** A field of a library. */
  #field(
    item: ImportFields,
    key: 'alias' | 'version',
    label: string,
    dsl: string,
    placeholder: string,
  ) {
    const id = importId(`${item.id}.${key}`);
    return html`<label
      ><span title="In the text: ${dsl}">${label}</span
      ><input
        id=${id}
        aria-label="${label} of ${item.name}"
        placeholder=${placeholder}
        spellcheck="false"
        ?readonly=${item.declaredIn !== ''}
        .value=${live(this.#typed(id, item[key]))}
        @change=${this.#changed((value) => {
          if (value !== item[key]) {
            this.#send({ type: key, id: item.id, value });
          }
        })}
        @keydown=${this.#keydown}
    /></label>`;
  }

  /** The import being added: leaving its name writes it. */
  #draft(name: string) {
    const id = styleId('newImportName');
    return html`<div class="dd-block" data-import-draft>
      <div class="dd-block-head">
        <input
          class="dd-selector"
          id=${id}
          aria-label="Library or file to import"
          title="In the text: import &quot;…&quot;"
          placeholder="uml, or people.draw"
          list=${this.#list}
          spellcheck="false"
          .value=${live(this.#typed(id, name))}
          @change=${this.#changed((value) => {
            this.draft = value;
            if (value) {
              const { name: sent } = parseImport(value);
              this.#sent = { name: sent, had: this.#count(sent) };
              this.#send({ type: 'add', name: value });
            }
          })}
          @keydown=${(e: KeyboardEvent) => {
            if (e.key === 'Escape' && !(e.target as HTMLInputElement).value && !name) {
              e.stopPropagation();
              void this.#drop();
            } else {
              this.#keydown(e);
              if (e.key === 'Enter') {
                void this.#stay(e.target as HTMLInputElement);
              }
            }
          }}
        /><button
          type="button"
          class="dd-remove"
          title="Do not add it"
          aria-label="Do not add an import"
          @click=${this.#drop}
        >
          −
        </button>
      </div>
    </div>`;
  }

  /** What a field shows: what is being typed in it, else `value`. */
  #typed(id: string, value: string): string {
    const input = this.querySelector<HTMLInputElement>(`[id="${id}"]`);
    return input && typingIn(input) ? input.value : value;
  }

  /** A listener that hands on what a field was changed to, unless Escape left it. */
  #changed(change: (value: string) => void) {
    return (e: Event): void => {
      e.stopPropagation();
      if (!this.#reverting) {
        change((e.target as HTMLInputElement).value.trim());
      }
    };
  }

  /** The keys of a field: Enter applies it, and Escape puts back what it was. */
  #keydown = (e: KeyboardEvent): void => {
    const input = e.target as HTMLInputElement;
    if (e.key === 'Enter') {
      e.preventDefault();
      e.stopPropagation();
      input.blur();
    } else if (e.key === 'Escape') {
      e.stopPropagation();
      this.#reverting = true;
      input.blur();
      this.#reverting = false;
      this.requestUpdate();
    }
  };

  /** Starts an import, with the focus in its name. */
  #add = async (): Promise<void> => {
    this.draft = '';
    await this.updateComplete;
    this.#name?.focus();
  };

  /** Puts the focus back in the name of an import that is not added yet, as when it is refused. */
  async #stay(name: HTMLInputElement): Promise<void> {
    await this.updateComplete;
    if (name.isConnected && noFocus()) {
      name.focus();
    }
  }

  /** Adds no import after all, and goes back to the button that started it. */
  #drop = async (): Promise<void> => {
    this.draft = undefined;
    if (this.#sent) {
      this.#sent = undefined;
      this.dispatchEvent(new CustomEvent('dd-import-cancel', { bubbles: true }));
    }
    await this.updateComplete;
    this.#button?.focus();
  };

  /** Asks the app for an edit, and shows the imports as they are after it. */
  #send(edit: ImportEdit): void {
    this.dispatchEvent(new CustomEvent('dd-import-update', { detail: edit, bubbles: true }));
    this.requestUpdate();
  }
}

customElements.define('dd-imports', ImportsControl);
