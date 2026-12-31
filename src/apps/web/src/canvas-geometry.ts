import type {
  Box,
  DrawnGroup,
  EdgeRoute,
  LineEnds,
  NodeOutline,
  Placement,
  Point,
  SequenceSteps,
  StepLine,
} from '@diadraw/wasm';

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

/** The middle of a box. */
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

/** Whether a point is in a box or on its edge. */
export function inside(b: Box, p: Point): boolean {
  return p.x >= b.x && p.x <= b.x + b.width && p.y >= b.y && p.y <= b.y + b.height;
}

/** Whether `inner` lies in `outer`, their edges included. */
export function encloses(outer: Box, inner: Box): boolean {
  return (
    inside(outer, inner) && inside(outer, { x: inner.x + inner.width, y: inner.y + inner.height })
  );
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

/**
 * Whether an end of line `moved` may be dropped on line `to`, by the ends of the view's lines:
 * not on itself, nor on a line that ends on it, directly or through others (the text could not say
 * a ring of lines), nor on the line either end is on already, nor on one that is not in the text.
 */
export function lineTakes(
  to: string,
  moved: string,
  ends: Readonly<Record<string, LineEnds>>,
): boolean {
  const of = (id: string) => (Object.hasOwn(ends, id) ? ends[id] : undefined);
  const own = of(moved);
  const line = of(to)?.partOf ?? to;
  if (line === '' || line === own?.sourceLine || line === own?.targetLine) {
    return false;
  }
  const seen = new Set<string>();
  const waiting = [line];
  for (let id = waiting.pop(); id !== undefined; id = waiting.pop()) {
    if (id === moved) {
      return false;
    }
    if (seen.has(id)) {
      continue;
    }
    seen.add(id);
    const at = of(id);
    for (const next of [at?.sourceLine, at?.targetLine]) {
      if (next !== undefined) {
        waiting.push(next);
      }
    }
  }
  return true;
}

/**
 * Whether a new line from the element or box `from` may go to line `to`, by the ends of the view's
 * lines: not to one that is not in the text, nor to a part of the line that `from` is the box of,
 * where a notation draws a line as a box (`~owns`, with `~owns:source` and `~owns:target`). An id
 * that `ends` lacks is not refused here: the caller asks only about the view's lines.
 */
export function lineTakesNew(
  to: string,
  from: string,
  ends: Readonly<Record<string, LineEnds>>,
): boolean {
  const line = Object.hasOwn(ends, to) ? ends[to]!.partOf : undefined;
  return line === undefined || (line !== '' && from !== `~${line}`);
}

/**
 * Which of the lines near a point is meant, by how far each is: the nearest. A line's end is drawn
 * at the middle of the line it is on, so there the nearest can be one that ends on another near by:
 * the other is meant, whose middle it is, unless a line that has no part in this is nearer.
 */
export function nearestLine(
  near: ReadonlyMap<string, number>,
  ends: Readonly<Record<string, LineEnds>>,
): string | undefined {
  let best: string | undefined;
  for (const [id, away] of near) {
    if (best === undefined || away < near.get(best)!) {
      best = id;
    }
  }
  const on = (id: string): readonly (string | undefined)[] => {
    const at = Object.hasOwn(ends, id) ? ends[id] : undefined;
    return [at?.sourceLine, at?.targetLine];
  };
  const passed = new Set<string>();
  while (best !== undefined && !passed.has(best)) {
    passed.add(best);
    const under: string | undefined = on(best).find((id) => id !== undefined && near.has(id));
    if (under === undefined) {
      break;
    }
    const between = [...near].some(
      ([id, away]) => away < near.get(under)! && !passed.has(id) && !on(id).includes(under),
    );
    if (between) {
      break;
    }
    best = under;
  }
  return best;
}

const CURVE_STEPS = 16; // a curve is taken for this many straight pieces

/**
 * The points along the path a line is drawn with, its curves in short straight pieces, so that how
 * far a point is from the line is told from what is seen: a curved line runs far from the corners
 * it is routed by. Nothing for a path with other commands than a line's (M, L and Q, absolute).
 */
export function pathPoints(d: string): Point[] | undefined {
  const points: Point[] = [];
  for (const [, command, rest] of d.matchAll(/([A-Za-z])([^A-Za-z]*)/g)) {
    const n = (rest!.match(/-?\d*\.?\d+/g) ?? []).map(Number);
    const from = points.at(-1);
    if (command === 'M' ? from !== undefined : from === undefined) {
      return undefined;
    }
    if (command === 'Q' && n.length === 4) {
      const [cx, cy, x, y] = n as [number, number, number, number];
      for (let i = 1; i <= CURVE_STEPS; i++) {
        const t = i / CURVE_STEPS;
        const at = (a: number, c: number, b: number) =>
          (1 - t) * (1 - t) * a + 2 * t * (1 - t) * c + t * t * b;
        points.push({ x: at(from!.x, cx, x), y: at(from!.y, cy, y) });
      }
    } else if ((command === 'M' || command === 'L') && n.length === 2) {
      points.push({ x: n[0]!, y: n[1]! });
    } else {
      return undefined;
    }
  }
  return points.length > 1 ? points : undefined;
}

/** How far `p` is from the nearest of a line's segments; Infinity for fewer than two points. */
export function distanceToLine(p: Point, points: readonly Point[]): number {
  let nearest = Number.POSITIVE_INFINITY;
  for (let i = 1; i < points.length; i++) {
    nearest = Math.min(nearest, distanceToSegment(p, points[i - 1]!, points[i]!));
  }
  return nearest;
}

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
  /** The groups drawn as frames. */
  readonly groups: readonly FramedGroup[];
}

