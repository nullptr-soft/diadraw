// @vitest-environment happy-dom
import { createRequire } from 'node:module';
import { dirname, join } from 'node:path';
import { afterEach, beforeAll, describe, expect, it } from 'vitest';
import { type DiaDraw, loadDiaDraw, type Selection, type Session } from '@diadraw/wasm';
import { DiagramCanvas, endTargetAt } from './canvas';
import { distanceToLine, pathPoints } from './canvas-geometry';

const TEXT = `model {
  a = process
  b = process
  line = a -> b
}

view v {
  include *
  layout fixed
  pin a at 0, 0 size 100, 60
  pin b at 300, 0 size 100, 60
}
`;

let dd: DiaDraw;
beforeAll(async () => {
  // Under happy-dom the module's own address is a page's, which Node can't read.
  const core = join(dirname(createRequire(import.meta.url).resolve('@diadraw/wasm')), 'core');
  dd = await loadDiaDraw({ locateFile: (file) => join(core, file) });
});

afterEach(() => document.body.replaceChildren());

describe('dragging the end of a line in a fixed view', () => {
  /**
   * Takes the source end of `line`, at the right side of `a`, drags it by each of `by` in turn (in
   * pixels, of which `zoom` make a unit) and lets it go, after the press is `cancelled` or not;
   * what the canvas then asks for.
   */
  function dragged(
    zoom: number,
    by: readonly (readonly [number, number])[],
    line = 'line',
    cancelled = false,
  ): CustomEvent[] {
    const session = dd.createSession(TEXT.replace('line', line));
    const canvas = new DiagramCanvas();
    document.body.append(canvas);
    const svg = canvas.shadowRoot!.querySelector('svg')!;
    // The headless DOM lays nothing out.
    Object.defineProperty(svg, 'getScreenCTM', {
      value: () => new DOMMatrix([zoom, 0, 0, zoom, 0, 0]),
    });
    canvas.view = session.render('v');
    canvas.selection = { elements: [], relationships: [line] };
    session.dispose();
    const events: CustomEvent[] = [];
    for (const type of ['dd-fix-end', 'dd-reconnect']) {
      canvas.addEventListener(type, (e) => events.push(e as CustomEvent));
    }
    const at = { x: 100 * zoom, y: 30 * zoom };
    const send = (type: string, target: Element, [x, y]: readonly [number, number]) =>
      target.dispatchEvent(
        new PointerEvent(type, { bubbles: true, clientX: at.x + x, clientY: at.y + y }),
      );
    send('pointerdown', svg.querySelector('.dd-end[data-end="source"]')!, [0, 0]);
    for (const step of by) {
      send('pointermove', svg, step);
    }
    if (cancelled) {
      send('pointercancel', svg, by.at(-1)!);
    }
    send('pointerup', svg, by.at(-1)!);
    return events;
  }

  it('fixes it on the border of its box', () => {
    const [event, ...more] = dragged(1, [[4, -15]]);
    expect(more).toEqual([]);
    expect(event?.type).toBe('dd-fix-end');
    expect(event?.detail).toEqual({ id: 'line', end: 'source', at: { x: 1, y: 0.25 } });
  });

  it('applies nothing once the press is cancelled', () => {
    expect(dragged(1, [[4, -15]], 'line', true)).toEqual([]);
  });

  it('fixes the end of a line with a name every object has', () => {
    const [event] = dragged(1, [[4, -15]], 'constructor');
    expect(event?.detail).toEqual({ id: 'constructor', end: 'source', at: { x: 1, y: 0.25 } });
  });

  it('leaves it as it is when it is brought back, however far the drawing is zoomed out', () => {
    for (const zoom of [2, 1, 0.5, 0.25]) {
      expect(
        dragged(zoom, [
          [40, 40],
          [0, 3],
        ]),
      ).toEqual([]);
    }
    // Further off, it is fixed there.
    expect(
      dragged(0.5, [
        [40, 40],
        [0, -7],
      ]),
    ).toHaveLength(1);
  });
});

