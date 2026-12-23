import { html, nothing } from 'lit';
import type { PropertyDeclarations, PropertyValues } from 'lit';
import { createRef, ref } from 'lit/directives/ref.js';
import type { LocationId, StorageLocation, StoredFile } from './storage';
import { plainName, sameName } from './storage';
import { describeTime } from './library';
import { closeOnBackdrop } from './help';
import { LightElement } from './lit-field';

const NOTES: Record<LocationId, string> = {
  browser:
    "Diagrams saved here stay in this browser on this device. Clearing the site's data deletes them; save to a file or a cloud drive to keep a copy elsewhere.",
  gdrive:
    'Diagrams are saved as .draw files in My Drive. DiaDraw can only see the files it saved there itself.',
  onedrive:
    'Diagrams are saved as .draw files in your OneDrive, in the Apps › DiaDraw folder. Files you put in that folder show up here too.',
};

const errorMessage = (error: unknown): string =>
  error instanceof Error ? error.message : String(error);

/**
 * `<dd-storage>`: the diagrams kept in this browser, in Google Drive and in OneDrive, one tab
 * each, in a modal dialog. It signs in and out, lists, renames and deletes itself; opening a
 * diagram and saving the current one are the app's, through `dd-storage-open` ({ location, id })
 * and `dd-storage-save` ({ location, name, replace? }), where `replace` is the id of a diagram
 * by that name that the user agreed to overwrite. Renaming and deleting fire `dd-storage-renamed`
 * ({ location, id, name }) and `dd-storage-removed` ({ location, id }) so the app can follow.
 */
export class StoragePanel extends LightElement {
  static override properties: PropertyDeclarations = {
    shownLocations: { state: true },
    current: { state: true },
    items: { state: true },
    error: { state: true },
    renaming: { state: true },
  };

  /** The diagram being edited (where and which), highlighted in its list. */
  editing: { location: LocationId; id: string } | undefined;
  declare private shownLocations: StorageLocation[];
  declare private current: LocationId;
  /** The current location's diagrams: undefined while they load, or with no list to show. */
  declare private items: readonly StoredFile[] | undefined;
  /** Whether the list is loading. */
  #loading = false;
  declare private error: string | undefined;
  /** The diagram whose name is a field, being renamed. */
  declare private renaming: string | undefined;
  /** Bumped on every refresh, so a slow list from an earlier tab is dropped. */
  #generation = 0;
  readonly #dialog = createRef<HTMLDialogElement>();
  readonly #name = createRef<HTMLInputElement>();

  constructor() {
    super();
    this.shownLocations = [];
    this.current = 'browser';
    this.items = undefined;
    this.error = undefined;
    this.renaming = undefined;
  }

  set locations(locations: StorageLocation[]) {
    this.shownLocations = locations;
    if (!locations.some((l) => l.id === this.current)) {
      this.current = locations[0]?.id ?? 'browser';
    }
  }

  get locations(): StorageLocation[] {
    return this.shownLocations;
  }

  get isOpen(): boolean {
    return this.#dialog.value?.open ?? false;
  }

