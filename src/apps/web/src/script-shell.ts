/**
 * The web app's side of the gesture scripts (src/apps/shell-tests), for its test build only: the
 * shared interpreter (diadraw/canvas/script.hpp, through the WebAssembly module) turns each step
 * into presses, drags, fields typed into and menu commands, and this shell performs them on the
 * running app as synthetic DOM events on its controls, found by their automation ids. That is
 * the web's in-process run, as the native apps' `--script` runs are theirs; the end-to-end
 * runner's Playwright adapter (src/apps/e2e) drives the same app with real input.
 *
 * The interpreter calls the shell synchronously, so whatever a call changes is drawn before the
 * next one reads it (`flush`), and `runScript` lets the app settle between steps, as it does
 * between a person's.
 */
import type { DiaDraw, ScriptModifiers, ScriptPoint, ScriptShell } from '@diadraw/wasm';
import type { ReactiveElement } from 'lit';
import type { DiagramCanvas } from './canvas';
import {
  completionStatus,
  currentCompletions,
  selectedCompletionIndex,
} from '@codemirror/autocomplete';
import { EditorView } from '@codemirror/view';
import { answers as dialogAnswers } from './files';
import {
  actionId,
  addId,
  CANVAS_ID,
  cornerId,
  CONNECT_HANDLE_ID,
  GROUP_STATEMENTS_ID,
  INDENT_SIZE_ID,
  INSPECTOR_ID,
  itemId,
  lookId,
  SOURCE_END_ID,
  STATUS_ID,
  STEPS_ADD_ID,
  STEPS_DOWN_ID,
  STEPS_ID,
  STEPS_REMOVE_ID,
  STEPS_UP_ID,
  STYLES_ID,
  TARGET_END_ID,
  TEXT_PANE_ID,
  VIEWS_ID,
  WRAP_PROPERTIES_ID,
} from './automation-ids';

/** An attribute selector for an id, which may hold `.`, `>` and `:`. */
const byId = (id: string) => `[id="${id.replaceAll('\\', '\\\\').replaceAll('"', '\\"')}"]`;

/** The web app's `data-field` names are camelCase; the scripts use kebab-case. */
const kebab = (key: string) => key.replace(/[A-Z]/g, (c) => '-' + c.toLowerCase());

const middle = (r: DOMRect): ScriptPoint => ({ x: r.x + r.width / 2, y: r.y + r.height / 2 });

/** Draws every Lit element whose update is pending now, rather than on the next microtask. */
function flush(): void {
  for (let pass = 0; pass < 10; pass++) {
    const pending = [...document.querySelectorAll('*')].filter(
      (e) => (e as Partial<ReactiveElement>).isUpdatePending === true,
    ) as unknown as { performUpdate(): void }[];
    if (pending.length === 0) {
      return;
    }
    for (const e of pending) {
      e.performUpdate();
    }
  }
}

/** Whether an element shows (it and every parent shown, and not `visibility: hidden`). */
const shows = (e: Element | null | undefined): e is HTMLElement =>
  !!e && e.checkVisibility({ visibilityProperty: true });

/** Opens the folded sections of the properties a control is in, as a person would. */
function unfold(control: Element | null | undefined): void {
  for (
    let d = control?.closest<HTMLDetailsElement>('details:not([open])');
    d;
    d = d.parentElement?.closest<HTMLDetailsElement>('details:not([open])')
  ) {
    d.open = true;
  }
}

/** Lets the app draw what the last step changed: it renders 60 ms after an edit. */
const settle = () =>
  new Promise<void>((resolve) =>
    requestAnimationFrame(() => requestAnimationFrame(() => setTimeout(resolve, 100))),
  );

class WebScriptShell implements ScriptShell {
  /** What the next prompt is answered with; `null` takes what it suggests. */
  readonly answers: (string | null)[] = [];
  /** What the last prompt suggested. */
  suggested = '';
  /** The last message the status line showed since the text last changed. */
  message = '';

  // ── Finding things ──

