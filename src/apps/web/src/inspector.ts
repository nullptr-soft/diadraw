import type { Element, FieldProblems, Relationship } from '@diadraw/wasm';
import type { ElementFields } from './element-fields';
import { applyFields, factsProblem, fieldsOf, localId } from './element-fields';
import type { Choice, FieldChoices } from './field-editors';
import { fieldChoices, multiplicityChoices } from './field-editors';
import type { StyleEditor, TagsControl } from './controls';
import { typingIn } from './controls';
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

const escape = (text: string): string =>
  text.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');

function fieldHtml(panel: 'element' | 'relationship', f: FieldSpec<string>): string {
  const field = `data-field="${f.key}"`;
  const target = panel === 'relationship' ? 'relationships' : 'elements';
  switch (f.control) {
    case 'arrow':
      return `<div class="field">${f.label}<dd-arrow ${field}></dd-arrow></div>`;
    case 'tags':
      return `<div class="field">${f.label}<dd-tags ${field}></dd-tags></div>`;
    case 'props':
      return `<div class="field">${f.label}<dd-props ${field}></dd-props></div>`;
    case 'style':
      return `<details class="field style-field" open><summary>${f.label}<code class="style-summary"></code></summary><dd-style-editor ${field} target="${target}"></dd-style-editor></details>`;
    case 'select':
      return `<label>${f.label}<select ${field}>${(f.options ?? [])
        .map((o) => `<option value="${escape(o.value)}">${escape(o.label)}</option>`)
        .join('')}</select></label>`;
    case 'area':
      // The Facts field says under it what the item's kind declares (`factsHint`).
      return `<label>${f.label}<textarea ${field} rows="2" class="grow"${
        f.key === 'facts' ? ' spellcheck="false"' : ''
      }></textarea>${f.key === 'facts' ? '<small class="facts-hint" hidden></small>' : ''}</label>`;
    default:
      return `<label>${f.label}<input ${field} ${f.list ? `list="${f.list}"` : ''} placeholder="${f.hint ?? ''}" spellcheck="false"></label>`;
  }
}

/** `<option>`s of a datalist; a library's entries show their label and alias. */
const options = (choices: readonly Choice[]): string =>
  choices
    .map(
      (c) =>
        `<option value="${escape(c.value)}"${
          c.group && c.label !== c.value ? ` label="${escape(`${c.label} (${c.group})`)}"` : ''
        }>`,
    )
    .join('');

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
export class ElementInspector extends HTMLElement {
  #element: Element | undefined;
  #relationship: Relationship | undefined;
  #choices: FieldChoices = fieldChoices(undefined);
  /** The `style` blocks that apply to the element, one `selector: key=value;…` per line. */
  sharedStyles = '';
  /** Whether the element shown is a port, whose style editor offers its side (`side`). */
  port = false;
  /**
   * What the facts of the shown item's kind take, under the Facts field (see
   * `Session.elementFactsHint`); set before `element` or `relationship`.
   */
  factsHint = '';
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

  connectedCallback(): void {
    if (this.childElementCount) return;
    this.classList.add('inspector');
    this.setAttribute('role', 'complementary');
    this.setAttribute('aria-label', 'Properties');
    this.innerHTML = `
      <div class="inspector-head"><span class="inspector-id"></span></div>
      <datalist id="dd-kinds"></datalist>
      <datalist id="dd-shapes"></datalist>
      <datalist id="dd-relationship-kinds"></datalist>
      <datalist id="dd-multiplicities"></datalist>
      <div class="inspector-fields" data-panel="element">${FIELDS.map((f) =>
        fieldHtml('element', f),
      ).join('')}
        <label>Shared styles<textarea data-field="sharedStyles" rows="2" class="grow" spellcheck="false"
          placeholder="container: fill=#438dd5 (one block per line)"></textarea></label></div>
      <div class="inspector-fields" data-panel="relationship" hidden>${RELATIONSHIP_FIELDS.map(
        (f) => fieldHtml('relationship', f),
      ).join('')}</div>`;
    this.#fillChoices();
    this.addEventListener('change', (e) => {
      if ((e.target as HTMLElement).dataset.field) this.#commit();
      // A refused commit keeps the typed text: it stays marked.
      this.#check();
    });
    this.addEventListener('input', (e) => {
      const area = e.target as HTMLElement;
      if (area instanceof HTMLTextAreaElement) grow(area);
      this.#check();
    });
    this.addEventListener('keydown', (e) => {
      const field = e.target as Input;
      if (!field.dataset.field) return;
      if (e.key === 'Escape') {
        this.#fill(true);
        field.blur();
      } else if (e.key === 'Enter' && (field.tagName === 'INPUT' || e.metaKey || e.ctrlKey)) {
        e.preventDefault();
        this.#commit();
      }
    });
    this.hidden = true;
  }

  /** What Kind, Shape, Tech and Tags suggest. */
  set choices(choices: FieldChoices) {
    this.#choices = choices;
    if (this.childElementCount) this.#fillChoices();
  }