describe('what a tutorial rings on the canvas', () => {
  const RINGED = `model {
  a = process
  b = process
  c = process
  a -> b "uses"
  b -> c
}

view v {
  include *
  layout fixed
  pin a at 0, 0 size 100, 60
  pin b at 300, 0 size 100, 60
  pin c at 600, 0 size 100, 60
}
`;

  const TOLD = `model {
  a = person
  b = system
  s = scenario {
    a -> b "one"
    opt "x" {
      b -> a "two"
    }
    a -> b
  }
}

view v of s {
}
`;

  /** A canvas that shows `text`, and its rings as the overlay draws them: tag and place. */
  function ringed(text = RINGED) {
    const session = dd.createSession(text);
    const canvas = new DiagramCanvas();
    document.body.append(canvas);
    const svg = canvas.shadowRoot!.querySelector('svg')!;
    Object.defineProperty(svg, 'getScreenCTM', { value: () => new DOMMatrix() });
    const view = session.render('v');
    canvas.view = view;
    session.dispose();
    const num = (el: Element, name: string): number => Number(el.getAttribute(name));
    const rings = () =>
      [...svg.querySelectorAll('.overlay .ring')].map((el) =>
        el.tagName === 'circle'
          ? { circle: { x: num(el, 'cx'), y: num(el, 'cy') } }
          : el.tagName === 'rect'
            ? { rect: { x: num(el, 'x'), y: num(el, 'y'), width: num(el, 'width') } }
            : { along: el.tagName },
      );
    return { canvas, svg, view, rings };
  }

  it('rings the label of a line, and a line without one along its length', () => {
    const { canvas, view, rings } = ringed();
    expect(rings()).toEqual([]);
    canvas.rings = [{ line: 'a->b' }];
    const label = view.edges['a->b']!.label!;
    expect(rings()).toEqual([
      { rect: { x: label.x - 6, y: label.y - 6, width: label.width + 12 } },
    ]);
    canvas.rings = [{ line: 'b->c' }];
    expect(view.edges['b->c']!.label).toBeUndefined();
    expect(rings()).toHaveLength(1);
    expect(rings()[0]).toHaveProperty('along');
    // A line the view does not draw has no ring, and takes none from another.
    canvas.rings = [{ line: 'a->c' }, { line: 'constructor' }];
    expect(rings()).toEqual([]);
  });

  it('rings a lifeline and a step of a sequence diagram, by its row', () => {
    const { canvas, svg, view, rings } = ringed(TOLD);
    const seq = view.sequence!;
    const life = seq.lifelines.b!;
    const atLife = { rect: { x: life.x - 6, y: life.top, width: 12 } };
    canvas.rings = [{ lifeline: 'b' }];
    expect(rings()).toEqual([atLife]);
    // The second message is on the third row: the frame has one of its own.
    const hits = seq.hits.filter(({ line }) => seq.lines[line]?.row === 2);
    expect(hits.length).toBeGreaterThan(0);
    canvas.rings = [{ step: 2 }];
    expect(rings()).toEqual(
      hits.map(({ box }) => ({ rect: { x: box.x - 6, y: box.y - 6, width: box.width + 12 } })),
    );
    // The brace that closes the frame is a line on the frame's row, and takes none of its own.
    canvas.rings = [{ step: 3 }];
    const last = seq.hits.filter(({ line }) => seq.lines[line]?.row === 3);
    expect(last.map(({ line }) => line)).toContain(4);
    expect(rings()).toEqual(
      last.map(({ box }) => ({ rect: { x: box.x - 6, y: box.y - 6, width: box.width + 12 } })),
    );
    // The first row is a row like any other, and one that is not there has no ring.
    canvas.rings = [{ step: 0 }];
    expect(rings().length).toBeGreaterThan(0);
    canvas.rings = [{ step: 9 }, { lifeline: 'constructor' }, { lifeline: 'z' }];
    expect(rings()).toEqual([]);
    // Not while a message is drawn from the one to the other.
    canvas.rings = [{ lifeline: 'b' }];
    const y = life.bottom - 4;
    const send = (type: string, x: number) =>
      svg.dispatchEvent(new PointerEvent(type, { bubbles: true, clientX: x, clientY: y }));
    send('pointerdown', life.x);
    expect(rings()).toEqual([atLife]);
    send('pointermove', seq.lifelines.a!.x);
    expect(rings()).toEqual([]);
    send('pointerup', seq.lifelines.a!.x);
    expect(rings()).toEqual([atLife]);
  });

  it('rings no step of a view that is no sequence diagram', () => {
    const { canvas, rings } = ringed();
    canvas.rings = [{ step: 0 }, { lifeline: 'a' }];
    expect(rings()).toEqual([]);
  });

  it('rings the circle at an end only while the line is the one selected', () => {
    const { canvas, view, rings } = ringed();
    const label = view.edges['a->b']!.label!;
    const atLabel = [{ rect: { x: label.x - 6, y: label.y - 6, width: label.width + 12 } }];
    const points = view.edges['a->b']!.points;
    canvas.rings = [{ line: 'a->b', end: 'target' }];
    expect(rings()).toEqual(atLabel);
    canvas.selection = { elements: [], relationships: ['a->b'] };
    expect(rings()).toEqual([{ circle: points.at(-1) }]);
    // The other end, and the same ring given again, which draws nothing anew.
    canvas.rings = [{ line: 'a->b', end: 'source' }];
    expect(rings()).toEqual([{ circle: points[0] }]);
    const drawn = canvas.shadowRoot!.querySelector('.overlay .ring');
    canvas.rings = [{ line: 'a->b', end: 'source' }];
    expect(canvas.shadowRoot!.querySelector('.overlay .ring')).toBe(drawn);
    // Without an end the ring is the label's, selected or not: the two rings are not the same.
    canvas.rings = [{ line: 'a->b' }];
    expect(rings()).toEqual(atLabel);
    canvas.rings = [{ line: 'a->b', end: 'target' }];
    expect(rings()).toEqual([{ circle: points.at(-1) }]);
    // Another line selected, or a box beside it: no circle shows, so the label is ringed.
    canvas.selection = { elements: [], relationships: ['b->c'] };
    expect(rings()).toEqual(atLabel);
    canvas.selection = { elements: ['a'], relationships: ['a->b'] };
    expect(rings()).toEqual(atLabel);
  });

  it('takes the ring off an end while that end is dragged, and keeps the others', () => {
    const { canvas, svg, view, rings } = ringed();
    const points = view.edges['a->b']!.points;
    const box = view.nodes.c!;
    canvas.rings = [
      { line: 'a->b', end: 'target' },
      { id: 'c', handle: false },
    ];
    canvas.selection = { elements: [], relationships: ['a->b'] };
    const atBox = { rect: { x: box.x - 7, y: box.y - 7, width: box.width + 14 } };
    expect(rings()).toEqual([{ circle: points.at(-1) }, atBox]);
    const end = points.at(-1)!;
    const send = (type: string, target: Element, x: number, y: number) =>
      target.dispatchEvent(new PointerEvent(type, { bubbles: true, clientX: x, clientY: y }));
    send('pointerdown', svg.querySelector('.dd-end[data-end="target"]')!, end.x, end.y);
    send('pointermove', svg, end.x + 40, end.y + 90);
    expect(rings()).toEqual([atBox]);
    // The other end dragged leaves the ring on this one.
    send('pointerup', svg, end.x + 40, end.y + 90);
    expect(rings()).toEqual([{ circle: points.at(-1) }, atBox]);
    send(
      'pointerdown',
      svg.querySelector('.dd-end[data-end="source"]')!,
      points[0]!.x,
      points[0]!.y,
    );
    send('pointermove', svg, points[0]!.x + 40, points[0]!.y + 90);
    expect(rings()).toEqual([{ circle: points.at(-1) }, atBox]);
    send('pointerup', svg, points[0]!.x + 40, points[0]!.y + 90);
  });

  it('rings a box, and its connect handle once the box is the one selected', () => {
    const { canvas, view, rings } = ringed();
    const box = view.nodes.a!;
    const atBox = { rect: { x: box.x - 7, y: box.y - 7, width: box.width + 14 } };
    canvas.rings = [{ id: 'a', handle: true }];
    expect(rings()).toEqual([atBox]);
    canvas.selection = { elements: ['a'], relationships: [] };
    expect(rings()).toEqual([{ circle: { x: box.x + box.width + 10, y: box.y + box.height / 2 } }]);
    // Without the handle asked for, the box keeps the ring; a box of another id is another ring.
    canvas.rings = [{ id: 'a', handle: false }];
    expect(rings()).toEqual([atBox]);
    canvas.rings = [{ id: 'b', handle: false }];
    expect(rings()).not.toEqual([atBox]);
    expect(rings()).toHaveLength(1);
  });
});

describe('editing a name or a label on the canvas', () => {
  /** The canvas with the field open over what `selection` has, which shows `text`. */
  function editing(selection: { elements: string[]; relationships: string[] }, text: string) {
    const session = dd.createSession(TEXT);
    const canvas = new DiagramCanvas();
    document.body.append(canvas);
    Object.defineProperty(canvas.shadowRoot!.querySelector('svg')!, 'getScreenCTM', {
      value: () => new DOMMatrix(),
    });
    canvas.view = session.render('v');
    canvas.nameOf = () => text;
    canvas.labelOf = () => text;
    canvas.selection = selection;
    session.dispose();
    const events: { type: string; detail: unknown }[] = [];
    for (const type of ['dd-rename', 'dd-relabel']) {
      canvas.addEventListener(type, (e) =>
        events.push({ type, detail: (e as CustomEvent).detail }),
      );
    }
    canvas.editLabel();
    const field = canvas.shadowRoot!.querySelector<HTMLTextAreaElement>('.inline-edit')!;
    /** Presses a key in the field; whether the field leaves it to the browser. */
    const press = (key: string, init: KeyboardEventInit = {}) =>
      field.dispatchEvent(
        new KeyboardEvent('keydown', { key, bubbles: true, cancelable: true, ...init }),
      );
    return { canvas, field, events, press };
  }

  const line = { elements: [], relationships: ['line'] };
  const box = { elements: ['a'], relationships: [] };

  it('shows every line of a label and keeps them when nothing is changed', () => {
    for (const selection of [line, box]) {
      const { canvas, field, events, press } = editing(selection, 'reads\nand writes');
      expect(field.value).toBe('reads\nand writes');
      expect(canvas.hasAttribute('data-editing')).toBe(true);
      press('Enter');
      expect(events).toEqual([]);
      expect(field.isConnected).toBe(false);
      expect(canvas.hasAttribute('data-editing')).toBe(false);
    }
  });

  it('starts a new line on Shift+Enter and applies the text on Enter', () => {
    const wanted = [
      { type: 'dd-relabel', detail: { id: 'line', label: 'reads\nand writes' } },
      { type: 'dd-rename', detail: { id: 'a', name: 'reads\nand writes' } },
    ];
    for (const [i, selection] of [line, box].entries()) {
      const { field, events, press } = editing(selection, 'reads');
      expect(press('Enter', { shiftKey: true })).toBe(true); // the browser's own line break
      expect(field.isConnected).toBe(true);
      field.value = 'reads\nand writes';
      expect(press('Enter', { isComposing: true })).toBe(true);
      expect(press('Enter', { keyCode: 229 })).toBe(true); // in WebKit, after the composition
      expect(events).toEqual([]);
      expect(press('Enter')).toBe(false);
      expect(events).toEqual([wanted[i]]);
    }
  });

  it('applies the text when the field is left, and not on Escape', () => {
    const left = editing(line, 'reads');
    left.field.value = '';
    left.field.dispatchEvent(new FocusEvent('blur'));
    expect(left.events).toEqual([{ type: 'dd-relabel', detail: { id: 'line', label: undefined } }]);
    const escaped = editing(line, 'reads');
    escaped.field.value = 'writes';
    escaped.press('Escape');
    expect(escaped.events).toEqual([]);
    expect(escaped.field.isConnected).toBe(false);
  });
});