  get #canvas(): HTMLElement {
    return document.querySelector<HTMLElement>(byId(CANVAS_ID))!;
  }

  get #canvasRoot(): ShadowRoot {
    return this.#canvas.shadowRoot!;
  }

  get #svg(): SVGSVGElement {
    return this.#canvasRoot.querySelector('svg')!;
  }

  get #textPane(): HTMLElement & { text: string } {
    return document.querySelector('dd-text')!;
  }

  get #editor(): EditorView | undefined {
    const content = this.#textPane.shadowRoot?.querySelector<HTMLElement>(byId(TEXT_PANE_ID));
    return content ? (EditorView.findFromDOM(content) ?? undefined) : undefined;
  }

  /**
   * A control by its automation id, in the page or in the text pane's bar: the one in sight
   * when there are several (Add lists a kind in Basic and in what Find matched).
   */
  #control<T extends HTMLElement = HTMLElement>(id: string): T | undefined {
    const all = [
      ...document.querySelectorAll<T>(byId(id)),
      ...(this.#textPane.shadowRoot?.querySelectorAll<T>(byId(id)) ?? []),
    ];
    const control = all.find((e) => shows(e)) ?? all[0];
    unfold(control);
    return control;
  }

  /** A canvas handle or overlay part's middle, when it shows. */
  #handle(id: string): ScriptPoint | null {
    const handle = this.#canvasRoot.querySelector(byId(id));
    return handle ? middle(handle.getBoundingClientRect()) : null;
  }

  /** Brings a canvas item into sight, as a person scrolls to it. */
  #reveal(item: Element): void {
    const scroll = (item as Element & { scrollIntoViewIfNeeded?: (center: boolean) => void })
      .scrollIntoViewIfNeeded;
    if (scroll) {
      scroll.call(item, true);
    } else {
      item.scrollIntoView({ block: 'nearest', inline: 'nearest' });
    }
  }

  // ── Where things are on the canvas ──

  centerOf(element: string): ScriptPoint | null {
    const item = this.#canvasRoot.querySelector(`${byId(itemId(element))}.dd-node`);
    if (!item) {
      return null;
    }
    this.#reveal(item);
    // Drop onto the ball of an interface, not the caption underneath it.
    const ball = item.querySelector(':scope > circle:first-child:only-of-type');
    const box = (ball ?? item).getBoundingClientRect();
    const mid = middle(box);
    // A container's middle may be under one of its children: a person clicks the point nearest
    // the middle where the element itself shows.
    const own = (x: number, y: number) =>
      this.#canvasRoot.elementFromPoint(x, y)?.closest('.dd-node') === item;
    if (own(mid.x, mid.y)) {
      return mid;
    }
    const candidates: (ScriptPoint & { d: number })[] = [];
    for (let x = box.left + 2; x < box.right - 1; x += 4) {
      for (let y = box.top + 2; y < box.bottom - 1; y += 4) {
        candidates.push({ x, y, d: Math.hypot(x - mid.x, y - mid.y) });
      }
    }
    candidates.sort((a, b) => a.d - b.d);
    const found = candidates.find((c) => own(c.x, c.y));
    return found ? { x: found.x, y: found.y } : mid;
  }

  labelPoint(relationship: string): ScriptPoint | null {
    const item = this.#canvasRoot.querySelector(`${byId(itemId(relationship))}.dd-edge`);
    if (!item) {
      return null;
    }
    this.#reveal(item);
    const label = item.querySelector('rect');
    if (label) {
      return middle(label.getBoundingClientRect());
    }
    const path = item.querySelector<SVGPathElement>('path');
    const ctm = path?.getScreenCTM();
    if (!path || !ctm) {
      return null;
    }
    const p = path.getPointAtLength(path.getTotalLength() / 2).matrixTransform(ctm);
    return { x: p.x, y: p.y };
  }

  decorationPoint(index: number): ScriptPoint | null {
    const p = (this.#canvas as DiagramCanvas).decorationPoint(index);
    return p ? this.toView(p.x, p.y) : null;
  }

  handlePoint(): ScriptPoint | null {
    return this.#handle(CONNECT_HANDLE_ID);
  }

  endPoint(end: 'source' | 'target'): ScriptPoint | null {
    return this.#handle(end === 'source' ? SOURCE_END_ID : TARGET_END_ID);
  }

  stepPoint(line: number): ScriptPoint | null {
    const p = (this.#canvas as DiagramCanvas).stepPoint(line);
    return p ? this.toView(p.x, p.y) : null;
  }

  lifelinePoint(element: string, gap: number): ScriptPoint | null {
    const p = (this.#canvas as DiagramCanvas).lifelinePoint(element, gap);
    return p ? this.toView(p.x, p.y) : null;
  }

  resizePoints(): readonly ScriptPoint[] {
    const corners: ScriptPoint[] = [];
    for (let i = 0; ; i++) {
      const corner = this.#handle(cornerId(String(i)));
      if (!corner) {
        return corners;
      }
      corners.push(corner);
    }
  }

  /** A point beyond what the canvas shows is taken to its nearest edge, where a mouse stays. */
  toView(x: number, y: number): ScriptPoint {
    const ctm = this.#svg.getScreenCTM();
    if (!ctm) {
      return { x: 0, y: 0 };
    }
    const p = { x: ctm.a * x + ctm.c * y + ctm.e, y: ctm.b * x + ctm.d * y + ctm.f };
    const drawing = this.#svg.getBoundingClientRect();
    const canvas = this.#canvas.getBoundingClientRect();
    const inset = 2;
    const left = Math.max(drawing.left, canvas.left) + inset;
    const top = Math.max(drawing.top, canvas.top) + inset;
    const right = Math.min(drawing.right, canvas.right) - inset;
    const bottom = Math.min(drawing.bottom, canvas.bottom) - inset;
    return { x: Math.min(Math.max(p.x, left), right), y: Math.min(Math.max(p.y, top), bottom) };
  }

  unitsPerPixel(): number {
    const scale = this.#svg.getScreenCTM()?.a ?? 1;
    return scale > 0 ? 1 / scale : 1;
  }

  /** The selected elements, lines, groups and decorations, as the canvas marks them. */
  selection() {
    const selected = [
      ...this.#canvasRoot.querySelectorAll('[role="treeitem"][aria-selected="true"]'),
    ];
    const ids = (kind: string) =>
      selected.filter((e) => e.classList.contains(kind)).map((e) => e.getAttribute('data-id')!);
    const decorations = selected
      .filter((e) => e.classList.contains('dd-decoration'))
      .map((e) => Number(e.getAttribute('data-decoration')));
    return {
      elements: ids('dd-node'),
      relationships: ids('dd-edge'),
      groups: ids('dd-group'),
      decorations,
    };
  }

  /** Escape on the canvas selects nothing, so the panel shows the theme and styles. */
  clearSelection(): void {
    this.#canvasKey('Escape');
  }

  // ── Views ──

  views(): readonly string[] {
    return this.#choices(this.#control(VIEWS_ID)).map((b) => b.dataset.value ?? '');
  }

  currentView(): string {
    return this.#control(VIEWS_ID)?.dataset.value ?? '';
  }

  chooseView(id: string): void {
    this.#pick(this.#control(VIEWS_ID), id);
  }

  // ── The pointer and the keys on the canvas ──

  #pointer(type: string, at: ScriptPoint, m: ScriptModifiers, target: Element, detail = 1): void {
    const init = {
      bubbles: true,
      composed: true,
      cancelable: true,
      clientX: at.x,
      clientY: at.y,
      pointerId: 1,
      pointerType: 'mouse',
      isPrimary: true,
      button: 0,
      buttons: type === 'pointerup' ? 0 : 1,
      detail,
      shiftKey: m.shift,
      altKey: m.snap,
      ctrlKey: m.toggle,
    };
    target.dispatchEvent(
      type === 'dblclick' ? new MouseEvent(type, init) : new PointerEvent(type, init),
    );
    flush();
  }

  /** What is under a point of the canvas: the target a press there would have. */
  #at(at: ScriptPoint): Element {
    return this.#canvasRoot.elementFromPoint(at.x, at.y) ?? this.#svg;
  }

  /**
   * A press. The canvas captures the pointer during a drag, so moves and the release go to the
   * drawing. The browser reports a double-click's second press as a `dblclick` after the clicks.
   */
  press(at: ScriptPoint, clicks: number, modifiers: ScriptModifiers): void {
    if (clicks === 2) {
      this.#pointer('dblclick', at, modifiers, this.#at(at), 2);
    } else {
      this.#pointer('pointerdown', at, modifiers, this.#at(at));
    }
  }

  dragTo(at: ScriptPoint, modifiers: ScriptModifiers): void {
    this.#pointer('pointermove', at, modifiers, this.#svg);
  }

  release(at: ScriptPoint, modifiers: ScriptModifiers): void {
    this.#pointer('pointerup', at, modifiers, this.#svg);
  }

  /** Enter commits both a shape's name and a connection's label. */
  commitEditing(text: string): boolean {
    const field = this.#canvasRoot.querySelector<HTMLInputElement | HTMLTextAreaElement>(
      '.inline-edit',
    );
    if (!field) {
      return false;
    }
    field.value = text;
    field.dispatchEvent(new Event('input', { bubbles: true }));
    this.#key(field, 'Enter');
    return true;
  }

  #key(target: Element, key: string, { ctrl = false, shift = false } = {}): void {
    target.dispatchEvent(
      new KeyboardEvent('keydown', {
        key,
        code: key.length === 1 ? `Key${key.toUpperCase()}` : key,
        bubbles: true,
        composed: true,
        cancelable: true,
        ctrlKey: ctrl,
        shiftKey: shift,
      }),
    );
    flush();
  }

  /** A key on the canvas, which gets the keyboard first (leaving the field that had it). */
  #canvasKey(key: string, options: { ctrl?: boolean } = {}): void {
    this.#canvas.focus();
    flush();
    this.#key(this.#canvas, key, options);
  }

  selectAll(): void {
    this.#canvasKey('a', { ctrl: true });
  }

  deleteSelection(): void {
    this.#canvasKey('Delete');
  }

  /** Apply the script's grid step for this page, just like its guides below. */
  setGrid(step: number): void {
    (this.#canvas as DiagramCanvas).grid = step;
  }

  /** The canvas's own setting for this page, not the person's saved choice (as in the native apps). */
  setGuides(on: boolean): void {
    (this.#canvas as DiagramCanvas).guides = on;
  }

  // ── Menu commands ──

  /** Clicks a control; false when it is missing or off. */
  #click(control: HTMLElement | undefined): boolean {
    if (!control || (control as HTMLButtonElement).disabled) {
      return false;
    }
    control.click();
    flush();
    return true;
  }

  /** Picks a pop-up's entry by value (or by label); false when it has none such, or it is off. */
  #choose(select: HTMLSelectElement | undefined, choice: string, byLabel = false): boolean {
    if (!select || select.disabled) {
      return false;
    }
    const option = [...select.options].find((o) => (byLabel ? o.label : o.value) === choice);
    if (!option || option.disabled) {
      return false;
    }
    select.value = option.value;
    select.dispatchEvent(new Event('change', { bubbles: true }));
    flush();
    return true;
  }

  /** A menu picker's choices: the items of its menu (`data-menu`) with its `data-choice` action. */
  #choices(picker: HTMLElement | undefined): HTMLButtonElement[] {
    if (!picker) {
      return [];
    }
    const { menu, choice } = picker.dataset;
    return [
      ...document.querySelectorAll<HTMLButtonElement>(
        `[data-menu-for="${menu}"] [data-action="${choice}"]`,
      ),
    ];
  }

  /** Chooses a menu picker's item by its value; false when it has none such, or it is off. */
  #pick(picker: HTMLElement | undefined, value: string): boolean {
    if (!picker || (picker as HTMLButtonElement).disabled) {
      return false;
    }
    return this.#click(this.#choices(picker).find((b) => b.dataset.value === value));
  }

  /** Clicks an element on the canvas, which selects it. */
  #clickItem(id: string): boolean {
    const at = this.centerOf(id);
    if (!at) {
      return false;
    }
    const none = { shift: false, snap: false, toggle: false };
    this.press(at, 1, none);
    this.release(at, none);
    return true;
  }

  undo(): void {
    this.#click(this.#control(actionId('undo')));
  }

  redo(): void {
    this.#click(this.#control(actionId('redo')));
  }

  /**
   * Opens the gallery of the kind's library (Basic for a built-in kind) and clicks the kind there,
   * trying the other galleries when it is not in that one; then closes the gallery.
   */
  addElement(kind: string): boolean {
    const colon = kind.indexOf(':');
    const library = colon < 0 ? ':basic' : kind.slice(0, colon);
    const galleries = [...document.querySelectorAll<HTMLElement>('[data-gallery]')].sort(
      (a, b) => Number(b.dataset.gallery === library) - Number(a.dataset.gallery === library),
    );
    let found = false;
    for (const gallery of galleries) {
      this.#click(gallery);
      const choice = this.#control(addId(kind));
      if (choice) {
        found = this.#click(choice);
        break;
      }
    }
    if (!found) {
      this.#key(document.body, 'Escape');
    }
    return found;
  }

  addPort(element: string): boolean {
    if (!this.#clickItem(element)) {
      return false;
    }
    const before = this.text();
    return this.#click(this.#control(actionId('add-port'))) && this.text() !== before;
  }

  removeFromView(element: string): boolean {
    if (!this.#clickItem(element)) {
      return false;
    }
    const before = this.text();
    return this.#click(this.#control(actionId('remove-from-view'))) && this.text() !== before;
  }

  addInterface(element: string, provided: boolean): boolean {
    if (!this.#clickItem(element)) {
      return false;
    }
    const before = this.text();
    const action = provided ? 'add-provided-interface' : 'add-required-interface';
    return this.#click(this.#control(actionId(action))) && this.text() !== before;
  }

  switchInterfaceLine(relationship: string): boolean {
    const at = this.labelPoint(relationship);
    if (!at) {
      return false;
    }
    this.#clickAt(at);
    const before = this.text();
    return this.#click(this.#control(actionId('switch-interface'))) && this.text() !== before;
  }

  /** What Draw as Connectors… suggests: its prompt is opened and dismissed. */
  suggestedConnectorLabel(relationship: string): string {
    const at = this.labelPoint(relationship);
    if (!at) {
      return '';
    }
    this.#clickAt(at);
    // No answer queued: the prompt is dismissed once it said what it suggests.
    this.answers.length = 0;
    this.suggested = '';
    this.#click(this.#control(actionId('draw-connectors')));
    return this.suggested;
  }

  /** Draw as Connectors… with `label`, or Draw as Line (the prompt answered with nothing). */
  setConnector(relationship: string, label: string | null): void {
    const at = this.labelPoint(relationship);
    if (!at) {
      return;
    }
    this.#clickAt(at);
    this.answers.push(label ?? '');
    this.#click(this.#control(actionId('draw-connectors')));
    this.answers.length = 0;
  }

  #clickAt(at: ScriptPoint): void {
    const none = { shift: false, snap: false, toggle: false };
    this.press(at, 1, none);
    this.release(at, none);
  }

  openInside(element: string): void {
    if (this.#clickItem(element)) {
      this.#click(this.#control(actionId('open-inside')));
    }
  }

  #answerName(name?: string): void {
    const form = document.querySelector<HTMLFormElement>('dialog.editor-dialog[open] form');
    if (!form) {
      return;
    }
    const input = form.querySelector<HTMLInputElement>('input[name="name"]');
    if (input && name !== undefined) {
      input.value = name;
    }
    form.requestSubmit();
    flush();
  }

  #viewAction(value: string): void {
    this.#click(
      document.querySelector<HTMLElement>(`[data-action="view-action"][data-value="${value}"]`) ??
        undefined,
    );
  }

  newView(name: string): void {
    this.#viewAction('new');
    this.#answerName(name);
  }

  newScenario(name: string): void {
    this.#viewAction('scenario');
    this.#answerName(name);
  }

  renameView(name: string): void {
    this.#viewAction('rename');
    this.#answerName(name);
  }

  removeView(): void {
    this.#viewAction('remove');
    this.#answerName();
  }

  clearCanvas(): void {
    this.#click(this.#control(actionId('clear-canvas')));
  }

  /**
   * Rename Element (F2) on the name at the cursor: whether it asks for a new name (its prompt is
   * dismissed here; renameElement answers the next one).
   */
  elementAtCaret(): string | null {
    const content = this.#editor?.contentDOM;
    return content && this.#asksForName(content) ? 'at the cursor' : null;
  }

  selectedElementToRename(): string | null {
    return this.#asksForName(this.#canvas) ? 'selected' : null;
  }

  #asksForName(target: HTMLElement): boolean {
    target.focus();
    this.#key(target, 'F2');
    const dialog = document.querySelector<HTMLDialogElement>('dialog.editor-dialog[open]');
    dialog?.close();
    return !!dialog;
  }

  renameElement(element: string, name: string): void {
    const target = element === 'selected' ? this.#canvas : this.#editor?.contentDOM;
    if (!target) {
      return;
    }
    target.focus();
    this.#key(target, 'F2');
    this.#answerName(name);
  }

  formatText(): void {
    this.#click(this.#control(actionId('format')));
  }

  setIndent(size: number): boolean {
    return this.#choose(this.#control<HTMLSelectElement>(INDENT_SIZE_ID), String(size));
  }

  setWrap(choice: string): boolean {
    return this.#choose(this.#control<HTMLSelectElement>(WRAP_PROPERTIES_ID), choice);
  }

  setGroup(group: boolean): void {
    const box = this.#control<HTMLInputElement>(GROUP_STATEMENTS_ID);
    if (!box || box.checked === group) {
      return;
    }
    box.checked = group;
    box.dispatchEvent(new Event('change', { bubbles: true }));
    flush();
  }

  // ── The text pane ──

  /** Types a line at the end of the text, and a new line. */
  typeLine(line: string): boolean {
    const view = this.#editor;
    if (!view) {
      return false;
    }
    const before = this.text();
    const end = view.state.doc.length;
    view.focus();
    view.dispatch({
      changes: { from: end, insert: line + '\n' },
      selection: { anchor: end + line.length + 1 },
      userEvent: 'input.type',
    });
    flush();
    return this.text() !== before;
  }

  /** Types at the caret one key at a time, each its own transaction, as a person types. */
  typeKeys(text: string): boolean {
    const view = this.#editor;
    if (!view) {
      return false;
    }
    view.focus();
    for (const key of text) {
      const at = view.state.selection.main.head;
      view.dispatch({
        changes: { from: at, insert: key },
        selection: { anchor: at + key.length },
        userEvent: 'input.type',
      });
    }
    flush();
    return true;
  }

  /** A key pressed in the text, as the browser sends it. */
  pressTextKey(key: string): boolean {
    const keys: Record<string, KeyboardEventInit> = {
      up: { key: 'ArrowUp', code: 'ArrowUp' },
      down: { key: 'ArrowDown', code: 'ArrowDown' },
      pageup: { key: 'PageUp', code: 'PageUp' },
      pagedown: { key: 'PageDown', code: 'PageDown' },
      enter: { key: 'Enter', code: 'Enter' },
      tab: { key: 'Tab', code: 'Tab' },
      escape: { key: 'Escape', code: 'Escape' },
      complete: { key: ' ', code: 'Space', ctrlKey: true },
    };
    const init = keys[key];
    const view = this.#editor;
    if (!init || !view) {
      return false;
    }
    view.focus();
    view.contentDOM.dispatchEvent(
      new KeyboardEvent('keydown', { ...init, bubbles: true, cancelable: true }),
    );
    flush();
    return true;
  }

  completions() {
    const view = this.#editor;
    if (!view || completionStatus(view.state) !== 'active') {
      return null;
    }
    return {
      labels: currentCompletions(view.state).map((c) => c.label),
      selected: selectedCompletionIndex(view.state) ?? 0,
    };
  }

  placeCaret(line: number, column: number): void {
    const view = this.#editor;
    if (!view) {
      return;
    }
    const doc = view.state.doc;
    const at = doc.line(Math.min(line, doc.lines));
    view.focus();
    view.dispatch({ selection: { anchor: Math.min(at.from + column - 1, at.to) } });
    flush();
  }

  /** The fold markers in the gutter: the line each is on (from 0), and whether it is folded. */
  #markers() {
    const root = this.#textPane.shadowRoot!;
    const numbers = [...root.querySelectorAll('.cm-lineNumbers .cm-gutterElement')]
      .map((e) => ({ line: Number(e.textContent), box: e.getBoundingClientRect() }))
      .filter((n) => n.box.height > 0);
    return [...root.querySelectorAll('.cm-foldGutter .cm-gutterElement span[title]')].flatMap(
      (marker) => {
        // CodeMirror keeps a hidden marker to size the gutter.
        if (!shows(marker)) {
          return [];
        }
        const box = marker.getBoundingClientRect();
        const y = box.y + box.height / 2;
        const row = numbers.find((n) => y >= n.box.top && y < n.box.bottom);
        if (!row) {
          return [];
        }
        return [
          {
            line: row.line - 1,
            folded: marker.getAttribute('title') === 'Unfold line',
            marker,
            at: middle(box),
          },
        ];
      },
    );
  }

  folds() {
    return this.#markers().map(({ line, folded }) => ({ line, folded }));
  }

  toggleFold(line: number): boolean {
    const found = this.#markers().find((m) => m.line === line);
    if (!found) {
      return false;
    }
    found.marker.dispatchEvent(
      new MouseEvent('click', {
        bubbles: true,
        cancelable: true,
        clientX: found.at.x,
        clientY: found.at.y,
      }),
    );
    flush();
    return true;
  }

  // ── The side panels ──

  get #inspector(): HTMLElement {
    return this.#control(INSPECTOR_ID)!;
  }

  inspecting(): boolean {
    return !this.#inspector.hidden;
  }

  /** The field a script names, as the panel in sight shows it. */
  #field(panel: 'element' | 'relationship' | 'style', name: string): HTMLElement | undefined {
    const field = this.#control(`${panel}.${name}`);
    return shows(field) ? field : undefined;
  }

  /** The inspector's field `name`, of the element or the line it shows. */
  #inspectorField(name: string): HTMLElement | undefined {
    return this.#field('element', name) ?? this.#field('relationship', name);
  }

  /**
   * Sets a field as the person commits it: a line, a box of several lines or a pop-up gets the
   * text and a `change`, as leaving it does; the richer controls (tags, properties, the style
   * editor) get their value, as their parts give it.
   */
  #commit(field: HTMLElement, value: string): boolean {
    // A pop-up takes only what it offers.
    if (field instanceof HTMLSelectElement) {
      if (![...field.options].some((o) => o.value === value)) {
        return false;
      }
    }
    if (field instanceof HTMLInputElement && field.type === 'checkbox') {
      field.checked = value === 'true';
    } else {
      (field as HTMLInputElement).value = value;
    }
    field.dispatchEvent(new Event('change', { bubbles: true }));
    flush();
    return true;
  }

  setInspectorField(field: string, value: string): boolean {
    if (field.startsWith('fact.')) {
      const picker = this.#inspector.querySelector<HTMLSelectElement>(
        `select[data-fact="${field.slice(5)}"]`,
      );
      unfold(picker);
      return shows(picker) && this.#commit(picker, value);
    }
    if (field.startsWith('style.')) {
      const editor = this.#inspectorField('style') as
        | (HTMLElement & { setKey(key: string, value: string): boolean })
        | undefined;
      if (!editor) {
        return false;
      }
      const done = editor.setKey(field.slice(6), value);
      flush();
      return done;
    }
    const control = this.#inspectorField(field);
    return control !== undefined && this.#commit(control, value);
  }

  /** Types into a line or a box without leaving it: the panel checks it as it changes. */
  typeInspectorField(field: string, value: string): boolean {
    const control = this.#inspectorField(field);
    if (!(control instanceof HTMLInputElement || control instanceof HTMLTextAreaElement)) {
      return false;
    }
    control.focus();
    control.value = value;
    control.dispatchEvent(new Event('input', { bubbles: true }));
    flush();
    return true;
  }

  invalidFields() {
    return [...this.#inspector.querySelectorAll('[data-field][aria-invalid="true"]')]
      .filter(shows)
      .map((e) => ({
        field: kebab(e.getAttribute('data-field')!),
        message: e.getAttribute('title') ?? '',
      }));
  }

  /** Clicks the properties panel's swatch of a predefined style. */
  clickSwatch(tag: string): boolean {
    const swatch = this.#control(lookId(tag));
    if (!(swatch instanceof HTMLButtonElement) || !shows(swatch)) {
      return false;
    }
    swatch.click();
    flush();
    return true;
  }

  setStyleField(field: string, value: string): boolean {
    if (!shows(this.#control(STYLES_ID))) {
      return false;
    }
    const control = this.#field('style', field);
    return control !== undefined && this.#commit(control, value);
  }

  // ── The Steps panel ──

  get #stepItems(): HTMLElement[] {
    const panel = this.#control(STEPS_ID);
    return shows(panel) ? [...panel.querySelectorAll<HTMLElement>('[role="treeitem"]')] : [];
  }

  stepRows() {
    return this.#stepItems.map((li) => ({
      depth: Number(li.getAttribute('aria-level')) - 1,
      text: li.querySelector('input')!.value,
    }));
  }

  selectedStep(): number | null {
    const at = this.#stepItems.findIndex((li) => li.getAttribute('aria-selected') === 'true');
    return at < 0 ? null : at;
  }

  stepError(): string {
    const alert = this.#control(STEPS_ID)?.querySelector<HTMLElement>('.steps-error');
    return alert && !alert.hidden ? (alert.textContent ?? '').trim() : '';
  }

  addStep(label: string): boolean {
    return this.#choose(this.#control<HTMLSelectElement>(STEPS_ADD_ID), label, true);
  }

  selectStep(row: number): void {
    this.#stepItems[row]?.querySelector('input')?.focus();
    flush();
  }

  typeStep(row: number, text: string): boolean {
    const input = this.#stepItems[row]?.querySelector('input');
    if (!input) {
      return false;
    }
    input.focus();
    input.value = text;
    input.dispatchEvent(new Event('input', { bubbles: true }));
    this.#key(input, 'Enter');
    return true;
  }

  pressStepButton(button: 'up' | 'down' | 'remove'): boolean {
    const id = { up: STEPS_UP_ID, down: STEPS_DOWN_ID, remove: STEPS_REMOVE_ID }[button];
    return this.#click(this.#control(id));
  }

  // ── The panes ──

  toggleTextPane(): void {
    const mode = this.textPaneShown() ? 'Canvas' : 'Split';
    this.#click(
      document.querySelector<HTMLElement>(`.workspace [data-value="${mode}"]`) ?? undefined,
    );
  }

  togglePropertiesPanel(): void {
    this.#click(this.#control(actionId('properties-panel')));
  }

  /**
   * Shows the properties panel and pins it, as the app starts in a wide window: the scripts expect
   * it, however wide the window they run in is.
   */
  pinPropertiesPanel(): void {
    if (!this.propertiesPanelShown()) {
      this.togglePropertiesPanel();
    }
    const pin = document.querySelector<HTMLElement>('header .menu [data-action="pin"]');
    if (pin?.getAttribute('aria-checked') !== 'true') {
      this.#click(pin ?? undefined);
    }
  }

  textPaneShown(): boolean {
    return shows(this.#textPane);
  }

  propertiesPanelShown(): boolean {
    return shows(document.querySelector('.properties'));
  }

  panelChecksAgree(): boolean {
    const canvas = document.querySelector('[data-menu-for="workspace"] [data-value="Canvas"]');
    const properties = this.#control(actionId('properties-panel'));
    return (
      (canvas?.getAttribute('aria-checked') === 'false') === this.textPaneShown() &&
      (properties?.getAttribute('aria-checked') === 'true') === this.propertiesPanelShown()
    );
  }

  // ── What the log ends with ──

  text(): string {
    return this.#textPane.text;
  }

  /**
   * The native status bar's line: the last message since the text last changed, else what the
   * diagnostics say (`1 error, first on line …`), else nothing. The web app shows a message
   * for 2.5 s, and the diagnostics above the canvas.
   */
  status(): string {
    if (this.message) {
      return this.message;
    }
    const diagnostics = document.querySelector('dd-app p.error[role="alert"]');
    return (diagnostics?.textContent ?? '').replace(/\s+/g, ' ').trim();
  }
}

