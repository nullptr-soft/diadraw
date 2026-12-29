import { html } from 'lit';
import { ChipsControl } from './chips-control';
import { joinTags, splitTags } from './field-editors';

/**
 * `<dd-tags>`: tags as chips with a remove button, and a field that adds one on Enter or a comma,
 * suggesting the tags the document uses (`suggestions`). Its value is `external, legacy`.
 */
export class TagsControl extends ChipsControl {
  static override properties = { suggestions: { attribute: false } };

  /** What the field suggests: the tags (or classifiers) the document uses. */
  declare suggestions: readonly string[];

  constructor() {
    super();
    this.suggestions = [];
  }

  protected chips(): readonly string[] {
    return splitTags(this.text);
  }

  protected keep(tags: readonly string[]): void {
    this.commit(joinTags([...tags]));
  }

  /** Adds the tags typed in the field and empties it. */
  protected add(line: HTMLInputElement): void {
    const typed = splitTags(line.value);
    line.value = '';
    if (typed.length) {
      this.keep(splitTags(`${this.text},${typed.join(',')}`));
    }
  }

  protected suggests(text: string): boolean {
    return this.suggestions.includes(text);
  }

  protected options() {
    return this.suggestions.map((tag) => html`<option value=${tag}></option>`);
  }

  protected hint(): string {
    return this.getAttribute('placeholder') ?? 'add a tag';
  }

  protected override ends(key: string): boolean {
    return super.ends(key) || key === ',';
  }
}

customElements.define('dd-tags', TagsControl);
