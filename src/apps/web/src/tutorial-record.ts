/**
 * What the browser remembers about onboarding, beside the theme and the grid
 * (docs/design/onboarding.md): where the person is in a tutorial, so a reload brings its bar back
 * at the same step, that the tour was offered, so it is offered once, and the tutorials taken to
 * their end, for the ticks in Help's list. One entry holds it all; what this file does not know
 * in it is kept as it is.
 *
 * With it, the rules that read a visit and hold no state: who is a newcomer, which tutorial a
 * restored working copy goes on with, and what to ask before a tutorial takes a diagram's place.
 */

import type { Arrival } from './tutorials';

const KEY = 'diadraw.onboarding';

/** Where the person is in a tutorial. */
export interface TutorialPlace {
  /** The tutorial's id (`tour`). */
  readonly tutorial: string;
  /** The step, from 0; the number of steps once the last one is left. */
  readonly step: number;
  /** Whether its bar shows: false after the person closed it with the practice diagram open. */
  readonly shown: boolean;
}

/** Storage that may be missing or throw (private windows, blocked site data). */
type Store = Pick<Storage, 'getItem' | 'setItem' | 'removeItem'> | undefined;

/** The browser's storage, or undefined where it is blocked. */
function store(): Store {
  try {
    return globalThis.localStorage;
  } catch {
    return undefined;
  }
}

/** The entry as an object; an entry that is missing, or is not one, is empty. */
function record(from: Store): Record<string, unknown> {
  try {
    const parsed: unknown = JSON.parse(from?.getItem(KEY) ?? 'null');
    return typeof parsed === 'object' && parsed !== null && !Array.isArray(parsed)
      ? { ...parsed }
      : {};
  } catch {
    return {};
  }
}

/** Where the last visit left a tutorial, if it left one and the entry reads as a place. */
export function readPlace(from: Store = store()): TutorialPlace | undefined {
  const place = record(from).place;
  if (typeof place !== 'object' || place === null) {
    return undefined;
  }
  const { tutorial, step, shown } = place as Record<string, unknown>;
  return typeof tutorial === 'string' &&
    typeof step === 'number' &&
    Number.isInteger(step) &&
    step >= 0
    ? { tutorial, step, shown: shown !== false }
    : undefined;
}

/** Remembers `place` for the next visit; none forgets it. */
export function writePlace(place: TutorialPlace | undefined, to: Store = store()): void {
  try {
    const { place: _, ...rest } = record(to);
    const next = place
      ? { ...rest, place: { tutorial: place.tutorial, step: place.step, shown: place.shown } }
      : rest;
    if (Object.keys(next).length) {
      to?.setItem(KEY, JSON.stringify(next));
    } else {
      to?.removeItem(KEY);
    }
  } catch {
    // Not remembered; the tutorial still runs in this page.
  }
}

/** How a visit starts, as far as the offer of the tour reads it. */
export interface Visit {
  /**
   * This page keeps the working copy for the next visit: the web app, or the first window of the
   * desktop app.
   */
  readonly main: boolean;
  /** The last visit left a working copy: the person has been here before. */
  readonly returning: boolean;
  /** The desktop app was opened with a file. */
  readonly opened: boolean;
  /** The address is a share link. */
  readonly shared: boolean;
}

/**
 * What a newcomer has open as their first visit starts, for the offer of the tour; none for a
 * visit that gets no offer. Someone the last visit left a working copy for has been here before,
 * also when a share link or a file wins over that copy. A further window of the desktop app keeps
 * no working copy, so it cannot tell, and the first window has asked already.
 */
export function newcomer(visit: Visit): Arrival | undefined {
  if (!visit.main || visit.returning) {
    return undefined;
  }
  // A file the system opened the app with wins over a share link, as it does at the start.
  return visit.opened ? 'file' : visit.shared ? 'link' : 'welcome';
}

/** The open diagram, as far as a tutorial that would take its place reads it. */
export interface OpenDiagram {
  /** It has changes that are saved nowhere. */
  readonly dirty: boolean;
  /** It came by a share link and was not saved since: only the link holds it. */
  readonly linked: boolean;
}

/**
 * What to ask before a tutorial's practice diagram takes the open diagram's place: about the
 * changes that would be lost (`changes`), about a diagram that only its share link holds
 * (`link`), or nothing. The changes come first: the link does not hold them.
 */
export function asksFirst(open: OpenDiagram): 'changes' | 'link' | undefined {
  return open.dirty ? 'changes' : open.linked ? 'link' : undefined;
}

/**
 * Remembers that the tour was offered to the newcomer, so that it is offered once. Whether to
 * offer it now: not when it was offered before, and not when that cannot be remembered, since the
 * offer would then come back on every visit.
 */
export function rememberOffer(to: Store = store()): boolean {
  try {
    const entry = record(to);
    if (!to || entry.offered === true) {
      return false;
    }
    to.setItem(KEY, JSON.stringify({ ...entry, offered: true }));
    return true;
  } catch {
    return false;
  }
}

/** The ids of the tutorials taken to their end; none where the entry has no such list. */
export function readFinished(from: Store = store()): string[] {
  const { finished } = record(from);
  return Array.isArray(finished)
    ? finished.filter((id): id is string => typeof id === 'string')
    : [];
}

/**
 * Remembers that the tutorial `id` was taken to its end. Where that cannot be remembered, the
 * tick lasts as long as the page.
 */
export function rememberFinished(id: string, to: Store = store()): void {
  try {
    const finished = readFinished(to);
    if (to && !finished.includes(id)) {
      to.setItem(KEY, JSON.stringify({ ...record(to), finished: [...finished, id] }));
    }
  } catch {
    // Not remembered; the list still shows the tick in this page.
  }
}

/** The working copy a visit restored, as far as a tutorial reads it (the app's `OpenDocument`). */
export interface WorkingCopy {
  /** Where saves go; none for a document that was never saved anywhere. */
  readonly handle?: unknown;
  /** Its text as last opened or saved. */
  readonly saved: string;
}

/**
 * The tutorial of `tutorials` that `place` is in, when `copy`, the working copy this visit
 * restored, is still its practice diagram: opened as the tutorial's document and not saved
 * anywhere since. A diagram the person saved is theirs, and a tutorial runs in no other document.
 */
export function resumable<T extends { readonly id: string; readonly document: string }>(
  place: TutorialPlace | undefined,
  tutorials: readonly T[],
  copy: WorkingCopy | undefined,
): T | undefined {
  const tutorial = place && tutorials.find((t) => t.id === place.tutorial);
  const practice = !!tutorial && !!copy && copy.handle === undefined;
  return practice && copy.saved === tutorial.document ? tutorial : undefined;
}