/** What `reparentTarget` reads of a group's frame (DrawnGroup has it all). */
export type FramedGroup = Pick<DrawnGroup, 'id' | 'node' | 'parent' | 'elements' | 'members'>;

/**
 * What a dropped node goes into: an element, or with '' none, to the top level; or a group's
 * frame, or with '' no group, in the container it is in.
 */
export type DropPlace = { readonly parent: string } | { readonly group: string };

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

/** The outermost of the drawn `groups` that node `id` is in, inside its container. */
export function outermostGroup<G extends Pick<DrawnGroup, 'id' | 'parent' | 'elements'>>(
  groups: readonly G[],
  id: string,
): G | undefined {
  let at = groups.find((g) => g.elements.includes(id));
  // No more steps than groups: they are inside one another, never round in a ring.
  for (let steps = 0; at?.parent && steps < groups.length; steps++) {
    const { parent } = at;
    const round = groups.find((g) => g.id === parent);
    if (!round) {
      break; // not drawn
    }
    at = round;
  }
  return at;
}

/**
 * Whether node `id` stays in its groups when it is let go in group `target` of its container, or on
 * none ('') there: it is directly in that one, or alone in a frame inside it. A frame round one
 * shape is drawn wherever that shape goes, so nothing is outside it.
 */
function staysGrouped(
  view: ContainerView,
  target: string,
  id: string,
  insideIt: (id: string) => boolean,
): boolean {
  let at = view.groups.find((g) => g.elements.includes(id));
  // No more steps than groups: they are inside one another, never round in a ring.
  for (let steps = 0; at && at.id !== target && steps < view.groups.length; steps++) {
    if (!at.members.every(insideIt)) {
      return false;
    }
    const { parent } = at;
    at = view.groups.find((g) => g.id === parent);
  }
  return (at?.id ?? '') === target;
}

/**
 * Where node `id` dragged with the pointer at `p` would go: into the smallest thing under the
 * pointer that takes it, other than the node or one inside it. That is an element that can take a
 * child (takesChildren), whether it holds any yet or not, or the frame of a group. A connector's
 * circle is neither, so a drop on one goes to what is around it. Off every frame of the container
 * it is in, it goes out of its group. With nothing there, it goes out of the container it is drawn
 * in, to the view's scope ('' for the top level). Undefined when it stays where it is: in its own
 * parent and group, alone in its group (staysGrouped), a parent the view does not draw, a sequence
 * view, or a port, a table's row, an adornment, a box a notation draws for a line (`~…`) or an
 * element drawn on another's edge, which never move.
 */
export function reparentTarget(
  view: ContainerView,
  id: string,
  p: Point,
  rotation: (id: string) => number,
): DropPlace | undefined {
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
  /** How large the box of `node` is when the pointer is on it, else Infinity. */
  const areaUnder = (node: string) => {
    const b = view.nodes[node];
    return b && insideTurned(b, rotation(node), p) ? b.width * b.height : Number.POSITIVE_INFINITY;
  };
  let place: DropPlace | undefined;
  let smallest = Number.POSITIVE_INFINITY;
  for (const c of view.elements) {
    if (insideIt(c) || !takesChildren(view, c, tables, closed)) {
      continue;
    }
    const area = areaUnder(c);
    if (area < smallest) {
      place = { parent: c };
      smallest = area;
    }
  }
  for (const g of view.groups) {
    if (!g.members.includes(id) && g.members.every(insideIt)) {
      continue; // a group inside it
    }
    const area = areaUnder(g.node);
    if (area < smallest) {
      place = { group: g.id };
      smallest = area;
    }
  }
  /** The place `group` in the container it is in, unless it stays there. */
  const regrouped = (group: string) =>
    staysGrouped(view, group, id, insideIt) ? undefined : { group };
  if (place && 'group' in place) {
    return regrouped(place.group);
  }
  if (place && place.parent !== now) {
    return place;
  }
  const out = view.scope ?? '';
  if (place || now === undefined || !view.nodes[now] || out === now) {
    return regrouped('');
  }
  return { parent: out };
}

