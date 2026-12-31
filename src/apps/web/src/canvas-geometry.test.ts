import { type DiaDraw, loadDiaDraw, type Placement } from '@diadraw/wasm';
import { beforeAll, describe, expect, it } from 'vitest';
import {
  attachTarget,
  borderPoint,
  encloses,
  endDrop,
  endGoes,
  gridDots,
  insideTurned,
  ownTurn,
  portAt,
  reconnects,
  distanceToLine,
  lineTakes,
  lineTakesNew,
  nearestLine,
  outermostGroup,
  pathPoints,
  reparentTarget,
  resizedBox,
  rotateHandle,
  rotatePoint,
  rotatedBounds,
  sideOf,
  snap,
  turned,
  writtenPoints,
} from './canvas-geometry';

describe('writtenPoints', () => {
  it('edits a line drawn aside from others on the bends it was routed through', () => {
    const points = [
      { x: 0, y: 99 },
      { x: 200, y: 99 },
    ];
    const routed = [
      { x: 0, y: 100 },
      { x: 200, y: 100 },
    ];
    expect(writtenPoints({ points, routed })).toBe(routed);
    expect(writtenPoints({ points })).toBe(points);
  });
});

// The web grid is dots, not lines (see gridDots in canvas-geometry.ts).

const a = { x: 0, y: 0, width: 100, height: 50 };
const rounded = (b: { x: number; y: number; width: number; height: number }) =>
  `${Math.round(b.x)},${Math.round(b.y)} ${Math.round(b.width)}x${Math.round(b.height)}`;

describe('turned nodes', () => {
  it('hit where they are drawn', () => {
    // Turned a quarter, `a` covers x 25..75 and y -25..75.
    expect(insideTurned(a, 90, { x: 50, y: 70 })).toBe(true);
    expect(insideTurned(a, 90, { x: 90, y: 25 })).toBe(false);
    expect(rounded(rotatedBounds(a, 90))).toBe('25,-25 50x100');
  });

  it('resize in their own frame and keep the opposite corner on screen', () => {
    // The box's own bottom-right corner is drawn at the bottom left once turned a quarter.
    const br = rotatePoint({ x: 100, y: 50 }, { x: 50, y: 25 }, 90);
    expect(br.x).toBeCloseTo(25);
    expect(br.y).toBeCloseTo(75);
    // Dragging it 20 down makes the box 20 longer (its own width).
    const start = br;
    const at = { x: 25, y: 95 };
    expect(rounded(resizedBox(a, 90, 2, start, at, false))).toBe('-10,10 120x50');
    // With Shift the height follows in proportion.
    expect(rounded(resizedBox(a, 90, 2, start, at, true))).toBe('-15,5 120x60');
  });
});

describe('resizing', () => {
  it('moves the held corner and keeps the smallest size', () => {
    const s = { x: 100, y: 50 };
    expect(resizedBox(a, 0, 2, s, { x: 130, y: 60 }, false)).toEqual({
      x: 0,
      y: 0,
      width: 130,
      height: 60,
    });
    expect(resizedBox(a, 0, 2, s, { x: -500, y: -500 }, false)).toEqual({
      x: 0,
      y: 0,
      width: 10,
      height: 10,
    });
    // The top-left corner held: the bottom right stays.
    expect(resizedBox(a, 0, 0, { x: 0, y: 0 }, { x: -20, y: 10 }, false)).toEqual({
      x: -20,
      y: 10,
      width: 120,
      height: 40,
    });
  });

  it('scales both sides by the larger factor with Shift', () => {
    const b = resizedBox(a, 0, 2, { x: 100, y: 50 }, { x: 150, y: 50 }, true);
    expect(b.width).toBeCloseTo(150);
    expect(b.height).toBeCloseTo(75);
  });
});

describe('turning', () => {
  const handle = rotateHandle(a, 0, 17);
  const carried = (degrees: number) => rotatePoint(handle, { x: 50, y: 25 }, degrees);

  it('follows the pointer about the centre and snaps to 15° steps within 5°', () => {
    expect(turned(a, 0, handle, carried(90))).toBe(90);
    // 3° off 45 snaps to it; 7° off does not.
    expect(turned(a, 0, handle, carried(48))).toBe(45);
    expect(turned(a, 0, handle, carried(-38))).toBe(-38);
  });

  it('adds to the turn the node has, within (-180, 180]', () => {
    expect(turned(a, 168, handle, carried(20))).toBe(-172);
    expect(turned(a, 90, handle, carried(90))).toBe(180);
    expect(turned(a, -90, handle, carried(90))).toBe(0);
    expect(Object.is(turned(a, -90, handle, carried(90)), -0)).toBe(false);
  });

  it('has its handle off the top-right corner, turned with the node', () => {
    const d = 17 / Math.SQRT2;
    expect(handle).toEqual({ x: 100 + d, y: -d });
    const h = rotateHandle(a, 90, 17);
    // Turned a quarter, the top-right corner is drawn at the bottom right.
    expect(h.x).toBeCloseTo(75 + d);
    expect(h.y).toBeCloseTo(75 + d);
  });

  it('gives nothing with the pointer on the centre', () => {
    expect(turned(a, 0, handle, { x: 50, y: 25 })).toBeUndefined();
  });
});

