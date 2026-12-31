import { html, nothing } from 'lit';
import type { PropertyDeclarations } from 'lit';
import { live } from 'lit/directives/live.js';
import type { Element, FactPicker, FieldProblems, Relationship, StyleSwatch } from '@diadraw/wasm';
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
import { unsafeHTML } from 'lit/directives/unsafe-html.js';
import { icon } from './menus';
import { fieldChoices, multiplicityChoices, styleValue } from './field-editors';
import type { StyleEditor } from './controls';
import './controls';
import './tags-control';
import './properties-control';
import { elementId, lookId, relationshipId } from './automation-ids';
import { LightElement, typingIn, cssValues } from './lit-field';
import { LINES_HINT, appliesLines, grow } from './lines-field';
import { section } from './sections';
import type { ContainerFlow } from './view-layout';
import { DIRECTIONS } from './view-layout';
import type { RelationshipFields } from './relationship-fields';
import {
  ARROW_CHOICES,
  END_CHOICES,
  applyRelationshipFields,
  relationshipFieldsOf,
  isName,
  relationshipTitle,
} from './relationship-fields';

/** A field of the inspector. */
interface FieldSpec<K extends string> {
  key: K;
  label: string;
  /**
   * The control: a line of text unless given. `lines` is one that can hold several (Shift+Enter
   * starts one, Enter applies it, as in the canvas's own field); `area` is a text of its own, where
   * Enter starts a line.
   */
  control?: 'lines' | 'area' | 'style' | 'tags' | 'props' | 'select';
  list?: string;
  /** For `select`: the values and what the pop-up shows for them. */
  options?: readonly { readonly value: string; readonly label: string }[];
  hint?: string;
  /** The tooltip: what the text calls it. */
  dsl?: string;
}

const FIELDS: readonly FieldSpec<keyof ElementFields>[] = [
  { key: 'id', label: 'Id', dsl: 'the name before =' },
  { key: 'kind', label: 'Kind', list: 'dd-kinds', dsl: 'the kind after =' },
  { key: 'name', label: 'Label', control: 'lines', dsl: 'the quoted name after the kind' },
  { key: 'classifiers', label: 'Classifiers', control: 'tags', dsl: 'classifier' },
  { key: 'shape', label: 'Shape', list: 'dd-shapes', hint: 'from the kind', dsl: 'shape' },
  { key: 'tags', label: 'Tags', control: 'tags', dsl: 'tags' },
  { key: 'description', label: 'Description', control: 'area', dsl: 'description' },
  {
    key: 'compartments',
    label: 'Compartments (one line each, its word first)',
    control: 'area',
    hint: 'attribute + id: Int',
  },
  { key: 'on', label: 'Attached to', hint: 'none (an element id or a line name)', dsl: 'on' },
  { key: 'in', label: 'In groups', hint: 'none (element ids, comma-separated)', dsl: 'in' },
  { key: 'facts', label: 'Facts (one per line: name value)', control: 'area' },
  { key: 'style', label: 'Style', control: 'style', dsl: 'style' },
  { key: 'props', label: 'Properties', control: 'props', dsl: 'props' },
];

/**
 * The sections the panel folds an element's fields into, and those of a line: their ids (kept
 * open or closed in the browser, sections.ts), titles, whether they open by default and fields.
 */
interface Group<K extends string> {
  readonly id: string;
  readonly title: string;
  readonly open: boolean;
  readonly keys: readonly K[];
}

