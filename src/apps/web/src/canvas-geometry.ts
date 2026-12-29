import type { Box, EdgeRoute, Point, SequenceSteps, StepLine } from '@diadraw/wasm';

/**
 * The geometry behind the canvas's handles, without the DOM, so it can be tested.
 */

export const MIN_SIZE = 10; // the smallest box a resize leaves
const SNAP_STEP = 15; // degrees a turn snaps to…
const SNAP_WITHIN = 5; // …when it is this close

/**
 * The points of a line its bends are edited on: as it was routed, before it was drawn aside from
 * lines on its track, so a drag writes the bends it was given.
 */
export function writtenPoints(route: EdgeRoute): readonly Point[] {
  return route.routed?.length ? route.routed : route.points;
}

export function center(b: Box): Point {
  return { x: b.x + b.width / 2, y: b.y + b.height / 2 };
}

/** `p` turned `degrees` clockwise (y down) about `about`. */
export function rotatePoint(p: Point, about: Point, degrees: number): Point {
  if (degrees === 0) {
    return p;
  }
  const r = (degrees * Math.PI) / 180;
  const c = Math.cos(r);
  const s = Math.sin(r);
  const dx = p.x - about.x;
  const dy = p.y - about.y;
  return { x: about.x + dx * c - dy * s, y: about.y + dx * s + dy * c };
}

/** The axis-aligned box around `b` turned `degrees` about its centre. */
export function rotatedBounds(b: Box, degrees: number): Box {
  if (degrees === 0) {
    return b;
  }
  const r = (degrees * Math.PI) / 180;
  const c = Math.abs(Math.cos(r));
  const s = Math.abs(Math.sin(r));
  const w = b.width * c + b.height * s;
  const h = b.width * s + b.height * c;
  const m = center(b);
  return { x: m.x - w / 2, y: m.y - h / 2, width: w, height: h };
}

export function inside(b: Box, p: Point): boolean {
  return p.x >= b.x && p.x <= b.x + b.width && p.y >= b.y && p.y <= b.y + b.height;
}

/** Whether `p` is in `b` turned `degrees` about its centre. */
export function insideTurned(b: Box, degrees: number, p: Point): boolean {
  return inside(b, rotatePoint(p, center(b), -degrees));
}

/**
 * The port at `p`, or within `reach` of its box (a port is small): the one whose centre is
 * nearest. `ports` maps each port to its owner, as RenderedView.ports does.
 */
export function portAt(
  ports: Readonly<Record<string, string>>,
  nodes: Readonly<Record<string, Box>>,
  rotation: (id: string) => number,
  p: Point,
  reach: number,
): string | undefined {
  let best: { id: string; distance: number } | undefined;
  for (const id of Object.keys(ports)) {
    const b = nodes[id];
    if (!b) {
      continue;
    }
    const grown = {
      x: b.x - reach,
      y: b.y - reach,
      width: b.width + 2 * reach,
      height: b.height + 2 * reach,
    };
    if (!insideTurned(grown, rotation(id), p)) {
      continue;
    }
    const c = center(b);
    const distance = Math.hypot(p.x - c.x, p.y - c.y);
    if (!best || distance < best.distance) {
      best = { id, distance };
    }
  }
  return best?.id;
}

/**
 * Whether a line's end on `moved`, whose other end is on `other`, may be dropped on `to`: not the
 * element or port it is on, nor the owner of its port (that keeps the port), nor the other end's
 * element or any of its ports (no line to itself). A port stands for its owner in `ports`.
 */
export function reconnects(
  to: string,
  moved: string,
  other: string,
  ports: Readonly<Record<string, string>>,
): boolean {
  const owner = (id: string) => ports[id] ?? id;
  return to !== moved && to !== owner(moved) && owner(to) !== owner(other);
}