// With a grid.
describe('the grid', () => {
  const fixed = { step: 10, fixed: true };
  const laidOut = { step: 10, fixed: false };

  it('puts the dragged corner in a fixed view on a grid point', () => {
    const b = resizedBox(a, 0, 2, { x: 100, y: 50 }, { x: 133, y: 67 }, false, fixed);
    expect(b).toEqual({ x: 0, y: 0, width: 130, height: 70 });
  });

  it('keeps an off-grid box at least the smallest size, on a grid point', () => {
    const off = { x: 3, y: 3, width: 100, height: 50 };
    const b = resizedBox(off, 0, 2, { x: 103, y: 53 }, { x: -500, y: -500 }, false, fixed);
    // The corner lands on 20, the first grid line at least 10 from 3.
    expect(b).toEqual({ x: 3, y: 3, width: 17, height: 17 });
  });

  it('gives whole steps of size in laid-out views, at least the smallest size', () => {
    const b = resizedBox(a, 0, 2, { x: 100, y: 50 }, { x: 133, y: 67 }, false, laidOut);
    expect(b).toEqual({ x: 0, y: 0, width: 130, height: 70 });
    // A step of 3 does not divide the smallest size (10): the smallest box is four steps.
    const tiny = resizedBox(a, 0, 2, { x: 100, y: 50 }, { x: -900, y: -900 }, false, {
      step: 3,
      fixed: false,
    });
    expect([tiny.width, tiny.height]).toEqual([12, 12]);
  });

  it('gives a turned node whole steps of size, even in a fixed view', () => {
    const b = resizedBox(a, 90, 2, { x: 25, y: 75 }, { x: 25, y: 97 }, false, fixed);
    expect(Math.round(b.width)).toBe(120);
    expect(Math.round(b.height)).toBe(50);
  });

  it('leaves a Shift resize off the grid, keeping the ratio', () => {
    const b = resizedBox(a, 0, 2, { x: 100, y: 50 }, { x: 150, y: 50 }, true, {
      step: 7,
      fixed: false,
    });
    expect(b.width).toBeCloseTo(150);
    expect(b.height).toBeCloseTo(75);
  });

  it('snaps to the nearest line, and not at all without a grid', () => {
    expect(snap(14, 10)).toBe(10);
    expect(snap(15, 10)).toBe(20);
    expect(snap(-14, 10)).toBe(-10);
    expect(snap(14, 0)).toBe(14);
  });

  it('dots every step 5 pixels apart, every fifth stronger; zoomed out fewer, then none', () => {
    // At 100% a 10-unit grid shows every dot, and a stronger one every fifth step.
    expect(gridDots(10, 1)).toEqual({ minor: 10, major: 50 });
    // A 5-unit grid shows its own dots at 100%; at 50% only every fifth.
    expect(gridDots(5, 1)).toEqual({ minor: 5, major: 25 });
    expect(gridDots(5, 2)).toEqual({ minor: 0, major: 25 });
    // Zoomed far out, none.
    expect(gridDots(10, 20)).toEqual({ minor: 0, major: 0 });
    expect(gridDots(0, 1)).toEqual({ minor: 0, major: 0 });
  });
});

describe('ports', () => {
  // b at 300,0 100x50 with http on its east edge and grpc on its south one, as in the C++ tests.
  const ports = { 'b.http': 'b', 'b.grpc': 'b' };
  const nodes = {
    b: { x: 300, y: 0, width: 100, height: 50 },
    'b.http': { x: 393, y: 18, width: 14, height: 14 },
    'b.grpc': { x: 343, y: 43, width: 14, height: 14 },
  };
  const upright = () => 0;

  it('take a drop on them or a few pixels beside them', () => {
    expect(portAt(ports, nodes, upright, { x: 400, y: 25 }, 5)).toBe('b.http');
    expect(portAt(ports, nodes, upright, { x: 390, y: 25 }, 5)).toBe('b.http');
    expect(portAt(ports, nodes, upright, { x: 410, y: 28 }, 5)).toBe('b.http');
    expect(portAt(ports, nodes, upright, { x: 340, y: 25 }, 5)).toBeUndefined();
    expect(portAt({}, nodes, upright, { x: 400, y: 25 }, 5)).toBeUndefined();
  });

  it('take an end, but not back onto its owner or onto the other end’s element', () => {
    // a -> c: the target may go on b's port or on b.
    expect(reconnects('b.http', 'c', 'a', ports)).toBe(true);
    expect(reconnects('b', 'c', 'a', ports)).toBe(true);
    // c -> b.http: the target moves to b's other port, and stays when dropped on b or b.http.
    expect(reconnects('b.grpc', 'b.http', 'c', ports)).toBe(true);
    expect(reconnects('b', 'b.http', 'c', ports)).toBe(false);
    expect(reconnects('b.http', 'b.http', 'c', ports)).toBe(false);
    // Its source cannot go on b nor on any of b's ports.
    expect(reconnects('b.grpc', 'c', 'b.http', ports)).toBe(false);
    expect(reconnects('b', 'c', 'b.http', ports)).toBe(false);
    expect(reconnects('a', 'c', 'b.http', ports)).toBe(true);
  });
});

