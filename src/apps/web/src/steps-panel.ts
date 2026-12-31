import { html, nothing } from 'lit';
import type { PropertyDeclarations } from 'lit';
import { live } from 'lit/directives/live.js';
import type { Scenario, StepEdit, StepRow, StepTemplate } from '@diadraw/wasm';
import {
  SCENARIO_TITLE_ID,
  STEPS_ADD_ID,
  STEPS_DOWN_ID,
  STEPS_REMOVE_ID,
  STEPS_UP_ID,
} from './automation-ids';
import { LINES_HINT, appliesLines, grow } from './lines-field';
import { cssValues, LightElement } from './lit-field';
import { stepButtons } from './steps';
import { fileName } from './view-removal';

/** What the panel asks its owner to do; the owner answers with an error message, or undefined. */
export type StepEditor = (
  edit: StepEdit,
  row: number | undefined,
  text: string,
) => string | undefined;

/** The scenario whose title the panel shows. One that another file declares cannot be changed. */
export type ShownScenario = Pick<Scenario, 'id' | 'name' | 'importedFrom'>;

/** The title typed for a scenario; an empty one takes the title out of the text. */
export interface ScenarioTitleDetail {
  readonly id: string;
  readonly title: string;
}

/**
 * `<dd-steps>`: the steps of the scenario the current view draws, as an outline of rows, one line
 * of the language each (`user -> web "Log in"`, `alt "ok"`, `else "declined"`), indented inside
 * frames and coregions. A row is typed into and committed with Enter or by leaving it; Escape puts
 * it back. Add puts the chosen step below the selected row (at the end without one); Up and Down
 * move the selected row one line of the outline, into and out of frames; Remove takes it out with
 * its steps. The owner makes each edit through `editor` (Session.editSteps) and sets `rows`
 * again; an edit the language refuses leaves the row as typed, outlined, with the reason below.
 * Above them is the scenario's title, when `scenario` is set: a change fires `dd-scenario-title`.
 * Set `rows` to undefined to hide the panel (a view that draws no scenario).
 */
export class StepsPanel extends LightElement {
  static override properties: PropertyDeclarations = {
    shownScenario: { state: true },
    shownRows: { state: true },
    shownTemplates: { state: true },
    shownSelected: { state: true },
    error: { state: true },
  };

  editor: StepEditor | undefined;
  /** A host with an asynchronous document supplies these and calls finishEdit on reply. */
  requestEdit?: (edit: StepEdit, row: number | undefined, text: string) => void;
  pickTemplate?: (row: number | undefined) => void;
  declare private shownScenario: ShownScenario | undefined;
  /** The title as typed so far, which a draw meanwhile keeps, and whether the owner has it. */
  #typedTitle: { text: string; sent: boolean } | undefined;
  declare private shownRows: readonly StepRow[];
  declare private shownTemplates: readonly StepTemplate[];
  declare private shownSelected: number | undefined;
  /** The last edit's error, and the row it refused when it was a row's own. */
  declare private error: { message: string; row: number | undefined } | undefined;

