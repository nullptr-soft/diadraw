import { html, nothing } from 'lit';
import type { PropertyDeclarations, PropertyValues } from 'lit';
import { live } from 'lit/directives/live.js';
import type { DocumentFields } from './style-fields';
import { BUILT_IN_THEMES } from './style-fields';
import './controls';
import { actionId, styleId } from './automation-ids';
import { LightElement, typingIn } from './lit-field';
import { fileName } from './view-removal';
import { kindTextField, workspaceField } from './workspace-field';
import { unsafeHTML } from 'lit/directives/unsafe-html.js';
import { icon } from './menus';
import { section } from './sections';
import './selectors-control';
import type { ImportFields } from './import-fields';
import './imports-control';
import './kinds-control';
import type { KindChoices, KindFields } from './kind-fields';
import type { ContentsField, Shows, ViewContents } from './view-contents';
import type { LayoutField, ViewLayout } from './view-layout';
import { DIRECTIONS, LAYOUTS, layoutChoice } from './view-layout';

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
  {
    key: 'themeName',
    label: 'Name',
    control: 'text',
    declared: true,
    dsl: 'theme … { … }',
  },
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
  { id: 'document.kinds', title: 'Kinds', open: false, keys: [] },
  { id: 'document.imports', title: 'Imports', open: false, keys: [] },
  {
    id: 'document.advanced',
    title: 'Advanced',
    open: false,
    keys: ['viewTheme', 'viewNotation', 'themeName', 'extends', 'themeKeys', 'themeRules'],
  },
];

