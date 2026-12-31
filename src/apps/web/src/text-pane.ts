import { copyLineDown, deleteCharForward, selectAll } from '@codemirror/commands';
import { isolateHistory, redo, redoDepth, undo, undoDepth } from '@codemirror/commands';
import { HighlightStyle, syntaxHighlighting } from '@codemirror/language';
import { Compartment, EditorState, type Extension } from '@codemirror/state';
import { EditorView, keymap } from '@codemirror/view';
import { tags } from '@lezer/highlight';
import type { Diagnostic, FoldRange, FormatWrap, TextEdit } from '@diadraw/wasm';
import { basicSetup } from 'codemirror';
import {
  changeBetween,
  INDENT_SIZES,
  readIndentSize,
  readGroup,
  readWrap,
  WRAP_CHOICES,
  writeIndentSize,
  writeGroup,
  writeWrap,
} from './format-settings';
import {
  actionId,
  CHECK_NOTATION_ID,
  GROUP_STATEMENTS_ID,
  INDENT_SIZE_ID,
  TEXT_PANE_ID,
  WRAP_PROPERTIES_ID,
} from './automation-ids';
import { readCheckNotation, writeCheckNotation } from './check-settings';
import { completion, type CompletionDriver, showCompletions } from './completion';
import { diadraw, relint } from './language';
import {
  changedRanges,
  type Range,
  setFlash,
  setLinked,
  setRing,
  setWritten,
  sourceMarks,
} from './source-marks';
import { tabKey } from './tab-key';

/**
 * The selection, distinct from the other places its word appears: the selection (a declaration
 * the canvas picked, say) is a solid tint with the accent's outline, and the other occurrences
 * that CodeMirror marks only a faint tint without one.
 */
const MARKS: Extension = EditorView.theme({
  '&.cm-focused > .cm-scroller > .cm-selectionLayer .cm-selectionBackground, .cm-selectionBackground':
    { backgroundColor: 'color-mix(in srgb, var(--accent, #2563eb) 35%, transparent)' },
  '.cm-selectionMatch': {
    backgroundColor: 'color-mix(in srgb, var(--accent, #2563eb) 7%, transparent)',
    borderBottom: '1px dotted color-mix(in srgb, var(--accent, #2563eb) 45%, transparent)',
  },
  '.cm-selectionMatch-main': { backgroundColor: 'transparent', borderBottom: 'none' },
});

/**
 * Dark colours for the text pane, for hosts with a dark page (Confluence's dark theme). The
 * gutter and panels take the host's own colours (`--panel`, `--muted`, `--border`, `--fg`).
 */
const DARK: Extension = [
  EditorView.theme(
    {
      '&': { color: 'var(--fg, #e2e8f0)', backgroundColor: 'var(--bg, #1d2125)' },
      '.cm-content': { caretColor: 'var(--fg, #e2e8f0)' },
      '.cm-cursor, .cm-dropCursor': { borderLeftColor: 'var(--fg, #e2e8f0)' },
      '.cm-gutters': {
        backgroundColor: 'var(--panel, #2c333a)',
        color: 'var(--muted, #9fadbc)',
        borderRightColor: 'var(--border, #3d454d)',
      },
      '.cm-activeLine': { backgroundColor: '#ffffff0a' },
      '.cm-activeLineGutter': { backgroundColor: '#ffffff14' },
      '.cm-panels': { backgroundColor: 'var(--panel, #2c333a)', color: 'var(--fg, #e2e8f0)' },
      '.cm-tooltip': {
        backgroundColor: 'var(--panel, #2c333a)',
        color: 'var(--fg, #e2e8f0)',
        borderColor: 'var(--border, #3d454d)',
      },
      '.cm-tooltip-autocomplete ul li[aria-selected]': {
        backgroundColor: '#2f4a6d',
        color: '#fff',
      },
      '.cm-searchMatch': { backgroundColor: '#72a1ff40', outline: '1px solid #457dff' },
      '.cm-foldPlaceholder': { backgroundColor: 'transparent', color: 'var(--muted, #9fadbc)' },
    },
    { dark: true },
  ),
  syntaxHighlighting(
    HighlightStyle.define([
      { tag: tags.keyword, color: '#c792ea' },
      { tag: tags.typeName, color: '#7fd1b9' },
      { tag: tags.string, color: '#f2a272' },
      { tag: tags.number, color: '#b5cea8' },
      { tag: tags.comment, color: '#8c9aab', fontStyle: 'italic' },
      { tag: [tags.operator, tags.bracket], color: '#a9b7c6' },
      { tag: tags.variableName, color: 'var(--fg, #e2e8f0)' },
    ]),
  ),
];

