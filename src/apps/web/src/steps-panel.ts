import { html } from 'lit';
import type { PropertyDeclarations } from 'lit';
import type { StepEdit, StepRow, StepTemplate } from '@diadraw/wasm';
import { STEPS_ADD_ID, STEPS_DOWN_ID, STEPS_REMOVE_ID, STEPS_UP_ID } from './automation-ids';
import { cssValues, LightElement } from './lit-field';
import { stepButtons } from './steps';

/** What the panel asks its owner to do; the owner answers with an error message, or undefined. */
export type StepEditor = (
  edit: StepEdit,
  row: number | undefined,
  text: string,
) => string | undefined;

/**
 * `<dd-steps>`: the steps of the scenario the current view draws, as an outline of rows, one line
 * of the language each (`user -> web "Log in"`, `alt "ok"`, `else "declined"`), indented inside
 * frames and coregions. A row is typed into and committed with Enter or by leaving it; Escape puts
 * it back. Add puts the chosen step below the selected row (at the end without one); Up and Down
 * move the selected row one line of the outline, into and out of frames; Remove takes it out with
 * its steps. The owner makes each edit through `editor` (Session.editSteps) and sets `rows`
 * again; an edit the language refuses leaves the row as typed, outlined, with the reason below.
 * Set `rows` to undefined to hide the panel (a view that draws no scenario).
 */
export class StepsPanel extends LightElement {
  static override properties: PropertyDeclarations = {
    shownRows: { state: true },
    shownTemplates: { state: true },
    shownSelected: { state: true },
    error: { state: true },
  };

  editor: StepEditor | undefined;
  /** A host with an asynchronous document supplies these and calls finishEdit on reply. */
  requestEdit?: (edit: StepEdit, row: number | undefined, text: string) => void;
  pickTemplate?: (row: number | undefined) => void;
  declare private shownRows: readonly StepRow[];
  declare private shownTemplates: readonly StepTemplate[];
  declare private shownSelected: number | undefined;
  /** The last edit's error, and the row it refused when it was a row's own. */
  declare private error: { message: string; row: number | undefined } | undefined;

  constructor() {
    super();
    this.shownRows = [];
    this.shownTemplates = [];
    this.shownSelected = undefined;
    this.error = undefined;
  }

  override connectedCallback(): void {
    super.connectedCallback();
    if (this.hasUpdated) {
      return;
    }
    this.classList.add('inspector', 'steps-panel');
    this.setAttribute('role', 'region');
    this.setAttribute('aria-label', 'Scenario steps');
  }

  /** The rows to show, or undefined to hide the panel. */
  set rows(rows: readonly StepRow[] | undefined) {
    this.hidden = rows === undefined;
    const next = rows ?? [];
    if (JSON.stringify(next) === JSON.stringify(this.shownRows)) {
      return;
    }
    this.shownRows = next;
    this.error = undefined;
    if (this.shownSelected !== undefined && this.shownSelected >= next.length) {
      this.shownSelected = next.length ? next.length - 1 : undefined;
    }
  }

  get rows(): readonly StepRow[] {
    return this.shownRows;
  }

  /** The Add menu's choices. */
  set templates(templates: readonly StepTemplate[]) {
    if (JSON.stringify(templates) !== JSON.stringify(this.shownTemplates)) {
      this.shownTemplates = templates;
    }
  }

  /** The selected row's index. */
  get selected(): number | undefined {
    return this.shownSelected;
  }

  set selected(row: number | undefined) {
    this.shownSelected = row !== undefined && row < this.shownRows.length ? row : undefined;
  }

  /** Types into row `row` and commits it, as a person would (scripted tests). */
  commit(row: number, text: string): string | undefined {
    this.shownSelected = row;
    return this.#edit('replace', row, text);
  }

