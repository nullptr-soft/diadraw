import { html, nothing } from 'lit';
import type { PropertyDeclarations } from 'lit';
import { live } from 'lit/directives/live.js';
import type { Element, FactPicker, FieldProblems, Relationship } from '@diadraw/wasm';
import type { ElementFields } from './element-fields';
import {
  applyFields,
  factValue,
  factsProblem,
  fieldsOf,
  localId,
  withFact,
} from './element-fields';
import type { Choice, FieldChoices } from './field-editors';
import { fieldChoices, multiplicityChoices } from './field-editors';
import type { StyleEditor } from './controls';
import './controls';
import './tags-control';
import './properties-control';
import { elementId, relationshipId } from './automation-ids';
import { LightElement, typingIn } from './lit-field';
import type { RelationshipFields } from './relationship-fields';
import {
  END_CHOICES,
  applyRelationshipFields,
  relationshipFieldsOf,
  isName,
  relationshipTitle,
} from './relationship-fields';

interface FieldSpec<K extends string> {
  key: K;
  label: string;
  /** The control: a line of text unless given. */
  control?: 'area' | 'style' | 'tags' | 'props' | 'arrow' | 'select';
  list?: string;
  /** For `select`: the values and what the pop-up shows for them. */
  options?: readonly { readonly value: string; readonly label: string }[];
  hint?: string;
}

const FIELDS: readonly FieldSpec<keyof ElementFields>[] = [
  { key: 'id', label: 'Id' },
  { key: 'kind', label: 'Kind', list: 'dd-kinds' },
  { key: 'name', label: 'Name' },
  { key: 'classifiers', label: 'Classifiers', control: 'tags' },
  { key: 'shape', label: 'Shape', list: 'dd-shapes', hint: 'from the kind' },
  { key: 'tags', label: 'Tags', control: 'tags' },
  { key: 'description', label: 'Description', control: 'area' },
  {
    key: 'compartments',
    label: 'Compartments (one line each, its word first)',
    control: 'area',
    hint: 'attribute + id: Int',
  },
  { key: 'on', label: 'Attached to', hint: 'none (an element id or a line name)' },
  { key: 'in', label: 'In groups', hint: 'none (element ids, comma-separated)' },
  { key: 'facts', label: 'Facts (one per line: name value)', control: 'area' },
  { key: 'style', label: 'Style', control: 'style' },
  { key: 'props', label: 'Properties', control: 'props' },
];

/** An end's fields: its role and multiplicity, then its facts as pop-ups and its qualifiers. */
function endFields(side: 'source' | 'target'): FieldSpec<keyof RelationshipFields>[] {
  const Side = side === 'source' ? 'Source' : 'Target';
  return [
    { key: `${side}Role`, label: `${Side} role`, hint: 'none' },
    {
      key: `${side}Multiplicity`,
      label: `${Side} multiplicity`,
      list: 'dd-multiplicities',
      hint: 'none',
    },
    {
      key: `${side}Navigable`,
      label: `${Side} navigable`,
      control: 'select',
      options: END_CHOICES.navigable,
    },
    {
      key: `${side}Aggregation`,
      label: `${Side} aggregation`,
      control: 'select',
      options: END_CHOICES.aggregation,
    },
    { key: `${side}Owned`, label: `${Side} owned`, control: 'select', options: END_CHOICES.owned },
    { key: `${side}Qualifiers`, label: `${Side} qualifiers (one per line)`, control: 'area' },
  ];
}

const RELATIONSHIP_FIELDS: readonly FieldSpec<keyof RelationshipFields>[] = [
  { key: 'label', label: 'Label' },
  ...endFields('source'),
  ...endFields('target'),
  { key: 'in', label: 'In groups', hint: 'none (element ids, comma-separated)' },
  { key: 'classifiers', label: 'Classifiers', control: 'tags' },
  { key: 'arrow', label: 'Arrow', control: 'arrow' },
  { key: 'kind', label: 'Kind', list: 'dd-relationship-kinds', hint: 'none' },
  { key: 'name', label: 'Name (optional id)' },
  { key: 'tags', label: 'Tags', control: 'tags' },
  { key: 'style', label: 'Style', control: 'style' },
  { key: 'props', label: 'Properties', control: 'props' },
  { key: 'facts', label: 'Facts (one per line: name value)', control: 'area' },
];

/** A field's control: an <input>, a <textarea> or one of controls.ts, all with a text `value`. */
type Input = HTMLElement & { value: string };