/** A box's corners, clockwise from the top left. */
/** What `reparentTarget` reads of a rendered view (RenderedView has it all). */
export interface ContainerView {
  readonly algorithm: string;
  /** The boxes drawn by id: the elements', and those of group frames and connectors. */
  readonly nodes: Readonly<Record<string, Box>>;
  readonly elements: readonly string[];
  readonly holders: readonly string[];
  readonly ports: Readonly<Record<string, string>>;
  readonly parents: Readonly<Record<string, string>>;
  readonly scope: string | null;
  readonly attached: readonly string[];
  readonly rowTables: Readonly<Record<string, string>>;
  /** The elements that can't contain others, ports among them. */
  readonly closedToDrops: readonly string[];
}

/**
 * Whether element `id` can take a dropped node as its child: a container (one of the view's
 * `holders`), or any other box that could hold one. Not one of a kind that can't contain others (an
 * actor, a port, a UML interface, which a box dropped on it only joins or lands on), a table or one
 * of its rows, an adornment, an element drawn on another's edge or on a line, nor a box a notation
 * draws for a line (`~…`).
 */
function takesChildren(
  view: ContainerView,
  id: string,
  tables: ReadonlySet<string>,
  closed: ReadonlySet<string>,
): boolean {
  return (
    view.holders.includes(id) ||
    !(
      id.startsWith('~') ||
      closed.has(id) ||
      id in view.rowTables ||
      tables.has(id) ||
      view.attached.includes(id)
    )
  );
}

/**
 * Where node `id` dragged with the pointer at `p` would go: the smallest element under the pointer
 * that can take a child (takesChildren), whether it holds any yet or not, other than the node or
 * one inside it. A group's frame and a connector's circle are no elements, so a drop on one goes to
 * what is around it. With none there, it goes out of the container it is drawn in, to the view's
 * scope ('' for the top level). Undefined when it stays where it is: in its own parent, a parent
 * the view does not draw, a sequence view, or a port, a table's row, an adornment, a box a notation
 * draws for a line (`~…`) or an element drawn on another's edge, which never move.
 */
export function reparentTarget(
  view: ContainerView,
  id: string,
  p: Point,
  rotation: (id: string) => number,
): string | undefined {
  if (
    view.algorithm === 'sequence' ||
    id.startsWith('~') ||
    !view.nodes[id] ||
    id in view.ports ||
    id in view.rowTables ||
    view.attached.includes(id)
  ) {
    return undefined;
  }
  const now = view.parents[id];
  const prefix = `${id}.`;
  const insideIt = (c: string) => c === id || c.startsWith(prefix);
  const tables = new Set(Object.values(view.rowTables));
  const closed = new Set(view.closedToDrops);
  let best: { id: string; area: number } | undefined;
  for (const c of view.elements) {
    if (insideIt(c) || !takesChildren(view, c, tables, closed)) {
      continue;
    }
    const b = view.nodes[c];
    if (!b || !insideTurned(b, rotation(c), p)) {
      continue;
    }
    const area = b.width * b.height;
    if (!best || area < best.area) {
      best = { id: c, area };
    }
  }
  if (best) {
    return best.id === now ? undefined : best.id;
  }
  if (now === undefined || !view.nodes[now]) {
    return undefined;
  }
  const out = view.scope ?? '';
  return out === now ? undefined : out;
}

export function corners(b: Box): Point[] {
  return [
    { x: b.x, y: b.y },
    { x: b.x + b.width, y: b.y },
    { x: b.x + b.width, y: b.y + b.height },
    { x: b.x, y: b.y + b.height },
  ];
}

/** `v` on the nearest line of a grid of `step` (unchanged without a grid, `step` 0). */
export function snap(v: number, step: number): number {
  return step > 0 ? Math.round(v / step) * step : v;
}

/** How a resize lines up with a grid: its step (0: none), and whether the view is fixed. */
export interface ResizeGrid {
  readonly step: number;
  readonly fixed: boolean;
}

