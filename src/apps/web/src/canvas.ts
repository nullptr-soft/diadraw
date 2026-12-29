import type {
  Box,
  ArrowTarget,
  DrawnDecoration,
  DrawnGroup,
  EdgeRoute,
  GuideIndex,
  GuideSnap,
  LayoutHint,
  Point,
  RenderedView,
  Selection,
  SequenceSteps,
  StepGesture,
} from '@diadraw/wasm';
import { joiningConnects } from '@diadraw/wasm';
import { clampZoom, fitZoom, keepAnchor, WHEEL_STEP } from './zoom';
import {
  CONNECT_HANDLE_ID,
  cornerId,
  decorationId,
  groupId,
  itemId,
  ROTATE_HANDLE_ID,
  SOURCE_END_ID,
  TARGET_END_ID,
} from './automation-ids';
import {
  writtenPoints,
  center,
  corners,
  lifelineAt,
  moveGap,
  movableStepGaps,
  nearestGap,
  stepAt,
  distanceToSegment,
  gridDots,
  inside,
  insideTurned,
  portAt,
  reconnects,
  reparentTarget,
  resizedBox,
  rotateHandle,
  rotatedBounds,
  rotatePoint,
  snap,
  turned,
} from './canvas-geometry';

/**
 * `<dd-canvas>`: the diagram as an editor. Select (Shift or ⌘/Ctrl adds an item or takes it out),
 * drag over empty canvas to select what the band wholly encloses (with Shift or ⌘/Ctrl, adds it),
 * ⌘A / Ctrl+A selects everything, drag to move (Alt: place by the neighbours; dragging one of
 * several selected nodes moves them all, each pinned where it lands, and a click on one of them
 * without a drag selects it alone), drag the handle to connect, drag an end of a selected line to
 * reconnect it, double-click to rename (a name may take several lines: Enter starts a new one,
 * ⌘/Ctrl+Enter commits), Delete to remove, ⌘Z / ⇧⌘Z.
 * Drag a selected node's corner to resize it (Shift keeps its proportions; double-click it to fit
 * the node to its content) and the round handle off its top-right corner to turn it (snapping to
 * 15° steps within 5°). Outside `layout fixed` views a container is never smaller than its
 * children and the room a resize adds goes to its right and bottom. Only leaves turn, never in
 * sequence views. In a fixed view, drag a selected relationship's
 * bend point to move it (a segment's middle adds one; dropping one on the straight line between
 * its neighbours removes it).
 * With a grid shown (`grid`, a step in diagram units), what a gesture writes lines up with it: a
 * plain move drops the box's top-left corner on the nearest grid point, a resize in a fixed view
 * puts the dragged corner on one (elsewhere, and on a turned node, the size becomes whole grid
 * steps), and a bend point lands on one. Alt drops still go by the neighbours; turns keep their
 * 15° steps; a Shift resize keeps the proportions and ignores the grid.
 *
 * A `group "…" { }` block drawn as a box is selected by a click inside it on nothing smaller (an
 * element in it, a container inside it or a line across it wins), dragging it moves everything
 * drawn in it as several selected nodes move, and Delete removes it with what it declares.
 * A note, text or legend is drawn over everything and a click on it selects it; a `box` is drawn
 * behind the nodes and is selected as a group is. Dragging a note, text, legend or a box `at` a
 * place pins it where it is let go (dd-move-decoration; on the grid, with one shown); a box drawn
 * `around` elements goes with them and stays. Delete removes a decoration.
 *
 * The canvas holds no model logic: it shows what the core rendered and reports gestures as
 * events, which the app turns into core calls:
 *   dd-select { selection } · dd-drop { id, box, freeform } · dd-connect { source, target }
 *   dd-move { ids, offset } (several nodes dragged together)
 *   dd-move-decoration { index, at } (a decoration dragged: its index and its top-left corner)
 *   dd-reconnect { id, end, element }
 *   dd-draw-arrow { from, to } (an arrow drawn from a decoration's handle, or from an element's
 *   onto a decoration: each an ArrowTarget)
 *   dd-reconnect-arrow { index, end, onto } (an end of the arrow at `index` dropped on `onto`)
 *   dd-reparent { id, parent, box, freeform } (a node dropped into another container, or out of its own:
 *   `parent` '' is the top level; instead of dd-drop). Not for several nodes dragged together. The
 *   layout places it there; only a fixed view uses `box`.
 *   dd-join { dropped, onto } (a ball or a socket dropped on another: join them; instead of dd-drop)
 *   dd-rename { id, name } · dd-relabel { id, label } · dd-delete { selection } · dd-undo · dd-redo ·
 *   dd-rename-element (F2: rename the selected element's id)
 *   dd-resize { id, box } (unturned; fixed views pin it there, others keep the size) · dd-fit { id }
 *   dd-rotate { id, degrees } · dd-reroute { id, points }  (fixed views; `points` are all the bends)
 *
 * In a sequence view the scenario's steps are edited on the diagram:
 * a click on a step (a message, a note, a frame's tag, an activation's end, …) selects it as its
 * steps panel row, and Delete removes it; dragging it up or down moves it (a frame with its
 * steps) to the gap the line marks; dragging a frame's bottom edge or a section's separator moves
 * steps in or out of it; a selected message's end handles drop on another lifeline; dragging from
 * one lifeline to another adds a message; a participant's head moves sideways only, and its drop
 * writes an `order` (through dd-drop).
 *   dd-step-select { row } (undefined: none) · dd-step { gesture } (a StepGesture for Session.editStepsOnCanvas)
 */

type Gesture =
  | { kind: 'idle' }
  /**
   * `narrow`: a plain press on one of several selected items; let go without a drag, it selects that node alone.
   * `group`: the group pressed (`id` is its box's key in `nodes`), whose drag moves what is in it.
   * `decoration`: the decoration pressed, by its index (`id` is empty). `extend`: Shift or ⌘/Ctrl
   * was held, for a box drawn around elements, whose drag draws a band; `before`: then the
   * selection before the press toggled it, given back when such a box turns the press into a band.
   */
  | {
      kind: 'press';
      id: string;
      start: Point;
      narrow: boolean;
      group?: string;
      decoration?: number;
      extend?: boolean;
      before?: Selection;
    }
  /** A band dragged over empty canvas; `extend`: Shift or ⌘/Ctrl adds what it encloses. */
  | { kind: 'band'; start: Point; at: Point; moved: boolean; extend: boolean }
  /**
   * `target`: the container the node would go into ('' for the top level), when it leaves its own;
   * with `join`, the interface a ball or a socket joins.
   * `group`, `decoration`: the group or the decoration dragged, as for a press.
   */
  | {
      kind: 'move';
      id: string;
      start: Point;
      delta: Point;
      freeform: boolean;
      target?: string;
      join?: boolean;
      group?: string;
      decoration?: number;
      /** With guides: where the drag snaps now, and the guides it shows. */
      aligned?: GuideSnap;
      /** ⌘/Ctrl is held: the drop lines up with neither the guides nor the grid. */
      loose?: boolean;
    }
  /**
   * `from`: the element a line or an arrow starts at, or with `fromDecoration` (and `from` empty)
   * the decoration an arrow starts at; `target` or `targetDecoration`: what it would go to.
   */
  | {
      kind: 'connect';
      from: string;
      to: Point;
      target?: string;
      fromDecoration?: number;
      targetDecoration?: number;
    }
  /** `handle`: the corner held, clockwise from the top left. */
  | {
      kind: 'resize';
      id: string;
      handle: number;
      start: Point;
      at: Point;
      moved: boolean;
      keep: boolean;
    }
  | { kind: 'rotate'; id: string; start: Point; at: Point; moved: boolean }
  /** `handle`: the route point held, or with `insert`, the segment whose middle was held. */
  | {
      kind: 'bend';
      id: string;
      handle: number;
      insert: boolean;
      start: Point;
      at: Point;
      moved: boolean;
    }
  | {
      kind: 'reconnect';
      id: string;
      end: End;
      start: Point;
      to: Point;
      moved: boolean;
      target?: string;
      /** An arrow between decorations (its index), in place of the line `id`. */
      arrow?: number;
      /** For an arrow: the decoration it would go to, in place of an element in `target`. */
      targetDecoration?: number;
    }
  /** Sequence views: line `line` dragged up or down; `gap` where it would go. */
  | {
      kind: 'step-move';
      line: number;
      movable: readonly boolean[];
      start: Point;
      at: Point;
      moved: boolean;
      gap?: number;
    }
  /** Sequence views: a message drawn from lifeline `from` at gap `gap` to `target`. */
  | {
      kind: 'step-add';
      from: string;
      gap: number | undefined;
      start: Point;
      at: Point;
      moved: boolean;
      target?: string;
    }
  /** Sequence views: an end of the message on line `line` dragged to lifeline `target`. */
  | {
      kind: 'step-end';
      line: number;
      end: End;
      start: Point;
      at: Point;
      moved: boolean;
      target?: string;
    };

type End = 'source' | 'target';

const DRAG_THRESHOLD = 4;
/** Two presses on a resize corner within this many milliseconds are a double-click. */
const DOUBLE_TAP_MS = 500;
const GRIP = 4.5; // half a resize handle's side
const ROTATE_REACH = 17; // from a node's top-right corner to its rotate handle (pixels)
const STRAIGHTEN = 6; // a bend this near its neighbours' line goes
const PORT_REACH = 5; // pixels around a port that still drop a line's end on it
const GUIDE_REACH = 6; // pixels within which a dragged box lines up with another
const GUIDE_OVERHANG = 8; // pixels a guide runs past the boxes it lines up
const GUIDE_MARK = 3.5; // pixels: half the side of a guide's cross
const SVG_NS = 'http://www.w3.org/2000/svg';

const STYLE = `
  :host { display: flex; position: relative; overflow: auto; outline: none; padding: 1rem; box-sizing: border-box; }
  svg { display: block; flex: none; margin: auto; user-select: none; touch-action: none; overflow: visible; }
  svg.gridded .dd-background { visibility: hidden; }
  :host([contrast]) svg.gridded .dd-background { visibility: visible; }
  :host([blank]) .dd-background { display: none; }
  .backdrop { pointer-events: none; }
  svg .dd-node { cursor: grab; }
  svg.dragging, svg.dragging .dd-node { cursor: grabbing; }
  svg .dd-edge { cursor: pointer; }
  .overlay .sel-node { fill: none; stroke: #2563eb; stroke-width: 2; stroke-dasharray: 5 3; pointer-events: none; }
  .overlay .linked-node { fill: #2563eb; fill-opacity: 0.08; stroke: #2563eb; stroke-width: 2.5; pointer-events: none; }
  .overlay .linked-edge { fill: none; stroke: #2563eb; stroke-width: 6; stroke-opacity: 0.3; stroke-linecap: round; pointer-events: none; }
  .overlay .hovered-node { fill: #2563eb; fill-opacity: 0.06; stroke: #2563eb; stroke-opacity: 0.45; stroke-width: 1.5; pointer-events: none; }
  .overlay .hovered-edge { fill: none; stroke: #2563eb; stroke-width: 5; stroke-opacity: 0.18; stroke-linecap: round; pointer-events: none; }
  .overlay .sel-edge { fill: none; stroke: #2563eb; stroke-width: 4; stroke-opacity: 0.45; pointer-events: none; }
  .overlay .ghost, .overlay .connect-target { fill: #2563eb; fill-opacity: 0.12; stroke: #2563eb; stroke-width: 1.5; stroke-dasharray: 4 3; pointer-events: none; }
  .overlay .drop-into { fill: #2563eb; fill-opacity: 0.06; stroke: #2563eb; stroke-width: 2.5; pointer-events: none; }
  .overlay .hint-label { font: 600 12px Inter, system-ui, sans-serif; fill: #1d4ed8; pointer-events: none; }
  .overlay .connect-line { stroke: #2563eb; stroke-width: 1.5; stroke-dasharray: 4 3; pointer-events: none; }
  .overlay .dd-handle, .overlay .dd-end { fill: #ffffff; stroke: #2563eb; stroke-width: 2; cursor: crosshair; }
  .overlay .dd-resize, .overlay .dd-bend { fill: #ffffff; stroke: #2563eb; stroke-width: 1.5; }
  .overlay .dd-resize[data-handle="0"], .overlay .dd-resize[data-handle="2"] { cursor: nwse-resize; }
  .overlay .dd-resize[data-handle="1"], .overlay .dd-resize[data-handle="3"] { cursor: nesw-resize; }
  .overlay .dd-rotate { fill: #ffffff; stroke: #2563eb; stroke-width: 1.5; cursor: grab; }
  .overlay .stalk { stroke: #2563eb; stroke-width: 1.5; pointer-events: none; }
  .overlay .dd-bend { cursor: move; }
  .overlay .dd-bend.add { opacity: 0.6; }
  .overlay .distance {font:600 11px Inter,sans-serif;fill:var(--accent,#2563eb);stroke:var(--bg,white);stroke-width:3;paint-order:stroke;text-anchor:middle;}
  .overlay .gap {stroke:var(--accent,#2563eb);stroke-width:1;vector-effect:non-scaling-stroke;}
  .overlay .guide { stroke: #e11d48; stroke-width: 1; vector-effect: non-scaling-stroke; pointer-events: none; }
  .overlay .band { fill: #2563eb; fill-opacity: 0.08; stroke: #2563eb; stroke-opacity: 0.8; stroke-width: 1; pointer-events: none; }
  .overlay .bent { fill: none; stroke: #2563eb; stroke-width: 1.5; stroke-dasharray: 4 3; pointer-events: none; }
  .overlay .sel-step { fill: none; stroke: #2563eb; stroke-width: 2; stroke-dasharray: 5 3; pointer-events: none; }
  .overlay .step-gap { stroke: #2563eb; stroke-width: 2.5; pointer-events: none; }
  .overlay .dd-step-end { fill: #ffffff; stroke: #2563eb; stroke-width: 2; cursor: crosshair; }
  .inline-edit { position: absolute; font: 13px Inter, system-ui, sans-serif; line-height: 18px; padding: 4px 6px; border: 2px solid #2563eb; border-radius: 4px; box-sizing: border-box; }
  textarea.inline-edit { resize: none; overflow: hidden; white-space: pre-wrap; }
`;

