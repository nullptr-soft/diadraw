import { beforeEach, afterEach, expect, it } from 'vitest';
import { loadDiaDraw, type Session, type DiaDraw } from '@diadraw/wasm';
import {
  diagramOptions,
  describeDiagram,
  editDiagram,
  removeTheme,
  editImport,
  editKind,
  editContents,
  editLayout,
  editProperties,
  propertyPlan,
  describeProperties,
  visibleSubject,
} from './properties';
import { patches } from './canvas-edit';

const source = `// 📦 untouched comment
model {
  shop = system "Store"
  api = process "Checkout"
  shop -> api "Buy"
}
view main {
  include *
  layout layered direction right
}
style api { fill "#112233" }
`;

let session: Session;
let dd: DiaDraw;
const element = { kind: 'element', id: 'api' } as const;
const line = { kind: 'relationship', id: 'shop->api' } as const;

beforeEach(async () => {
  dd = await loadDiaDraw();
  session = dd.createSession(source);
  session.render('main');
});

afterEach(() => session.dispose());

function edit(subject: Parameters<typeof editProperties>[2], value: unknown, action = 'fields') {
  const before = session.source;
  const { update, selection } = editProperties(session, 'main', subject, action, value);
  expect(update).toBeDefined();
  let patched = before;
  for (const e of [...patches(before, update!)].sort((a, b) => b.from - a.from)) {
    patched = patched.slice(0, e.from) + e.insert + patched.slice(e.to);
  }
  expect(patched).toBe(session.source);
  expect(patched).toContain('// 📦 untouched comment');
  expect(session.state().diagnostics.filter((d) => d.severity === 'error')).toEqual([]);
  return selection!;
}

const describe = (subject: Parameters<typeof editProperties>[2]) =>
  describeProperties(dd, session, 'main', subject, session.render('main'));

it('reads the selected shape and its own style and rejects absent items', () => {
  const drawing = session.render('main');
  expect(visibleSubject(drawing, 'element', 'api')).toEqual(element);
  expect(visibleSubject(drawing, 'relationship', 'shop->api')).toEqual(line);
  expect(visibleSubject(drawing, 'element', 'toString')).toBeUndefined();
  // One its notation draws as a row in another (an interface a component lists) is shown too.
  const listing = { ...drawing, listed: ['orders'] };
  expect(visibleSubject(listing, 'element', 'orders')).toEqual({ kind: 'element', id: 'orders' });
  const data = describe(element)!;
  expect(data.element?.style?.fill).toBe('#112233');
  // It holds nothing, so it has no direction of its own to set.
  expect(data.flow).toBeUndefined();
});

it('preserves the source outside the edited label in the editor', () => {
  const { update } = editProperties(session, 'main', element, 'fields', { name: 'Checkout 🛒' });
  const edits = patches(source, update!);
  expect(edits.length).toBeGreaterThan(0);
  expect(
    edits.every(
      (edit) => edit.from >= source.indexOf('api =') && edit.to < source.indexOf('shop ->'),
    ),
  ).toBe(true);
});

it('updates labels and tags without losing appearance and follows renamed references', () => {
  edit(element, { name: 'Order 🛒', tags: 'service, internal', description: 'Handles orders' });
  expect(session.state().model.elements.api?.tags).toEqual(['service', 'internal']);
  expect(session.source).toContain('Order 🛒');
  expect(session.source).toContain('#112233');
  expect(edit(element, { id: 'orders' }).elements).toEqual(['orders']);
  expect(session.source).toContain('shop -> orders');
  expect(session.source).toContain('style orders');
});

it('writes and clears the selected element’s own style and keeps shared rules', () => {
  edit(element, { style: 'fill=#aabbcc;strokeWidth=2', sharedStyles: 'process: stroke=#445566' });
  expect(session.source).toContain('#aabbcc');
  expect(session.source).toContain('#445566');
  edit(element, { style: '' });
  expect(session.source).not.toContain('style api');
  expect(session.source).toContain('#445566');
});

it('supports style tags', () => {
  const tag = describe(element)!.swatches[0]!.tag;
  edit(element, tag, 'tag');
  expect(session.state().model.elements.api?.tags).toContain(tag);
});

it('gives a container its own direction and leaves the view alone', () => {
  session.setSource(
    source.replace(
      'system "Store"',
      'system "Store" {\n    web = container\n    db = database\n    web -> db\n  }',
    ),
  );
  const shop = { kind: 'element', id: 'shop' } as const;
  expect(describe(shop)!.flow).toEqual({ around: 'right', read: true });
  edit(shop, 'down', 'direction');
  expect(session.source).toContain('layout of shop direction down');
  expect(session.state().model.views.main?.layout.direction).toBe('right');
  expect(describe(shop)!.flow).toEqual({ own: 'down', around: 'right', read: true });
  edit(shop, '', 'direction');
  expect(session.source).not.toContain('layout of');
  expect(() => edit(shop, 'sideways', 'direction')).toThrow('not a direction');
});

