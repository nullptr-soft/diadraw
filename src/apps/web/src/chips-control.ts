import type { TemplateResult } from 'lit';
import { html, nothing } from 'lit';
import { createRef, ref } from 'lit/directives/ref.js';
import { LitFieldControl } from './lit-field';

let lists = 0;

/**
 * A field that holds a list: chips with a remove button, and a line that adds to them on Enter,
 * when it is left, or when a suggestion is picked. Backspace in the empty line removes the last.
 * What the chips are and how a change is told is up to the control (tags-control.ts,
 * selectors-control.ts).
 */
export abstract class ChipsControl extends LitFieldControl {
  readonly #list = `dd-chip-list-${++lists}`;
  readonly #input = createRef<HTMLInputElement>();

  constructor() {
    super();
    // A click beside the chips goes to the line.
    this.addEventListener('click', (e) => {
      if (e.target === this) {
        this.#input.value?.focus();
      }
    });
  }

  override connectedCallback(): void {
    super.connectedCallback();
    this.classList.add('dd-tags');
  }

  /** What the chips are now. */
  protected abstract chips(): readonly string[];

  /** Makes these the chips, or asks for them. */
  protected abstract keep(chips: readonly string[]): void;

  /** Adds what is typed in the line. `again` is false when it is only left. */
  protected abstract add(line: HTMLInputElement, again: boolean): void;

  /** The person changed what is in the line. */
  protected edited(): void {}

  /** Whether the line suggests a text. */
  protected abstract suggests(text: string): boolean;

  /** What the line suggests, as `<option>`s. */
  protected abstract options(): readonly TemplateResult[];

  /** What the empty line says. */
  protected abstract hint(): string;

  /** What a chip says under the pointer. */
  protected about(_chip: string): string {
    return '';
  }

  /** Whether a key adds what is typed. */
  protected ends(key: string): boolean {
    return key === 'Enter';
  }

  /** The line, once it is there. */
  protected get line(): HTMLInputElement | undefined {
    return this.#input.value;
  }

  /** Draws the chips and the line that adds to them. */
  protected override render() {
    const chips = this.chips();
    return html`<span class="dd-chips"
        >${chips.map(
          (chip) =>
            html`<span class="dd-chip" title=${this.about(chip) || nothing}
              >${chip}<button
                type="button"
                title="Remove ${chip}"
                aria-label="Remove ${chip}"
                @click=${() => this.keep(chips.filter((c) => c !== chip))}
              >
                ×
              </button></span
            >`,
        )}</span
      ><input
        ${ref(this.#input)}
        list=${this.#list}
        spellcheck="false"
        placeholder=${this.hint()}
        aria-label=${this.getAttribute('label') ?? nothing}
        @keydown=${this.#keydown}
        @input=${this.#picked}
        @change=${this.#changed}
      /><datalist id=${this.#list}>
        ${this.options()}
      </datalist>`;
  }

  /**
   * The keys of the line: one that ends it adds what is typed, Backspace in an empty line removes
   * the last chip, and Escape clears the line.
   */
  #keydown(e: KeyboardEvent): void {
    const line = e.target as HTMLInputElement;
    if (this.ends(e.key)) {
      e.preventDefault();
      e.stopPropagation();
      this.add(line, true);
    } else if (e.key === 'Backspace' && !line.value) {
      const chips = this.chips();
      if (chips.length) {
        this.keep(chips.slice(0, -1));
      }
    } else if (e.key === 'Escape') {
      e.stopPropagation();
      line.value = '';
      line.blur();
    }
  }

  /** Picking a suggestion adds it at once. */
  #picked(e: InputEvent): void {
    e.stopPropagation();
    this.edited();
    const line = e.target as HTMLInputElement;
    if (e.inputType === undefined || e.inputType === 'insertReplacementText') {
      if (this.suggests(line.value)) {
        this.add(line, true);
      }
    }
  }

  /** Adds what is typed when the line is left. */
  #changed(e: Event): void {
    e.stopPropagation();
    this.add(e.target as HTMLInputElement, false);
  }
}
