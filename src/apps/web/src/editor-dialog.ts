import { html, nothing, type TemplateResult } from 'lit';
import { live } from 'lit/directives/live.js';
import { LightElement } from './lit-field';
import { closeOnBackdrop } from './help';
import { i } from './menu-bar';
import { kindTextField, workspaceField } from './workspace-field';
import { examples } from './examples';
import { bindings, chord, saveShortcuts, shownKeys } from './shortcuts';
import { exampleGroups, exampleTitle } from './example-catalog';

export { exampleTitle } from './example-catalog';

/** The examples as buttons, by group. The value of each is its name. */
export const exampleList = () =>
  html`<div class="example-list" data-role="examples">
    ${Object.entries(exampleGroups).map(
      ([prefix, label]) =>
        html`<section>
          <h3>${label}</h3>
          ${examples.filter((e) => e.name.startsWith(prefix + '-')).map((e) => html`<button value=${e.name}>${i('examples')}${exampleTitle(e.name)}${i('chevron-right')}</button>`)}
        </section>`,
    )}
  </div>`;

/** A field for a name that can't be blank. */
export const nameField = (name: string, label = 'Diagram name') =>
  html`<label
    >${label}<input name="name" .value=${live(name)} required pattern=".*\\S.*" autofocus
  /></label>`;
/** A picture of the drawing to export. */
export const preview = (svg: string) =>
  html`<img
    class="preview"
    alt="Export preview"
    src=${'data:image/svg+xml;charset=utf-8,' + encodeURIComponent(svg)}
  />`;
/** The form of the Export dialog: a preview, the file's name, the format and the views. */
export const exportOptions = (svg: string, name: string) =>
  html`${preview(svg)} ${nameField(name, 'File name')}
    <div class="export-fields">
      <label
        >Format<select name="format">
          <option>SVG</option>
          <option>PNG</option>
          <option>PDF</option>
          <option value="drawio">draw.io</option>
          <option>BPMN</option>
        </select></label
      >
      <label
        >Include<select name="include">
          <option>Current view</option>
          <option>All views</option>
        </select></label
      >
    </div>`;

/** Show the contrast between the workspace and the diagram independently of diagram size. */
export const appearanceOptions = (
  backdrop: string,
  theme: string | undefined,
  canExport: boolean,
  kindText: boolean,
) =>
  html`<div class="appearance-options">
    ${workspaceField(backdrop)}
    <label>
      <span>Diagram theme</span>
      <select name="theme">
        <option value="" ?selected=${!theme || theme === 'default'}>Light</option>
        <option value="dark" ?selected=${theme === 'dark'}>Dark</option>
        ${
          theme && theme !== 'dark' && theme !== 'default'
            ? html`<option selected value=${theme}>${theme}</option>`
            : nothing
        }
      </select>
    </label>
    ${kindTextField(kindText)}
    <div class="appearance-sample" aria-hidden="true">
      <svg width="134" height="80" viewBox="0 0 134 80">
        <path d="M66 20v40M23 60v-9h86v9" stroke="#7990ad" fill="none" />
        <rect x="45" y="5" width="42" height="15" rx="3" fill="#eaf2ff" stroke="#6691e7" />
        <rect x="45" y="30" width="42" height="15" rx="3" fill="#eef4fe" stroke="#96b3dd" />
        <rect x="6" y="59" width="34" height="15" rx="3" fill="#e8f7f1" stroke="#67b89e" />
        <rect x="49" y="59" width="34" height="15" rx="3" fill="#f3efff" stroke="#ae99dc" />
        <rect x="92" y="59" width="34" height="15" rx="3" fill="#fff5e8" stroke="#dfab5b" />
      </svg>
    </div>
    <p>Only the diagram theme and its styles affect exported colours.</p>
    <div class="appearance-actions">
      <button class="tool" type="submit" value="export" ?disabled=${!canExport}>
        ${i('export')}Preview export
      </button>
      <button class="tool primary" type="submit" value="done">Done</button>
    </div>
  </div>`;

/** Reusable form for short editor commands. Keep the submit in the original click
 * so file pickers and clipboard writes retain browser user activation. */
export class EditorDialog extends LightElement {
  #version = 0;
  #title = '';
  #body: TemplateResult = html``;
  #accept = '';

  #run: (choice: string, fields: FormData) => void = () => {};

  /**
   * Opens the dialog with this form. `run` gets the value of the button pressed and the form's
   * fields, after the dialog closes. Cancel, the close button, Escape and a click outside do not
   * call it. An empty `accept` leaves the buttons to `body`.
   */
  show(
    title: string,
    body: TemplateResult,
    accept: string,
    run: (choice: string, fields: FormData) => void,
  ): void {
    this.#version++;
    this.#title = title;
    this.#body = body;
    this.#accept = accept;
    this.#run = run;
    this.requestUpdate();
    // Populate the form before showModal chooses the autofocus target.
    this.performUpdate();
    const dialog = this.querySelector('dialog')!;
    dialog.showModal();
    dialog.querySelector<HTMLInputElement>('input[autofocus]')?.select();
  }

