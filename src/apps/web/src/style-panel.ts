import { html } from 'lit';
import type { PropertyDeclarations } from 'lit';
import { live } from 'lit/directives/live.js';
import type { DocumentFields } from './style-fields';
import { BUILT_IN_THEMES } from './style-fields';
import './controls';
import { styleId } from './automation-ids';
import { LightElement, typingIn } from './lit-field';
import { workspaceField } from './editor-dialog';
import { i } from './menu-bar';
import { section } from './sections';

const FIELDS: readonly {
  key: keyof DocumentFields;
  label: string;
  /** The control: a theme name to type or pick, unless given; `text` and `area` are plain text. */
  control?: 'dd-style-blocks' | 'dd-theme-keys' | 'text' | 'area';
  hint?: string;
  /** The suggestions a name field offers: the themes unless given. */
  list?: 'dd-notations';
  /** In the section of the declared theme the view is drawn with. */
  declared?: boolean;
  /** The tooltip: what the text calls it. */
  dsl: string;
}[] = [
  {
    key: 'title',
    label: 'Title',
    control: 'text',
    hint: 'what the model is called',
    dsl: 'model "…"',
  },
  { key: 'description', label: 'Description', control: 'area', dsl: 'model … description "…"' },
  {
    key: 'theme',
    label: 'Theme',
    hint: 'Default',
    dsl: 'theme, at the top level',
  },
  {
    key: 'viewTheme',
    label: "This view's theme",
    hint: 'Document default',
    dsl: 'theme, in the view',
  },
  {
    key: 'viewNotation',
    label: "This view's notation",
    hint: 'Library default',
    list: 'dd-notations',
    dsl: 'notation, in the view',
  },
  { key: 'styles', label: 'Style blocks', control: 'dd-style-blocks', dsl: 'style blocks' },
  { key: 'extends', label: 'Extends', hint: 'default', declared: true, dsl: 'extends' },
  {
    key: 'themeKeys',
    label: 'Theme keys',
    control: 'dd-theme-keys',
    declared: true,
    dsl: "the theme block's keys",
  },
  {
    key: 'themeRules',
    label: 'Rules',
    control: 'dd-style-blocks',
    declared: true,
    dsl: "the theme block's rules",
  },
];

/** The sections the fields fold into, by id (kept open or closed, sections.ts). */
const SECTIONS: readonly {
  id: string;
  title: string;
  open: boolean;
  keys: readonly (keyof DocumentFields)[];
}[] = [
  { id: 'document.styles', title: 'Styles', open: false, keys: ['styles'] },
  {
    id: 'document.advanced',
    title: 'Advanced',
    open: false,
    keys: ['viewTheme', 'viewNotation', 'extends', 'themeKeys', 'themeRules'],
  },
];

/** The view the canvas shows: its name, and how it is laid out. */
export interface ViewSummary {
  readonly id: string;
  readonly layout: string;
  readonly direction: string;
}

const DIRECTIONS: Readonly<Record<string, string>> = {
  down: 'top to bottom',
  up: 'bottom to top',
  right: 'left to right',
  left: 'right to left',
};

/** `layered`, `right`: "Layered, left to right". */
export function layoutSummary(view: ViewSummary): string {
  const name = view.layout ? view.layout[0]!.toUpperCase() + view.layout.slice(1) : 'Automatic';
  const direction = view.layout === 'layered' ? DIRECTIONS[view.direction] : undefined;
  return direction ? `${name}, ${direction}` : name;
}