describe('a line another line ends on', () => {
  const ends = {
    calls: { source: 'a', target: 'b' },
    asks: { source: 'c', target: '', targetLine: 'calls' },
    'd->asks': { source: 'd', target: '', targetLine: 'asks' },
    'a->c': { source: 'a', target: 'c' },
  };

  it('is any but the line itself, one that ends on it, and the one it is on', () => {
    expect(lineTakes('a->c', 'calls', ends)).toBe(true);
    expect(lineTakes('calls', 'a->c', ends)).toBe(true);
    expect(lineTakes('calls', 'calls', ends)).toBe(false);
    expect(lineTakes('asks', 'calls', ends)).toBe(false);
    expect(lineTakes('d->asks', 'calls', ends)).toBe(false);
    // Where one end is on it, neither goes there: with both on it the line would be a point.
    expect(lineTakes('calls', 'asks', ends)).toBe(false);
    expect(lineTakes('calls', 'd->asks', ends)).toBe(true);
  });

  it('is none its other end is on, nor one that only the notation draws', () => {
    const chen = {
      employs: { source: 'a', target: 'b' },
      '~employs:source': { source: 'a', target: '~employs', partOf: 'employs' },
      '~a.ssn': { source: 'a', target: 'a.ssn', partOf: '' },
      asks: { source: '~employs', target: 'c', sourceLine: 'employs' },
      'c->b': { source: 'c', target: 'b' },
    };
    expect(lineTakes('employs', 'asks', chen)).toBe(false);
    expect(lineTakes('~employs:source', 'asks', chen)).toBe(false);
    expect(lineTakes('~employs:source', 'c->b', chen)).toBe(true);
    expect(lineTakes('~employs:source', 'employs', chen)).toBe(false);
    expect(lineTakes('~a.ssn', 'c->b', chen)).toBe(false);
    // A new line, from an element or from the box of a line.
    expect(lineTakesNew('~employs:source', 'c', chen)).toBe(true);
    expect(lineTakesNew('~employs:source', '~employs', chen)).toBe(false);
    expect(lineTakesNew('~a.ssn', 'c', chen)).toBe(false);
    expect(lineTakesNew('c->b', '~employs', chen)).toBe(true);
    expect(lineTakesNew('constructor', 'c', chen)).toBe(true);
  });

  it('answers for lines the view does not list, and for ends that go round', () => {
    expect(lineTakes('gone', 'constructor', ends)).toBe(true);
    const ring = {
      x: { source: 'a', target: '', targetLine: 'y' },
      y: { source: 'a', target: '', targetLine: 'x' },
      z: { source: 'a', target: 'b' },
    };
    expect(lineTakes('x', 'z', ring)).toBe(true);
  });

  it('is the nearest, or the one that ends on it where both are near', () => {
    const near = (...of: [string, number][]) => nearestLine(new Map(of), ends);
    expect(near()).toBeUndefined();
    expect(near(['calls', 3], ['a->c', 1])).toBe('a->c');
    expect(near(['calls', 4], ['asks', 0])).toBe('calls');
    expect(near(['d->asks', 0], ['calls', 4], ['asks', 2])).toBe('calls');
    expect(near(['d->asks', 0], ['calls', 4])).toBe('d->asks');
    // Not past a line beside it that is nearer than the one it ends on.
    expect(near(['asks', 0], ['a->c', 1], ['calls', 5])).toBe('asks');
    expect(near(['asks', 0], ['a->c', 6], ['calls', 5])).toBe('calls');
    expect(near(['constructor', 1], ['calls', 5])).toBe('constructor');
    const ring = {
      x: { source: 'a', target: '', targetLine: 'y' },
      y: { source: 'a', target: '', targetLine: 'x' },
    };
    expect(
      nearestLine(
        new Map([
          ['x', 0],
          ['y', 1],
        ]),
        ring,
      ),
    ).toBeDefined();
  });

  it('is as far as its nearest segment', () => {
    const bent = [
      { x: 0, y: 0 },
      { x: 100, y: 0 },
      { x: 100, y: 100 },
    ];
    expect(distanceToLine({ x: 50, y: 7 }, bent)).toBe(7);
    expect(distanceToLine({ x: 104, y: 60 }, bent)).toBe(4);
    expect(distanceToLine({ x: 0, y: 0 }, bent.slice(0, 1))).toBe(Number.POSITIVE_INFINITY);
  });

  it('runs along the path it is drawn with', () => {
    expect(pathPoints('M0,0 L100,0 L100,-50.5')).toEqual([
      { x: 0, y: 0 },
      { x: 100, y: 0 },
      { x: 100, y: -50.5 },
    ]);
    // A curve passes a quarter of the way from its corner to the middle of its ends, twice.
    const curve = pathPoints('M0,0 Q100,0 100,100')!;
    expect(curve[0]).toEqual({ x: 0, y: 0 });
    expect(curve.at(-1)).toEqual({ x: 100, y: 100 });
    expect(distanceToLine({ x: 75, y: 25 }, curve)).toBeLessThan(0.1);
    expect(distanceToLine({ x: 100, y: 0 }, curve)).toBeGreaterThan(30);
    for (const other of ['', 'M1,1', 'L1,1 L2,2', 'M0,0 A5,5 0 0 1 9,9', 'M0,0 L1,1 M5,5 L6,6']) {
      expect(pathPoints(other)).toBeUndefined();
    }
  });
});

