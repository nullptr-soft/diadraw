import { html, nothing } from 'lit';
import type { PropertyDeclarations } from 'lit';
import { live } from 'lit/directives/live.js';
import type { Group } from '@diadraw/wasm';
import { groupingId } from './automation-ids';
import { LightElement } from './lit-field';
import { appliesLine } from './lines-field';
import { section } from './sections';

/** The title typed for a group. */
export interface GroupEditDetail {
  readonly id: string;
  readonly name: string;
}

/**
 * `<dd-group-inspector>`, the properties of the one group selected on the canvas: its title. A
 * change fires `dd-group-edit` with the group's id and the title typed, which the app writes.
 */
export class GroupInspector extends LightElement {
  static override properties: PropertyDeclarations = { shown: { state: true } };

  /** The group shown; nothing hides it. */
  declare private shown: Group | undefined;

  constructor() {
    super();
    this.shown = undefined;
  }

  override connectedCallback(): void {
    super.connectedCallback();
    this.classList.add('inspector', 'group-inspector');
    this.setAttribute('role', 'complementary');
    this.setAttribute('aria-label', 'Group properties');
    this.hidden = this.shown === undefined;
  }

  /** The group shown. */
  get group(): Group | undefined {
    return this.shown;
  }

  set group(group: Group | undefined) {
    this.shown = group;
    this.hidden = group === undefined;
  }

  /** Draws the title's field; nothing when there is no group. */
  protected override render() {
    const { shown } = this;
    if (!shown) {
      return nothing;
    }
    return html`<div class="subject">
        <div>${shown.name}<small>Group</small></div>
      </div>
      <div class="inspector-fields">
        ${section(
          'group.general',
          'General',
          true,
          html`<label
            >Title<input
              data-field="title"
              id=${groupingId('title')}
              .value=${live(shown.name)}
              @change=${this.#changed}
              @keydown=${this.#key}
          /></label>`,
        )}
      </div>`;
  }

  /** Enter writes the title, Escape puts back the one the group has. */
  #key = (e: KeyboardEvent): void => {
    const field = e.target as HTMLInputElement;
    if (appliesLine(e)) {
      e.preventDefault();
      field.blur();
    } else if (e.key === 'Escape') {
      e.stopPropagation();
      field.value = this.shown?.name ?? '';
      field.blur();
    }
  };

  /** Asks the app to write the title typed. */
  #changed = (e: Event): void => {
    const name = (e.target as HTMLInputElement).value.trim();
    if (this.shown && name !== this.shown.name) {
      this.dispatchEvent(
        new CustomEvent<GroupEditDetail>('dd-group-edit', {
          bubbles: true,
          detail: { id: this.shown.id, name },
        }),
      );
    }
    // A title that was refused goes back to the one the group has.
    this.requestUpdate();
  };
}

customElements.define('dd-group-inspector', GroupInspector);

declare global {
  interface HTMLElementTagNameMap {
    'dd-group-inspector': GroupInspector;
  }
}