/** Where a dragged end of a line meets the border of its box. */
export interface BorderPoint {
  /** What a route's `from` or `to` says: fractions (0 to 1) of the box as it is unturned. */
  readonly at: Point;
  /** The same point, where it is drawn. */
  readonly point: Point;
}

/** How an end dragged along a border lines up: with a grid and with the middles of the sides. */
export interface BorderSnap {
  /** The grid's step; 0, without one, for whole units. */
  readonly step: number;
  /** How near the middle of a side the end goes onto it. */
  readonly middle: number;
}

/** A fraction of a box as it is written: enough digits for a hundredth of a pixel or so. */
function written(fraction: number): number {
  return Math.min(1, Math.max(0, Math.round(fraction * 1e4) / 1e4));
}

/**
 * The point of the border of box `b`, turned `degrees`, that an end dragged to `p` goes to: the
 * nearest one, lined up as `snapTo` says. `outline` is the shape's when it is smaller than its
 * box: the end then goes onto the shape, towards which `p` lies from its middle, or onto the
 * nearest of its four outermost points. Undefined for a box without a size.
 */
export function borderPoint(
  b: Box,
  degrees: number,
  outline: NodeOutline | undefined,
  p: Point,
  snapTo: BorderSnap,
): BorderPoint | undefined {
  if (!(b.width > 0 && b.height > 0)) {
    return undefined;
  }
  const c = center(b);
  const q = rotatePoint(p, c, -degrees);
  // The grid is upright: along the outline of a turned shape there is none.
  const on = outline
    ? onOutline(b, outline, q, degrees === 0 ? snapTo : { ...snapTo, step: 0 })
    : onSides(b, degrees, q, snapTo);
  const at = { x: written((on.x - b.x) / b.width), y: written((on.y - b.y) / b.height) };
  const drawn = { x: b.x + at.x * b.width, y: b.y + at.y * b.height };
  return { at, point: rotatePoint(drawn, c, degrees) };
}

/** borderPoint for a shape as large as its box, in the box's own frame. */
function onSides(b: Box, degrees: number, q: Point, snapTo: BorderSnap): Point {
  const right = b.x + b.width;
  const bottom = b.y + b.height;
  const x = Math.min(right, Math.max(b.x, q.x));
  const y = Math.min(bottom, Math.max(b.y, q.y));
  const toSide = Math.min(x - b.x, right - x);
  const toEnd = Math.min(y - b.y, bottom - y);
  // Along the side: the middle, else the grid. A turned box has no side along the grid's lines, so
  // its steps are counted from its corner, as a resize counts them.
  const along = (v: number, start: number, length: number) => {
    const middle = start + length / 2;
    if (Math.abs(v - middle) <= Math.min(snapTo.middle, length / 4)) {
      return middle;
    }
    const step = snapTo.step || 1;
    const from = degrees === 0 ? 0 : start;
    return Math.min(start + length, Math.max(start, from + snap(v - from, step)));
  };
  // The nearer pair of sides; `p` beside a corner is off both, and goes to the corner's side it
  // is further along.
  const vertical = toSide === toEnd ? Math.abs(q.x - x) >= Math.abs(q.y - y) : toSide < toEnd;
  return vertical
    ? { x: x - b.x <= right - x ? b.x : right, y: along(y, b.y, b.height) }
    : { x: along(x, b.x, b.width), y: y - b.y <= bottom - y ? b.y : bottom };
}