describe('an end of a line dragged along the border of its box', () => {
  const plain = { step: 0, middle: 0 };
  const at = (p: { x: number; y: number }, snapTo = plain, degrees = 0) =>
    borderPoint(a, degrees, undefined, p, snapTo)?.at;

  it('goes to the nearest point of the border, from inside and outside', () => {
    expect(at({ x: 97, y: 20 })).toEqual({ x: 1, y: 0.4 });
    expect(at({ x: 130, y: 20 })).toEqual({ x: 1, y: 0.4 });
    expect(at({ x: 30, y: 3 })).toEqual({ x: 0.3, y: 0 });
    expect(at({ x: 30, y: 80 })).toEqual({ x: 0.3, y: 1 });
    expect(at({ x: -9, y: 10 })).toEqual({ x: 0, y: 0.2 });
    expect(at({ x: 120, y: -10 })).toEqual({ x: 1, y: 0 });
    expect(borderPoint({ ...a, height: 0 }, 0, undefined, { x: 5, y: 0 }, plain)).toBeUndefined();
  });

  it('is written in at most four digits, and drawn where that puts it', () => {
    const b = { x: 10, y: 10, width: 300, height: 30 };
    const on = borderPoint(b, 0, undefined, { x: 110, y: 8 }, plain)!;
    expect(on.at).toEqual({ x: 0.3333, y: 0 });
    expect(on.point.x).toBeCloseTo(109.99, 6);
    expect(on.point.y).toBe(10);
  });

  it('snaps to whole pixels, to the grid and to the middle of a side', () => {
    expect(at({ x: 33.4, y: 0 })).toEqual({ x: 0.33, y: 0 });
    expect(at({ x: 33.4, y: 0 }, { step: 10, middle: 5 })).toEqual({ x: 0.3, y: 0 });
    expect(at({ x: 100, y: 28 }, { step: 10, middle: 5 })).toEqual({ x: 1, y: 0.5 });
    expect(at({ x: 100, y: 49 }, { step: 20, middle: 5 })).toEqual({ x: 1, y: 0.8 });
    // The grid is the page's, not the box's.
    const off = { x: 4, y: 0, width: 100, height: 50 };
    const on = borderPoint(off, 0, undefined, { x: 32, y: 0 }, { step: 10, middle: 5 });
    expect(on?.point).toEqual({ x: 30, y: 0 });
  });

  it('is a place on the unturned box when the box is turned', () => {
    // Turned a quarter clockwise, the box's top side is on the right, at x = 75.
    const on = borderPoint(a, 90, undefined, { x: 80, y: 5 }, plain)!;
    expect(on.at).toEqual({ x: 0.3, y: 0 });
    expect(on.point.x).toBeCloseTo(75, 9);
    expect(on.point.y).toBeCloseTo(5, 9);
  });

  it('follows the shape of a diamond, an ellipse and a circle', () => {
    const on = (outline: 'rhombus' | 'ellipse' | 'circle', p: { x: number; y: number }) =>
      borderPoint(a, 0, outline, p, { step: 10, middle: 5 })!;
    // The place across the page is on the grid, and the shape gives the one down it.
    expect(on('rhombus', { x: 90, y: 45 }).at).toEqual({ x: 0.8, y: 0.7 });
    const e = on('ellipse', { x: 90, y: 45 }).at;
    expect(Math.hypot((e.x - 0.5) * 2, (e.y - 0.5) * 2)).toBeCloseTo(1, 3);
    // As wide as the box is high.
    const c = on('circle', { x: 90, y: 45 }).point;
    expect(Math.hypot(c.x - 50, c.y - 25)).toBeCloseTo(25, 1);
    // Its outermost points draw the end; so does the very middle, upwards.
    expect(on('rhombus', { x: 98, y: 27 }).at).toEqual({ x: 1, y: 0.5 });
    expect(on('circle', { x: 78, y: 27 }).at).toEqual({ x: 0.75, y: 0.5 });
    expect(on('ellipse', { x: 50, y: 25 }).at).toEqual({ x: 0.5, y: 0 });
  });

  it('is fixed near the border, let go inside, and nothing happens further out', () => {
    const drop = (p: { x: number; y: number }, outline?: 'rhombus') =>
      endDrop(a, 0, outline, p, 20, plain)?.kind;
    expect(drop({ x: 100, y: 10 })).toBe('fix');
    expect(drop({ x: 119, y: 10 })).toBe('fix');
    expect(drop({ x: 121, y: 10 })).toBeUndefined();
    // Inside, at most a quarter of the smaller side from the border, so the middle stays free.
    expect(drop({ x: 89, y: 25 })).toBe('fix');
    expect(drop({ x: 85, y: 25 })).toBe('release');
    expect(drop({ x: 50, y: 25 })).toBe('release');
    // The corner of a diamond's box is outside the diamond, and nothing else is there.
    expect(drop({ x: 78, y: 42 }, 'rhombus')).toBe('fix');
    expect(drop({ x: 100, y: 50 }, 'rhombus')).toBe('fix');
    expect(drop({ x: 125, y: 55 }, 'rhombus')).toBeUndefined();
    expect(drop({ x: 55, y: 25 }, 'rhombus')).toBe('release');
  });

  it('goes to a free element, unless that is only around the box whose border is near', () => {
    const own = { id: 'a', bounds: a };
    const drop = { kind: 'fix', at: { x: 1, y: 0 }, point: { x: 100, y: 0 } } as const;
    const release = { kind: 'release' } as const;
    const beside = { id: 'b', free: true, bounds: { ...a, x: 90 } };
    const around = { id: 'c', free: true, bounds: { x: -20, y: -20, width: 200, height: 100 } };
    expect(endGoes(beside, own, drop)).toEqual({ target: 'b' });
    expect(endGoes(around, own, drop)).toEqual({ drop });
    expect(endGoes(around, own, undefined)).toEqual({ target: 'c' });
    // What its own box holds is a place to go to, near the border or well inside.
    const inside = { id: 'a.x', free: true, bounds: { x: 40, y: 10, width: 60, height: 30 } };
    expect(endGoes(inside, own, drop)).toEqual({ target: 'a.x' });
    expect(endGoes(inside, own, release)).toEqual({ target: 'a.x' });
    // A port wins, wherever it is: it has no bounds here.
    expect(endGoes({ id: 'c.p', free: true }, own, drop)).toEqual({ target: 'c.p' });
    // Over nothing, its own box, or the other end's, which it cannot go to.
    expect(endGoes(undefined, own, drop)).toEqual({ drop });
    expect(endGoes({ id: 'a', free: false, bounds: a }, own, release)).toEqual({ drop: release });
    expect(endGoes({ ...beside, free: false }, own, drop)).toEqual({ drop });
    expect(endGoes({ ...beside, free: false }, own, release)).toEqual({});
    // An end that cannot be fixed only reconnects.
    expect(endGoes(beside, undefined, undefined)).toEqual({ target: 'b' });
    expect(endGoes({ id: 'a', free: false, bounds: a }, undefined, undefined)).toEqual({});
  });

  it('tells a box around another from one beside it', () => {
    expect(encloses(a, { x: 10, y: 10, width: 20, height: 20 })).toBe(true);
    expect(encloses(a, a)).toBe(true);
    expect(encloses(a, { x: 90, y: 10, width: 20, height: 20 })).toBe(false);
  });
});