export class DiagramCanvas extends HTMLElement {
  #view: RenderedView | undefined;
  /** A decoration just added, by index, to select once a view draws it (selectWhenDrawn). */
  #added: number | undefined;
  #selection: Selection = { elements: [], relationships: [] };
  /** Sequence views: the selected step, as its steps panel row. */
  #step: number | undefined;
  #gesture: Gesture = { kind: 'idle' };
  /** The last press on a resize corner that did not drag: a second one soon after fits the node. */
  #gripTap: { id: string; time: number } | undefined;
  #svg: SVGSVGElement;
  #scene: SVGGElement;
  /** The path each line in the scene is drawn with, by its id: read on first need, per scene. */
  #paths: Map<string, string> | undefined;
  #overlay: SVGGElement;
  #editor: HTMLInputElement | HTMLTextAreaElement | undefined;
  #backdrop: SVGGElement;
  #grid = 0;
  #guides = false;
  /**
   * What the move being dragged can line up with, built as it starts (see `guideIndex`); null
   * when the hook had none to give, so it is not asked again at every move.
   */
  #guideIndex: GuideIndex | null | undefined;
  #zoom = 1;
  /** What the text's cursor is on, outlined (see `linked`). */
  #linked: readonly string[] = [];
  /** What the pointer is over in the text, tinted (see `hovered`). */
  #hovered: string | undefined;

  /** Element names and relationship labels, for inline editing and hint previews. */
  nameOf: (id: string) => string = (id) => id;

  labelOf: (id: string) => string = () => '';

  /** The hint a drop would write, for the preview while dragging. */
  previewDrop: (id: string, box: Box, freeform: boolean) => LayoutHint | undefined = () =>
    undefined;

  /**
   * What a move can line up with, from the boxes of everything else drawn (the core's
   * dd::canvas::GuideIndex, through the WebAssembly module); without one, guides do nothing.
   */
  guideIndex: (boxes: readonly Box[]) => GuideIndex | undefined = () => undefined;

