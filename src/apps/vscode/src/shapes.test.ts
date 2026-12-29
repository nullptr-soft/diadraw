import { loadDiaDraw, type DiaDraw, type Session } from '@diadraw/wasm';
import { afterEach, beforeAll, beforeEach, expect, it } from 'vitest';
import { Shapes } from './shapes';
import { patches } from './canvas-edit';

let dd: DiaDraw;
let shapes: Shapes;
let session: Session;
const initial = '// 🛒 keep this\nmodel {\n  shop = system "Store"\n}\n';

beforeAll(async () => {
  dd = await loadDiaDraw();
  shapes = new Shapes(dd);
});

beforeEach(() => {
  session = dd.createSession(initial);
});

afterEach(() => session.dispose());

function add(label: string, view = 'default', selected?: string) {
  const tile = shapes.page('Common shapes', label, 0).tiles.find((tile) => tile.label === label)!;
  const before = session.source;
  const { update, selection } = shapes.insert(session, view, tile.key, selected);
  let patched = before;
  for (const edit of [...patches(before, update!)].sort((a, b) => b.from - a.from)) {
    patched = patched.slice(0, edit.from) + edit.insert + patched.slice(edit.to);
  }
  expect(patched).toBe(session.source);
  expect(session.state().diagnostics.filter((d) => d.severity === 'error')).toEqual([]);
  return selection?.elements[0];
}

it('pages the gallery and searches across libraries using refs and labels', () => {
  expect(shapes.libraries).toContain('Google Cloud');
  const first = shapes.page('AWS', '', 0);
  expect(first.total).toBeGreaterThan(24);
  expect(first.tiles).toHaveLength(24);
  expect(first.tiles[0]?.icon).toContain('xmlns=');
  expect(shapes.page('AWS', '', 24).tiles[0]?.key).not.toBe(first.tiles[0]?.key);
  expect(shapes.page('AWS', ' flowchart:predefined ', 0).tiles[0]?.label).toBe(
    'Predefined process',
  );
  expect(shapes.page('ER', 'no-match-here', 0).tiles).toEqual([]);
});

it('creates a common shape inside the active view and selects it', () => {
  session.setSource(initial + 'view Inside of shop {\n  include *\n}\n');
  const id = add('database', 'Inside')!;
  expect(id).toMatch(/^shop\./);
  expect(session.render('Inside').nodes[id]).toBeDefined();
  expect(session.source).toContain('// 🛒 keep this');
});

it('adds a use and element in one edit, reuses the alias and avoids collisions', () => {
  session.setSource(initial.replace('shop =', 'fc ='));
  add('Predefined process');
  add('Predefined process');
  expect(session.source.match(/import "flowchart/g)).toHaveLength(1);
  const alias = session.state().model.libraries?.[0]?.alias;
  expect(alias).not.toBe('fc');
  expect(session.source).toContain(alias + ':predefined');
});

it('respects a custom alias and places an ER attribute in the selected table', () => {
  session.setSource('import "er" as data\nmodel {\n  customer = data:entity\n}\n');
  const id = add('Attribute', 'default', 'customer');
  expect(id).toMatch(/^customer\./);
  expect(session.source).toContain('data:attribute');
  expect(session.source.match(/import "er/g)).toHaveLength(1);
});

it('expands a library fragment and keeps existing text intact', () => {
  add('Approval loop');
  expect(session.source).toContain('import "bpmn');
  expect(session.source).toContain('shop = system "Store"');
  expect(Object.keys(session.state().model.elements).length).toBeGreaterThan(2);
});

it('shows what it adds in a view that lists its elements', () => {
  session.setSource(initial + 'view some {\n  include shop // the main part\n}\n');
  const id = add('database', 'some')!;
  expect(session.render('some').nodes[id]).toBeDefined();
  expect(session.source).toContain(`  include shop ${id} // the main part\n`);
  const before = Object.keys(session.state().model.elements);
  add('Approval loop', 'some');
  const after = Object.keys(session.state().model.elements);
  expect(after.length).toBeGreaterThan(before.length);
  expect(session.render('some').elements).toEqual(expect.arrayContaining(after));
  expect(session.source).toContain('// the main part\n');
});

it('rejects unknown keys without modifying the model', () => {
  expect(() => shapes.insert(session, 'default', -1)).toThrow('Unknown shape');
  expect(session.source).toBe(initial);
});

it('uses the document alias for a library shape with no kind', () => {
  session.setSource('import "c4" as architecture\n' + initial);
  const id = add('External person')!;
  expect(session.source).toContain('shape "architecture:person_ext"');
  expect(session.render('default').nodes[id]).toBeDefined();
});

it('rolls back a newly added library if the core refuses the element', () => {
  const failing: Session = {
    ...session,
    get source() {
      return session.source;
    },
    create: () => {
      throw new Error('Insertion refused');
    },
  };
  const item = shapes.page('Flowchart', 'Predefined process', 0).tiles[0]!;
  expect(() => shapes.insert(failing, 'default', item.key)).toThrow('Insertion refused');
  expect(session.source).toBe(initial);
});
