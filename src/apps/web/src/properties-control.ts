import { html } from 'lit';
import { live } from 'lit/directives/live.js';
import { repeat } from 'lit/directives/repeat.js';
import { propertyRows, propertyText } from './field-editors';
import { LitFieldControl, typingIn } from './lit-field';

/** A row of the table as it stands, typed in or not. */
interface PropertyRow {
  key: string;
  value: string;
}

/** The rows for a `key=value` text. */
const rowsOf = (text: string): PropertyRow[] =>
  propertyRows(text).map(([key, value]) => ({ key, value }));

/**
 * `<dd-props>`: the Properties field (`key=value` per line) as a key/value table with + and −.
 * A row without a key is not written, so a new row counts once its key is typed. A change is
 * written when a cell is left or on Enter; Escape puts the table back.
 */
export class PropertiesControl extends LitFieldControl {
  static override properties = { rows: { state: true } };

  /** The rows shown: the value's, plus what is being typed. */
  declare private rows: PropertyRow[];

  constructor() {
    super();
    this.rows = [];
  }

  /** The properties as `key=value` text, one for each line. */
  override get value(): string {
    return super.value;
  }

  /**
   * A new value replaces the rows, unless a cell is being typed in or the rows already say it (the
   * panel hands back what was just written): replacing them would drop the focus while Tab moves
   * from one cell to the next.
   */
  override set value(value: string) {
    super.value = value;
    if (!typingIn(this) && value !== this.#text()) {
      this.rows = rowsOf(value);
    }
  }

  override connectedCallback(): void {
    super.connectedCallback();
    this.classList.add('dd-props');
  }

  /** Draws a row for each property and the button that adds one. */
  protected override render() {
    return html`<div
        class="dd-rows"
        role="table"
        @input=${this.quiet}
        @change=${this.#changed}
        @keydown=${this.#keydown}
      >
        ${repeat(
          this.rows,
          (row) => row,
          (row) =>
            html`<div class="dd-row" role="row">
              <input
                class="dd-prop-key"
                .value=${live(row.key)}
                placeholder="key"
                spellcheck="false"
                aria-label="Key"
                @input=${(e: Event) => (row.key = (e.target as HTMLInputElement).value)}
              /><input
                class="dd-prop-value"
                .value=${live(row.value)}
                placeholder="value"
                aria-label="Value"
                @input=${(e: Event) => (row.value = (e.target as HTMLInputElement).value)}
              /><button
                type="button"
                class="dd-remove"
                title="Remove this property"
                aria-label="Remove this property"
                @click=${() => this.#remove(row)}
              >
                −
              </button>
            </div>`,
        )}
      </div>
      <button
        type="button"
        class="dd-add"
        title="Add a property"
        aria-label="Add a property"
        @click=${this.#add}
      >
        +
      </button>`;
  }

  /** The field's text as the rows say it. */
  #text(): string {
    return propertyText(this.rows.map((r) => [r.key, r.value] as const));
  }

  /** Writes the rows as the field's text. */
  #write(): void {
    this.commit(this.#text());
  }

  /** Writes the rows when a cell was changed. */
  #changed(e: Event): void {
    e.stopPropagation();
    if (!this.reverting) {
      this.#write();
    }
  }

  /**
   * The keys of a cell: Enter writes the table, and Escape puts the whole table back as the field's
   * text has it.
   */
  #keydown(e: KeyboardEvent): void {
    const cell = e.target as HTMLElement;
    if (e.key === 'Enter') {
      e.preventDefault();
      e.stopPropagation();
      this.#write();
      cell.blur();
    } else if (e.key === 'Escape') {
      e.stopPropagation();
      this.revert(cell);
      this.rows = rowsOf(this.text);
    }
  }

  /** Adds an empty row, with the focus in its key. */
  async #add(): Promise<void> {
    const row = { key: '', value: '' };
    this.rows = [...this.rows, row];
    await this.updateComplete;
    this.querySelector<HTMLInputElement>('.dd-row:last-child .dd-prop-key')?.focus();
  }

  /** Removes a row. */
  #remove(row: PropertyRow): void {
    this.rows = this.rows.filter((r) => r !== row);
    this.#write();
  }
}

customElements.define('dd-props', PropertiesControl);