describe('a group on the canvas', () => {
  const sessions: Session[] = [];
  afterEach(() => {
    for (const session of sessions.splice(0)) {
      session.dispose();
    }
  });

  const GROUPED = `model {
  group "Backend" {
    a = process
    group "Data" {
      b = process
    }
    a -> b
  }
}

view v {
  include *
  layout fixed
  pin a at 0, 0 size 100, 60
  pin b at 300, 0 size 100, 60
}
`;

  /** The canvas showing `text`, what it asks for, and its field for a name when it is open. */
  function shown(text = GROUPED) {
    const session = dd.createSession(text);
    sessions.push(session);
    const canvas = new DiagramCanvas();
    document.body.append(canvas);
    const root = canvas.shadowRoot!;
    const svg = root.querySelector('svg')!;
    const matrix = new DOMMatrix();
    Object.defineProperty(svg, 'getScreenCTM', { value: () => matrix });
    const draw = (now: string) => {
      session.setSource(now);
      canvas.view = session.render('v');
    };
    draw(text);
    const named: unknown[] = [];
    canvas.addEventListener('dd-rename-group', (e) => named.push((e as CustomEvent).detail));
    const field = () => root.querySelector<HTMLTextAreaElement>('.inline-edit');
    const press = (key: string, init: KeyboardEventInit = {}) =>
      field()!.dispatchEvent(new KeyboardEvent('keydown', { key, bubbles: true, ...init }));
    /** A mouse event at a point of the drawing, on what is there. */
    const at = (type: string, { x, y }: { x: number; y: number }, on: Element = svg) => {
      const event = new MouseEvent(type, {
        bubbles: true,
        composed: true,
        clientX: x,
        clientY: y,
      });
      on.dispatchEvent(event);
      return event;
    };
    return { canvas, svg, draw, named, field, press, at };
  }

  const only = (id: string) => ({ elements: [], relationships: [], groups: [id] });

  it('has its title edited in one line', () => {
    const { canvas, named, field, press } = shown();
    canvas.selection = only('Backend/Data');
    canvas.editLabel();
    expect(field()!.value).toBe('Data');
    expect(field()!.getAttribute('aria-label')).toBe('Group title');
    press('Enter');
    expect(field()).toBeNull();
    expect(named).toEqual([]); // nothing was typed
    canvas.editLabel();
    field()!.value = ' Data\n stores ';
    press('Enter', { shiftKey: true });
    expect(named).toEqual([{ id: 'Backend/Data', name: 'Data stores' }]);
    // No wider than the canvas, where the frame is.
    Object.defineProperty(canvas, 'clientWidth', { value: 300, configurable: true });
    expect(canvas.view!.nodes[canvas.view!.groups[0]!.node]!.width).toBeGreaterThan(300);
    canvas.selection = only('Backend');
    canvas.editLabel();
    expect(field()!.style.width).toBe('300px');
    expect(field()!.style.left).toBe('0px');
    press('Escape');
    // Not when something else is selected with it.
    canvas.selection = { ...only('Backend'), elements: ['b'] };
    canvas.editLabel();
    expect(field()!.getAttribute('aria-label')).toBe('Element name');
  });

  it('is edited by a double-click on its title, and not on what is drawn over it', () => {
    const { canvas, svg, field, press, at } = shown();
    const box = canvas.view!.nodes[canvas.view!.groups[0]!.node]!;
    at('dblclick', { x: box.x + 20, y: box.y + 10 });
    expect(field()!.value).toBe('Backend');
    press('Escape');
    canvas.nameOf = (id) => id;
    at('dblclick', { x: 50, y: 30 }, svg.querySelector('[data-id="a"]')!);
    expect(field()!.value).toBe('a');
  });

  it('opens its title once the view draws it', () => {
    const { canvas, draw, named, field, press } = shown(
      GROUPED.replace('group "Data"', 'group "D"'),
    );
    canvas.editWhenDrawn('Backend/Data');
    expect(field()).toBeNull();
    draw(GROUPED);
    expect(field()!.value).toBe('Data');
    field()!.value = 'Stores';
    press('Enter');
    expect(named).toEqual([{ id: 'Backend/Data', name: 'Stores' }]);
    // Only then, and not when something else was selected since.
    draw(`${GROUPED}\n`);
    expect(field()).toBeNull();
    canvas.editWhenDrawn('Backend');
    canvas.selection = only('Backend/Data');
    draw(GROUPED);
    expect(field()).toBeNull();
  });

  it('is found where a click selects it', () => {
    const { canvas, svg, at } = shown();
    const under: (string | undefined)[] = [];
    svg.addEventListener('contextmenu', (e) => under.push(canvas.groupUnder(e)));
    for (const id of ['Backend', 'Backend/Data']) {
      at('contextmenu', canvas.groupPoint(id)!);
    }
    at('contextmenu', { x: 50, y: 30 }, svg.querySelector('[data-id="a"]')!);
    at('contextmenu', { x: 200, y: 30 }, svg.querySelector('.dd-edge')!);
    at('contextmenu', { x: -500, y: -500 });
    expect(under).toEqual(['Backend', 'Backend/Data', undefined, undefined, undefined]);
    expect(canvas.groupPoint('nobody')).toBeUndefined();
  });
});

