// A text field for a label, which can have several lines: a <textarea> that starts as high as one
// line. The canvas's own field and the Properties panel's Label work alike.

/** Its tooltip. */
export const LINES_HINT = 'Enter applies it, Shift+Enter starts a new line';

/** `keyCode` of a key that an input method takes. */
const COMPOSING = 229;

/**
 * Whether a key pressed in a field of one line applies the text: Enter, not one that ends a
 * composed word. WebKit sends that one after the composition, so only its `keyCode` tells.
 */
export const appliesLine = (e: KeyboardEvent): boolean =>
  e.key === 'Enter' && !e.isComposing && e.keyCode !== COMPOSING;

/** The same in a field of several lines, where Shift+Enter starts a new one. */
export const appliesLines = (e: KeyboardEvent): boolean => appliesLine(e) && !e.shiftKey;

/** Fits a text area to its text, up to a limit (CSS `field-sizing` where the browser has it). */
export function grow(area: HTMLTextAreaElement): void {
  if (CSS.supports?.('field-sizing', 'content')) {
    return;
  }
  area.style.height = 'auto';
  // One in a closed panel measures nothing.
  if (area.scrollHeight) {
    area.style.height = `${Math.min(area.scrollHeight + 2, 180)}px`;
  }
}
