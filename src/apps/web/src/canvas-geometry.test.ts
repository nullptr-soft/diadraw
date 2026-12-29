import { describe, expect, it } from 'vitest';
import {
  gridDots,
  insideTurned,
  portAt,
  reconnects,
  reparentTarget,
  resizedBox,
  rotateHandle,
  rotatePoint,
  rotatedBounds,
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
  };
  const upright = () => 0;

  it('goes into the container under the pointer', () => {
    expect(reparentTarget(view, 'shop.web', { x: 515, y: 170 }, upright)).toBe('edge');
    expect(reparentTarget(view, 'loose', { x: 600, y: 170 }, upright)).toBe('edge');
  });

  it('goes into a box that holds nothing yet, the smallest under the pointer', () => {
    expect(reparentTarget(view, 'loose', { x: 500, y: 90 }, upright)).toBe('edge.cdn');
    expect(reparentTarget(view, 'shop.web', { x: 230, y: 90 }, upright)).toBe('shop.db');
    expect(reparentTarget(view, 'shop.web', { x: 30, y: 420 }, upright)).toBe('loose');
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
    expect(reparentTarget(more, 'loose', { x: 295, y: 5 }, upright)).toBe('shop');
    expect(reparentTarget(more, 'loose', { x: 820, y: 20 }, upright)).toBeUndefined();
    expect(reparentTarget(more, 'loose', { x: 3, y: 100 }, upright)).toBe('shop');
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
    expect(reparentTarget(actors, 'loose', { x: 630, y: 90 }, upright)).toBe('edge');
  });

  it("never goes into a group's frame or a connector's circle, which are no elements", () => {
    const framed = {
      ...view,
      nodes: {
        ...view.nodes,
        'group:Backend': { x: 800, y: 300, width: 200, height: 200 },
        'group:shop/Data': { x: 170, y: 40, width: 130, height: 90 },
        'connector:source:loose->edge': { x: 70, y: 430, width: 30, height: 30 },
      },
    };
    expect(reparentTarget(framed, 'loose', { x: 810, y: 310 }, upright)).toBeUndefined();
    expect(reparentTarget(framed, 'loose', { x: 85, y: 445 }, upright)).toBeUndefined();
    // Over a group's frame inside a container, it goes into the container, as beside the frame.
    expect(reparentTarget(framed, 'loose', { x: 175, y: 45 }, upright)).toBe('shop');
    expect(reparentTarget(framed, 'edge.cdn', { x: 810, y: 310 }, upright)).toBe('');
  });

  it('goes out of its container onto empty canvas, and stays inside it', () => {
    expect(reparentTarget(view, 'shop.web', { x: 85, y: 390 }, upright)).toBe('');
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
