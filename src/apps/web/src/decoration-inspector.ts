import { html, nothing } from 'lit';
import type { PropertyDeclarations } from 'lit';
import { live } from 'lit/directives/live.js';
import type { Decoration } from '@diadraw/wasm';
import { LightElement } from './lit-field';
import { section } from './sections';

/** A field of a decoration's inspector: its text, or a key of its look. */
export type DecorationField =
  'text' | 'fill' | 'stroke' | 'fontColor' | 'fontSize' | 'bold' | 'italic';

/** What the inspector calls each kind of decoration. */
const TITLES: Readonly<Record<Decoration['kind'], string>> = {
  note: 'Note',
  text: 'Text',
  box: 'Box',
  legend: 'Legend',
  arrow: 'Arrow',
};

/** The look's fields, in the order the inspector shows them, with their labels. */
const LOOK: readonly { readonly key: Exclude<DecorationField, 'text'>; readonly label: string }[] =
  [
    { key: 'fill', label: 'Fill' },
    { key: 'stroke', label: 'Line' },
    { key: 'fontColor', label: 'Text colour' },
    { key: 'fontSize', label: 'Font size' },
    { key: 'bold', label: 'Bold' },
    { key: 'italic', label: 'Italic' },
  ];

const ON_OFF = new Set<DecorationField>(['bold', 'italic']);

/**
 * The look's fields a decoration of `kind` draws: a legend draws no bold, and an arrow is a line
 * (the core's legend_style_keys and arrow_style_keys, src/render/src/svg.cpp, which lowering warns
 * by).
 */
const lookOf = (kind: Decoration['kind']) =>
  kind === 'legend'
    ? LOOK.filter((f) => f.key !== 'bold')
    : kind === 'arrow'
      ? LOOK.filter((f) => f.key === 'stroke')
      : LOOK;

/**
 * `decoration` with `field` set to `value`, as the inspector writes it: the text, or a key of its
 * look. An empty value (or an unticked Bold or Italic) takes the key away, so the theme's look
 * shows again; a look left empty goes away too. A legend has no text and draws no bold, so neither
 * changes it. A box's label is optional, so a blank one goes away; a note or a text keeps its text
 * when the field is left blank.
 */
export function editedDecoration(
  decoration: Decoration,
  field: DecorationField,
  value: string,
): Decoration {
  const trimmed = value.trim();
  if (field === 'text') {
    if (decoration.kind === 'legend' || decoration.kind === 'arrow') {
      return decoration;
    }
    if (trimmed === '') {
      if (decoration.kind !== 'box' || decoration.text === undefined) {
        return decoration;
      }
      const { text: _gone, ...unlabelled } = decoration;
      return unlabelled;
    }
    return { ...decoration, text: value };
  }
  if (!lookOf(decoration.kind).some((f) => f.key === field)) {
    return decoration;
  }
  const style: Record<string, string> = { ...(decoration.style ?? {}) };
  if (trimmed === '' || (ON_OFF.has(field) && trimmed !== 'true')) {
    delete style[field];
  } else {
    style[field] = trimmed;
  }
  const { style: _old, ...rest } = decoration;
  return Object.keys(style).length ? { ...rest, style } : rest;
}

/** A decoration edited in the inspector: its index in the view's list, and how it reads now. */
export interface DecorationEditDetail {
  readonly index: number;
  readonly decoration: Decoration;
}

/**
 * `<dd-decoration-inspector>`, the properties of the one note, text, box or legend selected on the
 * canvas: its text (a legend has none) and its look, under a line that says it belongs to this
 * view only. A change fires `dd-decoration-edit` with the decoration as it now reads, which the app
 * writes back in its place.
 */
export class DecorationInspector extends LightElement {
  static override properties: PropertyDeclarations = {
    shown: { state: true },
  };

  /** The decoration shown, its index in the view's list and the view's id; nothing hides it. */
  declare private shown:
    | { readonly index: number; readonly view: string; readonly decoration: Decoration }
    | undefined;

  constructor() {
    super();
    this.shown = undefined;
  }

  override connectedCallback(): void {
    super.connectedCallback();
    this.classList.add('inspector', 'decoration-inspector');
    this.setAttribute('role', 'complementary');
    this.setAttribute('aria-label', 'Decoration properties');
    this.hidden = this.shown === undefined;
  }

  get decoration() {
    return this.shown;
  }

  set decoration(shown:
    | { readonly index: number; readonly view: string; readonly decoration: Decoration }
    | undefined,) {
    this.shown = shown;
    this.hidden = shown === undefined;
  }

  protected override render() {
    const shown = this.shown;
    if (!shown) {
      return nothing;
    }
    const { decoration, view } = shown;
    const style = decoration.style ?? {};
    return html`<div class="subject">
        <div>
          ${TITLES[decoration.kind]}<small
            >In this view only · <span class="inspector-id">${view}</span></small
          >
        </div>
      </div>
      <div class="inspector-fields">
        ${section('decoration.general', 'General', true, [
          decoration.kind === 'legend'
            ? html`<p class="properties-note">A legend lists what the view draws.</p>`
            : decoration.kind === 'arrow'
              ? html`<p class="properties-note">
                  From ${decoration.from?.id ?? '?'} to ${decoration.to?.id ?? '?'}
                </p>`
              : html`<label
                ><span>Text</span><textarea
                  data-decoration-field="text"
                  rows="2"
                  class="grow"
                  .value=${live(decoration.text ?? '')}
                  @change=${(e: Event) => this.#edit('text', (e.target as HTMLTextAreaElement).value)}
                ></textarea
              ></label>`,
        ])}
        ${section(
          'decoration.look',
          'Appearance',
          true,
          lookOf(decoration.kind).map(({ key, label }) =>
            ON_OFF.has(key)
              ? html`<label class="check"
                ><input
                  type="checkbox"
                  data-decoration-field=${key}
                  .checked=${live(style[key] === 'true' || style[key] === '1')}
                  @change=${(e: Event) =>
                    this.#edit(key, (e.target as HTMLInputElement).checked ? 'true' : '')}
                /><span>${label}</span></label
              >`
              : html`<label
                ><span>${label}</span><input
                  type=${key === 'fontSize' ? 'number' : 'text'}
                  min=${key === 'fontSize' ? '6' : nothing}
                  max=${key === 'fontSize' ? '96' : nothing}
                  data-decoration-field=${key}
                  spellcheck="false"
                  placeholder="from the theme"
                  .value=${live(style[key] ?? '')}
                  @change=${(e: Event) => this.#edit(key, (e.target as HTMLInputElement).value)}
              /></label>`,
          ),
        )}
      </div>`;
  }

  #edit(field: DecorationField, value: string): void {
    const shown = this.shown;
    if (!shown) {
      return;
    }
    const decoration = editedDecoration(shown.decoration, field, value);
    if (decoration === shown.decoration) {
      // Nothing to write (a blank note's text): the field shows the text again.
      this.requestUpdate();
      return;
    }
    this.dispatchEvent(
      new CustomEvent<DecorationEditDetail>('dd-decoration-edit', {
        bubbles: true,
        detail: { index: shown.index, decoration },
      }),
    );
  }
}

customElements.define('dd-decoration-inspector', DecorationInspector);

declare global {
  interface HTMLElementTagNameMap {
    'dd-decoration-inspector': DecorationInspector;
  }
}
