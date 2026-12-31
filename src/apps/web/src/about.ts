import { html } from 'lit';
import type { PropertyDeclarations } from 'lit';
import { createRef, ref } from 'lit/directives/ref.js';
import { COPYRIGHT, CREDITS_URL, LICENSE, LICENSE_URL, creditsFor } from './credits';
import logo from './diadraw.svg';
import { closeOnBackdrop } from './help';
import { LightElement } from './lit-field';
import { i } from './menu-bar';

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

  /** Draws the dialog: the version, the licence and the credits. */
  protected override render() {
    return html`<dialog
      ${ref(this.#dialog)}
      class="editor-dialog"
      aria-labelledby="dd-about-title"
      @click=${closeOnBackdrop}
    >
      <form method="dialog" class="modal-head">
        <h2 id="dd-about-title">About DiaDraw</h2>
        <button type="submit" class="tool" aria-label="Close">${i('close')}</button>
      </form>
      <div class="about-body">
        <div class="about-brand">
          <img src=${logo} width="29" height="29" alt="" />
          <strong>DiaDraw</strong>
          <span class="about-version">${this.version ? `Version ${this.version}` : ''}</span>
        </div>
        <p>
          <span class="about-copyright">${COPYRIGHT}</span> ·
          <a class="about-license" href=${LICENSE_URL} target="_blank" rel="noopener">${LICENSE}</a>
        </p>
        <h3 id="dd-credits-title">Open-source software and assets</h3>
        <div class="about-credits" tabindex="0" role="region" aria-labelledby="dd-credits-title">
          <table aria-labelledby="dd-credits-title">
            <thead>
              <tr>
                <th scope="col">Library or asset</th>
                <th scope="col">Version</th>
                <th scope="col">Licence or terms</th>
              </tr>
            </thead>
            <tbody>
              ${creditsFor(this.app).map(
                (c) =>
                  html`<tr>
                    <td><a href=${c.url} target="_blank" rel="noopener">${c.name}</a></td>
                    <td>${c.version}</td>
                    <td>${c.license}</td>
                  </tr>`,
              )}
            </tbody>
          </table>
        </div>
        <a class="about-all" href=${CREDITS_URL} target="_blank" rel="noopener"
          >Full credits and usage details ↗</a
        >
      </div>
    </dialog>`;
  }

  /** Opens the dialog for DiaDraw `version`, crediting what `app` (`web` or `desktop`) ships. */
  show(version: string, app: string): void {
    this.version = version;
    this.app = app;
    const dialog = this.#dialog.value;
    if (dialog && !dialog.open) {
      dialog.showModal();
      dialog.querySelector('.about-credits')!.scrollTop = 0;
    }
  }
}

customElements.define('dd-about', AboutDialog);