const GROUPS: readonly Group<keyof ElementFields>[] = [
  {
    id: 'element.general',
    title: 'General',
    open: true,
    keys: ['name', 'kind', 'shape'],
  },
  { id: 'element.appearance', title: 'Appearance', open: true, keys: ['style'] },
  { id: 'element.layout', title: 'Layout', open: false, keys: ['on', 'in'] },
  {
    id: 'element.advanced',
    title: 'Advanced',
    open: false,
    keys: ['id', 'classifiers', 'description', 'tags', 'facts', 'compartments', 'props'],
  },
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
  { key: 'label', label: 'Label', control: 'lines', dsl: 'the quoted label' },
  {
    key: 'arrow',
    label: 'Arrow',
    control: 'select',
    options: ARROW_CHOICES,
    dsl: 'the arrow, -> or <->',
  },
  ...endFields('source'),
  ...endFields('target'),
  { key: 'in', label: 'In groups', hint: 'none (element ids, comma-separated)', dsl: 'in' },
  { key: 'classifiers', label: 'Classifiers', control: 'tags', dsl: 'classifier' },
  { key: 'kind', label: 'Kind', list: 'dd-relationship-kinds', hint: 'none', dsl: 'kind' },
  { key: 'name', label: 'Name (optional id)', dsl: 'the name before =' },
  { key: 'tags', label: 'Tags', control: 'tags', dsl: 'tags' },
  { key: 'style', label: 'Style', control: 'style', dsl: 'style' },
  { key: 'props', label: 'Properties', control: 'props', dsl: 'props' },
  { key: 'facts', label: 'Facts (one per line: name value)', control: 'area' },
];

const RELATIONSHIP_GROUPS: readonly Group<keyof RelationshipFields>[] = [
  {
    id: 'relationship.general',
    title: 'General',
    open: true,
    keys: ['label', 'arrow'],
  },
  { id: 'relationship.appearance', title: 'Connection style', open: true, keys: ['style'] },
  {
    id: 'relationship.ends',
    title: 'Ends',
    open: false,
    keys: RELATIONSHIP_FIELDS.map((f) => f.key).filter(
      (k): k is keyof RelationshipFields => k.startsWith('source') || k.startsWith('target'),
    ),
  },
  {
    id: 'relationship.advanced',
    title: 'Advanced',
    open: false,
    keys: ['kind', 'name', 'in', 'classifiers', 'tags', 'facts', 'props'],
  },
];

/** The style key of the arrowhead at each end of a line. */
const MARKERS = { source: 'startArrow', target: 'endArrow' } as const;

/** A field's control: an <input>, a <textarea> or one of controls.ts, all with a text `value`. */
type Input = HTMLElement & { value: string };

/** Which of the two sets of fields is meant. */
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
 * A swatch's colour, as the native inspectors draw it (dd::host::normalized_color): `#rgb` or
 * `#rrggbb`, else none.
 */
function hexColour(value: string): string | undefined {
  return /^#(?:[0-9a-f]{3}|[0-9a-f]{6})$/i.test(value.trim()) ? value.trim() : undefined;
}

/**
 * `<dd-inspector>`: the properties of the selected element or relationship, as fields. Committing
 * a field (Enter, leaving it after a change, or a change in one of its controls) fires
 * `dd-update` with the whole updated element, the Shared styles field as typed and, when the Id
 * field changed, `rename` (the new last part of the id), or
 * `dd-update-relationship` with the updated relationship and its name; Escape puts the field
 * back. Set `choices`, `sharedStyles`, `port` and `body`, then `element`, or set `relationship` to show one;
 * undefined hides the panel.
 *
 * Kind, Tech and Shape suggest what the document and its libraries have, Tags are chips, Style is
 * the visual style editor (folded, with the style text as its summary), Properties a key/value
 * table, and Description grows with its text.
 *
 * While a field is typed in, `checkElement` or `checkRelationship` says which fields the edit
 * would refuse; those get a red outline (`aria-invalid`) and the reason as their tooltip.
 *
 * `flow` is the direction of the shown container's own children: a change fires `dd-flow-update`
 * with the element's id and the direction picked, empty for none of its own.
 *
 * Above the fields, `swatches` are the predefined styles of the view's theme: a click fires
 * `dd-style-tag` with the tag, which the app gives the item (or takes off it, when it has it).
 */
export class ElementInspector extends LightElement {
  static override properties: PropertyDeclarations = {
    shownElement: { state: true },
    flow: { attribute: false },
    shownRelationship: { state: true },
    choices: { attribute: false },
    sharedStyles: { attribute: false },
    port: { attribute: false },
    body: { attribute: false },
    factsHint: { attribute: false },
    factPickers: { attribute: false },
    drawn: { attribute: false },
    origins: { attribute: false },
    swatches: { attribute: false },
    problems: { state: true },
  };