/**
 * The box a resize leaves: `handle` (a corner, clockwise from the top left) dragged from `start`
 * to `at`; the opposite corner stays. On a node turned `degrees` this happens in the node's own
 * frame, and the box is moved so the opposite corner stays where it is on screen. With `keep`,
 * both sides scale by one factor: the larger of the two the pointer asks for, so the box reaches
 * it, off the grid (a grid step rarely keeps a ratio). Otherwise, with a grid, an upright node in
 * a fixed view gets its dragged corner on a grid point; elsewhere (only the size is written) and
 * on a turned node the sides become whole grid steps.
 */
export function resizedBox(
  b: Box,
  degrees: number,
  handle: number,
  start: Point,
  at: Point,
  keep: boolean,
  grid: ResizeGrid = { step: 0, fixed: false },
): Box {
  const cs = corners(b);
  const fixed = cs[(handle + 2) % 4]!;
  const held = cs[handle]!;
  const delta = rotatePoint({ x: at.x - start.x, y: at.y - start.y }, { x: 0, y: 0 }, -degrees);
  let x = held.x + delta.x;
  let y = held.y + delta.y;
  const left = handle === 0 || handle === 3;
  const top = handle === 0 || handle === 1;
  if (keep && b.width > 0 && b.height > 0) {
    const s = Math.max(
      (left ? fixed.x - x : x - fixed.x) / b.width,
      (top ? fixed.y - y : y - fixed.y) / b.height,
      MIN_SIZE / b.width,
      MIN_SIZE / b.height,
    );
    x = fixed.x + (left ? -b.width : b.width) * s;
    y = fixed.y + (top ? -b.height : b.height) * s;
  } else if (grid.step > 0) {
    const g = grid.step;
    if (grid.fixed && degrees === 0) {
      // The corner is written where it is: on a grid point, the nearest one at least the smallest
      // size away from the fixed corner (which may itself be off the grid).
      x = left
        ? Math.min(snap(x, g), Math.floor((fixed.x - MIN_SIZE) / g) * g)
        : Math.max(snap(x, g), Math.ceil((fixed.x + MIN_SIZE) / g) * g);
      y = top
        ? Math.min(snap(y, g), Math.floor((fixed.y - MIN_SIZE) / g) * g)
        : Math.max(snap(y, g), Math.ceil((fixed.y + MIN_SIZE) / g) * g);
    } else {
      const least = Math.ceil(MIN_SIZE / g) * g;
      const w = Math.max(least, snap(left ? fixed.x - x : x - fixed.x, g));
      const h = Math.max(least, snap(top ? fixed.y - y : y - fixed.y, g));
      x = fixed.x + (left ? -w : w);
      y = fixed.y + (top ? -h : h);
    }
  } else {
    x = left ? Math.min(x, fixed.x - MIN_SIZE) : Math.max(x, fixed.x + MIN_SIZE);
    y = top ? Math.min(y, fixed.y - MIN_SIZE) : Math.max(y, fixed.y + MIN_SIZE);
  }
  const out = {
    x: Math.min(x, fixed.x),
    y: Math.min(y, fixed.y),
    width: Math.abs(x - fixed.x),
    height: Math.abs(y - fixed.y),
  };
  if (degrees !== 0) {
    const was = rotatePoint(fixed, center(b), degrees);
    const now = rotatePoint(fixed, center(out), degrees);
    out.x += was.x - now.x;
    out.y += was.y - now.y;
  }
  return out;
}

/**
 * The turn a rotate drag gives a node now turned `degrees`: as far as the pointer turned about the
 * node's centre from `start` to `at`, in (-180, 180], snapped to 15° steps within 5°, otherwise
 * whole degrees. Undefined when the pointer is on the centre.
 */
export function turned(b: Box, degrees: number, start: Point, at: Point): number | undefined {
  const c = center(b);
  if (at.x === c.x && at.y === c.y) {
    return undefined;
  }
  const angle = (p: Point) => (Math.atan2(p.y - c.y, p.x - c.x) * 180) / Math.PI;
  let d = (degrees + angle(at) - angle(start)) % 360;
  if (d > 180) {
    d -= 360;
  }
  if (d <= -180) {
    d += 360;
  }
  const snapped = Math.round(d / SNAP_STEP) * SNAP_STEP;
  d = Math.abs(d - snapped) <= SNAP_WITHIN ? snapped : Math.round(d);
  if (d <= -180) {
    d += 360;
  }
  return d === 0 ? 0 : d; // no -0
}

