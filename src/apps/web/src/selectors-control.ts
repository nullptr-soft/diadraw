import type { PropertyDeclarations, PropertyValues } from 'lit';
import { html } from 'lit';
import { ChipsControl } from './chips-control';
import type { Choice } from './field-editors';

/**
 * `<dd-selectors>`: what a view lists or leaves out, or what a box goes around, as chips with a
 * remove button, and a field that adds what is typed on Enter. Its value is a selector a line, as
 * the text writes them (`shop.web`, `container tag "old"`).
 *
 * It asks for a change and shows it once it has its new `value`: what the diagram has no name for
 * is refused by the app, and then stays in the field to be corrected.
 */
export class SelectorsControl extends ChipsControl {
  static override properties: PropertyDeclarations = {
    suggestions: { attribute: false },
    adds: {},
    offering: { state: true },
  };

  /** What the field suggests (view-contents.ts). */
  declare suggestions: readonly Choice[];
  /** What the empty line says can be added. */
  declare adds: string;
  /** Whether the suggestions are there: only while the field is used, for a diagram has many. */
  declare private offering: boolean;
  /** What each suggestion is called. */
  #names: ReadonlyMap<string, string> = new Map();
  /** The value asked for, while the change is told. */
  #asked: string | undefined;
  /** What was typed when a change was last asked for: leaving the field does not ask again. */
  #tried = '';

  constructor() {
    super();
    this.suggestions = [];
    this.adds = 'add a name, kind or tag';
    this.offering = false;
    this.addEventListener('focusin', (e) => {
      this.offering = e.target === this.line; // not for the button of a chip
    });
    this.addEventListener('focusout', () => {
      this.offering = false;
    });
  }

  /** The selectors, one for each line. While a change is being asked for, those asked for. */
  override get value(): string {
    return this.#asked ?? super.value;
  }

  override set value(value: string) {
    if (value !== super.value) {
      this.#tried = '';
      if (this.line) {
        this.line.value = '';
      }
    }
    super.value = value;
  }

  /** Looks up the names of the suggestions again when they change. */
  protected override willUpdate(changed: PropertyValues): void {
    if (changed.has('suggestions')) {
      this.#names = new Map(this.suggestions.map((s) => [s.value, s.label]));
    }
  }

  /** A chip for each selector. */
  protected chips(): readonly string[] {
    return super.value.split('\n').filter(Boolean);
  }

  /** Tells the panel the lines the person wants. */
  protected keep(lines: readonly string[]): void {
    this.#asked = lines.join('\n');
    this.dispatchEvent(new Event('change', { bubbles: true }));
    this.#asked = undefined;
  }

  /**
   * Adds the selector typed, unless it is there already. One that was refused is not asked for
   * again when the line is only left.
   */
  protected add(line: HTMLInputElement, again: boolean): void {
    const typed = line.value.trim();
    const listed = this.chips();
    if (!typed || (typed === this.#tried && !again)) {
      return;
    }
    if (listed.includes(typed)) {
      line.value = '';
      return;
    }
    this.#tried = typed;
    this.keep([...listed, typed]);
  }

  /** An edited line is asked for again, also when it says the same as before. */
  protected override edited(): void {
    this.#tried = '';
  }

  /** Whether the text is one of the suggestions. */
  protected suggests(text: string): boolean {
    return this.suggestions.some((s) => s.value === text);
  }

  /** The suggestions that are not chips yet, made only while the line is in use. */
  protected options() {
    if (!this.offering) {
      return [];
    }
    const listed = this.chips();
    return this.suggestions
      .filter((s) => !listed.includes(s.value))
      .map((s) => html`<option value=${s.value} label=${s.label}></option>`);
  }

  /** What the empty line says. */
  protected hint(): string {
    return this.adds;
  }

  /** An element's name. */
  protected override about(selector: string): string {
    return this.#names.get(selector) ?? '';
  }
}

customElements.define('dd-selectors', SelectorsControl);
