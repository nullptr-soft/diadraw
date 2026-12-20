import { html, nothing, svg } from 'lit';
import type { PropertyDeclarations, TemplateResult } from 'lit';
import { createRef, ref } from 'lit/directives/ref.js';
import { live } from 'lit/directives/live.js';
import { repeat } from 'lit/directives/repeat.js';
import { styleMap } from 'lit/directives/style-map.js';
import type { Arrow } from './relationship-fields';
import type { BlockRow, StyleKey, StyleTarget } from './field-editors';
import { COLOR_SWATCHES } from './swatches';
import {
  blockRows,
  blockText,
  blockWritten,
  isColorKey,
  selectorTarget,
  fontStyleBits,
  normalizedColor,
  otherStyle,
  propertyRows,
  propertyText,
  styleKeys,
  styleControlValue,
  styleValue,
  withOtherStyle,
  withStyleSetting,
} from './field-editors';
import { LitFieldControl, typingIn } from './lit-field';

// The inspector's and the style panel's controls for fields that are more than a line of text,
// written with Lit (lit-field.ts). Each is an element with a text `value` (the field as the panel
// reads and writes it) that fires a bubbling `change` when the person changes it, so the panels
// treat it like an <input>. Setting `value` never fires. The Tags and Properties controls are in
// tags-control.ts and properties-control.ts.

export { typingIn } from './lit-field';

// ── Colour ───────────────────────────────────────────────────────────────────────────────────

/**
 * `<dd-color>`: a colour button with a button that clears it. The colour button opens the preset
 * swatches (swatches.ts), with Custom… for the browser's colour picker and Default. Its value is
 * `#rrggbb`, empty for the default (the button shows a diagonal line), or another value the
 * picker cannot show, kept as is.
 */
export class ColorControl extends LitFieldControl {
  static override properties: PropertyDeclarations = {
    inherited: { attribute: false },
  };

  /**
   * The colour drawn while this one is unset (the theme's, a style block's): shown in the well,
   * with the dashed outline that marks it as inherited. Empty when not known.
   */
  declare inherited: string;

  constructor() {
    super();
    this.inherited = '';
  }

  readonly #well = createRef<HTMLButtonElement>();
  readonly #picker = createRef<HTMLInputElement>();
  readonly #popup = createRef<HTMLElement>();

  override connectedCallback(): void {
    super.connectedCallback();
    this.classList.add('dd-color');
  }

  protected override willUpdate(): void {
    this.toggleAttribute('data-unset', !this.text);
  }

  protected override render() {
    const color = normalizedColor(this.text);
    const inherited = this.text ? undefined : normalizedColor(this.inherited);
    const title = this.text || (inherited ? `Inherited: ${inherited}` : 'Inherited');
    return html`<button
        ${ref(this.#well)}
        type="button"
        class="dd-well"
        aria-haspopup="dialog"
        style=${styleMap({ '--swatch': color ?? inherited ?? 'transparent' })}
        title=${title}
        aria-label="${this.getAttribute('aria-label') ?? 'Colour'}: ${title}"
        @click=${() => this.#popup.value?.togglePopover()}
      ></button
      ><span class="dd-inherited" ?hidden=${!!this.text} aria-hidden="true">Inherited</span
      ><button
        type="button"
        class="dd-clear"
        title="Use the inherited colour"
        aria-label="Use the inherited colour"
        ?hidden=${!this.text}
        @click=${() => this.commit('')}
      >
        ×</button
      ><input
        ${ref(this.#picker)}
        type="color"
        tabindex="-1"
        aria-hidden="true"
        @input=${this.quiet}
        @change=${this.#picked}
      />
      <div
        ${ref(this.#popup)}
        class="dd-swatches"
        popover
        role="dialog"
        aria-label="Colours"
        @toggle=${this.#opened}
        @keydown=${this.#arrow}
      >
        ${COLOR_SWATCHES.map(
          (row) =>
            html`<div class="dd-swatch-row" role="presentation">
              ${row.map(
                (s) =>
                  html`<button
                    type="button"
                    class="dd-swatch"
                    style=${styleMap({ '--swatch': s.color })}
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
        </div>
      </div>`;
  }

  #pick(color: string): void {
    this.#popup.value?.hidePopover();
    this.commit(color);
    this.#well.value?.focus();
  }

  #custom(): void {
    this.#popup.value?.hidePopover();
    const picker = this.#picker.value!;
    picker.value = normalizedColor(this.text) ?? '#ffffff';
    try {
      picker.showPicker();
    } catch {
      picker.click();
    }
  }

