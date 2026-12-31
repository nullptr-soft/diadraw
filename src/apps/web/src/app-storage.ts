// Where the app's document lives: the file opened or saved on disk (watched in the desktop app),
// diagrams in this browser, Google Drive and OneDrive (the Storage dialog), and the working copy
// kept for the next visit.

import { SignInRequired, browserClouds } from './cloud';
import { examples } from './examples';
import type { FileHandle, OpenedFile } from './files';
import {
  allowPath,
  isPickerAvailable,
  isTauri,
  openFile,
  openPath,
  pathHandle,
  saveFileAs,
} from './files';
import { addRecent } from './recent';
import { FIRST_RUN_EXAMPLE, welcome } from './first-run';
import { namedSource } from './imports';
import type { Draft } from './library';
import { DiagramLibrary } from './library';
import type { LocationId, StorageLocation } from './storage';
import { browserLocation, cloudLocation, editorFileName, plainName } from './storage';
import type { StoragePanel } from './storage-panel';

/** The diagram a first visit opens: the welcome example. */
export const FALLBACK = welcome(
  examples.find((e) => e.name.startsWith(FIRST_RUN_EXAMPLE))?.source ?? 'model {\n}\n',
);

/** The file being edited: its name, where saves go, and its text as last opened or saved. */
export interface OpenDocument {
  name: string;
  handle?: FileHandle;
  saved: string;
}

/** A file handle for a diagram in this browser, Google Drive or OneDrive. */
interface StoredHandle extends FileHandle {
  readonly stored: { readonly location: LocationId; readonly id: string };
}

/** What the storage needs of the app. */
export interface StorageHost {
  /** The editor's text. */
  text(): string;

  /** Whether a document is loaded, so that there is a working copy to keep. */
  loaded(): boolean;

  /** Loads `text` as the document: a fresh editor history, layouts and selection. */
  load(text: string): void;

  /** Loads `text` opened from a file or a storage location: also the first view, no share link. */
  open(text: string): void;

  /** A short message on the toolbar. */
  flash(text: string): void;

  /** The file, or where it is stored, changed. */
  fileChanged(): void;
}

/** The document's file and storage locations, for `<dd-app>`. */
export class AppStorage {
  readonly #host: StorageHost;
  readonly #panel: StoragePanel;
  #file: OpenDocument | undefined;
  #stopWatching: (() => void) | undefined;
  /** Diagrams in the browser's IndexedDB; undefined where IndexedDB is unavailable. */
  #library: DiagramLibrary | undefined;
  /** This browser (when IndexedDB works), Google Drive and OneDrive. */
  #locations: StorageLocation[] = [];
  #draftTimer: ReturnType<typeof setTimeout> | undefined;

  constructor(host: StorageHost, panel: StoragePanel) {
    this.#host = host;
    this.#panel = panel;
    this.#wire();
  }

  /**
   * Whether this page keeps the working copy for the next visit. In the desktop app only the
   * first window does: the others each hold a file or a new diagram, and ask before closing.
   */
  keepsDraft = true;
  /** A title edited before Save as, independent of the current handle. */
  title: string | undefined;

  /** The file being edited, if any. */
  get file(): OpenDocument | undefined {
    return this.#file;
  }

  /** Makes `file` the one being edited (a new document has none), and watches it on disk. */
  set file(file: OpenDocument | undefined) {
    this.title = undefined;
    this.#file = file;
    this.#watchFile();
  }

  /** Where the document is saved, as the title says it: "this browser", a cloud, or "". */
  get place(): string {
    const stored = this.#stored;
    const where = stored && this.#locationOf(stored.location);
    return where ? (where.id === 'browser' ? 'this browser' : where.label) : '';
  }

  /** The working copy the last visit left, if any. */
  async readDraft(): Promise<Draft | undefined> {
    if (!this.keepsDraft) {
      return undefined;
    }
    return this.#library?.readDraft().catch(() => undefined);
  }