/**
 * Where a node's rotate handle is: off its top-right corner, diagonally, `reach` from it, turned
 * with the node.
 */
export function rotateHandle(b: Box, degrees: number, reach: number): Point {
  const d = reach / Math.SQRT2;
  return rotatePoint({ x: b.x + b.width + d, y: b.y - d }, center(b), degrees);
}

export function distanceToSegment(p: Point, a: Point, b: Point): number {
  const dx = b.x - a.x;
  const dy = b.y - a.y;
  const len = dx * dx + dy * dy;
  const t = len === 0 ? 0 : Math.max(0, Math.min(1, ((p.x - a.x) * dx + (p.y - a.y) * dy) / len));
  return Math.hypot(a.x + t * dx - p.x, a.y + t * dy - p.y);
}

const MAJOR = 5; // every fifth dot is stronger
// Pixels between drawn dots at least: closer ones read as a tint, not a grid. 5, so a 5-unit grid
// shows its own dots at 100% instead of only every fifth (which looks like a coarser grid than 10's).
const MIN_DOT_GAP = 5;

/**
 * The grid's dots at a zoom: the spacing of the minor dots and of the major ones (every fifth
 * step), in diagram units, each 0 when they would be closer than 5 pixels. Zoomed far out only the
 * major dots show, or none.
 */
export function gridDots(step: number, unitsPerPixel: number): { minor: number; major: number } {
  if (!(step > 0) || !Number.isFinite(step) || !(unitsPerPixel > 0)) {
    return { minor: 0, major: 0 };
  }
  const shows = (every: number) => (every / unitsPerPixel >= MIN_DOT_GAP ? every : 0);
  return { minor: shows(step), major: shows(step * MAJOR) };
}

// ── Sequence views (Canvas's step_at, lifeline_at, move_gap and dd::can_move_step_line) ──

// The depth of the steps a section or closing brace passes, moving down or up.
function contentDepth(moved: StepLine, down: boolean): number {
  return moved.depth + (moved.kind === 'close' && down ? 0 : 1);
}

// Passes the lines a section or closing brace moves past, one at a time, away from it; blocks
// nested in the steps it passes are passed whole (`nested` counts those entered and not left).
function passing(content: number, down: boolean) {
  let nested = 0;
  return {
    pass(l: StepLine): boolean {
      if (l.depth < content) {
        return false;
      }
      if (l.depth === content && l.kind === 'open') {
        nested += down ? 1 : -1;
      }
      if (l.depth === content && l.kind === 'close') {
        nested += down ? -1 : 1;
      }
      return nested >= 0;
    },
    outside: () => nested === 0,
  };
}

// The last line of a step, or of a frame or coregion with all its lines.
function blockEnd(lines: readonly StepLine[], line: number): number | undefined {
  const moved = lines[line]!;
  const end = moved.kind === 'open' ? moved.end : line;
  return end < line || end >= lines.length ? undefined : end;
}

/**
 * Whether line `line` can move to gap `gap` (the place before line `gap`; `lines.length` is after
 * the last) so that the steps still nest as they did and something changes: a step, or a frame
 * with its lines, goes to any gap outside itself; a section's line moves among its frame's steps;
 * a closing brace moves up past its block's last steps or down past the steps after it. Neither
 * of the last two passes into a block nested deeper. The core's `can_move_step_line`.
 */