  #picked(e: Event): void {
    e.stopPropagation();
    this.commit((e.target as HTMLInputElement).value);
  }

  /** Opens the swatches under the colour button, or above it when there is no room below. */
  #opened(e: ToggleEvent): void {
    if (e.newState !== 'open') return;
    const popup = this.#popup.value!;
    const at = this.#well.value!.getBoundingClientRect();
    const width = popup.offsetWidth;
    const height = popup.offsetHeight;
    const left = Math.max(4, Math.min(at.left, window.innerWidth - width - 4));
    const below = at.bottom + 4;
    const top = below + height <= window.innerHeight - 4 ? below : Math.max(4, at.top - height - 4);
    popup.style.left = `${left}px`;
    popup.style.top = `${top}px`;
    const current = popup.querySelector<HTMLElement>('[aria-pressed="true"]');
    (current ?? popup.querySelector<HTMLElement>('.dd-swatch'))?.focus();
  }

  /** Arrow keys move between swatches, row by row. */
  #arrow(e: KeyboardEvent): void {
    const step = { ArrowLeft: [0, -1], ArrowRight: [0, 1], ArrowUp: [-1, 0], ArrowDown: [1, 0] }[
      e.key
    ];
    const from = (e.target as HTMLElement).closest<HTMLElement>('.dd-swatch');
    if (!step || !from) return;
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
    if (last && last.group === c.group) last.choices.push(c);
    else groups.push({ group: c.group, choices: [c] });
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

/**
 * `<dd-style-editor target="elements|relationships">`: an inline `style "k=v;…"` as a control
 * per key the renderer knows (colour wells, number fields, check boxes, pop-ups, bold, italic
 * and underline) and an Other field for the keys it has no control for. Every control writes one
 * key and leaves the rest of the text as it was.
 */
export class StyleEditor extends LitFieldControl {
  static override properties: PropertyDeclarations = {
    target: {},
    portKeys: { state: true },
    inherited: { attribute: false },
  };

  /** What the style is for, as the attribute says: `relationships`, or elements. */
  declare target: string;
  /** The colours drawn for unset colour keys, by key (`fill`, `stroke`, `fontColor`). */
  declare inherited: Readonly<Record<string, string>>;
  /** Whether the keys only a port has (`side`) are shown, with their section. */
  declare private portKeys: boolean;

  constructor() {
    super();
    this.target = 'elements';
    this.portKeys = true;
    this.inherited = {};
  }

