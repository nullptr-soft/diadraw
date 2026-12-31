import { html, nothing } from 'lit';
import type { PropertyDeclarations, TemplateResult } from 'lit';
import { createRef, ref } from 'lit/directives/ref.js';
import { live } from 'lit/directives/live.js';
import { repeat } from 'lit/directives/repeat.js';
import type { BlockRow, StyleKey, StyleTarget } from './field-editors';
import { COLOR_SWATCHES } from './swatches';
import type { Hsv } from './hsv';
import { hexToHsv, hsvToHex } from './hsv';
import {
  blockRows,
  blockText,
  blockWritten,
  isColorKey,
  selectorTarget,
  fontStyleBits,
  namedColor,
  normalizedColor,
  otherStyle,
  propertyRows,
  propertyText,
  styleKeys,
  styleControlValue,
  styleTarget,
  styleValue,
  withOtherStyle,
  withStyleSetting,
} from './field-editors';
import { LitFieldControl, typingIn, cssValues } from './lit-field';

// The inspector's and the style panel's controls for fields that are more than a line of text,
// written with Lit (lit-field.ts). Each is an element with a text `value` (the field as the panel
// reads and writes it) that fires a bubbling `change` when the person changes it, so the panels
// treat it like an <input>. Setting `value` never fires. The Tags and Properties controls are in
// tags-control.ts and properties-control.ts.

export { typingIn } from './lit-field';

// ── Colour ───────────────────────────────────────────────────────────────────────────────────

/**
 * `<dd-color>`: a colour button with a button that clears it. The colour button opens the preset
 * swatches (swatches.ts), with Custom… for any other colour and Default. Custom… turns the pop-up
 * into a picker of its own (a saturation and brightness square, a hue slider and a field for a
 * hex colour or a web colour name) rather than the browser's: the system picker that
 * <input type="color"> opens is placed by the browser, and the desktop app's web view puts it in
 * the window's far corner. Its value is `#rrggbb`, a web colour name (`forestgreen`, shown in its
 * colour), empty for the default (the button shows a diagonal line), or another value the picker
 * cannot show, kept as is.
 */
export class ColorControl extends LitFieldControl {
  static override properties: PropertyDeclarations = {
    inherited: { attribute: false },
    custom: { state: true },
  };

  /** The colour the custom picker shows, while it is open; undefined while the swatches show. */
  declare protected custom: Hsv | undefined;
  /**
   * The colour drawn while this one is unset (the theme's, a style block's): shown in the well,
   * with the dashed outline that marks it as inherited. Empty when not known.
   */
  declare inherited: string;

  constructor() {
    super();
    this.inherited = '';
    this.custom = undefined;
  }

  /**
   * The web colour name the custom picker shows, with the colour it set: Use writes the name while
   * the picker is still at that colour, and the hex once it is moved.
   */
  #named: { readonly name: string; readonly at: Hsv } | undefined;
  readonly #well = createRef<HTMLButtonElement>();
  readonly #popup = createRef<HTMLElement>();
  readonly #square = createRef<HTMLElement>();

  override connectedCallback(): void {
    super.connectedCallback();
    this.classList.add('dd-color');
  }

  /** Marks the control as unset, for its look. */
  protected override willUpdate(): void {
    this.toggleAttribute('data-unset', !this.text);
  }

  /**
   * Draws the colour well, the button that clears it, and the popup with the swatches or the custom
   * picker.
   */
  protected override render() {
    const color = normalizedColor(this.text);
    const inherited = this.text ? undefined : normalizedColor(this.inherited);
    const title = this.text || (inherited ? `Inherited: ${inherited}` : 'Inherited');
    return html`<button
        ${ref(this.#well)}
        type="button"
        class="dd-well"
        aria-haspopup="dialog"
        ${cssValues({ '--swatch': color ?? inherited ?? 'transparent' })}
        title=${title}
        aria-label="${this.getAttribute('aria-label') ?? 'Colour'}: ${title}"
        @click=${() => this.#popup.value?.togglePopover()}
      ></button
      ><span class="dd-inherited" ?hidden=${!!this.text} aria-hidden="true"
        >${inherited ?? 'Inherited'}</span
      ><button
        type="button"
        class="dd-clear"
        title="Use the inherited colour"
        aria-label="Use the inherited colour"
        ?hidden=${!this.text}
        @click=${() => this.commit('')}
      >
        ×
      </button>
      <div
        ${ref(this.#popup)}
        class="dd-swatches"
        popover
        role="dialog"
        aria-label="Colours"
        @toggle=${this.#opened}
        @keydown=${this.#arrow}
        @input=${this.quiet}
        @change=${this.quiet}
      >
        ${this.custom ? this.#customPicker(this.custom) : this.#swatches(color)}
      </div>`;
  }

