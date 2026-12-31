/**
 * Format Document's settings: spaces per indentation level, whether properties go on lines of
 * their own, and whether a model block's statements are put in groups. They are the person's preferences for every document, kept in the browser (as the
 * native apps keep them in their settings).
 */
import type { FormatWrap } from '@diadraw/wasm';

/** The sizes the text pane offers; the core takes 1 to 8. */
export const INDENT_SIZES = [2, 3, 4, 8] as const;
export const DEFAULT_INDENT_SIZE = 2;

const INDENT = 'diadraw.format.indent';
const WRAP = 'diadraw.format.wrap';
const GROUP = 'diadraw.format.group';

/**
 * The Wrap choices, as every app offers them: the key is what the settings keep (the same keys as
 * the native apps' `format.wrap`), the label what the menu shows.
 */
export const WRAP_CHOICES = [
  { key: 'never', label: 'Never', wrap: 'never', maxWidth: 100 },
  { key: '80', label: 'Longer Than 80', wrap: 'long', maxWidth: 80 },
  { key: '100', label: 'Longer Than 100', wrap: 'long', maxWidth: 100 },
  { key: '120', label: 'Longer Than 120', wrap: 'long', maxWidth: 120 },
  { key: 'always', label: 'Always', wrap: 'always', maxWidth: 100 },
] as const satisfies readonly {
  key: string;
  label: string;
  wrap: FormatWrap;
  maxWidth: number;
}[];

/** A choice of when properties go on lines of their own. */
export type WrapChoice = (typeof WRAP_CHOICES)[number];

export const DEFAULT_WRAP: WrapChoice = WRAP_CHOICES[0];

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

/** The remembered indent size, or the default when there is none or it is not 1 to 8. */
export function readIndentSize(from: Store = store()): number {
  try {
    const size = Number(from?.getItem(INDENT));
    return Number.isInteger(size) && size >= 1 && size <= 8 ? size : DEFAULT_INDENT_SIZE;
  } catch {
    return DEFAULT_INDENT_SIZE;
  }
}

/** Remembers how many spaces a level is indented by. */
export function writeIndentSize(size: number, to: Store = store()): void {
  try {
    to?.setItem(INDENT, String(size));
  } catch {
    // Not remembered; formatting still uses it on this page.
  }
}

/** The remembered Wrap choice, or Never when there is none or it is not one of WRAP_CHOICES. */
export function readWrap(from: Store = store()): WrapChoice {
  try {
    const key = from?.getItem(WRAP);
    return WRAP_CHOICES.find((c) => c.key === key) ?? DEFAULT_WRAP;
  } catch {
    return DEFAULT_WRAP;
  }
}

/** Remembers when properties go on lines of their own. */
export function writeWrap(choice: WrapChoice, to: Store = store()): void {
  try {
    to?.setItem(WRAP, choice.key);
  } catch {
    // Not remembered; formatting still uses it on this page.
  }
}

/**
 * Whether Group Statements is on (as the native apps' `format.group`): off unless it was turned on.
 */
export function readGroup(from: Store = store()): boolean {
  try {
    return from?.getItem(GROUP) === 'true';
  } catch {
    return false;
  }
}

/** Remembers whether statements are put in groups. */
export function writeGroup(group: boolean, to: Store = store()): void {
  try {
    to?.setItem(GROUP, String(group));
  } catch {
    // Not remembered; formatting still uses it on this page.
  }
}

/**
 * The one change that turns `before` into `after`: the span between their common start and end
 * (UTF-16 offsets into `before`), so the caret and scroll stay put where nothing changed.
 */
export function changeBetween(
  before: string,
  after: string,
): { from: number; to: number; insert: string } | undefined {
  if (before === after) {
    return undefined;
  }
  let start = 0;
  const max = Math.min(before.length, after.length);
  while (start < max && before.charCodeAt(start) === after.charCodeAt(start)) {
    start++;
  }
  let end = 0;
  while (
    end < max - start &&
    before.charCodeAt(before.length - 1 - end) === after.charCodeAt(after.length - 1 - end)
  ) {
    end++;
  }
  return { from: start, to: before.length - end, insert: after.slice(start, after.length - end) };
}
