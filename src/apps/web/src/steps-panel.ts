import type { StepEdit, StepRow, StepTemplate } from '@diadraw/wasm';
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
export class StepsPanel extends HTMLElement {
  editor: StepEditor | undefined;
  #rows: readonly StepRow[] = [];
  #templates: readonly StepTemplate[] = [];
  #selected: number | undefined;

  connectedCallback(): void {
    if (this.childElementCount) return;
    this.classList.add('inspector', 'steps-panel');
    this.setAttribute('role', 'region');
    this.setAttribute('aria-label', 'Scenario steps');
    this.hidden = true;
    this.innerHTML = `
      <div class="inspector-head"><strong>Steps</strong></div>
      <div class="steps-tools">
        <select data-steps="add" aria-label="Add a step below the selected one" title="Add a step below the selected one (at the end when none is selected)"></select>
        <button type="button" data-steps="up" title="Move the selected step up">↑</button>
        <button type="button" data-steps="down" title="Move the selected step down">↓</button>
        <button type="button" data-steps="remove" title="Remove the selected step, with the steps inside it">Remove</button>
      </div>
      <ol class="steps-list"></ol>
      <p class="steps-error" role="alert" hidden></p>
    `;
    const add = this.querySelector<HTMLSelectElement>('[data-steps="add"]')!;
    add.addEventListener('change', () => {
      const template = this.#templates[Number(add.value)];
      add.value = '';
      if (template) this.#edit('insert', this.#selected, template.text);
    });
    for (const [name, edit] of [
      ['up', 'moveUp'],
      ['down', 'moveDown'],
      ['remove', 'remove'],
    ] as const)
      this.querySelector(`[data-steps="${name}"]`)!.addEventListener('click', () => {
        if (this.#selected !== undefined) this.#edit(edit, this.#selected, '');
      });
  }

  /** The rows to show, or undefined to hide the panel. */
  set rows(rows: readonly StepRow[] | undefined) {
    this.hidden = rows === undefined;
    const next = rows ?? [];
    if (JSON.stringify(next) === JSON.stringify(this.#rows)) return;
    this.#rows = next;
    if (this.#selected !== undefined && this.#selected >= next.length)
      this.#selected = next.length ? next.length - 1 : undefined;
    this.#render();
  }

  get rows(): readonly StepRow[] {
    return this.#rows;
  }

  /** The Add menu's choices. */
  set templates(templates: readonly StepTemplate[]) {
    if (JSON.stringify(templates) === JSON.stringify(this.#templates)) return;
    this.#templates = templates;
    const add = this.querySelector<HTMLSelectElement>('[data-steps="add"]');
    if (!add) return;
    add.replaceChildren(new Option('Add…', ''));
    templates.forEach((t, i) => add.add(new Option(t.label, String(i))));
    add.value = '';
  }

  /** The selected row's index. */
  get selected(): number | undefined {
    return this.#selected;
  }

  set selected(row: number | undefined) {
    this.#selected = row !== undefined && row < this.#rows.length ? row : undefined;
    this.#mark();
  }

  /** Types into row `row` and commits it, as a person would (scripted tests). */
  commit(row: number, text: string): string | undefined {
    this.#selected = row;
    return this.#edit('replace', row, text);
  }

  #edit(edit: StepEdit, row: number | undefined, text: string): string | undefined {
    const error = this.editor?.(edit, row, text);
    this.#showError(error);
    // An edit that changes nothing (spacing only) leaves the rows as they were: show them so.
    if (error === undefined)
      this.querySelectorAll<HTMLInputElement>('.steps-list input').forEach((input, i) => {
        const row = this.#rows[i];
        if (row && input.value !== row.text) input.value = row.text;
      });
    return error;
  }

  #showError(error: string | undefined): void {
    const p = this.querySelector<HTMLElement>('.steps-error')!;
    p.hidden = error === undefined;
    p.textContent = error ?? '';
  }

  #render(): void {
    const list = this.querySelector('.steps-list');
    if (!list) return;
    list.replaceChildren(
      ...this.#rows.map((row, i) => {
        const item = document.createElement('li');
        item.dataset['kind'] = row.kind;
        item.style.paddingInlineStart = `${row.depth * 1.1}rem`;
        const input = document.createElement('input');
        input.value = row.text;
        input.spellcheck = false;
        input.setAttribute('aria-label', `Step ${i + 1}`);
        input.addEventListener('focus', () => {
          this.#selected = i;
          this.#mark();
        });
        const commit = () => {
          if (input.value === row.text) return;
          const error = this.#edit('replace', i, input.value);
          input.setAttribute('aria-invalid', String(error !== undefined));
          input.title = error ?? '';
        };
        input.addEventListener('keydown', (e) => {
          if (e.key === 'Enter') {
            e.preventDefault();
            commit();
          } else if (e.key === 'Escape') {
            input.value = row.text;
            input.setAttribute('aria-invalid', 'false');
            input.title = '';
            this.#showError(undefined);
          }
        });
        input.addEventListener('change', commit);
        item.append(input);
        return item;
      }),
    );
    if (this.#rows.length === 0) {
      const empty = document.createElement('li');
      empty.className = 'steps-empty';
      empty.textContent = 'No steps yet: add the first one with Add.';
      list.append(empty);
    }
    this.#mark();
  }

  /** Marks the selected row and enables the buttons that work with it. */
  #mark(): void {
    this.querySelectorAll('.steps-list li').forEach((li, i) =>
      li.classList.toggle('selected', i === this.#selected),
    );
    const can = stepButtons(this.#rows, this.#selected);
    this.querySelector<HTMLButtonElement>('[data-steps="up"]')!.disabled = !can.up;
    this.querySelector<HTMLButtonElement>('[data-steps="down"]')!.disabled = !can.down;
    this.querySelector<HTMLButtonElement>('[data-steps="remove"]')!.disabled = !can.remove;
  }
}

customElements.define('dd-steps', StepsPanel);