/** borderPoint for a shape drawn inside its box, in the box's own frame. */
function onOutline(b: Box, outline: NodeOutline, q: Point, snapTo: BorderSnap): Point {
  const c = center(b);
  const round = outline === 'circle';
  const rx = (round ? Math.min(b.width, b.height) : b.width) / 2;
  const ry = (round ? Math.min(b.width, b.height) : b.height) / 2;
  // In units of the shape's half sides, where an ellipse is a circle and a rhombus a square.
  const dx = (q.x - c.x) / rx;
  const dy = (q.y - c.y) / ry;
  const length = outline === 'rhombus' ? Math.abs(dx) + Math.abs(dy) : Math.hypot(dx, dy);
  // From the very middle every way out is as near: upwards.
  const on =
    length === 0
      ? { x: c.x, y: c.y - ry }
      : { x: c.x + (dx / length) * rx, y: c.y + (dy / length) * ry };
  const tips = [
    { x: c.x, y: c.y - ry },
    { x: c.x + rx, y: c.y },
    { x: c.x, y: c.y + ry },
    { x: c.x - rx, y: c.y },
  ];
  const reach = Math.min(snapTo.middle, rx / 4, ry / 4);
  const tip = tips.find((t) => Math.hypot(t.x - on.x, t.y - on.y) <= reach);
  if (tip) {
    return tip;
  }
  // The coordinate the outline runs along more lines up with the grid; the shape gives the other.
  const along = (v: number, middle: number, r: number) =>
    Math.min(1, Math.abs(snap(v, snapTo.step || 1) - middle) / r);
  const other = (d: number) => (outline === 'rhombus' ? 1 - d : Math.sqrt(1 - d * d));
  const across = Math.abs(on.y - c.y) / ry >= Math.abs(on.x - c.x) / rx;
  const x = across ? along(on.x, c.x, rx) : other(along(on.y, c.y, ry));
  const y = across ? other(x) : along(on.y, c.y, ry);
  return { x: c.x + Math.sign(on.x - c.x) * x * rx, y: c.y + Math.sign(on.y - c.y) * y * ry };
}

/** What letting go of a line's end at a point of its own box does. */
export type EndDrop =
  /** Fixes the end at a point of the border. */
  | ({ readonly kind: 'fix' } & BorderPoint)
  /** Lets the end go, so that the line finds its place again. */
  | { readonly kind: 'release' };

/**
 * What dropping an end at `p` does to it on its own box `b`: near the border (within `reach` of
 * it, less inside a small box, so that its middle stays free; and anywhere on the box outside a
 * smaller shape) it is fixed there, further inside it is let go, and further outside nothing
 * happens (undefined).
 */
export function endDrop(
  b: Box,
  degrees: number,
  outline: NodeOutline | undefined,
  p: Point,
  reach: number,
  snapTo: BorderSnap,
): EndDrop | undefined {
  const on = borderPoint(b, degrees, outline, p, { step: 0, middle: 0 });
  if (!on) {
    return undefined;
  }
  const c = center(b);
  const away = Math.hypot(p.x - on.point.x, p.y - on.point.y);
  const onBox = insideTurned(b, degrees, p);
  // In a shape smaller than its box: nearer the middle than its outline is, that way.
  const within =
    onBox &&
    (outline === undefined ||
      Math.hypot(p.x - c.x, p.y - c.y) < Math.hypot(on.point.x - c.x, on.point.y - c.y));
  if (within && away > Math.min(reach, Math.min(b.width, b.height) / 4)) {
    return { kind: 'release' };
  }
  if (!onBox && away > reach) {
    return undefined;
  }
  const fixed = borderPoint(b, degrees, outline, p, snapTo);
  return fixed && { kind: 'fix', ...fixed };
}

/**
 * What a line's end let go over `under` does, when `drop` is what its own box would make of it
 * (endDrop): goes to that element, or stays on its own and is fixed or let go there. `under` is
 * the element or port under the pointer: whether the end may go to it (`free`, see reconnects) and
 * an element's bounds; `own` is the end's own box, when its end can be fixed.
 */
export function endGoes(
  under:
    | { readonly id: string; readonly free: boolean; readonly bounds?: Box | undefined }
    | undefined,
  own: { readonly id: string; readonly bounds: Box } | undefined,
  drop: EndDrop | undefined,
): { target?: string; drop?: EndDrop } {
  if (!under?.free) {
    return drop && (drop.kind === 'fix' || under?.id === own?.id) ? { drop } : {};
  }
  // Beside its box, the element around that (its container, a backdrop) is under the pointer too.
  const around = under.bounds && own && encloses(under.bounds, own.bounds);
  return drop?.kind === 'fix' && around ? { drop } : { target: under.id };
}