/**
 * The pane's own styles: its heading with the settings menu, the editor filling the middle, the
 * status line under it, and the editor's context menu. The colours are the page's (`--fg`,
 * `--panel`…), which reach into the shadow root, with the light ones as fallbacks.
 * The current line's tint is translucent, because CodeMirror paints the selection behind the lines:
 * an opaque one hides what is selected in it.
 */
const PANE_CSS = `
  :host { display: flex; flex-direction: column; min-height: 0; overflow: hidden; position: relative; }
  .bar {
    display: flex; align-items: center; gap: 0.4rem; min-height: 2.6rem; box-sizing: border-box;
    padding: 0 0.5rem 0 0.9rem; border-bottom: 1px solid var(--border, #e2e8f0);
    background: var(--bg, #fff); color: var(--fg, #0f172a); user-select: none;
  }
  .bar h2 { flex: 1; margin: 0; font-size: 0.95rem; font-weight: 600; }
  .bar .more {
    display: grid; place-items: center; width: 2rem; height: 2rem; padding: 0; border: 1px solid transparent;
    border-radius: 6px; background: transparent; color: var(--fg, #0f172a); cursor: pointer;
  }
  .bar .more:hover, .bar .more[aria-expanded='true'] {
    background: color-mix(in srgb, var(--accent, #2563eb) 10%, var(--bg, #fff));
    border-color: color-mix(in srgb, var(--accent, #2563eb) 30%, var(--bg, #fff));
    color: var(--accent, #2563eb);
  }
  svg.icon { width: 18px; height: 18px; fill: none; stroke: currentColor; stroke-width: 1.5;
    stroke-linecap: round; stroke-linejoin: round; flex: none; }
  .menu {
    position: absolute; z-index: 20; display: flex; flex-direction: column; min-width: 15rem;
    padding: 0.3rem; background: var(--bg, #fff); border: 1px solid var(--border, #e2e8f0);
    border-radius: 8px; box-shadow: 0 8px 24px rgb(15 23 42 / 0.16); font-size: 0.875rem;
    color: var(--fg, #0f172a); user-select: none;
  }
  .menu[hidden] { display: none; }
  .menu button, .menu label {
    display: flex; align-items: center; gap: 0.5rem; width: 100%; box-sizing: border-box;
    padding: 0.35rem 0.6rem; border: none; border-radius: 5px; background: transparent;
    color: inherit; font: inherit; text-align: left; white-space: nowrap; cursor: pointer;
  }
  .menu button:hover:not(:disabled), .menu button:focus-visible, .menu label:hover {
    background: var(--panel, #f8fafc); outline: none;
  }
  .menu button:disabled { opacity: 0.45; cursor: default; }
  .menu .text { flex: 1; }
  .menu .key { margin-left: 1.5rem; color: var(--muted, #64748b); font-size: 0.8rem; }
  .menu .glyph { width: 1.1rem; text-align: center; font-family: ui-monospace, monospace; color: var(--muted, #64748b); }
  .menu select {
    font: inherit; font-size: 0.8rem; padding: 0.1rem 0.3rem; border: 1px solid var(--border, #e2e8f0);
    border-radius: 5px; background: var(--bg, #fff); color: var(--fg, #0f172a);
  }
  .menu hr { width: 100%; margin: 0.25rem 0; border: none; border-top: 1px solid var(--border, #e2e8f0); }
  .host { flex: 1; min-height: 0; }
  .cm-editor { height: 100%; font-size: 13px; }
  .status {
    display: flex; align-items: center; gap: 1rem; min-height: 1.6rem; padding: 0 0.9rem;
    border-top: 1px solid var(--border, #e2e8f0); background: var(--panel, #f8fafc);
    color: var(--muted, #64748b); font-size: 0.75rem; font-variant-numeric: tabular-nums; user-select: none;
  }
  .status .problems { margin-left: auto; border: none; background: transparent; padding: 0; font: inherit; color: inherit; cursor: default; }
  .bar {height:var(--bar-height,50px);flex:none;padding-inline:16px;}
  .bar h2 {font-size:13px;font-weight:600;}
  .status {height:38px;box-sizing:border-box; flex-direction:row-reverse; padding:0 16px; background:var(--bg,#fff);}
  .status .problems {margin:0 auto 0 0;color:var(--success,#087d68);}
  .status .problems::before {content:'✓ '; }
  .status .problems:enabled::before {content:'⚠ '; }
  .cm-editor .cm-scroller {line-height:1.75;font-family:Consolas,monospace;}
  .cm-editor .cm-gutters {background:var(--bg,#fff);border:none;color:var(--muted,#657492);}
  .cm-editor .cm-content {padding-top:12px;}
  .cm-editor .cm-lineNumbers .cm-gutterElement {min-width:32px;}
  .cm-editor .cm-foldGutter .cm-gutterElement {padding-inline:6px;}
  .cm-editor .cm-activeLine,.cm-editor .cm-activeLineGutter {background:color-mix(in srgb,var(--accent,#2563eb) 9%,transparent);}
  .status .problems[data-errors] { color: var(--error, #b91c1c); cursor: pointer; }
  .status .problems[data-warnings]:not([data-errors]) { color: var(--warning, #a16207); cursor: pointer; }
`;

