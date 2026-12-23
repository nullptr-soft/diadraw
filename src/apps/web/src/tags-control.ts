import { html } from 'lit';
import { createRef, ref } from 'lit/directives/ref.js';
import { joinTags, splitTags } from './field-editors';
import { LitFieldControl } from './lit-field';

let lists = 0;

/**
 * `<dd-tags>`: tags as chips with a remove button, and a field that adds one on Enter or a comma,
 * suggesting the tags the document uses (`suggestions`). Its value is `external, legacy`.
 */
export class TagsControl extends LitFieldControl {
  static override properties = { suggestions: { attribute: false } };

  /** What the field suggests: the tags (or classifiers) the document uses. */
  declare suggestions: readonly string[];
  readonly #list = `dd-tag-list-${++lists}`;
  readonly #input = createRef<HTMLInputElement>();

  constructor() {
    super();
    this.suggestions = [];
    // A click beside the chips goes to the field.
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

  protected override render() {
    return html`<span class="dd-chips"
        >${splitTags(this.text).map(
          (tag) =>
            html`<span class="dd-chip"
              >${tag}<button
                type="button"
                title="Remove ${tag}"
                aria-label="Remove ${tag}"
                @click=${() => this.commit(joinTags(splitTags(this.text).filter((t) => t !== tag)))}
              >
                ×
              </button></span
            >`,
        )}</span
      ><input
        ${ref(this.#input)}
        list=${this.#list}
        spellcheck="false"
        placeholder=${this.getAttribute('placeholder') ?? 'add a tag'}
        @keydown=${this.#keydown}
        @input=${this.#picked}
        @change=${this.#changed}
      /><datalist id=${this.#list}>
        ${this.suggestions.map((tag) => html`<option value=${tag}></option>`)}
      </datalist>`;
  }

  /** Adds the tags typed in the field and empties it. */
  #add(input: HTMLInputElement): void {
    const typed = splitTags(input.value);
    input.value = '';
    if (typed.length) {
      this.commit(joinTags(splitTags(`${this.text},${typed.join(',')}`)));
    }
  }

  #keydown(e: KeyboardEvent): void {
    const input = e.target as HTMLInputElement;
    if (e.key === 'Enter' || e.key === ',') {
      e.preventDefault();
      e.stopPropagation();
      this.#add(input);
    } else if (e.key === 'Backspace' && !input.value) {
      this.commit(joinTags(splitTags(this.text).slice(0, -1)));
    } else if (e.key === 'Escape') {
      e.stopPropagation();
      input.value = '';
      input.blur();
    }
  }

  /** Picking a suggestion adds it at once. */
  #picked(e: InputEvent): void {
    e.stopPropagation();
    const input = e.target as HTMLInputElement;
    if (e.inputType === undefined || e.inputType === 'insertReplacementText') {
      if (this.suggestions.includes(input.value)) {
        this.#add(input);
      }
    }
  }

  #changed(e: Event): void {
    e.stopPropagation();
    this.#add(e.target as HTMLInputElement);
  }
}

customElements.define('dd-tags', TagsControl);