  /** Which way the shown element's children flow; undefined when it has no direction to set. */
  declare flow: ContainerFlow | undefined;
  declare origins: Record<string, string>;
  resetValue: ((key: string) => string | undefined) | undefined;
  declare private shownElement: Element | undefined;
  declare private shownRelationship: Relationship | undefined;
  /** What Kind, Shape, Tech and Tags suggest. */
  declare choices: FieldChoices;
  /** The `style` blocks that apply to the element, one `selector: key=value;…` per line. */
  declare sharedStyles: string;
  /** Whether the element shown is a port, whose style editor offers its side (`side`). */
  declare port: boolean;
  /**
   * Whether the element shown is drawn with a body apart from its header or tab (a frame, a
   * swimlane, a UML container holding others), whose style editor offers its Body fill (`bodyFill`).
   */
  declare body: boolean;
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
  /**
   * The colours the canvas draws the shown item with (`fill`, `stroke`, `fontColor`): what its
   * unset colour wells show as inherited.
   */
  declare drawn: Readonly<Record<string, string>>;
  /** The predefined styles of the view's theme, for the shown item (see `Session.styleSwatches`). */
  declare swatches: readonly StyleSwatch[];
  /** The fields the edit as typed would refuse, and why. */
  declare private problems: FieldProblems;
  /**
   * Which fields an edit of the shown element would refuse, and why (see
   * `Session.elementProblems`): `element` with the typed fields applied, `id` and `sharedStyles`
   * as typed. Keys are field names (`id`, `kind`, `sharedStyles`, …).
   */
  checkElement:
    | ((element: Element, typed: { id: string; sharedStyles: string }) => FieldProblems)
    | undefined;
  /** Whether a name typed in the `on` field is a named line's rather than an element's. */
  isLine: ((name: string) => boolean) | undefined;
  /** The same for the shown relationship, with its `name` as typed. */
  checkRelationship:
    | ((relationship: Relationship, name: string | undefined) => FieldProblems)
    | undefined;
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
    this.body = false;
    this.factsHint = '';
    this.factPickers = [];
    this.drawn = {};
    this.swatches = [];
    this.flow = undefined;
    this.problems = {};
    this.addEventListener('change', (e) => this.#changed(e));
    this.addEventListener('input', (e) => {
      const area = e.target as HTMLElement;
      if (area instanceof HTMLTextAreaElement) {
        grow(area);
      }
      this.#check();
    });
    this.addEventListener('keydown', (e) => this.#keydown(e));
  }

  override connectedCallback(): void {
    super.connectedCallback();
    if (this.hasUpdated) {
      return;
    }
    this.classList.add('inspector');
    this.setAttribute('role', 'complementary');
    this.setAttribute('aria-label', 'Properties');
    this.hidden = !this.shownElement && !this.shownRelationship;
  }

  /** The element shown. Setting one, or none, also stops showing a relationship. */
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

  /** The relationship shown. Setting one, or none, also stops showing an element. */
  get relationship(): Relationship | undefined {
    return this.shownRelationship;
  }

  set relationship(relationship: Relationship | undefined) {
    const same = relationship !== undefined && relationship.id === this.shownRelationship?.id;
    this.shownRelationship = relationship;
    this.shownElement = undefined;
    this.#shown(same);
  }

  /**
   * Draws the new item. `same` says it is the one shown before, whose fields keep what is being
   * typed.
   */
  #shown(same: boolean): void {
    this.hidden = !this.shownElement && !this.shownRelationship;
    this.#refill = true;
    if (!same) {
      this.#replaceAll = true;
    }
    // The same item again: its fields show its values unless typed in, as a new one's do.
    this.requestUpdate();
  }

  /** Draws the name of the item and its fields. */
  protected override render() {
    const element = this.shownElement;
    const relationship = this.shownRelationship;
    const relationshipFields = relationship ? relationshipFieldsOf(relationship) : undefined;
    return html`<div class="subject">
        ${unsafeHTML(icon(element ? 'shapes' : 'connect'))}
        <div>
          ${element?.name || (relationship ? relationship.label || relationshipTitle(relationship) : '')}<small
            >${element ? html`${element.kind} · <span class="inspector-id">${element.id}</span>` : 'Connection'}</small
          >
        </div>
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
        ${element ? this.#groups('element', FIELDS, GROUPS, fieldsOf(element), this.#sharedStyles()) : ''}
      </div>
      <div class="inspector-fields" data-panel="relationship" ?hidden=${!relationship}>
        ${
          relationship && relationshipFields
            ? this.#groups(
                'relationship',
                RELATIONSHIP_FIELDS,
                RELATIONSHIP_GROUPS,
                relationshipFields,
              )
            : ''
        }
      </div>`;
  }