  #fillChoices(): void {
    const set = (id: string, html: string) => {
      const list = this.querySelector(`#${id}`)!;
      if (list.innerHTML !== html) list.innerHTML = html;
    };
    set('dd-kinds', options(this.#choices.kinds));
    set('dd-shapes', options(this.#choices.shapes));
    set('dd-relationship-kinds', options(this.#choices.relationshipKinds));
    if (this.#relationship) this.#fillMultiplicities(this.#relationship.kind ?? '');
    for (const tags of this.querySelectorAll<TagsControl>('dd-tags'))
      tags.suggestions =
        tags.dataset['field'] === 'classifiers' ? this.#choices.classifiers : this.#choices.tags;
  }

  /** What the ends' Multiplicity fields suggest for a line of `kind` (er.relates' crow's feet). */
  #fillMultiplicities(kind: string): void {
    const list = this.querySelector('#dd-multiplicities')!;
    const html = multiplicityChoices(this.#choices, kind)
      .map((c) => `<option value="${escape(c.value)}" label="${escape(c.label)}">`)
      .join('');
    if (list.innerHTML !== html) list.innerHTML = html;
  }

  get element(): Element | undefined {
    return this.#element;
  }

  set element(element: Element | undefined) {
    const same = element !== undefined && element.id === this.#element?.id;
    this.#element = element;
    if (element) this.#relationship = undefined;
    this.#show(same);
  }

  get relationship(): Relationship | undefined {
    return this.#relationship;
  }

  set relationship(relationship: Relationship | undefined) {
    const same = relationship !== undefined && relationship.id === this.#relationship?.id;
    this.#relationship = relationship;
    if (relationship) this.#element = undefined;
    this.#show(same);
  }

  #show(same: boolean): void {
    this.hidden = !this.#element && !this.#relationship;
    this.#panel('element').hidden = !this.#element;
    this.#panel('relationship').hidden = !this.#relationship;
    if (!this.hidden) this.#fill(!same);
  }

  #panel(name: 'element' | 'relationship'): HTMLElement {
    return this.querySelector(`[data-panel="${name}"]`)!;
  }

  #field(panel: 'element' | 'relationship', key: string): Input {
    return this.#panel(panel).querySelector(`[data-field="${key}"]`)!;
  }

  /** Shows the item's values; a field being typed in keeps its text unless `all`. */
  #fill(all: boolean): void {
    const put = <K extends string>(
      panel: 'element' | 'relationship',
      specs: readonly FieldSpec<K>[],
      fields: Readonly<Record<K, string>>,
    ) => {
      for (const f of specs) {
        const input = this.#field(panel, f.key);
        if (!all && typingIn(input)) continue;
        input.value = fields[f.key];
        if (input instanceof HTMLTextAreaElement) grow(input);
        if (f.control === 'style') {
          const summary = input.closest('details')!.querySelector('.style-summary')!;
          summary.textContent = fields[f.key] || 'none';
        }
      }
    };
    const id = this.querySelector('.inspector-id')!;
    for (const hint of this.querySelectorAll<HTMLElement>('.facts-hint')) {
      hint.textContent = this.factsHint;
      hint.hidden = !this.factsHint;
    }
    if (this.#element) {
      id.textContent = this.#element.id;
      put('element', FIELDS, fieldsOf(this.#element));
      this.#panel('element').querySelector<StyleEditor>('dd-style-editor')?.showPortKeys(this.port);
      const shared = this.#field('element', 'sharedStyles');
      if (all || !typingIn(shared)) shared.value = this.sharedStyles;
      grow(shared as HTMLTextAreaElement);
    } else if (this.#relationship) {
      id.textContent = relationshipTitle(this.#relationship);
      const fields = relationshipFieldsOf(this.#relationship);
      put('relationship', RELATIONSHIP_FIELDS, fields);
      this.#fillMultiplicities(fields.kind);
      // Without a name, the field shows the id the core derives from the ends, greyed.
      (this.#field('relationship', 'name') as HTMLInputElement).placeholder = isName(
        this.#relationship.id,
      )
        ? ''
        : this.#relationship.id;
    }
    this.#check();
  }

  #typed<K extends string>(panel: 'element' | 'relationship', specs: readonly FieldSpec<K>[]) {
    return Object.fromEntries(specs.map((f) => [f.key, this.#field(panel, f.key).value]));
  }

  /** Marks the fields of the shown panel that the edit as typed would refuse. */
  #check(): void {
    let panel: 'element' | 'relationship';
    let problems: FieldProblems = {};
    let facts: string;
    if (this.#element) {
      panel = 'element';
      const typed = this.#typed('element', FIELDS) as unknown as ElementFields;
      facts = typed.facts;
      problems =
        this.checkElement?.(applyFields(this.#element, typed, this.isLine), {
          id: typed.id,
          sharedStyles: this.#field('element', 'sharedStyles').value,
        }) ?? {};
    } else if (this.#relationship) {
      panel = 'relationship';
      const typed = this.#typed(
        'relationship',
        RELATIONSHIP_FIELDS,
      ) as unknown as RelationshipFields;
      facts = typed.facts;
      const updated = applyRelationshipFields(this.#relationship, typed);
      problems = this.checkRelationship?.(updated.relationship, updated.name) ?? {};
    } else {
      return;
    }
    // A line without a value is left out of the item, so only the field can tell.
    const line = factsProblem(facts);
    if (line !== undefined) problems = { ...problems, facts: line };
    for (const input of this.#panel(panel).querySelectorAll<HTMLElement>('[data-field]')) {
      const problem = problems[input.dataset.field!];
      if (problem === undefined) {
        if (!input.hasAttribute('aria-invalid')) continue;
        input.removeAttribute('aria-invalid');
        input.removeAttribute('title');
      } else {
        input.setAttribute('aria-invalid', 'true');
        input.title = problem;
      }
    }
  }

  #commit(): void {
    const element = this.#element;
    if (element) {
      const typed = this.#typed('element', FIELDS) as unknown as ElementFields;
      const updated = applyFields(element, typed, this.isLine);
      const sharedStyles = this.#field('element', 'sharedStyles').value;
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
    const relationship = this.#relationship;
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