  /** The preset swatches, with Custom… and Inherited under them. */
  #swatches(color: string | undefined) {
    return html`${COLOR_SWATCHES.map(
      (row) =>
        html`<div class="dd-swatch-row" role="presentation">
            ${row.map(
              (s) =>
                html`<button
                  type="button"
                  class="dd-swatch"
                  ${cssValues({ '--swatch': s.color })}
                  title="${s.name}  ${s.color}"
                  aria-label=${s.name}
                  aria-pressed=${String(s.color === color)}
                  @click=${() => this.#pick(s.color)}
                ></button>`,
            )}
          </div>`,
    )}
      <div class="dd-swatch-actions">
        <button type="button" class="dd-custom" @click=${this.#custom}>Custom…</button
        ><button
          type="button"
          class="dd-default"
          ?disabled=${!this.text}
          @click=${() => this.#pick('')}
        >
          Inherited
        </button>
      </div>`;
  }

  /** The custom picker: the square, the hue slider, the hex or name field, and Back and Use. */
  #customPicker(c: Hsv) {
    const hex = hsvToHex(c);
    const written = this.#named?.at === c ? this.#named.name : hex;
    const s = Math.round(c.s * 100);
    const v = Math.round(c.v * 100);
    return html`<div class="dd-custom-picker">
      <div
        ${ref(this.#square)}
        class="dd-sv"
        role="slider"
        tabindex="0"
        aria-label="Saturation and brightness"
        aria-valuetext="Saturation ${s}%, brightness ${v}%"
        ${cssValues({ '--hue': `hsl(${Math.round(c.h)} 100% 50%)` })}
        @pointerdown=${this.#pressSquare}
        @pointermove=${this.#dragSquare}
        @keydown=${this.#keySquare}
      >
        <span
          class="dd-sv-thumb"
          ${cssValues({ left: `${c.s * 100}%`, top: `${(1 - c.v) * 100}%`, '--swatch': hex })}
        ></span>
      </div>
      <input
        class="dd-hue"
        type="range"
        min="0"
        max="359"
        aria-label="Hue"
        .value=${live(String(Math.round(c.h)))}
        @input=${(e: Event) => {
          this.custom = { ...c, h: Number((e.target as HTMLInputElement).value) };
        }}
      />
      <div class="dd-custom-row">
        <span class="dd-preview" ${cssValues({ '--swatch': hex })}></span>
        <input
          class="dd-hex"
          type="text"
          spellcheck="false"
          aria-label="Hex colour or colour name"
          .value=${live(this.shown('.dd-hex', written))}
          @change=${this.#typedHex}
          @keydown=${(e: KeyboardEvent) => {
            if (e.key !== 'Enter') {
              return;
            }
            e.preventDefault();
            this.#typedHex(e);
            this.#use();
          }}
        />
      </div>
      <div class="dd-swatch-actions">
        <button type="button" class="dd-back" @click=${this.#back}>Back</button
        ><button type="button" class="dd-use" @click=${this.#use}>Use</button>
      </div>
    </div>`;
  }

  /** Takes a colour from the popup and closes it. */
  #pick(color: string): void {
    this.#popup.value?.hidePopover();
    this.commit(color);
    this.#well.value?.focus();
  }

  /** Custom…: shows the custom picker in the pop-up, at the colour (or the inherited one). */
  async #custom(): Promise<void> {
    const popup = this.#popup.value!;
    popup.style.width = `${popup.offsetWidth}px`;
    const from = normalizedColor(this.text) ?? normalizedColor(this.inherited) ?? '#ffffff';
    this.custom = hexToHsv(from);
    const name = this.text.trim();
    this.#named = namedColor(name) ? { name, at: this.custom } : undefined;
    await this.updateComplete;
    this.#place();
    this.#square.value?.focus();
  }

  /** Back: the swatches again, without writing. */
  async #back(): Promise<void> {
    this.custom = undefined;
    this.#named = undefined;
    this.#popup.value?.style.removeProperty('width');
    await this.updateComplete;
    this.#place();
    this.#popup.value?.querySelector<HTMLElement>('.dd-custom')?.focus();
  }

  /** Use (or Enter in the hex field): writes the custom colour and closes the pop-up. */
  #use(): void {
    if (this.custom) {
      this.#pick(this.#named?.at === this.custom ? this.#named.name : hsvToHex(this.custom));
    }
  }

  /**
   * A hex colour (`#` optional) or a web colour name typed in the custom picker; anything else
   * shows the picker's colour again.
   */
  #typedHex(e: Event): void {
    const typed = (e.target as HTMLInputElement).value.trim();
    const named = namedColor(typed);
    const color = named ?? normalizedColor(typed.replace(/^(?!#)/, '#'));
    if (named) {
      this.custom = hexToHsv(named);
      this.#named = { name: typed.toLowerCase(), at: this.custom };
    } else if (color) {
      this.custom = hexToHsv(color);
    } else {
      this.requestUpdate();
    }
  }

  /** Sets saturation and brightness from a point in the square, in the window's pixels. */
  #pointAt(x: number, y: number): void {
    const box = this.#square.value!.getBoundingClientRect();
    if (!this.custom || box.width <= 0 || box.height <= 0) {
      return;
    }
    const clamp = (n: number) => Math.max(0, Math.min(1, n));
    this.custom = {
      h: this.custom.h,
      s: clamp((x - box.left) / box.width),
      v: 1 - clamp((y - box.top) / box.height),
    };
  }

  /** Starts a drag in the square of the custom picker, at the colour pressed. */
  #pressSquare(e: PointerEvent): void {
    if (e.button !== 0) {
      return;
    }
    (e.currentTarget as HTMLElement).setPointerCapture?.(e.pointerId);
    (e.currentTarget as HTMLElement).focus();
    this.#pointAt(e.clientX, e.clientY);
  }

  /** Goes on with that drag. */
  #dragSquare(e: PointerEvent): void {
    if ((e.currentTarget as HTMLElement).hasPointerCapture?.(e.pointerId)) {
      this.#pointAt(e.clientX, e.clientY);
    }
  }

  /** Arrow keys in the square: left and right for saturation, up and down for brightness. */
  #keySquare(e: KeyboardEvent): void {
    const step = { ArrowLeft: [-1, 0], ArrowRight: [1, 0], ArrowUp: [0, 1], ArrowDown: [0, -1] }[
      e.key
    ];
    if (!step || !this.custom) {
      if (e.key === 'Enter') {
        this.#use();
      }
      return;
    }
    e.preventDefault();
    e.stopPropagation();
    const by = e.shiftKey ? 0.1 : 0.01;
    // In whole percents, so that steps add up without rounding errors.
    const clamp = (n: number) => Math.max(0, Math.min(1, Math.round(n * 100) / 100));
    this.custom = {
      h: this.custom.h,
      s: clamp(this.custom.s + step[0]! * by),
      v: clamp(this.custom.v + step[1]! * by),
    };
  }

  /** Opens the swatches under the colour button, or above it when there is no room below. */
  #opened(e: ToggleEvent): void {
    if (e.newState !== 'open') {
      // Closed: it opens on the swatches again.
      this.custom = undefined;
      this.#named = undefined;
      this.#popup.value?.style.removeProperty('width');
      return;
    }
    this.#place();
    const popup = this.#popup.value!;
    const current = popup.querySelector<HTMLElement>('[aria-pressed="true"]');
    (current ?? popup.querySelector<HTMLElement>('.dd-swatch'))?.focus();
  }

  /** Places the pop-up under the colour button, or above it when there is no room below. */
  #place(): void {
    const popup = this.#popup.value!;
    const at = this.#well.value!.getBoundingClientRect();
    const width = popup.offsetWidth;
    const height = popup.offsetHeight;
    const left = Math.max(4, Math.min(at.left, window.innerWidth - width - 4));
    const below = at.bottom + 4;
    const top = below + height <= window.innerHeight - 4 ? below : Math.max(4, at.top - height - 4);
    popup.style.left = `${left}px`;
    popup.style.top = `${top}px`;
  }

  /** Arrow keys move between swatches, row by row. */
  #arrow(e: KeyboardEvent): void {
    const step = { ArrowLeft: [0, -1], ArrowRight: [0, 1], ArrowUp: [-1, 0], ArrowDown: [1, 0] }[
      e.key
    ];
    const from = (e.target as HTMLElement).closest<HTMLElement>('.dd-swatch');
    if (!step || !from) {
      return;
    }
    e.preventDefault();
    const rows = [...this.#popup.value!.querySelectorAll('.dd-swatch-row')].map((r) => [
      ...r.querySelectorAll<HTMLElement>('.dd-swatch'),
    ]);
    const row = rows.findIndex((r) => r.includes(from));
    const col = rows[row]!.indexOf(from);
    const r = Math.max(0, Math.min(rows.length - 1, row + step[0]!));
    const c = Math.max(0, Math.min(rows[r]!.length - 1, col + step[1]!));
    rows[r]![c]!.focus();
  }
}