it('edits the layout of the active view and rejects what is not one', () => {
  expect(describeDiagram(dd, session, 'main').layout).toEqual({
    view: 'main',
    options: { algorithm: 'layered', direction: 'right' },
    scenario: false,
  });
  editLayout(session, 'main', { field: 'algorithm', value: 'tree' });
  editLayout(session, 'main', { field: 'spacing', value: '30' });
  expect(session.source).toContain('layout tree direction right spacing 30');
  expect(session.source).toContain('// 📦 untouched comment');
  expect(editLayout(session, 'main', { field: 'spacing', value: '30' }).update).toBeUndefined();
  const before = session.source;
  for (const value of [
    undefined,
    { field: 'algorithm', value: 'circular' },
    { field: 'direction', value: 'sideways' },
    { field: 'spacing', value: '-5' },
    { field: 'spacing', value: 40 },
    { field: 'constructor', value: 'tree' },
  ]) {
    expect(() => editLayout(session, 'main', value)).toThrow();
  }
  expect(() => editLayout(session, 'gone', { field: 'spacing', value: '30' })).toThrow();
  expect(session.source).toBe(before);
});

it('edits what the active view shows and rejects what is not there', () => {
  expect(describeDiagram(dd, session, 'main').contents).toMatchObject({
    view: 'main',
    of: '',
    shows: 'all',
    exclude: '',
  });
  const set = (field: string, value: string) => editContents(dd, session, 'main', { field, value });
  set('exclude', 'api');
  expect(session.source).toContain('  exclude api\n');
  set('include', 'shop, person');
  expect(session.state().model.views.main?.include).toEqual(['shop', 'kind:person']);
  set('of', 'shop');
  expect(session.source).toContain('view main of shop {');
  expect(session.source).toContain('// 📦 untouched comment');
  expect(describeDiagram(dd, session, 'main').contents).toMatchObject({
    of: 'shop',
    shows: 'list',
    include: 'shop\nperson',
    exclude: 'api',
  });
  expect(set('of', 'shop').update).toBeUndefined();
  const before = session.source;
  expect(() => set('include', 'ghost')).toThrow('"ghost" is not an element or a kind');
  for (const value of [
    undefined,
    { field: 'of', value: 'ghost' },
    { field: 'autonumber', value: true },
    { field: 'constructor', value: 'shop' },
  ]) {
    expect(() => editContents(dd, session, 'main', value)).toThrow();
  }
  expect(() => editContents(dd, session, 'gone', { field: 'of', value: 'shop' })).toThrow();
  expect(session.source).toBe(before);
});

it('edits both ends, names the connection and follows it through reversal', () => {
  const sel = edit(line, {
    label: 'Buy now',
    name: 'payment',
    sourceRole: 'buyer',
    targetMultiplicity: '0..*',
  });
  expect(sel.relationships).toEqual(['payment']);
  const named = { ...line, id: 'payment' };
  expect(describe(named)?.relationship?.targetEnd?.multiplicity).toBe('0..*');
  expect(edit(named, null, 'reverse').relationships).toEqual(['payment']);
  expect(session.state().model.relationships.payment?.targetEnd?.role).toBe('buyer');
});

it('makes a connection go both ways, and one way again', () => {
  const before = session.source;
  expect(edit(line, { arrow: '<->' }).relationships).toEqual([line.id]);
  expect(describe(line)?.relationship?.bidirectional).toBe(true);
  expect(session.source).toBe(before.replace('shop -> api', 'shop <-> api'));
  edit(line, { arrow: '->' });
  expect(session.source).toBe(before);
});

it('follows the derived id of an unnamed connection after reversal', () => {
  const sel = edit(line, null, 'reverse');
  expect(sel.relationships).toEqual(['api->shop']);
  expect(visibleSubject(session.render('main'), 'relationship', sel.relationships[0])).toEqual({
    ...line,
    id: 'api->shop',
  });
});

it('gives an unnamed connection a style block and keeps it selected', () => {
  const id = edit(line, { style: 'stroke=#112244;strokeWidth=2' }).relationships[0]!;
  expect(id).not.toBe(line.id);
  const named = { ...line, id };
  expect(describe(named)?.relationship?.style?.stroke).toBe('#112244');
  edit(named, { style: '', name: '' });
  expect(session.source).not.toContain('#112244');
});