  /**
   * The predefined styles as a row of swatches, each in the fill and line colour its look gives
   * an element, pressed for the one the item has.
   */
  #swatches() {
    if (!this.swatches.length || (!this.shownElement && !this.shownRelationship)) {
      return nothing;
    }
    return html`<div class="dd-style-swatches" role="group" aria-label="Styles">
      ${this.swatches.map(
        (s) =>
          html`<button
            type="button"
            class="dd-style-swatch"
            id=${lookId(s.tag)}
            title=${s.on ? `Remove tag "${s.tag}"` : `Tag "${s.tag}"`}
            aria-label=${s.tag}
            aria-pressed=${s.on ? 'true' : 'false'}
            ${cssValues({
              '--look-fill': hexColour(s.fill) ?? 'transparent',
              '--look-stroke': hexColour(s.stroke) ?? 'currentColor',
            })}
            @click=${() =>
              this.dispatchEvent(
                new CustomEvent('dd-style-tag', { detail: { tag: s.tag }, bubbles: true }),
              )}
          ></button>`,
      )}
    </div>`;
  }

  /** Which way a container's children flow, in place of the view's direction. */
  #flow() {
    const flow = this.flow;
    if (!flow) {
      return nothing;
    }
    const around = DIRECTIONS.find((d) => d.value === flow.around)!.label;
    return html`<label
        ><span title="In the text: layout of … direction, in the view">Direction</span
        ><select id=${elementId('direction')} @change=${(e: Event) => this.#flowChanged(e)}>
          <option value="" .selected=${live(!flow.own)}>Inherited (${around})</option>
          ${DIRECTIONS.map(
            (d) =>
              html`<option value=${d.value} .selected=${live(flow.own === d.value)}
                >${d.label}</option
              >`,
          )}
        </select></label
      ><small class="layout-note" ?hidden=${flow.read}
        >No effect in this view: it needs the Layered layout and something shown inside.</small
      >`;
  }

  /** Asks the app to change which way the container's children flow. */
  #flowChanged(e: Event): void {
    const element = this.shownElement?.id;
    const direction = (e.target as HTMLSelectElement).value;
    if (element !== undefined && direction !== (this.flow?.own ?? '')) {
      this.dispatchEvent(
        new CustomEvent('dd-flow-update', { detail: { element, direction }, bubbles: true }),
      );
    }
  }

  /** The Shared styles field: the `style` blocks that the element's kind and tags pick. */
  #sharedStyles() {
    return html`<label title="style blocks"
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
    </label>`;
  }

  /** The panel's fields in their sections, showing `values`; `extra` ends the last section. */
  #groups<K extends string>(
    panel: Panel,
    specs: readonly FieldSpec<K>[],
    groups: readonly Group<K>[],
    values: Readonly<Record<K, string>>,
    extra: unknown = '',
  ) {
    return groups.map((g, i) =>
      section(g.id, g.title, g.open, [
        g.id === 'element.layout' ? this.#flow() : nothing,
        g.id === 'relationship.general' && this.shownRelationship
          ? html`<div>
                From &nbsp;
                ${this.shownRelationship.source.element || this.shownRelationship.source.relationship}
              </div>
              <div>
                To &nbsp;
                ${this.shownRelationship.target.element || this.shownRelationship.target.relationship}
              </div>`
          : nothing,
        g.id.endsWith('.advanced') ? this.#swatches() : nothing,
        ...g.keys.flatMap((key) => {
          const f = specs.find((s) => s.key === key);
          if (!f) {
            return [];
          }
          const field = this.#field(panel, f, values[key]);
          if ((key === 'sourceRole' || key === 'targetRole') && this.shownRelationship) {
            const side = key === 'sourceRole' ? 'source' : 'target';
            const override = this.#marker(side);
            return [
              html`<strong
                  >${side === 'source' ? 'Source' : 'Target'} ·
                  ${this.shownRelationship[side].element}</strong
                >
                ${override ? this.#markerNote(side, `Marker overridden by ${override}.`) : nothing}`,
              field,
            ];
          }
          // A line both ways whose style takes the source's arrowhead away is drawn as one way.
          if (
            key === 'arrow' &&
            this.shownRelationship?.bidirectional &&
            this.#marker('source') === 'none'
          ) {
            return [
              field,
              this.#markerNote('source', 'Its style hides the arrowhead at the source.'),
            ];
          }
          return [field];
        }),
        i === groups.length - 1 ? extra : '',
      ]),
    );
  }

  /** The arrowhead the shown line's own style sets at an end, over its arrow and its facts. */
  #marker(side: 'source' | 'target'): string | undefined {
    const line = this.shownRelationship;
    return line && styleValue(relationshipFieldsOf(line).style, MARKERS[side]);
  }

  /** A note on an end's arrowhead that the style sets, with a button that takes it back. */
  #markerNote(side: 'source' | 'target', note: string) {
    const automatic = () =>
      this.querySelector<StyleEditor>('[data-panel="relationship"] dd-style-editor')?.setKey(
        MARKERS[side],
        '',
      );
    return html`<div class="marker-warning">
      ${note} <button type="button" class="tool" @click=${automatic}>Use automatic marker</button>
    </div>`;
  }

  /** A field and its label; a field being typed in keeps its text (`#value`). */
  #field(panel: Panel, f: FieldSpec<string>, value: string) {
    const problem = this.#problem(panel, f.key);
    const invalid = problem === undefined ? nothing : 'true';
    const title = problem ?? nothing;
    const shown = live(this.#value(panel, f.key, value));
    // The caption, with what the text calls the field as its tooltip.
    const label = f.dsl
      ? html`<span class="field-name" title="In the text: ${f.dsl}">${f.label}</span>`
      : f.label;
    switch (f.control) {
      case 'tags':
        return html`<div class="field">
          ${label}<dd-tags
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
          ${label}<dd-props
            data-field=${f.key}
            id=${fieldId(panel, f.key)}
            .value=${shown}
            aria-invalid=${invalid}
            title=${title}
          ></dd-props>
        </div>`;
      case 'style':
        // Its section folds it; the caption says what the text calls it.
        return html`<div class="field style-field">
          <dd-style-editor
            data-field=${f.key}
            id=${fieldId(panel, f.key)}
            target=${panel === 'relationship' ? 'relationships' : 'elements'}
            .inherited=${this.drawn}
            .origins=${this.origins}
            .resetValue=${this.resetValue}
            .value=${shown}
            aria-invalid=${invalid}
            title=${title}
          ></dd-style-editor>
        </div>`;
      case 'select':
        return html`<label
          >${label}<select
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
      case 'lines':
        return html`<label
          >${label}<textarea
            data-field=${f.key}
            id=${fieldId(panel, f.key)}
            rows="1"
            class="grow lines"
            spellcheck="false"
            .value=${shown}
            aria-invalid=${invalid}
            title=${problem ?? LINES_HINT}
          ></textarea
        ></label>`;
      case 'area': {
        const facts = f.key === 'facts';
        return html`<label
            >${label}<textarea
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
          >${label}<input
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
    if (!input || this.#replaceAll) {
      return value;
    }
    return !this.#refill || typingIn(input) ? input.value : value;
  }

  /** What is wrong with a field of the item shown, if anything. */
  #problem(panel: Panel, key: string): string | undefined {
    const shown = this.shownElement
      ? 'element'
      : this.shownRelationship
        ? 'relationship'
        : undefined;
    return panel === shown ? this.problems[key] : undefined;
  }

  /** The control of a field. */
  #input(panel: Panel, key: string): Input | null {
    return this.querySelector<Input>(`[data-panel="${panel}"] [data-field="${key}"]`);
  }

  /**
   * After each draw: fits the text areas to their text, sets the style editor and the pickers, and
   * checks the fields.
   */
  protected override updated(): void {
    this.#refill = false;
    this.#replaceAll = false;
    for (const area of this.querySelectorAll<HTMLTextAreaElement>('textarea.grow')) {
      grow(area);
    }
    const editor = this.querySelector<StyleEditor>('[data-panel="element"] dd-style-editor');
    editor?.showPortKeys(this.port);
    editor?.showBodyKeys(this.body);
    this.#syncPickers();
    this.#check();
  }

  /** Sets each fact picker to what the Facts field says (the list always has it), or to none. */
  #syncPickers(): void {
    const facts = this.#input('element', 'facts');
    if (!facts) {
      return;
    }
    for (const select of this.querySelectorAll<HTMLSelectElement>('select[data-fact]')) {
      const value = factValue(facts.value, select.dataset.fact!);
      select.value = value;
      if (select.value !== value) {
        select.selectedIndex = -1;
      }
    }
  }

  /** The values of the fields as typed, by key. */
  #typed<K extends string>(panel: Panel, specs: readonly FieldSpec<K>[]) {
    return Object.fromEntries(specs.map((f) => [f.key, this.#input(panel, f.key)?.value ?? '']));
  }

  /** Finds the fields of the shown panel that the edit as typed would refuse. */
  #check(): void {
    let problems: FieldProblems = {};
    let facts: string;
    if (this.shownElement) {
      if (!this.#input('element', 'id')) {
        return;
      }
      const typed = this.#typed('element', FIELDS) as unknown as ElementFields;
      facts = typed.facts;
      problems =
        this.checkElement?.(applyFields(this.shownElement, typed, this.isLine), {
          id: typed.id,
          sharedStyles: this.#input('element', 'sharedStyles')!.value,
        }) ?? {};
    } else if (this.shownRelationship) {
      if (!this.#input('relationship', 'label')) {
        return;
      }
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
    if (line !== undefined) {
      problems = { ...problems, facts: line };
    }
    if (JSON.stringify(problems) !== JSON.stringify(this.problems)) {
      this.problems = problems;
    }
  }

  /**
   * Applies a field that was changed. A fact picked from a list is first written into the Facts
   * field.
   */
  #changed(e: Event): void {
    if (this.#reverting) {
      return;
    }
    const target = e.target as HTMLElement;
    const fact = target.dataset.fact;
    if (fact !== undefined && target instanceof HTMLSelectElement) {
      // A picked element sets that fact's line in the Facts field, and commits it.
      const facts = this.#input('element', 'facts')!;
      facts.value = withFact(facts.value, fact, target.value);
      grow(facts as HTMLTextAreaElement);
      this.#commit();
    }
    if (target.dataset.field) {
      this.#commit();
    }
    // A refused commit keeps the typed text: it stays marked.
    this.#check();
  }

  /**
   * The keys of a field: Escape puts every field back to the item's values. Enter applies a field
   * of one line, and the label's, where Shift+Enter starts a line. ⌘/Ctrl+Enter applies any field.
   */
  #keydown(e: KeyboardEvent): void {
    const field = e.target as Input;
    if (!field.dataset?.field) {
      return;
    }
    if (e.key === 'Escape') {
      this.#reverting = true;
      field.blur();
      this.#reverting = false;
      this.#refill = true;
      this.#replaceAll = true;
      this.requestUpdate();
    } else if (
      (e.key === 'Enter' && (field.tagName === 'INPUT' || e.metaKey || e.ctrlKey)) ||
      (field.classList.contains('lines') && appliesLines(e))
    ) {
      e.preventDefault();
      this.#commit();
    }
  }

  /** Asks the app to write the fields, if they say something other than the item does. */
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
      ) {
        return;
      }
      this.dispatchEvent(
        new CustomEvent('dd-update', {
          detail: { element: updated, sharedStyles, rename },
          bubbles: true,
        }),
      );
      return;
    }
    const relationship = this.shownRelationship;
    if (!relationship) {
      return;
    }
    const typed = this.#typed('relationship', RELATIONSHIP_FIELDS) as unknown as RelationshipFields;
    const updated = applyRelationshipFields(relationship, typed);
    const was = relationshipFieldsOf(relationship).name || undefined;
    if (
      JSON.stringify(updated.relationship) === JSON.stringify(relationship) &&
      updated.name === was
    ) {
      return;
    }
    this.dispatchEvent(
      new CustomEvent('dd-update-relationship', { detail: updated, bubbles: true }),
    );
  }
}

customElements.define('dd-inspector', ElementInspector);
