import type {
  Box,
  ArrowTarget,
  DrawnDecoration,
  DrawnGroup,
  EdgeRoute,
  EndTarget,
  GuideIndex,
  GuideSnap,
  LayoutHint,
  Placement,
  Point,
  RenderedView,
  Selection,
  SequenceSteps,
  StepGesture,
} from '@diadraw/wasm';
import { joiningConnects } from '@diadraw/wasm';
import { showsElement } from './selection-edits';
import { LINES_HINT, appliesLine, appliesLines } from './lines-field';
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
import { patchScene } from './scene-patch';
import {
  type DropPlace,
  type EndDrop,
  attachTarget,
  writtenPoints,
  center,
  corners,
  lifelineAt,
  moveGap,
  movableStepGaps,
  nearestGap,
  outermostGroup,
  ownTurn,
  stepAt,
  distanceToLine,
  distanceToSegment,
  encloses,
  endDrop,
  endGoes,
  gridDots,
  inside,
  insideTurned,
  lineTakes,
  lineTakesNew,
  nearestLine,
  pathPoints,
  portAt,
  reconnects,
  reparentTarget,
  resizedBox,
  rotateHandle,
  rotatedBounds,
  sideOf,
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
 * reconnect it, double-click to rename an element or relabel a line (either may take several lines:
 * Shift+Enter starts a new one, Enter commits), Delete to remove, ⌘Z / ⇧⌘Z.
 * Drag a selected node's corner to resize it (Shift keeps its proportions; double-click it to fit
 * the node to its content) and the round handle off its top-right corner to turn it (snapping to
 * 15° steps within 5°). Outside `layout fixed` views a container is never smaller than its children
 * and the room a resize adds goes to its right and bottom. A container turns with all that is in
 * it; what a `rotate` does not turn (`unturnable`) has no round handle. In a fixed view, drag a
 * selected relationship's bend point to move it (a segment's middle adds one; dropping one on the
 * straight line between its neighbours removes it), or an end of it along the border of its box
 * to fix it there; dropped well inside the box, the end is let go again.
 * With a grid shown (`grid`, a step in diagram units), what a gesture writes lines up with it: a
 * plain move drops the box's top-left corner on the nearest grid point, a resize in a fixed view
 * puts the dragged corner on one (elsewhere, and on a turned node, the size becomes whole grid
 * steps), a bend point lands on one, and so does an end fixed on a box's side. Alt drops still go by the neighbours; turns keep their
 * 15° steps; a Shift resize keeps the proportions and ignores the grid.
 *
 * A `group "…" { }` block drawn as a box is selected by a click inside it on nothing smaller (an
 * element in it, a container inside it or a line across it wins), dragging it moves everything
 * drawn in it as several selected nodes move, a double-click edits its title, and Delete removes it
 * with what it declares.
 * A note, text or legend is drawn over everything and a click on it selects it; a `box` is drawn
 * behind the nodes and is selected as a group is. Dragging a note, text, legend or a box `at` a
 * place pins it where it is let go (dd-move-decoration; on the grid, with one shown); a box drawn
 * `around` elements goes with them and stays. A note, text or legend let go over an element is
 * attached to the side the pointer is toward instead (over a container that holds others, only
 * near its border; ⌘/Ctrl puts it down there). One selected alone has the corners a node has: one
 * `at` a place keeps the opposite corner where it is, another is placed again with its new size.
 * Delete removes a decoration.
 *
 * The canvas holds no model logic: it shows what the core rendered and reports gestures as
 * events, which the app turns into core calls:
 *   dd-select { selection } · dd-drop { id, box, freeform } · dd-connect { source, target }
 *   dd-move { ids, offset } (several nodes dragged together)
 *   dd-move-decoration { index, at } (a decoration dragged: its index and its top-left corner)
 *   dd-attach-decoration { index, element, side } (one dropped on an element; instead of
 *   dd-move-decoration)
 *   dd-resize-decoration { index, box } · dd-fit-decoration { index }
 *   dd-reconnect { id, end, target } (`target`, like dd-connect's: an EndTarget, an element or port or
 *   another line)
 *   dd-draw-arrow { from, to } (an arrow drawn from a decoration's handle, or from an element's
 *   onto a decoration: each an ArrowTarget)
 *   dd-reconnect-arrow { index, end, onto } (an end of the arrow at `index` dropped on `onto`)
 *   dd-reparent { id, parent, box, freeform } (a node dropped into another container, or out of its own:
 *   `parent` '' is the top level; instead of dd-drop). Not for several nodes dragged together. The
 *   layout places it there; only a fixed view uses `box`.
 *   dd-regroup { id, group, box, freeform } (a node dropped into a group's frame, or out of its own:
 *   `group` '' is no group; instead of dd-drop), placed as after dd-reparent
 *   dd-join { dropped, onto } (a ball or a socket dropped on another: join them; instead of dd-drop)
 *   dd-rename { id, name } · dd-relabel { id, label } · dd-delete { selection } · dd-undo · dd-redo ·
 *   dd-rename-group { id, name } (a group's title) ·
 *   dd-rename-element (F2: rename the selected element's id)
 *   dd-resize { id, box } (unturned; fixed views pin it there, others keep the size) · dd-fit { id }
 *   dd-rotate { id, degrees } · dd-reroute { id, points }  (fixed views; `points` are all the bends)
 *   dd-fix-end { id, end, at } (fixed views; `at`: fractions of the box, undefined to let it go)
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

/** What a tutorial points at on the canvas (see `rings`). */
export type CanvasRing =
  /** An element: its box, or with `handle` its connect handle once it shows. */
  | { readonly id: string; readonly handle: boolean }
  /**
   * A line, by its id: its label, or the line itself when it has none. With `end`, the circle at
   * that end once it shows.
   */
  | { readonly line: string; readonly end?: 'source' | 'target' }
  /** On a sequence diagram: the lifeline of an element, below its box. */
  | { readonly lifeline: string }
  /** On a sequence diagram: the step on this row of its scenario, as the Steps panel counts them. */
  | { readonly step: number };

/** What the pointer is doing on the canvas, from a press until it is let go. */
type Gesture =
  | { kind: 'idle' }
  /**
   * `narrow`: a plain press on one of several selected items; let go without a drag, it selects that node alone.
   * `takeOut`: a press with Shift or ⌘/Ctrl held on a selected item; let go without a drag, it
   * takes that one out of the selection. A drag moves what is selected.
   * `group`: the group pressed (`id` is its box's key in `nodes`), whose drag moves what is in it.
   * `decoration`: the decoration pressed, by its index (`id` is empty). `extend`: Shift or ⌘/Ctrl
   * was held, for a box drawn around elements, whose drag draws a band; `before`: the
   * selection before such a press added the decoration, given back when a box's becomes a band.
   */
  | {
      kind: 'press';
      id: string;
      start: Point;
      narrow: boolean;
      takeOut?: boolean;
      group?: string;
      decoration?: number;
      extend?: boolean;
      before?: Selection;
    }
  /** A band dragged over empty canvas; `extend`: Shift or ⌘/Ctrl adds what it encloses. */
  | { kind: 'band'; start: Point; at: Point; moved: boolean; extend: boolean }
  /**
   * `into`: the container or the group the node would go into, when it leaves its own; `join`: in
   * its place, the interface a ball or a socket joins.
   * `group`, `decoration`: the group or the decoration dragged, as for a press.
   */
  | {
      kind: 'move';
      id: string;
      start: Point;
      delta: Point;
      freeform: boolean;
      into?: DropPlace;
      join?: string;
      group?: string;
      decoration?: number;
      /** The element's side a note, text or legend would be attached to. */
      attach?: { element: string; side: Placement };
      /** With guides: where the drag snaps now, and the guides it shows. */
      aligned?: GuideSnap;
      /**
       * ⌘/Ctrl is held: the drop lines up with neither the guides nor the grid, and a group's frame
       * is nothing to it.
       */
      loose?: boolean;
    }
  /**
   * `from`: the element a line or an arrow starts at, or with `fromDecoration` (and `from` empty)
   * the decoration an arrow starts at; `target`, `targetLine` or `targetDecoration`: what it would
   * go to.
   */
  | {
      kind: 'connect';
      from: string;
      start: Point;
      to: Point;
      target?: string;
      targetLine?: string;
      fromDecoration?: number;
      targetDecoration?: number;
    }
  /**
   * `handle`: the corner held, clockwise from the top left; `decoration`: the one resized, in place
   * of the node `id`.
   */
  | {
      kind: 'resize';
      id: string;
      decoration?: number;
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
      /** The line it would go to, in place of an element in `target`. */
      targetLine?: string;
      /** In place of a `target`: what a drop does to the end on the box it is on. */
      drop?: EndDrop;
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

/** An end of a line. */
type End = 'source' | 'target';

const DRAG_THRESHOLD = 4;
const SCROLLBAR_REACH = 18; // pixels from the canvas's edge: the widest scrollbar, and a pixel

/** `of[id]`, or nothing when it has no such key itself: an id may be a name every object has. */
function entryOf<T>(of: Readonly<Record<string, T>>, id: string): T | undefined {
  return Object.hasOwn(of, id) ? of[id] : undefined;
}
/** Two presses on a resize corner within this many milliseconds are a double-click. */
const DOUBLE_TAP_MS = 500;
const GRIP = 4.5; // half a resize handle's side
const GROUP_TITLE_HEIGHT = 28; // of a group's frame, where its title is (diagram units)
const LABEL_FIELD_WIDTH = 480; // the most a line's label field grows to (pixels); then it wraps
const ROTATE_REACH = 17; // from a node's top-right corner to its rotate handle (pixels)
const STRAIGHTEN = 6; // a bend this near its neighbours' line goes
const PORT_REACH = 5; // pixels around a port that still drop a line's end on it
const LINE_REACH = 6; // pixels from a line that still drop another line's end on it
const BORDER_REACH = 12; // pixels from its box's border that still fix a line's end on it
const ATTACH_REACH = 12; // pixels from a container's border that attach a note to it
const MIDDLE_REACH = 5; // pixels from the middle of a side that put the end on it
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
  .overlay .ring { fill: none; stroke: var(--accent, #2563eb); stroke-width: 3; pointer-events: none; animation: dd-ring 1.6s ease-in-out infinite; }
  @keyframes dd-ring { 50% { stroke-opacity: 0.3; } }
  @media (prefers-reduced-motion: reduce) { .overlay .ring { animation: none; } }
  .overlay .hovered-node { fill: #2563eb; fill-opacity: 0.06; stroke: #2563eb; stroke-opacity: 0.45; stroke-width: 1.5; pointer-events: none; }
  .overlay .hovered-edge { fill: none; stroke: #2563eb; stroke-width: 5; stroke-opacity: 0.18; stroke-linecap: round; pointer-events: none; }
  .overlay .sel-edge { fill: none; stroke: #2563eb; stroke-width: 4; stroke-opacity: 0.45; pointer-events: none; }
  .overlay .ghost, .overlay .connect-target { fill: #2563eb; fill-opacity: 0.12; stroke: #2563eb; stroke-width: 1.5; stroke-dasharray: 4 3; pointer-events: none; }
  .overlay .connect-edge { fill: none; stroke: #2563eb; stroke-width: 7; stroke-opacity: 0.35; stroke-linecap: round; pointer-events: none; }
  .overlay .drop-side { stroke: #2563eb; stroke-width: 6; stroke-linecap: round; pointer-events: none; }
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

/** What `item`, drawn on the canvas, is drawn with (DiagramCanvas.drawnStyle). */
function drawnLook(item: Element | null): Record<string, string> {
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
  if (item.classList.contains('dd-node') || item.classList.contains('dd-decoration')) {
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

/**
 * Sets an attribute unless it has that value: set again, the same `viewBox` makes the browser lay
 * out the whole drawing.
 */
function put(g: Element, name: string, value: string): void {
  if (g.getAttribute(name) !== value) {
    g.setAttribute(name, value);
  }
}

/** Draws `svg` in `layer`, which shows `shown`, unless it is the same: what it shows then. */
function redraw(layer: Element, svg: string, shown: string): string {
  if (svg !== shown) {
    layer.innerHTML = svg;
  }
  return svg;
}

/**
 * `<dd-canvas>`: shows a drawn view and turns what the person does on it into events, such as
 * `dd-drop` and `dd-connect`. It never changes the diagram: the app applies the edit and sets the
 * new drawing in `view`.
 */
export class DiagramCanvas extends HTMLElement {
  #view: RenderedView | undefined;
  /** A decoration just added, by index, to select once a view draws it (selectWhenDrawn). */
  #added: number | undefined;
  /** A group just made, whose title to edit once a view draws it (editWhenDrawn). */
  #made: string | undefined;
  /** A decoration just given another text or name, by index (keepWhenDrawn). */
  #edited: number | undefined;
  #selection: Selection = { elements: [], relationships: [] };
  /** Sequence views: the selected step, as its steps panel row. */
  #step: number | undefined;
  #gesture: Gesture = { kind: 'idle' };
  /** The last press on a resize corner that did not drag: a second one soon after fits the node. */
  #gripTap: { held: string | number; time: number } | undefined;
  #svg: SVGSVGElement;
  #scene: SVGGElement;
  /** The path each line in the scene is drawn with, by its id: read on first need, per scene. */
  #paths: Map<string, string> | undefined;
  /** The points along each line in the scene, by its id, for the lines asked about: per scene. */
  readonly #drawnPoints = new Map<string, readonly (readonly Point[])[]>();
  #overlay: SVGGElement;
  /** The SVG `#backdrop` shows (redraw). */
  #backdropSvg = '';
  /** The SVG `#overlay` shows (redraw). */
  #overlaySvg = '';
  #editor: HTMLTextAreaElement | undefined;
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
  /** What a tutorial points at, ringed (see `rings`). */
  #rings: readonly CanvasRing[] = [];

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
    // The drawing is only as large as the diagram, and the canvas is larger: the room around the
    // drawing is empty canvas too. A press of the primary button there is one on the drawing's
    // own empty part, and the drawing takes the pointer at once, as no move or release reaches it
    // from out there. A finger or a pen there is left to scroll the canvas, as only the drawing
    // has `touch-action: none`, and so is a press on a scrollbar.
    this.addEventListener('pointerdown', (e) => {
      if (
        e.composedPath()[0] !== this ||
        e.button !== 0 ||
        e.pointerType === 'touch' ||
        e.pointerType === 'pen' ||
        this.#onScrollbar(e)
      ) {
        return;
      }
      this.#onPointerDown(e, this.#svg);
      if (this.#gesture.kind !== 'idle') {
        this.#svg.setPointerCapture?.(e.pointerId);
      }
    });
    this.#svg.addEventListener('pointermove', (e) => this.#onPointerMove(e));
    this.#svg.addEventListener('pointerup', (e) => this.#onPointerUp(e));
    this.#svg.addEventListener('pointercancel', () => {
      this.#cancelMove();
      // A cancelled press applies nothing, whatever it had started: a band or a handle's drag too.
      this.#gesture = { kind: 'idle' };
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
    this.#drawnPoints.clear();
    if (!view) {
      this.#scene.replaceChildren();
      this.#content = undefined;
      this.#drawBackdrop();
      return;
    }
    put(this.#svg, 'viewBox', view.viewBox);
    this.#size();
    this.#drawScene(view.content);
    this.#drawBackdrop();
    // A step stays selected while the scenario has its row.
    if (
      this.#step !== undefined &&
      !view.sequence?.lines.some((l) => l.kind !== 'close' && l.row === this.#step)
    ) {
      this.#pickStep(undefined);
    }
    const present = this.#selection.elements.filter((id) => showsElement(view, id));
    const relationships = this.#selection.relationships.filter((id) => routesOf(view, id).length);
    const chosen = groupsOf(this.#selection);
    const groups = chosen.filter((id) => view.groups.some((g) => g.id === id));
    // A decoration goes by its index in its view's list: kept while the same view draws the same
    // kind of decoration with the same label there (a drag moves it and keeps it) or the label it
    // was just given (keepWhenDrawn), not once another view is shown or the text puts another
    // decoration at that index.
    const edited = this.#edited;
    this.#edited = undefined;
    const shown = decorationsOf(this.#selection);
    const kept =
      before?.view === view.view
        ? shown.filter((i) => {
            const was = before.decorations.find((d) => d.index === i);
            const now = view.decorations.find((d) => d.index === i);
            return (
              !!was && !!now && was.kind === now.kind && (was.name === now.name || i === edited)
            );
          })
        : [];
    // One just added (selectWhenDrawn) is selected once this view draws it.
    const added = this.#added;
    this.#added = undefined;
    const decorations =
      added !== undefined && view.decorations.some((d) => d.index === added) ? [added] : kept;
    const { elements } = withoutUnseen(view, {
      ...this.#selection,
      elements: present,
      relationships,
      groups,
      decorations,
    });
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
    const made = this.#made;
    this.#made = undefined;
    if (made !== undefined && this.#onlyGroup() === made) {
      this.#startEditing();
    }
  }

  /** The view drawn. Setting it draws it, and keeps what is still there selected. */
  get view(): RenderedView | undefined {
    return this.#view;
  }

  set selection(selection: Selection) {
    this.#selection = withoutUnseen(this.#view, selection);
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

  /**
   * What a tutorial's step points at: each element or line is ringed in the accent colour, over
   * the selection's outlines, and is not the selection. A ring on an element's handle goes round
   * its connect handle while the element is the only thing selected, and round its box until
   * then, since that is the click that shows the handle. A ring on a line's end goes round the
   * circle at that end while the line is the only thing selected, and round its label until then;
   * while that end is dragged it is not drawn.
   */
  get rings(): readonly CanvasRing[] {
    return this.#rings;
  }

  set rings(rings: readonly CanvasRing[]) {
    // As one text each: a ring is two or three plain values.
    const said = (ring: CanvasRing): string => JSON.stringify(Object.entries(ring));
    const same =
      rings.length === this.#rings.length &&
      rings.every((r, i) => said(r) === said(this.#rings[i]!));
    if (same) {
      return;
    }
    this.#rings = rings.map((r) => ({ ...r }));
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

  /**
   * What is selected. Setting it tells no one; what the person selects is told with `dd-select`.
   */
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
    return drawnLook(scene.querySelector(`[data-id="${CSS.escape(id)}"]`));
  }

  /**
   * The view's decoration at `index` as it is drawn: its box, and what it is drawn with
   * (`drawnStyle`). No box when it is not drawn.
   */
  drawnDecoration(index: number): { box?: Box; look: Record<string, string> } {
    const box = this.#decoration(index)?.box;
    const item = this.#scene.querySelector(`.dd-decoration[data-decoration="${index}"]`);
    return { ...(box && { box }), look: drawnLook(item) };
  }

  /** The boxes drawn, by the ids of the elements. */
  get boxes(): Readonly<Record<string, Box>> {
    return this.#view?.nodes ?? {};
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
    put(this.#svg, 'width', String(width * this.#zoom));
    put(this.#svg, 'height', String(height * this.#zoom));
  }

  // ── Events out ──

  /** Sends an event that reaches the page from inside the canvas. */
  #emit(type: string, detail?: unknown): void {
    this.dispatchEvent(new CustomEvent(type, { detail, bubbles: true, composed: true }));
  }

  // ── The drawing ──

  /** The SVG the scene shows, before #describeItems. */
  #content: string | undefined;

  /**
   * Draws the view's SVG, replacing only the items that differ from what is drawn: after most edits
   * they are few, and the browser need not style, lay out and paint the rest again.
   */
  #drawScene(content: string): void {
    if (content === this.#content) {
      this.#describeItems(this.#scene); // a name may have changed that the drawing does not show
      return;
    }
    // Drawn aside and described as the scene is, so that what has not changed is the same.
    const next = document.createElementNS(SVG_NS, 'g');
    next.innerHTML = content;
    this.#describeItems(next);
    if (this.#marked) {
      this.#markItems(next, this.#marked);
    }
    patchScene(this.#scene, next);
    this.#content = content;
  }

  // ── Accessibility ──

  /** The selection the items show as selected; unset before any does. */
  #marked: Selection | undefined;

  /**
   * Makes the drawing's elements and lines items of the canvas's tree, so the accessibility API
   * (and the end-to-end tests) find each by its automation id (\`item.<id>\`) and name.
   */
  #describeItems(scene: Element): void {
    for (const g of scene.querySelectorAll('.dd-node[data-id], .dd-edge[data-id]')) {
      const id = g.getAttribute('data-id')!;
      put(g, 'id', itemId(id));
      put(g, 'role', 'treeitem');
      const name = g.classList.contains('dd-node') ? this.nameOf(id) : this.labelOf(id);
      put(g, 'aria-label', name || id);
    }
    // Groups go by an id of their own (`group.<id>`): a group may share an element's name.
    const groups = new Map((this.#view?.groups ?? []).map((g) => [g.id, g]));
    for (const g of scene.querySelectorAll('.dd-group[data-id]')) {
      const group = groups.get(g.getAttribute('data-id')!);
      if (!group) {
        continue;
      }
      put(g, 'id', groupId(group.id));
      put(g, 'role', 'treeitem');
      put(g, 'aria-label', group.name || group.id);
    }
    // Decorations by their index (`decoration.<index>`).
    const decorations = new Map((this.#view?.decorations ?? []).map((d) => [d.index, d]));
    for (const g of scene.querySelectorAll('.dd-decoration[data-decoration]')) {
      const decoration = decorations.get(Number(g.getAttribute('data-decoration')));
      if (!decoration) {
        continue;
      }
      put(g, 'id', decorationId(String(decoration.index)));
      put(g, 'role', 'treeitem');
      put(g, 'aria-label', decoration.name);
    }
  }

  /** Says on each item whether it is selected, when the selection has changed. */
  #markSelection(): void {
    if (this.#marked === this.#selection) {
      return;
    }
    this.#marked = this.#selection;
    this.#markItems(this.#scene, this.#selection);
  }

  /** Marks the selected items for screen readers. */
  #markItems(scene: Element, selection: Selection): void {
    const selected = new Set([...selection.elements, ...selection.relationships]);
    const groups = new Set(groupsOf(selection));
    const decorations = new Set(decorationsOf(selection));
    for (const g of scene.querySelectorAll('[role="treeitem"]')) {
      const id = g.getAttribute('data-id')!;
      const on = g.classList.contains('dd-decoration')
        ? decorations.has(Number(g.getAttribute('data-decoration')))
        : g.classList.contains('dd-group')
          ? groups.has(id)
          : selected.has(id);
      put(g, 'aria-selected', String(on));
    }
  }

  /**
   * Changes the selection as a gesture does, without what it would hold unseen, and tells the app.
   * A selected step is dropped.
   */
  #select(chosen: Selection): void {
    const selection = withoutUnseen(this.#view, chosen);
    this.#selection = selection;
    this.#pickStep(undefined);
    this.#drawOverlay();
    this.#emit('dd-select', { selection });
  }

  /** Selects a step for the person, by its row, and tells the app if it is another one. */
  #pickStep(row: number | undefined): void {
    if (this.#step === row) {
      return;
    }
    this.#step = row;
    this.#emit('dd-step-select', { row });
  }

  // ── Sequence views ──

  /** The steps of the view drawn, when it is a sequence diagram. */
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
    const points = [center(b), ...insideCorners(b)];
    const takes = (p: Point): boolean => {
      const front = this.#decorationAt(p, true);
      if (d.front || front) {
        return front?.index === index;
      }
      const back = this.#clearOfLines(p) ? this.#behind(this.#elementAt(p), p) : undefined;
      return !!back && 'decoration' in back && back.decoration.index === index;
    };
    return points.find(takes) ?? points[d.front ? 0 : 1];
  }

  /**
   * Where a click selects the group `id`: just inside a corner of its frame, clear of what is
   * drawn over it there; nothing when it is not drawn.
   */
  groupPoint(id: string): Point | undefined {
    const view = this.#view;
    const node = view?.groups.find((g) => g.id === id)?.node;
    const b = node === undefined ? undefined : view!.nodes[node];
    if (!b) {
      return undefined;
    }
    const corners = insideCorners(b);
    const takes = (p: Point): boolean => {
      const back =
        this.#clearOfLines(p) && !this.#decorationAt(p, true)
          ? this.#behind(this.#elementAt(p), p)
          : undefined;
      return !!back && 'group' in back && back.group.id === id;
    };
    return corners.find(takes) ?? corners[0];
  }

  /** Whether no line is drawn at `p`: none within a few pixels, as a line's own hit area reaches. */
  #clearOfLines(p: Point): boolean {
    const reach = 8 * this.#unitsPerPixel();
    return !Object.values(this.#view?.edges ?? {}).some((route) =>
      route.points.some((a, i) => i > 0 && distanceToSegment(p, route.points[i - 1]!, a) <= reach),
    );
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

  /**
   * Keeps the view's decoration at `index` selected, if it is, when the canvas draws it next: its
   * text or name, by which the canvas knows it, has just been changed.
   */
  keepWhenDrawn(index: number): void {
    this.#edited = index;
  }

  /**
   * Selects the group `id` alone, and opens its title for typing once the canvas draws it: one the
   * text has just gained, which the view shown does not draw yet.
   */
  editWhenDrawn(id: string): void {
    this.selection = { elements: [], relationships: [], groups: [id] };
    this.#made = id;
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

  /** The place in the drawing of a point on the page. */
  #toSvg(e: { clientX: number; clientY: number }): Point {
    const ctm = this.#svg.getScreenCTM();
    if (!ctm) {
      return { x: 0, y: 0 };
    }
    const p = new DOMPoint(e.clientX, e.clientY).matrixTransform(ctm.inverse());
    return { x: p.x, y: p.y };
  }

  /** The place on the canvas, scrolled as it is, of a box in the drawing. */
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

  /** The elements drawn that are not containers. */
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

  /** The element under a point of the drawing, leaving containers out. */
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

  /**
   * How the drag of one element to `box` is shown: the node it goes into or joins, which gets an
   * outline, and what letting go does. A group is called one, as its frame looks like a container's.
   */
  #dropShown(
    view: RenderedView,
    g: Extract<Gesture, { kind: 'move' }>,
    box: Box,
  ): { onto?: { id: string; box: Box }; label?: string } {
    const outlined = (id: string) => {
      const at = view.nodes[id];
      return at ? { onto: { id, box: at } } : {};
    };
    if (g.join !== undefined) {
      return { ...outlined(g.join), label: `join ${this.nameOf(g.join)}` };
    }
    if (!g.into) {
      const hint = this.previewDrop(g.id, box, g.freeform);
      return hint ? { label: describeHint(hint, this.nameOf) } : {};
    }
    if ('group' in g.into) {
      const { group } = g.into;
      const into = view.groups.find((d) => d.id === group);
      if (into) {
        return { ...outlined(into.node), label: `into group ${into.name}` };
      }
      const from = outermostGroup(view.groups, g.id); // it leaves the ones inside that too
      return from ? { label: `out of group ${from.name}` } : {};
    }
    const { parent } = g.into;
    if (view.nodes[parent]) {
      return { ...outlined(parent), label: `into ${this.nameOf(parent)}` };
    }
    const from = view.parents[g.id];
    return from === undefined ? {} : { label: `out of ${this.nameOf(from)}` };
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

  /** The selected decoration when it is selected alone. */
  #soleDecoration(): DrawnDecoration | undefined {
    const sel = this.#selection;
    const decorations = decorationsOf(sel);
    if (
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

  /** How far that box is turned: a decoration never is. */
  #targetTurn(g: { target?: string; targetDecoration?: number }): number {
    return g.target === undefined || g.targetDecoration !== undefined
      ? 0
      : this.#rotation(g.target);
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
      return encloses(area, r);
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
          return routeInside(view.edges[part]) && encloses(area, box);
        })
      );
    });
    const groups = view.groups
      .filter((g) => {
        const box = view.nodes[g.node];
        return !!box && encloses(area, box);
      })
      .map((g) => g.id);
    const decorations = view.decorations.filter((d) => encloses(area, d.box)).map((d) => d.index);
    return { elements, relationships, groups, decorations };
  }

  /** The selection a band shows while dragged and makes when let go. */
  #banded(g: Extract<Gesture, { kind: 'band' }>): Selection {
    const add = this.#enclosed(g.start, g.at);
    return g.extend ? united(this.#selection, add) : add;
  }

  /**
   * The box a move would drop, on the guides or the grid where it goes by them. Undefined when the
   * thing moved is gone.
   */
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

  /**
   * Drops a press or a move that has not ended, since a cancelled drag or another drawing makes its
   * targets wrong.
   */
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

  /** The one selected note, text, legend or box at a place, which a corner handle resizes. */
  #resizableDecoration(): DrawnDecoration | undefined {
    const d = this.#soleDecoration();
    return d?.movable ? d : undefined;
  }

  /** The one selected note, text or legend, which can be made as large as its content. */
  get fittable(): number | undefined {
    const d = this.#resizableDecoration();
    return d && d.kind !== 'box' ? d.index : undefined;
  }

  /** The one selected node, when it can be turned. */
  #rotatable(): string | undefined {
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
    return view.nodes[id] && !view.unturnable.includes(id) ? id : undefined;
  }

  /**
   * The handle that turns the selected element, and where it is. Undefined when it can't be turned.
   */
  #rotateHandle(): { id: string; at: Point } | undefined {
    const id = this.#rotatable();
    if (id === undefined) {
      return undefined;
    }
    const reach = ROTATE_REACH * Math.max(1, this.#unitsPerPixel());
    return { id, at: rotateHandle(this.#view!.nodes[id]!, this.#rotation(id), reach) };
  }

  /**
   * The selected line, when its bends can be edited: only in a view with fixed positions, with
   * nothing else selected.
   */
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

  /**
   * The element whose border an end of a line can be dragged along: in a fixed view, unless the
   * layout places that end itself (`placedEnds`).
   */
  #borderOf(line: string, end: End): string | undefined {
    const view = this.#view;
    const id = view?.ends[line]?.[end];
    return view?.algorithm === 'fixed' &&
      id !== undefined &&
      view.nodes[id] &&
      !entryOf(view.placedEnds, line)?.includes(end)
      ? id
      : undefined;
  }

  /**
   * The line drawn within reach of `p`, or labelled there, that a line's end may go to (`takes`):
   * the nearest, or where that one ends on another, the other. A line a view draws for ones it
   * hides has no ends, so nothing ends on it; `takes` refuses what only a notation draws.
   */
  #lineAt(p: Point, takes: (id: string) => boolean): string | undefined {
    const view = this.#view;
    if (!view || this.#sequence()) {
      return undefined;
    }
    const reach = LINE_REACH * this.#unitsPerPixel();
    const near = new Map<string, number>();
    for (const id of Object.keys(view.ends)) {
      // Its label is the line too, but another line that runs under the label is meant before it.
      const labelled = routesOf(view, id).some(({ label }) => label && inside(label, p));
      const away = Math.min(this.#distanceTo(view, id, p), labelled ? reach : Infinity);
      if (away <= reach && takes(id)) {
        near.set(id, away);
      }
    }
    return nearestLine(near, view.ends);
  }

  /** How far `p` is from line `id` as it is drawn. */
  #distanceTo(view: RenderedView, id: string, p: Point): number {
    let drawn = this.#drawnPoints.get(id);
    if (!drawn) {
      const d = this.#drawnPath(view, id);
      const points = d === undefined ? undefined : pathPoints(d);
      drawn = points ? [points] : routesOf(view, id).map((route) => route.points);
      this.#drawnPoints.set(id, drawn);
    }
    return Math.min(...drawn.map((points) => distanceToLine(p, points)));
  }

  /** What a line's end dragged to `p` does: what it goes to, or what becomes of it on its box. */
  #endAt(
    line: string,
    end: End,
    p: Point,
  ): { target?: string; targetLine?: string; drop?: EndDrop } {
    const view = this.#view;
    const ends = view?.ends[line];
    if (!view || !ends) {
      return {};
    }
    // A port near the pointer first; see reconnects for where an end may not go.
    const px = this.#unitsPerPixel();
    const turn = (id: string) => this.#rotation(id);
    const port = portAt(view.ports, view.nodes, turn, p, PORT_REACH * px);
    const target = port ?? this.#elementAt(p);
    // A line is over the container it is drawn in, and under the other elements.
    const over =
      target === undefined || (port === undefined && view.containers.includes(target))
        ? this.#lineAt(p, (id) => lineTakes(id, line, view.ends))
        : undefined;
    const other = end === 'source' ? ends.target : ends.source;
    const bounds = (id: string) =>
      view.nodes[id] && view.ports[id] === undefined
        ? rotatedBounds(view.nodes[id], turn(id))
        : undefined;
    const under =
      target === undefined
        ? undefined
        : {
            id: target,
            free: reconnects(target, ends[end], other, view.ports),
            bounds: bounds(target),
          };
    const on = this.#borderOf(line, end);
    const box = on === undefined ? undefined : view.nodes[on];
    if (on === undefined || !box) {
      return over === undefined ? endGoes(under, undefined, undefined) : { targetLine: over };
    }
    const drop = endDrop(box, turn(on), entryOf(view.outlines, on), p, BORDER_REACH * px, {
      step: this.#grid,
      middle: MIDDLE_REACH * px,
    });
    // Along its own border the end stays on it, whatever other lines meet it there.
    if (over !== undefined && drop?.kind !== 'fix') {
      return { targetLine: over };
    }
    return endGoes(under, { id: on, bounds: rotatedBounds(box, turn(on)) }, drop);
  }

  /**
   * The box a resize would leave. Undefined until it has moved, or when the thing resized is gone.
   */
  #resized(g: Extract<Gesture, { kind: 'resize' }>): Box | undefined {
    if (g.decoration !== undefined) {
      const d = this.#decoration(g.decoration);
      return d && g.moved
        ? resizedBox(d.box, 0, g.handle, g.start, g.at, g.keep, {
            step: this.#grid,
            fixed: d.pinned,
          })
        : undefined;
    }
    const b = this.#view?.nodes[g.id];
    if (!b || !g.moved) {
      return undefined;
    }
    return resizedBox(b, this.#rotation(g.id), g.handle, g.start, g.at, g.keep, {
      step: this.#grid,
      fixed: this.#view!.algorithm === 'fixed',
    });
  }

  /**
   * The angle a rotation would leave. Undefined until it has moved, or when the element is gone.
   */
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

  /** The id of the element or line that a part of the drawing belongs to. */
  static #hit(target: EventTarget | null, cls: 'dd-node' | 'dd-edge'): string | undefined {
    return (target as Element | null)?.closest?.(`.${cls}`)?.getAttribute('data-id') ?? undefined;
  }

  /**
   * Whether a press on the canvas's own room is on one of its scrollbars: along the right edge
   * while the drawing is taller than the canvas, or along the bottom while it is wider. A
   * scrollbar that takes room of its own lies past the canvas's client box, however wide the
   * page's zoom makes it; one drawn over the content takes no room, so the strip it is drawn in
   * (`SCROLLBAR_REACH`) counts as well. Such a one wider than the strip, on a page zoomed far
   * out, is not told from the canvas.
   */
  #onScrollbar(e: { clientX: number; clientY: number }): boolean {
    const box = this.getBoundingClientRect();
    const right = Math.min(
      box.left + this.clientLeft + this.clientWidth,
      box.right - SCROLLBAR_REACH,
    );
    const bottom = Math.min(
      box.top + this.clientTop + this.clientHeight,
      box.bottom - SCROLLBAR_REACH,
    );
    return (
      (this.scrollHeight > this.clientHeight && e.clientX >= right) ||
      (this.scrollWidth > this.clientWidth && e.clientY >= bottom)
    );
  }

  // ── Pointer gestures ──

  /**
   * A press on `target`: what the pointer is on, or the drawing for a press on the room around it.
   *
   * A handle's gesture captures the pointer on the drawing, not on the handle: the overlay is
   * drawn again as the pointer moves, which removes the handle and its capture with it, and the
   * release outside the drawing was then lost (a resize dragged past its edge did nothing).
   */
  #onPointerDown(e: PointerEvent, target: Element = e.target as Element): void {
    if (this.#editor) {
      return;
    }
    this.focus();
    const p = this.#toSvg(e);
    const grip = Number(target.getAttribute('data-handle'));
    const corner = target.classList.contains('dd-resize');
    const resizing = corner ? this.#resizable() : undefined;
    const resized = corner ? this.#resizableDecoration() : undefined;
    if (resized) {
      this.#gesture = {
        kind: 'resize',
        id: '',
        decoration: resized.index,
        handle: grip,
        start: p,
        at: p,
        moved: false,
        keep: false,
      };
      this.#svg.setPointerCapture?.(e.pointerId);
      return;
    }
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
          ? { kind: 'connect', from: target.getAttribute('data-for')!, start: p, to: p }
          : { kind: 'connect', from: '', start: p, to: p, fromDecoration: Number(decoration) };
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
      if (!has) {
        now = extend
          ? { ...sel, decorations: [...decorations, index] }
          : { elements: [], relationships: [], decorations: [index] };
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
        takeOut: has && extend,
        decoration: index,
        extend,
        ...(extend && !has ? { before: sel } : {}),
      };
    } else if (group) {
      const groups = groupsOf(sel);
      const has = groups.includes(group.id);
      let now = sel;
      if (!has) {
        now = extend
          ? { ...sel, groups: [...groups, group.id] }
          : { elements: [], relationships: [], groups: [group.id] };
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
        takeOut: has && extend,
        group: group.id,
      };
    } else if (node) {
      const has = sel.elements.includes(node);
      let now = sel;
      if (!has) {
        now = extend
          ? { ...sel, elements: [...sel.elements, node] }
          : { elements: [node], relationships: [] };
        this.#select(now);
      }
      const several =
        now.elements.length > 1 ||
        now.relationships.length > 0 ||
        groupsOf(now).length > 0 ||
        decorationsOf(now).length > 0;
      this.#gesture = {
        kind: 'press',
        id: node,
        start: p,
        narrow: has && several && !extend,
        takeOut: has && extend,
      };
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

  /**
   * Goes on with the gesture: turns a press into a drag once it moves far enough, and works out and
   * shows what letting go here would do.
   */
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
        // The press may have added the box; a band adds only what it encloses, as from empty canvas.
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
      // A ball or a socket over another one joins it, rather than going into a container. Else over
      // another box that can hold one, or a group's frame, it goes in; off the one it is drawn in,
      // out (see reparentTarget).
      const view = this.#view;
      const free = view !== undefined && !this.#grouped(next) && g.decoration === undefined;
      const loose = e.metaKey || e.ctrlKey;
      const onto = free ? this.#joinableAt(g.id, p) : undefined;
      // With ⌘/Ctrl it stays in its group, whose frame grows with it, and goes into no other.
      const into =
        free && onto === undefined
          ? reparentTarget(loose ? { ...view, groups: [] } : view, g.id, p, (id) =>
              this.#rotation(id),
            )
          : undefined;
      if (into) {
        next.into = into;
      }
      if (onto !== undefined) {
        next.join = onto;
      }
      if (g.decoration !== undefined && !loose && this.#decoration(g.decoration)?.front) {
        const attach =
          view &&
          attachTarget(view, p, (id) => this.#rotation(id), ATTACH_REACH * this.#unitsPerPixel());
        if (attach) {
          next.attach = attach;
        }
      }
      // A plain drop lines up with its neighbours, unless ⌘/Ctrl is held or it joins an
      // interface. A lifeline's head goes by its order, not by where it is let go.
      if (g.kind === 'press') {
        this.#dropGuides();
      }
      if (loose) {
        next.loose = true;
      } else if (
        this.#guides &&
        // Attached to an element, a note goes beside it.
        !next.attach &&
        // Into or out of a container or a group the layout places it, except in a fixed view.
        onto === undefined &&
        (!into || view?.algorithm === 'fixed') &&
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
      const { target: _target, targetLine: _line, targetDecoration: _decoration, ...rest } = g;
      let to: { target?: string; targetLine?: string; targetDecoration?: number } = {};
      if (g.fromDecoration !== undefined) {
        // From a decoration: an arrow to an element or another decoration.
        const t = this.#arrowTargetAt(p);
        if (t && 'element' in t) {
          to = { target: t.element };
        } else if (t && t.decoration !== g.fromDecoration) {
          to = { targetDecoration: t.decoration };
        }
      } else {
        // From an element: a relationship to another element or a line, or an arrow to a
        // decoration. The handle is on the way of a line that leaves the element there, so a click
        // on it, or a drag let go beside it, is no drop on that line.
        const front = this.#decorationAt(p, true);
        const target = this.#nodeAt(p);
        const slip = 2 * LINE_REACH * this.#unitsPerPixel();
        const line =
          target === undefined && Math.hypot(p.x - g.start.x, p.y - g.start.y) > slip
            ? this.#lineAt(p, (id) => lineTakesNew(id, g.from, this.#view?.ends ?? {}))
            : undefined;
        const box = target === undefined ? this.#decorationAt(p, false) : undefined;
        if (front && front.kind !== 'arrow') {
          to = { targetDecoration: front.index };
        } else if (target !== undefined && target !== g.from) {
          to = { target };
        } else if (line !== undefined) {
          to = { targetLine: line };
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
      const away = Math.hypot(p.x - g.start.x, p.y - g.start.y);
      if (!g.moved && away < DRAG_THRESHOLD) {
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
      this.#gesture = {
        kind: 'reconnect',
        id: g.id,
        end: g.end,
        start: g.start,
        to: p,
        moved: true,
        // Brought back to where it was, the end stays as it is: in pixels, as the reaches are.
        ...(away < DRAG_THRESHOLD * this.#unitsPerPixel() ? {} : this.#endAt(g.id, g.end, p)),
      };
      this.#drawOverlay();
    }
  }

  /** Ends the gesture and sends the event for what it did, if anything. */
  #onPointerUp(e: PointerEvent): void {
    this.#onPointerMove(e);
    const g = this.#gesture;
    this.#gesture = { kind: 'idle' };
    this.#dropGuides();
    if (g.kind === 'move' && g.attach) {
      this.#emit('dd-attach-decoration', { index: g.decoration, ...g.attach });
    } else if (g.kind === 'move' && g.decoration !== undefined) {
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
      if (box && g.join !== undefined) {
        this.#emit('dd-join', { dropped: g.id, onto: g.join });
      } else if (box && g.into) {
        const type = 'group' in g.into ? 'dd-regroup' : 'dd-reparent';
        this.#emit(type, { id: g.id, ...g.into, box, freeform: g.freeform });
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
    } else if (g.kind === 'press' && g.takeOut) {
      const sel = this.#selection;
      this.#select(
        g.decoration !== undefined
          ? { ...sel, decorations: decorationsOf(sel).filter((x) => x !== g.decoration) }
          : g.group !== undefined
            ? { ...sel, groups: groupsOf(sel).filter((x) => x !== g.group) }
            : { ...sel, elements: sel.elements.filter((x) => x !== g.id) },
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
    } else if (g.kind === 'connect') {
      const target = endTargetOf(g);
      if (target !== undefined) {
        this.#emit('dd-connect', { source: g.from, target });
      }
    } else if (g.kind === 'resize') {
      const box = this.#resized(g);
      const index = g.decoration;
      if (box && index !== undefined) {
        this.#emit('dd-resize-decoration', { index, box });
      } else if (box) {
        this.#emit('dd-resize', { id: g.id, box });
      }
      // The pointer is the drawing's while it is held, so the browser's dblclick may name the
      // drawing instead of the corner, or not come: a double-click is told apart here instead.
      const tap = this.#gripTap;
      const held = index ?? g.id;
      if (g.moved) {
        this.#gripTap = undefined;
      } else if (tap && tap.held === held && e.timeStamp - tap.time < DOUBLE_TAP_MS) {
        this.#gripTap = undefined;
        if (index !== undefined) {
          this.#emit('dd-fit-decoration', { index });
        } else {
          this.#emit('dd-fit', { id: g.id });
        }
      } else {
        this.#gripTap = { held, time: e.timeStamp };
      }
    } else if (g.kind === 'rotate') {
      const degrees = this.#turned(g);
      if (degrees !== undefined && degrees !== this.#rotation(g.id)) {
        // A parent the view does not draw has no turn, and its children are not drawn in it.
        const parent = this.#view?.parents[g.id];
        const around = parent === undefined ? 0 : this.#rotation(parent);
        this.#emit('dd-rotate', { id: g.id, degrees: ownTurn(degrees, around) });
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
    } else if (g.kind === 'reconnect') {
      const target = endTargetOf(g);
      if (target !== undefined) {
        this.#emit('dd-reconnect', { id: g.id, end: g.end, target });
      } else if (g.drop) {
        const at = g.drop.kind === 'fix' ? g.drop.at : undefined;
        this.#emit('dd-fix-end', { id: g.id, end: g.end, at });
      }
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

  /** Edits the name of the selected element, or the label of the selected line, in place. */
  editLabel(): void {
    this.#startEditing();
  }

  /**
   * The group that a click at `e` selects: the smallest one drawn there, unless a line, a note or
   * something smaller is there too.
   */
  groupUnder(e: MouseEvent): string | undefined {
    const at = e.composedPath()[0] ?? null;
    if (DiagramCanvas.#hit(at, 'dd-edge') !== undefined) {
      return undefined;
    }
    const p = this.#toSvg(e);
    const back = this.#decorationAt(p, true)
      ? undefined
      : this.#behind(DiagramCanvas.#hit(at, 'dd-node'), p);
    return back && 'group' in back ? back.group.id : undefined;
  }

  /** The selected group, when nothing else is selected. */
  #onlyGroup(): string | undefined {
    const { elements, relationships } = this.#selection;
    const groups = groupsOf(this.#selection);
    return groups.length === 1 &&
      !elements.length &&
      !relationships.length &&
      !decorationsOf(this.#selection).length
      ? groups[0]
      : undefined;
  }

  /**
   * Opens the field that edits a name, a label or a title over what it belongs to: what was
   * double-clicked, or else what is selected. Enter or leaving it applies the text, and Escape
   * drops it.
   */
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
    const framed = e ? this.groupUnder(e) : this.#onlyGroup();
    const group = framed === undefined ? undefined : view.groups.find((g) => g.id === framed);
    let at: Box | undefined;
    let value = '';
    let commit: (v: string) => void;
    if (group && view.nodes[group.node]) {
      const box = view.nodes[group.node]!;
      // Over its title, which is at the top of the frame.
      at = this.#toLocal({ ...box, height: Math.min(box.height, GROUP_TITLE_HEIGHT) });
      value = group.name;
      commit = (v) => {
        const name = v.trim().replace(/\s*\n\s*/g, ' '); // one line, as the frame draws it
        if (name !== value) {
          this.#emit('dd-rename-group', { id: group.id, name });
        }
      };
    } else if (node && view.nodes[node]) {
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
    // Enter commits it, Shift+Enter starts a new line: a name and a label can both have several.
    // A group's title has one.
    const input = Object.assign(document.createElement('textarea'), {
      className: 'inline-edit',
      value,
      rows: 1,
      title: group ? '' : LINES_HINT,
    });
    const named = group !== undefined || node !== undefined;
    input.setAttribute(
      'aria-label',
      group ? 'Group title' : named ? 'Element name' : 'Relationship label',
    );
    // What it shows for `value`, to tell a text left as it was, however the field writes it.
    const opened = input.value;
    // Not wider than what the canvas shows: past its edge the field would be cut off.
    const most = Math.min(LABEL_FIELD_WIDTH, this.clientWidth || LABEL_FIELD_WIDTH);
    const least = Math.max(120, at.width);
    /** Where a field of this width starts: at the item, or further left where the canvas ends. */
    const start = (width: number) => {
      const right = this.scrollLeft + this.clientWidth - width;
      return Math.max(this.scrollLeft, Math.min(at.x, right));
    };
    // A frame can be as wide as the drawing.
    const framedWidth = Math.min(least, most);
    Object.assign(
      input.style,
      group
        ? { left: `${start(framedWidth)}px`, width: `${framedWidth}px` }
        : { left: `${at.x}px`, width: `${least}px` },
    );
    // The field grows with its lines. A name wraps in its box; a label is as wide as its lines, and
    // moves left where the canvas ends.
    const fit = () => {
      if (!named) {
        Object.assign(input.style, { whiteSpace: 'pre', width: '0' });
        // `scrollWidth` leaves out the padding after the text, and rounds the text's width down.
        const width = Math.min(Math.max(least, input.scrollWidth + 12), most);
        const left = `${start(width)}px`;
        Object.assign(input.style, { whiteSpace: '', width: `${width}px`, left });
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
      if (save && input.value !== opened) {
        commit(input.value);
      }
      input.remove();
      this.#editor = undefined;
      this.removeAttribute('data-editing');
      this.focus();
    };
    input.onkeydown = (ev) => {
      ev.stopPropagation();
      if (group ? appliesLine(ev) : appliesLines(ev)) {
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
    this.setAttribute('data-editing', ''); // the app takes its toolbar off the field
    fit();
    // Over the middle of what it edits; from there it grows down.
    input.style.top = `${at.y + at.height / 2 - Math.max(14, input.offsetHeight / 2)}px`;
    input.focus();
    input.select();
  }

  // ── Keys ──

  /** The canvas's own keys: undo and redo, select all, delete, rename and Escape. */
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
      this.#backdropSvg = redraw(this.#backdrop, '', this.#backdropSvg);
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
    this.#backdropSvg = redraw(this.#backdrop, parts.join(''), this.#backdropSvg);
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
    const groups = new Set(groupsOf(this.#selection));
    const boxes = Array.from(
      this.#scene.querySelectorAll('.dd-node[data-id], .dd-edge[data-id], .dd-group[data-id]'),
    )
      .filter((el) =>
        (el.classList.contains('dd-group') ? groups : ids).has(el.getAttribute('data-id')!),
      )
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

  /**
   * The overlay of a sequence diagram: the selected step, with the handles on its ends, and what a
   * gesture on the steps would do.
   */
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

  /** The path the scene draws line `id` with, when it is drawn whole. */
  #drawnPath(view: RenderedView, id: string): string | undefined {
    return Object.hasOwn(view.edges, id) ? this.#drawnPaths().get(id) : undefined;
  }

  /**
   * The marks over line `id` in class `cls`: the path the scene draws it with when it is drawn
   * whole, so a curved or rounded line's highlight follows its curve, else a polyline through
   * each of its routes (a line drawn as connectors, or one not drawn yet).
   */
  #lineMarks(view: RenderedView, id: string, cls: string): string[] {
    const d = this.#drawnPath(view, id);
    if (d) {
      return [`<path class="${cls}" d="${escapeXml(d)}"/>`];
    }
    return routesOf(view, id).map(
      (route) =>
        `<polyline class="${cls}" points="${route.points.map((p) => `${p.x},${p.y}`).join(' ')}"/>`,
    );
  }

  /**
   * A tutorial's ring on line `id`: round its label, or along the line when it has none. With
   * `end`, round the circle at that end, which the caller names only while the circle shows.
   */
  #lineRing(view: RenderedView, id: string, end: End | undefined): string[] {
    const points = end === undefined ? undefined : entryOf(view.edges, id)?.points;
    const at = points && (end === 'source' ? points[0] : points[points.length - 1]);
    if (at) {
      return [`<circle class="ring" cx="${at.x}" cy="${at.y}" r="13"/>`];
    }
    const label = routesOf(view, id)[0]?.label;
    return label
      ? [
          `<rect class="ring" x="${label.x - 6}" y="${label.y - 6}" width="${label.width + 12}" height="${label.height + 12}" rx="9"/>`,
        ]
      : this.#lineMarks(view, id, 'ring');
  }

  /**
   * Draws what goes over the drawing: the outlines of what is selected or pointed at, the handles,
   * the guides, and the preview of the gesture.
   */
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
        const onto = g.attach && view.nodes[g.attach.element];
        if (box && g.attach && onto) {
          // The element it is attached to, outlined, with the side it goes to; the layout says
          // how far out, past what is drawn there.
          const { element, side } = g.attach;
          const degrees = this.#rotation(element);
          const { x, y, width, height } = rotatedBounds(onto, degrees);
          const [p, q] = sideOf({ x: x - 3, y: y - 3, width: width + 6, height: height + 6 }, side);
          const place = `${side.replace('-', ' ')} ${this.nameOf(element)}`;
          parts.push(
            ghost(box, 'ghost'),
            `<rect class="drop-into" x="${onto.x - 3}" y="${onto.y - 3}" width="${onto.width + 6}" height="${onto.height + 6}" rx="8"${turn(onto, degrees)}/>`,
            `<line class="drop-side" x1="${p.x}" y1="${p.y}" x2="${q.x}" y2="${q.y}"/>`,
            `<text class="hint-label" x="${box.x}" y="${box.y - 10}">${escapeXml(place)}</text>`,
          );
        } else if (box) {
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
          const { onto, label } = this.#dropShown(view, g, box);
          if (onto) {
            // What it goes into, outlined.
            const { x, y, width, height } = onto.box;
            parts.push(
              `<rect class="drop-into" x="${x - 3}" y="${y - 3}" width="${width + 6}" height="${height + 6}" rx="8"${turn(onto.box, this.#rotation(onto.id))}/>`,
            );
          }
          if (label !== undefined) {
            parts.push(
              `<text class="hint-label" x="${box.x}" y="${box.y - 10}">${escapeXml(label)}</text>`,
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
          parts.push(ghost(target, 'connect-target', this.#targetTurn(g)));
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
            parts.push(ghost(target, 'connect-target', this.#targetTurn(g)));
          } else if (g.targetLine !== undefined) {
            parts.push(...this.#lineMarks(view, g.targetLine, 'connect-edge'));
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
          parts.push(ghost(target, 'connect-target', this.#targetTurn(g)));
        }
      } else if (g.kind === 'reconnect') {
        // The line as it would be: from the end that stays to the pointer, or on its box through
        // its bends to where the end is fixed.
        const points = view.edges[g.id]?.points;
        const fixed = points && (g.end === 'source' ? points[points.length - 1] : points[0]);
        if (g.drop?.kind === 'fix') {
          const { at, point } = g.drop;
          const bends = this.#bendablePart(g.id).slice(1, -1);
          const line = g.end === 'source' ? [point, ...bends, fixed] : [fixed, ...bends, point];
          parts.push(
            `<polyline class="bent" points="${line.flatMap((q) => (q ? [`${q.x},${q.y}`] : [])).join(' ')}"/>`,
            `<circle class="dd-end" cx="${point.x}" cy="${point.y}" r="6"/>`,
            `<text class="hint-label" x="${point.x + 10}" y="${point.y - 10}">${g.end === 'source' ? 'from' : 'to'} ${at.x}, ${at.y}</text>`,
          );
        } else if (fixed) {
          parts.push(
            `<line class="connect-line" x1="${fixed.x}" y1="${fixed.y}" x2="${g.to.x}" y2="${g.to.y}"/>`,
          );
        }
        const target = g.target === undefined ? undefined : view.nodes[g.target];
        if (target) {
          parts.push(ghost(target, 'connect-target', this.#targetTurn(g)));
        } else if (g.targetLine !== undefined) {
          parts.push(...this.#lineMarks(view, g.targetLine, 'connect-edge'));
        }
        if (g.drop?.kind === 'release') {
          parts.push(
            `<text class="hint-label" x="${g.to.x + 10}" y="${g.to.y - 10}">let go</text>`,
          );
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
      const resizable = busy ? undefined : this.#resizable();
      const sized = busy ? undefined : this.#resizableDecoration();
      const b = sized?.box ?? (resizable === undefined ? undefined : view.nodes[resizable]);
      if (b) {
        const degrees = resizable === undefined ? 0 : this.#rotation(resizable);
        const title =
          sized?.kind === 'box'
            ? 'Drag to resize'
            : 'Drag to resize, double-click to fit the content';
        corners(b).forEach((corner, i) => {
          const c = rotatePoint(corner, center(b), degrees);
          const spin = degrees ? ` transform="rotate(${degrees} ${c.x} ${c.y})"` : '';
          parts.push(
            `<rect class="dd-resize" data-handle="${i}" id="${cornerId(String(i))}" x="${c.x - GRIP}" y="${c.y - GRIP}" width="${2 * GRIP}" height="${2 * GRIP}" rx="1"${spin}><title>${title}</title></rect>`,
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
          `<circle class="dd-handle" id="${CONNECT_HANDLE_ID}" data-for="${escapeXml(handleFor!)}" cx="${c.x}" cy="${c.y}" r="7"><title>Drag to another element or a line to connect</title></circle>`,
        );
      }
      // Arrows are not drawn on a sequence view's canvas.
      const sole = busy || seq ? undefined : this.#soleDecoration();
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
            const title =
              this.#borderOf(line, end) === undefined
                ? 'Drag to another element, port or line to reconnect'
                : 'Drag along the border to fix the end there, into the box to let it go, or to another element, port or line to reconnect';
            parts.push(
              `<circle class="dd-end" id="${end === 'source' ? SOURCE_END_ID : TARGET_END_ID}" data-for="${escapeXml(line)}" data-end="${end}" cx="${p.x}" cy="${p.y}" r="6"><title>${title}</title></circle>`,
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
      // What a tutorial points at, on top; not while a drag is doing what it asks.
      const stepping = g.kind === 'step-move' || g.kind === 'step-add' || g.kind === 'step-end';
      for (const ring of busy || (stepping && g.moved) ? [] : this.#rings) {
        if ('lifeline' in ring || 'step' in ring) {
          parts.push(...(seq ? stepRing(seq, ring) : []));
          continue;
        }
        if ('line' in ring) {
          // The circle at an end shows while the line is the one selected. Dragged, the circle
          // is gone from there, and the ring with it.
          const shown = line === ring.line ? ring.end : undefined;
          if (!(shown !== undefined && g.kind === 'reconnect' && g.end === shown)) {
            parts.push(...this.#lineRing(view, ring.line, shown));
          }
          continue;
        }
        const b = view.nodes[ring.id];
        if (!b) {
          continue;
        }
        if (ring.handle && hb && handleFor === ring.id) {
          const c = rotatePoint(
            { x: b.x + b.width + 10, y: b.y + b.height / 2 },
            center(b),
            this.#rotation(ring.id),
          );
          parts.push(`<circle class="ring" cx="${c.x}" cy="${c.y}" r="13"/>`);
        } else {
          parts.push(
            `<rect class="ring" x="${b.x - 7}" y="${b.y - 7}" width="${b.width + 14}" height="${b.height + 14}" rx="11"${turn(b, this.#rotation(ring.id))}/>`,
          );
        }
      }
      this.#svg.classList.toggle('dragging', busy);
    }
    this.#overlaySvg = redraw(this.#overlay, parts.join(''), this.#overlaySvg);
    this.#markSelection();
  }
}

/** A tutorial's ring on a sequence diagram: round a lifeline, or round each part of a step. */
function stepRing(
  seq: SequenceSteps,
  ring: { readonly lifeline: string } | { readonly step: number },
): string[] {
  if ('lifeline' in ring) {
    const line = entryOf(seq.lifelines, ring.lifeline);
    return line
      ? [
          `<rect class="ring" x="${line.x - 6}" y="${line.top}" width="12" height="${line.bottom - line.top}" rx="6"/>`,
        ]
      : [];
  }
  return seq.hits
    .filter((hit) => seq.lines[hit.line]?.row === ring.step)
    .map(
      ({ box }) =>
        `<rect class="ring" x="${box.x - 6}" y="${box.y - 6}" width="${box.width + 12}" height="${box.height + 12}" rx="9"/>`,
    );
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

/** Points just inside a box's corners, from the top left clockwise. */
function insideCorners(b: Box): Point[] {
  const inset = Math.min(4, b.width / 4, b.height / 4);
  return [
    { x: b.x + inset, y: b.y + inset },
    { x: b.x + b.width - inset, y: b.y + inset },
    { x: b.x + b.width - inset, y: b.y + b.height - inset },
    { x: b.x + inset, y: b.y + b.height - inset },
  ];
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

/** What a line being drawn or reconnected would go to. */
function endTargetOf(g: { target?: string; targetLine?: string }): EndTarget | undefined {
  return g.targetLine === undefined ? g.target : { relationship: g.targetLine };
}

/**
 * What a line from element `source` goes to when `on`, a part of the drawing, is clicked: the
 * element or the line drawn there, by the ends of the view's lines. Nothing for `source` itself, or
 * for a line that takes none from it (lineTakesNew) or that the view draws for ones it hides.
 */
export function endTargetAt(
  on: Element,
  source: string,
  ends: RenderedView['ends'],
): EndTarget | undefined {
  const drawn = on.closest('.dd-node,.dd-edge');
  const id = drawn?.getAttribute('data-id');
  if (!drawn || !id || id === source) {
    return undefined;
  }
  if (drawn.classList.contains('dd-node')) {
    return id;
  }
  return Object.hasOwn(ends, id) && lineTakesNew(id, source, ends)
    ? { relationship: id }
    : undefined;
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

/**
 * A selection without what it would hold unseen. An element drawn as a row in another has no
 * outline, so it is selected only on its own (an interface just added to a component that lists
 * them, to be named in the properties): with others, Delete would take it with no sign it was going.
 */
function withoutUnseen(view: RenderedView | undefined, selection: Selection): Selection {
  const { elements, relationships } = selection;
  const others =
    elements.length > 1 ||
    relationships.length > 0 ||
    groupsOf(selection).length > 0 ||
    decorationsOf(selection).length > 0;
  return others && view && elements.some((id) => view.listed.includes(id))
    ? { ...selection, elements: elements.filter((id) => !view.listed.includes(id)) }
    : selection;
}

/** Whether nothing at all is selected. */
function isEmpty(selection: Selection): boolean {
  return (
    !selection.elements.length &&
    !selection.relationships.length &&
    !groupsOf(selection).length &&
    !decorationsOf(selection).length
  );
}

/** The area of a box. */
function area(b: Box): number {
  return b.width * b.height;
}

/** The outline of a box, as SVG, turned by `degrees` about its centre. */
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

/**
 * Text for SVG content or an attribute in double quotes, with `&`, `<`, `>` and `"` escaped. A
 * single quote is not, so it is not safe in an attribute in single quotes.
 */
function escapeXml(text: string): string {
  return text
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;');
}

/** Where the label of a line that has none would go: the middle of its middle segment. */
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
  const own = entryOf(view.edges, id);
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
      return `align ${
        hint.axis === 'across'
          ? 'with layer of'
          : hint.axis === 'horizontal'
            ? 'with row of'
            : 'with column of'
      } ${name(hint.elements[0]!)}`;
    case 'pinEnd':
      return `${hint.end} layer`;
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