  get #target(): StyleTarget {
    return this.target === 'relationships' ? 'relationships' : 'elements';
  }

  override connectedCallback(): void {
    super.connectedCallback();
    this.classList.add('dd-style-editor');
  }

  /** Shows or hides the keys only a port has (`side`), with their section. */
  showPortKeys(shown: boolean): void {
    this.portKeys = shown;
  }

  /** Sets one key as its control would; an empty value puts the control back to its default. */
  setKey(key: string, value: string): boolean {
    if (key === 'other') {
      this.commit(withOtherStyle(this.text, this.#target, value));
      return true;
    }
    if (!styleKeys(this.#target).some((k) => k.key === key)) return false;
    this.#set(key, value);
    return true;
  }

  protected override render() {
    const rows: unknown[] = [];
    let section = '';
    for (const k of styleKeys(this.#target)) {
      const hidden = k.portOnly && !this.portKeys;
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
          title="In the text: ${k.key}"
          ?data-port-only=${k.portOnly}
          ?hidden=${hidden}
          >${k.label}</span
        >`,
      );
      rows.push(
        k.portOnly
          ? html`<span data-port-only class="dd-port-control" ?hidden=${hidden}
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
        <span class="dd-key">Other</span
        ><input
          data-key=""
          class="dd-other"
          spellcheck="false"
          placeholder="shadow=1;whiteSpace=wrap"
          .value=${live(this.shown('.dd-other', otherStyle(this.text, this.#target)))}
        />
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
          placeholder=${k.fallback ?? ''}
          .value=${live(this.shown(`[data-key="${k.key}"]`, value))}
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
          >${FONT_STYLES.map(
            (f) =>
              html`<button
                type="button"
                aria-pressed=${String((bits & f.bit) !== 0)}
                title=${f.name}
                aria-label=${f.name}
                @click=${() =>
                  this.#set(
                    'fontStyle',
                    String(fontStyleBits(styleValue(this.text, 'fontStyle') ?? '') ^ f.bit),
                  )}
              >
                ${f.icon}
              </button>`,
          )}</span
        >`;
      }
    }
  }

  #set(key: string, value: string): void {
    const spec = styleKeys(this.#target).find((k) => k.key === key)!;
    this.commit(withStyleSetting(this.text, spec, value));
  }

  #changed(e: Event): void {
    e.stopPropagation();
    if (this.reverting) return;
    const control = e.target as HTMLElement;
    const key = control.dataset.key;
    if (key === undefined) return;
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

  #keydown(e: KeyboardEvent): void {
    if (e.key !== 'Escape' || !(e.target instanceof HTMLInputElement)) return;
    e.stopPropagation();
    this.revert(e.target);
  }
}

// ── Arrow ────────────────────────────────────────────────────────────────────────────────────

const ARROW_ICONS: Readonly<Record<Arrow, { title: string; svg: TemplateResult }>> = {
  '->': {
    title: 'One way',
    svg: svg`<line x1="3" y1="8" x2="27" y2="8"/><path d="M22 4 L28 8 L22 12"/>`,
  },
  '<->': {
    title: 'Both ends',
    svg: svg`<line x1="3" y1="8" x2="27" y2="8"/><path d="M8 4 L2 8 L8 12"/><path d="M22 4 L28 8 L22 12"/>`,
  },
};

/** `<dd-arrow>`: which way a relationship points, as two buttons that draw it. */
export class ArrowControl extends LitFieldControl {
  override connectedCallback(): void {
    super.connectedCallback();
    this.classList.add('dd-arrow');
    this.setAttribute('role', 'radiogroup');
  }

  protected override render() {
    return (Object.keys(ARROW_ICONS) as Arrow[]).map(
      (a) =>
        html`<button
          type="button"
          role="radio"
          title="${a}  ${ARROW_ICONS[a].title}"
          aria-label=${ARROW_ICONS[a].title}
          aria-checked=${String(a === this.text)}
          @click=${() => this.commit(a)}
        >
          <svg
            viewBox="0 0 30 16"
            width="30"
            height="16"
            fill="none"
            stroke="currentColor"
            stroke-width="1.5"
          >
            ${ARROW_ICONS[a].svg}
          </svg>
        </button>`,
    );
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
    if (typingIn(this) || value === this.#text()) return;
    const rows = blockRows(value);
    this.blocks = rows.map((r, i) => ({ ...r, open: this.blocks[i]?.open ?? false }));
  }

  override connectedCallback(): void {
    super.connectedCallback();
    this.classList.add('dd-blocks');
  }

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
      this.blocks.map((b): BlockRow => ({
        selector: b.selector,
        style: b.style,
        ...(b.fresh && { fresh: true }),
      })),
    );
  }

  #write(): void {
    const text = this.#text();
    // A block once written is no longer fresh: emptying its keys leaves it, as one read from the
    // text (dd::host::write_blocks).
    for (const b of this.blocks) if (blockWritten(b)) b.fresh = false;
    this.commit(text);
  }

  #selector(e: Event, block: Block): void {
    e.stopPropagation();
    const selector = (e.target as HTMLInputElement).value.trim();
    if (selector === block.selector) return;
    block.selector = selector;
    this.requestUpdate();
    this.#write();
  }

  #style(e: Event, block: Block): void {
    if (e.target !== e.currentTarget) return;
    e.stopPropagation();
    block.style = (e.target as StyleEditor).value;
    this.requestUpdate();
    this.#write();
  }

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

  async #add(): Promise<void> {
    this.blocks = [...this.blocks, { selector: '', style: '', open: true, fresh: true }];
    await this.updateComplete;
    this.querySelector<HTMLInputElement>('.dd-block:last-child .dd-selector')?.focus();
  }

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

  protected override render() {
    const rows = propertyRows(this.text);
    const valueOf = (k: string) => rows.find(([key]) => key === k)?.[1] ?? '';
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
                    .value=${valueOf(k)}
                  ></dd-color>`
                : html`<input
                    data-key=${k}
                    aria-label=${THEME_KEY_LABELS[k] ?? k}
                    placeholder="Inherited"
                    spellcheck="false"
                    .value=${live(this.shown(`[data-key="${k}"]`, valueOf(k)))}
                  />`
            }`,
      )}
    </div>`;
  }

  #changed(e: Event): void {
    e.stopPropagation();
    if (this.reverting) return;
    const control = e.target as HTMLElement & { value: string };
    const key = control.dataset.key;
    if (!key) return;
    const rows = propertyRows(this.text) as [string, string][];
    const value = control.value.trim();
    const at = rows.findIndex(([k]) => k === key);
    if (!value) {
      if (at >= 0) rows.splice(at, 1);
    } else if (at >= 0) {
      rows[at] = [key, value];
    } else {
      rows.push([key, value]);
    }
    this.commit(propertyText(rows));
  }

  #keydown(e: KeyboardEvent): void {
    if (!(e.target instanceof HTMLInputElement)) return;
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
customElements.define('dd-arrow', ArrowControl);
customElements.define('dd-style-blocks', StyleBlocksControl);
customElements.define('dd-theme-keys', ThemeKeysControl);