/** The settings button's three dots and the context menu's pointer, on a 20 × 20 grid. */
const MORE_ICON =
  '<svg class="icon" viewBox="0 0 20 20" aria-hidden="true"><path d="M5 10h.01M10 10h.01M15 10h.01" stroke-width="2.5"/></svg>';

/** How the status line counts the problems: `No problems`, `1 error, 2 warnings`. */
export function problemsLabel(diagnostics: readonly Pick<Diagnostic, 'severity'>[]): string {
  const errors = diagnostics.filter((d) => d.severity === 'error').length;
  const warnings = diagnostics.filter((d) => d.severity === 'warning').length;
  const count = (n: number, what: string) => `${n} ${what}${n === 1 ? '' : 's'}`;
  if (!errors && !warnings) {
    return 'No problems';
  }
  return [errors && count(errors, 'error'), warnings && count(warnings, 'warning')]
    .filter(Boolean)
    .join(', ');
}

let paneSheet: CSSStyleSheet | undefined;

/**
 * Gives a pane's shadow root its styles as a constructed style sheet where the browser has them,
 * which a page's script policy allows without `'unsafe-inline'` (Confluence's frames), and as a
 * `<style>` element elsewhere. CodeMirror adds its own sheets the same way.
 */
function adoptPaneStyles(root: ShadowRoot): void {
  if ('adoptedStyleSheets' in root && typeof CSSStyleSheet.prototype.replaceSync === 'function') {
    if (!paneSheet) {
      paneSheet = new CSSStyleSheet();
      paneSheet.replaceSync(PANE_CSS);
    }
    root.adoptedStyleSheets = [...root.adoptedStyleSheets, paneSheet];
    return;
  }
  const style = document.createElement('style');
  style.textContent = PANE_CSS;
  root.prepend(style);
}

