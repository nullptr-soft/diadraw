import type { PropertyDeclarations } from 'lit';
import { LitElement } from 'lit';
import { ref } from 'lit/directives/ref.js';

/** Set individual CSS properties even in hosts that disallow inline style attributes.
 * Each caller sets a fixed set of keys on every render. */
export function cssValues(values: Record<string, string>) {
  return ref((element) => {
    if (element instanceof HTMLElement) {
      for (const [key, value] of Object.entries(values)) {
        element.style.setProperty(key, value);
      }
    }
  });
}

// The base classes of the elements written with Lit (https://lit.dev). The web app is moving to
// Lit one element at a time; the rest are still plain custom elements. New Lit elements follow
// these rules:
//
// - They render into themselves (light DOM), not a shadow root, so styles.css styles them and
//   ids shared between elements (datalists) keep working.
// - Reactive properties are declared in `static properties` and on the class with `declare`, and
//   given their first value in the constructor. A plain class field would shadow Lit's accessor
//   (TypeScript defines fields natively for ES2022), so a change to it would not re-render.
// - Lit renders after a change, on the next microtask, not at once: code that sets a property and
//   then reads the element's DOM awaits `updateComplete` first.
// - Text goes into templates as `${value}`, which Lit escapes; no HTML strings, no `escape()`.

/** Whether the person is typing in `element` (or in a control inside it). */
export const typingIn = (element: Element): boolean =>
  document.activeElement !== null && element.contains(document.activeElement);

/** A Lit element that renders into itself instead of a shadow root. */
export abstract class LightElement extends LitElement {
  /** Draws into the element itself, without a shadow root, so the page's styles apply. */
  protected override createRenderRoot(): HTMLElement {
    return this;
  }
}

/**
 * An inspector control for a field that is more than a line of text, in Lit (as controls.ts's
 * `FieldControl`): a text `value`, the field as the inspector reads and writes it, and a bubbling
 * `change` when the person changes it, so the panels treat it like an <input>. Setting `value`
 * never fires. Events of the inner controls stay inside: the panel hears this element's own.
 *
 * A text field in it writes when it is left or on Enter, and Escape puts it back (`revert`).
 */
export abstract class LitFieldControl extends LightElement {
  static override properties: PropertyDeclarations = { text: { state: true } };

  /** The field's text. */
  declare protected text: string;

  constructor() {
    super();
    this.text = '';
  }

  /** The field's text. */
  get value(): string {
    return this.text;
  }

  set value(value: string) {
    this.text = value;
  }

  /** Set while `revert` takes the focus away, so that leaving the field does not write it. */
  #reverting = false;

  /** Sets the text as the person changed it and tells the panel. */
  protected commit(text: string): void {
    if (text === this.text) {
      return;
    }
    this.text = text;
    this.dispatchEvent(new Event('change', { bubbles: true }));
  }

  /** Whether a `change` from an inner field comes from `revert` leaving it, and writes nothing. */
  protected get reverting(): boolean {
    return this.#reverting;
  }

  /** Escape in an inner field: leaves it without writing and shows the value again. */
  protected revert(field: HTMLElement): void {
    this.#reverting = true;
    field.blur();
    this.#reverting = false;
    this.requestUpdate();
  }

  /**
   * What an inner field bound to `value` shows: what the person is typing, while they are, so
   * that a new value from the panel does not overwrite it. Bind it with `live`, so that the
   * field shows the value again once it is left.
   */
  protected shown(selector: string, value: string): string {
    const field = this.querySelector<HTMLInputElement>(selector);
    return field && typingIn(field) ? field.value : value;
  }

  /** Keeps the inner controls' `input` and `change` events inside (bind on a wrapper). */
  protected quiet(e: Event): void {
    if (e.target !== this) {
      e.stopPropagation();
    }
  }
}
