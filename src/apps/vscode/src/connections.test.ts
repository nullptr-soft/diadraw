import { afterEach, beforeEach, expect, it } from 'vitest';
import { loadDiaDraw, type Session } from '@diadraw/wasm';
import { connectionTargets, editConnection } from './connections';
import { renderState } from './diagram';
import { shownOf } from './navigation';
import { visibleSubject } from './properties';

const source = `// keep the diagram title
model {
  api = component "API"
  cart = component "Cart"
  api -> cart "read"
}
view main {
  include *
}
`;
const api = { kind: 'element', id: 'api' } as const;
const line = { kind: 'relationship', id: 'api->cart' } as const;
let session: Session;
beforeEach(async () => {
  session = (await loadDiaDraw()).createSession(source);
  session.render('main');
});

afterEach(() => session.dispose());

it('adds a port, selects it, then adds a provided interface on that port', () => {
  const port = editConnection(session, 'main', api, 'addPort');
  const id = port.selection!.elements[0]!;
  expect(id).toMatch(/^api\./);
  expect(port.update?.source).toContain('= port');
  const added = editConnection(session, 'main', { kind: 'element', id }, 'addProvidedInterface');
  const target = added.selection!.elements[0]!;
  expect(added.update?.source).toContain(`${id} -[uml:provides]-> ${target}`);
  expect(session.isInterfaceLine(`${id}->${target}`)).toBe(true);
  expect(session.source).toContain('// keep the diagram title');
});

it('shows a new port and interface in a view that lists its elements', () => {
  session.setSource(source.replace('include *', 'include api // one part'));
  editConnection(session, 'main', api, 'addPort');
  const { selection } = editConnection(session, 'main', api, 'addRequiredInterface');
  const target = selection!.elements[0]!;
  expect(session.source).toContain(`  include api ${target} // one part\n`);
  expect(session.render('main').elements).toEqual(expect.arrayContaining(['api.port1', target]));
});

it('keeps an interface selected that a component lists as a row', () => {
  session.setSource(`import "uml"
model {
  shop = uml:component "Shop"
}
view main {
  include *
  notation uml:interfacelists
}
`);
  const shop = { kind: 'element', id: 'shop' } as const;
  const { selection } = editConnection(session, 'main', shop, 'addProvidedInterface');
  const drawing = session.render('main');
  expect(drawing.listed).toEqual(selection!.elements);
  expect(shownOf(drawing, selection!)).toEqual(selection);
  expect(visibleSubject(drawing, 'element', selection!.elements[0])).toBeDefined();
  expect(shownOf(drawing, { elements: ['gone'], relationships: ['gone'] })).toEqual({
    elements: [],
    relationships: [],
  });
});

it('keeps of a selection what the drawing shows, groups included', () => {
  session.setSource(
    'model {\n  group "G" { a = process }\n  group "Empty" { }\n}\nview main {\n  include *\n}\n',
  );
  const drawing = session.render('main');
  const all = { elements: ['a', 'gone'], relationships: [], groups: ['G', 'Empty', 'gone'] };
  expect(shownOf(drawing, all)).toEqual({ elements: ['a'], relationships: [], groups: ['G'] });
  expect(shownOf(undefined, all)).toEqual({ elements: [], relationships: [], groups: [] });
});

it('switches an interface line both ways but refuses ordinary relationships', () => {
  const added = editConnection(session, 'main', api, 'addRequiredInterface');
  const target = added.selection!.elements[0]!;
  const link = { kind: 'relationship', id: `api->${target}` } as const;
  expect(added.update?.source).toContain('uml:requires');
  const switched = editConnection(session, 'main', link, 'switchInterface');
  expect(switched.selection?.relationships).toEqual([link.id]);
  expect(switched.update?.source).toContain('uml:provides');
  editConnection(session, 'main', link, 'switchInterface');
  expect(session.source).toBe(added.update?.source);
  expect(() => editConnection(session, 'main', line, 'switchInterface')).toThrow(/interface/);
});

it.each(['drawAsLine', 'drawAsConnectors'])(
  'restores a line with %s or an empty label',
  (action) => {
    const label = session.freeConnectorLabel('main');
    const result = editConnection(session, 'main', line, 'drawAsConnectors', `  ${label} `);
    expect(result.selection?.relationships).toEqual([line.id]);
    expect(session.connectorLabel('main', line.id)).toBe(label);
    expect(session.render('main').ends[line.id]).toBeDefined();
    editConnection(session, 'main', line, 'drawAsConnectors', 'B');
    expect(session.connectorLabel('main', line.id)).toBe('B');
    editConnection(session, 'main', line, action, '  ');
    expect(session.connectorLabel('main', line.id)).toBeUndefined();
    expect(session.source).toContain('api -> cart "read"');
  },
);

it('offers the other shapes and the lines of the view to connect to', () => {
  session.setSource(source.replace('  api ->', '  known = cart -> api\n  api ->'));
  expect(connectionTargets(renderState(session, 'main', true), 'api')).toEqual([
    { label: 'Cart', description: 'cart', target: 'cart' },
    { label: 'known', description: 'line known', target: { relationship: 'known' } },
    { label: 'read', description: 'line api->cart', target: { relationship: 'api->cart' } },
  ]);
  expect(connectionTargets({ views: [], view: undefined }, 'api')).toEqual([]);
});

it('offers a line that a notation draws as a box once, by the line’s name', () => {
  session.setSource(`import "er"
model {
  a = er:entity "A"
  b = er:entity "B"
  owns = a -[er:relates]-> b
}
view main {
  include *
  notation er:chen
}
`);
  expect(connectionTargets(renderState(session, 'main', true), 'a')).toEqual([
    { label: 'B', description: 'b', target: 'b' },
    { label: 'owns', description: 'line owns', target: '~owns' },
  ]);
});

it('keeps a line selected that takes a name to be drawn as connectors', () => {
  // In a view of `a` the name `enrol` is the element's, so the line can't go by its ends.
  session.setSource(`model {
  a = container {
    enrol = process
    x = process
  }
  b = container
  enrol = a -> b
  a.x -> enrol "says"
}
view main of a {
  include *
  include b
}
`);
  session.render('main');
  const says = { kind: 'relationship', id: 'a.x->enrol' } as const;
  const edited = editConnection(session, 'main', says, 'drawAsConnectors', 'K');
  expect(edited.selection).toEqual({ elements: [], relationships: ['says'] });
  expect(session.source).toContain('  connector "K" says\n');
});

it('rejects commands for the wrong selection without changing the source', () => {
  expect(() => editConnection(session, 'main', line, 'addPort')).toThrow();
  expect(() => editConnection(session, 'main', api, 'drawAsLine')).toThrow();
  expect(session.source).toBe(source);
});
