import { html, nothing } from 'lit';
import type { PropertyDeclarations } from 'lit';
import { live } from 'lit/directives/live.js';
import type { Decoration } from '@diadraw/wasm';
import { annotationId } from './automation-ids';
import './controls';
import type { DecorationField, ShownDecoration } from './decoration-fields';
import type { Choice } from './field-editors';
import {
  aroundLines,
  aroundSuggestions,
  lookText,
  placeOf,
  PLACES,
  referenceChoices,
} from './decoration-fields';
import { LightElement } from './lit-field';
import { section } from './sections';
import './selectors-control';

/** What the inspector calls each kind of decoration. */
const TITLES: Readonly<Record<Decoration['kind'], string>> = {
  note: 'Note',
  text: 'Text',
  box: 'Box',
  legend: 'Legend',
  arrow: 'Arrow',
};

/** A field of the decoration changed in the inspector. */
export interface DecorationEditDetail {
  readonly field: DecorationField;
  readonly value: string;
}

/**
 * `<dd-decoration-inspector>`, the properties of the one note, text, box, legend or arrow selected
 * on the canvas: its text (a legend and an arrow have none), its name, where it is (what a box goes
 * around) and its look, under a line that says it belongs to this view only. A change fires
 * `dd-decoration-edit` with the field and its new value, which the app writes
 * (decoration-fields.ts).
 */
export class DecorationInspector extends LightElement {
  static override properties: PropertyDeclarations = {
    shown: { state: true },
    typed: { state: true },
  };

  /** The decoration shown; nothing hides it. */
  declare private shown: ShownDecoration | undefined;
  /** What the Name field says while that is not written: it is being typed, or was refused. */
  declare private typed: string | undefined;
  /** A name the app refused, asked for on Enter: leaving the field does not ask again. */
  #refused: string | undefined;
  /** The elements the shown decoration can name, which typing its name does not change. */
  #offered:
    | {
        readonly by: ShownDecoration;
        readonly work: (shown: ShownDecoration) => readonly Choice[];
        readonly choices: readonly Choice[];
      }
    | undefined;
  /** Why the decoration cannot have a name (empty: none), or undefined when it can. */
  nameProblem: ((shown: ShownDecoration, name: string) => string | undefined) | undefined;

  constructor() {
    super();
    this.shown = undefined;
    this.typed = undefined;
  }

  override connectedCallback(): void {
    super.connectedCallback();
    this.classList.add('inspector', 'decoration-inspector');
    this.setAttribute('role', 'complementary');
    this.setAttribute('aria-label', 'Decoration properties');
    this.hidden = this.shown === undefined;
  }

  /** The decoration shown. Another one, or another name, drops the name being typed. */
  get decoration(): ShownDecoration | undefined {
    return this.shown;
  }

  set decoration(shown: ShownDecoration | undefined) {
    const before = this.shown;
    if (
      shown?.view.id !== before?.view.id ||
      shown?.index !== before?.index ||
      shown?.decoration.name !== before?.decoration.name
    ) {
      this.typed = undefined;
      this.#refused = undefined;
    }
    this.shown = shown;
    this.hidden = shown === undefined;
  }

  /** Sets the pickers once their options are there; one that was refused goes back too. */
  protected override updated(): void {
    const decoration = this.shown?.decoration;
    for (const picker of this.querySelectorAll<HTMLSelectElement>('select[data-field]')) {
      if (decoration) {
        picker.value =
          picker.dataset.field === 'place' ? placeOf(decoration) : (decoration.reference ?? '');
      }
    }
  }