// ── Style editor ─────────────────────────────────────────────────────────────────────────────

const FONT_STYLES = [
  { bit: 1, name: 'Bold', icon: html`<b>B</b>` },
  { bit: 2, name: 'Italic', icon: html`<i>I</i>` },
  { bit: 4, name: 'Underline', icon: html`<u>U</u>` },
] as const;

/** A pop-up's options, the entries of a group (`Crow's foot`) under its heading. */
function groupedOptions(
  choices: readonly { value: string; label: string; group: string }[],
  value: string,
): TemplateResult[] {
  const groups: { group: string; choices: (typeof choices)[number][] }[] = [];
  for (const c of choices) {
    const last = groups.at(-1);
    if (last && last.group === c.group) {
      last.choices.push(c);
    } else {
      groups.push({ group: c.group, choices: [c] });
    }
  }
  const options = (cs: readonly (typeof choices)[number][]) =>
    cs.map(
      (c) => html`<option value=${c.value} ?selected=${c.value === value}>${c.label}</option>`,
    );
  return groups.map((g) =>
    g.group
      ? html`<optgroup label=${g.group}>${options(g.choices)}</optgroup>`
      : html`${options(g.choices)}`,
  );
}

/** How wide a number field's spin buttons are, at its right end (CSS pixels, with some slack). */
const SPIN_BUTTONS = 20;