/**
 * `<dd-text>`: CodeMirror 6 with DiaDraw highlighting, and the core's diagnostics and fold ranges
 * (fold markers in the gutter for `model`, `view` and other blocks), and the core's completion
 * list as the native apps have it (completion.ts). The editor owns
 * the text: canvas edits arrive as transactions (`applyEdits`), so one undo history covers both
 * panes. Fires `dd-change` with `{ text }` whenever the text changes, then `dd-caret` with
 * `{ offset }` when the reader moved the cursor (typing does too, so a listener of `dd-caret` has
 * heard of the text it is in), and `dd-rename-element` with
 * `{ offset }` (the cursor) on F2, to rename the element named there, and `dd-reveal` with
 * `{ offset }` from the context menu's Reveal on Canvas. Its heading's menu formats the text (Format
 * Source, or ⇧⌥F) with the indentation, the Wrap choice and Group Statements it holds, which the
 * browser remembers, and turns the notation check on and off (Check notation, remembered too),
 * firing `dd-check-notation` with `{ on }`;
 * the status line under the text shows the cursor's line and column and counts the problems.
 */
export class TextPane extends HTMLElement {
  #view: EditorView | undefined;
  #flashTimer: ReturnType<typeof setTimeout> | undefined;
  #hoverFrame: number | undefined;
  #hoverAt: number | undefined;
  #hoverSent: number | undefined;
  /** Light (CodeMirror's own colours) or dark (`DARK`); see `dark`. */
  #colours = new Compartment();
  /** Tab's indentation level, the indent size Format uses. */
  #tab = new Compartment();
  #dark = false;

  /** Supplies diagnostics for the current text; set by the app before `load`. */
  diagnostics: (text: string) => readonly Diagnostic[] = () => [];

  /** Formats text (the core's formatSource); set by the app. */
  formatter:
    | ((
        text: string,
        options: { indentSize: number; wrap: FormatWrap; maxWidth: number; group: boolean },
      ) => string)
    | undefined;

  /** Supplies the foldable blocks of the current text; set by the app before `load`. */
  folds: (text: string) => readonly FoldRange[] = () => [];

  /** The open document's completion list (see completion.ts); set by the app. */
  completion: () => CompletionDriver | undefined = () => undefined;