/**
 * `<dd-style-panel>`: the model's title and description, and the document's theme and `style`
 * blocks, as fields, in the inspector's place while nothing is selected. Committing a field (Enter, leaving it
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
    backdrop: { attribute: false },
    diagram: { attribute: false },
    themes: { attribute: false },
    notations: { attribute: false },
    selectors: { attribute: false },
  };

  /** The editor background and document name are independent of diagram style. */
  declare backdrop: string;
  declare diagram: string;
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
    this.diagram = 'Untitled';
    this.backdrop = 'Follow editor';
    this.addEventListener('change', (e) => this.#changed(e));
    this.addEventListener('keydown', (e) => this.#keydown(e));
  }

  override connectedCallback(): void {
    super.connectedCallback();
    if (this.hasUpdated) {
      return;
    }
    this.classList.add('inspector', 'style-panel');
    this.setAttribute('role', 'complementary');
    this.setAttribute('aria-label', 'Document');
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
    if (!fields) {
      return html``;
    }
    /** A text field's value; one being typed in keeps its text. */
    const typed = (f: (typeof FIELDS)[number]) => {
      const input = this.querySelector<HTMLInputElement | HTMLTextAreaElement>(
        `input[data-field="${f.key}"], textarea[data-field="${f.key}"]`,
      );
      const keep = input && typingIn(input) && !(f.declared && this.#newTheme);
      return keep ? input.value : fields[f.key];
    };
    const field = (key: keyof DocumentFields) => this.#field(key, fields, typed);
    return html`<datalist id="dd-themes">
        ${[...new Set([...BUILT_IN_THEMES, ...this.themes])].map(
          (n) => html`<option value=${n}></option>`,
        )}
      </datalist>
      <datalist id="dd-notations">
        ${this.notations.map((n) => html`<option value=${n.ref} label=${n.label}></option>`)}
      </datalist>
      <div class="subject">
        ${i('shapes')}
        <div>${this.diagram}<small>Diagram</small></div>
      </div>
      ${section('document.general', 'General', true, html`${field('title')}${field('description')}${field('theme')}<button class="tool" data-action="rename-diagram">Rename diagram…</button>`)}
      ${section(
        'document.appearance',
        'Appearance',
        true,
        html`${workspaceField(this.backdrop)}
          <div class="workspace-sample" data-tone=${this.backdrop}>
            <span>${fields.theme || 'Default'}</span>
          </div>
          <button class="tool" data-action="export">Preview export</button>`,
      )}
      ${SECTIONS.map((s) => this.#section(s, fields, typed))}`;
  }

  /** One section of the panel, its fields folded into it. */
  #section(
    s: (typeof SECTIONS)[number],
    fields: DocumentFields,
    typed: (f: (typeof FIELDS)[number]) => string,
  ) {
    const declared = !!fields.declared;
    return section(s.id, s.title, s.open, [
      s.id === 'document.advanced'
        ? html`<p class="properties-note" ?hidden=${declared}>
              The view uses a built-in theme. Declare a theme in the text to change its keys.
            </p>
            <div class="inspector-head" data-declared ?hidden=${!declared}>
              <strong class="theme-title">Theme ${fields.declared}</strong>
            </div>`
        : '',
      ...s.keys.map((key) => this.#field(key, fields, typed)),
    ]);
  }

  /** One field of the panel. */
  #field(
    key: keyof DocumentFields,
    fields: DocumentFields,
    typed: (f: (typeof FIELDS)[number]) => string,
  ) {
    const f = FIELDS.find((field) => field.key === key)!;
    const declared = !!fields.declared;
    const label = html`<span title="In the text: ${f.dsl}">${f.label}</span>`;
    if (f.control === 'text') {
      return html`<label
        >${label}<input
          data-field=${f.key}
          id=${styleId(f.key)}
          placeholder=${f.hint ?? ''}
          .value=${live(typed(f))}
      /></label>`;
    }
    if (f.control === 'area') {
      return html`<label
        >${label}<textarea
          data-field=${f.key}
          id=${styleId(f.key)}
          rows="3"
          class="grow"
          .value=${live(typed(f))}
        ></textarea>
      </label>`;
    }
    return f.control === 'dd-style-blocks'
      ? html`<div class="field" ?data-declared=${f.declared} ?hidden=${f.declared && !declared}>
          ${label}<dd-style-blocks
            data-field=${f.key}
            id=${styleId(f.key)}
            .selectors=${this.selectors}
            .value=${fields[f.key]}
          ></dd-style-blocks>
        </div>`
      : f.control === 'dd-theme-keys'
        ? html`<div class="field" ?data-declared=${f.declared} ?hidden=${f.declared && !declared}>
            ${label}<dd-theme-keys
              data-field=${f.key}
              id=${styleId(f.key)}
              .value=${fields[f.key]}
            ></dd-theme-keys>
          </div>`
        : html`<label ?data-declared=${f.declared} ?hidden=${f.declared && !declared}
            >${label}<input
              data-field=${f.key}
              id=${styleId(f.key)}
              list=${f.list ?? 'dd-themes'}
              placeholder=${f.hint ?? ''}
              spellcheck="false"
              .value=${live(typed(f))}
          /></label>`;
  }

  #changed(e: Event): void {
    const target = e.target as HTMLElement;
    if (this.#reverting) {
      return;
    }
    if (target.dataset.field) {
      this.#commit();
    }
  }

  #keydown(e: KeyboardEvent): void {
    const field = e.target as HTMLElement;
    if (!field.dataset.field) {
      return;
    }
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
    if (!fields) {
      return;
    }
    const typed = {
      ...fields,
      ...Object.fromEntries(
        FIELDS.map((f) => [
          f.key,
          this.querySelector<HTMLElement & { value: string }>(`[data-field="${f.key}"]`)!.value,
        ]),
      ),
    } as DocumentFields;
    if (JSON.stringify(typed) === JSON.stringify(fields)) {
      return;
    }
    this.dispatchEvent(
      new CustomEvent('dd-document-update', { detail: { fields: typed }, bubbles: true }),
    );
  }
}

customElements.define('dd-style-panel', StylePanel);