/**
 * `<dd-style-panel>`: the model's title and description, and the document's theme and `style`
 * blocks, as fields, in the inspector's place while nothing is selected. Committing a field (Enter, leaving it
 * after a change, or a change in one of its controls) fires `dd-document-update` with all the
 * fields as typed; Escape puts the field back. Set `fields` to show them, or undefined to hide the
 * panel.
 *
 * Its first section is the view the canvas shows. `contents` is what it is of and what it shows, and
 * a change of one part fires `dd-contents-update` with the field and its new text. `layout` is how it
 * is laid out, and a change of its algorithm, direction or spacing fires `dd-layout-update` the same
 * way.
 *
 * The theme the view is drawn with, when the document declares it, has its name as a field and a
 * button that fires `dd-theme-remove` with the name.
 *
 * The kinds the document declares are a list (kinds-control.ts), whose changes fire
 * `dd-kind-update`, and so are the libraries and files it imports (imports-control.ts), whose
 * changes fire `dd-import-update`.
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
    externalFile: { attribute: false },
    pick: { attribute: false },
    themes: { attribute: false },
    notations: { attribute: false },
    selectors: { attribute: false },
    kindText: { attribute: false },
    kinds: { attribute: false },
    kindChoices: { attribute: false },
    imports: { attribute: false },
    importChoices: { attribute: false },
    layout: { attribute: false },
    contents: { attribute: false },
    listing: { state: true },
  };

  /** The editor background and document name are independent of diagram style. */
  declare backdrop: string;
  declare diagram: string;
  /** A host with its own file manager handles renaming outside this panel. */
  declare externalFile: boolean;
  /** A host can supply a native picker in place of datalist suggestions. */
  declare pick: ((key: keyof DocumentFields) => void) | undefined;
  /** The fields shown, or undefined while the panel is hidden. */
  declare private shown: DocumentFields | undefined;
  /** Theme names to suggest besides the built-in ones. */
  declare themes: readonly string[];
  /** The libraries' notations a view can pick (`alias:name` and its label). */
  declare notations: readonly { readonly ref: string; readonly label: string }[];
  /** What the style blocks' selector pickers offer (field-editors.ts selectorChoices). */
  declare selectors: readonly string[];
  /** The kinds the document declares (kind-fields.ts kindFields). */
  declare kinds: readonly KindFields[];
  /** What the fields of a kind suggest (kind-fields.ts kindChoices). */
  declare kindChoices: KindChoices;
  /** The libraries and files the document imports (import-fields.ts importFields). */
  declare imports: readonly ImportFields[];
  /** The libraries to suggest for a new import (import-fields.ts importChoices). */
  declare importChoices: readonly string[];
  /** Whether the document shows a kind's text beside its elements' names (showsKindText); the
   * Show kind text box changes it through the app, as the Appearance dialog's does. */
  declare kindText: boolean;
  /** How the view the canvas shows is laid out, or undefined with no view. */
  declare layout: ViewLayout | undefined;
  /** What the view the canvas shows is of and shows, or undefined with no view. */
  declare contents: ViewContents | undefined;
  /** The view that is to show only what it lists, while there is nothing on its list to write. */
  declare private listing: string | undefined;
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
    this.kinds = [];
    this.kindChoices = { bases: [], lineBases: [], shapes: [] };
    this.imports = [];
    this.importChoices = [];
    this.externalFile = false;
    this.diagram = 'Untitled';
    this.backdrop = 'Follow editor';
    this.kindText = true;
    this.layout = undefined;
    this.contents = undefined;
    this.listing = undefined;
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

  /** The fields shown; undefined hides them. */
  get fields(): DocumentFields | undefined {
    return this.shown;
  }

  set fields(fields: DocumentFields | undefined) {
    this.#newTheme = fields?.declared !== this.shown?.declared;
    this.shown = fields;
    this.hidden = !fields;
  }

  /** Stops waiting for a list of what to show, once the view has it or another view is shown. */
  protected override willUpdate(changed: PropertyValues<this>): void {
    // It has its list, or another view is shown.
    if (
      changed.has('contents') &&
      (this.contents?.view !== this.listing || this.contents?.shows === 'list')
    ) {
      this.listing = undefined;
    }
  }

  /** After each draw: sets the pickers to what the view has. */
  protected override updated(): void {
    this.#newTheme = false;
    const options = this.layout?.options;
    for (const picker of this.querySelectorAll<HTMLSelectElement>('select[data-layout]')) {
      if (options) {
        picker.value =
          picker.dataset.layout === 'direction'
            ? options.direction
            : layoutChoice(options.algorithm).algorithm;
      }
    }
    const { contents } = this;
    for (const picker of this.querySelectorAll<HTMLSelectElement>('select[data-contents]')) {
      if (contents) {
        picker.value = picker.dataset.contents === 'of' ? contents.of : this.#shows(contents);
      }
    }
  }

  /** Draws the properties of the diagram and of its view. */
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
        ${unsafeHTML(icon('shapes'))}
        <div>${this.diagram}<small>Diagram</small></div>
      </div>
      ${
        this.layout || this.contents
          ? section(
              'document.view',
              'View',
              true,
              html`${this.contents ? this.#contents(this.contents) : ''}${
                this.layout ? this.#layout(this.layout) : ''
              }`,
            )
          : ''
      }
      ${section(
        'document.general',
        'General',
        true,
        html`${field('title')}${field('description')}${field('theme')}
          ${
            this.externalFile
              ? ''
              : html`<button class="tool" data-action="rename-diagram">Rename diagram…</button>`
          }`,
      )}
      ${section(
        'document.appearance',
        'Appearance',
        true,
        html`${workspaceField(this.backdrop)}
          <div class="workspace-sample" data-tone=${this.backdrop}>
            <span>${fields.theme || 'Default'}</span>
          </div>
          ${kindTextField(this.kindText)}
          <button class="tool" data-action="export">Preview export</button>`,
      )}
      ${SECTIONS.map((s) => this.#section(s, fields, typed))}`;
  }

  /** What the picker says the view shows: a list also before there is anything on it. */
  #shows({ view, shows }: ViewContents): Shows {
    return this.listing === view ? 'list' : shows;
  }

  /**
   * What the view is of, what it shows of that and what it leaves out, and whether a scenario's
   * messages are numbered. Which entry a picker shows is set once its options are there (`updated`).
   */
  #contents(contents: ViewContents) {
    const shows = this.#shows(contents);
    const way = contents.ways.find((w) => w.value === shows);
    const groups = [...new Set(contents.subjects.map((s) => s.group))];
    const list = (field: 'include' | 'exclude', label: string, value: string) =>
      html`<div class="field">
        <span title="In the text: ${field}, in the view">${label}</span
        ><dd-selectors
          data-contents=${field}
          id=${styleId(field)}
          label=${label}
          .suggestions=${contents.suggestions}
          .value=${value}
        ></dd-selectors>
      </div>`;
    return html`<label
        ><span title="In the text: view … of">View of</span
        ><select data-contents="of" id=${styleId('of')}>
          <option value="">The whole diagram</option>
          ${groups.map(
            (group) =>
              html`<optgroup label=${group}>
                ${contents.subjects
                  .filter((s) => s.group === group)
                  .map((s) => html`<option value=${s.value}>${s.label}</option>`)}
              </optgroup>`,
          )}
        </select></label
      ><label
        ><span title="In the text: include, in the view">Shows</span
        ><select data-contents="shows" id=${styleId('shows')}>
          ${contents.ways.map((w) => html`<option value=${w.value}>${w.label}</option>`)}
        </select></label
      ><small class="layout-note"
        >${
          shows === contents.shows
            ? way?.about
            : 'Add a name, a kind or a tag; until then the view stays as it is'
        }</small
      >
      ${
        shows === 'list'
          ? list('include', 'List', contents.shows === 'list' ? contents.include : '')
          : ''
      }
      ${list('exclude', 'Except', contents.exclude)}
      ${
        contents.autonumber !== undefined
          ? html`<label class="tick"
              ><span title="In the text: autonumber, in the view">Number the messages</span
              ><input
                type="checkbox"
                data-contents="autonumber"
                id=${styleId('autonumber')}
                .checked=${live(contents.autonumber)}
            /></label>`
          : ''
      }`;
  }

  /** Fires a part of what the view shows as it was picked or typed. */
  #commitContents(control: HTMLElement & { value: string }): void {
    const { contents } = this;
    const field = control.dataset.contents as ContentsField;
    if (!contents) {
      return;
    }
    if (field === 'shows') {
      // Nothing to write until there is something on the list.
      const listing = control.value === 'list' && contents.shows !== 'list';
      this.listing = listing ? contents.view : undefined;
      if (listing) {
        void this.updateComplete.then(() =>
          this.querySelector<HTMLInputElement>('[data-contents="include"] input')?.focus(),
        );
        return;
      }
    }
    const value =
      control instanceof HTMLInputElement && control.type === 'checkbox'
        ? String(control.checked)
        : control.value;
    if (field === 'include' && !value) {
      this.listing = contents.view; // the list stays for the next thing to go on it
    }
    this.dispatchEvent(
      new CustomEvent('dd-contents-update', { detail: { field, value }, bubbles: true }),
    );
  }

  /**
   * The view's layout: its algorithm, and the direction and spacing when that one reads them.
   * Which entry a picker shows is set once its options are there (`updated`).
   */
  #layout({ options, scenario }: ViewLayout) {
    const choice = layoutChoice(options.algorithm);
    // Outside a scenario's view a sequence has no steps to draw: offered only where it is set.
    const choices = LAYOUTS.filter((l) => l.algorithm !== 'sequence' || scenario || l === choice);
    const spacing = this.querySelector<HTMLInputElement>('[data-layout="spacing"]');
    const shown = String(options.spacing ?? '');
    return html`<label
        ><span title="In the text: layout, in the view">Layout</span
        ><select data-layout="algorithm" id=${styleId('layout')}>
          ${choices.map((l) => html`<option value=${l.algorithm}>${l.label}</option>`)}
        </select></label
      ><small class="layout-note">${choice.about}</small>
      ${
        choice.direction
          ? html`<label
              ><span title="In the text: layout … direction">Direction</span
              ><select data-layout="direction" id=${styleId('direction')}>
                ${DIRECTIONS.map((d) => html`<option value=${d.value}>${d.label}</option>`)}
              </select></label
            >`
          : ''
      }
      ${
        choice.spacing
          ? html`<label
              ><span title="In the text: layout … spacing, in pixels">Spacing</span
              ><input
                type="number"
                min="0"
                step="any"
                placeholder="Automatic"
                data-layout="spacing"
                id=${styleId('spacing')}
                .value=${live(spacing && typingIn(spacing) ? spacing.value : shown)}
            /></label>`
          : ''
      }`;
  }

  /** Fires a field of the View section as typed; a spacing that is not one goes back. */
  #commitLayout(control: HTMLInputElement | HTMLSelectElement): void {
    const options = this.layout?.options;
    const field = control.dataset.layout as LayoutField;
    if (!options) {
      return;
    }
    const now = String(options[field] ?? '');
    if (!control.validity.valid) {
      control.value = now;
    } else if (control.value !== now) {
      this.dispatchEvent(
        new CustomEvent('dd-layout-update', {
          detail: { field, value: control.value },
          bubbles: true,
        }),
      );
    }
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
      s.id === 'document.kinds'
        ? html`<dd-kinds .kinds=${this.kinds} .choices=${this.kindChoices}></dd-kinds>`
        : '',
      s.id === 'document.imports'
        ? html`<dd-imports .imports=${this.imports} .choices=${this.importChoices}></dd-imports>`
        : '',
      ...s.keys.map((key) => this.#field(key, fields, typed)),
      s.id === 'document.advanced'
        ? html`<button
            type="button"
            class="tool"
            id=${actionId('remove-theme')}
            data-action="remove-theme"
            data-declared
            ?hidden=${!declared}
            ?disabled=${!!fields.declaredIn}
            title=${
              fields.declaredIn
                ? `Declared in ${fileName(fields.declaredIn)}: remove it there`
                : `What uses it takes ${fields.extends || 'the default theme'} in its place`
            }
            @click=${() => this.#removeTheme(fields.declared)}
          >
            Remove theme
          </button>`
        : '',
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
      const readonly = f.key === 'themeName' && !!fields.declaredIn;
      return html`<label ?data-declared=${f.declared} ?hidden=${f.declared && !declared}
        >${label}<input
          data-field=${f.key}
          id=${styleId(f.key)}
          placeholder=${f.hint ?? ''}
          ?readonly=${readonly}
          title=${readonly ? `Declared in ${fileName(fields.declaredIn)}: rename it there` : nothing}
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
    if (!f.control && this.pick) {
      return html`<div class="field" ?data-declared=${f.declared} ?hidden=${f.declared && !declared}>
        <label for=${styleId(f.key)}>${label}</label>
        <div class="style-choice">
          <input data-field=${f.key} id=${styleId(f.key)} placeholder=${f.hint ?? ''}
            spellcheck="false" .value=${live(typed(f))} />
          <button type="button" aria-label="Choose ${f.label}" title="Choose ${f.label}"
            @click=${() => this.pick?.(f.key)}>…</button>
        </div>
      </div>`;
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

  /** Asks the app to remove the declared theme `name`. */
  #removeTheme(name: string): void {
    this.dispatchEvent(new CustomEvent('dd-theme-remove', { detail: { name }, bubbles: true }));
  }

  /** Applies the field that was changed. */
  #changed(e: Event): void {
    const target = e.target as HTMLElement;
    if (this.#reverting) {
      return;
    }
    if (target.dataset.field) {
      this.#commit();
    } else if (target.dataset.layout) {
      this.#commitLayout(target as HTMLInputElement | HTMLSelectElement);
    } else if (target.dataset.contents) {
      this.#commitContents(target as HTMLElement & { value: string });
    }
  }

  /** The keys of a field: Escape puts back what it had, and Enter applies it. */
  #keydown(e: KeyboardEvent): void {
    const field = e.target as HTMLElement;
    if (!field.dataset.field && !field.dataset.layout) {
      return;
    }
    if (e.key === 'Escape') {
      this.#reverting = true;
      field.blur();
      this.#reverting = false;
      this.requestUpdate();
    } else if (e.key === 'Enter' && field.tagName === 'INPUT') {
      e.preventDefault();
      if (field.dataset.layout) {
        this.#commitLayout(field as HTMLInputElement);
      } else {
        this.#commit();
      }
    }
  }

  /** Asks the app to write the fields, if they say something other than the document does. */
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