  /** Draws the fields of the decoration; nothing when there is none. */
  protected override render() {
    const { shown } = this;
    if (!shown) {
      return nothing;
    }
    const { decoration, view } = shown;
    const { kind } = decoration;
    return html`<div class="subject">
        <div>
          ${TITLES[kind]}<small
            >In this view only · <span class="inspector-id">${view.id}</span></small
          >
        </div>
      </div>
      <div class="inspector-fields">
        ${section('decoration.general', 'General', true, [
          kind === 'legend'
            ? html`<p class="properties-note">A legend lists what the view draws.</p>`
            : kind === 'arrow'
              ? html`<p class="properties-note">
                  From ${decoration.from?.id ?? '?'} to ${decoration.to?.id ?? '?'}
                </p>`
              : html`<label
                  ><span>Text</span><textarea
                    data-field="text"
                    id=${annotationId('text')}
                    rows="2"
                    class="grow"
                    .value=${live(decoration.text ?? '')}
                    @change=${this.#changed}
                  ></textarea
                ></label>`,
          this.#name(shown),
          kind === 'box' ? this.#around(shown) : kind === 'arrow' ? nothing : this.#place(shown),
        ])}
        ${section(
          'decoration.look',
          'Appearance',
          true,
          html`<div class="field style-field">
            <dd-style-editor
              data-field="style"
              id=${annotationId('style')}
              target=${kind}
              .inherited=${shown.drawn.look}
              .origins=${{ default: 'Default' }}
              .resetValue=${() => 'the default'}
              .value=${lookText(decoration)}
              @change=${this.#changed}
            ></dd-style-editor>
          </div>`,
        )}
      </div>`;
  }

  /** The Name field, which keeps a refused name and says what is wrong with it. */
  #name(shown: ShownDecoration) {
    const { typed } = this;
    const problem = typed === undefined ? undefined : this.nameProblem?.(shown, typed.trim());
    return html`<label
      ><span title="What the view's text calls it, as an arrow to it does">Name</span
      ><input
        data-field="name"
        id=${annotationId('name')}
        spellcheck="false"
        placeholder="none"
        .value=${live(typed ?? shown.decoration.name ?? '')}
        aria-invalid=${problem === undefined ? nothing : 'true'}
        title=${problem ?? nothing}
        @input=${(e: Event) => {
          this.typed = (e.target as HTMLInputElement).value;
          this.#refused = undefined;
        }}
        @change=${this.#changed}
        @keydown=${this.#nameKey}
    /></label>`;
  }

  /** The Place pop-up, with the element it is beside when it goes by one. */
  #place(shown: ShownDecoration) {
    const { decoration } = shown;
    return html`<label
        ><span title="In the text: below, above, left of, right of, at">Place</span
        ><select
          data-field="place"
          id=${annotationId('place')}
          @change=${this.#changed}
        >
          ${PLACES.map((p) => html`<option value=${p.value}>${p.label}</option>`)}
        </select></label
      >${
        decoration.placement
          ? html`<label
              ><span>${decoration.kind === 'note' ? 'Attached to' : 'Beside'}</span
              ><select
                data-field="reference"
                id=${annotationId('reference')}
                @change=${this.#changed}
              >
                ${this.#offers(shown, referenceChoices).map(
                  (c) => html`<option value=${c.value}>${c.label}</option>`,
                )}
              </select></label
            >`
          : nothing
      }`;
  }

  /** The elements a box goes around. */
  #around(shown: ShownDecoration) {
    return html`<div class="field">
        <span title="In the text: around">Goes around</span
        ><dd-selectors
          data-field="around"
          id=${annotationId('around')}
          label="Goes around"
          adds="add one"
          .suggestions=${this.#offers(shown, aroundSuggestions)}
          .value=${aroundLines(shown)}
          @change=${this.#changed}
        ></dd-selectors>
      </div>
      ${
        shown.decoration.around?.length
          ? nothing
          : html`<small class="layout-note">At a place of its own until it goes around one</small>`
      }`;
  }

  /** The choices that `work` makes for the decoration, worked out once while it is shown. */
  #offers(
    shown: ShownDecoration,
    work: (shown: ShownDecoration) => readonly Choice[],
  ): readonly Choice[] {
    if (this.#offered?.by !== shown || this.#offered.work !== work) {
      this.#offered = { by: shown, work, choices: work(shown) };
    }
    return this.#offered.choices;
  }

  /** Enter writes the name, Escape puts back the one it has. */
  #nameKey = (e: KeyboardEvent): void => {
    const input = e.target as HTMLInputElement;
    if (e.key === 'Enter') {
      e.preventDefault();
      this.#edit('name', input.value);
    } else if (e.key === 'Escape') {
      e.stopPropagation();
      this.typed = undefined;
      input.value = this.shown?.decoration.name ?? '';
      input.blur();
    }
  };

  #changed = (e: Event): void => {
    // The control that says it changed, not one inside it.
    const control = e.currentTarget as HTMLElement & { readonly value: string };
    const field = control.dataset.field as DecorationField;
    if (field !== 'name' || control.value !== this.#refused) {
      this.#edit(field, control.value);
    }
  };

  /**
   * Asks the app to write a field, with `dd-decoration-edit`. A name that is refused stays in its
   * field.
   */
  #edit(field: DecorationField, value: string): void {
    if (!this.shown) {
      return;
    }
    if (field === 'name') {
      if (value.trim() === (this.shown.decoration.name ?? '')) {
        this.typed = undefined;
        this.requestUpdate();
        return;
      }
      // A name that is refused stays, to be corrected. (One that is written takes it back.)
      this.typed = value;
    }
    this.dispatchEvent(
      new CustomEvent<DecorationEditDetail>('dd-decoration-edit', {
        bubbles: true,
        detail: { field, value },
      }),
    );
    if (field === 'name') {
      this.#refused = this.typed;
    }
    // What was not written shows again as it is (a blank note's text, a picker refused).
    this.requestUpdate();
  }
}

customElements.define('dd-decoration-inspector', DecorationInspector);

declare global {
  interface HTMLElementTagNameMap {
    'dd-decoration-inspector': DecorationInspector;
  }
}