describe('dropping a line on a line', () => {
  const LINES = `model {
  shop = container {
    a = process
    b = process
    calls = a -> b
  }
  c = process
  a_near = c -> shop.a
  asks = c -> calls
}

view v {
  include *
  layout fixed
  pin shop.a at 40, 40 size 100, 60
  pin shop.b at 340, 40 size 100, 60
  pin c at 140, 300 size 100, 60
}
`;

  type At = readonly [number, number];

  /** The canvas showing LINES with `selected` alone, and what it asks for. */
  function shown(selected: { element: string } | { line: string }, source = LINES) {
    const session = dd.createSession(source);
    const canvas = new DiagramCanvas();
    document.body.append(canvas);
    const svg = canvas.shadowRoot!.querySelector('svg')!;
    Object.defineProperty(svg, 'getScreenCTM', { value: () => new DOMMatrix([1, 0, 0, 1, 0, 0]) });
    const view = session.render('v');
    canvas.view = view;
    canvas.selection =
      'element' in selected
        ? { elements: [selected.element], relationships: [] }
        : { elements: [], relationships: [selected.line] };
    session.dispose();
    const events: CustomEvent[] = [];
    for (const type of ['dd-connect', 'dd-fix-end', 'dd-reconnect']) {
      canvas.addEventListener(type, (e) => events.push(e as CustomEvent));
    }
    const send = (type: string, target: Element, [x, y]: At) =>
      target.dispatchEvent(new PointerEvent(type, { bubbles: true, clientX: x, clientY: y }));
    const middle = (id: string): At => {
      const points = view.edges[id]!.points;
      const [p, q] = [points[0]!, points[1]!];
      return [(p.x + q.x) / 2, (p.y + q.y) / 2];
    };
    /** Drags the handle `at` to `to`; the class of the line marked on the way. */
    const drag = (handle: string, to: At): string | undefined => {
      const grip = svg.querySelector(handle)!;
      const from: At = [Number(grip.getAttribute('cx')), Number(grip.getAttribute('cy'))];
      send('pointerdown', grip, from);
      send('pointermove', svg, to);
      const mark = svg.querySelector('.connect-edge')?.getAttribute('class') ?? undefined;
      send('pointerup', svg, to);
      return mark;
    };
    return { view, svg, events, drag, middle };
  }

  it('connects the new line to it, over the container it is drawn in', () => {
    const { events, drag, middle } = shown({ element: 'c' });
    const [x, y] = middle('calls');
    expect(drag('.dd-handle', [x, y + 4])).toBe('connect-edge');
    expect(events.map((e) => [e.type, e.detail])).toEqual([
      ['dd-connect', { source: 'c', target: { relationship: 'calls' } }],
    ]);
  });

  it('leaves an element over a line the target', () => {
    const { view, events, drag } = shown({ element: 'c' });
    const a = view.nodes['shop.a']!;
    expect(drag('.dd-handle', [a.x + a.width - 2, a.y + a.height / 2])).toBeUndefined();
    expect(events.map((e) => e.detail)).toEqual([{ source: 'c', target: 'shop.a' }]);
  });

  it('takes no line from a click on the handle, though one leaves the element there', () => {
    // `calls` leaves the right side of a, under its handle.
    const { view, events, drag } = shown({ element: 'shop.a' });
    const a = view.nodes['shop.a']!;
    drag('.dd-handle', [a.x + a.width + 10, a.y + a.height / 2]);
    drag('.dd-handle', [a.x + a.width + 18, a.y + a.height / 2]);
    expect(events).toEqual([]);
    drag('.dd-handle', [a.x + a.width + 60, a.y + a.height / 2]);
    expect(events.map((e) => e.detail)).toEqual([
      { source: 'shop.a', target: { relationship: 'calls' } },
    ]);
  });

  it('moves an end of a line to it, but not to one that ends on the line', () => {
    const near = shown({ line: 'a_near' });
    expect(near.drag('.dd-end[data-end="target"]', near.middle('calls'))).toBe('connect-edge');
    expect(near.events.map((e) => [e.type, e.detail])).toEqual([
      ['dd-reconnect', { id: 'a_near', end: 'target', target: { relationship: 'calls' } }],
    ]);
    const calls = shown({ line: 'calls' });
    const [x, y] = calls.middle('asks');
    expect(calls.drag('.dd-end[data-end="target"]', [x, y])).toBeUndefined();
    expect(calls.events.filter((e) => e.detail.target?.relationship)).toEqual([]);
  });

  it('finds a curved line where it is drawn, not at the corner it is routed by', () => {
    const curved = LINES.replace(
      'pin c ',
      'route calls via 390, 200 from 0.5, 1\n  pin c ',
    ).replace('view v', 'style calls { curved true }\n\nview v');
    const { svg, view, events, drag } = shown({ element: 'c' }, curved);
    const points = pathPoints(svg.querySelector('[data-id="calls"] > path')!.getAttribute('d')!)!;
    const corners = view.edges.calls!.points;
    const on = points[Math.floor(points.length / 2)]!;
    expect(distanceToLine(on, corners)).toBeGreaterThan(20);
    const corner = corners.reduce((a, b) =>
      distanceToLine(b, points) > distanceToLine(a, points) ? b : a,
    );
    expect(drag('.dd-handle', [corner.x, corner.y])).toBeUndefined();
    expect(events).toEqual([]);
    expect(drag('.dd-handle', [on.x + 3, on.y])).toBe('connect-edge');
    expect(events.map((e) => e.detail)).toEqual([
      { source: 'c', target: { relationship: 'calls' } },
    ]);
  });

  it('finds a line by its label', () => {
    const named = LINES.replace('a -> b', 'a -> b "asks for\\nthe price"');
    const { view, events, drag } = shown({ element: 'c' }, named);
    const { label, points } = view.edges.calls!;
    const at = { x: label!.x + 3, y: label!.y + 3 };
    expect(distanceToLine(at, points)).toBeGreaterThan(8);
    expect(drag('.dd-handle', [at.x, at.y])).toBe('connect-edge');
    expect(events.map((e) => e.detail)).toEqual([
      { source: 'c', target: { relationship: 'calls' } },
    ]);
  });

  it('means a line that runs under another’s label, and not the label', () => {
    const two = LINES.replace('a -> b', 'a -> b "asks for\\nthe price"\n    beside = a -> b');
    const { view, events, drag, middle } = shown({ element: 'c' }, two);
    const [x, y] = middle('beside');
    const label = view.edges.calls!.label!;
    expect(y).toBeGreaterThan(label.y);
    expect(y).toBeLessThan(label.y + label.height);
    drag('.dd-handle', [x, y]);
    expect(events.map((e) => e.detail.target)).toEqual([{ relationship: 'beside' }]);
  });

  it('offers no part of a line that a notation draws as a box to what is on that line', () => {
    const chen = `import "er"
model {
  a = er:entity "A" {
    key = er:attribute "Key" key true
  }
  b = er:entity "B"
  c = er:entity "C"
  owns = a -[er:relates]-> b "owns"
  asks = c -> owns
}
view v {
  include *
  notation er:chen
}
`;
    const asks = shown({ line: 'asks' }, chen);
    expect(asks.view.ends.asks).toEqual({ source: 'c', target: '~owns', targetLine: 'owns' });
    const half = asks.middle('~owns:source');
    expect(asks.drag('.dd-end[data-end="source"]', half)).toBeUndefined();
    expect(asks.events).toEqual([]);
    const fresh = shown({ element: 'c' }, chen);
    expect(fresh.drag('.dd-handle', half)).toBe('connect-edge');
    expect(fresh.events.map((e) => e.detail)).toEqual([
      { source: 'c', target: { relationship: '~owns:source' } },
    ]);
    const box = shown({ element: '~owns' }, chen);
    expect(box.drag('.dd-handle', half)).toBeUndefined();
    const join = fresh.middle('~a.key');
    expect(shown({ element: 'c' }, chen).drag('.dd-handle', join)).toBeUndefined();
    const { svg, view } = fresh;
    const on = (id: string) => svg.querySelector(`[data-id="${id}"]`)!;
    expect(endTargetAt(on('~owns:source'), '~owns', view.ends)).toBeUndefined();
    expect(endTargetAt(on('~owns:source'), 'c', view.ends)).toEqual({
      relationship: '~owns:source',
    });
    expect(endTargetAt(on('~a.key'), 'c', view.ends)).toBeUndefined();
  });

  it('goes to what is clicked while connecting, but not to a line the text lacks', () => {
    const { svg, view } = shown({ element: 'c' });
    const on = (id: string) => svg.querySelector(`[data-id="${id}"]`)!;
    expect(endTargetAt(on('calls').querySelector('path')!, 'c', view.ends)).toEqual({
      relationship: 'calls',
    });
    expect(endTargetAt(on('shop.a').firstElementChild!, 'c', view.ends)).toBe('shop.a');
    expect(endTargetAt(on('c'), 'c', view.ends)).toBeUndefined();
    expect(endTargetAt(svg, 'c', view.ends)).toBeUndefined();
    // One drawn for lines the view hides has no ends, and one of a notation is part of none.
    const { calls: _calls, ...implied } = view.ends;
    expect(endTargetAt(on('calls'), 'c', implied)).toBeUndefined();
    const drawn = { ...view.ends, calls: { source: 'shop.a', target: 'shop.b', partOf: '' } };
    expect(endTargetAt(on('calls'), 'c', drawn)).toBeUndefined();
  });

  it('fixes an end on its border where another line meets it', () => {
    const { view, events, drag } = shown({ line: 'a_near' });
    const a = view.nodes['shop.a']!;
    drag('.dd-end[data-end="target"]', [a.x + a.width + 3, a.y + a.height / 2]);
    expect(events.map((e) => e.type)).toEqual(['dd-fix-end']);
  });
});