describe('turning containers and what is inside them', () => {
  let dd: DiaDraw;
  beforeAll(async () => {
    dd = await loadDiaDraw();
  });

  /** Turns `id` until it is drawn at `degrees`, as the canvas does; its turn then, and the text. */
  const turnTo = (id: string, degrees: number, include: string, turns: string) => {
    const session = dd.createSession(
      `model {\n  shop = system {\n    mid = container {\n      db = component\n    }\n    web = container\n  }\n}\nview v {\n  include ${include}\n${turns}}\n`,
    );
    const { parents, rotations = {} } = session.render('v');
    session.rotate('v', id, ownTurn(degrees, rotations[parents[id] ?? ''] ?? 0));
    return { drawn: session.render('v').rotations?.[id] ?? 0, text: session.source };
  };

  it('draws it as far turned as it was dragged', () => {
    const { drawn, text } = turnTo('shop.web', 75, '**', '  rotate shop 30\n');
    expect(drawn).toBe(75);
    expect(text).toContain('rotate shop.web 45');
    expect(turnTo('shop.mid.db', -170, '**', '  rotate shop 30\n').drawn).toBe(-170);
  });

  it('has no line of its own once it is turned back with its container', () => {
    const { drawn, text } = turnTo(
      'shop.web',
      30,
      '**',
      '  rotate shop 30\n  rotate shop.web 45\n',
    );
    expect(drawn).toBe(30);
    expect(text).not.toContain('rotate shop.web');
  });

  it('offers to turn a container, and not a port', () => {
    const session = dd.createSession(
      'model {\n  shop = system {\n    web = container\n    door = port\n  }\n}\nview v {\n  include **\n}\n',
    );
    expect(session.render('v').unturnable).toEqual(['shop.door']);
  });

  it('writes the whole turn when the container around it is not drawn', () => {
    const { drawn, text } = turnTo('shop.mid.db', 45, 'shop shop.mid.db', '  rotate shop 30\n');
    expect(drawn).toBe(45);
    expect(text).toContain('rotate shop.mid.db 45');
  });
});

