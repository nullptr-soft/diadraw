import { afterEach, beforeEach, expect, it } from 'vitest';
import { loadDiaDraw, type Session } from '@diadraw/wasm';
import { editConnection } from './connections';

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

it('rejects commands for the wrong selection without changing the source', () => {
  expect(() => editConnection(session, 'main', line, 'addPort')).toThrow();
  expect(() => editConnection(session, 'main', api, 'drawAsLine')).toThrow();
  expect(session.source).toBe(source);
});