/**
 * Runs a gesture script on the app (already showing its document) and returns its log, as the
 * scenario's `.expected` file holds it.
 */
export async function runScript(dd: DiaDraw, script: string): Promise<string> {
  const shell = new WebScriptShell();
  // Prompts are answered as the script says, and every confirmation is given. The drawing does
  // not capture the synthetic pointer (its id is no real pointer's): the shell sends a drag's
  // moves to the drawing itself.
  const { prompt, confirm } = window;
  const capture = Element.prototype.setPointerCapture;
  window.prompt = (_message?: string, suggested?: string) => {
    shell.suggested = suggested ?? '';
    const answer = shell.answers.shift();
    if (answer === undefined) {
      return null;
    }
    return answer ?? suggested ?? '';
  };
  window.confirm = () => true;
  dialogAnswers.ask = async () => true;
  Element.prototype.setPointerCapture = () => {};
  // Notes each message the status line shows, as it shows it (it clears it 2.5 s later).
  let flashed = '';
  let shown = '';
  const status = new MutationObserver(() => {
    const text = document.getElementById(STATUS_ID)?.textContent?.trim() ?? '';
    if (text && text !== shown) {
      flashed = text;
    }
    shown = text;
  });
  status.observe(document.body, { subtree: true, childList: true, characterData: true });
  const errors: string[] = [];
  const onError = (e: ErrorEvent) => {
    // The browser's notice that a resize made within a frame is told to its observers in the next
    // one. It reaches the page as an error event, but nothing threw.
    if (!e.message.startsWith('ResizeObserver loop')) {
      errors.push(e.message);
    }
  };
  window.addEventListener('error', onError);
  const run = dd.createScriptRun(shell);
  let typing = false;
  try {
    shell.pinPropertiesPanel();
    await settle();
    for (const line of script.split('\n')) {
      const command = line.trim().split(/\s+/)[0] ?? '';
      // `enter` types into a field without committing it, and the native shells never commit it.
      // Here leaving the field commits it, as it does for a person. What the app refuses
      // (outlined as invalid) stays typed when it is left, as the native shells keep it; anything
      // else the next step but `invalid` first abandons with Escape, which puts the fields back.
      if (typing && command !== 'invalid') {
        const active = document.activeElement;
        if (active && active.getAttribute('aria-invalid') !== 'true') {
          active.dispatchEvent(
            new KeyboardEvent('keydown', { key: 'Escape', bubbles: true, cancelable: true }),
          );
          await settle();
        }
      }
      typing = command === 'enter' || (typing && command === 'invalid');
      const before = shell.text();
      flashed = '';
      run.step(line);
      await settle();
      // The text's completion list opens a moment after typing stops, as CodeMirror waits for it.
      if (command === 'keys' || command === 'text-key') {
        await settle();
      }
      // A change clears the message, as the native apps show the diagnostics again after one; a
      // message the step showed replaces it.
      if (flashed) {
        shell.message = flashed;
      } else if (shell.text() !== before) {
        shell.message = '';
      }
      if (errors.length) {
        throw new Error(`the page threw at "${line}": ${errors.join('; ')}`);
      }
    }
    return run.finish();
  } catch (error) {
    // Ends the run, which frees it; what it logged is lost with the error.
    try {
      void run.finish();
    } catch {
      // It had ended already: a step threw.
    }
    throw error;
  } finally {
    status.disconnect();
    window.removeEventListener('error', onError);
    window.prompt = prompt;
    window.confirm = confirm;
    delete dialogAnswers.ask;
    Element.prototype.setPointerCapture = capture;
  }
}