describe('a press on the canvas around the drawing', () => {
  const POINTER = 7;

  /**
   * The canvas showing `v`, a unit to a pixel, with `a` selected: `a` is drawn from 0, 0 to 100, 60
   * and `b` from 300, 0 to 400, 60, so a press at -200, -100 is well outside the drawing.
   */
  function around() {
    const session = dd.createSession(TEXT);
    const canvas = new DiagramCanvas();
    document.body.append(canvas);
    const svg = canvas.shadowRoot!.querySelector('svg')!;
    // The headless DOM lays nothing out, and has no pointer capture.
    Object.defineProperty(svg, 'getScreenCTM', { value: () => new DOMMatrix() });
    const captured: number[] = [];
    Object.defineProperty(svg, 'setPointerCapture', { value: (id: number) => captured.push(id) });
    canvas.view = session.render('v');
    canvas.selection = { elements: ['a'], relationships: [] };
    session.dispose();
    const selected: unknown[] = [];
    canvas.addEventListener('dd-select', (e) => selected.push((e as CustomEvent).detail.selection));
    const send = (
      type: string,
      target: Element,
      [x, y]: readonly [number, number],
      init: PointerEventInit = {},
    ) =>
      target.dispatchEvent(
        new PointerEvent(type, {
          bubbles: true,
          composed: true,
          pointerType: 'mouse',
          pointerId: POINTER,
          clientX: x,
          clientY: y,
          ...init,
        }),
      );
    return { canvas, svg, captured, selected, send };
  }

  const nothing = { elements: [], relationships: [] };

  it('clears the selection, as a click on the empty part of the drawing does', () => {
    const { canvas, svg, selected, send } = around();
    send('pointerdown', canvas, [-200, -100]);
    send('pointerup', svg, [-200, -100]);
    expect(selected).toEqual([nothing]);
    expect(canvas.selection).toEqual(nothing);
  });

  it('starts a band that selects what it encloses', () => {
    const { canvas, svg, send } = around();
    canvas.selection = nothing;
    send('pointerdown', canvas, [-50, -50]);
    send('pointermove', svg, [200, 30]);
    send('pointerup', svg, [450, 120]);
    expect([...canvas.selection.elements].sort()).toEqual(['a', 'b']);
  });

  it('gives the drawing the pointer at once, as no move reaches it from out there', () => {
    const { canvas, captured, send } = around();
    send('pointerdown', canvas, [-200, -100]);
    expect(captured).toEqual([POINTER]);
  });

  it('keeps the selection with Shift held, for a band that adds to it', () => {
    const { canvas, svg, selected, send } = around();
    send('pointerdown', canvas, [250, -50], { shiftKey: true });
    send('pointermove', svg, [350, 30], { shiftKey: true });
    send('pointerup', svg, [450, 120], { shiftKey: true });
    expect([...canvas.selection.elements].sort()).toEqual(['a', 'b']);
    expect(selected).toHaveLength(1);
  });

  /**
   * Lays the canvas out from -400, -300 to 800, 300, with the drawing `wider` or `taller` than it:
   * its scrollbars take `bar` pixels of room each, or none when they are drawn over the content.
   */
  function scrolling(canvas: DiagramCanvas, { wider = false, taller = false, bar = 0 }): void {
    const width = 1200 - (taller ? bar : 0);
    const height = 600 - (wider ? bar : 0);
    for (const [name, value] of Object.entries({
      clientWidth: width,
      clientHeight: height,
      scrollWidth: wider ? 2000 : width,
      scrollHeight: taller ? 900 : height,
      getBoundingClientRect: () => new DOMRect(-400, -300, 1200, 600),
    })) {
      Object.defineProperty(canvas, name, { value });
    }
  }

  it('leaves a press on a scrollbar to the scrollbar', () => {
    for (const bar of [0, 15]) {
      const down = around();
      scrolling(down.canvas, { taller: true, bar });
      down.send('pointerdown', down.canvas, [795, 100]);
      expect(down.selected).toEqual([]);
      expect(down.captured).toEqual([]);
      // Beside the scrollbar it is the canvas again.
      down.send('pointerdown', down.canvas, [700, 100]);
      expect(down.selected).toEqual([nothing]);

      const across = around();
      scrolling(across.canvas, { wider: true, bar });
      across.send('pointerdown', across.canvas, [-200, 295]);
      expect(across.selected).toEqual([]);
      expect(across.captured).toEqual([]);
      across.send('pointerdown', across.canvas, [-200, 200]);
      expect(across.selected).toEqual([nothing]);
    }
  });

  it('takes a scrollbar to be as wide as the room it takes', () => {
    // Zoomed out, the page draws a scrollbar wider than any strip a number could name.
    const { canvas, selected, send } = around();
    scrolling(canvas, { taller: true, bar: 30 });
    send('pointerdown', canvas, [775, 100]);
    expect(selected).toEqual([]);
    send('pointerdown', canvas, [765, 100]);
    expect(selected).toEqual([nothing]);
  });

  it('is the canvas along an edge that has no scrollbar', () => {
    const down = around();
    scrolling(down.canvas, { taller: true, bar: 15 });
    down.send('pointerdown', down.canvas, [-200, 295]);
    expect(down.selected).toEqual([nothing]);

    const across = around();
    scrolling(across.canvas, { wider: true, bar: 15 });
    across.send('pointerdown', across.canvas, [795, 100]);
    expect(across.selected).toEqual([nothing]);
  });

  it('leaves a finger and a pen to scroll the canvas', () => {
    for (const pointerType of ['touch', 'pen']) {
      const { canvas, captured, selected, send } = around();
      send('pointerdown', canvas, [-200, -100], { pointerType });
      expect(selected).toEqual([]);
      expect(captured).toEqual([]);
    }
  });

  it('starts nothing while a name is being edited', () => {
    const { canvas, captured, selected, send } = around();
    canvas.nameOf = () => 'A';
    canvas.editLabel();
    expect(canvas.hasAttribute('data-editing')).toBe(true);
    send('pointerdown', canvas, [-200, -100]);
    expect(selected).toEqual([]);
    expect(captured).toEqual([]);
  });

  it('draws no band once the press is cancelled', () => {
    const { canvas, svg, selected, send } = around();
    send('pointerdown', canvas, [-50, -50]);
    send('pointercancel', svg, [-50, -50]);
    send('pointermove', svg, [200, 30]);
    expect(svg.querySelector('.overlay .band')).toBeNull();
    send('pointerup', svg, [450, 120]);
    // The press cleared the selection, and the cancelled band selected nothing.
    expect(selected).toEqual([nothing]);
    expect(canvas.selection).toEqual(nothing);
  });

  it('leaves the other mouse buttons alone', () => {
    const { canvas, captured, selected, send } = around();
    send('pointerdown', canvas, [-200, -100], { button: 2 });
    expect(selected).toEqual([]);
    expect(captured).toEqual([]);
  });

  it('acts once on a press inside the drawing', () => {
    const { canvas, svg, captured, selected, send } = around();
    send('pointerdown', svg.querySelector('.dd-node[data-id="b"]')!, [350, 30]);
    expect(selected).toEqual([{ elements: ['b'], relationships: [] }]);
    expect(captured).toEqual([]);
    send('pointerup', svg, [350, 30]);
    expect(canvas.selection.elements).toEqual(['b']);
  });
});