  /** Stops watching the file. */
  stop(): void {
    this.#stopWatching?.();
  }

  /** Lets the person pick a `.draw` file, and opens it. */
  async open(): Promise<void> {
    const opened = await openFile(['.draw']);
    if (opened) {
      this.#show(opened);
    }
  }

  /** In the desktop app, opens the file at `path`, as Open does with a picked one. */
  async openPath(path: string): Promise<void> {
    try {
      this.#show(await openPath(path));
    } catch (error) {
      this.#host.flash(
        `Could not open ${path}: ${error instanceof Error ? error.message : String(error)}`,
      );
    }
  }

  /**
   * Hands an opened file to the app as the current document, starts watching it, and adds it to the
   * recent files.
   */
  #show(opened: OpenedFile): void {
    this.#file = {
      name: opened.name,
      saved: opened.text,
      ...(opened.handle && { handle: opened.handle }),
    };
    if (opened.handle?.path) {
      addRecent(opened.handle.path);
    }
    this.#watchFile();
    this.#host.open(opened.text);
  }

  /**
   * Saves the document in place, when it has a handle and `as` is false. A cloud whose sign-in ran
   * out opens the storage dialog to save; any other failure shows a message, and the document stays
   * unsaved. Otherwise it asks where, with `suggested` or the file's name to start from, and
   * cancelling changes nothing. A browser without a file picker downloads the file, and the
   * document then counts as saved.
   */
  async save(as = false, suggested?: string): Promise<void> {
    const text = this.#host.text();
    const file = this.#file;
    if (file?.handle && !as) {
      try {
        await file.handle.save(text);
      } catch (error) {
        const stored = (file.handle as StoredHandle).stored;
        // A cloud save after the sign-in ran out: sign in from the dialog (popups need a click).
        if (error instanceof SignInRequired && stored) {
          await this.showStorage('save', plainName(file.name), error.message);
        } else {
          this.#host.flash(
            `Could not save ${file.name}: ${error instanceof Error ? error.message : String(error)}`,
          );
        }
        return;
      }
      this.#file = { ...file, saved: text };
      this.#host.flash(`Saved ${file.name}`);
    } else {
      const handle = await saveFileAs(text, suggested ?? file?.name ?? 'diagram.draw');
      if (!handle && isPickerAvailable()) {
        return;
      }
      this.#file = {
        name: handle?.name ?? suggested ?? file?.name ?? 'diagram.draw',
        saved: text,
        ...(handle && { handle }),
      };
      this.#watchFile();
      if (handle?.path) {
        addRecent(handle.path);
      }
      if (handle) {
        this.#host.flash(`Saved ${handle.name}`);
      }
    }
    this.#host.fileChanged();
  }

  /** In the desktop app, reloads the file when it changes on disk and there are no unsaved edits. */
  #watchFile(): void {
    this.#stopWatching?.();
    this.#stopWatching = undefined;
    const handle = this.#file?.handle;
    if (!handle?.watch) {
      return;
    }
    const current = () => this.#file?.handle === handle;
    void handle
      .watch((text) => {
        const file = this.#file;
        if (!file || !current() || this.#host.text() !== file.saved || text === file.saved) {
          return;
        }
        this.#file = { ...file, saved: text };
        this.#host.load(text);
      })
      .then((stop) => {
        if (current()) {
          this.#stopWatching = stop;
        } else {
          stop();
        }
      });
  }

  /** Opens the browser's diagram library (left out where IndexedDB is unavailable) and the clouds. */
  async openStorage(): Promise<void> {
    try {
      this.#library = await DiagramLibrary.open();
    } catch {
      this.#library = undefined;
    }
    const clouds = browserClouds();
    this.#locations = [
      ...(this.#library ? [browserLocation(this.#library)] : []),
      cloudLocation(clouds.gdrive),
      cloudLocation(clouds.onedrive),
    ];
    this.#panel.locations = this.#locations;
  }

  /** The storage location with this id, if this visit has it. */
  #locationOf(id: LocationId): StorageLocation | undefined {
    return this.#locations.find((l) => l.id === id);
  }

  /** Where the document is stored, when it was opened from or saved to a storage location. */
  get #stored(): { location: LocationId; id: string } | undefined {
    return (this.#file?.handle as StoredHandle | undefined)?.stored;
  }

  /** A file handle whose saves go to diagram `id` in `location`. */
  #storedHandle(location: StorageLocation, id: string, name: string): StoredHandle {
    return {
      name: editorFileName(name),
      stored: { location: location.id, id },
      // Its imports name other diagrams in the same place.
      imports: namedSource(editorFileName(name), async (wanted) => {
        const found = (await location.list()).find((f) => editorFileName(f.name) === wanted);
        return found && (await location.read(found.id))?.text;
      }),
      save: async (text) => {
        await location.save(id, text, plainName(name));
      },
    };
  }

  /** Makes a stored diagram the document being edited. */
  #setStored(location: StorageLocation, id: string, name: string, saved: string): void {
    this.#file = {
      name: editorFileName(name),
      handle: this.#storedHandle(location, id, name),
      saved,
    };
    this.#watchFile();
  }

  /**
   * Carries out what the storage dialog asks for: opening and saving, there or on this device, and
   * following a rename or a removal of the current diagram. A sign-in that ran out makes the dialog
   * ask for it again. Also writes the working copy when the page is hidden.
   */
  #wire(): void {
    const panel = this.#panel;
    panel.addEventListener('dd-storage-device', (e) => {
      const name = (e as CustomEvent<string | undefined>).detail;
      if (name) {
        void this.save(true, editorFileName(name));
      } else {
        void this.open();
      }
    });
    const on = <T extends { location: LocationId }>(
      type: string,
      handler: (detail: T, location: StorageLocation) => void | Promise<void>,
    ) =>
      panel.addEventListener(type, (e) => {
        const detail = (e as CustomEvent<T>).detail;
        const location = this.#locationOf(detail.location);
        if (!location) {
          return;
        }
        void Promise.resolve(handler(detail, location)).catch(async (error: unknown) => {
          if (error instanceof SignInRequired) {
            await panel.refresh();
            return;
          }
          const message = error instanceof Error ? error.message : String(error);
          if (panel.isOpen) {
            await panel.showError(message);
          } else {
            this.#host.flash(`${location.label}: ${message}`);
          }
        });
      });
    on<{ location: LocationId; name: string; replace?: string }>(
      'dd-storage-save',
      async ({ name, replace }, location) => {
        const text = this.#host.text();
        // Overwriting keeps the diagram's id (and so its place and history in the clouds).
        const saved = await (replace === undefined
          ? location.create(name, text)
          : location.save(replace, text, name));
        this.#setStored(location, saved.id, saved.name, text);
        this.#host.fileChanged();
        panel.close();
        this.#host.flash(
          `Saved ${plainName(saved.name)} in ${location.id === 'browser' ? 'this browser' : location.label}`,
        );
      },
    );
    on<{ location: LocationId; id: string }>('dd-storage-open', async ({ id }, location) => {
      const diagram = await location.read(id);
      if (!diagram) {
        this.#host.flash(
          `That diagram is no longer in ${location.id === 'browser' ? 'this browser' : location.label}`,
        );
        await panel.refresh();
        return;
      }
      this.#setStored(location, id, diagram.file.name, diagram.text);
      panel.close();
      this.#host.open(diagram.text);
    });
    on<{ location: LocationId; id: string; name: string }>(
      'dd-storage-renamed',
      ({ id, name }, location) => {
        const file = this.#file;
        const stored = this.#stored;
        if (!file || stored?.location !== location.id || stored.id !== id) {
          return;
        }
        this.#file = {
          ...file,
          name: editorFileName(name),
          handle: this.#storedHandle(location, id, name),
        };
        this.#host.fileChanged();
      },
    );
    on<{ location: LocationId; id: string }>('dd-storage-removed', ({ id }, location) => {
      const file = this.#file;
      const stored = this.#stored;
      if (!file || stored?.location !== location.id || stored.id !== id) {
        return;
      }
      // The text stays in the editor, unsaved: saving again asks where.
      this.#file = { name: file.name, saved: '' };
      this.#host.fileChanged();
      this.#host.flash(`Deleted ${file.name}`);
    });
    // Write the working copy right away when the tab is hidden, closed or reloaded.
    document.addEventListener('visibilitychange', () => {
      if (document.visibilityState === 'hidden') {
        this.writeDraft();
      }
    });
  }

  /**
   * Opens the storage dialog to open or save a diagram, with a name to start from and a message to
   * show.
   */
  async showStorage(mode: 'open' | 'save', name = '', message?: string): Promise<void> {
    const panel = this.#panel;
    panel.editing = this.#stored;
    await panel.show(mode, name, mode === 'save' ? this.#stored?.location : undefined, message);
  }

  /** Picks up the working copy saved by the last visit. */
  async restore(draft: Draft): Promise<void> {
    let file: OpenDocument | undefined;
    const where: LocationId | undefined =
      draft.location ?? (draft.libraryId !== undefined ? 'browser' : undefined);
    const id = draft.fileId ?? draft.libraryId;
    const location = where && this.#locationOf(where);
    if (location && id !== undefined && draft.name !== undefined) {
      // Saves go back to where the diagram came from. Its text there is not read again (a cloud
      // needs a sign-in for that); the working copy remembers what was last saved.
      file = {
        name: draft.name,
        handle: this.#storedHandle(location, id, draft.name),
        saved: draft.saved ?? '',
      };
      // A browser diagram deleted meanwhile (in another tab) is no longer where it was.
      if (where === 'browser' && !(await this.#library?.get(id).catch(() => undefined))) {
        file = { name: draft.name, saved: '' };
      }
    } else if (draft.path !== undefined && isTauri()) {
      // In the desktop app, a file from disk is saved back to where it was, if it is still there.
      const path = draft.path;
      const handle = await allowPath(path).then(
        () => pathHandle(path),
        () => undefined,
      );
      file = {
        name: draft.name ?? handle?.name ?? path,
        saved: draft.saved ?? '',
        ...(handle && { handle }),
      };
    } else if (draft.name !== undefined) {
      // A file from disk: its handle does not survive a reload, so saving asks where again.
      file = { name: draft.name, saved: draft.saved ?? '' };
    }
    this.#file = file;
    this.title = draft.title;
    this.#host.load(draft.text);
    if (file || draft.text !== FALLBACK) {
      this.#host.flash('Restored your last diagram');
    }
  }

  /** Writes the working copy 400 ms after the last change, in the window that keeps one. */
  scheduleDraft(): void {
    if (!this.#library || !this.keepsDraft) {
      return;
    }
    clearTimeout(this.#draftTimer);
    this.#draftTimer = setTimeout(() => this.writeDraft(), 400);
  }

  /**
   * Writes the working copy now, so that the next visit can go on from it. A failure is ignored.
   */
  writeDraft(): Promise<void> {
    clearTimeout(this.#draftTimer);
    const library = this.#library;
    if (!library || !this.keepsDraft || !this.#host.loaded()) {
      return Promise.resolve();
    }
    const file = this.#file;
    const stored = this.#stored;
    const draft: Draft = {
      text: this.#host.text(),
      ...(this.title && { title: this.title }),
      ...(file && { name: file.name, saved: file.saved }),
      ...(file?.handle?.path && { path: file.handle.path }),
      ...(stored && { location: stored.location, fileId: stored.id }),
    };
    return library.writeDraft(draft).catch(() => {
      // Out of quota or storage cleared: the working copy is a convenience, editing goes on.
    });
  }
}