/** A box's corners, clockwise from the top left. */
export function corners(b: Box): [Point, Point, Point, Point] {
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

/** The side of `b` that `p` is on, of the four triangles its diagonals make. */
function sideToward(b: Box, p: Point): Placement {
  const across = (p.x - b.x) / b.width - 0.5;
  const down = (p.y - b.y) / b.height - 0.5;
  if (Math.abs(across) > Math.abs(down)) {
    return across > 0 ? 'right-of' : 'left-of';
  }
  return down < 0 ? 'above' : 'below';
}

/** The side of `b` whose border `p` in it is nearest to, and how far that is. */
function nearestSide(b: Box, p: Point): [Placement, number] {
  const sides: [Placement, number][] = [
    ['above', p.y - b.y],
    ['below', b.y + b.height - p.y],
    ['left-of', p.x - b.x],
    ['right-of', b.x + b.width - p.x],
  ];
  return sides.reduce((least, next) => (next[1] < least[1] ? next : least));
}

/**
 * The element, and its side, that a note let go at `p` is attached to: the smallest under the
 * pointer, on the side toward it. An element that holds others takes one only within `reach` of its
 * border, so that a note can be put down among them. A table's row has a table above and below it,
 * so it takes one on its left or right, and a port, too small to point at a side of, on the edge of
 * its owner that it is drawn on. A group's frame, a connector's circle and a box a notation draws
 * for a line (`~…`) are no elements.
 */
export function attachTarget(
  view: Pick<ContainerView, 'elements' | 'nodes' | 'holders' | 'rowTables' | 'ports'>,
  p: Point,
  rotation: (id: string) => number,
  reach: number,
): { element: string; side: Placement } | undefined {
  const holders = new Set(view.holders);
  let best: { element: string; side: Placement } | undefined;
  let least = Infinity;
  for (const element of view.elements) {
    const b = view.nodes[element];
    if (
      !b ||
      element.startsWith('~') ||
      b.width * b.height >= least ||
      !insideTurned(b, rotation(element), p)
    ) {
      continue;
    }
    const bounds = rotatedBounds(b, rotation(element));
    const owner = view.nodes[view.ports[element] ?? ''];
    let side: Placement;
    if (holders.has(element)) {
      const [, away] = nearestSide(b, rotatePoint(p, center(b), -rotation(element)));
      if (away > reach) {
        continue;
      }
      side = nearestSide(bounds, p)[0];
    } else if (Object.hasOwn(view.rowTables, element)) {
      side = p.x < center(bounds).x ? 'left-of' : 'right-of';
    } else if (owner) {
      side = nearestSide(rotatedBounds(owner, rotation(view.ports[element]!)), center(b))[0];
    } else {
      side = sideToward(bounds, p);
    }
    best = { element, side };
    least = b.width * b.height;
  }
  return best;
}

/** The two ends of side `side` of `b`. */
export function sideOf(b: Box, side: Placement): [Point, Point] {
  const [topLeft, topRight, bottomRight, bottomLeft] = corners(b);
  switch (side) {
    case 'above':
      return [topLeft, topRight];
    case 'below':
      return [bottomLeft, bottomRight];
    case 'left-of':
      return [topLeft, bottomLeft];
    default:
      return [topRight, bottomRight];
  }
}

/** `degrees` in (-180, 180], and never -0. */
function withinHalfTurn(degrees: number): number {
  const d = degrees % 360;
  if (d > 180) {
    return d - 360;
  }
  return d <= -180 ? d + 360 : d || 0;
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
  const d = withinHalfTurn(degrees + angle(at) - angle(start));
  const snapped = Math.round(d / SNAP_STEP) * SNAP_STEP;
  return withinHalfTurn(Math.abs(d - snapped) <= SNAP_WITHIN ? snapped : Math.round(d));
}

/**
 * The `rotate` that draws a node turned `degrees`, in (-180, 180]: a node in a turned container
 * turns with it, so its own is what is left after `around`, the container's turn as drawn.
 */
export function ownTurn(degrees: number, around: number): number {
  return withinHalfTurn(degrees - around);
}

/**
 * Where a node's rotate handle is: off its top-right corner, diagonally, `reach` from it, turned
 * with the node.
 */
export function rotateHandle(b: Box, degrees: number, reach: number): Point {
  const d = reach / Math.SQRT2;
  return rotatePoint({ x: b.x + b.width + d, y: b.y - d }, center(b), degrees);
}

/** The distance from `p` to the nearest point of the segment from `a` to `b`. */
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

/** The depth of the steps a section or closing brace passes, moving down or up. */
function contentDepth(moved: StepLine, down: boolean): number {
  return moved.depth + (moved.kind === 'close' && down ? 0 : 1);
}

/**
 * Passes the lines a section or closing brace moves past, one at a time, away from it; blocks
 * nested in the steps it passes are passed whole (`nested` counts those entered and not left).
 */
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

/** The last line of a step, or of a frame or coregion with all its lines. */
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