it('rejects invalid fields without changing the model', () => {
  expect(propertyPlan(session, element, { id: 'shop' }).problems.id).toBeTruthy();
  expect(propertyPlan(session, line, { facts: 'missing' }).problems.facts).toBeTruthy();
  for (const value of [
    { id: 'shop' },
    { replaceSource: 'bad' },
    { style: { fill: 'blue' } },
    { kind: 'no such kind' },
  ]) {
    expect(() => editProperties(session, 'main', element, 'fields', value)).toThrow();
    expect(session.source).toBe(source);
  }
});

it('edits model metadata and leaves diagram styles and source comments intact', () => {
  const update = editDiagram(session, 'main', { title: 'Market 🏬', description: 'One\nTwo' })
    .update!;
  expect(update.source).toContain('// 📦 untouched comment');
  expect(describeDiagram(dd, session, 'main').fields).toMatchObject({
    title: 'Market 🏬',
    description: 'One\nTwo',
    styles: 'api: fill=#112233',
  });
  expect(editDiagram(session, 'main', { title: 'Market 🏬' }).update).toBeUndefined();
  editDiagram(session, 'main', { title: '', description: '' });
  expect(session.state().model.title).toBeUndefined();
  expect(session.state().model.description).toBeUndefined();
});

it('keeps a view override separate from the document theme and restores inheritance', () => {
  session.setSource(source + 'view second { include * }\n');
  editDiagram(session, 'main', { theme: 'ocean' });
  editDiagram(session, 'main', { viewTheme: 'forest' });
  expect(describeDiagram(dd, session, 'main').fields).toMatchObject({
    theme: 'ocean',
    viewTheme: 'forest',
  });
  expect(describeDiagram(dd, session, 'second').fields).toMatchObject({
    theme: 'ocean',
    viewTheme: '',
  });
  editDiagram(session, 'main', { viewTheme: '' });
  expect(session.state().model.views.main?.theme).toBeUndefined();
  expect(session.state().model.theme).toBe('ocean');
});

it('creates and edits a theme and its rules while keeping independent style blocks', () => {
  editDiagram(session, 'main', { theme: 'ocean' });
  editDiagram(session, 'main', { theme: 'market' });
  const data = describeDiagram(dd, session, 'main');
  expect(diagramOptions(dd, session, 'main', 'theme').items.map((i) => i.value)).toContain(
    'market',
  );
  expect(diagramOptions(dd, session, 'main', 'extends').items.map((i) => i.value)).not.toContain(
    'market',
  );
  expect(diagramOptions(dd, session, 'main', 'viewTheme').items[0]?.value).toBe('');
  expect(() => diagramOptions(dd, session, 'main', 'title')).toThrow();
  expect(data.fields).toMatchObject({ declared: 'market', extends: 'ocean' });
  editDiagram(session, 'main', {
    extends: 'forest',
    themeKeys: 'background=#eeeeff',
    themeRules: 'process: fill=#ccffaa',
  });
  const fields = describeDiagram(dd, session, 'main').fields;
  expect(fields).toMatchObject({
    extends: 'forest',
    themeKeys: 'background=#eeeeff',
    themeRules: 'process: fill=#ccffaa',
  });
  editDiagram(session, 'main', { styles: 'api: fill=#aabbcc' });
  expect(describeDiagram(dd, session, 'main').fields).toMatchObject({
    ...fields,
    styles: 'api: fill=#aabbcc',
  });
  expect(session.render('main').nodes.api).toBeDefined();
});

it('renames and removes the theme that the view is drawn with', () => {
  editDiagram(session, 'main', { theme: 'ocean' });
  editDiagram(session, 'main', { theme: 'market' });
  editDiagram(session, 'main', { themeName: 'house' });
  expect(session.state().model).toMatchObject({
    theme: 'house',
    themes: [{ name: 'house', extends: 'ocean' }],
  });
  expect(() => editDiagram(session, 'main', { themeName: 'dark' })).toThrow(/already/);
  expect(() => removeTheme(session, 'main', 1)).toThrow();
  expect(() => removeTheme(session, 'main', 'market')).toThrow();
  removeTheme(session, 'main', 'house');
  expect(session.state().model.theme).toBe('ocean');
  expect(session.state().model.themes ?? []).toEqual([]);
});