  constructor() {
    super();
    this.shownScenario = undefined;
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

  /** The scenario whose steps these are, for its title. */
  get scenario(): ShownScenario | undefined {
    return this.shownScenario;
  }

  /** Set again after each edit: then the title sent shows as it is now, or what it still is. */
  set scenario(scenario: ShownScenario | undefined) {
    if (this.#typedTitle?.sent || scenario?.id !== this.shownScenario?.id) {
      this.#forgetTitle();
    }
    if (
      scenario?.id !== this.shownScenario?.id ||
      scenario?.name !== this.shownScenario?.name ||
      scenario?.importedFrom !== this.shownScenario?.importedFrom
    ) {
      this.shownScenario = scenario;
    }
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

  /** The steps shown. */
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

  /** Draws the buttons and the steps, each in a field of its own. */
  protected override render() {
    const can = stepButtons(this.shownRows, this.shownSelected);
    return html`${this.#title()}
      <div class="inspector-head"><strong>Steps</strong></div>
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

  /** Draws the field of the scenario's title. */
  #title() {
    const { scenario } = this;
    return scenario
      ? html`<label class="scenario-title"
          >Scenario title<textarea
            id=${SCENARIO_TITLE_ID}
            rows="1"
            class="grow lines"
            title=${
              scenario.importedFrom === undefined
                ? LINES_HINT
                : `Declared in ${fileName(scenario.importedFrom)}: change it there`
            }
            .value=${live(this.#typedTitle?.text ?? scenario.name)}
            ?readonly=${scenario.importedFrom !== undefined}
            @input=${this.#typeTitle}
            @change=${this.#retitle}
            @keydown=${this.#titleKey}
            @blur=${this.#leaveTitle}
          ></textarea
        ></label>`
      : nothing;
  }

  /** After each draw: fits the title's field to its text. */
  protected override updated(): void {
    const title = this.querySelector<HTMLTextAreaElement>('.scenario-title textarea');
    if (title) {
      grow(title);
    }
  }

  /** Shows the title that the scenario has in place of what is typed. */
  #forgetTitle(): void {
    this.#typedTitle = undefined;
    this.requestUpdate();
  }

  /** Keeps what is typed until it is applied. */
  #typeTitle = (e: Event): void => {
    const field = e.target as HTMLTextAreaElement;
    this.#typedTitle = { text: field.value, sent: false };
    grow(field);
  };

  /** Enter applies the title, and Escape puts back the one the scenario has. */
  #titleKey = (e: KeyboardEvent): void => {
    const field = e.target as HTMLTextAreaElement;
    if (field.readOnly) {
      return;
    }
    if (appliesLines(e)) {
      e.preventDefault();
      field.blur();
    } else if (e.key === 'Escape') {
      e.stopPropagation();
      field.value = this.scenario?.name ?? '';
      this.#forgetTitle();
      field.blur();
    }
  };

  /** Asks the owner to write the title typed, which shows until the owner sets `scenario`. */
  #retitle = (e: Event): void => {
    const text = (e.target as HTMLTextAreaElement).value;
    const title = text.trim();
    const { scenario } = this;
    if (!scenario || title === scenario.name) {
      this.#forgetTitle();
      return;
    }
    this.#typedTitle = { text, sent: true };
    this.dispatchEvent(
      new CustomEvent<ScenarioTitleDetail>('dd-scenario-title', {
        bubbles: true,
        detail: { id: scenario.id, title },
      }),
    );
  };

  /** Leaving the field forgets what was typed and not sent: typed over and put back, say. */
  #leaveTitle = (): void => {
    if (!this.#typedTitle?.sent) {
      this.#forgetTitle();
    }
  };

  /** The person picked row `i`: `dd-step-choose { row }` lets the canvas outline its step. */
  #choose(i: number): void {
    this.shownSelected = i;
    this.dispatchEvent(new CustomEvent('dd-step-choose', { detail: { row: i }, bubbles: true }));
  }

  /** Adds the step chosen from the list, below the selected one or at the end. */
  #add(e: Event): void {
    const add = e.target as HTMLSelectElement;
    const template = this.shownTemplates[Number(add.value)];
    add.value = '';
    if (template) {
      this.#edit('insert', this.shownSelected, template.text);
    }
  }

  /** Moves or removes the selected step. */
  #editSelected(edit: StepEdit): void {
    if (this.shownSelected !== undefined) {
      this.#edit(edit, this.shownSelected, '');
    }
  }

  /** Applies the text of a row, if it was changed. */
  #commitRow(input: HTMLInputElement, i: number): void {
    const row = this.shownRows[i];
    if (!row || input.value === row.text) {
      return;
    }
    this.#edit('replace', i, input.value);
  }

  /** The keys of a row: Enter applies it, and Escape puts back what it had. */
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

  /**
   * Makes an edit and returns why it was refused, if it was. With `requestEdit` set, it only asks
   * for the edit, and the host answers later with `finishEdit`.
   */
  #edit(edit: StepEdit, row: number | undefined, text: string): string | undefined {
    if (this.requestEdit) {
      this.requestEdit(edit, row, text);
      return;
    }
    const error = this.editor?.(edit, row, text);
    this.finishEdit(edit === 'replace' ? row : undefined, error);
    return error;
  }

  /**
   * Shows how an edit ended: `error` is why it was refused, and `row` is the row whose text was
   * replaced, if that was the edit. After a success the rows show their text again. When `row` is
   * given, another row that has the focus keeps what is typed in it.
   */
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
