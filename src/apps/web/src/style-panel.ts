import { html } from 'lit';
import type { PropertyDeclarations } from 'lit';
import { live } from 'lit/directives/live.js';
import type { DocumentFields } from './style-fields';
import { BUILT_IN_THEMES } from './style-fields';
import './controls';
import { styleId } from './automation-ids';
import { LightElement, typingIn } from './lit-field';

const FIELDS: readonly {
  key: keyof DocumentFields;
  label: string;
  /** The control: a theme name to type or pick, unless given. */
  control?: 'dd-style-blocks' | 'dd-theme-keys';
  hint?: string;
  /** The suggestions a name field offers: the themes unless given. */
  list?: 'dd-notations';
  /** In the section of the declared theme the view is drawn with. */
  declared?: boolean;
}[] = [
  { key: 'theme', label: 'Theme', hint: 'a built-in theme such as dark or ocean, or a new name' },
  { key: 'viewTheme', label: "This view's theme", hint: "the document's" },
  {
    key: 'viewNotation',
    label: "This view's notation",
    hint: "the libraries' own",
    list: 'dd-notations',
  },
  { key: 'styles', label: 'Style blocks', control: 'dd-style-blocks' },
  { key: 'extends', label: 'Extends', hint: 'default', declared: true },
  { key: 'themeKeys', label: 'Theme keys', control: 'dd-theme-keys', declared: true },
  { key: 'themeRules', label: 'Rules', control: 'dd-style-blocks', declared: true },
];

/**
 * `<dd-style-panel>`: the document's theme and `style` blocks as fields, in the inspector's place
 * while nothing is selected and the Styles button is on. Committing a field (Enter, leaving it
 * after a change, or a change in one of its controls) fires `dd-document-update` with all the
 * fields as typed; Escape puts the field back. Set `fields` to show them, or undefined to hide the
 * panel.
 *
 * The themes are fields that suggest the themes there are; the style blocks are a list, each with
 * a selector and the visual style editor, as are a declared theme's rules; its keys are colour
 * wells (controls.ts).
 */
export class StylePanel extends LightElement {
  static override properties: PropertyDeclarations = {
    shown: { state: true },
    themes: { attribute: false },
    notations: { attribute: false },
    selectors: { attribute: false },
  };

  /** The fields shown, or undefined while the panel is hidden. */
  declare private shown: DocumentFields | undefined;
  /** Theme names to suggest besides the built-in ones. */
  declare themes: readonly string[];
  /** The libraries' notations a view can pick (`alias:name` and its label). */
  declare notations: readonly { readonly ref: string; readonly label: string }[];
  /** What the style blocks' selector pickers offer (field-editors.ts selectorChoices). */
  declare selectors: readonly string[];
  /** Set when the declared theme changed: its fields show the new one's even while typed in. */
  #newTheme = false;
  /** Set while Escape takes the focus away, so that leaving the field does not write it. */
  #reverting = false;

  constructor() {
    super();
    this.shown = undefined;
    this.themes = [];
    this.notations = [];
    this.selectors = [];
    this.addEventListener('change', (e) => this.#changed(e));
    this.addEventListener('keydown', (e) => this.#keydown(e));
  }

  override connectedCallback(): void {
    super.connectedCallback();
    if (this.hasUpdated) return;
    this.classList.add('inspector', 'style-panel');
    this.setAttribute('role', 'complementary');
    this.setAttribute('aria-label', 'Theme and styles');
    this.hidden = this.shown === undefined;
  }

  get fields(): DocumentFields | undefined {
    return this.shown;
  }

  set fields(fields: DocumentFields | undefined) {
    this.#newTheme = fields?.declared !== this.shown?.declared;
    this.shown = fields;
    this.hidden = !fields;
  }

  protected override updated(): void {
    this.#newTheme = false;
  }

  protected override render() {
    const fields = this.shown;
    if (!fields) return html``;
    const declared = !!fields.declared;
    /** A name field's value; one being typed in keeps its text. */
    const typed = (f: (typeof FIELDS)[number]) => {
      const input = this.querySelector<HTMLInputElement>(`input[data-field="${f.key}"]`);
      const keep = input && typingIn(input) && !(f.declared && this.#newTheme);
      return keep ? input.value : fields[f.key];
    };
    return html`<div class="inspector-head"><strong>Theme and styles</strong></div>
      <datalist id="dd-themes">
        ${[...new Set([...BUILT_IN_THEMES, ...this.themes])].map(
          (n) => html`<option value=${n}></option>`,
        )}
      </datalist>
      <datalist id="dd-notations">
        ${this.notations.map((n) => html`<option value=${n.ref} label=${n.label}></option>`)}
      </datalist>
      ${FIELDS.map(
        (f) =>
          html`${
            f.key === 'extends'
              ? html`<div class="inspector-head" data-declared ?hidden=${!declared}>
                  <strong class="theme-title">Theme ${fields.declared}</strong>
                </div>`
              : ''
          }
          ${
            f.control === 'dd-style-blocks'
              ? html`<div
                  class="field"
                  ?data-declared=${f.declared}
                  ?hidden=${f.declared && !declared}
                >
                  ${f.label}<dd-style-blocks
                    data-field=${f.key}
                    id=${styleId(f.key)}
                    .selectors=${this.selectors}
                    .value=${fields[f.key]}
                  ></dd-style-blocks>
                </div>`
              : f.control === 'dd-theme-keys'
                ? html`<div
                    class="field"
                    ?data-declared=${f.declared}
                    ?hidden=${f.declared && !declared}
                  >
                    ${f.label}<dd-theme-keys
                      data-field=${f.key}
                      id=${styleId(f.key)}
                      .value=${fields[f.key]}
                    ></dd-theme-keys>
                  </div>`
                : html`<label ?data-declared=${f.declared} ?hidden=${f.declared && !declared}
                    >${f.label}<input
                      data-field=${f.key}
                      id=${styleId(f.key)}
                      list=${f.list ?? 'dd-themes'}
                      placeholder=${f.hint ?? ''}
                      spellcheck="false"
                      .value=${live(typed(f))}
                  /></label>`
          }`,
      )}`;
  }

  #changed(e: Event): void {
    if ((e.target as HTMLElement).dataset.field && !this.#reverting) this.#commit();
  }

  #keydown(e: KeyboardEvent): void {
    const field = e.target as HTMLElement;
    if (!field.dataset.field) return;
    if (e.key === 'Escape') {
      this.#reverting = true;
      field.blur();
      this.#reverting = false;
      this.requestUpdate();
    } else if (e.key === 'Enter' && field.tagName === 'INPUT') {
      e.preventDefault();
      this.#commit();
    }
  }

  #commit(): void {
    const fields = this.shown;
    if (!fields) return;
    const typed = {
      ...fields,
      ...Object.fromEntries(
        FIELDS.map((f) => [
          f.key,
          this.querySelector<HTMLElement & { value: string }>(`[data-field="${f.key}"]`)!.value,
        ]),
      ),
    } as DocumentFields;
    if (JSON.stringify(typed) === JSON.stringify(fields)) return;
    this.dispatchEvent(
      new CustomEvent('dd-document-update', { detail: { fields: typed }, bubbles: true }),
    );
  }
}

customElements.define('dd-style-panel', StylePanel);