type Panel = 'element' | 'relationship';

/** A field's automation id, the one the native apps give it (automation-ids.ts). */
function fieldId(panel: Panel, key: string): string {
  return panel === 'element' ? elementId(key) : relationshipId(key);
}

/** `<option>`s of a datalist; a library's entries show their label and alias. */
const options = (choices: readonly Choice[]) =>
  choices.map(
    (c) =>
      html`<option
        value=${c.value}
        label=${c.group && c.label !== c.value ? `${c.label} (${c.group})` : nothing}
      ></option>`,
  );

/**
 * `<dd-inspector>`: the properties of the selected element or relationship, as fields. Committing
 * a field (Enter, leaving it after a change, or a change in one of its controls) fires
 * `dd-update` with the whole updated element, the Shared styles field as typed and, when the Id
 * field changed, `rename` (the new last part of the id), or
 * `dd-update-relationship` with the updated relationship and its name; Escape puts the field
 * back. Set `choices`, `sharedStyles` and `port`, then `element`, or set `relationship` to show one;
 * undefined hides the panel.
 *
 * Kind, Tech and Shape suggest what the document and its libraries have, Tags are chips, Style is
 * the visual style editor (folded, with the style text as its summary), Properties a key/value
 * table, and Description grows with its text.
 *
 * While a field is typed in, `checkElement` or `checkRelationship` says which fields the edit
 * would refuse; those get a red outline (`aria-invalid`) and the reason as their tooltip.
 */
export class ElementInspector extends LightElement {
  static override properties: PropertyDeclarations = {
    shownElement: { state: true },
    shownRelationship: { state: true },
    choices: { attribute: false },
    sharedStyles: { attribute: false },
    port: { attribute: false },
    factsHint: { attribute: false },
    factPickers: { attribute: false },
    problems: { state: true },
  };

  declare private shownElement: Element | undefined;
  declare private shownRelationship: Relationship | undefined;
  /** What Kind, Shape, Tech and Tags suggest. */
  declare choices: FieldChoices;
  /** The `style` blocks that apply to the element, one `selector: key=value;…` per line. */
  declare sharedStyles: string;
  /** Whether the element shown is a port, whose style editor offers its side (`side`). */
  declare port: boolean;
  /**
   * What the facts of the shown item's kind take, under the Facts field (see
   * `Session.elementFactsHint`); set before `element` or `relationship`.
   */
  declare factsHint: string;
  /**
   * A picker for each fact of the shown element's kind that names an element, under the Facts
   * field (see `Session.elementFactPickers`); set before `element`.
   */
  declare factPickers: readonly FactPicker[];
  /** The fields the edit as typed would refuse, and why. */
  declare private problems: FieldProblems;
  /**
   * Which fields an edit of the shown element would refuse, and why (see
   * `Session.elementProblems`): `element` with the typed fields applied, `id` and `sharedStyles`
   * as typed. Keys are field names (`id`, `kind`, `sharedStyles`, …).
   */
  checkElement:
    ((element: Element, typed: { id: string; sharedStyles: string }) => FieldProblems) | undefined;
  /** Whether a name typed in the `on` field is a named line's rather than an element's. */
  isLine: ((name: string) => boolean) | undefined;
  /** The same for the shown relationship, with its `name` as typed. */
  checkRelationship:
    ((relationship: Relationship, name: string | undefined) => FieldProblems) | undefined;
  /**
   * Set when the item is set: the fields show its values then, except one being typed in. Other
   * updates (problems, choices) leave the fields as they are, so a refused edit keeps its text.
   */
  #refill = true;
  /** Set when every field shows the item's value, even one being typed in (another item, Escape). */
  #replaceAll = true;
  /** Set while Escape takes the focus away, so that leaving the field does not write it. */
  #reverting = false;