  protected override render() {
    const can = stepButtons(this.shownRows, this.shownSelected);
    return html`<div class="inspector-head"><strong>Steps</strong></div>
      <div class="steps-tools">
        ${
          this.pickTemplate
            ? html`<button type="button" data-steps="add" id=${STEPS_ADD_ID}
            title="Add below the selected step or at the end"
            @click=${() => this.pickTemplate?.(this.shownSelected)}>Add…</button>`
            : html`<select
          data-steps="add"
          id=${STEPS_ADD_ID}
          aria-label="Add a step below the selected one"
          title="Add a step below the selected one (at the end when none is selected)"
          @change=${this.#add}
        >
          <option value="" selected>Add…</option>
          ${this.shownTemplates.map((t, i) => html`<option value=${i}>${t.label}</option>`)}
        </select>`
        }
        <button
          type="button"
          data-steps="up"
          id=${STEPS_UP_ID}
          title="Move the selected step up"
          ?disabled=${!can.up}
          @click=${() => this.#editSelected('moveUp')}
        >
          ↑
        </button>
        <button
          type="button"
          data-steps="down"
          id=${STEPS_DOWN_ID}
          title="Move the selected step down"
          ?disabled=${!can.down}
          @click=${() => this.#editSelected('moveDown')}
        >
          ↓
        </button>
        <button
          type="button"
          data-steps="remove"
          id=${STEPS_REMOVE_ID}
          title="Remove the selected step, with the steps inside it"
          ?disabled=${!can.remove}
          @click=${() => this.#editSelected('remove')}
        >
          Remove
        </button>
      </div>
      <ol class="steps-list" role="tree" aria-label="Steps">
        ${this.shownRows.map((row, i) => {
          const refused = this.error !== undefined && this.error.row === i;
          // A tree to assistive technology (and the end-to-end tests): how deep each step is
          // nested, and which one is selected.
          return html`<li
            role="treeitem"
            aria-level=${row.depth + 1}
            aria-selected=${String(i === this.shownSelected)}
            data-kind=${row.kind}
            class=${i === this.shownSelected ? 'selected' : ''}
            ${cssValues({ 'padding-inline-start': `${row.depth * 1.1}rem` })}
          >
            <input
              .value=${row.text}
              spellcheck="false"
              aria-label="Step ${i + 1}"
              aria-invalid=${String(refused)}
              title=${refused ? this.error!.message : ''}
              @focus=${() => this.#choose(i)}
              @keydown=${(e: KeyboardEvent) => this.#keydown(e, i)}
              @change=${(e: Event) => this.#commitRow(e.target as HTMLInputElement, i)}
            />
          </li>`;
        })}
        ${
          this.shownRows.length === 0
            ? html`<li class="steps-empty" role="none">
                No steps yet: add the first one with Add.
              </li>`
            : ''
        }
      </ol>
      <p class="steps-error" role="alert" ?hidden=${this.error === undefined}>
        ${this.error?.message ?? ''}
      </p>`;
  }

  /** The person picked row `i`: `dd-step-choose { row }` lets the canvas outline its step. */
  #choose(i: number): void {
    this.shownSelected = i;
    this.dispatchEvent(new CustomEvent('dd-step-choose', { detail: { row: i }, bubbles: true }));
  }

  #add(e: Event): void {
    const add = e.target as HTMLSelectElement;
    const template = this.shownTemplates[Number(add.value)];
    add.value = '';
    if (template) {
      this.#edit('insert', this.shownSelected, template.text);
    }
  }

  #editSelected(edit: StepEdit): void {
    if (this.shownSelected !== undefined) {
      this.#edit(edit, this.shownSelected, '');
    }
  }

  #commitRow(input: HTMLInputElement, i: number): void {
    const row = this.shownRows[i];
    if (!row || input.value === row.text) {
      return;
    }
    this.#edit('replace', i, input.value);
  }

  #keydown(e: KeyboardEvent, i: number): void {
    const input = e.target as HTMLInputElement;
    if (e.key === 'Enter') {
      e.preventDefault();
      this.#commitRow(input, i);
    } else if (e.key === 'Escape') {
      input.value = this.shownRows[i]?.text ?? '';
      this.error = undefined;
    }
  }

  #edit(edit: StepEdit, row: number | undefined, text: string): string | undefined {
    if (this.requestEdit) {
      this.requestEdit(edit, row, text);
      return;
    }
    const error = this.editor?.(edit, row, text);
    this.finishEdit(edit === 'replace' ? row : undefined, error);
    return error;
  }

  finishEdit(row: number | undefined, error?: string): void {
    this.error = error === undefined ? undefined : { message: error, row };
    // An edit that changes nothing (spacing only) leaves the rows as they were: show them so.
    if (error === undefined) {
      this.querySelectorAll<HTMLInputElement>('.steps-list input').forEach((input, i) => {
        // An asynchronous reply may arrive while another row is being typed.
        if (row !== undefined && row !== i && document.activeElement === input) {
          return;
        }
        const shown = this.shownRows[i];
        if (shown && input.value !== shown.text) {
          input.value = shown.text;
        }
      });
    }
  }
}

customElements.define('dd-steps', StepsPanel);
