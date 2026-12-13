import { html } from 'lit';
import { createRef, ref } from 'lit/directives/ref.js';
import { canvasHelp } from './canvas-help';
import { LightElement } from './lit-field';

// Help: what the canvas does with the mouse and the keyboard, in a dialog the toolbar's Help
// button opens (the list is canvas-help.ts, shared with the native apps).

/** The platform the keys are named for: userAgentData's where there is one. */
function platform(): string {
  const nav = navigator as Navigator & { userAgentData?: { platform?: string } };
  return nav.userAgentData?.platform || navigator.platform || navigator.userAgent;
}

/** `<dd-help>`: the Help dialog. `show()` opens it. */
export class HelpDialog extends LightElement {
  readonly #dialog = createRef<HTMLDialogElement>();

  protected override render() {
    return html`<dialog
      ${ref(this.#dialog)}
      aria-labelledby="dd-help-title"
      @click=${closeOnBackdrop}
    >
      <form method="dialog" class="help-head">
        <h2 id="dd-help-title">Mouse and keyboard</h2>
        <button type="submit" aria-label="Close">✕</button>
      </form>
      <div class="help-sections">
        ${canvasHelp(platform()).map(
          (section) =>
            html`<h3>${section.title}</h3>
              <dl>
                ${section.entries.map(
                  (entry) =>
                    html`<dt><kbd>${entry.keys}</kbd></dt>
                      <dd>${entry.action}</dd>`,
                )}
              </dl>`,
        )}
      </div>
    </dialog>`;
  }

  /** Opens the dialog. */
  show(): void {
    const dialog = this.#dialog.value;
    if (dialog && !dialog.open) dialog.showModal();
  }
}

/** A click on a dialog's backdrop (the dialog itself, not its content) closes it. */
export function closeOnBackdrop(e: Event): void {
  if (e.target === e.currentTarget) (e.currentTarget as HTMLDialogElement).close();
}

customElements.define('dd-help', HelpDialog);