describe('a press on a selected item with ⌘ or Shift held', () => {
  const TEAMS = `model {
  a = process
  b = process
  group "Team" {
    c = process
  }
}

view v {
  include *
  layout fixed
  pin a at 0, 0 size 100, 60
  pin b at 300, 0 size 100, 60
  pin c at 300, 200 size 100, 60
}
`;

  /**
   * The canvas with `selection`, and what a press at `from`, on `a` where that is, asks for when
   * it is let go at `to`.
   */
  function press(
    selection: Selection,
    from: readonly [number, number],
    to: readonly [number, number],
    init: PointerEventInit,
  ) {
    const session = dd.createSession(TEAMS);
    const canvas = new DiagramCanvas();
    document.body.append(canvas);
    const svg = canvas.shadowRoot!.querySelector('svg')!;
    Object.defineProperty(svg, 'getScreenCTM', { value: () => new DOMMatrix([1, 0, 0, 1, 0, 0]) });
    canvas.view = session.render('v');
    session.dispose();
    canvas.selection = selection;
    const events: [string, unknown][] = [];
    for (const type of ['dd-select', 'dd-move', 'dd-drop']) {
      canvas.addEventListener(type, (e) => events.push([type, (e as CustomEvent).detail]));
    }
    const target = (from === IN_A && svg.querySelector('.dd-node[data-id="a"]')) || svg;
    for (const [type, on, [clientX, clientY]] of [
      ['pointerdown', target, from],
      ['pointermove', svg, to],
      ['pointerup', svg, to],
    ] as const) {
      on.dispatchEvent(new PointerEvent(type, { bubbles: true, clientX, clientY, ...init }));
    }
    return { canvas, events };
  }

  const IN_A = [50, 30] as const;
  const both = { elements: ['a', 'b'], relationships: [] };

  it('moves all that is selected when it goes on as a drag', () => {
    for (const init of [{ metaKey: true }, { shiftKey: true }]) {
      const { canvas, events } = press(both, IN_A, [90, 50], init);
      expect(events).toMatchObject([['dd-move', { ids: ['a', 'b'] }]]);
      expect(canvas.selection).toEqual(both);
    }
  });

  it('takes the item out when let go in place', () => {
    const { canvas, events } = press(both, IN_A, IN_A, { metaKey: true });
    expect(events).toEqual([['dd-select', { selection: { elements: ['b'], relationships: [] } }]]);
    expect(canvas.selection.elements).toEqual(['b']);
  });

  it('does the same for a group', () => {
    const group = { elements: ['a'], relationships: [], groups: ['Team'] };
    const from = [296, 196] as const; // in its frame, off what it holds
    const dragged = press(group, from, [320, 230], { metaKey: true });
    expect(dragged.events).toMatchObject([['dd-move', { ids: ['a', 'c'] }]]);
    expect(dragged.canvas.selection).toEqual(group);
    const clicked = press(group, from, from, { metaKey: true });
    expect(clicked.canvas.selection).toMatchObject({ elements: ['a'], groups: [] });
  });
});

describe('dragging a shape into a group or out of it', () => {
  // The frame of Team is round a and b, and shop is a container below it.
  const FRAMES = `model {
  group "Team <1>" {
    a = process
    b = process
  }
  shop = system "Shop" {
    c = process
    d = process
  }
  e = process
}

view v {
  include **
  layout fixed
  pin a at 0, 0 size 100, 60
  pin b at 300, 0 size 100, 60
  pin shop at 0, 200 size 400, 160
  pin shop.c at 20, 60 size 100, 60
  pin shop.d at 260, 60 size 100, 60
  pin e at 600, 0 size 100, 60
}
`;

  /**
   * What dragging `id` from its middle to `to` in the view of `source` shows on the way, and asks
   * for when let go.
   */
  function dragged(
    id: string,
    to: readonly [number, number],
    init: PointerEventInit = {},
    source = FRAMES,
  ) {
    const session = dd.createSession(source);
    const canvas = new DiagramCanvas();
    document.body.append(canvas);
    const svg = canvas.shadowRoot!.querySelector('svg')!;
    Object.defineProperty(svg, 'getScreenCTM', { value: () => new DOMMatrix([1, 0, 0, 1, 0, 0]) });
    canvas.view = session.render('v');
    session.dispose();
    const events: [string, Record<string, unknown>][] = [];
    for (const type of ['dd-reparent', 'dd-regroup', 'dd-drop']) {
      canvas.addEventListener(type, (e) => {
        const { box: _, freeform: __, ...detail } = (e as CustomEvent).detail;
        events.push([type, detail]);
      });
    }
    const { x, y, width, height } = canvas.view!.nodes[id]!;
    const send = (type: string, on: Element, [clientX, clientY]: readonly [number, number]) =>
      on.dispatchEvent(new PointerEvent(type, { bubbles: true, clientX, clientY, ...init }));
    send('pointerdown', svg.querySelector(`.dd-node[data-id="${id}"]`)!, [
      x + width / 2,
      y + height / 2,
    ]);
    send('pointermove', svg, to);
    const overlay = svg.querySelector('.overlay')!;
    const label = overlay.querySelector('.hint-label')?.textContent;
    const outline = overlay.querySelector('.drop-into');
    send('pointerup', svg, to);
    return { events, label, outlined: outline && Number(outline.getAttribute('width')) - 6 };
  }

  it('goes into the group whose frame is under the pointer, which is outlined and named', () => {
    const { events, label, outlined } = dragged('e', [200, 30]);
    expect(events).toEqual([['dd-regroup', { id: 'e', group: 'Team <1>' }]]);
    expect(label).toBe('into group Team <1>');
    expect(outlined).toBeGreaterThan(400); // the frame's, round a and b
    // From inside a container too.
    expect(dragged('shop.c', [200, 30]).events).toEqual([
      ['dd-regroup', { id: 'shop.c', group: 'Team <1>' }],
    ]);
  });

  it('goes into a shape in the group when the pointer is on it', () => {
    const { events, label } = dragged('e', [50, 30]);
    expect(events).toEqual([['dd-reparent', { id: 'e', parent: 'a' }]]);
    expect(label).toBe('into a');
  });

  it('names the outermost of the groups it leaves', () => {
    const nested = FRAMES.replace('    b = process', '    group "Lab" {\n      b = process\n    }');
    expect(dragged('b', [700, 300], {}, nested)).toMatchObject({
      events: [['dd-regroup', { id: 'b', group: '' }]],
      label: 'out of group Team <1>',
    });
  });

  it('goes out of its group off the frame, and out of it into a container', () => {
    const { events, label, outlined } = dragged('a', [700, 300]);
    expect(events).toEqual([['dd-regroup', { id: 'a', group: '' }]]);
    expect(label).toBe('out of group Team <1>');
    expect(outlined).toBeNull();
    expect(dragged('a', [200, 340]).events).toEqual([['dd-reparent', { id: 'a', parent: 'shop' }]]);
    expect(dragged('shop.c', [700, 300])).toMatchObject({
      events: [['dd-reparent', { id: 'shop.c', parent: '' }]],
      label: 'out of shop',
    });
  });

  it('keeps its group with Ctrl or ⌘ held, and can still change containers', () => {
    for (const init of [{ ctrlKey: true }, { metaKey: true }]) {
      expect(dragged('a', [700, 300], init)).toEqual({
        events: [['dd-drop', { id: 'a' }]],
        label: undefined,
        outlined: null,
      });
      expect(dragged('e', [200, 30], init).events).toEqual([['dd-drop', { id: 'e' }]]);
      expect(dragged('a', [200, 340], init).events).toEqual([
        ['dd-reparent', { id: 'a', parent: 'shop' }],
      ]);
    }
  });

  it('only moves on the frame of its own group', () => {
    const { events, outlined } = dragged('a', [200, 30]);
    expect(events).toEqual([['dd-drop', { id: 'a' }]]);
    expect(outlined).toBeNull();
  });
});