  constructor(styleNonce?: string) {
    super();
    const root = this.attachShadow({ mode: 'open' });
    const style = document.createElement('style');
    if (styleNonce) {
      style.nonce = styleNonce;
    }
    style.textContent = STYLE;
    root.append(style);
    this.tabIndex = 0;
    this.setAttribute('aria-label', 'Diagram canvas');
    // Its elements and lines are the tree's items (#describeItems), any number of them selected.
    this.setAttribute('role', 'tree');
    this.setAttribute('aria-multiselectable', 'true');
    this.#svg = document.createElementNS(SVG_NS, 'svg');
    this.#scene = document.createElementNS(SVG_NS, 'g');
    this.#overlay = document.createElementNS(SVG_NS, 'g');
    this.#overlay.classList.add('overlay');
    this.#backdrop = document.createElementNS(SVG_NS, 'g');
    this.#backdrop.classList.add('backdrop');
    this.#svg.append(this.#backdrop, this.#scene, this.#overlay);
    root.append(this.#svg);
    // The grid covers the whole canvas, which grows and shrinks with the window.
    new ResizeObserver(() => this.#drawBackdrop()).observe(this);
    this.#svg.addEventListener('pointerdown', (e) => this.#onPointerDown(e));
    this.#svg.addEventListener('pointermove', (e) => this.#onPointerMove(e));
    this.#svg.addEventListener('pointerup', (e) => this.#onPointerUp(e));
    this.#svg.addEventListener('pointercancel', () => {
      this.#cancelMove();
      this.#drawOverlay();
    });
    this.#svg.addEventListener('dblclick', (e) => this.#startEditing(e));
    this.addEventListener('keydown', (e) => this.#onKeyDown(e));
    // Ctrl+scroll (and a trackpad's pinch, which browsers report as one) zooms at the pointer.
    this.addEventListener(
      'wheel',
      (e) => {
        if (!e.ctrlKey && !e.metaKey) {
          return;
        }
        e.preventDefault();
        this.zoomAround(this.#zoom * (e.deltaY < 0 ? WHEEL_STEP : 1 / WHEEL_STEP), e);
      },
      { passive: false },
    );
  }

  /** Shows a newly rendered view; the selection keeps what still exists. */
  set view(view: RenderedView | undefined) {
    const before = this.#view;
    if (before !== view) {
      this.#cancelMove();
    }
    this.#view = view;
    // A blank drawing still has a minimum SVG page. Leave the workspace visible behind the prompt.
    this.toggleAttribute(
      'blank',
      !!view &&
        !view.sequence &&
        !view.decorations.length &&
        !view.groups.length &&
        !Object.keys(view.nodes).length &&
        !Object.keys(view.edges).length,
    );
    this.#paths = undefined;
    if (!view) {
      this.#scene.innerHTML = '';
      this.#drawBackdrop();
      return;
    }
    this.#svg.setAttribute('viewBox', view.viewBox);
    this.#size();
    this.#scene.innerHTML = view.content;
    this.#describeItems();
    this.#drawBackdrop();
    // A step stays selected while the scenario has its row.
    if (
      this.#step !== undefined &&
      !view.sequence?.lines.some((l) => l.kind !== 'close' && l.row === this.#step)
    ) {
      this.#pickStep(undefined);
    }
    const elements = this.#selection.elements.filter((id) => view.nodes[id]);
    const relationships = this.#selection.relationships.filter((id) => routesOf(view, id).length);
    const chosen = groupsOf(this.#selection);
    const groups = chosen.filter((id) => view.groups.some((g) => g.id === id));
    // A decoration goes by its index in its view's list: kept while the same view draws the same
    // kind of decoration with the same label there (a drag moves it and keeps it), not once another
    // view is shown or the text puts another decoration at that index.
    const shown = decorationsOf(this.#selection);
    const kept =
      before?.view === view.view
        ? shown.filter((i) => {
            const was = before.decorations.find((d) => d.index === i);
            const now = view.decorations.find((d) => d.index === i);
            return !!was && !!now && was.kind === now.kind && was.name === now.name;
          })
        : [];
    // One just added (selectWhenDrawn) is selected once this view draws it.
    const added = this.#added;
    this.#added = undefined;
    const decorations =
      added !== undefined && view.decorations.some((d) => d.index === added) ? [added] : kept;
    if (
      elements.length !== this.#selection.elements.length ||
      relationships.length !== this.#selection.relationships.length ||
      groups.length !== chosen.length ||
      decorations.length !== shown.length ||
      decorations.some((i, n) => shown[n] !== i)
    ) {
      this.#select(
        added !== undefined && decorations[0] === added
          ? { elements: [], relationships: [], groups: [], decorations }
          : { elements, relationships, groups, decorations },
      );
    } else {
      this.#drawOverlay();
    }
  }

  get view(): RenderedView | undefined {
    return this.#view;
  }

  set selection(selection: Selection) {
    this.#selection = selection;
    this.#drawOverlay();
  }

  /**
   * Elements and lines the text's cursor is on, by id: outlined in the accent colour, as a mark
   * that is not the selection (no handles, nothing for the keys to act on).
   */
  get linked(): readonly string[] {
    return this.#linked;
  }

  set linked(ids: readonly string[]) {
    if (ids.length === this.#linked.length && ids.every((id, i) => id === this.#linked[i])) {
      return;
    }
    this.#linked = [...ids];
    this.#drawOverlay();
  }

  /** The element or line whose name the pointer is over in the text: faintly tinted. */
  get hovered(): string | undefined {
    return this.#hovered;
  }

  set hovered(id: string | undefined) {
    if (id === this.#hovered) {
      return;
    }
    this.#hovered = id;
    this.#drawOverlay();
  }

  /** The grid's step in diagram units; 0 hides it and stops snapping. */
  get grid(): number {
    return this.#grid;
  }

  set grid(step: number) {
    this.#grid = Number.isFinite(step) && step > 0 ? step : 0;
    this.#drawBackdrop();
    this.#drawOverlay();
  }

  /**
   * Alignment guides: whether a plain move lines up with what else is drawn. Its left, centre or
   * right within a few pixels of another node's or decoration's snaps onto that line (and its
   * top, middle or bottom likewise), over the grid on that axis; the lines it shares are drawn.
   * ⌘/Ctrl held while dragging turns them and the grid off for that drag. Off at first.
   */
  get guides(): boolean {
    return this.#guides;
  }

  set guides(on: boolean) {
    this.#guides = on;
  }

  get selection(): Selection {
    return this.#selection;
  }

  /**
   * Sequence views: the selected step, as its steps panel row. Set without `dd-step-select`; a
   * selection it clears is reported with `dd-select`.
   */
  get selectedStep(): number | undefined {
    return this.#step;
  }

  set selectedStep(row: number | undefined) {
    // Only a sequence view's canvas selects steps; a scenario drawn on boxes keeps its selection.
    if (!this.#sequence()) {
      this.#step = undefined;
      return;
    }
    this.#step = row;
    const s = this.#selection;
    if (row !== undefined && !isEmpty(s)) {
      this.#selection = { elements: [], relationships: [] };
      this.#emit('dd-select', { selection: this.#selection });
    }
    this.#drawOverlay();
  }

  /** How large the diagram is drawn: 1 is a diagram unit to a pixel. */
  get zoom(): number {
    return this.#zoom;
  }

  set zoom(zoom: number) {
    this.zoomAround(zoom);
  }

  /**
   * Zooms, keeping the diagram point at `anchor` (client coordinates) where it is; without one,
   * the middle of the canvas. Fires `dd-zoom`.
   */
  zoomAround(zoom: number, anchor?: { clientX: number; clientY: number }): void {
    const to = clampZoom(zoom);
    const from = this.#zoom;
    if (to === from) {
      return;
    }
    const box = this.getBoundingClientRect();
    const at = anchor
      ? {
          x: anchor.clientX - box.left - this.clientLeft,
          y: anchor.clientY - box.top - this.clientTop,
        }
      : { x: this.clientWidth / 2, y: this.clientHeight / 2 };
    // The room around the drawing (the padding, or the margins that centre a drawing smaller than
    // the canvas) does not scale; the drawing does.
    const before = this.#origin();
    const scroll = keepAnchor(
      { left: this.scrollLeft - before.x, top: this.scrollTop - before.y },
      at,
      from,
      to,
    );
    this.#zoom = to;
    this.#size();
    const after = this.#origin();
    this.scrollTo(scroll.left + after.x, scroll.top + after.y);
    this.#drawBackdrop();
    this.#drawOverlay();
    this.#emit('dd-zoom', { zoom: to });
  }

  /** Where the drawing's top-left corner is in the canvas's scrolled content, in pixels. */
  #origin(): { x: number; y: number } {
    const host = this.getBoundingClientRect();
    const drawing = this.#svg.getBoundingClientRect();
    return {
      x: drawing.left - host.left - this.clientLeft + this.scrollLeft,
      y: drawing.top - host.top - this.clientTop + this.scrollTop,
    };
  }

  /**
   * View › Fit View: zooms so that the whole drawing shows without scrolling, and scrolls to its
   * top left; never past `limit` (opening a diagram fits it only down, never above 100%). Fires
   * `dd-zoom` when the zoom changes.
   */
  zoomToFit(limit = Infinity): void {
    const viewBox = this.#view?.viewBox;
    if (!viewBox) {
      return;
    }
    const [, , width = 0, height = 0] = viewBox.split(' ').map(Number);
    // The whole box less its borders and padding (which does not scale), with any scroll bar shown
    // now counted in, so fitting twice gives the same zoom; a pixel to spare.
    const pad = parseFloat(getComputedStyle(this).paddingLeft) || 0;
    const box = this.getBoundingClientRect();
    const room = {
      width: box.width - 2 * (this.clientLeft + pad) - 1,
      height: box.height - 2 * (this.clientTop + pad) - 1,
    };
    this.zoomAround(Math.min(limit, fitZoom({ width, height }, room, this.#zoom)));
    this.scrollTo(0, 0);
  }

  /**
   * What the element or line `id` is drawn with: its first shape's fill and the first line drawn
   * (`stroke`, `strokeWidth`), and its first text's colour and size (`fontColor`, `fontSize`).
   * What the properties show for a key the item does not set, as inherited.
   */
  drawnStyle(id: string, scene: ParentNode = this.#scene): Record<string, string> {
    const item = scene.querySelector(`[data-id="${CSS.escape(id)}"]`);
    if (!item) {
      return {};
    }
    const colors: Record<string, string> = {};
    const paint = (selector: string, attribute: string, key: string) => {
      for (const e of item.querySelectorAll(selector)) {
        const value = e.getAttribute(attribute);
        if (value && value !== 'none' && !value.startsWith('url(')) {
          colors[key] = value;
          return;
        }
      }
    };
    const shapes = 'path, rect, ellipse, circle, polygon, polyline';
    if (item.classList.contains('dd-node')) {
      paint(shapes, 'fill', 'fill');
    }
    paint(shapes, 'stroke', 'stroke');
    paint('text', 'fill', 'fontColor');
    // A line's width and a text's size, where the item draws them.
    const size = (selector: string, attribute: string, key: string) => {
      for (const e of item.querySelectorAll(selector)) {
        const value = Number.parseFloat(e.getAttribute(attribute) ?? '');
        if (Number.isFinite(value) && value > 0) {
          colors[key] = String(Math.round(value * 100) / 100);
          return;
        }
      }
    };
    size(shapes, 'stroke-width', 'strokeWidth');
    size('text', 'font-size', 'fontSize');
    return colors;
  }

  /** Scrolls the element or line `id` into sight, in the middle when it was out of it. */
  scrollToItem(id: string): void {
    const item = this.#scene.querySelector(`[data-id="${CSS.escape(id)}"]`);
    if (!item) {
      return;
    }
    const box = item.getBoundingClientRect();
    const host = this.getBoundingClientRect();
    const inside =
      box.left >= host.left &&
      box.right <= host.right &&
      box.top >= host.top &&
      box.bottom <= host.bottom;
    if (inside) {
      return;
    }
    this.scrollBy({
      left: box.left + box.width / 2 - (host.left + host.width / 2),
      top: box.top + box.height / 2 - (host.top + host.height / 2),
      behavior: 'smooth',
    });
  }

  /** Sizes the drawing to its view box at the zoom. */
  #size(): void {
    const viewBox = this.#view?.viewBox;
    if (!viewBox) {
      return;
    }
    const [, , width = 0, height = 0] = viewBox.split(' ').map(Number);
    this.#svg.setAttribute('width', String(width * this.#zoom));
    this.#svg.setAttribute('height', String(height * this.#zoom));
  }

  // ── Events out ──

  #emit(type: string, detail?: unknown): void {
    this.dispatchEvent(new CustomEvent(type, { detail, bubbles: true, composed: true }));
  }

  // ── Accessibility ──

  /** The selection the items last showed as selected; unset after the scene is redrawn. */
  #marked: Selection | undefined;

  /**
   * Makes the drawing's elements and lines items of the canvas's tree, so the accessibility API
   * (and the end-to-end tests) find each by its automation id (\`item.<id>\`) and name.
   */
  #describeItems(): void {
    for (const g of this.#scene.querySelectorAll('.dd-node[data-id], .dd-edge[data-id]')) {
      const id = g.getAttribute('data-id')!;
      g.id = itemId(id);
      g.setAttribute('role', 'treeitem');
      const name = g.classList.contains('dd-node') ? this.nameOf(id) : this.labelOf(id);
      g.setAttribute('aria-label', name || id);
    }
    // Groups go by an id of their own (`group.<id>`): a group may share an element's name.
    const groups = new Map((this.#view?.groups ?? []).map((g) => [g.id, g]));
    for (const g of this.#scene.querySelectorAll('.dd-group[data-id]')) {
      const group = groups.get(g.getAttribute('data-id')!);
      if (!group) {
        continue;
      }
      g.id = groupId(group.id);
      g.setAttribute('role', 'treeitem');
      g.setAttribute('aria-label', group.name || group.id);
    }
    // Decorations by their index (`decoration.<index>`).
    const decorations = new Map((this.#view?.decorations ?? []).map((d) => [d.index, d]));
    for (const g of this.#scene.querySelectorAll('.dd-decoration[data-decoration]')) {
      const decoration = decorations.get(Number(g.getAttribute('data-decoration')));
      if (!decoration) {
        continue;
      }
      g.id = decorationId(String(decoration.index));
      g.setAttribute('role', 'treeitem');
      g.setAttribute('aria-label', decoration.name);
    }
    this.#marked = undefined;
  }

  /** Says on each item whether it is selected, when the selection has changed. */
  #markSelection(): void {
    if (this.#marked === this.#selection) {
      return;
    }
    this.#marked = this.#selection;
    const selected = new Set([...this.#selection.elements, ...this.#selection.relationships]);
    const groups = new Set(groupsOf(this.#selection));
    const decorations = new Set(decorationsOf(this.#selection));
    for (const g of this.#scene.querySelectorAll('[role="treeitem"]')) {
      const id = g.getAttribute('data-id')!;
      const on = g.classList.contains('dd-decoration')
        ? decorations.has(Number(g.getAttribute('data-decoration')))
        : g.classList.contains('dd-group')
          ? groups.has(id)
          : selected.has(id);
      g.setAttribute('aria-selected', String(on));
    }
  }

  #select(selection: Selection): void {
    this.#selection = selection;
    this.#pickStep(undefined);
    this.#drawOverlay();
    this.#emit('dd-select', { selection });
  }

  #pickStep(row: number | undefined): void {
    if (this.#step === row) {
      return;
    }
    this.#step = row;
    this.#emit('dd-step-select', { row });
  }

  // ── Sequence views ──

  #sequence(): SequenceSteps | undefined {
    const view = this.#view;
    return view?.algorithm === 'sequence' ? (view.sequence ?? undefined) : undefined;
  }

  /** The selected step's message: its index in `messages` and its line. */
  #selectedMessage(): { message: number; line: number } | undefined {
    const seq = this.#sequence();
    if (!seq || this.#step === undefined) {
      return undefined;
    }
    for (const h of seq.hits) {
      if (
        h.message !== undefined &&
        seq.lines[h.line]?.row === this.#step &&
        seq.messages[h.message]
      ) {
        return { message: h.message, line: h.line };
      }
    }
    return undefined;
  }

  /**
   * Where to press a decoration, in diagram units: a note's, text's or legend's middle, else the
   * first point just inside a corner that a press there takes, clear of the boxes and lines drawn
   * over it; nothing when it is not drawn.
   */
  decorationPoint(index: number): Point | undefined {
    const view = this.#view;
    const d = this.#decoration(index);
    if (!view || !d) {
      return undefined;
    }
    if (d.points.length >= 2) {
      // An arrow: the middle of its line.
      const a = d.points[0]!;
      const z = d.points[d.points.length - 1]!;
      return { x: (a.x + z.x) / 2, y: (a.y + z.y) / 2 };
    }
    const b = d.box;
    const inset = Math.min(4, b.width / 4, b.height / 4);
    const points = [
      center(b),
      { x: b.x + inset, y: b.y + inset },
      { x: b.x + b.width - inset, y: b.y + inset },
      { x: b.x + b.width - inset, y: b.y + b.height - inset },
      { x: b.x + inset, y: b.y + b.height - inset },
    ];
    // A line drawn there: within a few pixels of it, as the line's own hit area reaches.
    const reach = 8 * this.#unitsPerPixel();
    const onLine = (p: Point): boolean =>
      Object.values(view.edges).some((route) =>
        route.points.some(
          (a, i) => i > 0 && distanceToSegment(p, route.points[i - 1]!, a) <= reach,
        ),
      );
    const takes = (p: Point): boolean => {
      const front = this.#decorationAt(p, true);
      if (d.front || front) {
        return front?.index === index;
      }
      if (onLine(p)) {
        return false;
      }
      const back = this.#behind(this.#elementAt(p), p);
      return !!back && 'decoration' in back && back.decoration.index === index;
    };
    return points.find(takes) ?? points[d.front ? 0 : 1];
  }

  /** Where line `line` is drawn, at a point that picks it (diagram units). */
  stepPoint(line: number): Point | undefined {
    const seq = this.#sequence();
    if (!seq) {
      return undefined;
    }
    for (const h of seq.hits) {
      if (h.line !== line) {
        continue;
      }
      let c = center(h.box);
      const points = h.message === undefined ? undefined : seq.messages[h.message];
      if (points && points.length >= 2) {
        c = { x: (points[0]!.x + points[1]!.x) / 2, y: points[0]!.y };
      }
      if (stepAt(seq, c, 2 * this.#unitsPerPixel()) === line) {
        return c;
      }
    }
    return undefined;
  }

  /** The point on `element`'s lifeline ('' for the first) at gap `gap`'s height (diagram units). */
  lifelinePoint(element: string, gap: number): Point | undefined {
    const seq = this.#sequence();
    const y = seq?.gaps[gap];
    if (!seq || y === undefined) {
      return undefined;
    }
    const l = element ? seq.lifelines[element] : Object.values(seq.lifelines)[0];
    return l ? { x: l.x, y } : undefined;
  }

  /** The ends of the selected message (diagram units). */
  messageEnd(end: End): Point | undefined {
    const m = this.#selectedMessage();
    const points = m && this.#sequence()?.messages[m.message];
    if (!points?.length) {
      return undefined;
    }
    return end === 'source' ? points[0] : points[points.length - 1];
  }

  /**
   * Selects the view's decoration at `index` alone once the canvas draws it: one the text has just
   * gained, which the view shown does not draw yet.
   */
  selectWhenDrawn(index: number): void {
    this.#added = index;
  }

  /** The middle of what the canvas shows, in diagram units: where Annotate puts a free note. */
  visibleCentre(): Point {
    const host = this.getBoundingClientRect();
    return this.#toSvg({
      clientX: host.left + host.width / 2,
      clientY: host.top + host.height / 2,
    });
  }

  // ── Geometry helpers ──

  #toSvg(e: { clientX: number; clientY: number }): Point {
    const ctm = this.#svg.getScreenCTM();
    if (!ctm) {
      return { x: 0, y: 0 };
    }
    const p = new DOMPoint(e.clientX, e.clientY).matrixTransform(ctm.inverse());
    return { x: p.x, y: p.y };
  }

  #toLocal(b: Box): Box {
    const ctm = this.#svg.getScreenCTM()!;
    const host = this.getBoundingClientRect();
    const tl = new DOMPoint(b.x, b.y).matrixTransform(ctm);
    const br = new DOMPoint(b.x + b.width, b.y + b.height).matrixTransform(ctm);
    return {
      x: tl.x - host.left + this.scrollLeft,
      y: tl.y - host.top + this.scrollTop,
      width: br.x - tl.x,
      height: br.y - tl.y,
    };
  }

  #leaves(): string[] {
    const view = this.#view;
    if (!view) {
      return [];
    }
    const containers = new Set(view.containers);
    return view.elements.filter((id) => !containers.has(id));
  }

  /**
   * The interface drawn as a ball or a socket that `id`, one too, dragged with the pointer at `p`
   * would join: the smallest under the pointer other than itself. One the
   * join would connect nothing to (joiningConnects: both only provided, or both only required) is
   * passed over, so the drop moves it instead.
   */
  #joinableAt(id: string, p: Point): string | undefined {
    const view = this.#view;
    const dragged = view?.interfaceSides[id];
    if (!view || !dragged) {
      return undefined;
    }
    let best: { id: string; area: number } | undefined;
    for (const [other, sides] of Object.entries(view.interfaceSides)) {
      const b = view.nodes[other];
      if (
        other === id ||
        !b ||
        !joiningConnects(dragged, sides) ||
        !insideTurned(b, this.#rotation(other), p)
      ) {
        continue;
      }
      const area = b.width * b.height;
      if (!best || area < best.area) {
        best = { id: other, area };
      }
    }
    return best?.id;
  }

  #nodeAt(p: Point): string | undefined {
    const view = this.#view;
    return this.#leaves().find((id) => {
      const b = view?.nodes[id];
      return b && insideTurned(b, this.#rotation(id), p);
    });
  }

  /** The smallest leaf under `p`, else the smallest container: where a line's end may go. */
  #elementAt(p: Point): string | undefined {
    const view = this.#view;
    if (!view) {
      return undefined;
    }
    const containers = new Set(view.containers);
    let best: { id: string; leaf: boolean; area: number } | undefined;
    for (const id of view.elements) {
      const b = view.nodes[id];
      if (!b || !insideTurned(b, this.#rotation(id), p)) {
        continue;
      }
      const leaf = !containers.has(id);
      const area = b.width * b.height;
      if (!best || (leaf && !best.leaf) || (leaf === best.leaf && area < best.area)) {
        best = { id, leaf, area };
      }
    }
    return best?.id;
  }

  /** The relationship whose ends can be dragged: the only thing selected, and in the text. */
  #reconnectable(): string | undefined {
    const view = this.#view;
    const { elements, relationships } = this.#selection;
    if (
      !view ||
      elements.length ||
      groupsOf(this.#selection).length ||
      decorationsOf(this.#selection).length ||
      relationships.length !== 1
    ) {
      return undefined;
    }
    const id = relationships[0]!;
    return view.ends[id] && (view.edges[id]?.points.length ?? 0) >= 2 ? id : undefined;
  }

  /**
   * Whether a move carries several nodes along: a group's, or the grabbed node is one of several
   * selected items.
   */
  #grouped(g: Gesture): boolean {
    // A sequence view places one lifeline at a time, by `order`.
    if (this.#sequence() || g.kind !== 'move' || g.decoration !== undefined) {
      return false;
    }
    if (g.group !== undefined) {
      return true;
    }
    const { elements } = this.#selection;
    return elements.length + groupsOf(this.#selection).length > 1 && elements.includes(g.id);
  }

  /**
   * The nodes a grouped move carries, each once: when the grabbed item is selected, the selected
   * elements and what is drawn in the selected groups; and the grabbed group's.
   */
  #carried(g: Extract<Gesture, { kind: 'move' }>): string[] {
    const view = this.#view;
    if (!view) {
      return [];
    }
    const out = new Set<string>();
    const add = (id: string) => {
      if (view.nodes[id]) {
        out.add(id);
      }
    };
    const addGroup = (id: string) => view.groups.find((d) => d.id === id)?.members.forEach(add);
    const sel = this.#selection;
    const groups = groupsOf(sel);
    if (g.group !== undefined ? groups.includes(g.group) : sel.elements.includes(g.id)) {
      sel.elements.forEach(add);
      groups.forEach(addGroup);
    }
    if (g.group !== undefined) {
      addGroup(g.group);
    } else {
      add(g.id);
    }
    return [...out];
  }

  /** The smallest group drawn at `p`. */
  #groupAt(p: Point): DrawnGroup | undefined {
    const view = this.#view;
    if (!view) {
      return undefined;
    }
    let best: { group: DrawnGroup; area: number } | undefined;
    for (const group of view.groups) {
      const b = view.nodes[group.node];
      if (!b || !inside(b, p)) {
        continue;
      }
      const area = b.width * b.height;
      if (!best || area < best.area) {
        best = { group, area };
      }
    }
    return best?.group;
  }

  /** The smallest decoration drawn at `p` of those in front (`front`) or of the boxes behind. */
  #decorationAt(p: Point, front: boolean): DrawnDecoration | undefined {
    let best: DrawnDecoration | undefined;
    const decorations = this.#view?.decorations ?? [];
    for (const d of decorations) {
      if (
        d.front === front &&
        !d.points.length &&
        inside(d.box, p) &&
        (!best || area(d.box) < area(best.box))
      ) {
        best = d;
      }
    }
    if (best || !front) {
      return best;
    }
    // An arrow is taken near its line, under a note, text or legend it runs into: the nearest
    // one, where two meet at a note.
    let nearest = 8 * this.#unitsPerPixel();
    for (const d of decorations) {
      for (let i = 1; i < d.points.length; i++) {
        const at = distanceToSegment(p, d.points[i - 1]!, d.points[i]!);
        if (at <= nearest) {
          nearest = at;
          best = d;
        }
      }
    }
    return best;
  }