  constructor() {
    super();
    this.shownElement = undefined;
    this.shownRelationship = undefined;
    this.choices = fieldChoices(undefined);
    this.sharedStyles = '';
    this.port = false;
    this.factsHint = '';
    this.factPickers = [];
    this.problems = {};
    this.addEventListener('change', (e) => this.#changed(e));
    this.addEventListener('input', (e) => {
      const area = e.target as HTMLElement;
      if (area instanceof HTMLTextAreaElement) grow(area);
      this.#check();
    });
    this.addEventListener('keydown', (e) => this.#keydown(e));
  }

  override connectedCallback(): void {
    super.connectedCallback();
    if (this.hasUpdated) return;
    this.classList.add('inspector');
    this.setAttribute('role', 'complementary');
    this.setAttribute('aria-label', 'Properties');
    this.hidden = !this.shownElement && !this.shownRelationship;
  }

  get element(): Element | undefined {
    return this.shownElement;
  }

  set element(element: Element | undefined) {
    const same = element !== undefined && element.id === this.shownElement?.id;
    this.shownElement = element;
    // An element, or nothing (the selection cleared after a line), replaces a line shown.
    this.shownRelationship = undefined;
    this.#shown(same);
  }

  get relationship(): Relationship | undefined {
    return this.shownRelationship;
  }

  set relationship(relationship: Relationship | undefined) {
    const same = relationship !== undefined && relationship.id === this.shownRelationship?.id;
    this.shownRelationship = relationship;
    this.shownElement = undefined;
    this.#shown(same);
  }

  #shown(same: boolean): void {
    this.hidden = !this.shownElement && !this.shownRelationship;
    this.#refill = true;
    if (!same) this.#replaceAll = true;
    // The same item again: its fields show its values unless typed in, as a new one's do.
    this.requestUpdate();
  }

  protected override render() {
    const element = this.shownElement;
    const relationship = this.shownRelationship;
    const relationshipFields = relationship ? relationshipFieldsOf(relationship) : undefined;
    return html`<div class="inspector-head">
        <span class="inspector-id"
          >${element ? element.id : relationship ? relationshipTitle(relationship) : ''}</span
        >
      </div>
      <datalist id="dd-kinds">${options(this.choices.kinds)}</datalist>
      <datalist id="dd-shapes">${options(this.choices.shapes)}</datalist>
      <datalist id="dd-relationship-kinds">${options(this.choices.relationshipKinds)}</datalist>
      <datalist id="dd-multiplicities">
        ${
          relationshipFields
            ? multiplicityChoices(this.choices, relationshipFields.kind).map(
                (c) => html`<option value=${c.value} label=${c.label}></option>`,
              )
            : ''
        }
      </datalist>
      <div class="inspector-fields" data-panel="element" ?hidden=${!element}>
        ${element ? this.#fields('element', FIELDS, fieldsOf(element)) : ''}
        <label
          >Shared styles<textarea
            data-field="sharedStyles"
            id=${elementId('shared-styles')}
            rows="2"
            class="grow"
            spellcheck="false"
            placeholder="container: fill=#438dd5 (one block per line)"
            .value=${live(this.#value('element', 'sharedStyles', this.sharedStyles))}
            aria-invalid=${this.#problem('element', 'sharedStyles') ? 'true' : nothing}
            title=${this.#problem('element', 'sharedStyles') ?? nothing}
          ></textarea>
        </label>
      </div>
      <div class="inspector-fields" data-panel="relationship" ?hidden=${!relationship}>
        ${
          relationship && relationshipFields
            ? this.#fields('relationship', RELATIONSHIP_FIELDS, relationshipFields)
            : ''
        }
      </div>`;
  }

  /** The panel's fields, showing `values`. */
  #fields<K extends string>(
    panel: Panel,
    specs: readonly FieldSpec<K>[],
    values: Readonly<Record<K, string>>,
  ) {
    return specs.map((f) => this.#field(panel, f, values[f.key]));
  }

  /** A field and its label; a field being typed in keeps its text (`#value`). */
  #field(panel: Panel, f: FieldSpec<string>, value: string) {
    const problem = this.#problem(panel, f.key);
    const invalid = problem === undefined ? nothing : 'true';
    const title = problem ?? nothing;
    const shown = live(this.#value(panel, f.key, value));
    switch (f.control) {
      case 'arrow':
        return html`<div class="field">
          ${f.label}<dd-arrow
            data-field=${f.key}
            id=${fieldId(panel, f.key)}
            .value=${shown}
            aria-invalid=${invalid}
            title=${title}
          ></dd-arrow>
        </div>`;
      case 'tags':
        return html`<div class="field">
          ${f.label}<dd-tags
            data-field=${f.key}
            id=${fieldId(panel, f.key)}
            .value=${shown}
            .suggestions=${f.key === 'classifiers' ? this.choices.classifiers : this.choices.tags}
            aria-invalid=${invalid}
            title=${title}
          ></dd-tags>
        </div>`;
      case 'props':
        return html`<div class="field">
          ${f.label}<dd-props
            data-field=${f.key}
            id=${fieldId(panel, f.key)}
            .value=${shown}
            aria-invalid=${invalid}
            title=${title}
          ></dd-props>
        </div>`;
      case 'style':
        return html`<details class="field style-field" open>
          <summary>${f.label}<code class="style-summary">${value || 'none'}</code></summary>
          <dd-style-editor
            data-field=${f.key}
            id=${fieldId(panel, f.key)}
            target=${panel === 'relationship' ? 'relationships' : 'elements'}
            .value=${shown}
            aria-invalid=${invalid}
            title=${title}
          ></dd-style-editor>
        </details>`;
      case 'select':
        return html`<label
          >${f.label}<select
            data-field=${f.key}
            id=${fieldId(panel, f.key)}
            .value=${shown}
            aria-invalid=${invalid}
            title=${title}
          >
            ${(f.options ?? []).map(
              (o) =>
                html`<option value=${o.value} ?selected=${o.value === value}>${o.label}</option>`,
            )}
          </select></label
        >`;
      case 'area': {
        const facts = f.key === 'facts';
        return html`<label
            >${f.label}<textarea
              data-field=${f.key}
              id=${fieldId(panel, f.key)}
              rows="2"
              class="grow"
              spellcheck=${facts ? 'false' : nothing}
              .value=${shown}
              aria-invalid=${invalid}
              title=${title}
            ></textarea
            >${
              facts
                ? html`<small class="facts-hint" ?hidden=${!this.factsHint}
                    >${this.factsHint}</small
                  >`
                : ''
            }</label
          >${facts && panel === 'element' ? this.#pickers() : ''}`;
      }
      default: {
        // Without a name, a line's Name field shows the id the core derives from the ends, greyed.
        const relationship = this.shownRelationship;
        const placeholder =
          panel === 'relationship' && f.key === 'name' && relationship
            ? isName(relationship.id)
              ? ''
              : relationship.id
            : (f.hint ?? '');
        return html`<label
          >${f.label}<input
            data-field=${f.key}
            id=${fieldId(panel, f.key)}
            list=${f.list ?? nothing}
            placeholder=${placeholder}
            spellcheck="false"
            .value=${shown}
            aria-invalid=${invalid}
            title=${title}
        /></label>`;
      }
    }
  }

  /**
   * The pickers under the element's Facts field: a pop-up for each fact that names an element.
   * Which entry each shows is set after rendering, from the field (`#syncPickers`).
   */
  #pickers() {
    return html`<div class="fact-pickers" ?hidden=${this.factPickers.length === 0}>
      ${this.factPickers.map(
        (p) =>
          html`<label class="fact-picker" title=${p.description}
            >${p.fact}<select data-fact=${p.fact}>
              ${p.choices.map((c) => html`<option value=${c.value}>${c.label}</option>`)}
            </select></label
          >`,
      )}
    </div>`;
  }