/**
 * `<dd-style-editor target="elements|relationships|note|text|box|legend|arrow">`: a look (`k=v;…`
 * as text) as a control per key the renderer knows (colour wells, number fields, check boxes,
 * pop-ups, bold, italic and underline) and an Other field for the keys it has no control for (a
 * decoration has none of those). Every control writes one key and leaves the rest of the text as
 * it was.
 */
export class StyleEditor extends LitFieldControl {
  static override properties: PropertyDeclarations = {
    target: {},
    portKeys: { state: true },
    bodyKeys: { state: true },
    origins: { attribute: false },
    inherited: { attribute: false },
  };

  /** What the style is for, as the attribute says (`styleTarget`). */
  declare target: string;
  declare origins: Record<string, string> | undefined;
  resetValue: ((key: string) => string | undefined) | undefined;
  /**
   * What is drawn for unset keys, by key: colours (`fill`, `stroke`, `fontColor`) and sizes
   * (`strokeWidth`, `fontSize`). A size is an empty number field's hint, and its arrows step from it.
   */
  declare inherited: Readonly<Record<string, string>>;
  /** Whether the keys only a port has (`side`) are shown, with their section. */
  declare private portKeys: boolean;
  /** Whether the keys only an element drawn with a body has (`bodyFill`) are shown. */
  declare private bodyKeys: boolean;

  constructor() {
    super();
    this.target = 'elements';
    this.portKeys = true;
    this.bodyKeys = true;
    this.inherited = {};
  }