describe('dropping a note on an element', () => {
  const view = {
    nodes: {
      shop: { x: 0, y: 0, width: 400, height: 300 },
      'shop.web': { x: 100, y: 100, width: 200, height: 50 },
      orders: { x: 500, y: 0, width: 100, height: 60 },
      'orders.id': { x: 500, y: 30, width: 100, height: 30 },
      '~owns': { x: 700, y: 0, width: 40, height: 40 },
      'group:g': { x: 800, y: 0, width: 200, height: 200 },
      'shop.web.http': { x: 93, y: 118, width: 14, height: 14 },
    },
    elements: ['shop', 'shop.web', 'orders', 'orders.id', '~owns', 'shop.web.http'],
    holders: ['shop'],
    rowTables: { 'orders.id': 'orders' },
    ports: { 'shop.web.http': 'shop.web' },
  };
  const at = (x: number, y: number, degrees = 0) => {
    const found = attachTarget(view, { x, y }, () => degrees, 12);
    return found && `${found.side} ${found.element}`;
  };

  it('takes the side the pointer is toward, however wide the element is', () => {
    expect(at(290, 125)).toBe('right-of shop.web');
    expect(at(110, 125)).toBe('left-of shop.web');
    // Nearer to the top in units, but in the right side's part of the box.
    expect(at(260, 112)).toBe('right-of shop.web');
    expect(at(220, 105)).toBe('above shop.web');
    expect(at(220, 145)).toBe('below shop.web');
    expect(at(200, 125)).toBe('below shop.web'); // its very middle
  });

  it('takes a container that holds others by its border only', () => {
    expect(at(6, 200)).toBe('left-of shop');
    expect(at(395, 200)).toBe('right-of shop');
    expect(at(200, 292)).toBe('below shop');
    expect(at(50, 200)).toBeUndefined();
    expect(at(450, 200)).toBeUndefined();
  });

  it("puts one beside a table's row, not above or below it", () => {
    expect(at(552, 58)).toBe('right-of orders.id');
    expect(at(548, 32)).toBe('left-of orders.id');
    expect(at(550, 5)).toBe('above orders');
  });

  it('puts one beside a port on the edge that it is drawn on', () => {
    expect(at(96, 125)).toBe('left-of shop.web.http');
    expect(at(105, 125)).toBe('left-of shop.web.http');
    // On an owner turned a quarter, x 175..225 and y 25..225, a port of its left edge is on top.
    const nodes = { ...view.nodes, 'shop.web.http': { x: 193, y: 18, width: 14, height: 14 } };
    const turned = { ...view, nodes, elements: ['shop.web', 'shop.web.http'] };
    expect(attachTarget(turned, { x: 200, y: 30 }, () => 90, 12)).toEqual({
      element: 'shop.web.http',
      side: 'above',
    });
  });

  it('takes a turned container by its border as drawn', () => {
    // 5 in from its right edge, and 50 in, turned 30° about 200, 150.
    expect(at(368.9, 247.5, 30)).toBe('right-of shop');
    expect(at(329.9, 225, 30)).toBeUndefined();
  });

  it('takes no box drawn for a line nor a group', () => {
    expect(at(720, 20)).toBeUndefined();
    expect(at(805, 100)).toBeUndefined();
  });

  it('goes by where a turned element is drawn', () => {
    // A quarter turn stands shop.web up: x 175..225, y 25..225.
    const turned = { ...view, elements: ['shop.web'] };
    const side = (x: number, y: number) => attachTarget(turned, { x, y }, () => 90, 12)?.side;
    expect(side(200, 40)).toBe('above');
    expect(side(220, 125)).toBe('right-of');
    expect(side(290, 125)).toBeUndefined();
  });

  it('marks the side', () => {
    const ends = (side: Placement) =>
      sideOf(a, side)
        .map((p) => `${p.x},${p.y}`)
        .join(' ');
    expect(ends('above')).toBe('0,0 100,0');
    expect(ends('below')).toBe('0,50 100,50');
    expect(ends('left-of')).toBe('0,0 0,50');
    expect(ends('right-of')).toBe('100,0 100,50');
  });
});

