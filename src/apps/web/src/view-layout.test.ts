import { afterEach, describe, expect, it } from 'vitest';
import { loadDiaDraw, type Operation, type Session } from '@diadraw/wasm';
import type { LayoutField } from './view-layout';
import {
  containerFlow,
  flowOperation,
  layoutChoice,
  LAYOUTS,
  layoutOperation,
  viewLayout,
} from './view-layout';

const dd = await loadDiaDraw();

const MODEL = `model {
  a = process "A"
  shop = system "Shop" {
    web = container "Web" {
      page = component "Page"
      cart = component "Cart"
      page -> cart
    }
    db = container "Orders"
    web -> db
  }
  a -> shop.web
  login = scenario "Log in" {
    a -> shop.web "hello"
  }
}
`;

let session: Session;
afterEach(() => session.dispose());

/** A session on the model and a view `v` with `body` in it. */
function open(body = '', head = 'view v') {
  session = dd.createSession(`${MODEL}${head} {\n  include *\n${body}}\n`);
}

const model = () => session.state().model;
const warnings = () => session.state().diagnostics.map((d) => d.message);

/** The view's lines after `include *`, once an operation is applied as the app applies it. */
function applied(op: Operation | undefined): string[] {
  expect(op).toBeDefined();
  expect(session.apply(op!).minimal).toBe(true);
  return session.source
    .slice(session.source.indexOf('  include *\n') + 12)
    .split('\n')
    .map((line) => line.trim())
    .filter((line) => line && line !== '}');
}

const layout = (field: LayoutField, text: string) =>
  applied(layoutOperation(model(), 'v', field, text));
const flow = (element: string, text: string) => applied(flowOperation(model(), 'v', element, text));
const flowOf = (element: string) => containerFlow(model(), session.render('v'), element);

describe("a view's layout", () => {
  it('offers the layouts the core knows', () => {
    open('  layout circular\n');
    const known = /known: ([^)]+)/.exec(warnings().join())![1]!.split(', ');
    expect(LAYOUTS.map((l) => l.algorithm)).toEqual(known);
  });

  it('writes the algorithm, the direction and the spacing on one line', () => {
    open();
    expect(viewLayout(model(), 'v')).toEqual({
      view: 'v',
      options: { algorithm: 'layered', direction: 'down' },
      scenario: false,
    });
    expect(layout('algorithm', 'tree')).toEqual(['layout tree']);
    expect(layout('direction', 'right')).toEqual(['layout tree direction right']);
    expect(layout('spacing', ' 50 ')).toEqual(['layout tree direction right spacing 50']);
    expect(layout('spacing', '')).toEqual(['layout tree direction right']);
    expect(layout('direction', 'down')).toEqual(['layout tree']);
    expect(layout('algorithm', 'layered')).toEqual([]);
  });

  it('keeps the direction and the spacing while layouts are tried', () => {
    open('  layout direction right spacing 50\n');
    expect(layout('algorithm', 'radial')).toEqual(['layout radial direction right spacing 50']);
    expect(layout('algorithm', 'layered')).toEqual(['layout direction right spacing 50']);
    expect(warnings()).toEqual([]);
  });

  it('drops them for a sequence, which warns about both', () => {
    open('  layout layered direction right spacing 50\n', 'view v of login');
    expect(viewLayout(model(), 'v')!.scenario).toBe(true);
    expect(layout('algorithm', 'sequence')).toEqual([]);
    expect(warnings()).toEqual([]);
    expect(layout('algorithm', 'layered')).toEqual(['layout layered']);
  });

  it('changes nothing for a value it has already, and refuses what is not one', () => {
    open('  layout tree direction right spacing 50\n');
    expect(layoutOperation(model(), 'v', 'algorithm', 'tree')).toBeUndefined();
    expect(layoutOperation(model(), 'v', 'direction', 'right')).toBeUndefined();
    expect(layoutOperation(model(), 'v', 'spacing', '50')).toBeUndefined();
    expect(layoutOperation(model(), 'gone', 'spacing', '40')).toBeUndefined();
    expect(() => layoutOperation(model(), 'v', 'algorithm', 'circular')).toThrow('not a layout');
    expect(() => layoutOperation(model(), 'v', 'direction', 'north')).toThrow('not a direction');
    expect(() => layoutOperation(model(), 'v', 'spacing', '-5')).toThrow('0 or more');
    expect(() => layoutOperation(model(), 'v', 'spacing', 'wide')).toThrow('0 or more');
  });

  it('takes a name DiaDraw does not know for the layered layout it is drawn with', () => {
    open('  layout circular direction right\n');
    expect(layoutChoice('circular').algorithm).toBe('layered');
    expect(layout('direction', 'up')).toEqual(['layout circular direction up']);
    expect(layout('algorithm', 'layered')).toEqual(['layout direction up']);
  });

  it('writes out a view the text does not have yet', () => {
    session = dd.createSession(MODEL.replace(/ {2}login[\s\S]*?\n {2}\}\n/, ''));
    const id = Object.keys(model().views)[0]!;
    session.apply(layoutOperation(model(), id, 'direction', 'right')!);
    expect(session.source).toContain(`view ${id} {`);
    expect(session.source).toContain('layout direction right');
  });
});

describe("a container's own direction", () => {
  it('is there for what a layered view draws with something inside', () => {
    open();
    expect(flowOf('shop')).toEqual({ around: 'down', read: true });
    expect(flowOf('shop.web')).toEqual({ around: 'down', read: true });
    expect(flowOf('shop.db')).toBeUndefined();
    expect(flowOf('a')).toBeUndefined();
  });

  it('is not there for what the view is of, which the view itself flows', () => {
    open('  include shop.web.page shop.web.cart\n', 'view v of shop');
    expect(flowOf('shop')).toBeUndefined();
    expect(flowOf('shop.web')).toEqual({ around: 'down', read: true });
  });

  it('writes, changes and removes its line, and reaches the containers inside', () => {
    open('  layout direction up\n');
    expect(flow('shop', 'right')).toEqual([
      'layout direction up',
      'layout of shop direction right',
    ]);
    expect(warnings()).toEqual([]);
    expect(flowOf('shop')).toEqual({ own: 'right', around: 'up', read: true });
    expect(flowOf('shop.web')).toEqual({ around: 'right', read: true });
    expect(flowOperation(model(), 'v', 'shop', 'right')).toBeUndefined();
    expect(flow('shop', 'left')).toEqual(['layout direction up', 'layout of shop direction left']);
    expect(flow('shop', '')).toEqual(['layout direction up']);
    expect(flowOperation(model(), 'v', 'shop', '')).toBeUndefined();
  });

  it('reads the last of several lines, changes that one and removes them all', () => {
    const lines = '  layout of shop direction right\n  layout of shop direction up\n';
    open(lines);
    expect(flowOf('shop')!.own).toBe('up');
    expect(flow('shop', 'left')).toEqual([
      'layout of shop direction right',
      'layout of shop direction left',
    ]);
    expect(flow('shop', '')).toEqual([]);
  });

  it('is shown where the view does not read it, so that it can be cleared', () => {
    open('  layout tree direction up\n  layout of shop direction right\n');
    expect(warnings()).toHaveLength(1);
    expect(flowOf('shop')).toEqual({ own: 'right', around: 'up', read: false });
    expect(flowOf('shop.web')).toBeUndefined();
    expect(flow('shop', '')).toEqual(['layout tree direction up']);
    expect(warnings()).toEqual([]);
    expect(flowOf('shop')).toBeUndefined();
  });
});
