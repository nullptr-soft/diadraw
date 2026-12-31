import { mkdirSync, mkdtempSync, readdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { pathToFileURL } from 'node:url';
import { beforeAll, describe, expect, it } from 'vitest';
import type {
  DiaDraw,
  JsonRpcMessage,
  ScriptShell,
  SessionChange,
  SourceUpdate,
  StepGesture,
} from './index.js';
import { DiaDrawError, loadDiaDraw } from './index.js';
import { nodeFileSystem } from './node.js';

const corpus = (name: string) =>
  readFileSync(new URL(`../../../corpus/${name}`, import.meta.url), 'utf8');

let dd: DiaDraw;
beforeAll(async () => {
  dd = await loadDiaDraw();
});

describe('@diadraw/wasm', () => {
  it('runs under a CSP without unsafe-eval: the generated glue never evaluates strings', () => {
    // The web app's policy allows 'wasm-unsafe-eval' only (apps/web/src/csp.ts). Embind generates
    // its call wrappers with `new Function` unless linked with -sDYNAMIC_EXECUTION=0.
    const glue = readFileSync(new URL('core/diadraw.mjs', import.meta.url), 'utf8');
    expect(glue).not.toMatch(/\bnew Function\b|(?<![.\w])eval\(/);
  });

  it("gives a kind's compartments their names, and those with options as objects", () => {
    const { model } = dd.parse(
      'kind k = process {\n  compartment a "A" { keepEmpty true }\n  compartment b\n' +
        '  compartment c "" { placement corner }\n}\n',
    );
    expect(model.kinds?.[0]?.compartments).toEqual([
      { name: 'a', title: 'A', keepEmpty: true },
      'b',
      { name: 'c', title: '', placement: 'corner' },
    ]);
  });

  it('parses, and prints text that parses back to the same model', () => {
    const source = corpus('c4-02-banking.draw');
    const parsed = dd.parse(source);
    expect(parsed.diagnostics).toEqual([]);
    expect(Object.keys(parsed.model.elements).length).toBeGreaterThan(5);
    expect(parsed.operations.length).toBeGreaterThan(5);
    const printed = dd.print(parsed.model);
    expect(dd.parse(printed).model).toEqual(parsed.model);
    expect(dd.print(dd.parse(printed).model)).toBe(printed);
  });

  it('formats text with an indent size, keeping comments', () => {
    const source = 'model {\n// "😀"\na=process\n}\n';
    expect(dd.formatSource(source)).toBe('model {\n  // "😀"\n  a = process\n}\n');
    expect(dd.formatSource(source, { indentSize: 4 })).toBe(
      'model {\n    // "😀"\n    a = process\n}\n',
    );
  });

  it('removes import properties, with edits in UTF-16 offsets', () => {
    const source = 'model {\n  a = process "😀" prop "drawio.id" "2" prop "owner" "ops"\n}\n';
    const { edits, removed } = dd.removeImportProperties(source);
    expect(removed).toBe(1);
    expect(edits).toHaveLength(1);
    const [edit] = edits;
    expect(source.slice(0, edit!.from) + edit!.insert + source.slice(edit!.to)).toBe(
      'model {\n  a = process "😀" prop "owner" "ops"\n}\n',
    );
    expect(dd.removeImportProperties('model {\n}\n')).toEqual({ edits: [], removed: 0 });
  });

  describe('exportPdf', () => {
    const inter = readFileSync(new URL('../../../assets/fonts/Inter.ttc', import.meta.url));
    const svg = (label: string) =>
      dd.renderSvg(
        dd.parse(`model {\n  a = process "${label}"\n}\nview v { include * }\n`).model,
        'v',
      );
    const latin1 = (bytes: Uint8Array) => Buffer.from(bytes).toString('latin1');

    it('writes a page for each view, and asks the host for what it cannot draw', async () => {
      const drawn: string[] = [];
      const pdf = await dd.exportPdf([svg('Замовлення'), svg('订单')], {
        inter,
        draw: async (picture) => {
          drawn.push(picture.svg);
          return { width: 2, height: 1, data: new Uint8ClampedArray(8).fill(200) };
        },
      });
      expect(latin1(pdf)).toMatch(/^%PDF-1\.4.*\/Count 2 .*%%EOF\n$/s);
      expect(latin1(pdf)).toContain('+Inter-SemiBold');
      expect(latin1(pdf)).toContain('/Subtype /Image');
      expect(drawn).toHaveLength(1);
      expect(drawn[0]).toContain('订单');
    });

    it('draws what it can where the host draws no picture', async () => {
      const pdf = await dd.exportPdf([svg('订单')], { inter, draw: async () => undefined });
      expect(latin1(pdf)).not.toContain('/Subtype /Image');
    });

    it('throws why it cannot', async () => {
      const draw = () => Promise.reject(new Error('no canvas'));
      await expect(dd.exportPdf([], { inter, draw })).rejects.toThrow(DiaDrawError);
      await expect(dd.exportPdf(['<svg/>'], { inter, draw })).rejects.toThrow(DiaDrawError);
      await expect(
        dd.exportPdf([svg('a')], { inter: new Uint8Array([1, 2]), draw }),
      ).rejects.toThrow('font');
      await expect(dd.exportPdf([svg('订单')], { inter, draw })).rejects.toThrow('no canvas');
    });
  });

  it('groups elements before lines when asked', () => {
    const source = 'model {\n  a -> b\n  a = process\n  b = process\n}\n';
    expect(dd.formatSource(source)).toBe(source);
    expect(dd.formatSource(source, { group: true })).toBe(
      'model {\n  a = process\n  b = process\n\n  a -> b\n}\n',
    );
  });

  it('reports syntax errors with UTF-16 lines and columns', () => {
    const { diagnostics } = dd.parse('model {\n  ö = process "😀" ]\n}\n');
    expect(diagnostics.length).toBeGreaterThan(0);
    expect(diagnostics[0]).toMatchObject({ severity: 'error', line: 2 });
  });

  it('finds foldable blocks, in UTF-16 offsets', () => {
    const source = 'model {\n  s = system "😀" {\n    a = process\n  }\n}\n';
    const folds = dd.foldRanges(source);
    expect(folds.map((f) => [f.startLine, f.endLine])).toEqual([
      [0, 3],
      [1, 2],
    ]);
    expect(source.slice(folds[1]!.from, folds[1]!.to)).toBe('\n    a = process');
  });

  it("lists the web's named colours with their hex, in name order", () => {
    const names = Object.keys(dd.namedColors);
    expect(names).toHaveLength(148);
    expect(names[0]).toBe('aliceblue');
    expect(dd.namedColors.forestgreen).toBe('#228b22');
    expect(Object.isFrozen(dd.namedColors)).toBe(true);
  });

  it('patches text minimally, in UTF-16 offsets', () => {
    const source = 'model {\n  a = process "Ünïcödé 😀"\n  b = process\n}\n';
    const ours = dd.updateSource(source, { type: 'renameElement', id: 'b', name: 'Bé' });
    expect(ours.source).toBe('model {\n  a = process "Ünïcödé 😀"\n  b = process "Bé"\n}\n');
    expect(ours.minimal).toBe(true);
    let patched = source;
    for (const e of [...ours.edits].sort((x, y) => y.from - x.from)) {
      patched = patched.slice(0, e.from) + e.insert + patched.slice(e.to);
    }
    expect(patched).toBe(ours.source);
    expect(ours.model.elements.b?.name).toBe('Bé');
  });

  it('refuses invalid operations with a DiaDrawError', () => {
    expect(() =>
      dd.updateSource('model { a = process }', { type: 'removeElement', id: 'zz' }),
    ).toThrow(DiaDrawError);
  });

  it('renders every view of the sample documents as standalone SVG', () => {
    const files = readdirSync(new URL('../../../corpus/', import.meta.url)).filter((f) =>
      f.endsWith('.draw'),
    );
    expect(files.length).toBeGreaterThan(4);
    for (const file of files.sort()) {
      const session = dd.createSession(corpus(file));
      const { model, views } = session.state();
      for (const { id } of views) {
        const svg = dd.renderSvg(model, id);
        expect(svg).toMatch(/^<svg [^>]*xmlns="http:\/\/www.w3.org\/2000\/svg"/);
        expect(svg).toMatchSnapshot(`${file} ${id}`);
      }
      session.dispose();
    }
  });
});

describe('Session', () => {
  const SOURCE =
    'model {\n  b = process "B"   // start\n  c = process "C"\n  b -> c\n}\n\nview v {\n  include *\n  pin c below b\n}\n';

  it('renders a view and reports its geometry', () => {
    const s = dd.createSession(SOURCE);
    const r = s.render('v');
    expect(r.content).toContain('data-id="b"');
    expect(Object.keys(r.nodes).sort()).toEqual(['b', 'c']);
    expect(r.relationships).toEqual(['b->c']);
    s.dispose();
  });

  it('turns gestures into text updates and keeps comments', () => {
    const s = dd.createSession(SOURCE);
    const b = s.render('v').nodes.b!;
    const moved = s.drop('v', 'c', { ...b, x: b.x + 400 });
    expect(moved?.source).toContain('  align b c\n');
    const created = s.create('decision');
    expect(created.id).toBe('decision1');
    expect(s.connect('decision1', 'b', 'back').source).toContain('decision1 -> b "back"');
    const removed = s.remove({ elements: ['c'], relationships: [] });
    expect(removed?.source).not.toContain('c = process');
    expect(s.source).toContain('// start');
    expect(s.state().views.map((v) => v.id)).toEqual(['v']);
    s.dispose();
    expect(() => s.state()).toThrow(DiaDrawError);
  });

  it('says which line the parts a notation draws are of', () => {
    const s = dd.createSession(`import "er"
model {
  a = er:entity "A" {
    id = er:attribute "Id" key true
  }
  b = er:entity "B"
  owns = a -[er:relates]-> b "owns"
}
view v {
  include *
  notation er:chen
}
`);
    const { ends } = s.render('v');
    const parts = Object.entries(ends).map(([id, { partOf }]) => [id, partOf]);
    expect(Object.fromEntries(parts)).toEqual({
      '~owns:source': 'owns',
      '~owns:target': 'owns',
      '~a.id': '',
    });
    expect(() => s.connect('b', { relationship: '~a.id' })).toThrow(/the text has nothing there/);
    expect(s.connect('b', { relationship: '~owns:source' }).source).toContain('\n  b -> owns\n');
    expect(() => s.reconnect('b->owns', 'source', { relationship: '~owns:target' })).toThrow(
      /two ends of a line cannot be on the same line/,
    );
    s.dispose();
  });

  it('ends a line on a line, which takes a name when it has none', () => {
    const s = dd.createSession(`model {
  a = process
  b = process
  c = process
  a -> b "calls"
  known = b -> a
  c -> a
}
view v {
  include *
}
`);
    const update = s.connect('c', { relationship: 'a->b' }, 'checks');
    expect(update.source).toContain('  calls = a -> b "calls"\n');
    expect(update.source).toContain('  c -> calls "checks"\n');
    expect(update.minimal).toBe(true);
    expect(update.renamedLines).toEqual([{ from: 'a->b', to: 'calls' }]);
    // Each end is on an element or on a line.
    expect(s.render('v').ends['c->calls']).toEqual({
      source: 'c',
      target: '',
      targetLine: 'calls',
    });
    expect(s.render('v').ends['c->a']).toEqual({ source: 'c', target: 'a' });
    const moved = s.reconnect('c->a', 'target', { relationship: 'known' });
    expect(moved?.id).toBe('c->known');
    expect(moved?.update.renamedLines).toBeUndefined();
    expect(s.source).toContain('  c -> known\n');
    expect(s.reconnect('c->known', 'target', { relationship: 'known' })).toBeUndefined();
    expect(s.reconnect('c->known', 'target', 'a')?.id).toBe('c->a');
    const before = s.source;
    expect(() => s.connect('c', { relationship: 'gone' })).toThrow(/not found/);
    expect(() => s.reconnect('calls', 'source', { relationship: 'c->calls' })).toThrow(
      /cannot end on itself or on a line that ends on it/,
    );
    expect(s.source).toBe(before);
    s.dispose();
  });

  it('lists the decorations drawn, moves them and removes them', () => {
    const s = dd.createSession(
      'model {\n  a = process "A"\n  b = process "B"\n}\n\nview v {\n  include *\n  note "On A" below a // why\n  box "Both" around a b\n  legend\n}\n',
    );
    const drawn = s.render('v').decorations;
    expect(drawn.map((d) => [d.index, d.front, d.movable, d.name])).toEqual([
      [0, true, true, 'On A'],
      [1, false, false, 'Both'],
      [2, true, true, 'Legend'],
    ]);
    const moved = s.moveDecoration('v', 0, { x: 120.4, y: -39.6 });
    expect(moved?.minimal).toBe(true);
    expect(s.source).toContain('  note "On A" at 120, -40 // why\n');
    expect(s.moveDecoration('v', 1, { x: 0, y: 0 })).toBeUndefined();
    expect(() => s.moveDecoration('v', 7, { x: 0, y: 0 })).toThrow(DiaDrawError);
    // A corner dragged: its size, and its corner while it is at a point.
    s.resizeDecoration('v', 0, { x: 100, y: -40, width: 180.4, height: 60 });
    expect(s.source).toContain('  note "On A" at 100, -40 size 180, 60 // why\n');
    expect(s.render('v').decorations.map((d) => d.pinned)).toEqual([true, false, false]);
    // Dropped on an element, its size stays.
    s.attachDecoration('v', 0, 'b', 'right-of');
    expect(s.source).toContain('  note "On A" right of b size 180, 60 // why\n');
    expect(s.render('v').decorations[0]).toMatchObject({
      pinned: false,
      follows: ['b'],
      box: { width: 180, height: 60 },
    });
    expect(s.attachDecoration('v', 0, 'b', 'right-of')).toBeUndefined();
    expect(() => s.attachDecoration('v', 0, 'nope', 'below')).toThrow(DiaDrawError);
    expect(() => s.attachDecoration('v', 0, 'b', 'over' as 'below')).toThrow(DiaDrawError);
    s.fitDecoration('v', 0);
    expect(s.source).toContain('  note "On A" right of b // why\n');
    expect(s.fitDecoration('v', 0)).toBeUndefined();
    s.resizeDecoration('v', 2, { x: 0, y: 0, width: 240, height: 120 });
    expect(s.source).toContain('  legend size 240, 120\n');
    expect(s.resizeDecoration('v', 1, { x: 0, y: 0, width: 9, height: 9 })).toBeUndefined();
    const removed = s.remove({ elements: [], relationships: [], decorations: [2, 1] }, 'v');
    expect(removed?.minimal).toBe(true);
    expect(s.source).not.toContain('legend');
    expect(s.source).not.toContain('box "Both"');
    expect(s.source).toContain('// why');
    s.dispose();
  });

  it('resizes nodes and moves bend points in fixed views', () => {
    const s = dd.createSession(
      'model {\n  a = process "A"\n  b = process "B"\n  pay = a -> b\n}\n\nview v {\n  include *\n  layout fixed\n  pin a at 0, 0  // left\n}\n',
    );
    expect(s.render('v').algorithm).toBe('fixed');
    const resized = s.resize('v', 'a', { x: 0, y: 0, width: 140.4, height: 60 });
    expect(resized?.minimal).toBe(true);
    expect(s.source).toContain('  pin a at 0, 0 size 140, 60  // left\n');
    expect(s.resize('v', 'a', { x: 0, y: 0, width: 140, height: 60 })).toBeUndefined();
    s.fit('v', ['a']);
    expect(s.source).toContain('  pin a at 0, 0  // left\n');
    expect(s.fit('v', ['a'])).toBeUndefined();
    s.resize('v', 'a', { x: 0, y: 0, width: 140, height: 60 });
    s.reroute('v', 'pay', [{ x: 100, y: 120 }]);
    expect(s.source).toContain('route pay via 100, 120\n}');
    expect(s.render('v').edges.pay!.points[1]).toEqual({ x: 100, y: 120 });
    s.reroute('v', 'pay', []);
    expect(s.source).not.toContain('route');
    s.fixEnd('v', 'pay', 'target', { x: 0, y: 0.25 });
    expect(s.source).toContain('route pay to 0, 0.25\n}');
    expect(s.fixEnd('v', 'pay', 'target', { x: 0, y: 0.25 })).toBeUndefined();
    expect(() => s.fixEnd('v', 'pay', 'source', { x: 2, y: 0 })).toThrow(DiaDrawError);
    s.fixEnd('v', 'pay', 'target', undefined);
    expect(s.source).not.toContain('route');
    expect(s.render('v').outlines).toEqual({});
    expect(s.render('v').placedEnds).toEqual({});
    // An end at a port, and both of a line that starts on a line, have no place to fix.
    const placed = dd.createSession(
      'model {\n  a = process {\n    p = port\n  }\n  d = decision\n  x = a.p -> d\n  z = a -> d\n  y = z -> d\n}\n\nview v {\n  include *\n  layout fixed\n}\n',
    );
    expect(placed.render('v').placedEnds).toEqual({ x: ['source'], y: ['source', 'target'] });
    expect(placed.render('v').outlines).toEqual({ d: 'rhombus' });
    placed.dispose();
    // Views laid out automatically keep only the size.
    const laidOut = dd.createSession(SOURCE);
    laidOut.resize('v', 'b', { x: 0, y: 0, width: 90, height: 40 });
    expect(laidOut.source).toContain('size b 90, 40');
    laidOut.dispose();
    s.dispose();
  });

  it('moves several elements as one change', () => {
    const s = dd.createSession(
      'model {\n  a = process "A"\n  b = process "B"\n  c = process "C"\n}\n\nview v {\n  include *\n  layout fixed\n  pin a at 0, 0\n  pin b at 200, 0\n  pin c at 400, 0\n}\n',
    );
    const update = s.move('v', ['a', 'b'], { x: 10, y: 20 });
    expect(update).toBeDefined();
    expect(s.source).toContain('  pin a at 10, 20\n  pin b at 210, 20\n  pin c at 400, 0\n');
    expect(s.move('v', ['a'], { x: 0, y: 0 })).toBeUndefined();
    expect(() => s.move('v', 'a' as unknown as string[], { x: 1, y: 1 })).toThrow(DiaDrawError);
    expect(() => s.move('v', ['a'], { x: NaN, y: 0 })).toThrow(DiaDrawError);
    expect(s.source).not.toContain('null');
    s.dispose();
  });

  it('edits a relationship from an inspector, renaming it with its routes', () => {
    const s = dd.createSession(SOURCE + 'view w {\n  include *\n  route b -> c via 1, 2\n}\n');
    const r = s.state().model.relationships['b->c']!;
    const named = s.updateRelationship({ ...r, label: 'next', kind: 'async' }, 'step');
    expect(named.id).toBe('step');
    expect(named.update?.source).toContain('  step = b ->> c "next"\n');
    expect(named.update?.source).toContain('route step via 1, 2');
    expect(named.update?.source).toContain('// start');
    const step = s.state().model.relationships.step!;
    expect(s.updateRelationship(step, 'step')).toEqual({ id: 'step', update: undefined });
    expect(() => s.updateRelationship(step, 'not a name')).toThrow(DiaDrawError);
    const unnamed = s.updateRelationship(step);
    expect(unnamed.id).toBe('b->c');
    expect(unnamed.update?.source).toContain('  b ->> c "next"\n');
    s.dispose();
  });

  it('says what the text declares at an offset, and where, without parsing again', () => {
    const text =
      '// 😀\r\nmodel {\r\n  app = system {\r\n    child = container\r\n    db = container\r\n    child -> db "Ä"\r\n  }\r\n}\r\nview v {\r\n  include *\r\n}\r\n';
    const s = dd.createSession(text);
    const at = (what: string) => s.declaredAt(text.indexOf(what));
    expect(at('container')).toEqual({ element: 'app.child' });
    expect(at('system')).toEqual({ element: 'app' });
    expect(at('"Ä"')).toEqual({ line: 'app.child->app.db' });
    expect(at('include')).toEqual({ view: 'v' });
    expect(s.declaredAt(0)).toEqual({});
    expect([-1, Number.NaN, Infinity].map((offset) => s.declaredAt(offset))).toEqual([{}, {}, {}]);
    expect(s.sourceMap()).toEqual(dd.parse(text).sourceMap);
    // After a change, of the new text.
    s.setSource(text.replace('// 😀\r\n', ''));
    expect(s.sourceMap()).toEqual(dd.parse(s.source).sourceMap);
    s.dispose();
  });

  it('says where the style blocks and the theme statements are', () => {
    // The emoji is two UTF-16 units, and the offsets count them.
    const text =
      '// 😀\ntheme dark\nstyle database {\n  fill teal\n}\nstyle tag "old" { dashed true }\n' +
      'model { a = database tag "old" }\nview plain { include * }\n' +
      'view light {\n  include *\n  theme default\n}\n';
    const { model, sourceMap, diagnostics } = dd.parse(text);
    expect(diagnostics).toEqual([]);
    const at = (span: { from: number; to: number } | undefined) =>
      span && text.slice(span.from, span.to);
    expect(at(sourceMap.theme)).toBe('theme dark');
    // One entry per rule of the model, in its order.
    expect(model.styles?.map((rule) => rule.kind ?? rule.tag)).toEqual(['database', 'old']);
    expect(sourceMap.styles?.map((s) => [at(s.decl), at(s.selector), at(s.body)])).toEqual([
      ['style database {\n  fill teal\n}', 'database', '{\n  fill teal\n}'],
      ['style tag "old" { dashed true }', 'tag "old"', '{ dashed true }'],
    ]);
    expect(at(sourceMap.views.light?.theme)).toBe('theme default');
    expect(sourceMap.views.plain).toBeDefined();
    expect(sourceMap.views.plain?.theme).toBeUndefined();
    // A session says the same of its text.
    const s = dd.createSession(text);
    expect(s.sourceMap()).toEqual(sourceMap);
    s.dispose();
    // A document without them has no such keys.
    const plain = dd.parse('model { a = process }\nview v { include * }\n').sourceMap;
    expect(plain.styles).toBeUndefined();
    expect(plain.theme).toBeUndefined();
  });

  it('says where each step of a scenario is, those in a frame too', () => {
    // The emoji is two UTF-16 units, and the offsets count them.
    const text =
      '// 😀\nmodel {\n  a = person\n  b = system\n  s = scenario {\n    a -> b "one"\n' +
      '    opt "late" {\n      b --> a "two"\n    }\n  }\n  t = scenario { }\n}\nview v of s { }\n';
    const { model, sourceMap, diagnostics } = dd.parse(text);
    expect(diagnostics).toEqual([]);
    const at = (span: { from: number; to: number } | undefined) =>
      span && text.slice(span.from, span.to);
    const steps = sourceMap.scenarios?.s?.steps;
    expect(steps).toHaveLength(model.scenarios?.[0]?.steps.length ?? 0);
    expect(steps?.map((step) => at(step.decl))).toEqual([
      'a -> b "one"',
      'opt "late" {\n      b --> a "two"\n    }',
    ]);
    expect(steps?.map((step) => at(step.head))).toEqual([undefined, 'opt "late"']);
    expect(steps?.[0]?.sections).toBeUndefined();
    expect(steps?.[1]?.sections?.map((s) => s.map((step) => at(step.decl)))).toEqual([
      ['b --> a "two"'],
    ]);
    expect(sourceMap.scenarios?.t).toBeDefined();
    expect(sourceMap.scenarios?.t?.steps).toBeUndefined();
  });

  it('renames an element and every reference to it', () => {
    const text =
      'model {\n  shop = system {\n    web = container\n    db = container "Orders"\n    web -> db\n  }\n  me = person "Ä"\n  me -> shop.web // buys\n}\n\nview v {\n  include *\n  layout fixed\n  route shop.web -> shop.db via 1, 2\n}\n';
    const s = dd.createSession(text);
    // Offsets count UTF-16 units, as the text editor does; `Ä` before it does not shift them.
    expect(s.elementAt(text.indexOf('shop.web //') + 6)).toBe('shop.web');
    expect(s.elementAt(text.indexOf('shop.web //') + 1)).toBe('shop');
    expect(s.elementAt(text.indexOf('container'))).toBeUndefined();
    const renamed = s.renameElement('shop.web', ' store ');
    expect(renamed.id).toBe('shop.store');
    expect(renamed.update?.minimal).toBe(true);
    expect(renamed.update?.source).toContain('    store = container\n');
    expect(renamed.update?.source).toContain('    store -> db\n');
    expect(renamed.update?.source).toContain('  me -> shop.store // buys\n');
    expect(renamed.update?.source).toContain('route shop.store -> shop.db via 1, 2');
    // Without a label, the name follows the id.
    expect(s.state().model.elements['shop.store']?.name).toBe('store');
    expect(s.renameElement('shop.store', 'store')).toEqual({ id: 'shop.store', update: undefined });
    expect(() => s.renameElement('shop.store', 'db')).toThrow(DiaDrawError);
    expect(() => s.renameElement('shop.store', '9x')).toThrow(DiaDrawError);
    s.dispose();
  });

  it('moves an element into another container and out again', () => {
    const text =
      'model {\n  shop = system {\n    web = container\n  }\n  edge = system\n  me = person\n  me -> shop.web\n}\n\nview v {\n  include *\n}\n';
    const s = dd.createSession(text);
    const box = { x: 0, y: 0, width: 100, height: 60 };
    const into = s.reparent('v', 'shop.web', 'edge', box);
    expect(into?.id).toBe('edge.web');
    expect(into?.update.source).toContain('  edge = system {\n    web = container\n  }\n');
    expect(into?.update.source).toContain('  me -> edge.web\n');
    // The layout places it in its new container.
    expect(into?.update.source).not.toContain('pin');
    expect(s.state().model.elements['edge.web']?.parent).toBe('edge');
    const out = s.reparent('v', 'edge.web', undefined, box);
    expect(out?.id).toBe('web');
    expect(s.state().model.elements.web?.parent).toBeUndefined();
    expect(() => s.reparent('v', 'web', 'web', box)).toThrow(DiaDrawError);
    s.dispose();
  });

  it('moves an element into a group and out again', () => {
    const text =
      'model {\n  group "Backend" {\n    api = container\n    db = database\n  }\n  user = person\n  mail = container // ours\n}\n\nview v {\n  include *\n  pin mail right of user\n}\n';
    const s = dd.createSession(text);
    const box = { x: 0, y: 0, width: 100, height: 60 };
    expect(s.render('v').groups).toMatchObject([
      { id: 'Backend', parent: null, elements: ['api', 'db'], members: ['api', 'db'] },
    ]);
    const into = s.regroup('v', 'mail', 'Backend', box);
    expect(into?.id).toBe('mail');
    // The layout places it in the group.
    expect(into?.update.source).toBe(
      text
        .replace('  mail = container // ours\n', '')
        .replace('    db = database\n', '    db = database\n    mail = container // ours\n')
        .replace('  pin mail right of user\n', ''),
    );
    expect(s.state().model.elements.mail?.group).toBe('Backend');
    const out = s.regroup('v', 'mail', undefined, box);
    expect(out?.update.source).toContain('  }\n  mail = container // ours\n  user = person\n');
    expect(s.state().model.elements.mail?.group).toBeUndefined();
    expect(() => s.regroup('v', 'mail', 'nobody', box)).toThrow(DiaDrawError);
    // The last one to leave takes the group with it.
    s.regroup('v', 'api', undefined, box);
    s.regroup('v', 'db', undefined, box);
    expect(s.source).not.toContain('group');
    s.dispose();
  });

  it('moves an element by one place in the text, and a row into another', () => {
    const text =
      'import "er"\n\nmodel {\n  a = process // first\n  b = process\n  t = er:entity {\n    id = er:attribute\n    name = er:attribute\n  }\n}\n\nview v {\n  include **\n}\n';
    const s = dd.createSession(text);
    s.render('v');
    expect(s.reorders('v', 'a')).toEqual(['down']);
    expect(s.reorders('v', 'b')).toEqual(['up', 'down']);
    expect(s.reorders('v', 'nobody')).toEqual([]);
    expect(s.reorder('v', 'a', 'up')).toBeUndefined();
    const down = s.reorder('v', 'a', 'down');
    expect(down?.id).toBe('a');
    expect(down?.update.source).toBe(
      text.replace(
        '  a = process // first\n  b = process\n',
        '  b = process\n  a = process // first\n',
      ),
    );
    expect(down?.update.minimal).toBe(true);
    expect(s.reorders('v', 't.name')).toEqual(['up', 'in']);
    expect(s.reorder('v', 't.name', 'in')?.id).toBe('t.id.name');
    expect(s.reorders('v', 't.id.name')).toEqual(['out']);
    expect(s.reorder('v', 't.id.name', 'out')?.id).toBe('t.name');
    expect(() => s.reorder('v', 'a', 'sideways' as 'up')).toThrow(/not a way to move/);
    s.dispose();
  });

  it('groups shapes, renames the group and dissolves it', () => {
    const text =
      'model {\n  user = person\n  api = container // ours\n  mail = container\n  db = database\n}\n\nview v {\n  include *\n  pin mail right of api\n}\n';
    const s = dd.createSession(text);
    s.render('v');
    const made = s.group('v', { elements: ['api', 'db'], relationships: [] }, 'Backend');
    expect(made.id).toBe('Backend');
    expect(made.update.source).toBe(
      text
        .replace('  api', '  group "Backend" {\n    api')
        .replace(' // ours\n', ' // ours\n    db = database\n  }\n')
        .replace('  mail = container\n  db = database\n', '  mail = container\n'),
    );
    expect(s.state().model.elements.api?.group).toBe('Backend');
    expect(s.sourceMap().groups.Backend?.label).toBeDefined();
    expect(s.render('v').groups).toMatchObject([{ id: 'Backend', members: ['api', 'db'] }]);

    const named = s.renameGroup('Backend', 'Stores');
    expect(named.id).toBe('Stores');
    expect(named.update?.source).toContain('  group "Stores" {\n');
    expect(s.renameGroup('Stores', 'Stores')).toEqual({ id: 'Stores', update: undefined });
    expect(() => s.renameGroup('Stores', '')).toThrow(/needs a title/);
    expect(() => s.renameGroup('nobody', 'A')).toThrow(DiaDrawError);

    const both = { elements: ['user', 'api'], relationships: [] };
    expect(() => s.group('v', both, 'A')).toThrow(/not in the same group/);
    const gone = s.ungroup({ elements: [], relationships: [], groups: ['Stores'] });
    expect(gone.source).toContain('  api = container // ours\n  db = database\n  mail = ');
    expect(s.state().model.groups).toEqual({});
    expect(() => s.ungroup(both)).toThrow(/Select a group/);
    s.dispose();
  });

  it('says which inspector fields an edit would refuse, changing nothing', () => {
    const text =
      'model {\n  shop = system {\n    web = container\n    db = container\n  }\n  me = person\n  buys = me -> shop.web\n  me -> shop.db\n}\n';
    const s = dd.createSession(text);
    const { elements, relationships } = s.state().model;
    const web = elements['shop.web']!;
    expect(s.elementProblems(web, 'web')).toEqual({});
    expect(s.elementProblems(web, ' store ')).toEqual({});
    expect(Object.keys(s.elementProblems(web, '9x'))).toEqual(['id']);
    expect(s.elementProblems(web, 'db').id).toMatch(/already/);
    expect(
      Object.keys(s.elementProblems({ ...web, kind: 'web app', shape: 'aws:lambda' }, 'web')),
    ).toEqual(['kind']);
    expect(Object.keys(s.elementProblems({ ...web, shape: 'round box' }, 'web'))).toEqual([
      'shape',
    ]);
    // A compartment's name the language refuses: the core's reason, as the native apps give it.
    const compartment = (name: string) =>
      s.elementProblems({ ...web, compartments: [{ name, lines: ['x'] }] }, 'web').compartments;
    expect(compartment('tag')).toBe(
      'Element "shop.web" has a compartment named "tag", which is not a compartment\'s name',
    );
    expect(compartment('+')).toMatch(/"\+", which is not a compartment's name/);
    expect(compartment('fill')).toMatch(/"fill" is a style key/);
    const derived = relationships['me->shop.db']!;
    expect(s.relationshipProblems(derived)).toEqual({});
    expect(s.relationshipProblems(derived, 'pays')).toEqual({});
    expect(s.relationshipProblems(derived, 'buys').name).toMatch(/already named/);
    expect(Object.keys(s.relationshipProblems(derived, '2nd'))).toEqual(['name']);
    expect(s.relationshipProblems(relationships.buys!, 'buys')).toEqual({});
    expect(s.state().model.elements['shop.web']).toEqual(web);
    s.dispose();
  });

  it('says why a decoration cannot have a name, and renames one with its arrows', () => {
    const s = dd.createSession(
      'model {\n  a = process\n}\nview v {\n  include *\n  note n "Hi" below a\n  text t "T"\n  n -> a\n}\n',
    );
    expect(s.decorationNameProblem('v', 0, 'n')).toBeUndefined();
    expect(s.decorationNameProblem('v', 0, 'm')).toBeUndefined();
    expect(s.decorationNameProblem('v', 0, 't')).toMatch(/already has a decoration named "t"/);
    expect(s.decorationNameProblem('v', 0, 'a')).toMatch(/is the element "a"/);
    expect(s.decorationNameProblem('v', 0, '2nd')).toMatch(/is not a name/);
    expect(s.decorationNameProblem('v', 0, '')).toMatch(/An arrow ends at "n"/);
    expect(s.decorationNameProblem('v', 1, '')).toBeUndefined();
    expect(s.decorationNameProblem('v', 9, 'x')).toBeUndefined();
    const [note] = s.state().model.views.v!.decorations!;
    s.apply({
      type: 'replaceDecoration',
      view: 'v',
      index: 0,
      decoration: { ...note!, name: 'm' },
    });
    expect(s.source).toContain('  note m "Hi" below a\n  text t "T"\n  m -> a\n');
    s.dispose();
  });

  it('names a line for its style from its label, else its ends', () => {
    const s = dd.createSession(
      'model {\n  a = process\n  b = process\n  a <-> b "operations"\n  b -> a\n}\n',
    );
    expect(s.lineName('a->b')).toBe('operations');
    expect(s.lineName('b->a')).toBe('b_a');
    expect(s.lineName('nothing')).toBe('');
    s.dispose();
  });

  it('adds, renames and removes views through the text', () => {
    const s = dd.createSession('model {\n  a = process\n}\n');
    expect(s.freshViewId()).toBe('view1');
    expect(s.newLibraryAlias('flowchart')).toBe('fc');
    expect(s.newLibraryAlias('uml')).toBe('uml');
    expect(s.newLibraryAlias('drawio-aws4')).toBe('aws4'); // as the draw.io importer names it
    // The live document's names: an element called `fc` takes the alias.
    const taken = dd.createSession('model {\n  fc = process\n}\n');
    expect(taken.newLibraryAlias('flowchart')).toBe('fc2');
    taken.dispose();
    // The implied default view is written out before the new one.
    const added = s.addView(' second ');
    expect(added.source).toContain(
      'view default {\n  include *\n}\n\nview second {\n  include *\n}\n',
    );
    expect(s.state().views.map((v) => v.id)).toEqual(['default', 'second']);
    expect(() => s.addView('second')).toThrow(DiaDrawError);
    expect(() => s.addView('2nd')).toThrow(DiaDrawError);
    expect(s.renameView('default', 'default')).toBeUndefined();
    expect(s.renameView('default', 'main')?.source).toContain('view main {');
    expect(s.state().views.map((v) => v.id)).toEqual(['main', 'second']);
    // The scenario's view is not in the text, so it has no place to move to.
    s.addScenario('login', 'main');
    expect(s.state().views.map((v) => [v.id, v.implied])).toEqual([
      ['login', true],
      ['main', undefined],
      ['second', undefined],
    ]);
    const moved = s.moveView('second', 'main');
    expect(moved.minimal).toBe(true);
    expect(moved.source.indexOf('view second')).toBeLessThan(moved.source.indexOf('view main'));
    expect(s.state().views.map((v) => v.id)).toEqual(['login', 'second', 'main']);
    expect(() => s.moveView('login', 'main')).toThrow(DiaDrawError);
    expect(s.removeView('second').source).not.toContain('view second');
    expect(() => s.removeView('main')).toThrow(DiaDrawError);
    s.dispose();
  });

  it('gives a scenario a title, and removes it with its views', () => {
    const text = 'model {\n  a = process\n  b = process\n}\n\nview main {\n}\n';
    const s = dd.createSession(text);
    s.addScenario('flow', 'main');
    const titled = s.setScenarioTitle('flow', ' The flow ');
    expect(titled?.minimal).toBe(true);
    expect(titled?.source).toContain('  flow = scenario "The flow" {\n');
    expect(s.setScenarioTitle('flow', 'The flow')).toBeUndefined();
    expect(s.setScenarioTitle('flow', '')?.source).toContain('  flow = scenario {\n');
    expect(() => s.setScenarioTitle('nope', 'x')).toThrow(DiaDrawError);
    expect(s.removeScenario('flow').source).toBe(text);
    expect(s.state().views.map((v) => v.id)).toEqual(['main']);
    expect(() => s.removeScenario('flow')).toThrow(DiaDrawError);
    s.dispose();
  });

  it('adds a sequence diagram between the elements of a view', () => {
    const s = dd.createSession('model {\n  a = process\n  b = process\n}\n');
    expect(s.freshScenarioId()).toBe('scenario1');
    const added = s.addScenario(' flow ', 'default');
    expect(added.source).toContain('  flow = scenario {\n    a -> b "message"\n  }\n}\n');
    expect(s.state().views.map((v) => v.id)).toEqual(['flow', 'default']);
    expect(() => s.addScenario('flow')).toThrow(DiaDrawError);
    expect(() => s.addScenario('a')).toThrow(DiaDrawError);
    s.dispose();
  });

  it('offers the elements a fact of an element names', () => {
    const s = dd.createSession(
      'import "c4"\n\nmodel {\n  user = person "Customer"\n  bank = system "Bank" {\n    api = container "API"\n  }\n  i = c4:instance\n}\n',
    );
    const [of, ...rest] = s.elementFactPickers('i');
    expect(rest).toEqual([]);
    expect(of?.fact).toBe('of');
    // What C4 deploys, not the person or the instance itself.
    expect(of?.choices).toEqual([
      { value: '', label: '(none)' },
      { value: 'bank', label: 'Bank (bank)' },
      { value: 'bank.api', label: 'API (bank.api)' },
    ]);
    expect(s.elementFactPickers('bank.api')).toEqual([]);
    expect(s.elementFactPickers('nope')).toEqual([]);
    s.dispose();
  });

  it("writes a picked element fact as the element's shortest name", () => {
    const s = dd.createSession(
      'import "c4"\n\nmodel {\n  bank = system "Bank" {\n    api = container "API"\n    i = c4:instance\n  }\n}\n',
    );
    const i = s.state().model.elements['bank.i']!;
    const element = s.markElementFacts({ ...i, facts: [{ name: 'of', values: ['bank.api'] }] });
    expect(element.facts).toEqual([{ name: 'of', values: ['bank.api'], valueKind: 'element' }]);
    // A word that is no element's id stays a word.
    const nope = s.markElementFacts({ ...i, facts: [{ name: 'of', values: ['nope'] }] });
    expect(nope.facts).toEqual([{ name: 'of', values: ['nope'] }]);
    const update = s.apply({ type: 'updateElement', element });
    // An element reference, as the native apps write it: `api`, not the word `bank.api`.
    expect(update.source).toContain('    i = c4:instance of api\n');
    s.dispose();
  });

  it("lists and edits a scenario's steps", () => {
    const s = dd.createSession(
      'model {\n  a = person\n  b = person\n  login = scenario "Log in" {\n    a -> b "hi"\n  }\n}\n',
    );
    const panel = s.scenarioSteps('login');
    expect(panel.rows).toEqual([
      { kind: 'step', depth: 0, text: 'a -> b "hi"', canMoveUp: false, canMoveDown: false },
    ]);
    expect(panel.templates[0]).toEqual({ label: 'Message', text: 'a -> b "message"' });
    const added = s.editSteps('login', 'insert', 0, 'loop "again"');
    expect(added.row).toBe(1);
    expect(added.update?.source).toContain('    loop "again" {\n    }\n');
    const moved = s.editSteps('login', 'moveDown', 0);
    expect(moved.row).toBe(1);
    expect(s.scenarioSteps('login').rows.map((r) => [r.depth, r.text])).toEqual([
      [0, 'loop "again"'],
      [1, 'a -> b "hi"'],
    ]);
    expect(s.editSteps('login', 'replace', 1, 'a -> b "hi"').update).toBeUndefined();
    expect(() => s.editSteps('login', 'replace', 1, 'a -> nobody')).toThrow(DiaDrawError);
    expect(s.editSteps('login', 'remove', 0).row).toBeUndefined();
    expect(s.scenarioSteps('login').rows).toEqual([]);
    expect(s.scenarioSteps('nope')).toEqual({ rows: [], templates: [] });
    s.dispose();
  });

  it("edits a scenario's steps from a sequence view's canvas", () => {
    const s = dd.createSession(
      'model {\n  a = person\n  b = person\n  c = person\n  login = scenario "Log in" {\n    a -> b "hi"\n    b -> a "ok"\n  }\n}\n\nview seq of login {\n}\n',
    );
    const seq = s.render('seq').sequence;
    expect(seq?.lines.map((l) => l.kind)).toEqual(['step', 'step']);
    expect(seq?.gaps).toHaveLength(3);
    expect(seq?.hits.some((h) => h.message === 0 && h.line === 0)).toBe(true);
    const moved = s.editStepsOnCanvas('login', { kind: 'move', line: 1, gap: 0 });
    expect(moved.row).toBe(0);
    expect(moved.update?.source).toContain('    b -> a "ok"\n    a -> b "hi"\n');
    const added = s.editStepsOnCanvas('login', { kind: 'add', gap: 2, from: 'a', to: 'c' });
    expect(added.row).toBe(2);
    expect(added.update?.source).toContain('    a -> c');
    const reconnected = s.editStepsOnCanvas('login', {
      kind: 'reconnect',
      row: 0,
      end: 'target',
      to: 'c',
    });
    expect(reconnected.update?.source).toContain('    b -> c "ok"\n');
    expect(s.editStepsOnCanvas('login', { kind: 'move', line: 0, gap: 0 }).update).toBeUndefined();
    expect(() =>
      s.editStepsOnCanvas('login', { kind: 'add', gap: 0, from: 'a', to: 'nobody' }),
    ).toThrow(DiaDrawError);
    // A gesture without the number it needs edits nothing.
    expect(() =>
      s.editStepsOnCanvas('login', { kind: 'remove' } as unknown as StepGesture),
    ).toThrow(DiaDrawError);
    expect(s.editStepsOnCanvas('login', { kind: 'remove', row: 2 }).update?.source).not.toContain(
      'a -> c',
    );
    s.dispose();
  });

  it('reports view edits against the text before them', () => {
    const before =
      'model {\n  a = process "Café ☕"\n}\n\nview one {\n  include *\n}\n\nview two {\n  include *\n}\n';
    const s = dd.createSession(before);
    let text = before;
    const check = (update: SourceUpdate | undefined) => {
      const edits = [...(update?.edits ?? [])].sort((x, y) => y.from - x.from);
      for (const e of edits) {
        text = text.slice(0, e.from) + e.insert + text.slice(e.to);
      }
      expect(text).toBe(s.source);
    };
    check(s.renameView('one', 'first'));
    check(s.addView('three'));
    check(s.removeView('three'));
    check(s.removeView('two'));
    s.dispose();
  });

  it('reconnects a line and reports its new id', () => {
    const s = dd.createSession(
      'model {\n  a = process\n  b = process\n  c = process\n  a -> b "go"\n}\n\nview v {\n  include *\n  route a -> b via 10, 10\n}\n',
    );
    expect(s.render('v').ends['a->b']).toEqual({ source: 'a', target: 'b' });
    expect(s.reconnect('a->b', 'target', 'b')).toBeUndefined();
    const moved = s.reconnect('a->b', 'target', 'c');
    expect(moved?.id).toBe('a->c');
    expect(moved?.update.minimal).toBe(true);
    expect(s.source).toContain('  a -> c "go"\n');
    expect(s.source).toContain('route a -> c via 10, 10');
    expect(() => s.reconnect('nope', 'target', 'c')).toThrow(DiaDrawError);
    s.dispose();
  });
});

describe('completion', () => {
  it('says where the list is open per key, and gives the items when asked', () => {
    const text = 'import "c4"\nmodel {\n  \n}\n';
    const s = dd.createSession(text);
    const at = text.indexOf('  \n') + 2;
    s.setSource(text.slice(0, at) + 'c' + text.slice(at));
    expect(s.completionTyped('c', at + 1)).toEqual({ open: true, from: at, to: at + 1 });
    const list = s.completionList();
    expect(list.open).toBe(true);
    if (!list.open) {
      return;
    }
    // A snippet comes expanded, with the first field to select after it is written.
    const containers = list.items.find((i) => i.label === 'c4:containers');
    expect(containers?.insert).toMatch(/^app = system "Application" \{\n {4}web = /);
    expect(containers?.field).toEqual([0, 3]);
    expect(s.completionCaret(0)).toEqual({ open: false });
    expect(s.completionList()).toEqual({ open: false });
    // A key within a word, with the list closed, does nothing.
    s.setSource(text.slice(0, at) + 'cx' + text.slice(at));
    expect(s.completionTyped('x', at + 2)).toEqual({ open: false });
  });
});

describe('import, export and libraries', () => {
  it('imports every format and reports what it dropped', () => {
    const mermaid = dd.importDiagram(
      'flowchart LR\n  a[Start] --> b{Ok?}\n  click a callback\n',
      'x.mmd',
    );
    expect(Object.keys(mermaid.model.elements)).toEqual(['a', 'b']);
    expect(mermaid.report.dropped.length).toBeGreaterThan(0);
    const puml = dd.importDiagram(
      '@startuml\n!include parts.iuml\nA -> B : hi\n@enduml\n',
      'x.puml',
      {
        resolve: (path) =>
          path === 'parts.iuml' ? [{ path, text: 'participant C\n' }] : undefined,
      },
    );
    expect(Object.keys(puml.model.elements)).toEqual(['C', 'A', 'B']);
    expect(() => dd.importDiagram('hello', 'x.txt')).toThrow(DiaDrawError);
  });

  it('imports a PNG whose chunk is longer than the file', () => {
    // In 32 bits, a position plus one of the first two lengths is the same chunk, or the one before.
    const chunk = (length: number, type: string, data: string) => {
      const head = Buffer.alloc(4);
      head.writeUInt32BE(length);
      return Buffer.concat([head, Buffer.from(type + data, 'latin1')]);
    };
    const start = Buffer.concat([
      Buffer.from('\x89PNG\r\n\x1a\n', 'latin1'),
      chunk(0, 'IHDR', 'CRC!'),
    ]);
    for (const length of [0xfffffff4, 0xffffffe8, 0xffffffff, 0x7fffffff]) {
      const png = Buffer.concat([start, chunk(length, 'IDAT', '\0'.repeat(20))]);
      expect(dd.importDiagram(png, 'x.drawio.png').report.dropped).toEqual([
        expect.objectContaining({ message: 'PNG has no embedded draw.io diagram' }),
      ]);
    }
  });

  it('exports draw.io and BPMN, and round-trips BPMN geometry', () => {
    const bpmn = dd.importDiagram(
      corpus('bpmn/bpmn-miwg_bpmn-miwg-test-suite/Reference/A.1.0.bpmn'),
      'a.bpmn',
    );
    const pages = dd.bpmnFixedPages(bpmn.model);
    expect(pages.length).toBeGreaterThan(0);
    const xml = dd.exportBpmn(bpmn.model, pages);
    expect(xml).toContain('<bpmndi:BPMNDiagram');
    expect(dd.exportDrawio(bpmn.model, pages)).toContain('<mxfile');
  });

  it("writes a view's notes to draw.io from the session's export page", () => {
    const source =
      'model {\n  api = container "API"\n}\nview main {\n  include *\n  note "Cached" right of api\n}\n';
    const s = dd.createSession(source);
    const page = s.exportPage('main');
    expect(page.decorations?.[0]?.index).toBe(0);
    const xml = dd.exportDrawio(dd.parse(source).model, [page]);
    expect(xml).toContain('id="dd-decoration-0" value="Cached"');
    expect(xml).toContain('source="dd-decoration-0" target="api"');
    s.dispose();
  });

  it('says what a draw.io file leaves out', () => {
    const source = (inside: string) =>
      `import "uml"\nmodel {\n  shop = uml:component "Shop" provided "IOrders" {\n${inside}  }\n}\nview main {\n  include *\n}\n`;
    const notes = (text: string) => {
      const s = dd.createSession(text);
      const found: string[] = [];
      dd.exportDrawio(dd.parse(text).model, [s.exportPage('main')], (note) => found.push(note));
      s.dispose();
      return found;
    };
    expect(notes(source('    cart = uml:component "Cart"\n'))).toEqual([
      expect.stringContaining('the interfaces listed by "Shop" are left out'),
    ]);
    expect(notes(source(''))).toEqual([]);
  });

  it('draws the interfaces a component provides as rows, and exports their balls', () => {
    const source = `import "uml"
model {
  shop = uml:component "Shop"
  orders = uml:interface "IOrders"
  shop -[uml:provides]-> orders
}
view main {
  include *
  notation uml:interfacelists
}
`;
    const s = dd.createSession(source);
    const drawn = s.render('main');
    expect(drawn.elements).toEqual(['shop']);
    expect(drawn.listed).toEqual(['orders']);
    expect(drawn.relationships).toEqual([]);
    const { id } = s.addInterface('shop', false, 'main');
    expect(s.render('main').listed).toEqual([id, 'orders'].sort());
    const page = s.exportPage('main');
    const notes: string[] = [];
    const xml = dd.exportDrawio(dd.parse(source).model, [page], (note) => notes.push(note));
    expect(xml).toContain('shape=lollipop');
    expect(notes).toEqual([expect.stringContaining('without `notation uml:interfacelists`')]);
    s.dispose();
  });

  it('offers the palette of the libraries a model uses and draws their shapes', () => {
    const { model } = dd.parse('import "bpmn" as bpmn\nmodel {\n  t = bpmn:usertask\n}\n');
    const palette = dd.palette(model);
    expect(palette.unresolved).toEqual([]);
    const task = palette.items.find((i) => i.ref === 'bpmn:usertask');
    expect(task?.art?.body).toBeTruthy();
    expect(dd.renderSvg(model, 'default')).toBeTruthy();
    const missing = dd.palette(dd.parse('import "nope@^1" as n\nmodel {\n}\n').model);
    expect(missing.unresolved[0]?.message).toMatch(/not installed/);
  });

  it('offers the multiplicities a line kind draws, and puts a new attribute in its entity', () => {
    const text = 'import "er"\nmodel {\n  customer = er:entity "Customer"\n  note = process\n}\n';
    const relates = dd
      .palette(dd.parse(text).model)
      .relationshipKinds.find((k) => k.ref === 'er:relates');
    expect(relates?.multiplicities?.map((m) => m.value)).toEqual([
      '1',
      '0..1',
      '1..*',
      '0..*',
      '*',
      'N',
      'M',
    ]);
    expect(relates?.multiplicities?.[2]?.label).toBe('1..*  one or more');
    const s = dd.createSession(text);
    expect(s.rowParent('default', 'er:attribute', 'customer')).toBe('customer');
    expect(s.rowParent('default', 'er:attribute', 'note')).toBeUndefined();
    expect(s.rowParent('default', 'process', 'customer')).toBeUndefined();
    expect(s.rowParent('default', 'er:attribute')).toBeUndefined();
    expect(s.rowParent('nope', 'er:attribute', 'customer')).toBeUndefined();
    s.dispose();
  });

  it('adds a note, a box, a text and a legend where the palette puts them', () => {
    const s = dd.createSession('model {\n  a = process\n  b = process\n}\n');
    expect(s.addDecoration('default', 'note', ['a']).source).toContain(
      'view default {\n  include *\n  note "Note" right of a\n}',
    );
    expect(s.addDecoration('default', 'box', ['a', 'b']).source).toContain(
      '  box "Box" around a b\n',
    );
    expect(s.addDecoration('default', 'note', [], { x: 12.4, y: 30 }).source).toContain(
      '  note "Note" at 12, 30\n',
    );
    expect(s.addDecoration('default', 'legend', []).source).toContain('  legend\n');
    expect(s.state().model.views.default?.decorations?.length).toBe(4);
    expect(() => s.addDecoration('nope', 'text', [])).toThrow(DiaDrawError);
    s.dispose();
  });

  it('builds libraries and makes added ones available', () => {
    const built = dd.buildLibrary(
      {
        name: 'demo-shapes',
        version: '1.0.0',
        license: 'MIT',
        shapes: { box: { svg: 'box.svg' } },
      },
      (path) =>
        path === 'box.svg'
          ? '<svg viewBox="0 0 10 10"><rect width="10" height="10"/></svg>'
          : undefined,
    );
    expect(built.issues).toEqual([]);
    dd.addLibrary(built.text!);
    const { model } = dd.parse('import "demo-shapes@^1" as demo\nmodel {\n}\n');
    expect(dd.palette(model).items.map((i) => i.ref)).toEqual(['demo:box']);
  });
});

describe('events', () => {
  it('tells session listeners about every change, from the text or from gestures', () => {
    const s = dd.createSession('model {\n  a = process\n  b = process\n}\n');
    const heard: SessionChange[] = [];
    const stop = s.on('change', (e) => heard.push(e));
    let refreshed = 0;
    s.on('libraries', () => refreshed++);
    s.setSource('model {\n  a = process\n  b = process\n  c = process\n}\n');
    const update = s.connect('a', 'c');
    s.refreshLibraries();
    stop();
    s.setSource('model {\n}\n');
    expect(heard).toHaveLength(2);
    expect(heard[0]!.update).toBeUndefined();
    expect(Object.keys(heard[0]!.state.model.elements)).toEqual(['a', 'b', 'c']);
    expect(heard[1]!.update).toEqual(update);
    expect(heard[1]!.state.model.relationships['a->c']).toBeDefined();
    // The model comes once, with the state.
    expect(update).not.toHaveProperty('model');
    expect(refreshed).toBe(1);
    s.dispose();
  });

  it('runs the language server: messages in, message events out', () => {
    const server = dd.createLanguageServer();
    const out: JsonRpcMessage[] = [];
    server.on('message', (m) => out.push(m));
    server.send({ jsonrpc: '2.0', id: 1, method: 'initialize', params: {} });
    expect(out[0]).toMatchObject({ id: 1, result: { capabilities: { hoverProvider: true } } });
    server.send({
      jsonrpc: '2.0',
      method: 'textDocument/didOpen',
      params: {
        textDocument: {
          uri: 'untitled:x',
          version: 1,
          text: 'model {\n  a = process "😀"\n  a -> b\n}\n',
        },
      },
    });
    expect(out[1]).toMatchObject({ method: 'textDocument/publishDiagnostics' });
    server.send({
      jsonrpc: '2.0',
      id: 2,
      method: 'textDocument/hover',
      params: { textDocument: { uri: 'untitled:x' }, position: { line: 2, character: 3 } },
    });
    expect(JSON.stringify(out[2])).toContain('😀');
    expect(() => server.send('{nope')).toThrow(DiaDrawError);
    server.send({ jsonrpc: '2.0', id: 3, method: 'shutdown' });
    server.send({ jsonrpc: '2.0', method: 'exit' });
    expect(server.exitCode).toBe(0);
    server.dispose();
  });

  it('reads libraries on disk through the host file system', () => {
    const dir = mkdtempSync(join(tmpdir(), 'diadraw-wasm-'));
    try {
      const bundle = (version: string) =>
        JSON.stringify({
          format: 'diadraw-library',
          formatVersion: 1,
          name: 'acme',
          version,
          license: 'MIT',
          shapes: { box: { svg: '<rect width="10" height="10"/>', viewBox: '0 0 10 10' } },
        });
      mkdirSync(join(dir, 'cache/acme'), { recursive: true });
      writeFileSync(join(dir, 'cache/acme/1.0.0.json'), bundle('1.0.0'));
      writeFileSync(join(dir, 'cache/acme/1.1.0.json'), bundle('1.1.0'));
      mkdirSync(join(dir, 'project'));
      writeFileSync(
        join(dir, 'project/diadraw-lock.json'),
        JSON.stringify({
          lockfileVersion: 1,
          libraries: { 'acme@^1': { version: '1.0.0', resolved: 'x' } },
        }),
      );
      dd.setFileSystem(nodeFileSystem({ DIADRAW_CACHE: join(dir, 'cache') }));
      const text =
        'import "acme@^1" as acme\nmodel {\n  a = component\n}\nstyle a { shape acme:box }\n';
      const session = dd.createSession(text, { path: join(dir, 'project/a.draw') });
      expect(session.render('default').content).toContain('<rect width="10" height="10"/>');
      session.dispose();

      const server = dd.createLanguageServer();
      const out: JsonRpcMessage[] = [];
      server.on('message', (m) => out.push(m));
      const uri = pathToFileURL(join(dir, 'project/a.draw')).href;
      server.send({
        jsonrpc: '2.0',
        method: 'textDocument/didOpen',
        params: { textDocument: { uri, version: 1, text: text.replace('acme:box', 'acme:nope') } },
      });
      expect(JSON.stringify(out[0])).toContain('No shape \\"acme:nope\\"');
      server.dispose();
    } finally {
      dd.setFileSystem(undefined);
      rmSync(dir, { recursive: true, force: true });
    }
  });
});

describe('imports', () => {
  const main = 'import "people.draw"\nmodel {\n  shop = system "Shop"\n  customer -> shop\n}\n';

  it('reads them through the host’s reader, again when asked, and names their file', () => {
    const files: Record<string, string> = {
      '/work/people.draw': 'model {\n  customer = person "Customer"\n}\n',
    };
    const session = dd.createSession(main);
    // No file yet: the import says to save it first.
    expect(session.state().diagnostics.map((d) => d.message)).toContain(
      'Save this file first: an import is read from the folder the file is in',
    );
    const asked: string[] = [];
    session.setImports('/work/main.draw', (path) => {
      asked.push(path);
      return files[path];
    });
    expect(asked).toEqual(['/work/people.draw']);
    expect(session.state().diagnostics).toEqual([]);
    expect(session.state().importedFiles).toEqual(['/work/people.draw']);
    expect(session.render('default').content).toContain('Customer');

    files['/work/people.draw'] = 'model {\n  customer = person "Client"\n}\n';
    session.reloadImports();
    expect(session.render('default').content).toContain('Client');
    expect(() => session.renameElement('customer', 'customer2')).toThrow(
      'Element "customer" is declared in people.draw: open that file to change it',
    );
    session.dispose();
  });

  it('reads them from the host’s file system for a session of a saved file', () => {
    const dir = mkdtempSync(join(tmpdir(), 'diadraw-imports-'));
    try {
      writeFileSync(join(dir, 'people.draw'), 'model {\n  customer = person "Customer"\n}\n');
      dd.setFileSystem(nodeFileSystem({}));
      const session = dd.createSession(main, { path: join(dir, 'main.draw') });
      expect(session.state().diagnostics).toEqual([]);
      session.dispose();
    } finally {
      dd.setFileSystem(undefined);
      rmSync(dir, { recursive: true, force: true });
    }
  });
});

describe('createGuideIndex', () => {
  it('snaps a box onto the nearest line and lists the guides it shares', () => {
    const index = dd.createGuideIndex([
      { x: 0, y: 0, width: 100, height: 50 },
      { x: 300, y: 0, width: 100, height: 50 },
    ]);
    const snap = index.snap({ x: 302, y: 100, width: 40, height: 20 }, 6);
    expect(snap.dx).toBe(-2);
    expect(snap.dy).toBeUndefined();
    expect(snap.guides).toEqual([
      {
        vertical: true,
        at: 300,
        from: 0,
        to: 120,
        marks: [
          { x: 300, y: 0 },
          { x: 300, y: 50 },
          { x: 300, y: 100 },
          { x: 300, y: 120 },
        ],
      },
    ]);
    // Where it lands after the grid moved it down: the same line, to the new place.
    expect(index.guides({ x: 300, y: 80, width: 40, height: 20 }, true, false)[0]?.to).toBe(100);
    expect(index.guides({ x: 300, y: 80, width: 40, height: 20 }, false, false)).toEqual([]);
    expect(index.shift({ x: 302, y: 100, width: 40, height: 20 }, 6)).toEqual({ dx: -2 });
    index.dispose();
    index.dispose();
    expect(() => index.snap({ x: 0, y: 0, width: 1, height: 1 }, 6)).toThrow(DiaDrawError);
    expect(() => index.guides({ x: 0, y: 0, width: 1, height: 1 }, true, true)).toThrow(
      DiaDrawError,
    );
  });

  it('skips boxes that are not numbers and snaps nothing without any', () => {
    const odd = dd.createGuideIndex([
      { x: Number.NaN, y: 0, width: 10, height: 10 },
      { x: 0, y: 0, width: 'wide', height: 10 } as unknown as {
        x: number;
        y: number;
        width: number;
        height: number;
      },
    ]);
    expect(odd.snap({ x: 1, y: 1, width: 10, height: 10 }, 6)).toEqual({ guides: [] });
    odd.dispose();
    const empty = dd.createGuideIndex([]);
    expect(empty.snap({ x: 1, y: 1, width: 10, height: 10 }, 6)).toEqual({ guides: [] });
    expect(empty.snap({ x: 1, y: 1, width: 10, height: 10 }, Number.NaN)).toEqual({ guides: [] });
    empty.dispose();
  });
});

describe('createScriptRun', () => {
  /** A shell that records what it is asked and answers with what `answers` holds. */
  function recording(answers: Record<string, unknown>) {
    const calls: string[] = [];
    const shell = new Proxy(
      {},
      {
        get:
          (_, name: string) =>
          (...args: unknown[]) => {
            calls.push(`${name}${args.length ? ' ' + JSON.stringify(args) : ''}`);
            return answers[name];
          },
      },
    ) as ScriptShell;
    return { shell, calls };
  }

  it('turns each step into the shell’s gestures and logs it', () => {
    const { shell, calls } = recording({
      centerOf: { x: 10, y: 20 },
      unitsPerPixel: 2,
      selection: { elements: ['shop'], relationships: [] },
      text: 'shop = process\n',
      status: 'a message',
    });
    const run = dd.createScriptRun(shell);
    run.step('drag shop 40 0');
    run.step('# a comment');
    run.step('selection');
    run.step('caret 0 1');
    expect(run.finish()).toBe(
      'ok   drag shop 40 0\nselected: shop\nok   selection\nFAIL caret 0 1\n' +
        '--- text\nshop = process\n--- status\na message\n',
    );
    const none = { shift: false, snap: false, toggle: false };
    expect(calls.slice(0, 5)).toEqual([
      'setGuides [false]',
      'centerOf ["shop"]',
      'unitsPerPixel',
      `press ${JSON.stringify([{ x: 10, y: 20 }, 1, none])}`,
      `dragTo ${JSON.stringify([{ x: 14, y: 20 }, none])}`,
    ]);
    expect(() => run.step('undo')).toThrow(DiaDrawError);
  });

  it('reads numbers out of range as the nearest it can use', () => {
    const { shell } = recording({
      stepRows: [
        { depth: -1, text: 'a' },
        { depth: 1e12, text: 'b' },
        { depth: Number.NaN, text: 'c' },
      ],
      selectedStep: Number.NaN,
      folds: [{ line: 1e12, folded: true }],
      views: Object.assign([], { length: 2 ** 32 - 1 }),
      text: '',
      status: '',
    });
    const run = dd.createScriptRun(shell);
    run.step('steps');
    run.step('folds');
    run.step('views');
    const log = run.finish();
    expect(log).toContain('steps:\n   a\n' + '   ' + '  '.repeat(64) + 'b\n   c\nok   steps\n');
    expect(log).toContain(`folds: ${2 ** 31 - 1}*\nok   folds\nviews:\nok   views\n`);
  });

  it('ends the run when the shell throws, and refuses a shell that calls back', () => {
    const throwing = dd.createScriptRun({
      setGuides: () => undefined,
      selection: () => {
        throw new Error('the shell broke');
      },
    } as unknown as ScriptShell);
    expect(() => throwing.step('selection')).toThrow('the shell broke');
    expect(() => throwing.finish()).toThrow(DiaDrawError);

    const holder: { run?: ReturnType<DiaDraw['createScriptRun']> } = {};
    const { shell } = recording({ text: '', status: '' });
    const reentrant = new Proxy(shell, {
      get: (target, name) =>
        name === 'undo' ? () => holder.run!.step('redo') : Reflect.get(target, name),
    });
    holder.run = dd.createScriptRun(reentrant);
    expect(() => holder.run!.step('undo')).toThrow('called back');
  });

  it('fails a step whose shell answers with nothing where a point is needed', () => {
    const { shell } = recording({ centerOf: null, labelPoint: undefined, text: '', status: '' });
    const run = dd.createScriptRun(shell);
    run.step('select nowhere');
    expect(run.finish()).toBe('FAIL select nowhere\n--- text\n--- status\n\n');
  });
});
