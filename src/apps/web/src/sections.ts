import { html, type TemplateResult } from 'lit';

/**
 * The properties panel's sections fold, and which are open is the person's preference, for every
 * document: kept in the browser like the grid (grid-settings.ts), not in the text.
 */

const KEY = 'diadraw.sections';

/** Storage that may be missing or throw (private windows, blocked site data). */
type Store = Pick<Storage, 'getItem' | 'setItem'> | undefined;

/** The browser's storage, or undefined where it is blocked. */
function store(): Store {
  try {
    return globalThis.localStorage;
  } catch {
    return undefined;
  }
}

/** The sections the person opened (true) or closed (false), by id. */
export function readSections(from: Store = store()): Record<string, boolean> {
  try {
    const value: unknown = JSON.parse(from?.getItem(KEY) ?? '{}');
    if (!value || typeof value !== 'object' || Array.isArray(value)) {
      return {};
    }
    return Object.fromEntries(
      Object.entries(value).filter((e): e is [string, boolean] => typeof e[1] === 'boolean'),
    );
  } catch {
    return {};
  }
}

/** Records that the person opened or closed a section. */
export function writeSection(id: string, open: boolean, to: Store = store()): void {
  try {
    to?.setItem(KEY, JSON.stringify({ ...readSections(to), [id]: open }));
  } catch {
    // Not kept: the section opens as it does by default next time.
  }
}

/** Whether a section is open: as the person left it, else as it opens by default. */
export function sectionOpen(id: string, byDefault: boolean, from: Store = store()): boolean {
  return readSections(from)[id] ?? byDefault;
}

/**
 * A folding section of the properties panel, `id` naming it in the browser's storage: open as the
 * person left it, else as `byDefault` says.
 */
export function section(
  id: string,
  title: string,
  byDefault: boolean,
  content: unknown,
): TemplateResult {
  return html`<details
    class="panel-section"
    data-section=${id}
    .open=${sectionOpen(id, byDefault)}
    @toggle=${(e: Event) => {
      const open = (e.currentTarget as HTMLDetailsElement).open;
      if (open !== sectionOpen(id, byDefault)) {
        writeSection(id, open);
      }
    }}
  >
    <summary>${title}</summary>
    <div class="panel-section-body">${content}</div>
  </details>`;
}