export function canMoveStepLine(lines: readonly StepLine[], line: number, gap: number): boolean {
  const n = lines.length;
  const moved = lines[line];
  if (!moved || gap < 0 || gap > n) {
    return false;
  }
  if (moved.kind === 'step' || moved.kind === 'open') {
    const end = blockEnd(lines, line);
    return end !== undefined && (gap < line || gap > end + 1);
  }
  if (gap === line || gap === line + 1) {
    return false;
  }
  const down = gap > line;
  const p = passing(contentDepth(moved, down), down);
  if (down) {
    for (let i = line + 1; i < gap; i++) {
      if (!p.pass(lines[i]!)) {
        return false;
      }
    }
  } else {
    for (let i = line - 1; i >= gap; i--) {
      if (!p.pass(lines[i]!)) {
        return false;
      }
    }
  }
  return p.outside();
}

/** Every gap line `line` can move to, by `canMoveStepLine`, in one pass (the core's `movable_step_gaps`). */
export function movableStepGaps(lines: readonly StepLine[], line: number): boolean[] {
  const n = lines.length;
  const ok = new Array<boolean>(n + 1).fill(false);
  const moved = lines[line];
  if (!moved) {
    return ok;
  }
  if (moved.kind === 'step' || moved.kind === 'open') {
    const end = blockEnd(lines, line);
    if (end !== undefined) {
      for (let g = 0; g <= n; g++) {
        ok[g] = g < line || g > end + 1;
      }
    }
    return ok;
  }
  const below = passing(contentDepth(moved, true), true);
  for (let i = line + 1; i < n && below.pass(lines[i]!); i++) {
    ok[i + 1] = below.outside();
  }
  const above = passing(contentDepth(moved, false), false);
  for (let i = line - 1; i >= 0 && above.pass(lines[i]!); i--) {
    ok[i] = above.outside();
  }
  return ok;
}

/** The line a click at `p` picks: the smallest drawn part there, grown by `reach`. */
export function stepAt(seq: SequenceSteps, p: Point, reach: number): number | undefined {
  let best: { line: number; area: number } | undefined;
  for (const h of seq.hits) {
    const b = h.box;
    const grown = {
      x: b.x - reach,
      y: b.y - reach,
      width: b.width + 2 * reach,
      height: b.height + 2 * reach,
    };
    if (h.line >= seq.lines.length || !inside(grown, p)) {
      continue;
    }
    const area = b.width * b.height;
    if (!best || area < best.area) {
      best = { line: h.line, area };
    }
  }
  return best?.line;
}

/** The lifeline at `p` (within `reach` of its line, or on its head), the nearest one. */
export function lifelineAt(
  seq: SequenceSteps,
  heads: Readonly<Record<string, Box>>,
  p: Point,
  reach: number,
): string | undefined {
  let best: { id: string; distance: number } | undefined;
  for (const [id, l] of Object.entries(seq.lifelines)) {
    const distance = Math.abs(p.x - l.x);
    const head = heads[id];
    const onLine = distance <= reach && p.y >= l.top - reach && p.y <= l.bottom + reach;
    if (!onLine && !(head && inside(head, p))) {
      continue;
    }
    if (!best || distance < best.distance) {
      best = { id, distance };
    }
  }
  return best?.id;
}

/** The gap nearest `y`. */
export function nearestGap(seq: SequenceSteps, y: number): number | undefined {
  let best: number | undefined;
  seq.gaps.forEach((g, i) => {
    if (best === undefined || Math.abs(g - y) < Math.abs(seq.gaps[best]! - y)) {
      best = i;
    }
  });
  return best;
}

/**
 * The gap nearest `y` that line `line` can move to (`movable`, from `movableStepGaps`); undefined
 * when the nearest is where it is.
 */
export function moveGap(
  seq: SequenceSteps,
  line: number,
  movable: readonly boolean[],
  y: number,
): number | undefined {
  const l = seq.lines[line];
  if (!l) {
    return undefined;
  }
  const after = l.kind === 'open' ? l.end + 1 : line + 1;
  let best: number | undefined;
  seq.gaps.forEach((g, i) => {
    if (i !== line && i !== after && !movable[i]) {
      return;
    }
    if (best === undefined || Math.abs(g - y) < Math.abs(seq.gaps[best]! - y)) {
      best = i;
    }
  });
  return best === line || best === after ? undefined : best;
}