  /** What the style is for: elements, relationships, or a kind of decoration. */
  get #target(): StyleTarget {
    return styleTarget(this.target);
  }

  override connectedCallback(): void {
    super.connectedCallback();
    this.classList.add('dd-style-editor');
  }

  /** Shows or hides the keys only a port has (`side`), with their section. */
  showPortKeys(shown: boolean): void {
    this.portKeys = shown;
  }

  /** Shows or hides the keys only an element drawn with a body has (`bodyFill`). */
  showBodyKeys(shown: boolean): void {
    this.bodyKeys = shown;
  }

  /** Sets one key as its control would; an empty value puts the control back to its default. */
  setKey(key: string, value: string): boolean {
    if (key === 'other') {
      this.commit(withOtherStyle(this.text, this.#target, value));
      return true;
    }
    if (!styleKeys(this.#target).some((k) => k.key === key)) {
      return false;
    }
    this.#set(key, value);
    return true;
  }

  /**
   * Draws a row for each key of the style, by section, leaving out a marker's fill where the marker
   * can't be filled. Elements and relationships also get a field for the keys without a control.
   */
  protected override render() {
    const rows: unknown[] = [];
    let section = '';
    for (const k of styleKeys(this.#target)) {
      const marker =
        k.key === 'startFill' ? 'startArrow' : k.key === 'endFill' ? 'endArrow' : undefined;
      const shape = marker ? styleValue(this.text, marker) : undefined;
      const own = styleControlValue(this.text, k);
      // An existing fill override must remain accessible for reset, even on an open marker.
      if (marker && !own && (!shape || ['none', 'open', 'openAsync', 'async'].includes(shape))) {
        continue;
      }
      const hidden = (k.portOnly && !this.portKeys) || (k.bodyOnly && !this.bodyKeys);
      if (k.section !== section) {
        section = k.section;
        rows.push(
          html`<div class="dd-section" ?data-port-only=${k.portOnly} ?hidden=${hidden}>
            ${section}
          </div>`,
        );
      }
      rows.push(
        html`<span
          class="dd-key"
          title="In the text: ${k.dsl ?? k.key}"
          ?data-port-only=${k.portOnly}
          ?data-body-only=${k.bodyOnly}
          ?hidden=${hidden}
          >${k.label}${this.#target !== 'relationships' ? html`<small>${own ? 'Override' : (this.origins?.[k.key] ?? this.origins?.default ?? 'Inherited')}</small>` : nothing}</span
        >`,
      );
      if (this.#target !== 'relationships') {
        rows.push(
          html`<div
            class="style-value"
            ?data-body-only=${k.bodyOnly}
            ?data-port-only=${k.portOnly}
            ?hidden=${hidden}
          >
            ${this.#control(k)}
            <button
              type="button"
              title=${own ? 'Reset to inherited value' : 'Override ' + k.label}
              @pointerenter=${(e: Event) => {
                if (!own) {
                  return;
                }
                const reset = this.resetValue?.(k.key);
                (e.currentTarget as HTMLButtonElement).title = reset
                  ? 'Reset to ' + reset
                  : 'Reset to inherited value';
              }}
              @click=${(e: Event) => {
                if (own) {
                  this.setKey(k.key, '');
                } else {
                  const control = (
                    e.currentTarget as HTMLElement
                  ).parentElement?.querySelector<HTMLElement>('input,select,button');
                  control?.focus();
                  if (control instanceof HTMLSelectElement && control.showPicker) {
                    control.showPicker();
                  } else if (control?.matches('button,input[type=checkbox]')) {
                    control.click();
                  }
                }
              }}
            >
              ${own ? '↶' : '+'}
            </button>
          </div>`,
        );
        continue;
      }
      rows.push(
        k.portOnly || k.bodyOnly
          ? html`<span
              ?data-port-only=${k.portOnly}
              ?data-body-only=${k.bodyOnly}
              class="dd-keyed-control"
              ?hidden=${hidden}
              >${this.#control(k)}</span
            >`
          : this.#control(k),
      );
    }
    return html`<div
        class="dd-style-grid"
        @input=${this.quiet}
        @change=${this.#changed}
        @keydown=${this.#keydown}
      >
        ${rows}
        ${
          this.#target === 'elements' || this.#target === 'relationships'
            ? html`<span class="dd-key">Other</span
                ><input
                  data-key=""
                  class="dd-other"
                  spellcheck="false"
                  placeholder="shadow=1;whiteSpace=wrap"
                  .value=${live(this.shown('.dd-other', otherStyle(this.text, this.#target)))}
                />`
            : nothing
        }
      </div>
      <button
        type="button"
        class="dd-clear-style"
        ?disabled=${!this.text}
        @click=${() => this.commit('')}
      >
        Clear style
      </button>`;
  }

  /**
   * The control of one key: a colour well, a number, a checkbox, a list, or toggles for a font
   * style.
   */
  #control(k: StyleKey) {
    const value = styleControlValue(this.text, k) ?? '';
    switch (k.control) {
      case 'color':
        return html`<dd-color
          data-key=${k.key}
          aria-label=${k.label}
          .inherited=${this.inherited[k.key] ?? ''}
          .value=${value}
        ></dd-color>`;
      case 'number':
        return html`<input
          type="number"
          data-key=${k.key}
          min=${k.min ?? nothing}
          max=${k.max ?? nothing}
          step=${k.step ?? nothing}
          placeholder=${this.inherited[k.key] ?? k.fallback ?? ''}
          .value=${live(this.shown(`[data-key="${k.key}"]`, value))}
          @keydown=${this.#fromHint}
          @pointerdown=${this.#fromHint}
        />`;
      case 'flag':
        return html`<input
          type="checkbox"
          data-key=${k.key}
          .checked=${live((value || k.fallback) === '1')}
        />`;
      case 'choice': {
        // A value the pop-up does not list is shown as an extra entry, so it is not lost.
        const extra = value && !k.choices?.some((c) => c.value === value);
        return html`<select data-key=${k.key}>
          ${groupedOptions(k.choices ?? [], value)}
          ${extra ? html`<option value=${value} selected>${value}</option>` : nothing}
        </select>`;
      }
      case 'fontStyle': {
        const bits = fontStyleBits(value);
        return html`<span class="dd-toggles" data-key=${k.key}
          >${FONT_STYLES.filter((f) => ((k.bits ?? 7) & f.bit) !== 0).map(
            (f) =>
              html`<button
                type="button"
                aria-pressed=${String((bits & f.bit) !== 0)}
                title=${f.name}
                aria-label=${f.name}
                @click=${() =>
                  this.#set(
                    k.key,
                    String(fontStyleBits(styleControlValue(this.text, k) ?? '') ^ f.bit),
                  )}
              >
                ${f.icon}
              </button>`,
          )}</span
        >`;
      }
    }
  }

  /** Writes one key into the style. */
  #set(key: string, value: string): void {
    const spec = styleKeys(this.#target).find((k) => k.key === key)!;
    this.commit(withStyleSetting(this.text, spec, value));
  }

  /** Writes what a control was changed to. */
  #changed(e: Event): void {
    e.stopPropagation();
    if (this.reverting) {
      return;
    }
    const control = e.target as HTMLElement;
    const key = control.dataset.key;
    if (key === undefined) {
      return;
    }
    if (key === '') {
      this.commit(withOtherStyle(this.text, this.#target, (control as HTMLInputElement).value));
    } else if (control instanceof HTMLInputElement && control.type === 'checkbox') {
      this.#set(key, control.checked ? '1' : '0');
    } else {
      this.#set(key, (control as HTMLInputElement).value.trim());
    }
    // A value the control cannot keep (a number out of range) shows what was written.
    this.requestUpdate();
  }

  /**
   * An empty number field's arrows (the keys or the spin buttons) step from its hint, the size
   * drawn, not from its minimum: Size's up arrow makes the text bigger.
   */
  #fromHint = (e: Event): void => {
    const input = e.target as HTMLInputElement;
    if (input.value !== '' || !input.placeholder) {
      return;
    }
    if (e instanceof KeyboardEvent && e.key !== 'ArrowUp' && e.key !== 'ArrowDown') {
      return;
    }
    // A click to type in the field leaves it empty; only the spin buttons, at its right end, step.
    if (e instanceof PointerEvent && e.offsetX < input.clientWidth - SPIN_BUTTONS) {
      return;
    }
    input.value = input.placeholder;
  };

  /** Escape puts back what a field had. */
  #keydown(e: KeyboardEvent): void {
    if (e.key !== 'Escape' || !(e.target instanceof HTMLInputElement)) {
      return;
    }
    e.stopPropagation();
    this.revert(e.target);
  }
}

// ── Theme and styles panel ───────────────────────────────────────────────────────────────────

let lists = 0;

/** A style block as the list shows it, and whether its style editor is open. */
interface Block {
  selector: string;
  style: string;
  open: boolean;
  /** Added and not written until it has a key (BlockRow.fresh). */
  fresh?: boolean;
}

/**
 * `<dd-style-blocks>`: the Style blocks field (`selector: k=v;…` per line) as a list of blocks,
 * each a selector picker, a remove button and, when opened, the visual style editor. Set
 * `selectors` to what the selector pickers suggest.
 */
export class StyleBlocksControl extends LitFieldControl {
  static override properties: PropertyDeclarations = {
    selectors: { attribute: false },
    blocks: { state: true },
  };

  /** What the selector pickers suggest (field-editors.ts selectorChoices). */
  declare selectors: readonly string[];
  /** The blocks shown: the value's, plus a block just added and still without a selector or a key. */
  declare private blocks: Block[];
  readonly #list = `dd-selectors-${++lists}`;

  constructor() {
    super();
    this.selectors = [];
    this.blocks = [];
  }

  /** The style blocks as text, one for each line. */
  override get value(): string {
    return super.value;
  }

  /**
   * A new value replaces the blocks, keeping which are open, unless a selector is being typed in
   * or the blocks already say it: so a block just added stays, until it gets a selector and a key,
   * while the value is the field's own (dd::host::keeps_unwritten), and text from elsewhere (an
   * undo, an edit in the text) replaces it.
   */
  override set value(value: string) {
    super.value = value;
    if (typingIn(this) || value === this.#text()) {
      return;
    }
    const rows = blockRows(value);
    this.blocks = rows.map((r, i) => ({ ...r, open: this.blocks[i]?.open ?? false }));
  }

  override connectedCallback(): void {
    super.connectedCallback();
    this.classList.add('dd-blocks');
  }

  /**
   * Draws each block, with its style editor when it is open and its keys when it is closed, and the
   * button that adds one.
   */
  protected override render() {
    return html`<datalist id=${this.#list}>
        ${this.selectors.map((s) => html`<option value=${s}></option>`)}
      </datalist>
      <div class="dd-block-list" @input=${this.quiet}>
        ${repeat(
          this.blocks,
          (b) => b,
          (b) =>
            html`<div class="dd-block">
              <div class="dd-block-head">
                <button
                  type="button"
                  class="dd-toggle"
                  aria-expanded=${String(b.open)}
                  title="Edit this block's keys"
                  aria-label="Edit this block's keys"
                  @click=${() => {
                    b.open = !b.open;
                    this.requestUpdate();
                  }}
                >
                  ${b.open ? '▾' : '▸'}</button
                ><input
                  class="dd-selector"
                  list=${this.#list}
                  .value=${live(b.selector)}
                  spellcheck="false"
                  placeholder='container, tag "external", relationship'
                  aria-label="Selector"
                  @change=${(e: Event) => this.#selector(e, b)}
                  @keydown=${(e: KeyboardEvent) => this.#keydown(e, b)}
                /><button
                  type="button"
                  class="dd-remove"
                  title="Remove this style block"
                  aria-label="Remove this style block"
                  @click=${() => this.#remove(b)}
                >
                  −
                </button>
              </div>
              ${
                b.open
                  ? html`<dd-style-editor
                      target=${selectorTarget(b.selector)}
                      .value=${b.style}
                      @change=${(e: Event) => this.#style(e, b)}
                    ></dd-style-editor>`
                  : html`<code class="dd-block-summary">${b.style || 'no keys yet'}</code>`
              }
            </div>`,
        )}
      </div>
      <button type="button" class="dd-add-block" @click=${this.#add}>Add style block</button>`;
  }

  /** The field's text as the blocks say it. */
  #text(): string {
    return blockText(
      this.blocks.map(
        (b): BlockRow => ({
          selector: b.selector,
          style: b.style,
          ...(b.fresh && { fresh: true }),
        }),
      ),
    );
  }

  /** Writes the blocks as the field's text. */
  #write(): void {
    const text = this.#text();
    // A block once written is no longer fresh: emptying its keys leaves it, as one read from the
    // text (dd::host::write_blocks).
    for (const b of this.blocks) {
      if (blockWritten(b)) {
        b.fresh = false;
      }
    }
    this.commit(text);
  }

  /** Changes what a block applies to. */
  #selector(e: Event, block: Block): void {
    e.stopPropagation();
    const selector = (e.target as HTMLInputElement).value.trim();
    if (selector === block.selector) {
      return;
    }
    block.selector = selector;
    this.requestUpdate();
    this.#write();
  }

  /** Changes the style of a block. */
  #style(e: Event, block: Block): void {
    if (e.target !== e.currentTarget) {
      return;
    }
    e.stopPropagation();
    block.style = (e.target as StyleEditor).value;
    this.requestUpdate();
    this.#write();
  }

  /** The keys of a selector: Enter applies it, and Escape puts back what it was. */
  #keydown(e: KeyboardEvent, block: Block): void {
    const input = e.target as HTMLInputElement;
    if (e.key === 'Enter') {
      e.preventDefault();
      e.stopPropagation();
      input.blur();
    } else if (e.key === 'Escape') {
      e.stopPropagation();
      input.value = block.selector;
      input.blur();
    }
  }

  /** Adds an empty block, open, with the focus in its selector. */
  async #add(): Promise<void> {
    this.blocks = [...this.blocks, { selector: '', style: '', open: true, fresh: true }];
    await this.updateComplete;
    this.querySelector<HTMLInputElement>('.dd-block:last-child .dd-selector')?.focus();
  }

  /** Removes a block. */
  #remove(block: Block): void {
    this.blocks = this.blocks.filter((b) => b !== block);
    this.#write();
  }
}

/** The keys a declared theme takes besides its base and rules (dd::theme_keys). */
export const THEME_KEYS: readonly string[] = [
  'background',
  'fontFamily',
  'fontSize',
  'smallFontSize',
  'boundary',
  'boundaryText',
  'surface',
  'dividerFill',
  'labelText',
];

/** What the theme keys are called in the panel (their DSL keys are the tooltips). */
export const THEME_KEY_LABELS: Readonly<Record<string, string>> = {
  background: 'Background',
  fontFamily: 'Font family',
  fontSize: 'Text size',
  smallFontSize: 'Small text size',
  boundary: 'Boundary',
  boundaryText: 'Boundary text',
  surface: 'Surface',
  dividerFill: 'Divider fill',
  labelText: 'Label text',
};

/**
 * `<dd-theme-keys>`: a declared theme's keys (`key=value` per line), a colour well per colour key
 * and a text field for the font keys. Keys without a control are kept.
 */
export class ThemeKeysControl extends LitFieldControl {
  override connectedCallback(): void {
    super.connectedCallback();
    this.classList.add('dd-theme-keys');
  }

  /** Draws a control for each key of the theme. */
  protected override render() {
    const rows = propertyRows(this.text);
    const valueFor = (k: string) => rows.find(([key]) => key === k)?.[1] ?? '';
    return html`<div
      class="dd-style-grid"
      @input=${this.quiet}
      @change=${this.#changed}
      @keydown=${this.#keydown}
    >
      ${THEME_KEYS.map(
        (k) =>
          html`<span class="dd-key" title="In the text: ${k}">${THEME_KEY_LABELS[k] ?? k}</span>${
            isColorKey(k)
              ? html`<dd-color
                    data-key=${k}
                    aria-label=${THEME_KEY_LABELS[k] ?? k}
                    .value=${valueFor(k)}
                  ></dd-color>`
              : html`<input
                    data-key=${k}
                    aria-label=${THEME_KEY_LABELS[k] ?? k}
                    placeholder="Inherited"
                    spellcheck="false"
                    .value=${live(this.shown(`[data-key="${k}"]`, valueFor(k)))}
                  />`
          }`,
      )}
    </div>`;
  }

  /** Writes the key that was changed; an empty one is removed. */
  #changed(e: Event): void {
    e.stopPropagation();
    if (this.reverting) {
      return;
    }
    const control = e.target as HTMLElement & { value: string };
    const key = control.dataset.key;
    if (!key) {
      return;
    }
    const rows = propertyRows(this.text) as [string, string][];
    const value = control.value.trim();
    const at = rows.findIndex(([k]) => k === key);
    if (!value) {
      if (at >= 0) {
        rows.splice(at, 1);
      }
    } else if (at >= 0) {
      rows[at] = [key, value];
    } else {
      rows.push([key, value]);
    }
    this.commit(propertyText(rows));
  }

  /** The keys of a field: Enter applies it, and Escape puts back what it had. */
  #keydown(e: KeyboardEvent): void {
    if (!(e.target instanceof HTMLInputElement)) {
      return;
    }
    if (e.key === 'Enter') {
      e.preventDefault();
      e.stopPropagation();
      e.target.blur();
    } else if (e.key === 'Escape') {
      e.stopPropagation();
      this.revert(e.target);
    }
  }
}

customElements.define('dd-color', ColorControl);
customElements.define('dd-style-editor', StyleEditor);
customElements.define('dd-style-blocks', StyleBlocksControl);
customElements.define('dd-theme-keys', ThemeKeysControl);