  /** What an arrow dragged to `p` would end at: a note, text, box or legend, else an element. */
  #arrowTargetAt(p: Point): ArrowTarget | undefined {
    const front = this.#decorationAt(p, true);
    if (front && front.kind !== 'arrow') {
      return { decoration: front.index };
    }
    // A box is under what is drawn in it: an element inside it wins.
    const node = this.#nodeAt(p);
    if (node !== undefined) {
      return { element: node };
    }
    const box = this.#decorationAt(p, false);
    return box ? { decoration: box.index } : undefined;
  }

  /** The selected decoration when it is selected alone: an arrow, or one an arrow starts from. */
  #soleDecoration(): DrawnDecoration | undefined {
    const sel = this.#selection;
    const decorations = decorationsOf(sel);
    if (
      this.#sequence() ||
      decorations.length !== 1 ||
      sel.elements.length ||
      sel.relationships.length ||
      groupsOf(sel).length
    ) {
      return undefined;
    }
    return this.#decoration(decorations[0]!);
  }

  /** The box of what an arrow being drawn or reconnected would go to. */
  #arrowTargetBox(g: { target?: string; targetDecoration?: number }): Box | undefined {
    if (g.targetDecoration !== undefined) {
      return this.#decoration(g.targetDecoration)?.box;
    }
    return g.target === undefined ? undefined : this.#view?.nodes[g.target];
  }

  /** The decoration by its index, when it is drawn. */
  #decoration(index: number): DrawnDecoration | undefined {
    return this.#view?.decorations.find((d) => d.index === index);
  }

  /**
   * What a press at `p` on `node` (the node drawn there, if any) takes of what is drawn behind
   * the nodes: the smallest group or box there, unless the node is a leaf or a container no larger
   * than it (a group wins a tie with a box).
   */
  #behind(
    node: string | undefined,
    p: Point,
  ): { group: DrawnGroup } | { decoration: DrawnDecoration } | undefined {
    const view = this.#view;
    if (!view || (node !== undefined && !view.containers.includes(node))) {
      return undefined;
    }
    const n = node === undefined ? undefined : view.nodes[node];
    let best: { group: DrawnGroup } | { decoration: DrawnDecoration } | undefined;
    let least = n ? area(n) : Infinity;
    const group = this.#groupAt(p);
    const g = group && view.nodes[group.node];
    if (group && g && (n ? area(g) < least : true)) {
      best = { group };
      least = area(g);
    }
    const box = this.#decorationAt(p, false);
    if (box && (n || best ? area(box.box) < least : true)) {
      best = { decoration: box };
    }
    return best;
  }

  /**
   * What a band from `a` to `b` selects: the nodes whose (turned) boxes and the relationships
   * written in the text whose whole lines lie inside it.
   */
  #enclosed(a: Point, b: Point): Selection {
    const view = this.#view;
    if (!view) {
      return { elements: [], relationships: [], groups: [], decorations: [] };
    }
    const area = {
      x: Math.min(a.x, b.x),
      y: Math.min(a.y, b.y),
      width: Math.abs(b.x - a.x),
      height: Math.abs(b.y - a.y),
    };
    const elements = view.elements.filter((id) => {
      const box = view.nodes[id];
      if (!box) {
        return false;
      }
      const r = rotatedBounds(box, this.#rotation(id));
      return inside(area, r) && inside(area, { x: r.x + r.width, y: r.y + r.height });
    });
    const routeInside = (route: EdgeRoute | undefined) =>
      !!route?.points.length && route.points.every((p) => inside(area, p));
    const relationships = Object.keys(view.ends).filter((id) => {
      if (view.edges[id]) {
        return routeInside(view.edges[id]);
      }
      // A line drawn as connectors: each part it has, the short line and the connector, is inside.
      const parts = [`connector:source:${id}`, `connector:target:${id}`].filter(
        (part) => view.nodes[part],
      );
      return (
        parts.length > 0 &&
        parts.every((part) => {
          const box = view.nodes[part]!;
          return (
            routeInside(view.edges[part]) &&
            inside(area, box) &&
            inside(area, { x: box.x + box.width, y: box.y + box.height })
          );
        })
      );
    });
    const groups = view.groups
      .filter((g) => {
        const box = view.nodes[g.node];
        return (
          !!box &&
          inside(area, box) &&
          inside(area, { x: box.x + box.width, y: box.y + box.height })
        );
      })
      .map((g) => g.id);
    const decorations = view.decorations
      .filter(
        (d) =>
          inside(area, d.box) &&
          inside(area, { x: d.box.x + d.box.width, y: d.box.y + d.box.height }),
      )
      .map((d) => d.index);
    return { elements, relationships, groups, decorations };
  }

  /** The selection a band shows while dragged and makes when let go. */
  #banded(g: Extract<Gesture, { kind: 'band' }>): Selection {
    const add = this.#enclosed(g.start, g.at);
    return g.extend ? united(this.#selection, add) : add;
  }

  #moved(g: Extract<Gesture, { kind: 'move' }>): Box | undefined {
    // On an axis it lines up on, by the guides' shift; otherwise on the grid, with one shown.
    const place = (v: number, shift: number | undefined) =>
      shift !== undefined ? v + shift : g.loose ? v : snap(v, this.#grid);
    if (g.decoration !== undefined) {
      // Where it is let go, lined up or on the grid.
      const d = this.#decoration(g.decoration);
      if (!d) {
        return undefined;
      }
      const { box } = d;
      return {
        ...box,
        x: place(box.x + g.delta.x, g.aligned?.dx),
        y: place(box.y + g.delta.y, g.aligned?.dy),
      };
    }
    const b = this.#view?.nodes[g.id];
    if (!b) {
      return undefined;
    }
    // A drop placed by its neighbours goes where the layout puts it, so only a plain one snaps.
    const x = b.x + g.delta.x;
    // A lifeline's head moves sideways only: its place among the others is all a drop changes.
    if (this.#sequence()) {
      return { ...b, x };
    }
    const y = b.y + g.delta.y;
    return g.freeform
      ? { ...b, x: place(x, g.aligned?.dx), y: place(y, g.aligned?.dy) }
      : { ...b, x, y };
  }

  /**
   * The box a move drags before any snap: the decoration's, the grabbed node's turned box, or the
   * box around everything a grouped move carries.
   */
  #draggedBounds(g: Extract<Gesture, { kind: 'move' }>): Box | undefined {
    const view = this.#view;
    if (!view) {
      return undefined;
    }
    const shifted = (b: Box): Box => ({ ...b, x: b.x + g.delta.x, y: b.y + g.delta.y });
    if (g.decoration !== undefined) {
      const d = this.#decoration(g.decoration);
      return d && shifted(d.box);
    }
    if (!this.#grouped(g)) {
      const b = view.nodes[g.id];
      return b && shifted(rotatedBounds(b, this.#rotation(g.id)));
    }
    const boxes = this.#carried(g).flatMap((id) => {
      const b = view.nodes[id];
      return b ? [rotatedBounds(b, this.#rotation(id))] : [];
    });
    if (g.group !== undefined && view.nodes[g.id]) {
      boxes.push(view.nodes[g.id]!);
    }
    if (!boxes.length) {
      return undefined;
    }
    const left = Math.min(...boxes.map((b) => b.x));
    const top = Math.min(...boxes.map((b) => b.y));
    const right = Math.max(...boxes.map((b) => b.x + b.width));
    const bottom = Math.max(...boxes.map((b) => b.y + b.height));
    return shifted({ x: left, y: top, width: right - left, height: bottom - top });
  }

  /**
   * What a move's boxes can line up with: the other nodes drawn, not
   * those it carries or anything inside them, ports, adornments, elements on an edge or a line, or
   * a table's rows; and the other decorations.
   */
  #guideTargets(g: Extract<Gesture, { kind: 'move' }>): Box[] {
    const view = this.#view;
    if (!view) {
      return [];
    }
    // What moves, with what is inside it: an id that goes on from one of these after a '.'.
    const moving = new Set(
      g.decoration !== undefined ? [] : this.#grouped(g) ? this.#carried(g) : [g.id],
    );
    const moves = (id: string) => {
      for (let at = id; ; ) {
        if (moving.has(at)) {
          return true;
        }
        const dot = at.lastIndexOf('.');
        if (dot < 0) {
          return false;
        }
        at = at.slice(0, dot);
      }
    };
    const attached = new Set(view.attached);
    const out: Box[] = [];
    for (const id of view.elements) {
      if (moves(id) || attached.has(id) || id in view.ports || id in view.rowTables) {
        continue;
      }
      if (id.startsWith('~')) {
        continue;
      }
      const b = view.nodes[id];
      if (b) {
        out.push(rotatedBounds(b, this.#rotation(id)));
      }
    }
    // Not the dragged decoration, nor one placed by what moves: it goes with them. Nor an arrow:
    // its box is not drawn, and it follows what it joins.
    for (const d of view.decorations) {
      if (d.index !== g.decoration && d.kind !== 'arrow' && !d.follows.some(moves)) {
        out.push(d.box);
      }
    }
    return out;
  }

  /**
   * The box of the decoration or node a move grabbed, where the pointer puts it before any snap
   * (`#moved` is where it lands).
   */
  #draggedAnchor(g: Extract<Gesture, { kind: 'move' }>): Box | undefined {
    const b =
      g.decoration !== undefined ? this.#decoration(g.decoration)?.box : this.#view?.nodes[g.id];
    return b && { ...b, x: b.x + g.delta.x, y: b.y + g.delta.y };
  }

  /**
   * Where the move lines up now, and the guides it shows: on an axis with no
   * guide the drop goes on the grid, which moves the guides of the other axis along with it.
   */
  #align(g: Extract<Gesture, { kind: 'move' }>, index: GuideIndex): GuideSnap | undefined {
    const bounds = this.#draggedBounds(g);
    if (!bounds) {
      return undefined;
    }
    const reach = GUIDE_REACH * this.#unitsPerPixel();
    // Without a grid the box lands where it snaps: one call gives the shift and the guides.
    if (this.#grid <= 0) {
      return index.snap(bounds, reach);
    }
    const shift = index.shift(bounds, reach);
    const vertical = shift.dx !== undefined;
    const horizontal = shift.dy !== undefined;
    if (!vertical && !horizontal) {
      return { guides: [] };
    }
    let landed: Box = { ...bounds, x: bounds.x + (shift.dx ?? 0), y: bounds.y + (shift.dy ?? 0) };
    if (vertical !== horizontal) {
      const raw = this.#draggedAnchor(g);
      const placed = this.#moved({ ...g, aligned: { ...shift, guides: [] } });
      if (raw && placed) {
        landed = { ...bounds, x: bounds.x + placed.x - raw.x, y: bounds.y + placed.y - raw.y };
      }
    }
    return { ...shift, guides: index.guides(landed, vertical, horizontal) };
  }

  /** A host that evaluates hints asynchronously can repaint just the current drag. */
  refreshDropHint(): void {
    if (this.#gesture.kind === 'move') {
      this.#drawOverlay();
    }
  }

  // A cancelled drag or replacement drawing invalidates the targets of a move.
  #cancelMove(): void {
    if (this.#gesture.kind === 'move' || this.#gesture.kind === 'press') {
      this.#gesture = { kind: 'idle' };
      this.#dropGuides();
    }
  }

  /** Lets go of the move's guide index, if it has one. */
  #dropGuides(): void {
    this.#guideIndex?.dispose();
    this.#guideIndex = undefined;
  }

  /** A node's turn: degrees clockwise about its centre (0 when upright). */
  #rotation(id: string): number {
    return this.#view?.rotations?.[id] ?? 0;
  }

  /** Diagram units per screen pixel. */
  #unitsPerPixel(): number {
    const a = this.#svg.getScreenCTM()?.a;
    return a ? 1 / a : 1;
  }

  /** The one selected node, when it can be resized. */
  #resizable(): string | undefined {
    const view = this.#view;
    const sel = this.#selection;
    if (
      !view ||
      sel.elements.length !== 1 ||
      sel.relationships.length ||
      groupsOf(sel).length ||
      decorationsOf(sel).length
    ) {
      return undefined;
    }
    const id = sel.elements[0]!;
    // A container's `size` is the least it takes: a layout keeps it round its children.
    return view.nodes[id] ? id : undefined;
  }

  /** The one selected leaf node, when it can be turned (not in sequence views). */
  #rotatable(): string | undefined {
    const view = this.#view;
    const sel = this.#selection;
    if (
      !view ||
      view.algorithm === 'sequence' ||
      sel.elements.length !== 1 ||
      sel.relationships.length ||
      groupsOf(sel).length ||
      decorationsOf(sel).length
    ) {
      return undefined;
    }
    const id = sel.elements[0]!;
    return view.nodes[id] && !view.containers.includes(id) ? id : undefined;
  }

  #rotateHandle(): { id: string; at: Point } | undefined {
    const id = this.#rotatable();
    if (id === undefined) {
      return undefined;
    }
    const reach = ROTATE_REACH * Math.max(1, this.#unitsPerPixel());
    return { id, at: rotateHandle(this.#view!.nodes[id]!, this.#rotation(id), reach) };
  }

  #bendable(): string | undefined {
    const sel = this.#selection;
    if (
      this.#view?.algorithm !== 'fixed' ||
      sel.relationships.length !== 1 ||
      sel.elements.length ||
      groupsOf(sel).length ||
      decorationsOf(sel).length
    ) {
      return undefined;
    }
    return (this.#view.edges[sel.relationships[0]!]?.points.length ?? 0) >= 2
      ? sel.relationships[0]
      : undefined;
  }

  #resized(g: Extract<Gesture, { kind: 'resize' }>): Box | undefined {
    const b = this.#view?.nodes[g.id];
    if (!b || !g.moved) {
      return undefined;
    }
    return resizedBox(b, this.#rotation(g.id), g.handle, g.start, g.at, g.keep, {
      step: this.#grid,
      fixed: this.#view!.algorithm === 'fixed',
    });
  }

  #turned(g: Extract<Gesture, { kind: 'rotate' }>): number | undefined {
    const b = this.#view?.nodes[g.id];
    if (!b || !g.moved) {
      return undefined;
    }
    return turned(b, this.#rotation(g.id), g.start, g.at);
  }

  /**
   * The points of a line whose inner points are its bends: all of them, or a `perpendicular`
   * line's without the stubs the layout adds at its ends, which are not bends. They are the line
   * as routed, before it was drawn aside from lines on its track (`routed`), so a drag writes
   * the bends it was given.
   */
  #bendablePart(id: string): Point[] {
    const route = this.#view?.edges[id];
    if (!route) {
      return [];
    }
    const points = writtenPoints(route);
    return route.stubs && points.length >= 4 ? points.slice(1, -1) : [...points];
  }

  /** The route with the held bend point where the pointer is (or gone, if it lies straight). */
  #bent(g: Extract<Gesture, { kind: 'bend' }>): Point[] | undefined {
    const route = this.#view?.edges[g.id];
    if (!route || !g.moved) {
      return undefined;
    }
    const points = this.#bendablePart(g.id);
    const at = { x: snap(g.at.x, this.#grid), y: snap(g.at.y, this.#grid) };
    const i = g.insert ? g.handle + 1 : g.handle;
    if (g.insert) {
      points.splice(i, 0, at);
    } else if (i > 0 && i < points.length - 1) {
      points[i] = at;
    } else {
      return undefined;
    }
    if (distanceToSegment(at, points[i - 1]!, points[i + 1]!) <= STRAIGHTEN) {
      points.splice(i, 1);
    }
    return points;
  }

  static #hit(target: EventTarget | null, cls: 'dd-node' | 'dd-edge'): string | undefined {
    return (target as Element | null)?.closest?.(`.${cls}`)?.getAttribute('data-id') ?? undefined;
  }

  // ── Pointer gestures ──

  // A handle's gesture captures the pointer on the drawing, not on the handle: the overlay is
  // drawn again as the pointer moves, which removes the handle and its capture with it, and the
  // release outside the drawing was then lost (a resize dragged past its edge did nothing).
  #onPointerDown(e: PointerEvent): void {
    if (this.#editor) {
      return;
    }
    this.focus();
    const p = this.#toSvg(e);
    const target = e.target as Element;
    const grip = Number(target.getAttribute('data-handle'));
    const resizing = target.classList.contains('dd-resize') && this.#resizable();
    const bending = target.classList.contains('dd-bend') && this.#bendable();
    if (resizing || bending) {
      this.#gesture = resizing
        ? { kind: 'resize', id: resizing, handle: grip, start: p, at: p, moved: false, keep: false }
        : {
            kind: 'bend',
            id: bending as string,
            handle: grip,
            insert: target.classList.contains('add'),
            start: p,
            at: p,
            moved: false,
          };
      this.#svg.setPointerCapture?.(e.pointerId);
      return;
    }
    const rotating = target.classList.contains('dd-rotate') && this.#rotatable();
    if (rotating) {
      this.#gesture = { kind: 'rotate', id: rotating, start: p, at: p, moved: false };
      this.#svg.setPointerCapture?.(e.pointerId);
      return;
    }
    if (target.classList.contains('dd-handle')) {
      const decoration = target.getAttribute('data-decoration');
      this.#gesture =
        decoration === null
          ? { kind: 'connect', from: target.getAttribute('data-for')!, to: p }
          : { kind: 'connect', from: '', to: p, fromDecoration: Number(decoration) };
      this.#svg.setPointerCapture?.(e.pointerId);
      this.#drawOverlay();
      return;
    }
    if (target.classList.contains('dd-end')) {
      const arrow = target.getAttribute('data-arrow');
      this.#gesture = {
        kind: 'reconnect',
        id: target.getAttribute('data-for') ?? '',
        end: target.getAttribute('data-end') as End,
        start: p,
        to: p,
        moved: false,
        ...(arrow === null ? {} : { arrow: Number(arrow) }),
      };
      this.#svg.setPointerCapture?.(e.pointerId);
      this.#drawOverlay();
      return;
    }
    // Notes, text and legends are drawn over everything.
    const front = this.#decorationAt(p, true);
    const node = front ? undefined : DiagramCanvas.#hit(target, 'dd-node');
    const edge = front ? undefined : DiagramCanvas.#hit(target, 'dd-edge');
    const seq = this.#sequence();
    if (seq && !node && !front) {
      // Past the heads: a selected message's ends, then the steps, then the lifelines.
      const unselect = (): void => {
        if (isEmpty(this.#selection)) {
          return;
        }
        this.#selection = { elements: [], relationships: [] };
        this.#emit('dd-select', { selection: this.#selection });
      };
      const m = this.#selectedMessage();
      if (m && target.classList.contains('dd-step-end')) {
        const end = target.getAttribute('data-end') as End;
        this.#gesture = { kind: 'step-end', line: m.line, end, start: p, at: p, moved: false };
        this.#svg.setPointerCapture?.(e.pointerId);
        return;
      }
      const line = stepAt(seq, p, 2 * this.#unitsPerPixel());
      if (line !== undefined) {
        unselect();
        this.#pickStep(seq.lines[line]!.row);
        const movable = movableStepGaps(seq.lines, line);
        this.#gesture = { kind: 'step-move', line, movable, start: p, at: p, moved: false };
        this.#drawOverlay();
        return;
      }
      const lifeline = lifelineAt(seq, this.#view!.nodes, p, 15 * this.#unitsPerPixel());
      if (lifeline !== undefined) {
        unselect();
        this.#pickStep(undefined);
        this.#gesture = {
          kind: 'step-add',
          from: lifeline,
          gap: nearestGap(seq, p.y),
          start: p,
          at: p,
          moved: false,
        };
        this.#drawOverlay();
        return;
      }
    }
    const sel = this.#selection;
    // Shift, or ⌘ on macOS and Ctrl elsewhere, adds an item to the selection or takes it out.
    const extend = e.shiftKey || e.metaKey || e.ctrlKey;
    const back = front || edge !== undefined ? undefined : this.#behind(node, p);
    const decoration = front ?? (back && 'decoration' in back ? back.decoration : undefined);
    const group = back && 'group' in back ? back.group : undefined;
    if (decoration) {
      const index = decoration.index;
      const decorations = decorationsOf(sel);
      const has = decorations.includes(index);
      let now = sel;
      if (extend) {
        now = {
          ...sel,
          decorations: has ? decorations.filter((x) => x !== index) : [...decorations, index],
        };
        this.#select(now);
      } else if (!has) {
        now = { elements: [], relationships: [], decorations: [index] };
        this.#select(now);
      }
      const several =
        decorationsOf(now).length > 1 ||
        now.elements.length > 0 ||
        now.relationships.length > 0 ||
        groupsOf(now).length > 0;
      this.#gesture = {
        kind: 'press',
        id: '',
        start: p,
        narrow: has && several && !extend,
        decoration: index,
        extend,
        ...(extend ? { before: sel } : {}),
      };
    } else if (group) {
      const groups = groupsOf(sel);
      const has = groups.includes(group.id);
      let now = sel;
      if (extend) {
        now = {
          ...sel,
          groups: has ? groups.filter((x) => x !== group.id) : [...groups, group.id],
        };
        this.#select(now);
      } else if (!has) {
        now = { elements: [], relationships: [], groups: [group.id] };
        this.#select(now);
      }
      const several =
        groupsOf(now).length > 1 ||
        now.elements.length > 0 ||
        now.relationships.length > 0 ||
        decorationsOf(now).length > 0;
      this.#gesture = {
        kind: 'press',
        id: group.node,
        start: p,
        narrow: has && several && !extend,
        group: group.id,
      };
    } else if (node) {
      const has = sel.elements.includes(node);
      let now = sel;
      if (extend) {
        now = {
          ...sel,
          elements: has ? sel.elements.filter((x) => x !== node) : [...sel.elements, node],
        };
        this.#select(now);
      } else if (!has) {
        now = { elements: [node], relationships: [] };
        this.#select(now);
      }
      const several =
        now.elements.length > 1 ||
        now.relationships.length > 0 ||
        groupsOf(now).length > 0 ||
        decorationsOf(now).length > 0;
      this.#gesture = { kind: 'press', id: node, start: p, narrow: has && several && !extend };
    } else if (edge) {
      const has = sel.relationships.includes(edge);
      this.#select(
        extend
          ? {
              ...sel,
              relationships: has
                ? sel.relationships.filter((x) => x !== edge)
                : [...sel.relationships, edge],
            }
          : { elements: [], relationships: [edge] },
      );
    } else {
      // Empty canvas: a click clears the selection, a drag draws a band.
      if (!extend) {
        this.#select({ elements: [], relationships: [] });
      }
      this.#gesture = { kind: 'band', start: p, at: p, moved: false, extend };
    }
  }

  #onPointerMove(e: PointerEvent): void {
    const p = this.#toSvg(e);
    const g = this.#gesture;
    if (g.kind === 'press' || g.kind === 'move') {
      // A box drawn around elements goes with them: a drag from inside it draws a band, as on
      // empty canvas.
      if (g.decoration !== undefined && !this.#decoration(g.decoration)?.movable) {
        if (g.kind !== 'press' || Math.hypot(p.x - g.start.x, p.y - g.start.y) < DRAG_THRESHOLD) {
          return;
        }
        this.#svg.setPointerCapture?.(e.pointerId);
        this.#gesture = { kind: 'band', start: g.start, at: p, moved: true, extend: !!g.extend };
        // The press toggled the box; a band adds only what it encloses, as from empty canvas.
        if (g.before) {
          this.#select(g.before);
        }
        this.#drawOverlay();
        return;
      }
      const delta = { x: p.x - g.start.x, y: p.y - g.start.y };
      if (g.kind === 'press') {
        if (Math.hypot(delta.x, delta.y) < DRAG_THRESHOLD) {
          return;
        }
        // Capture only once a drag starts, so clicks and double-clicks keep their real target.
        this.#svg.setPointerCapture?.(e.pointerId);
      }
      const next: Gesture = { kind: 'move', id: g.id, start: g.start, delta, freeform: true };
      if (g.group !== undefined) {
        next.group = g.group;
      }
      if (g.decoration !== undefined) {
        next.decoration = g.decoration;
      }
      // A plain drop stays where it is let go; Alt asks for a placement by the neighbours. A group
      // always lands where it is let go: its nodes keep their places relative to each other.
      next.freeform = !e.altKey || this.#grouped(next);
      // A ball or a socket over another one joins it, rather than going into a container. Else
      // over another box that can hold one it goes in; off the one it is drawn in, out (see reparentTarget).
      const view = this.#view;
      const free = view !== undefined && !this.#grouped(next) && g.decoration === undefined;
      const onto = free ? this.#joinableAt(g.id, p) : undefined;
      const target =
        onto ??
        (free && view ? reparentTarget(view, g.id, p, (id) => this.#rotation(id)) : undefined);
      if (target !== undefined) {
        next.target = target;
      }
      if (onto !== undefined) {
        next.join = true;
      }
      // A plain drop lines up with its neighbours, unless ⌘/Ctrl is held or it joins an
      // interface. A lifeline's head goes by its order, not by where it is let go.
      if (g.kind === 'press') {
        this.#dropGuides();
      }
      if (e.metaKey || e.ctrlKey) {
        next.loose = true;
      } else if (
        this.#guides &&
        // Into or out of a container the layout places it, except in a fixed view.
        (target === undefined || (!next.join && view?.algorithm === 'fixed')) &&
        next.freeform &&
        !this.#sequence()
      ) {
        if (this.#guideIndex === undefined) {
          this.#guideIndex = this.guideIndex(this.#guideTargets(next)) ?? null;
        }
        const aligned = this.#guideIndex && this.#align(next, this.#guideIndex);
        if (aligned) {
          next.aligned = aligned;
        }
      }
      this.#gesture = next;
      this.#drawOverlay();
    } else if (g.kind === 'band') {
      if (!g.moved) {
        if (Math.hypot(p.x - g.start.x, p.y - g.start.y) < DRAG_THRESHOLD) {
          return;
        }
        this.#svg.setPointerCapture?.(e.pointerId);
      }
      this.#gesture = { ...g, at: p, moved: true };
      this.#drawOverlay();
    } else if (g.kind === 'resize' || g.kind === 'bend' || g.kind === 'rotate') {
      if (!g.moved && Math.hypot(p.x - g.start.x, p.y - g.start.y) < DRAG_THRESHOLD) {
        return;
      }
      // A resize keeps the proportions its preview last showed, even if Shift is let go first.
      const keep = g.kind === 'resize' && (e.type === 'pointerup' && g.moved ? g.keep : e.shiftKey);
      this.#gesture =
        g.kind === 'resize' ? { ...g, at: p, moved: true, keep } : { ...g, at: p, moved: true };
      this.#drawOverlay();
    } else if (g.kind === 'connect') {
      const { target: _target, targetDecoration: _decoration, ...rest } = g;
      let to: { target?: string; targetDecoration?: number } = {};
      if (g.fromDecoration !== undefined) {
        // From a decoration: an arrow to an element or another decoration.
        const t = this.#arrowTargetAt(p);
        if (t && 'element' in t) {
          to = { target: t.element };
        } else if (t && t.decoration !== g.fromDecoration) {
          to = { targetDecoration: t.decoration };
        }
      } else {
        // From an element: a relationship to another element, or an arrow to a decoration.
        const front = this.#decorationAt(p, true);
        const target = this.#nodeAt(p);
        const box = target === undefined ? this.#decorationAt(p, false) : undefined;
        if (front && front.kind !== 'arrow') {
          to = { targetDecoration: front.index };
        } else if (target !== undefined && target !== g.from) {
          to = { target };
        } else if (box) {
          to = { targetDecoration: box.index };
        }
      }
      this.#gesture = { ...rest, to: p, ...to };
      this.#drawOverlay();
    } else if (g.kind === 'step-move' || g.kind === 'step-add' || g.kind === 'step-end') {
      if (!g.moved) {
        if (Math.hypot(p.x - g.start.x, p.y - g.start.y) < DRAG_THRESHOLD) {
          return;
        }
        this.#svg.setPointerCapture?.(e.pointerId);
      }
      const seq = this.#sequence();
      if (!seq) {
        return;
      }
      if (g.kind === 'step-move') {
        const gap = moveGap(seq, g.line, g.movable, p.y);
        this.#gesture = { ...g, at: p, moved: true };
        delete this.#gesture.gap;
        if (gap !== undefined) {
          this.#gesture.gap = gap;
        }
      } else {
        const target = lifelineAt(seq, this.#view!.nodes, p, 15 * this.#unitsPerPixel());
        const free = target !== undefined && !(g.kind === 'step-add' && target === g.from);
        const { target: _target, ...rest } = g;
        this.#gesture = { ...rest, at: p, moved: true, ...(free ? { target } : {}) };
      }
      this.#drawOverlay();
    } else if (g.kind === 'reconnect') {
      // As for a bend: a click on an end handle is no drop on what lies under it (a port beside it).
      if (!g.moved && Math.hypot(p.x - g.start.x, p.y - g.start.y) < DRAG_THRESHOLD) {
        return;
      }
      if (g.arrow !== undefined) {
        const { target: _target, targetDecoration: _decoration, ...rest } = g;
        // Not onto the other end, nor an element when the other end is one: neither could be
        // drawn.
        const ends = this.#view?.decorations.find((d) => d.index === g.arrow)?.ends;
        const other = ends?.length === 2 ? ends[g.end === 'source' ? 1 : 0] : undefined;
        const found = this.#arrowTargetAt(p);
        const t =
          found === undefined ||
          other === undefined ||
          (!sameTarget(found, other) && ('decoration' in found || 'decoration' in other))
            ? found
            : undefined;
        this.#gesture = {
          ...rest,
          to: p,
          moved: true,
          ...(t === undefined
            ? {}
            : 'element' in t
              ? { target: t.element }
              : { targetDecoration: t.decoration }),
        };
        this.#drawOverlay();
        return;
      }
      // A port near the pointer first; see reconnects for where an end may not go.
      const view = this.#view;
      const ends = view?.ends[g.id];
      const ports = view?.ports ?? {};
      const target =
        (view &&
          portAt(
            ports,
            view.nodes,
            (id) => this.#rotation(id),
            p,
            PORT_REACH * this.#unitsPerPixel(),
          )) ??
        this.#elementAt(p);
      const free =
        target !== undefined &&
        ends !== undefined &&
        (g.end === 'source'
          ? reconnects(target, ends.source, ends.target, ports)
          : reconnects(target, ends.target, ends.source, ports));
      this.#gesture = {
        kind: 'reconnect',
        id: g.id,
        end: g.end,
        start: g.start,
        to: p,
        moved: true,
        ...(free ? { target } : {}),
      };
      this.#drawOverlay();
    }
  }

  #onPointerUp(e: PointerEvent): void {
    this.#onPointerMove(e);
    const g = this.#gesture;
    this.#gesture = { kind: 'idle' };
    this.#dropGuides();
    if (g.kind === 'move' && g.decoration !== undefined) {
      const box = this.#moved(g);
      const from = this.#decoration(g.decoration)?.box;
      if (box && from && (box.x !== from.x || box.y !== from.y)) {
        this.#emit('dd-move-decoration', { index: g.decoration, at: { x: box.x, y: box.y } });
      }
    } else if (g.kind === 'move' && this.#grouped(g)) {
      const box = this.#moved(g);
      const from = this.#view?.nodes[g.id];
      // A copy: applying the move renders the view again, which can change the selection.
      const ids = this.#carried(g);
      if (box && from && ids.length && (box.x !== from.x || box.y !== from.y)) {
        this.#emit('dd-move', { ids, offset: { x: box.x - from.x, y: box.y - from.y } });
      }
    } else if (g.kind === 'move') {
      const box = this.#moved(g);
      if (box && g.join && g.target !== undefined) {
        this.#emit('dd-join', { dropped: g.id, onto: g.target });
      } else if (box && g.target !== undefined) {
        this.#emit('dd-reparent', { id: g.id, parent: g.target, box, freeform: g.freeform });
      } else if (box) {
        this.#emit('dd-drop', { id: g.id, box, freeform: g.freeform });
      }
    } else if (g.kind === 'press' && g.narrow) {
      this.#select(
        g.decoration !== undefined
          ? { elements: [], relationships: [], decorations: [g.decoration] }
          : g.group !== undefined
            ? { elements: [], relationships: [], groups: [g.group] }
            : { elements: [g.id], relationships: [] },
      );
    } else if (g.kind === 'band' && g.moved) {
      this.#select(this.#banded(g));
    } else if (
      g.kind === 'connect' &&
      (g.fromDecoration !== undefined || g.targetDecoration !== undefined)
    ) {
      const to = arrowTargetOf(g);
      if (to) {
        const from: ArrowTarget =
          g.fromDecoration !== undefined ? { decoration: g.fromDecoration } : { element: g.from };
        this.#emit('dd-draw-arrow', { from, to });
      }
    } else if (g.kind === 'connect' && g.target !== undefined) {
      this.#emit('dd-connect', { source: g.from, target: g.target });
    } else if (g.kind === 'resize') {
      const box = this.#resized(g);
      if (box) {
        this.#emit('dd-resize', { id: g.id, box });
      }
      // The overlay is drawn again below, which replaces the corner under the pointer, so the
      // browser sends no click or dblclick for it: a double-click is told apart here instead.
      const tap = this.#gripTap;
      if (g.moved) {
        this.#gripTap = undefined;
      } else if (tap && tap.id === g.id && e.timeStamp - tap.time < DOUBLE_TAP_MS) {
        this.#gripTap = undefined;
        this.#emit('dd-fit', { id: g.id });
      } else {
        this.#gripTap = { id: g.id, time: e.timeStamp };
      }
    } else if (g.kind === 'rotate') {
      const degrees = this.#turned(g);
      if (degrees !== undefined && degrees !== this.#rotation(g.id)) {
        this.#emit('dd-rotate', { id: g.id, degrees });
      }
    } else if (g.kind === 'bend') {
      const route = this.#bent(g);
      if (route) {
        this.#emit('dd-reroute', { id: g.id, points: route.slice(1, -1) });
      }
    } else if (g.kind === 'reconnect' && g.arrow !== undefined && g.moved) {
      const onto = arrowTargetOf(g);
      if (onto) {
        this.#emit('dd-reconnect-arrow', { index: g.arrow, end: g.end, onto });
      }
    } else if (g.kind === 'reconnect' && g.target !== undefined) {
      this.#emit('dd-reconnect', { id: g.id, end: g.end, element: g.target });
    } else if (g.kind === 'step-move' && g.moved && g.gap !== undefined) {
      const gesture: StepGesture = { kind: 'move', line: g.line, gap: g.gap };
      this.#emit('dd-step', { gesture });
    } else if (g.kind === 'step-add' && g.moved && g.target !== undefined && g.gap !== undefined) {
      const gesture: StepGesture = { kind: 'add', gap: g.gap, from: g.from, to: g.target };
      this.#emit('dd-step', { gesture });
    } else if (g.kind === 'step-end' && g.moved && g.target !== undefined) {
      const row = this.#sequence()?.lines[g.line]?.row;
      if (row !== undefined) {
        const gesture: StepGesture = { kind: 'reconnect', row, end: g.end, to: g.target };
        this.#emit('dd-step', { gesture });
      }
    }
    this.#drawOverlay();
  }

  // ── Inline rename ──

  editLabel(): void {
    this.#startEditing();
  }

  #startEditing(e?: MouseEvent): void {
    const view = this.#view;
    if (!view) {
      return;
    }
    // A double-click on a resize corner fits the node (told apart in #onPointerUp), never renames.
    if (e?.target instanceof Element && e.target.classList.contains('dd-resize')) {
      return;
    }
    const node = e ? DiagramCanvas.#hit(e.target, 'dd-node') : this.#selection.elements[0];
    const edge = e ? DiagramCanvas.#hit(e.target, 'dd-edge') : this.#selection.relationships[0];
    let at: Box | undefined;
    let value = '';
    let commit: (v: string) => void;
    let multiline = false;
    if (node && view.nodes[node]) {
      multiline = true;
      at = this.#toLocal(view.nodes[node]);
      value = this.nameOf(node);
      commit = (v) => {
        // An emptied name is an empty label (`""`): the element has no name of its own.
        if (v.trim() !== value) {
          this.#emit('dd-rename', { id: node, name: v.trim() });
        }
      };
    } else if (edge && routesOf(view, edge).length) {
      // A line drawn as connectors is relabelled at its first part, which has its label.
      const route = routesOf(view, edge)[0]!;
      const anchor = route.label ?? labelAnchor(route.points);
      if (!anchor) {
        return;
      }
      at = this.#toLocal(anchor);
      value = this.labelOf(edge);
      commit = (v) => {
        if (v.trim() !== value) {
          this.#emit('dd-relabel', { id: edge, label: v.trim() || undefined });
        }
      };
    } else {
      return;
    }
    // Enter commits either field. Shift+Enter inserts a line break in a shape's name.
    const input = multiline
      ? Object.assign(document.createElement('textarea'), {
          className: 'inline-edit',
          value,
          rows: 1,
        })
      : Object.assign(document.createElement('input'), { className: 'inline-edit', value });
    input.setAttribute('aria-label', node ? 'Element name' : 'Relationship label');
    Object.assign(input.style, {
      left: `${at.x}px`,
      top: `${at.y + at.height / 2 - 14}px`,
      width: `${Math.max(120, at.width)}px`,
    });
    // The field grows with its lines, down from where a one-line field would sit.
    const fit = () => {
      if (!(input instanceof HTMLTextAreaElement)) {
        return;
      }
      input.style.height = 'auto';
      input.style.height = `${input.scrollHeight + 4}px`;
    };
    let done = false;
    const finish = (save: boolean) => {
      if (done) {
        return;
      }
      done = true;
      if (save) {
        commit(input.value);
      }
      input.remove();
      this.#editor = undefined;
      this.focus();
    };
    input.onkeydown = (ev) => {
      ev.stopPropagation();
      if (ev.key === 'Enter' && !ev.isComposing && !ev.shiftKey) {
        ev.preventDefault();
        finish(true);
      }
      if (ev.key === 'Escape') {
        finish(false);
      }
    };
    input.addEventListener('input', fit);
    input.addEventListener('blur', () => finish(true));
    this.shadowRoot!.append(input);
    this.#editor = input;
    fit();
    input.focus();
    input.select();
  }

  // ── Keys ──

  #onKeyDown(e: KeyboardEvent): void {
    if (this.#editor) {
      return;
    }
    const mod = e.metaKey || e.ctrlKey;
    if (mod && e.key.toLowerCase() === 'z') {
      e.preventDefault();
      this.#emit(e.shiftKey ? 'dd-redo' : 'dd-undo');
    } else if (mod && e.key.toLowerCase() === 'a') {
      e.preventDefault();
      this.selectAll();
    } else if (mod && e.key.toLowerCase() === 'y') {
      e.preventDefault();
      this.#emit('dd-redo');
    } else if (
      (e.key === 'Delete' || e.key === 'Backspace') &&
      this.#step !== undefined &&
      this.#sequence()
    ) {
      e.preventDefault();
      const gesture: StepGesture = { kind: 'remove', row: this.#step };
      this.#pickStep(undefined);
      this.#emit('dd-step', { gesture });
    } else if (e.key === 'Delete' || e.key === 'Backspace') {
      const sel = this.#selection;
      if (!isEmpty(sel)) {
        e.preventDefault();
        this.#emit('dd-delete', { selection: sel });
        this.#select({ elements: [], relationships: [] });
      }
    } else if (e.key === 'F2') {
      // Rename Element: the app asks for the selected element's new name.
      e.preventDefault();
      this.#emit('dd-rename-element');
    } else if (e.key === 'Escape') {
      this.#gesture = { kind: 'idle' };
      this.#dropGuides();
      this.#select({ elements: [], relationships: [] });
      this.#pickStep(undefined);
    }
  }

  // ── Backdrop ──

  /**
   * With the grid shown: the drawing's background spread over the whole canvas, and the grid's
   * dots on it, both under the drawing (whose own background is hidden).
   */
  #drawBackdrop(): void {
    const view = this.#view;
    const ctm = this.#svg.getScreenCTM();
    const shown = this.#grid > 0 && !!view && !!ctm;
    this.#svg.classList.toggle('gridded', shown);
    if (!shown) {
      this.#backdrop.innerHTML = '';
      return;
    }
    // The canvas's whole scrollable area, in diagram units.
    const host = this.getBoundingClientRect();
    const left = host.left + this.clientLeft - this.scrollLeft;
    const top = host.top + this.clientTop - this.scrollTop;
    const inverse = ctm.inverse();
    const from = new DOMPoint(left, top).matrixTransform(inverse);
    const to = new DOMPoint(
      left + Math.max(this.scrollWidth, this.clientWidth),
      top + Math.max(this.scrollHeight, this.clientHeight),
    ).matrixTransform(inverse);
    const background = this.#scene.querySelector('.dd-background')?.getAttribute('fill');
    const px = this.#unitsPerPixel();
    const dots = gridDots(this.#grid, px);
    // On a dark background the dots are light; either way faint, so the drawing stays in front.
    const dark = this.classList.contains('night');
    const pageDark = !!background && isDark(background);
    this.toggleAttribute(
      'contrast',
      pageDark !== dark ||
        (!!background && !['#fff', '#ffffff', 'white'].includes(background.toLowerCase())),
    );
    const ink = dark ? '#ffffff' : '#94a3b8';
    const fade = dark ? 0.4 : 0.84;
    const box = `x="${from.x}" y="${from.y}" width="${to.x - from.x}" height="${to.y - from.y}"`;
    const parts: string[] = [];

    // A pattern each: one dot per cell, on the cell's corner (the pattern starts half a cell back).
    const layer = (id: string, every: number, radius: number, opacity: number) => {
      if (!every) {
        return;
      }
      parts.push(
        `<pattern id="${id}" patternUnits="userSpaceOnUse" width="${every}" height="${every}" x="${-every / 2}" y="${-every / 2}"><circle cx="${every / 2}" cy="${every / 2}" r="${radius * px}" fill="${ink}" fill-opacity="${opacity * fade}"/></pattern>`,
        `<rect ${box} fill="url(#${id})"/>`,
      );
    };
    layer('dd-grid-minor', dots.minor, 0.9, 0.55);
    layer('dd-grid-major', dots.major, 1.3, 0.8);
    this.#backdrop.innerHTML = parts.join('');
  }

  /** Select the shapes that are visible in this view. */
  selectAll(): void {
    const view = this.#view;
    if (!view) {
      return;
    }
    this.#gesture = { kind: 'idle' };
    this.#select({
      elements: view.elements.filter((id) => view.nodes[id]),
      relationships: Object.keys(view.ends).filter((id) => routesOf(view, id).length),
      groups: view.groups.map((g) => g.id),
      decorations: view.decorations.map((d) => d.index),
    });
  }

  /** Find a place for the toolbar that leaves the drawing's text clickable. */
  toolbarPosition(choices: DOMRect[]): DOMRect {
    const labels = Array.from(this.#scene.querySelectorAll('text'), (el) =>
      el.getBoundingClientRect(),
    );
    return (
      choices.find(
        (box) =>
          !labels.some(
            (label) =>
              label.left < box.right &&
              label.right > box.left &&
              label.top < box.bottom &&
              label.bottom > box.top,
          ),
      ) ?? choices[0]!
    );
  }

  /** Bounds in screen coordinates for positioning the contextual toolbar. */
  selectionBounds(): DOMRect | undefined {
    const ids = new Set([...this.#selection.elements, ...this.#selection.relationships]);
    const boxes = Array.from(this.#scene.querySelectorAll('.dd-node[data-id], .dd-edge[data-id]'))
      .filter((el) => ids.has(el.getAttribute('data-id')!))
      .map((el) => el.getBoundingClientRect());
    if (!boxes.length) {
      return undefined;
    }
    const x = Math.min(...boxes.map((b) => b.left));
    const y = Math.min(...boxes.map((b) => b.top));
    return new DOMRect(
      x,
      y,
      Math.max(...boxes.map((b) => b.right)) - x,
      Math.max(...boxes.map((b) => b.bottom)) - y,
    );
  }

  // ── Overlay ──

  #sequenceOverlay(seq: SequenceSteps, g: Gesture): string[] {
    const m = this.#selectedMessage();
    return sequenceParts(seq, g, this.#step, m ? seq.messages[m.message] : undefined);
  }

  /**
   * The path the scene draws each line drawn whole with, by its id: one pass over the scene the
   * first time the overlay marks a line in it, kept until the next scene, so a drag's redraws
   * only look lines up.
   */
  #drawnPaths(): Map<string, string> {
    if (this.#paths) {
      return this.#paths;
    }
    const out = new Map<string, string>();
    for (const g of this.#scene.querySelectorAll<SVGGElement>('.dd-edge[data-id]')) {
      const id = g.dataset.id;
      const d = g.querySelector(':scope > path')?.getAttribute('d');
      if (id !== undefined && d && !out.has(id)) {
        out.set(id, d);
      }
    }
    this.#paths = out;
    return out;
  }

  /**
   * The marks over line `id` in class `cls`: the path the scene draws it with when it is drawn
   * whole, so a curved or rounded line's highlight follows its curve, else a polyline through
   * each of its routes (a line drawn as connectors, or one not drawn yet).
   */
  #lineMarks(view: RenderedView, id: string, cls: string): string[] {
    const d = view.edges[id] ? this.#drawnPaths().get(id) : undefined;
    if (d) {
      return [`<path class="${cls}" d="${escapeXml(d)}"/>`];
    }
    return routesOf(view, id).map(
      (route) =>
        `<polyline class="${cls}" points="${route.points.map((p) => `${p.x},${p.y}`).join(' ')}"/>`,
    );
  }

  #drawOverlay(): void {
    const view = this.#view;
    const parts: string[] = [];
    if (view) {
      const g = this.#gesture;
      // What is selected, and what a band being dragged would select.
      const band = g.kind === 'band' && g.moved ? g : undefined;
      const shown = band ? this.#banded(band) : this.#selection;
      // What the text points at, under the selection's outlines: the cursor's, then the pointer's.
      const marks: [string, string][] = this.#linked.map((id) => [id, 'linked']);
      if (this.#hovered !== undefined && !this.#linked.includes(this.#hovered)) {
        marks.push([this.#hovered, 'hovered']);
      }
      for (const [id, kind] of marks) {
        if (shown.elements.includes(id) || shown.relationships.includes(id)) {
          continue;
        }
        const b = view.nodes[id];
        if (b) {
          parts.push(
            `<rect class="${kind}-node" x="${b.x - 3}" y="${b.y - 3}" width="${b.width + 6}" height="${b.height + 6}" rx="7"${turn(b, this.#rotation(id))}/>`,
          );
        } else {
          parts.push(...this.#lineMarks(view, id, `${kind}-edge`));
        }
      }
      for (const id of groupsOf(shown)) {
        const node = view.groups.find((d) => d.id === id)?.node;
        const b = node === undefined ? undefined : view.nodes[node];
        if (b) {
          parts.push(
            `<rect class="sel-node" x="${b.x - 4}" y="${b.y - 4}" width="${b.width + 8}" height="${b.height + 8}" rx="8"/>`,
          );
        }
      }
      for (const index of decorationsOf(shown)) {
        const d = this.#decoration(index);
        if (d && d.points.length >= 2) {
          parts.push(
            `<polyline class="sel-edge" points="${d.points.map((q) => `${q.x},${q.y}`).join(' ')}"/>`,
          );
          continue;
        }
        const b = d?.box;
        if (b) {
          parts.push(
            `<rect class="sel-node" x="${b.x - 4}" y="${b.y - 4}" width="${b.width + 8}" height="${b.height + 8}" rx="8"/>`,
          );
        }
      }
      for (const id of shown.relationships) {
        parts.push(...this.#lineMarks(view, id, 'sel-edge'));
      }
      if (g.kind === 'idle' && shown.elements.length > 1 && shown.elements.length <= 32) {
        parts.push(...spacingGuides(shown.elements.flatMap((id) => view.nodes[id] ?? [])));
      }
      const turning = g.kind === 'rotate' ? this.#turned(g) : undefined;
      for (const id of shown.elements) {
        const b = view.nodes[id];
        // While it turns, the outline turns with the pointer.
        const degrees =
          turning !== undefined && g.kind === 'rotate' && g.id === id
            ? turning
            : this.#rotation(id);
        if (b) {
          parts.push(
            `<rect class="sel-node" x="${b.x - 4}" y="${b.y - 4}" width="${b.width + 8}" height="${b.height + 8}" rx="8"${turn(b, degrees)}/>`,
          );
        }
      }
      if (band) {
        const x = Math.min(band.start.x, band.at.x);
        const y = Math.min(band.start.y, band.at.y);
        parts.push(
          `<rect class="band" x="${x}" y="${y}" width="${Math.abs(band.at.x - band.start.x)}" height="${Math.abs(band.at.y - band.start.y)}"/>`,
        );
      }
      if (g.kind === 'move' && g.decoration !== undefined) {
        const box = this.#moved(g);
        if (box) {
          parts.push(ghost(box, 'ghost'));
        }
      } else if (g.kind === 'move' && this.#grouped(g)) {
        // The whole group, each node offset as the grabbed one is.
        const box = this.#moved(g);
        const from = view.nodes[g.id];
        if (box && from) {
          const dx = box.x - from.x;
          const dy = box.y - from.y;
          let drawn = 0;
          for (const id of this.#carried(g)) {
            const b = view.nodes[id];
            if (!b) {
              continue;
            }
            parts.push(ghost({ ...b, x: b.x + dx, y: b.y + dy }, 'ghost', this.#rotation(id)));
            drawn++;
          }
          if (g.group !== undefined) {
            parts.push(ghost(box, 'ghost'));
          }
          parts.push(
            `<text class="hint-label" x="${box.x}" y="${box.y - 10}">${drawn} elements</text>`,
          );
        }
      } else if (g.kind === 'move') {
        const box = this.#moved(g);
        if (box) {
          parts.push(ghost(box, 'ghost', this.#rotation(g.id)));
          const into = g.target ? view.nodes[g.target] : undefined;
          const from = view.parents[g.id];
          const hint = g.target === undefined ? this.previewDrop(g.id, box, g.freeform) : undefined;
          if (into) {
            // The container it goes into, outlined.
            parts.push(
              `<rect class="drop-into" x="${into.x - 3}" y="${into.y - 3}" width="${into.width + 6}" height="${into.height + 6}" rx="8"/>`,
              `<text class="hint-label" x="${box.x}" y="${box.y - 10}">${g.join ? 'join' : 'into'} ${escapeXml(this.nameOf(g.target!))}</text>`,
            );
          } else if (g.target !== undefined && from !== undefined) {
            parts.push(
              `<text class="hint-label" x="${box.x}" y="${box.y - 10}">out of ${escapeXml(this.nameOf(from))}</text>`,
            );
          } else if (hint) {
            parts.push(
              `<text class="hint-label" x="${box.x}" y="${box.y - 10}">${escapeXml(describeHint(hint, this.nameOf))}</text>`,
            );
          }
        }
      } else if (g.kind === 'connect' && g.fromDecoration !== undefined) {
        const from = this.#decoration(g.fromDecoration)?.box;
        if (from) {
          parts.push(
            `<line class="connect-line" x1="${from.x + from.width}" y1="${from.y + from.height / 2}" x2="${g.to.x}" y2="${g.to.y}"/>`,
          );
        }
        const target = this.#arrowTargetBox(g);
        if (target) {
          parts.push(ghost(target, 'connect-target'));
        }
      } else if (g.kind === 'connect') {
        const from = view.nodes[g.from];
        if (from) {
          const start = rotatePoint(
            { x: from.x + from.width, y: from.y + from.height / 2 },
            center(from),
            this.#rotation(g.from),
          );
          parts.push(
            `<line class="connect-line" x1="${start.x}" y1="${start.y}" x2="${g.to.x}" y2="${g.to.y}"/>`,
          );
          const target = this.#arrowTargetBox(g);
          if (target) {
            parts.push(ghost(target, 'connect-target'));
          }
        }
      } else if (g.kind === 'reconnect' && g.arrow !== undefined) {
        const points = this.#decoration(g.arrow)?.points;
        const fixed = points && (g.end === 'source' ? points[points.length - 1] : points[0]);
        if (fixed) {
          parts.push(
            `<line class="connect-line" x1="${fixed.x}" y1="${fixed.y}" x2="${g.to.x}" y2="${g.to.y}"/>`,
          );
        }
        const target = this.#arrowTargetBox(g);
        if (target) {
          parts.push(ghost(target, 'connect-target'));
        }
      } else if (g.kind === 'reconnect') {
        // The line as it would be: from the end that stays to the pointer.
        const points = view.edges[g.id]?.points;
        const fixed = points && (g.end === 'source' ? points[points.length - 1] : points[0]);
        if (fixed) {
          parts.push(
            `<line class="connect-line" x1="${fixed.x}" y1="${fixed.y}" x2="${g.to.x}" y2="${g.to.y}"/>`,
          );
        }
        const target = g.target === undefined ? undefined : view.nodes[g.target];
        if (target) {
          parts.push(ghost(target, 'connect-target'));
        }
      }
      const seq = this.#sequence();
      if (seq) {
        parts.push(...this.#sequenceOverlay(seq, g));
      }
      const resized = g.kind === 'resize' ? this.#resized(g) : undefined;
      if (resized && g.kind === 'resize') {
        parts.push(
          ghost(resized, 'ghost', this.#rotation(g.id)),
          `<text class="hint-label" x="${resized.x}" y="${resized.y - 10}">size ${Math.round(resized.width)} × ${Math.round(resized.height)}</text>`,
        );
      }
      const turnedBox = g.kind === 'rotate' && turning !== undefined ? view.nodes[g.id] : undefined;
      if (turnedBox) {
        const bounds = rotatedBounds(turnedBox, turning!);
        parts.push(
          ghost(turnedBox, 'ghost', turning!),
          `<text class="hint-label" x="${bounds.x}" y="${bounds.y - 10}">${turning}°</text>`,
        );
      }
      let bent = g.kind === 'bend' ? this.#bent(g) : undefined;
      // A `perpendicular` line's stubs are drawn with it, as the layout will add them again.
      const was = g.kind === 'bend' ? view.edges[g.id] : undefined;
      const written = was && writtenPoints(was);
      if (bent && was?.stubs && written && written.length >= 4) {
        bent = [written[0]!, ...bent, written[written.length - 1]!];
      }
      if (bent) {
        parts.push(
          `<polyline class="bent" points="${bent.map((p) => `${p.x},${p.y}`).join(' ')}"/>`,
        );
      }
      const busy =
        g.kind === 'move' ||
        g.kind === 'resize' ||
        g.kind === 'bend' ||
        g.kind === 'rotate' ||
        !!band;
      const handleFor =
        this.#selection.elements.length === 1 && !groupsOf(this.#selection).length
          ? this.#selection.elements[0]
          : undefined;
      // A sequence view draws steps, not lines: a message is drawn from one lifeline to another.
      const hb = handleFor === undefined || seq ? undefined : view.nodes[handleFor];
      // The rotate handle goes first, so a resize corner is on top where the two meet.
      const rotate = busy ? undefined : this.#rotateHandle();
      if (rotate) {
        const b = view.nodes[rotate.id]!;
        const top = rotatePoint({ x: b.x + b.width, y: b.y }, center(b), this.#rotation(rotate.id));
        parts.push(
          `<line class="stalk" x1="${top.x}" y1="${top.y}" x2="${rotate.at.x}" y2="${rotate.at.y}"/>`,
          `<circle class="dd-rotate" id="${ROTATE_HANDLE_ID}" cx="${rotate.at.x}" cy="${rotate.at.y}" r="${GRIP}"><title>Drag to turn</title></circle>`,
        );
      }
      const resizable = this.#resizable();
      if (resizable !== undefined && !busy) {
        const b = view.nodes[resizable]!;
        const degrees = this.#rotation(resizable);
        corners(b).forEach((corner, i) => {
          const c = rotatePoint(corner, center(b), degrees);
          const spin = degrees ? ` transform="rotate(${degrees} ${c.x} ${c.y})"` : '';
          parts.push(
            `<rect class="dd-resize" data-handle="${i}" id="${cornerId(String(i))}" x="${c.x - GRIP}" y="${c.y - GRIP}" width="${2 * GRIP}" height="${2 * GRIP}" rx="1"${spin}><title>Drag to resize, double-click to fit the content</title></rect>`,
          );
        });
      }
      const bendable = this.#bendable();
      if (bendable !== undefined && !busy) {
        const points = this.#bendablePart(bendable);
        points.slice(1, -1).forEach((p, i) => {
          parts.push(
            `<circle class="dd-bend" data-handle="${i + 1}" cx="${p.x}" cy="${p.y}" r="${GRIP}"><title>Drag to move this bend</title></circle>`,
          );
        });
        points.slice(1).forEach((p, i) => {
          parts.push(
            `<circle class="dd-bend add" data-handle="${i}" cx="${(points[i]!.x + p.x) / 2}" cy="${(points[i]!.y + p.y) / 2}" r="${GRIP * 0.7}"><title>Drag to add a bend</title></circle>`,
          );
        });
      }
      if (hb && !busy) {
        // Off the middle of the right edge, turned with the node.
        const c = rotatePoint(
          { x: hb.x + hb.width + 10, y: hb.y + hb.height / 2 },
          center(hb),
          this.#rotation(handleFor!),
        );
        parts.push(
          `<circle class="dd-handle" id="${CONNECT_HANDLE_ID}" data-for="${escapeXml(handleFor!)}" cx="${c.x}" cy="${c.y}" r="7"><title>Drag to another element to connect</title></circle>`,
        );
      }
      const sole = busy ? undefined : this.#soleDecoration();
      if (sole && sole.kind !== 'arrow') {
        const b = sole.box;
        parts.push(
          `<circle class="dd-handle" id="${CONNECT_HANDLE_ID}" data-decoration="${sole.index}" cx="${b.x + b.width + 10}" cy="${b.y + b.height / 2}" r="7"><title>Drag to an element or a note to draw an arrow</title></circle>`,
        );
      }
      if (sole && sole.points.length >= 2) {
        const at: [End, Point][] = [
          ['source', sole.points[0]!],
          ['target', sole.points[sole.points.length - 1]!],
        ];
        for (const [end, q] of at) {
          if (!(g.kind === 'reconnect' && g.end === end)) {
            parts.push(
              `<circle class="dd-end" id="${end === 'source' ? SOURCE_END_ID : TARGET_END_ID}" data-arrow="${sole.index}" data-end="${end}" cx="${q.x}" cy="${q.y}" r="6"><title>Drag to another element or note to reconnect</title></circle>`,
            );
          }
        }
      }
      const line = busy ? undefined : this.#reconnectable();
      const ends = line === undefined ? undefined : view.edges[line]?.points;
      if (line !== undefined && ends) {
        const at: [End, Point][] = [
          ['source', ends[0]!],
          ['target', ends[ends.length - 1]!],
        ];
        for (const [end, p] of at) {
          if (!(g.kind === 'reconnect' && g.end === end)) {
            parts.push(
              `<circle class="dd-end" id="${end === 'source' ? SOURCE_END_ID : TARGET_END_ID}" data-for="${escapeXml(line)}" data-end="${end}" cx="${p.x}" cy="${p.y}" r="6"><title>Drag to another element or port to reconnect</title></circle>`,
            );
          }
        }
      }
      // The lines the dragged box shares with others, a hairline past each end, with a cross
      // where each box meets it.
      if (g.kind === 'move' && g.aligned) {
        const px = this.#unitsPerPixel();
        const r = GUIDE_MARK * px;
        for (const guide of g.aligned.guides) {
          const from = guide.from - GUIDE_OVERHANG * px;
          const to = guide.to + GUIDE_OVERHANG * px;
          const [x1, y1, x2, y2] = guide.vertical
            ? [guide.at, from, guide.at, to]
            : [from, guide.at, to, guide.at];
          // The line and its crosses, as one path.
          const crosses = guide.marks.map(
            (m) =>
              `M${m.x - r} ${m.y - r}L${m.x + r} ${m.y + r}M${m.x - r} ${m.y + r}L${m.x + r} ${m.y - r}`,
          );
          parts.push(`<path class="guide" d="M${x1} ${y1}L${x2} ${y2}${crosses.join('')}"/>`);
        }
      }
      this.#svg.classList.toggle('dragging', busy);
    }
    this.#overlay.innerHTML = parts.join('');
    this.#markSelection();
  }
}

/** The overlay of a sequence view: the selected step, and what a step gesture would do. */
function sequenceParts(
  seq: SequenceSteps,
  g: Gesture,
  step: number | undefined,
  message: readonly Point[] | undefined,
): string[] {
  const parts: string[] = [];
  if (step !== undefined) {
    for (const h of seq.hits) {
      if (seq.lines[h.line]?.row === step) {
        parts.push(
          `<rect class="sel-step" x="${h.box.x - 3}" y="${h.box.y - 3}" width="${h.box.width + 6}" height="${h.box.height + 6}" rx="4"/>`,
        );
      }
    }
  }
  const lifeline = (id: string | undefined): void => {
    const l = id === undefined ? undefined : seq.lifelines[id];
    if (l) {
      parts.push(
        `<rect class="connect-target" x="${l.x - 5}" y="${l.top}" width="10" height="${l.bottom - l.top}" rx="5"/>`,
      );
    }
  };
  if (g.kind === 'step-move' && g.moved) {
    // The step follows the pointer up or down; the line marks where it would go.
    const dy = g.at.y - g.start.y;
    for (const h of seq.hits) {
      if (h.line === g.line) {
        parts.push(ghost({ ...h.box, y: h.box.y + dy }, 'ghost'));
      }
    }
    const y = g.gap === undefined ? undefined : seq.gaps[g.gap];
    if (y !== undefined) {
      parts.push(`<line class="step-gap" x1="${seq.left}" y1="${y}" x2="${seq.right}" y2="${y}"/>`);
    }
  } else if (g.kind === 'step-add' && g.moved && g.gap !== undefined) {
    const from = seq.lifelines[g.from];
    const y = seq.gaps[g.gap];
    if (from && y !== undefined) {
      parts.push(`<line class="connect-line" x1="${from.x}" y1="${y}" x2="${g.at.x}" y2="${y}"/>`);
    }
    lifeline(g.target);
  } else if (g.kind === 'step-end' && g.moved) {
    const fixed = message && (g.end === 'source' ? message[message.length - 1] : message[0]);
    if (fixed) {
      parts.push(
        `<line class="connect-line" x1="${fixed.x}" y1="${fixed.y}" x2="${g.at.x}" y2="${fixed.y}"/>`,
      );
    }
    lifeline(g.target);
  } else if (message && message.length >= 2) {
    const ends: [End, Point][] = [
      ['source', message[0]!],
      ['target', message[message.length - 1]!],
    ];
    for (const [end, p] of ends) {
      parts.push(
        `<circle class="dd-step-end" id="${end === 'source' ? SOURCE_END_ID : TARGET_END_ID}" data-end="${end}" cx="${p.x}" cy="${p.y}" r="6"><title>Drag to another lifeline</title></circle>`,
      );
    }
  }
  return parts;
}

/** Mark the gaps between neighbouring boxes that overlap on the other axis. */
function spacingGuides(boxes: Box[]): string[] {
  const parts: string[] = [];
  for (const horizontal of [true, false]) {
    const sorted = boxes
      .map((b) => (horizontal ? b : { x: b.y, y: b.x, width: b.height, height: b.width }))
      .sort((a, b) => a.x - b.x);
    for (const [index, a] of sorted.entries()) {
      const start = a.x + a.width;
      const b = sorted
        .slice(index + 1)
        .find((next) => next.x >= start && next.y < a.y + a.height && next.y + next.height > a.y);
      if (!b || b.x - start < 16) {
        continue;
      }
      const at = (Math.max(a.y, b.y) + Math.min(a.y + a.height, b.y + b.height)) / 2;
      const mid = (start + b.x) / 2;
      const d = horizontal ? `M${start} ${at}H${b.x}` : `M${at} ${start}V${b.x}`;
      parts.push(
        `<path class="gap" d="${d}"/><text class="distance" x="${horizontal ? mid : at}" y="${(horizontal ? at : mid) + 4}">${Math.round(b.x - start)}</text>`,
      );
    }
  }
  return parts;
}

/** Whether a CSS colour is dark (a translucent one is seen over the near-white canvas). */
function isDark(color: string): boolean {
  const ctx = document.createElement('canvas').getContext('2d');
  if (!ctx) {
    return false;
  }
  ctx.fillStyle = '#ffffff';
  ctx.fillStyle = color;
  const c = ctx.fillStyle; // '#rrggbb', or 'rgba(r, g, b, a)' when translucent
  let r: number, g: number, b: number;
  let a = 1;
  if (c.startsWith('#')) {
    [r, g, b] = [1, 3, 5].map((i) => parseInt(c.slice(i, i + 2), 16) / 255) as [
      number,
      number,
      number,
    ];
  } else {
    const n = c.match(/[\d.]+/g)?.map(Number) ?? [];
    [r, g, b] = [(n[0] ?? 255) / 255, (n[1] ?? 255) / 255, (n[2] ?? 255) / 255];
    a = n[3] ?? 1;
  }
  return (0.2126 * r + 0.7152 * g + 0.0722 * b) * a + (1 - a) < 0.5;
}

/** `base` with the ids of `add` it lacks appended after its own. */
function united(base: Selection, add: Selection): Selection {
  const more = (have: readonly string[], extra: readonly string[]) => [
    ...have,
    ...extra.filter((id) => !have.includes(id)),
  ];
  return {
    elements: more(base.elements, add.elements),
    relationships: more(base.relationships, add.relationships),
    groups: more(groupsOf(base), groupsOf(add)),
    decorations: [
      ...decorationsOf(base),
      ...decorationsOf(add).filter((i) => !decorationsOf(base).includes(i)),
    ],
  };
}

/** The selection's groups (none when it names none). */
function groupsOf(selection: Selection): readonly string[] {
  return selection.groups ?? [];
}

/** Whether two arrow ends are the same decoration or the same element. */
function sameTarget(a: ArrowTarget, b: ArrowTarget): boolean {
  return 'decoration' in a
    ? 'decoration' in b && a.decoration === b.decoration
    : 'element' in b && a.element === b.element;
}

/** What an arrow being drawn or reconnected would go to. */

function arrowTargetOf(g: { target?: string; targetDecoration?: number }): ArrowTarget | undefined {
  if (g.targetDecoration !== undefined) {
    return { decoration: g.targetDecoration };
  }
  return g.target === undefined ? undefined : { element: g.target };
}

/** The selection's decorations, by index (none when it names none). */
function decorationsOf(selection: Selection): readonly number[] {
  return selection.decorations ?? [];
}

function isEmpty(selection: Selection): boolean {
  return (
    !selection.elements.length &&
    !selection.relationships.length &&
    !groupsOf(selection).length &&
    !decorationsOf(selection).length
  );
}

function area(b: Box): number {
  return b.width * b.height;
}

function ghost(b: Box, cls: string, degrees = 0): string {
  return `<rect class="${cls}" x="${b.x}" y="${b.y}" width="${b.width}" height="${b.height}" rx="6"${turn(b, degrees)}/>`;
}

/** A `transform` attribute turning `b` by `degrees` about its centre (none when upright). */
function turn(b: Box, degrees: number): string {
  if (!degrees) {
    return '';
  }
  const c = center(b);
  return ` transform="rotate(${degrees} ${c.x} ${c.y})"`;
}

function escapeXml(text: string): string {
  return text
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;');
}

function labelAnchor(points: readonly Point[]): Box | undefined {
  if (points.length < 2) {
    return undefined;
  }
  const i = Math.floor((points.length - 1) / 2);
  const a = points[i]!;
  const b = points[i + 1]!;
  return { x: (a.x + b.x) / 2 - 40, y: (a.y + b.y) / 2 - 10, width: 80, height: 20 };
}

/**
 * The routes a line is drawn with: its own, or for a line drawn as connectors the short lines
 * to them (`connector:source:<id>` and `connector:target:<id>`), source first.
 */
function routesOf(view: RenderedView, id: string): EdgeRoute[] {
  const own = view.edges[id];
  if (own) {
    return [own];
  }
  return [view.edges[`connector:source:${id}`], view.edges[`connector:target:${id}`]].filter(
    (r): r is EdgeRoute => r !== undefined,
  );
}

/** A short human phrase for a hint, shown while dragging. */
export function describeHint(hint: LayoutHint, name: (id: string) => string): string {
  switch (hint.kind) {
    case 'pin':
      return `${hint.placement.replace('-', ' ')} ${name(hint.reference)}`;
    case 'pinAt':
      return `at ${hint.x}, ${hint.y}`;
    case 'align':
      return `align ${hint.axis === 'horizontal' ? 'with row of' : 'with column of'} ${name(hint.elements[0]!)}`;
    case 'order':
      return `order ${hint.elements.map(name).join(', ')}`;
    case 'route':
      return `route ${hint.relationship}`;
    case 'size':
      return `size ${hint.width} × ${hint.height}`;
    case 'rotate':
      return `rotate ${hint.degrees}°`;
    case 'connector':
      return `connector ${hint.label}`;
    case 'direction':
      return `layout of ${name(hint.element)} direction ${hint.direction}`;
  }
}

customElements.define('dd-canvas', DiagramCanvas);

declare global {
  interface HTMLElementTagNameMap {
    'dd-canvas': DiagramCanvas;
  }
}
