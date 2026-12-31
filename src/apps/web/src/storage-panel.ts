import { html, nothing } from 'lit';
import type { PropertyDeclarations, PropertyValues } from 'lit';
import { createRef, ref } from 'lit/directives/ref.js';
import type { LocationId, StorageLocation, StoredFile } from './storage';
import { plainName, sameName } from './storage';
import { describeTime } from './library';
import { closeOnBackdrop } from './help';
import { deviceLabel, fileTile } from './file-tile';
import { i } from './menu-bar';
import { LightElement } from './lit-field';
import { ask } from './files';

// This browser comes first: it needs no sign-in and no file picker.
const destinations = [
  ['browser', 'This browser'],
  ['device', deviceLabel()],
  ['gdrive', 'Google Drive'],
  ['onedrive', 'OneDrive'],
] as const;

/** Where the dialog can open from or save to. */
type Destination = LocationId | 'device' | 'url';

const NOTES: Record<LocationId, string> = {
  browser: 'Diagrams stay in this browser on this device. Clearing site data deletes them.',
  gdrive:
    'Diagrams are saved as .draw files in My Drive. DiaDraw can only see the files it saved there itself.',
  onedrive:
    'Diagrams are saved as .draw files in your OneDrive, in the Apps › DiaDraw folder. Files you put in that folder show up here too.',
};

/** The message of whatever was thrown. */
const errorMessage = (error: unknown): string =>
  error instanceof Error ? error.message : String(error);

/**
 * Open and Save as share a single location chooser. The app handles device files and URLs
 * directly and opens or saves stored diagrams through `dd-storage-open` ({ location, id })
 * and `dd-storage-save` ({ location, name, replace? }), where `replace` is the id of a diagram
 * by that name that the user agreed to overwrite. Renaming and deleting fire `dd-storage-renamed`
 * ({ location, id, name }) and `dd-storage-removed` ({ location, id }) so the app can follow.
 */
export class StoragePanel extends LightElement {
  static override properties: PropertyDeclarations = {
    shownLocations: { state: true },
    current: { state: true },
    mode: { state: true },
    items: { state: true },
    error: { state: true },
    renaming: { state: true },
  };

  /** The diagram being edited (where and which), highlighted in its list. */
  editing: { location: LocationId; id: string } | undefined;
  declare private shownLocations: StorageLocation[];
  declare private current: Destination;
  /** The current location's diagrams: undefined while they load, or with no list to show. */
  declare private items: readonly StoredFile[] | undefined;
  /** Whether the list is loading. */
  #loading = false;
  declare private mode: 'open' | 'save';
  declare private error: string | undefined;
  /** The diagram whose name is a field, being renamed. */
  declare private renaming: string | undefined;
  /** Bumped on every refresh, so a slow list from an earlier tab is dropped. */
  #generation = 0;
  readonly #dialog = createRef<HTMLDialogElement>();
  readonly #name = createRef<HTMLInputElement>();

  constructor() {
    super();
    this.mode = 'open';
    this.shownLocations = [];
    this.current = 'browser';
    this.items = undefined;
    this.error = undefined;
    this.renaming = undefined;
  }

  set locations(locations: StorageLocation[]) {
    this.shownLocations = locations;
    if (
      this.current !== 'device' &&
      this.current !== 'url' &&
      !locations.some((l) => l.id === this.current)
    ) {
      this.current = locations[0]?.id ?? 'browser';
    }
  }

  /** The locations offered. */
  get locations(): StorageLocation[] {
    return this.shownLocations;
  }

  /** Whether the dialog is open. */
  get isOpen(): boolean {
    return this.#dialog.value?.open ?? false;
  }