  /** A delayed compression or clipboard response must never replace a newer dialog. */
  async share(
    name: string,
    link: Promise<string>,
    sameDocument: () => boolean,
    flash: (message: string) => void,
  ): Promise<void> {
    let version = ++this.#version;
    const current = () =>
      this.isConnected &&
      this.#version === version &&
      sameDocument() &&
      !document.querySelector('dialog[open]');
    let url: string;
    try {
      url = await link;
    } catch (error) {
      if (current()) {
        flash(String(error));
      }
      return;
    }
    if (!current()) {
      return;
    }
    const field = html`<label>Diagram link<input readonly autofocus .value=${url} /></label>`;
    this.show(
      'Share link',
      html`<strong>${name}</strong>
        <p>Anyone with the link can read the entire source, including comments and unsaved edits.</p>
        ${field}`,
      'Copy link',
      async () => {
        try {
          await navigator.clipboard.writeText(url);
          if (current()) {
            flash('Link copied');
          }
        } catch {
          if (current()) {
            this.show(
              'Copy the link manually',
              html`<strong>${name}</strong><p>Clipboard access was denied. Copy the selected link.</p>${field}`,
              '',
              () => {},
            );
          }
        }
      },
    );
    version = this.#version;
  }

  /** Closes the dialog and passes on what was filled in. */
  #submit(e: SubmitEvent): void {
    e.preventDefault();
    const form = e.target as HTMLFormElement;
    const value = (e.submitter as HTMLButtonElement | null)?.value ?? '';
    this.querySelector('dialog')!.close();
    this.#run(value, new FormData(form));
  }

  /** Draws the dialog around its current form. */
  protected override render() {
    const close = () => this.querySelector('dialog')!.close();
    return html`<dialog
      class="editor-dialog"
      aria-labelledby="modal-heading"
      @click=${closeOnBackdrop}
    >
      <form @submit=${this.#submit}>
        <div class="modal-head">
          <h2 id="modal-heading">${this.#title}</h2>
          <button class="tool" aria-label="Close" type="button" @click=${close}>
            ${i('close')}
          </button>
        </div>
        <div class="modal-body">${this.#body}</div>
        ${this.#accept ? html`<div class="modal-actions"><button type="button" class="tool" @click=${close}>Cancel</button><button class="tool primary" type="submit">${this.#accept}</button></div>` : nothing}
      </form>
    </dialog>`;
  }

  /**
   * Opens the Keyboard shortcuts dialog over `keys`, the shortcut of each command. Apply sets the
   * chosen command's shortcut in `keys` itself, saves them all and calls `changed`. A shortcut that
   * another command has can't be applied.
   */
  editKeys(keys: Record<string, string>, changed: () => void): void {
    const choices = Object.keys(keys);
    let action = choices[0]!;
    let chosen = keys[action]!;
    const keyField = () => this.querySelector<HTMLInputElement>('[name=key]')!;
    const set = (value: string) => {
      chosen = value;
      const input = keyField();
      input.value = shownKeys(value);
      const used = value && choices.find((id) => id !== action && keys[id] === value);
      input.setCustomValidity(used ? 'Already assigned to ' + used : '');
      input.reportValidity();
    };
    this.show(
      'Keyboard shortcuts',
      html`<label
          >Command<select
            @change=${(e: Event) => {
              action = (e.target as HTMLSelectElement).value;
              set(keys[action]!);
              keyField().focus();
            }}
          >
            ${choices.map((id) => html`<option value=${id}>${id.replaceAll('-', ' ')} · ${shownKeys(keys[id]!)}</option>`)}
          </select></label
        >
        <label
          >Press a key combination<input
            name="key"
            placeholder="Unassigned"
            .value=${shownKeys(chosen)}
            @keydown=${(e: KeyboardEvent) => {
              if (e.key === 'Escape' || e.key === 'Tab') {
                return;
              }
              e.preventDefault();
              const value = chord(e);
              if (value) {
                set(value);
              }
            }}
            @beforeinput=${(e: InputEvent) => e.preventDefault()}
        /></label>
        <button type="button" class="tool" @click=${() => set(bindings[action]!)}>
          Restore default
        </button>`,
      'Apply',
      () => {
        keys[action] = chosen;
        saveShortcuts(keys);
        changed();
      },
    );
  }
}
customElements.define('dd-editor-dialog', EditorDialog);