it('adds, changes, renames and removes the kinds of the document', () => {
  const none = { shape: '', style: '', compartments: [] };
  editKind(session, 'main', { fields: { ...none, name: 'phase', base: 'process' } });
  const { kinds, kindChoices } = describeDiagram(dd, session, 'main');
  expect(kinds).toEqual([
    { ...none, name: 'phase', base: 'process', lines: false, declaredIn: '' },
  ]);
  expect(kindChoices.bases).toContain('phase');
  const compartments = [{ name: 'risk', title: 'Risks', keepEmpty: true, placement: 'corner' }];
  editKind(session, 'main', { name: 'phase', fields: { ...kinds[0], compartments } });
  editKind(session, 'main', { name: 'phase', fields: { ...kinds[0], compartments, name: 'step' } });
  expect(session.state().model.kinds).toEqual([{ name: 'step', base: 'process', compartments }]);

  const { source } = session;
  const step = { ...kinds[0], name: 'step' };
  for (const value of [
    undefined,
    { name: 1 },
    { name: 'phase' },
    { name: 'step', fields: null },
    { name: 'step', fields: { ...step, shape: 1 } },
    { name: 'step', fields: { ...step, compartments: 'risk' } },
    { name: 'step', fields: { ...step, compartments: ['risk'] } },
    { name: 'step', fields: { ...step, compartments: [{ name: 'risk', keepEmpty: 'yes' }] } },
    { name: 'step', fields: { ...step, compartments: [{ name: 'risk', other: 1 }] } },
    { name: 'step', fields: { ...step, base: 'nothing' } },
  ]) {
    expect(() => editKind(session, 'main', value)).toThrow();
  }
  expect(() => editKind(session, 'gone', { name: 'step' })).toThrow(/no longer/);
  expect(session.source).toBe(source);
  editKind(session, 'main', { name: 'step' });
  expect(session.state().model.kinds ?? []).toEqual([]);
});

it('adds, changes and removes the imports of the document', () => {
  const { source } = session;
  const edit = (value: unknown) => editImport(dd, session, 'main', value);
  edit({ type: 'add', name: 'flowchart' });
  const { imports, importChoices } = describeDiagram(dd, session, 'main');
  expect(imports).toMatchObject([{ id: 'fc', name: 'flowchart', builtin: true }]);
  expect(importChoices).toContain('uml');
  expect(importChoices).not.toContain('flowchart');
  edit({ type: 'alias', id: 'fc', value: 'flow' });
  edit({ type: 'version', id: 'flow', value: '^1' });
  expect(session.source).toContain('import "flowchart@^1" as flow');
  const imported = session.source;
  for (const value of [
    undefined,
    { type: 'add' },
    { type: 'add', name: 'none.draw' },
    { type: 'remove', id: 'flow' },
    { type: 'remove', id: 'gone', file: false },
    { type: 'alias', id: 'flow', value: 1 },
    { type: 'alias', id: 'flow', value: 'tag' },
    { type: 'other', id: 'flow', value: 'x' },
  ]) {
    expect(() => edit(value)).toThrow();
  }
  expect(() => editImport(dd, session, 'gone', { type: 'add', name: 'uml' })).toThrow(/no longer/);
  expect(session.source).toBe(imported);
  edit({ type: 'remove', id: 'flow', file: false });
  expect(session.source).toBe(source);
});

it('rejects malformed, stale and redirected diagram changes without touching the source', () => {
  for (const patch of [
    { theme: 'bad theme' },
    { declared: 'wrong' },
    { viewNotation: 'unknown' },
    { unknown: 'value' },
    { title: 1 },
    { styles: 'wrong' },
  ]) {
    expect(() => editDiagram(session, 'main', patch)).toThrow();
    expect(session.source).toBe(source);
  }
  expect(() => editDiagram(session, 'absent', { title: 'Wrong view' })).toThrow();
  expect(session.source).toBe(source);
});

it('offers the library notations and can set or clear one on a single view', () => {
  session.setSource(
    'import "er"\nmodel {\n  shop = er:entity "Store"\n}\nview main { include * }\nview other { include * }\n',
  );
  expect(diagramOptions(dd, session, 'main', 'viewNotation').items.map((n) => n.value)).toContain(
    'er:chen',
  );
  editDiagram(session, 'main', { viewNotation: 'er:chen' });
  expect(session.state().model.views.main?.notation).toBe('er:chen');
  expect(session.state().model.views.other?.notation).toBeUndefined();
  editDiagram(session, 'main', { viewNotation: '' });
  expect(session.state().model.views.main?.notation).toBeUndefined();
});

it('offers the right interior action only on element properties', () => {
  expect(describe(line)?.interior).toBeUndefined();
  expect(describe(element)?.interior).toEqual({
    view: 'api',
    exists: false,
  });
  session.addView('components', 'api');
  expect(describe(element)?.interior).toEqual({
    view: 'components',
    exists: true,
  });
});
