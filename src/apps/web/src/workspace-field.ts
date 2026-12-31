import { html } from 'lit';
import { live } from 'lit/directives/live.js';

export const backgrounds = ['Follow editor', 'Light', 'Dark'];
/** The choice of the canvas background. */
export const workspaceField = (value: string) =>
  html`<label
    ><span>Canvas workspace</span
    ><select name="backdrop">
      ${backgrounds.map((b) => html`<option value=${b} ?selected=${b === value}>${b}</option>`)}
    </select></label
  >`;

/**
 * Show kind text: whether every element writes its kind beside its name (Container in
 * `[Container: Java]`). Unticked writes `style * { kindText false }`; the app applies it.
 */
export const kindTextField = (shown: boolean) =>
  html`<label
    class="kind-text-field"
    title="Write each element's kind beside its name, such as Container in [Container: Java]. Unticked writes style * { kindText false }"
    ><span>Show kind text</span
    ><input type="checkbox" name="kindText" .checked=${live(shown)}
  /></label>`;