  constructor() {
    super();
    const root = this.attachShadow({ mode: 'open' });
    root.innerHTML = `<div class="bar">
      <h2>&lt;/&gt; &nbsp;Source</h2>
      <button type="button" class="more" data-menu="source-settings" aria-haspopup="menu" aria-expanded="false" title="Formatting" aria-label="Source settings">${MORE_ICON}</button>
    </div>
    <div class="menu" role="menu" data-menu-for="source-settings" aria-label="Source settings" hidden>
      <button type="button" role="menuitem" data-action="format" id="${actionId('format')}" title="Format the text: indentation, spacing and blank lines"><span class="glyph">{}</span><span class="text">Format source</span><span class="key">⇧⌥F</span></button>
      <hr>
      <label title="Spaces per indentation level when formatting"><span class="glyph"></span><span class="text">Indentation</span><select data-role="indent" id="${INDENT_SIZE_ID}"></select></label>
      <label title="When formatting puts each property of an element or a line on a line of its own"><span class="glyph"></span><span class="text">Wrap properties</span><select data-role="wrap" id="${WRAP_PROPERTIES_ID}"></select></label>
      <label title="Whether formatting puts a model block's elements first, then its lines, then its scenarios"><span class="glyph"></span><span class="text">Group statements</span><input type="checkbox" data-role="group" id="${GROUP_STATEMENTS_ID}"></label>
      <hr>
      <label title="Warn about elements, lines and shapes that are not of the notation their view is drawn in, such as a UML class on a C4 view"><span class="glyph"></span><span class="text">Check notation</span><input type="checkbox" data-role="check-notation" id="${CHECK_NOTATION_ID}"></label>
    </div>
    <div class="menu context" role="menu" data-menu-for="source-context" aria-label="Source" hidden>
      <button type="button" role="menuitem" data-action="reveal"><span class="glyph">◎</span><span class="text">Reveal on canvas</span></button>
      <button type="button" role="menuitem" data-action="rename"><span class="glyph"></span><span class="text">Rename element…</span><span class="key">F2</span></button>
      <hr>
      <button type="button" role="menuitem" data-action="format"><span class="glyph">{}</span><span class="text">Format source</span><span class="key">⇧⌥F</span></button>
    </div>
    <div class="host"></div>
    <div class="status" role="status">
      <span class="position"></span>
      <button type="button" class="problems" title="Go to the first problem"></button>
    </div>`;
    adoptPaneStyles(root);
    const indent = root.querySelector<HTMLSelectElement>('[data-role="indent"]')!;
    const sizes: readonly number[] = INDENT_SIZES;
    const chosen = readIndentSize();
    indent.append(
      ...[...new Set([...sizes, chosen])]
        .sort((a, b) => a - b)
        .map((n) =>
          Object.assign(document.createElement('option'), {
            value: String(n),
            textContent: `${n} spaces`,
          }),
        ),
    );
    indent.value = String(chosen);
    indent.addEventListener('change', () => {
      writeIndentSize(Number(indent.value));
      this.#view?.dispatch({ effects: this.#tab.reconfigure(tabKey(this.indentSize)) });
    });
    const wrap = root.querySelector<HTMLSelectElement>('[data-role="wrap"]')!;
    wrap.append(
      ...WRAP_CHOICES.map((c) =>
        Object.assign(document.createElement('option'), { value: c.key, textContent: c.label }),
      ),
    );
    wrap.value = readWrap().key;
    wrap.addEventListener('change', () => writeWrap(this.#wrapChoice()));
    const check = root.querySelector<HTMLInputElement>('[data-role="check-notation"]')!;
    check.checked = readCheckNotation();
    check.addEventListener('change', () => {
      writeCheckNotation(check.checked);
      this.dispatchEvent(new CustomEvent('dd-check-notation', { detail: { on: check.checked } }));
    });
    const group = root.querySelector<HTMLInputElement>('[data-role="group"]')!;
    group.checked = readGroup();
    group.addEventListener('change', () => writeGroup(group.checked));
    this.#wireMenus(root);
    root.querySelector('.problems')!.addEventListener('click', () => this.#goToProblem());
  }

  // ── Menus ──

  /** The menu open in the pane, and where its pointer was (the context menu's offset). */
  #open: { menu: HTMLElement; anchor?: HTMLElement; offset?: number } | undefined;

  /** Closes the menu that is open. */
  #closeMenu(): void {
    if (!this.#open) {
      return;
    }
    this.#open.menu.hidden = true;
    this.#open.anchor?.setAttribute('aria-expanded', 'false');
    this.#open = undefined;
  }

  /** Opens `menu` at a point in the pane's own box, kept inside it. */
  #showMenu(
    menu: HTMLElement,
    at: { x: number; y: number },
    anchor?: HTMLElement,
    offset?: number,
  ): void {
    this.#closeMenu();
    menu.hidden = false;
    const width = menu.offsetWidth;
    const height = menu.offsetHeight;
    menu.style.left = `${Math.max(4, Math.min(at.x, this.clientWidth - width - 4))}px`;
    menu.style.top = `${Math.max(4, Math.min(at.y, this.clientHeight - height - 4))}px`;
    anchor?.setAttribute('aria-expanded', 'true');
    this.#open = { menu, ...(anchor && { anchor }), ...(offset !== undefined && { offset }) };
  }

  /**
   * Connects the pane's two menus: the settings behind the button, and the context menu of the
   * text.
   */
  #wireMenus(root: ShadowRoot): void {
    const settings = root.querySelector<HTMLElement>('[data-menu-for="source-settings"]')!;
    const context = root.querySelector<HTMLElement>('[data-menu-for="source-context"]')!;
    const more = root.querySelector<HTMLElement>('[data-menu="source-settings"]')!;
    more.addEventListener('click', () => {
      if (this.#open?.menu === settings) {
        return this.#closeMenu();
      }
      const host = this.getBoundingClientRect();
      const box = more.getBoundingClientRect();
      // Under the button, its right edge under the button's.
      settings.hidden = false;
      const x = box.right - host.left - settings.offsetWidth;
      this.#showMenu(settings, { x, y: box.bottom - host.top + 4 }, more);
    });
    root.addEventListener('click', (e) => {
      const action = (e.target as Element).closest<HTMLElement>('.menu [data-action]')?.dataset
        .action;
      if (!action) {
        return;
      }
      const offset = this.#open?.offset ?? this.#view?.state.selection.main.head ?? 0;
      this.#closeMenu();
      if (action === 'format') {
        this.format();
      } else if (action === 'reveal') {
        this.dispatchEvent(new CustomEvent('dd-reveal', { detail: { offset }, bubbles: true }));
      } else if (action === 'rename') {
        this.dispatchEvent(new CustomEvent('dd-rename-element', { detail: { offset } }));
      }
      if (action !== 'reveal') {
        this.#view?.focus();
      }
    });
    // The right button in the text opens Reveal on canvas, Rename and Format for the word there.
    root.querySelector('.host')!.addEventListener('contextmenu', (e) => {
      const view = this.#view;
      const me = e as MouseEvent;
      const offset = view?.posAtCoords({ x: me.clientX, y: me.clientY });
      if (offset === null || offset === undefined) {
        return;
      }
      e.preventDefault();
      const host = this.getBoundingClientRect();
      this.#showMenu(
        context,
        { x: me.clientX - host.left, y: me.clientY - host.top },
        undefined,
        offset,
      );
    });
    document.addEventListener('pointerdown', (e) => {
      if (
        this.#open &&
        !e.composedPath().some((t) => t === this.#open!.menu || t === this.#open!.anchor)
      ) {
        this.#closeMenu();
      }
    });
    this.addEventListener('keydown', (e) => {
      if (e.key === 'Escape' && this.#open) {
        e.stopPropagation();
        const anchor = this.#open.anchor;
        this.#closeMenu();
        (anchor ?? this.#view)?.focus();
      }
    });
  }

  // ── Status line ──

  /** The problems the core last reported for the text. */
  #problems: readonly Diagnostic[] = [];

  /** Shows the cursor's line and column and counts the problems. */
  #showStatus(): void {
    const root = this.shadowRoot!;
    const state = this.#view?.state;
    const position = root.querySelector('.position')!;
    if (state) {
      const head = state.selection.main.head;
      const line = state.doc.lineAt(head);
      position.textContent = `Ln ${line.number}, Col ${head - line.from + 1}`;
    }
    const problems = root.querySelector<HTMLButtonElement>('.problems')!;
    problems.textContent = problemsLabel(this.#problems);
    problems.toggleAttribute(
      'data-errors',
      this.#problems.some((d) => d.severity === 'error'),
    );
    problems.toggleAttribute(
      'data-warnings',
      this.#problems.some((d) => d.severity === 'warning'),
    );
    problems.disabled = this.#problems.length === 0;
  }

  /** Puts the cursor on the first problem: an error before a warning. */
  #goToProblem(): void {
    const first = this.#problems.find((d) => d.severity === 'error') ?? this.#problems[0];
    if (!first || !this.#view) {
      return;
    }
    const at = Math.min(first.from, this.#view.state.doc.length);
    this.select(at, Math.min(Math.max(first.to, at), this.#view.state.doc.length));
    this.#view.focus();
  }

  /** Whether the pane draws in dark colours, for a host whose page is dark. Off by default. */
  get caret(): number {
    return this.#view?.state.selection.main.head ?? 0;
  }

  /** Run an Edit command in CodeMirror even if its menu has taken focus. */
  async edit(action: string): Promise<void> {
    const view = this.#view;
    if (!view) {
      return;
    }
    view.focus();
    const { from, to } = view.state.selection.main;
    if (action === 'complete') {
      showCompletions(view);
    }
    if (action === 'select-all') {
      selectAll(view);
    }
    if (action === 'delete') {
      deleteCharForward(view);
    }
    if (action === 'duplicate') {
      copyLineDown(view);
    }
    if (action === 'paste') {
      const state = view.state;
      const insert = await navigator.clipboard.readText();
      if (view.state === state) {
        view.dispatch(view.state.replaceSelection(insert));
      }
    }
    if ((action === 'cut' || action === 'copy') && from !== to) {
      const state = view.state;
      await navigator.clipboard.writeText(state.sliceDoc(from, to));
      if (action === 'cut' && view.state === state) {
        view.dispatch(view.state.replaceSelection(''));
      }
    }
  }

  /** Whether the editor is dark. */
  get dark(): boolean {
    return this.#dark;
  }

  set dark(dark: boolean) {
    if (dark === this.#dark) {
      return;
    }
    this.#dark = dark;
    this.#view?.dispatch({ effects: this.#colours.reconfigure(dark ? DARK : []) });
  }

  /** Whether the notation check is on (Check notation). */
  get checkNotation(): boolean {
    return this.shadowRoot!.querySelector<HTMLInputElement>('[data-role="check-notation"]')!
      .checked;
  }

  /** Asks for the diagnostics again now, for the same text (after the check was turned on or off). */
  relint(): void {
    if (this.#view) {
      relint(this.#view);
    }
  }

  /** Spaces per indentation level that Format uses. */
  get indentSize(): number {
    return Number(this.shadowRoot!.querySelector<HTMLSelectElement>('[data-role="indent"]')!.value);
  }

  /** Whether Format puts a model block's statements in groups. */
  get group(): boolean {
    return this.shadowRoot!.querySelector<HTMLInputElement>('[data-role="group"]')!.checked;
  }

  /** The choice made in the settings for properties on lines of their own. */
  #wrapChoice() {
    const key = this.shadowRoot!.querySelector<HTMLSelectElement>('[data-role="wrap"]')!.value;
    return WRAP_CHOICES.find((c) => c.key === key) ?? WRAP_CHOICES[0];
  }

  /**
   * Format Document: reformats the text with the chosen indent size, Wrap and Group Statements as one undoable change over
   * the lines that differ. False when there is no formatter or nothing to change.
   */
  format(): boolean {
    const view = this.#view;
    if (!view || !this.formatter) {
      return false;
    }
    const before = view.state.doc.toString();
    const { wrap, maxWidth } = this.#wrapChoice();
    const change = changeBetween(
      before,
      this.formatter(before, { indentSize: this.indentSize, wrap, maxWidth, group: this.group }),
    );
    if (!change) {
      return false;
    }
    // Its own undo step, never merged with typing just before or after.
    view.dispatch({
      changes: change,
      userEvent: 'input.format',
      annotations: isolateHistory.of('full'),
    });
    return true;
  }

  /** Starts a new document (a fresh undo history). */
  load(text: string): void {
    this.#view?.destroy();
    const root = this.shadowRoot!;
    this.#view = new EditorView({
      root,
      parent: root.querySelector('.host')!,
      state: EditorState.create({
        doc: text,
        extensions: [
          basicSetup,
          MARKS,
          sourceMarks,
          this.#colours.of(this.#dark ? DARK : []),
          this.#tab.of(tabKey(this.indentSize)),
          EditorView.contentAttributes.of({ id: TEXT_PANE_ID }),
          diadraw(
            (t) => {
              this.#problems = this.diagnostics(t);
              this.#showStatus();
              return this.#problems;
            },
            (t) => this.folds(t),
          ),
          keymap.of([
            {
              key: 'Shift-Alt-f',
              run: () => {
                this.format();
                return true;
              },
            },
            {
              key: 'F2',
              run: (view) => {
                const offset = view.state.selection.main.head;
                this.dispatchEvent(new CustomEvent('dd-rename-element', { detail: { offset } }));
                return true;
              },
            },
          ]),
          EditorView.updateListener.of((u) => {
            if (u.docChanged || u.selectionSet) {
              this.#showStatus();
            }
            // The change before the cursor: the session has the text when it is asked what is there.
            if (u.docChanged) {
              this.dispatchEvent(
                new CustomEvent('dd-change', { detail: { text: u.state.doc.toString() } }),
              );
            }
            // Where the reader puts the cursor, for the canvas to point at (only their own moves).
            if (u.selectionSet && u.view.hasFocus) {
              this.dispatchEvent(
                new CustomEvent('dd-caret', { detail: { offset: u.state.selection.main.head } }),
              );
            }
          }),
          EditorView.domEventHandlers({
            mousemove: (e, view) => this.#hover(view, e),
            mouseleave: () => this.#hover(undefined),
          }),
          // After the change above, so the session has the text it completes in and parses it once.
          completion(() => this.completion()),
        ],
      }),
    });
    this.#showStatus();
  }

  /** The text in the editor. */
  get text(): string {
    return this.#view?.state.doc.toString() ?? '';
  }

  /**
   * Applies edits from the core (UTF-16 offsets into the current text) as one transaction. With
   * `flash`, the lines they changed light up briefly, so the reader sees what a canvas gesture wrote.
   */
  applyEdits(edits: readonly TextEdit[], userEvent = 'input.canvas', flash = false): void {
    const view = this.#view;
    if (!view) {
      return;
    }
    const changes = view.state.changes(
      edits.map((e) => ({ from: e.from, to: e.to, insert: e.insert })),
    );
    view.dispatch({
      changes,
      userEvent,
      effects: flash ? setFlash.of(changedRanges(changes)) : [],
    });
    if (!flash) {
      return;
    }
    clearTimeout(this.#flashTimer);
    this.#flashTimer = setTimeout(() => this.#view?.dispatch({ effects: setFlash.of([]) }), 1300);
  }

  /** Marks the lines of these ranges as what the canvas has selected (none: no marks). */
  link(ranges: readonly Range[]): void {
    this.#view?.dispatch({ effects: setLinked.of(ranges) });
  }

  /**
   * A tutorial's marks: rings round the `rings` ranges (what its step points at) and a tint on the
   * lines of the `written` ranges (what its step wrote). They follow the text as it is edited,
   * until the next call; none of either takes them away, and `written` left out keeps the tint.
   */
  tutorialMarks(rings: readonly Range[], written?: readonly Range[]): void {
    this.#view?.dispatch({
      effects: written ? [setRing.of(rings), setWritten.of(written)] : setRing.of(rings),
    });
  }