describe('drawing a view again', () => {
  it('keeps the items that look the same, with their names and the selection', () => {
    const session = dd.createSession(TEXT);
    const canvas = new DiagramCanvas();
    document.body.append(canvas);
    const names: Record<string, string> = { a: 'First', b: 'Second' };
    canvas.nameOf = (id) => names[id] ?? id;
    canvas.view = session.render('v');
    canvas.selection = { elements: ['a'], relationships: [] };
    const item = (id: string) => canvas.shadowRoot!.querySelector(`[data-id="${id}"]`)!;
    const [a, b] = [item('a'), item('b')];
    expect(a.getAttribute('aria-selected')).toBe('true');

    session.apply({ type: 'renameElement', id: 'b', name: 'Other' });
    names.a = 'Renamed';
    names.b = 'Other';
    canvas.view = session.render('v');
    expect(item('b')).not.toBe(b);
    expect(item('b').textContent).toContain('Other');
    expect(item('b').getAttribute('aria-selected')).toBe('false');
    // Its name for the accessibility API is not in the drawing, so it is drawn again too.
    expect(item('a')).not.toBe(a);
    expect(item('a').getAttribute('aria-label')).toBe('Renamed');
    expect(item('a').getAttribute('aria-selected')).toBe('true');

    const drawn = [item('a'), item('b'), item('line')];
    names.a = 'Again';
    canvas.view = session.render('v');
    expect([item('a'), item('b'), item('line')].every((g, i) => g === drawn[i])).toBe(true);
    expect(item('a').getAttribute('aria-label')).toBe('Again');

    canvas.view = undefined;
    expect(canvas.shadowRoot!.querySelector('[data-id]')).toBeNull();
    canvas.view = session.render('v');
    expect(item('a').getAttribute('aria-label')).toBe('Again');
    session.dispose();
  });

  it('leaves alone the selection over it, and its size, when they stay', () => {
    const session = dd.createSession(TEXT);
    const canvas = new DiagramCanvas();
    document.body.append(canvas);
    const svg = canvas.shadowRoot!.querySelector('svg')!;
    Object.defineProperty(svg, 'getScreenCTM', { value: () => new DOMMatrix([1, 0, 0, 1, 0, 0]) });
    canvas.view = session.render('v');
    canvas.selection = { elements: ['a'], relationships: [] };
    const selected = svg.querySelector('.sel-node');
    expect(selected).not.toBeNull();
    const set: string[] = [];
    const setAttribute = svg.setAttribute.bind(svg);
    svg.setAttribute = (name, value) => {
      set.push(name);
      setAttribute(name, value);
    };
    // Another name of the same width of box: the drawing differs, the selection's frame does not.
    session.apply({ type: 'renameElement', id: 'b', name: 'Other' });
    canvas.view = session.render('v');
    expect(svg.querySelector('.sel-node')).toBe(selected);
    expect(set.filter((name) => ['viewBox', 'width', 'height'].includes(name))).toEqual([]);
    session.dispose();
  });
});

describe('a decoration whose text or name changes', () => {
  it('stays selected when the change is its own, unless something else was selected since', () => {
    const drawn = (note: string) => {
      const session = dd.createSession(TEXT.replace('include *', `include *\n  note "${note}"`));
      const view = session.render('v');
      session.dispose();
      return view;
    };
    const canvas = new DiagramCanvas();
    document.body.append(canvas);
    const note = { elements: [], relationships: [], decorations: [0] };
    const after = (change: () => void): Selection => {
      canvas.view = drawn('Before');
      canvas.selection = note;
      change();
      canvas.view = drawn('After');
      return canvas.selection;
    };
    expect(after(() => {}).decorations).toEqual([]);
    expect(after(() => canvas.keepWhenDrawn(0)).decorations).toEqual([0]);
    const element = { elements: ['a'], relationships: [] };
    const other = after(() => {
      canvas.keepWhenDrawn(0);
      canvas.selection = element;
    });
    expect(other).toEqual(element);
    // Kept for one drawing: what the text puts there later is another.
    canvas.selection = note;
    canvas.view = drawn('Another');
    expect(canvas.selection.decorations).toEqual([]);
  });
});

describe('an interface drawn as a row in its component', () => {
  it('stays selected, to be named in the properties, until it is gone', () => {
    const source = (lines: string) => `import "uml"
model {
  shop = uml:component "Shop"
${lines}}
view v {
  include *
  notation uml:interfacelists
}
`;
    const drawn = (text: string) => {
      const session = dd.createSession(text);
      const view = session.render('v');
      session.dispose();
      return view;
    };
    const canvas = new DiagramCanvas();
    document.body.append(canvas);
    canvas.selection = { elements: ['orders'], relationships: [] };
    canvas.view = drawn(
      source('  orders = uml:interface "IOrders"\n  shop -[uml:provides]-> orders\n'),
    );
    expect(canvas.selection.elements).toEqual(['orders']);
    // It has no outline: a selection that grows leaves it out, so Delete does not take it unseen.
    canvas
      .shadowRoot!.querySelector('.dd-node[data-id="shop"]')!
      .dispatchEvent(new PointerEvent('pointerdown', { bubbles: true, shiftKey: true }));
    expect(canvas.selection.elements).toEqual(['shop']);
    // So does one that is drawn again with it as a row.
    const lists = canvas.view!;
    canvas.view = drawn(
      source('  orders = uml:interface "IOrders"\n  shop -[uml:provides]-> orders "all"\n'),
    );
    canvas.selection = { elements: ['shop', 'orders'], relationships: [] };
    expect(canvas.selection.elements).toEqual(['shop', 'orders']);
    canvas.view = lists;
    expect(canvas.selection.elements).toEqual(['shop']);
    canvas.selection = { elements: ['orders'], relationships: [] };
    canvas.view = drawn(source(''));
    expect(canvas.selection.elements).toEqual([]);
  });
});

