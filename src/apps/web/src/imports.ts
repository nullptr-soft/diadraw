/**
 * The files a diagram's `import` lines name, read from where the diagram was opened: the folder
 * of a file in the desktop app, or the same storage location (this browser, Google Drive,
 * OneDrive) by name. The core reads them synchronously while it parses, so they are fetched
 * first: the session's reader answers from what is here and notes what is not, and `fetch` brings
 * those, after which the session reads its text again.
 */

/** Where a diagram's imports are read from. */
export interface ImportSource {
  /** The diagram's own path there, which its imports are read relative to (`/` between parts). */
  readonly path: string;
  /** A file's text by the path the core asks for; undefined when there is none. */
  read(path: string): Promise<string | undefined>;
}

/** The files that a diagram imports, kept so that the session can read them without waiting. */
export class ImportedFiles {
  readonly #source: ImportSource | undefined;
  readonly #files = new Map<string, string | undefined>();
  readonly #wanted = new Set<string>();

  constructor(source: ImportSource | undefined) {
    this.#source = source;
  }

  /** Where the files are read from, as the diagram's handle gave it. */
  get source(): ImportSource | undefined {
    return this.#source;
  }

  /** The diagram's path, `''` when it has none yet (its imports then say to save it first). */
  get path(): string {
    return this.#source?.path ?? '';
  }

  /** Whether the session asked for files that have not been fetched yet. */
  get pending(): boolean {
    return this.#source !== undefined && this.#wanted.size > 0;
  }

  /** The session's reader: what has been fetched, and a note of what has not. */
  readonly read = (path: string): string | undefined => {
    if (this.#files.has(path)) {
      return this.#files.get(path);
    }
    this.#wanted.add(path);
    return undefined;
  };

  /**
   * Fetches the files asked for and not fetched yet. True when any of them arrived, so the
   * session reads its text again (and may ask for the files those import).
   */
  async fetch(): Promise<boolean> {
    const source = this.#source;
    if (!source || this.#wanted.size === 0) {
      return false;
    }
    const wanted = [...this.#wanted];
    this.#wanted.clear();
    let arrived = false;
    for (const path of wanted) {
      const text = await source.read(path).catch(() => undefined);
      this.#files.set(path, text);
      if (text !== undefined) {
        arrived = true;
      }
    }
    return arrived;
  }

  /** Fetches every file again; true when one of them changed since. */
  async refresh(): Promise<boolean> {
    const source = this.#source;
    if (!source) {
      return false;
    }
    let changed = false;
    for (const [path, was] of [...this.#files]) {
      const text = await source.read(path).catch(() => undefined);
      if (text !== was) {
        this.#files.set(path, text);
        changed = true;
      }
    }
    return changed;
  }
}

/** The last part of a path: `people.draw` for `/a/people.draw`. */
export const fileName = (path: string): string => path.split(/[\\/]/).pop() ?? path;

/**
 * An import source over diagrams kept by name (this browser, a cloud folder): the diagram is at
 * `/<name>`, and an import names another one there by its name. There are no folders, so a path
 * into one finds nothing.
 */
export function namedSource(
  name: string,
  find: (name: string) => Promise<string | undefined>,
): ImportSource {
  return {
    path: `/${name}`,
    read: async (path) => {
      if (path.lastIndexOf('/') !== 0) {
        return undefined;
      }
      return find(path.slice(1));
    },
  };
}