  /** The location chosen; undefined for this device or a URL. */
  get #location(): StorageLocation | undefined {
    return this.shownLocations.find((l) => l.id === this.current);
  }

  /** Open starts with the browser's saved diagrams. Save as keeps the current destination. */
  async show(
    mode: 'open' | 'save',
    name = '',
    location?: LocationId,
    message?: string,
  ): Promise<void> {
    this.mode = mode;
    this.current = mode === 'save' ? (location ?? 'device') : 'browser';
    if (this.current !== 'device' && !this.#location) {
      this.current = this.locations[0]?.id ?? 'device';
    }
    const loading = this.refresh();
    await this.updateComplete;
    const dialog = this.#dialog.value!;
    const input = this.#name.value;
    if (input) {
      input.value = name;
      this.requestUpdate();
    }
    if (!dialog.open) {
      dialog.showModal();
    }
    input?.select();
    if (message) {
      this.error = message;
    }
    await loading;
  }

  /** Closes the dialog. */
  close(): void {
    this.#dialog.value?.close();
  }

  /** Lists the location again and shows a message. */
  async showError(message: string): Promise<void> {
    await this.refresh();
    this.error = message;
  }

  /**
   * Chooses where to open from or save to. Opening from this device goes straight to the system's
   * file picker.
   */
  #select(destination: Destination): void {
    if (destination === 'device' && this.mode === 'open') {
      this.close();
      this.#emit('dd-storage-device', undefined);
      return;
    }
    this.current = destination;
    void this.refresh();
    if (destination === 'url') {
      void this.updateComplete.then(() =>
        this.querySelector<HTMLInputElement>('#dd-open-url')?.focus(),
      );
    }
  }

  /**
   * Lists the diagrams at the chosen location. An answer that comes after another choice is
   * dropped.
   */
  async refresh(): Promise<void> {
    const generation = ++this.#generation;
    const location = this.#location;
    const account = location?.cloud?.account;
    this.error = undefined;
    this.renaming = undefined;
    this.items = undefined;
    this.#loading = false;
    // The account's state is read in render: show it as it is now.
    this.requestUpdate();
    if (!location || (account && !account.signedIn)) {
      return;
    }
    this.#loading = true;
    let items: StoredFile[];
    try {
      items = await location.list();
    } catch (error) {
      if (generation !== this.#generation) {
        return;
      }
      this.#loading = false;
      this.error = errorMessage(error);
      // A sign-in that ran out shows the Sign in button again.
      if (account && !account.signedIn) {
        void this.refresh();
      }
      return;
    }
    if (generation !== this.#generation) {
      return;
    }
    this.#loading = false;
    this.items = items;
  }

  /** Draws the dialog. */
  protected override render() {
    const location = this.#location;
    const account = location?.cloud?.account;
    const signedIn = !account || account.signedIn;
    const save = this.mode === 'save';
    const name = this.#name.value?.value.trim() ?? '';
    const replace = this.items && sameName(this.items, name);
    const ready = this.current === 'device' || (signedIn && !!this.items);
    return html`<dialog
      ${ref(this.#dialog)}
      class="editor-dialog file-dialog"
      aria-labelledby="dd-storage-title"
      @click=${closeOnBackdrop}
    >
      <form method="dialog" class="modal-head">
        <h2 id="dd-storage-title">${save ? 'Save as' : 'Open diagram'}</h2>
        <button type="submit" class="tool" aria-label="Close">${i('close')}</button>
      </form>
      <div class="modal-body">
        ${
          save
            ? html`<label
                >Diagram name
                <input
                  ${ref(this.#name)}
                  name="name"
                  form="dd-save"
                  required
                  autofocus
                  @input=${() => this.requestUpdate()}
                />
              </label>`
            : nothing
        }
        <div>
          ${save ? html`<div class="file-label">Save to</div>` : nothing}
          <div class="tiles" role="group" aria-label=${save ? 'Save to' : 'Open from'}>
            ${destinations.map(([id, label]) =>
              fileTile(
                id,
                label,
                !save && id === 'device' ? undefined : id === this.current,
                () => this.#select(id),
                id !== 'device' && !this.locations.some((l) => l.id === id),
              ),
            )}
            ${save ? nothing : fileTile('url', 'URL', this.current === 'url', () => this.#select('url'))}
          </div>
          ${
            location
              ? html`<div class="location-details">
                  ${
                    account && signedIn
                      ? html`<div class="storage-account">
                          <span>Signed in to ${account.label}</span>
                          <button
                            type="button"
                            class="tool"
                            data-op="sign-out"
                            @click=${this.#signOut}
                          >
                            Sign out
                          </button>
                        </div>`
                      : nothing
                  }
                  ${
                    account?.configured && !signedIn
                      ? html`<div class="storage-sign-in">
                          <button
                            type="button"
                            class="tool primary"
                            data-op="sign-in"
                            @click=${this.#signIn}
                          >
                            Sign in to ${account.label}
                          </button>
                        </div>`
                      : nothing
                  }
                  ${!save && signedIn ? this.#list(location) : nothing}
                  <p class="library-note">
                    ${
                      account && !account.configured
                        ? `This copy of DiaDraw is not set up for ${account.label}.`
                        : NOTES[location.id]
                    }
                  </p>
                </div>`
              : nothing
          }
          ${this.error ? html`<p class="storage-error" role="alert">${this.error}</p>` : nothing}
        </div>
        ${
          save
            ? html`<form id="dd-save" class="library-save file-actions" @submit=${this.#save}>
                <button type="button" class="tool" @click=${this.close}>Cancel</button>
                <button type="submit" class="tool primary" ?disabled=${!name || !ready}>
                  ${replace ? 'Replace' : 'Save'}
                </button>
              </form>`
            : this.current === 'url'
              ? html`<form class="address" @submit=${this.#openUrl}>
                  <label for="dd-open-url">Open from URL</label>
                  <div>
                    <input
                      id="dd-open-url"
                      name="url"
                      type="url"
                      required
                      placeholder="https://example.com/diagram"
                      @input=${(e: Event) => {
                        const input = e.target as HTMLInputElement;
                        input.form!.querySelector('button')!.disabled =
                          !/^https?:\/\//i.test(input.value) || !input.validity.valid;
                      }}
                    />
                    <button type="submit" class="tool primary" value="url" disabled>Open</button>
                  </div>
                </form>`
              : nothing
        }
      </div>
    </dialog>`;
  }

  /** Asks the app to open the URL typed, if it is HTTP or HTTPS. */
  #openUrl(e: SubmitEvent): void {
    e.preventDefault();
    const url = new FormData(e.target as HTMLFormElement).get('url');
    if (typeof url === 'string' && /^https?:\/\//i.test(url)) {
      this.close();
      this.#emit('dd-storage-url', url);
    }
  }

  /** The diagrams at a location, or what to say while there are none. */
  #list(location: StorageLocation) {
    if (this.#loading) {
      return html`<p class="library-empty" role="status">Loading…</p>`;
    }
    if (!this.items?.length) {
      return this.error
        ? nothing
        : html`<p class="library-empty" role="status">
            No diagrams saved in ${location.id === 'browser' ? 'this browser' : location.label} yet.
          </p>`;
    }
    return html`<h3 id="dd-saved-title">Saved diagrams <span>(${this.items.length})</span></h3>
      <ul class="library-list" aria-labelledby="dd-saved-title">
        ${this.items.map((item) => this.#row(location, item))}
      </ul>`;
  }

  /** One diagram, with its buttons to open, rename and delete it. */
  #row(location: StorageLocation, item: StoredFile) {
    const editing = this.editing;
    const current = editing?.location === location.id && editing.id === item.id;
    const name = plainName(item.name);
    const updated = new Date(item.updated);
    return html`<li data-id=${item.id} aria-current=${current ? 'true' : nothing}>
      ${
        this.renaming === item.id
          ? html`<input
              class="library-rename"
              aria-label="New name"
              .value=${name}
              @keydown=${(e: KeyboardEvent) => this.#renameKey(e, location, item.id, name)}
              @blur=${(e: Event) =>
                void this.#rename(location, item.id, name, (e.target as HTMLInputElement).value)}
            />`
          : html`<button
              type="button"
              class="library-open"
              data-op="open"
              title="Open ${item.name}"
              @click=${() => this.#emit('dd-storage-open', { location: location.id, id: item.id })}
            >
              ${i('examples')}<span>${name}</span>
            </button>`
      }
      <time datetime=${updated.toISOString()} title=${updated.toLocaleString()}
        >${describeTime(item.updated)}</time
      >
      <button
        type="button"
        data-op="rename"
        title="Rename ${name}"
        @click=${() => (this.renaming = item.id)}
      >
        Rename
      </button>
      <button
        type="button"
        data-op="remove"
        title="${location.removeHint.replace(/\.$/, '')}: ${name}"
        @click=${() => void this.#remove(location, item.id, name)}
      >
        Delete
      </button>
    </li>`;
  }

  /**
   * Asks the app to save under the name typed. For this device it closes the dialog and leaves the
   * rest to the app. For a location it lists the files again first, since another tab may have
   * saved one by that name, and asks before replacing it. It does nothing when the list fails,
   * which it shows, or when the dialog was closed or the name changed meanwhile.
   */
  async #save(e: SubmitEvent): Promise<void> {
    e.preventDefault();
    const name = this.#name.value!.value.trim();
    const location = this.#location;
    if (name && this.current === 'device') {
      this.close();
      this.#emit('dd-storage-device', name);
      return;
    }
    if (!name || !location) {
      return;
    }
    // Another tab may have saved a copy since the chooser opened.
    const generation = this.#generation;
    let files: StoredFile[];
    try {
      files = await location.list();
    } catch (error) {
      this.error = errorMessage(error);
      return;
    }
    if (
      !this.isOpen ||
      generation !== this.#generation ||
      this.#name.value?.value.trim() !== name
    ) {
      return;
    }
    const editing = this.editing?.location === location.id ? this.editing.id : undefined;
    const existing = sameName(files, name);
    // Saving the diagram being edited under its own name is just a save.
    if (existing && existing.id !== editing && !(await this.#confirmReplace(location, existing))) {
      return;
    }
    this.#emit('dd-storage-save', {
      location: location.id,
      name,
      ...(existing && { replace: existing.id }),
    });
  }

  /** Asks whether to replace a diagram. */
  #confirmReplace(location: StorageLocation, existing: StoredFile): Promise<boolean> {
    const where = location.id === 'browser' ? 'this browser' : location.label;
    return ask(
      `A diagram named “${plainName(existing.name)}” already exists in ${where}. Replace it?`,
    );
  }

  /** Signs out of the cloud chosen. */
  #signOut(): void {
    this.#location?.cloud?.account.signOut();
    void this.refresh();
  }

  /** Signs in to the cloud chosen, and lists what is there. */
  async #signIn(): Promise<void> {
    const account = this.#location?.cloud?.account;
    if (!account) {
      return;
    }
    try {
      await account.signIn();
    } catch (error) {
      this.error = errorMessage(error);
      return;
    }
    await this.refresh();
    this.#emit('dd-storage-signed-in', { location: account.id });
  }

  /** Deletes a diagram, after asking. */
  async #remove(location: StorageLocation, id: string, name: string): Promise<void> {
    if (!(await ask(`Delete “${name}”? ${location.removeHint}`))) {
      return;
    }
    try {
      await location.remove(id);
      this.#emit('dd-storage-removed', { location: location.id, id });
      await this.refresh();
    } catch (error) {
      this.error = errorMessage(error);
    }
  }

  /** The rename field takes the focus with its text selected, once it is shown. */
  protected override updated(changed: PropertyValues<this>): void {
    if (!changed.has('renaming' as keyof StoragePanel) || this.renaming === undefined) {
      return;
    }
    const input = this.querySelector<HTMLInputElement>('.library-rename');
    input?.focus();
    input?.select();
  }

  /** Enter or leaving the field renames, Escape cancels (the rename, not the dialog). */
  #renameKey(e: KeyboardEvent, location: StorageLocation, id: string, name: string): void {
    const input = e.target as HTMLInputElement;
    if (e.key === 'Enter') {
      e.preventDefault();
      void this.#rename(location, id, name, input.value);
    } else if (e.key === 'Escape') {
      e.preventDefault();
      e.stopPropagation();
      void this.#rename(location, id, name, undefined);
    }
  }

  /** Ends a rename: to `typed`, or cancelled when undefined. */
  async #rename(
    location: StorageLocation,
    id: string,
    name: string,
    typed: string | undefined,
  ): Promise<void> {
    if (this.renaming !== id) {
      return;
    }
    this.renaming = undefined;
    const next = typed?.trim();
    try {
      if (next && next !== name) {
        const taken = sameName(await location.list(), next, id);
        if (taken) {
          if (!(await this.#confirmReplace(location, taken))) {
            await this.refresh();
            return;
          }
          await location.remove(taken.id);
          this.#emit('dd-storage-removed', { location: location.id, id: taken.id });
        }
        const renamed = await location.rename(id, next);
        if (renamed) {
          this.#emit('dd-storage-renamed', { location: location.id, id, name: renamed.name });
        }
      }
      await this.refresh();
    } catch (error) {
      await this.refresh();
      this.error = errorMessage(error);
    }
  }

  /** Sends an event that reaches the page. */
  #emit(type: string, detail: unknown): void {
    this.dispatchEvent(new CustomEvent(type, { detail, bubbles: true }));
  }
}

customElements.define('dd-storage', StoragePanel);

declare global {
  interface HTMLElementTagNameMap {
    'dd-storage': StoragePanel;
  }
}