  /** Reports the offset under the pointer (`undefined` when it leaves), once a frame at most. */
  #hover(view: EditorView | undefined, e?: MouseEvent): void {
    const offset =
      view && e ? (view.posAtCoords({ x: e.clientX, y: e.clientY }) ?? undefined) : undefined;
    const pending = this.#hoverFrame !== undefined;
    this.#hoverAt = offset;
    if (pending) {
      return;
    }
    this.#hoverFrame = requestAnimationFrame(() => {
      this.#hoverFrame = undefined;
      if (this.#hoverAt === this.#hoverSent) {
        return;
      }
      this.#hoverSent = this.#hoverAt;
      this.dispatchEvent(new CustomEvent('dd-hover', { detail: { offset: this.#hoverAt } }));
    });
  }

  /** Replaces the whole text as one undoable change. */
  replace(text: string, userEvent = 'input.replace'): void {
    const view = this.#view;
    if (!view) {
      return;
    }
    view.dispatch({ changes: { from: 0, to: view.state.doc.length, insert: text }, userEvent });
  }

  /** Selects a range and scrolls it into view. */
  select(from: number, to: number): void {
    this.#view?.dispatch({ selection: { anchor: from, head: to }, scrollIntoView: true });
  }

  /** Puts the keyboard in the editor (the element itself takes no focus). */
  override focus(): void {
    this.#view?.focus();
  }

  /** Whether there is a change to undo and one to redo. */
  get history(): { readonly undo: boolean; readonly redo: boolean } {
    const state = this.#view?.state;
    return { undo: !!state && undoDepth(state) > 0, redo: !!state && redoDepth(state) > 0 };
  }

  /** Undoes the last edit of the text. */
  undo(): void {
    if (this.#view) {
      undo(this.#view);
    }
  }

  /** Redoes the edit that was undone. */
  redo(): void {
    if (this.#view) {
      redo(this.#view);
    }
  }

  disconnectedCallback(): void {
    this.#view?.destroy();
    this.#view = undefined;
  }
}

customElements.define('dd-text', TextPane);

declare global {
  interface HTMLElementTagNameMap {
    'dd-text': TextPane;
  }
}