describe('moving a node between containers', () => {
  const view = {
    algorithm: 'fixed',
    nodes: {
      shop: { x: 0, y: 0, width: 320, height: 200 },
      'shop.web': { x: 30, y: 60, width: 110, height: 60 },
      'shop.db': { x: 180, y: 60, width: 110, height: 60 },
      'shop.door': { x: -7, y: 93, width: 14, height: 14 },
      edge: { x: 420, y: 0, width: 320, height: 240 },
      'edge.cdn': { x: 450, y: 60, width: 110, height: 60 },
      loose: { x: 0, y: 400, width: 66, height: 94 },
    },
    elements: ['shop', 'shop.web', 'shop.db', 'shop.door', 'edge', 'edge.cdn', 'loose'],
    holders: ['shop', 'edge'],
    ports: { 'shop.door': 'shop' },
    parents: { 'shop.web': 'shop', 'shop.db': 'shop', 'shop.door': 'shop', 'edge.cdn': 'edge' },
    scope: null,
    attached: [],
    rowTables: {},
    closedToDrops: ['shop.door'],
    groups: [],
  };
  const upright = () => 0;

  it('goes into the container under the pointer', () => {
    expect(reparentTarget(view, 'shop.web', { x: 515, y: 170 }, upright)).toEqual({
      parent: 'edge',
    });
    expect(reparentTarget(view, 'loose', { x: 600, y: 170 }, upright)).toEqual({ parent: 'edge' });
  });

  it('goes into a box that holds nothing yet, the smallest under the pointer', () => {
    expect(reparentTarget(view, 'loose', { x: 500, y: 90 }, upright)).toEqual({
      parent: 'edge.cdn',
    });
    expect(reparentTarget(view, 'shop.web', { x: 230, y: 90 }, upright)).toEqual({
      parent: 'shop.db',
    });
    expect(reparentTarget(view, 'shop.web', { x: 30, y: 420 }, upright)).toEqual({
      parent: 'loose',
    });
  });

  it('never goes into a port, a table or its row, an attached box or a box drawn for a line', () => {
    const more = {
      ...view,
      nodes: {
        ...view.nodes,
        orders: { x: 0, y: 600, width: 200, height: 100 },
        'orders.id': { x: 0, y: 630, width: 200, height: 20 },
        'shop.badge': { x: 280, y: -10, width: 30, height: 30 },
        '~choice': { x: 800, y: 0, width: 40, height: 40 },
      },
      elements: [...view.elements, 'orders', 'orders.id', 'shop.badge', '~choice'],
      parents: { ...view.parents, 'orders.id': 'orders', 'shop.badge': 'shop' },
      attached: ['shop.badge'],
      rowTables: { 'orders.id': 'orders' },
    };
    expect(reparentTarget(more, 'loose', { x: 100, y: 640 }, upright)).toBeUndefined();
    expect(reparentTarget(more, 'loose', { x: 100, y: 680 }, upright)).toBeUndefined();
    expect(reparentTarget(more, 'loose', { x: 295, y: 5 }, upright)).toEqual({ parent: 'shop' });
    expect(reparentTarget(more, 'loose', { x: 820, y: 20 }, upright)).toBeUndefined();
    expect(reparentTarget(more, 'loose', { x: 3, y: 100 }, upright)).toEqual({ parent: 'shop' });
  });

  it("never goes into an element that can't contain others, but into the container round it", () => {
    const actors = {
      ...view,
      nodes: {
        ...view.nodes,
        alice: { x: 900, y: 300, width: 40, height: 80 },
        'edge.bob': { x: 620, y: 60, width: 40, height: 80 },
      },
      elements: [...view.elements, 'alice', 'edge.bob'],
      parents: { ...view.parents, 'edge.bob': 'edge' },
      closedToDrops: [...view.closedToDrops, 'alice', 'edge.bob'],
    };
    expect(reparentTarget(actors, 'loose', { x: 910, y: 310 }, upright)).toBeUndefined();
    expect(reparentTarget(actors, 'loose', { x: 630, y: 90 }, upright)).toEqual({ parent: 'edge' });
  });

  it("never goes into a connector's circle, which is no element", () => {
    const drawn = {
      ...view,
      nodes: {
        ...view.nodes,
        'connector:source:loose->edge': { x: 70, y: 430, width: 30, height: 30 },
      },
    };
    expect(reparentTarget(drawn, 'loose', { x: 85, y: 445 }, upright)).toBeUndefined();
  });

  it('goes out of its container onto empty canvas, and stays inside it', () => {
    expect(reparentTarget(view, 'shop.web', { x: 85, y: 390 }, upright)).toEqual({ parent: '' });
    expect(reparentTarget(view, 'shop.web', { x: 105, y: 150 }, upright)).toBeUndefined();
  });

  it('never moves into itself, nor a port, nor in a sequence view', () => {
    expect(reparentTarget(view, 'shop', { x: 85, y: 90 }, upright)).toBeUndefined();
    expect(reparentTarget(view, 'shop.door', { x: 500, y: 100 }, upright)).toBeUndefined();
    expect(
      reparentTarget({ ...view, algorithm: 'sequence' }, 'shop.web', { x: 515, y: 170 }, upright),
    ).toBeUndefined();
  });
});

