import type { PropertyDeclarations } from 'lit';
import { html } from 'lit';
import { createRef, ref } from 'lit/directives/ref.js';
import type { Choice } from './field-editors';
import { LitFieldControl } from './lit-field';

let lists = 0;

/**
 * `<dd-selectors>`: what a view lists or leaves out, as chips with a remove button, and a field
 * that adds what is typed on Enter. Its value is a selector a line, as the text writes them
 * (`shop.web`, `container tag "old"`).
 *
 * It asks for a change and shows it once it has its new `value`: what the diagram has no name for
 * is refused by the app, and then stays in the field to be corrected.
 */
export class SelectorsControl extends LitFieldControl {
  static override properties: PropertyDeclarations = {
    suggestions: { attribute: false },
    offering: { state: true },
  };

  /** What the field suggests (view-contents.ts). */
  declare suggestions: readonly Choice[];
  /** Whether the suggestions are there: only while the field is used, for a diagram has many. */
  declare private offering: boolean;
  readonly #list = `dd-selector-list-${++lists}`;
  readonly #input = createRef<HTMLInputElement>();
  /** The value asked for, while the change is told. */
  #asked: string | undefined;
  /** What was typed when a change was last asked for: leaving the field does not ask again. */
  #tried = '';

  constructor() {
    super();
    this.suggestions = [];
    this.offering = false;
    // A click beside the chips goes to the field.
    this.addEventListener('click', (e) => {
      if (e.target === this) {
        this.#input.value?.focus();
      }
    });
  }

  override get value(): string {
    return this.#asked ?? super.value;
  }

  override set value(value: string) {
    if (value !== super.value) {
      this.#tried = '';
      if (this.#input.value) {
        this.#input.value.value = '';
      }
    }
    super.value = value;
  }

  override connectedCallback(): void {
    super.connectedCallback();
    this.classList.add('dd-tags');
  }

  protected override render() {
    const listed = this.#listed();
    const names = new Map(
      listed.length ? this.suggestions.map((s) => [s.value, s.label] as const) : [],
    );
    return html`<span class="dd-chips"
        >${listed.map(
          (selector) =>
            html`<span class="dd-chip" title=${names.get(selector) ?? ''}
              >${selector}<button
                type="button"
                title="Remove ${selector}"
                aria-label="Remove ${selector}"
                @click=${() => this.#ask(listed.filter((s) => s !== selector))}
              >
                ×
              </button></span
            >`,
        )}</span
      ><input
        ${ref(this.#input)}
        list=${this.#list}
        spellcheck="false"
        placeholder="add a name, kind or tag"
        aria-label=${this.getAttribute('label') ?? 'Add'}
        @focus=${() => {
          this.offering = true;
        }}
        @blur=${() => {
          this.offering = false;
        }}
        @keydown=${this.#keydown}
        @input=${this.#picked}
        @change=${this.#changed}
      /><datalist id=${this.#list}>
        ${
          this.offering
            ? this.suggestions
                .filter((s) => !listed.includes(s.value))
                .map((s) => html`<option value=${s.value} label=${s.label}></option>`)
            : ''
        }
      </datalist>`;
  }

  #listed(): string[] {
    return super.value.split('\n').filter(Boolean);
  }

  /** Tells the panel the lines the person wants. */
  #ask(lines: readonly string[]): void {
    this.#asked = lines.join('\n');
    this.dispatchEvent(new Event('change', { bubbles: true }));
    this.#asked = undefined;
  }

  #add(input: HTMLInputElement): void {
    const typed = input.value.trim();
    const listed = this.#listed();
    if (!typed || typed === this.#tried) {
      return;
    }
    if (listed.includes(typed)) {
      input.value = '';
      return;
    }
    this.#tried = typed;
    this.#ask([...listed, typed]);
  }

  #keydown(e: KeyboardEvent): void {
    const input = e.target as HTMLInputElement;
    if (e.key === 'Enter') {
      e.preventDefault();
      e.stopPropagation();
      this.#tried = '';
      this.#add(input);
    } else if (e.key === 'Backspace' && !input.value) {
      this.#ask(this.#listed().slice(0, -1));
    } else if (e.key === 'Escape') {
      e.stopPropagation();
      input.value = '';
      input.blur();
    }
  }

  /** Picking a suggestion adds it at once. */
  #picked(e: InputEvent): void {
    e.stopPropagation();
    this.#tried = '';
    const input = e.target as HTMLInputElement;
    if (e.inputType === undefined || e.inputType === 'insertReplacementText') {
      if (this.suggestions.some((s) => s.value === input.value)) {
        this.#add(input);
      }
    }
  }

  #changed(e: Event): void {
    e.stopPropagation();
    this.#add(e.target as HTMLInputElement);
  }
}

customElements.define('dd-selectors', SelectorsControl);