  /**
   * What field `key` shows for `value`: what it has unless the item was just set, and what is
   * typed there while it is, unless all are replaced.
   */
  #value(panel: Panel, key: string, value: string): string {
    const input = this.#input(panel, key);
    if (!input || this.#replaceAll) return value;
    return !this.#refill || typingIn(input) ? input.value : value;
  }

  #problem(panel: Panel, key: string): string | undefined {
    const shown = this.shownElement
      ? 'element'
      : this.shownRelationship
        ? 'relationship'
        : undefined;
    return panel === shown ? this.problems[key] : undefined;
  }

  #input(panel: Panel, key: string): Input | null {
    return this.querySelector<Input>(`[data-panel="${panel}"] [data-field="${key}"]`);
  }

  protected override updated(): void {
    this.#refill = false;
    this.#replaceAll = false;
    for (const area of this.querySelectorAll<HTMLTextAreaElement>('textarea.grow')) grow(area);
    this.querySelector<StyleEditor>('[data-panel="element"] dd-style-editor')?.showPortKeys(
      this.port,
    );
    this.#syncPickers();
    this.#check();
  }

  /** Sets each fact picker to what the Facts field says (the list always has it), or to none. */
  #syncPickers(): void {
    const facts = this.#input('element', 'facts');
    if (!facts) return;
    for (const select of this.querySelectorAll<HTMLSelectElement>('select[data-fact]')) {
      const value = factValue(facts.value, select.dataset['fact']!);
      select.value = value;
      if (select.value !== value) select.selectedIndex = -1;
    }
  }

  #typed<K extends string>(panel: Panel, specs: readonly FieldSpec<K>[]) {
    return Object.fromEntries(specs.map((f) => [f.key, this.#input(panel, f.key)?.value ?? '']));
  }

  /** Finds the fields of the shown panel that the edit as typed would refuse. */
  #check(): void {
    let problems: FieldProblems = {};
    let facts: string;
    if (this.shownElement) {
      if (!this.#input('element', 'id')) return;
      const typed = this.#typed('element', FIELDS) as unknown as ElementFields;
      facts = typed.facts;
      problems =
        this.checkElement?.(applyFields(this.shownElement, typed, this.isLine), {
          id: typed.id,
          sharedStyles: this.#input('element', 'sharedStyles')!.value,
        }) ?? {};
    } else if (this.shownRelationship) {
      if (!this.#input('relationship', 'label')) return;
      const typed = this.#typed(
        'relationship',
        RELATIONSHIP_FIELDS,
      ) as unknown as RelationshipFields;
      facts = typed.facts;
      const updated = applyRelationshipFields(this.shownRelationship, typed);
      problems = this.checkRelationship?.(updated.relationship, updated.name) ?? {};
    } else {
      return;
    }
    // A line without a value is left out of the item, so only the field can tell.
    const line = factsProblem(facts);
    if (line !== undefined) problems = { ...problems, facts: line };
    if (JSON.stringify(problems) !== JSON.stringify(this.problems)) this.problems = problems;
  }

  #changed(e: Event): void {
    if (this.#reverting) return;
    const target = e.target as HTMLElement;
    const fact = target.dataset['fact'];
    if (fact !== undefined && target instanceof HTMLSelectElement) {
      // A picked element sets that fact's line in the Facts field, and commits it.
      const facts = this.#input('element', 'facts')!;
      facts.value = withFact(facts.value, fact, target.value);
      grow(facts as HTMLTextAreaElement);
      this.#commit();
    }
    if (target.dataset.field) this.#commit();
    // A refused commit keeps the typed text: it stays marked.
    this.#check();
  }

  #keydown(e: KeyboardEvent): void {
    const field = e.target as Input;
    if (!field.dataset?.field) return;
    if (e.key === 'Escape') {
      this.#reverting = true;
      field.blur();
      this.#reverting = false;
      this.#refill = true;
      this.#replaceAll = true;
      this.requestUpdate();
    } else if (e.key === 'Enter' && (field.tagName === 'INPUT' || e.metaKey || e.ctrlKey)) {
      e.preventDefault();
      this.#commit();
    }
  }

  #commit(): void {
    const element = this.shownElement;
    if (element) {
      const typed = this.#typed('element', FIELDS) as unknown as ElementFields;
      // The app marks a value written for an element fact as naming the element
      // (Session.markElementFacts), as the native apps do.
      const updated = applyFields(element, typed, this.isLine);
      const sharedStyles = this.#input('element', 'sharedStyles')!.value;
      const id = typed.id.trim();
      const rename = id === localId(element) ? undefined : id;
      if (
        JSON.stringify(updated) === JSON.stringify(element) &&
        sharedStyles === this.sharedStyles &&
        rename === undefined
      )
        return;
      this.dispatchEvent(
        new CustomEvent('dd-update', {
          detail: { element: updated, sharedStyles, rename },
          bubbles: true,
        }),
      );
      return;
    }
    const relationship = this.shownRelationship;
    if (!relationship) return;
    const typed = this.#typed('relationship', RELATIONSHIP_FIELDS) as unknown as RelationshipFields;
    const updated = applyRelationshipFields(relationship, typed);
    const was = relationshipFieldsOf(relationship).name || undefined;
    if (
      JSON.stringify(updated.relationship) === JSON.stringify(relationship) &&
      updated.name === was
    )
      return;
    this.dispatchEvent(
      new CustomEvent('dd-update-relationship', { detail: updated, bubbles: true }),
    );
  }
}

/** Fits a text area to its text, up to a limit (CSS `field-sizing` where the browser has it). */
function grow(area: HTMLTextAreaElement): void {
  if (CSS.supports?.('field-sizing', 'content')) return;
  area.style.height = 'auto';
  area.style.height = `${Math.min(area.scrollHeight + 2, 180)}px`;
}

customElements.define('dd-inspector', ElementInspector);
