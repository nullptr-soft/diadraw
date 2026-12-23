import { html } from 'lit';
import type { PropertyDeclarations } from 'lit';
import { createRef, ref } from 'lit/directives/ref.js';
import { COPYRIGHT, CREDITS_URL, LICENSE, LICENSE_URL, creditsFor } from './credits';
import { closeOnBackdrop } from './help';
import { LightElement } from './lit-field';

// Help › About in the web and desktop apps: the version, DiaDraw's licence and the open-source
// software the app ships (credits.ts), like the native apps' About dialogs.

/** `<dd-about>`: the About dialog. `show(version, app)` fills it in and opens it. */
export class AboutDialog extends LightElement {
  static override properties: PropertyDeclarations = {
    version: { state: true },
    app: { state: true },
  };

  /** The version shown. */
  declare private version: string;
  /** Whose credits are listed: `web` or `desktop`. */
  declare private app: string;
  readonly #dialog = createRef<HTMLDialogElement>();

  constructor() {
    super();
    this.version = '';
    this.app = '';
  }

  protected override render() {
    return html`<dialog
      ${ref(this.#dialog)}
      aria-labelledby="dd-about-title"
      @click=${closeOnBackdrop}
    >
      <form method="dialog" class="about-head">
        <h2 id="dd-about-title">About DiaDraw</h2>
        <button type="submit" aria-label="Close">✕</button>
      </form>
      <p class="about-version">${this.version ? `Version ${this.version}` : ''}</p>
      <p>Diagrams as text, with a canvas that writes the text back.</p>
      <p>
        <span class="about-copyright">${COPYRIGHT}</span>. Free software under the
        <a class="about-license" href=${LICENSE_URL} target="_blank" rel="noopener">${LICENSE}</a>.
      </p>
      <h3>Open-source software</h3>
      <ul class="about-credits">
        ${
          this.app
            ? creditsFor(this.app).map(
                (c) =>
                  html`<li>
                    <a href=${c.url} target="_blank" rel="noopener">${c.name}</a> ${c.version}
                    (${c.license})
                  </li>`,
              )
            : ''
        }
      </ul>
      <p>
        <a class="about-all" href=${CREDITS_URL} target="_blank" rel="noopener"
          >Everything DiaDraw uses, and what for</a
        >
      </p>
    </dialog>`;
  }

  /** Opens the dialog for DiaDraw `version`, crediting what `app` (`web` or `desktop`) ships. */
  show(version: string, app: string): void {
    this.version = version;
    this.app = app;
    const dialog = this.#dialog.value;
    if (dialog && !dialog.open) {
      dialog.showModal();
    }
  }
}

customElements.define('dd-about', AboutDialog);