describe('moving a node between groups', () => {
  // `shop` holds the group Data round db and cache, and web beside it. At the top level, All holds
  // the group Backend, round api and jobs, and mail; Solo is round one shape, `alone`.
  const nodes = {
    shop: { x: 0, y: 0, width: 400, height: 200 },
    'group:shop/Data': { x: 130, y: 40, width: 260, height: 120 },
    'shop.db': { x: 150, y: 70, width: 100, height: 60 },
    'shop.cache': { x: 270, y: 70, width: 100, height: 60 },
    'shop.web': { x: 10, y: 70, width: 100, height: 60 },
    'group:All': { x: 500, y: 0, width: 500, height: 200 },
    'group:All/Backend': { x: 520, y: 40, width: 260, height: 120 },
    api: { x: 540, y: 70, width: 100, height: 60 },
    jobs: { x: 660, y: 70, width: 100, height: 60 },
    mail: { x: 860, y: 70, width: 100, height: 60 },
    'group:Solo': { x: 0, y: 300, width: 200, height: 120 },
    alone: { x: 50, y: 330, width: 100, height: 60 },
    user: { x: 500, y: 330, width: 100, height: 60 },
  };
  const group = (
    id: string,
    parent: string | null,
    elements: readonly string[],
    members: readonly string[] = elements,
  ) => ({ id, node: `group:${id}`, parent, elements, members });
  const view = {
    algorithm: 'layered',
    nodes,
    elements: Object.keys(nodes).filter((id) => !id.startsWith('group:')),
    holders: ['shop'],
    ports: {},
    parents: { 'shop.db': 'shop', 'shop.cache': 'shop', 'shop.web': 'shop' },
    scope: null,
    attached: [],
    rowTables: {},
    closedToDrops: [],
    groups: [
      group('shop/Data', null, ['shop.db', 'shop.cache']),
      group('All', null, ['mail'], ['api', 'jobs', 'mail']),
      group('All/Backend', 'All', ['api', 'jobs']),
      group('Solo', null, ['alone']),
    ],
  };
  const drop = (id: string, x: number, y: number) => reparentTarget(view, id, { x, y }, () => 0);

  it('goes into the group whose frame it is dropped on, the smallest under the pointer', () => {
    expect(drop('user', 525, 50)).toEqual({ group: 'All/Backend' });
    expect(drop('user', 820, 50)).toEqual({ group: 'All' });
    // One in a container: into that container too.
    expect(drop('user', 135, 50)).toEqual({ group: 'shop/Data' });
    expect(drop('shop.web', 135, 50)).toEqual({ group: 'shop/Data' });
    // A shape in the group can hold it too, as anywhere.
    expect(drop('user', 550, 80)).toEqual({ parent: 'api' });
  });

  it('goes from one group into another, and from an inner one into the one round it', () => {
    expect(drop('api', 135, 50)).toEqual({ group: 'shop/Data' });
    expect(drop('api', 820, 50)).toEqual({ group: 'All' });
    expect(drop('mail', 525, 50)).toEqual({ group: 'All/Backend' });
  });

  it('goes out of its group off the frame, and stays in its container', () => {
    expect(drop('shop.db', 60, 180)).toEqual({ group: '' });
    expect(drop('api', 1100, 100)).toEqual({ group: '' });
    // Off the container, it goes out of that.
    expect(drop('shop.db', 450, 100)).toEqual({ parent: '' });
    // Its container is not drawn: only the group is left.
    expect(
      reparentTarget({ ...view, parents: {} }, 'shop.db', { x: 450, y: 100 }, () => 0),
    ).toEqual({ group: '' });
  });

  it('stays in its group on its own frame', () => {
    expect(drop('shop.db', 135, 50)).toBeUndefined();
    expect(drop('mail', 820, 50)).toBeUndefined();
  });

  it('takes the frame along when it is alone in it', () => {
    expect(drop('alone', 300, 500)).toBeUndefined();
    // Into another group or a container it goes without it.
    expect(drop('alone', 525, 50)).toEqual({ group: 'All/Backend' });
    expect(drop('alone', 60, 180)).toEqual({ parent: 'shop' });
    // Alone in the inner group, it stays in both on the outer frame, and off that leaves both.
    const alone = {
      ...view,
      elements: view.elements.filter((id) => id !== 'jobs'),
      groups: [group('All', null, ['mail'], ['api', 'mail']), group('All/Backend', 'All', ['api'])],
    };
    const from = (x: number, y: number) => reparentTarget(alone, 'api', { x, y }, () => 0);
    expect(from(820, 50)).toBeUndefined();
    expect(from(1100, 100)).toEqual({ group: '' });
  });

  it('never goes into a group inside itself, and takes what it holds along', () => {
    expect(drop('shop', 135, 50)).toBeUndefined();
    // Alone in its group with what is in it.
    const round = { ...view, groups: [group('Shops', null, ['shop'], ['shop', 'shop.web'])] };
    expect(reparentTarget(round, 'shop', { x: 1100, y: 100 }, () => 0)).toBeUndefined();
  });

  it('goes by where a turned frame is drawn', () => {
    // A quarter turn stands Backend's frame up: x 590..710, y -30..230.
    const turned = (id: string) => (id === 'group:All/Backend' ? 90 : 0);
    expect(reparentTarget(view, 'user', { x: 600, y: 220 }, turned)).toEqual({
      group: 'All/Backend',
    });
    expect(reparentTarget(view, 'user', { x: 525, y: 50 }, turned)).toEqual({ group: 'All' });
  });
});

describe('outermostGroup', () => {
  /** A drawn group in `parent`, holding `elements`. */
  const group = (id: string, parent: string | null, elements: string[] = []) => ({
    id,
    parent,
    elements,
  });

  it('is the one round all the groups an element is in', () => {
    const groups = [group('c', 'b', ['x']), group('b', 'a'), group('a', null, ['y'])];
    expect(outermostGroup(groups, 'x')?.id).toBe('a');
    expect(outermostGroup(groups, 'y')?.id).toBe('a');
    expect(outermostGroup(groups, 'z')).toBeUndefined();
  });

  it('is the last one drawn when the group round it is not', () => {
    expect(outermostGroup([group('c', 'b', ['x']), group('b', 'gone')], 'x')?.id).toBe('b');
  });

  it('is found also when groups are inside one another in a ring', () => {
    expect(outermostGroup([group('a', 'b', ['x']), group('b', 'a')], 'x')).toBeDefined();
    expect(outermostGroup([group('a', 'a', ['x'])], 'x')?.id).toBe('a');
  });
});
