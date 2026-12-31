/**
 * The Check Notation setting: whether the text pane warns about elements, lines and shapes that
 * are not of the notation their view is drawn in. Off by default; the person's preference for
 * every document, kept in the browser (as the native apps keep `check.notation` in their settings).
 */

const CHECK_NOTATION = 'diadraw.check.notation';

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

/** Whether the check is on: only when it was turned on. */
export function readCheckNotation(from: Store = store()): boolean {
  try {
    return from?.getItem(CHECK_NOTATION) === 'true';
  } catch {
    return false;
  }
}

/** Remembers whether the notation is checked. */
export function writeCheckNotation(on: boolean, to: Store = store()): void {
  try {
    to?.setItem(CHECK_NOTATION, on ? 'true' : 'false');
  } catch {
    // Not remembered; the check still follows it on this page.
  }
}