describe('a note on the canvas', () => {
  type At = readonly [number, number];

  /** The canvas showing TEXT with `lines` and the first of them selected, and what it asks for. */
  function shown(lines: string, { text = TEXT, algorithm = 'fixed', zoom = 1 } = {}) {
    const session = dd.createSession(
      text
        .replace('include *', `include *\n  ${lines}`)
        .replace('layout fixed', `layout ${algorithm}`),
    );
    const canvas = new DiagramCanvas();
    document.body.append(canvas);
    const svg = canvas.shadowRoot!.querySelector('svg')!;
    const matrix = new DOMMatrix([zoom, 0, 0, zoom, 0, 0]);
    Object.defineProperty(svg, 'getScreenCTM', { value: () => matrix });
    const view = session.render('v');
    session.dispose();
    canvas.view = view;
    canvas.selection = { elements: [], relationships: [], decorations: [0] };
    const events: [string, unknown][] = [];
    for (const what of ['move', 'resize', 'fit', 'attach']) {
      const type = `dd-${what}-decoration`;
      canvas.addEventListener(type, (e) => events.push([what, (e as CustomEvent).detail]));
    }
    const send = (type: string, target: Element, [x, y]: At, init: PointerEventInit = {}) =>
      target.dispatchEvent(
        new PointerEvent(type, { bubbles: true, clientX: x, clientY: y, ...init }),
      );
    /** Presses at `from` on `target`, drags to `to` and lets go; the overlay on the way. */
    const drag = (target: Element, from: At, to: At, init: PointerEventInit = {}) => {
      send('pointerdown', target, from, init);
      send('pointermove', svg, to, init);
      const overlay = svg.querySelector('.overlay')!.innerHTML;
      send('pointerup', svg, to, init);
      return overlay;
    };
    const corner = (i: number) => svg.querySelector(`.dd-resize[data-handle="${i}"]`);
    const { box } = view.decorations[0]!;
    const middle: At = [box.x + box.width / 2, box.y + box.height / 2];
    return { canvas, svg, view, box, middle, events, drag, corner };
  }

  const NOTE = 'note "N" at 20, 200 size 100, 60';

  it('is resized by its corners, the opposite one staying', () => {
    const { events, drag, corner } = shown(NOTE);
    expect(drag(corner(2)!, [120, 260], [160, 300])).toContain('size 140 × 100');
    drag(corner(0)!, [20, 200], [0, 190]);
    expect(events).toEqual([
      ['resize', { index: 0, box: { x: 20, y: 200, width: 140, height: 100 } }],
      ['resize', { index: 0, box: { x: 0, y: 190, width: 120, height: 70 } }],
    ]);
  });

  it('puts the corner on the grid where its place is written, and else sizes it in whole steps', () => {
    const at = shown('note "N" at 25, 205 size 100, 60');
    at.canvas.grid = 20;
    at.drag(at.corner(2)!, [125, 265], [163, 297]);
    expect(at.events).toEqual([
      ['resize', { index: 0, box: { x: 25, y: 205, width: 135, height: 95 } }],
    ]);
    const beside = shown('note "N" below a size 100, 60');
    const { x, y } = beside.box;
    beside.canvas.grid = 20;
    beside.drag(beside.corner(2)!, [x + 100, y + 60], [x + 138, y + 92]);
    expect(beside.events).toEqual([
      ['resize', { index: 0, box: { x, y, width: 140, height: 100 } }],
    ]);
  });

  it('is fitted to its content by a double-click on a corner', () => {
    const { events, drag, corner } = shown(NOTE);
    drag(corner(2)!, [120, 260], [120, 260]);
    drag(corner(2)!, [120, 260], [120, 260]);
    expect(events).toEqual([['fit', { index: 0 }]]);
  });

  it('is a box around elements that a drag with Shift from inside it does not select', () => {
    const { canvas, svg, drag } = shown('box "B" around a b');
    canvas.selection = { elements: ['a'], relationships: [] };
    const selected: Selection[] = [];
    canvas.addEventListener('dd-select', (e) =>
      selected.push((e as CustomEvent<{ selection: Selection }>).detail.selection),
    );
    drag(svg, [200, -5], [410, 70], { shiftKey: true });
    expect(selected[0]?.decorations).toEqual([0]); // the press alone adds it
    expect(canvas.selection.elements).toEqual(['a', 'b']);
    expect(canvas.selection.decorations ?? []).toEqual([]);
  });

  it('has no corners as a box around elements, or beside another selected item', () => {
    expect(shown('box "B" around a b').corner(0)).toBeNull();
    expect(shown('box "B" at 0, 100 size 90, 90').corner(0)).not.toBeNull();
    const { canvas, corner } = shown(NOTE);
    canvas.selection = { elements: ['a'], relationships: [], decorations: [0] };
    expect(corner(0)).toBeNull();
  });

  it('is attached to the side of the element it is dropped on', () => {
    const { svg, middle, events, drag } = shown(NOTE);
    const overlay = drag(svg, middle, [390, 30]);
    expect(overlay).toContain('right of b');
    expect(overlay).toContain('drop-into');
    expect(events).toEqual([['attach', { index: 0, element: 'b', side: 'right-of' }]]);
  });

  it('is put down on an element with Ctrl or ⌘ held, and beside it without', () => {
    const { svg, middle, events, drag } = shown(NOTE);
    drag(svg, middle, [390, 30], { ctrlKey: true });
    drag(svg, middle, [390, 130]);
    expect(events).toEqual([
      ['move', { index: 0, at: { x: 340, y: 0 } }],
      ['move', { index: 0, at: { x: 340, y: 100 } }],
    ]);
  });

  it('stays selected, or is added, when ⌘ or Shift is held from the press of a drag', () => {
    const { canvas, svg, middle, events, drag, corner } = shown(NOTE);
    drag(svg, middle, [390, 30], { metaKey: true });
    expect(events).toEqual([['move', { index: 0, at: { x: 340, y: 0 } }]]);
    expect(canvas.selection.decorations).toEqual([0]);
    expect(corner(0)).not.toBeNull();
    // With no drag it takes it out.
    drag(svg, middle, middle, { metaKey: true });
    expect(canvas.selection.decorations).toEqual([]);
    canvas.selection = { elements: ['a'], relationships: [] };
    drag(svg, middle, [390, 130], { shiftKey: true });
    expect(canvas.selection).toMatchObject({ elements: ['a'], decorations: [0] });
  });

  it('goes to a container within 12 pixels of its border at any zoom', () => {
    // Drawn twice as large, 12 pixels are 6 units.
    const text = TEXT.replace('b = process', 'b = process\n  shop = container { c = process }');
    for (const [zoom, inside, attached] of [
      [1, 10, true],
      [2, 10, false],
      [2, 5, true],
    ] as const) {
      const { svg, view, middle, events, drag } = shown(NOTE, { text, zoom });
      const b = view.nodes.shop!;
      const screen = ([x, y]: At): At => [x * zoom, y * zoom];
      drag(svg, screen(middle), screen([b.x + inside, b.y + b.height - 20]));
      expect(events).toMatchObject([
        attached ? ['attach', { element: 'shop', side: 'left-of' }] : ['move', { index: 0 }],
      ]);
    }
  });

  it('has corners and sides in a sequence view too, and no arrow to draw', () => {
    const { canvas, svg, view, middle, events, drag, corner } = shown('note "N"', {
      algorithm: 'sequence',
    });
    expect(view.sequence).toBeDefined();
    expect(corner(2)).not.toBeNull();
    expect(svg.querySelector('.dd-handle')).toBeNull();
    const { a } = view.nodes;
    drag(svg, middle, [a!.x + 2, a!.y + a!.height / 2]);
    expect(events).toEqual([['attach', { index: 0, element: 'a', side: 'left-of' }]]);
    expect(canvas.fittable).toBe(0);
  });

  it('is what Size to fit takes, unless it is a box or not alone', () => {
    const { canvas } = shown(NOTE);
    expect(canvas.fittable).toBe(0);
    canvas.selection = { elements: ['a'], relationships: [], decorations: [0] };
    expect(canvas.fittable).toBeUndefined();
    expect(shown('box "B" at 0, 100 size 90, 90').canvas.fittable).toBeUndefined();
    expect(shown('box "B" around a b').canvas.fittable).toBeUndefined();
  });

  it('stays free as a box at a place, which goes beside nothing', () => {
    const { svg, middle, events, drag } = shown('box "B" at 20, 200 size 100, 60');
    drag(svg, middle, [390, 30]);
    expect(events).toEqual([['move', { index: 0, at: { x: 340, y: 0 } }]]);
  });
});

describe('what the properties read of the drawing', () => {
  it('is the box of a note, and what it is drawn with', () => {
    const session = dd.createSession(
      TEXT.replace(
        'include *',
        'include *\n  note "Hi" at 10, 200 { strokeWidth 3 fill "#ffeecc" }\n  box around a',
      ),
    );
    const canvas = new DiagramCanvas();
    document.body.append(canvas);
    canvas.view = session.render('v');
    session.dispose();
    const { box, look } = canvas.drawnDecoration(0);
    expect(box).toMatchObject({ x: 10, y: 200 });
    expect(look).toMatchObject({ fill: '#ffeecc', strokeWidth: '3' });
    expect(Object.keys(look).sort()).toEqual([
      'fill',
      'fontColor',
      'fontSize',
      'stroke',
      'strokeWidth',
    ]);
    expect(canvas.drawnDecoration(1).look.fill).toBeUndefined();
    expect(canvas.drawnDecoration(5)).toEqual({ look: {} });
    expect(canvas.boxes.a).toEqual({ x: 0, y: 0, width: 100, height: 60 });
  });
});