  get #location(): StorageLocation | undefined {
    return this.shownLocations.find((l) => l.id === this.current);
  }

  /** Shows the dialog on `location` (or the last one), with `suggestedName` in the name field. */
  async show(suggestedName: string, location?: LocationId, message?: string): Promise<void> {
    await this.updateComplete;
    const input = this.#name.value!;
    input.value = suggestedName;
    if (location && this.shownLocations.some((l) => l.id === location)) {
      this.current = location;
    }
    const dialog = this.#dialog.value!;
    if (!dialog.open) {
      dialog.showModal();
    }
    await this.refresh();
    if (message) {
      this.error = message;
    }
    await this.updateComplete;
    if (!input.closest('form')!.hidden) {
      input.focus();
      input.select();
    }
  }

  close(): void {
    this.#dialog.value?.close();
  }

  async select(location: LocationId): Promise<void> {
    this.current = location;
    await this.refresh();
  }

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

  protected override render() {
    const location = this.#location;
    const account = location?.cloud?.account;
    const signedIn = !account || account.signedIn;
    const items = this.items;
    return html`<dialog
      ${ref(this.#dialog)}
      aria-labelledby="dd-storage-title"
      @click=${closeOnBackdrop}
    >
      <form method="dialog" class="library-head">
        <h2 id="dd-storage-title">Open or save</h2>
        <button type="submit" aria-label="Close">✕</button>
      </form>
      <div class="storage-tabs" role="tablist" aria-label="Where" @keydown=${this.#tabKey}>
        ${this.shownLocations.map((l) => {
          const selected = l.id === this.current;
          return html`<button
            type="button"
            role="tab"
            data-location=${l.id}
            aria-selected=${String(selected)}
            tabindex=${selected ? 0 : -1}
            @click=${() => void this.select(l.id)}
          >
            ${l.label}
          </button>`;
        })}
      </div>
      <div class="storage-account" ?hidden=${!account || !signedIn}>
        <span>${account ? `Signed in to ${account.label}` : ''}</span>
        <button type="button" data-op="sign-out" @click=${this.#signOut}>Sign out</button>
      </div>
      <div class="storage-sign-in" ?hidden=${!account || signedIn || !account.configured}>
        <span>${account ? `Sign in to open and save diagrams in ${account.label}.` : ''}</span>
        <button type="button" data-op="sign-in" @click=${() => void this.#signIn()}>
          ${account ? `Sign in to ${account.label}` : ''}
        </button>
      </div>
      <form class="library-save" ?hidden=${!location || !signedIn} @submit=${this.#save}>
        <input ${ref(this.#name)} name="name" aria-label="Name" placeholder="Name" required />
        <button
          type="submit"
          title=${
            location
              ? `Save a copy of the current diagram in ${location.id === 'browser' ? 'this browser' : location.label}`
              : ''
          }
        >
          Save current diagram
        </button>
      </form>
      <p class="storage-error" role="alert" ?hidden=${!this.error}>${this.error ?? ''}</p>
      <p class="library-empty" ?hidden=${!this.#loading && (!items || items.length > 0)}>
        ${
          this.#loading
            ? 'Loading…'
            : location?.id === 'browser'
              ? 'No diagrams saved in this browser yet.'
              : `No diagrams saved in ${location?.label ?? ''} yet.`
        }
      </p>
      <ul class="library-list">
        ${location && items ? items.map((item) => this.#row(location, item)) : ''}
      </ul>
      <p class="library-note">
        ${
          !location
            ? ''
            : account && !account.configured
              ? `This copy of DiaDraw is not set up for ${account.label}: it was built without a ${account.label} client ID.`
              : NOTES[location.id]
        }
      </p>
    </dialog>`;
  }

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
              ${name}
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

  #tabKey(e: KeyboardEvent): void {
    if (e.key !== 'ArrowLeft' && e.key !== 'ArrowRight') {
      return;
    }
    const ids = this.shownLocations.map((l) => l.id);
    const step = e.key === 'ArrowRight' ? 1 : -1;
    const next = ids[(ids.indexOf(this.current) + step + ids.length) % ids.length];
    if (!next) {
      return;
    }
    void this.select(next);
    void this.updateComplete.then(() =>
      this.querySelector<HTMLElement>(`[data-location="${next}"]`)?.focus(),
    );
  }

  async #save(e: SubmitEvent): Promise<void> {
    e.preventDefault();
    const name = this.#name.value!.value.trim();
    const location = this.#location;
    if (!name || !location) {
      return;
    }
    // Ask the location, not the list on screen, which may be older than another tab's save.
    let files: StoredFile[];
    try {
      files = await location.list();
    } catch (error) {
      this.error = errorMessage(error);
      return;
    }
    const editing = this.editing?.location === location.id ? this.editing.id : undefined;
    const existing = sameName(files, name);
    // Saving the diagram being edited under its own name is just a save.
    if (existing && existing.id !== editing && !this.#confirmReplace(location, existing)) {
      return;
    }
    this.#emit('dd-storage-save', {
      location: location.id,
      name,
      ...(existing && { replace: existing.id }),
    });
  }

  #confirmReplace(location: StorageLocation, existing: StoredFile): boolean {
    const where = location.id === 'browser' ? 'this browser' : location.label;
    return confirm(
      `A diagram named “${plainName(existing.name)}” already exists in ${where}. Replace it?`,
    );
  }

  #signOut(): void {
    this.#location?.cloud?.account.signOut();
    void this.refresh();
  }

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

  async #remove(location: StorageLocation, id: string, name: string): Promise<void> {
    if (!confirm(`Delete “${name}”? ${location.removeHint}`)) {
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
          if (!this.#confirmReplace(location, taken)) {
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
