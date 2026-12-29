import { afterEach, beforeEach, expect, it } from 'vitest';
import { loadDiaDraw, type Session } from '@diadraw/wasm';
import { ShapeClipboard } from './clipboard';
import { patches } from './canvas-edit';

const source = `// 🛒 keep this comment
model {
  shop = system "Store" {
    api = container "API"
    db = database "Orders"
    api -> db "read"
  }
  user = person "Customer"
  user -> shop.api "visit"
}
view main {
  include *
}
view people {
  include user
}
view inside of shop {
  include *
}
style shop { fill "#112233" }
`;

let session: Session;
let clipboard: ShapeClipboard;
beforeEach(async () => {
  session = (await loadDiaDraw()).createSession(source);
  clipboard = new ShapeClipboard();
});

afterEach(() => session.dispose());

function edit(action: string, elements: string[], view = 'main') {
  const before = session.source;
  const result = clipboard.edit(session, session.render(view), action, elements);
  expect(result.update).toBeDefined();
  let patched = before;
  for (const { from, to, insert } of [...patches(before, result.update!)].sort(
    (a, b) => b.from - a.from,
  )) {
    patched = patched.slice(0, from) + insert + patched.slice(to);
  }
  expect(patched).toBe(session.source);
  expect(session.state().diagnostics.filter((d) => d.severity === 'error')).toEqual([]);
  return result.selection?.elements;
}

it('copies a parent once, keeps styles and internal lines, and selects only pasted roots', () => {
  clipboard.copy(session, session.render('main'), ['shop', 'shop.api']);
  expect(session.source).toBe(source);
  expect(edit('pasteShapes', [])).toEqual(['shop_2']);
  const { model } = session.state();
  expect(model.elements['shop_2.api']?.parent).toBe('shop_2');
  expect(model.elements['shop_2.db']?.name).toBe('Orders');
  expect(Object.values(model.relationships).filter((line) => line.label === 'read')).toHaveLength(
    2,
  );
  expect(Object.values(model.relationships).filter((line) => line.label === 'visit')).toHaveLength(
    1,
  );
  expect(model.styles).toContainEqual(
    expect.objectContaining({
      kind: 'shop_2',
      style: expect.objectContaining({ fill: '#112233' }),
    }),
  );
  expect(session.source).toContain('// 🛒 keep this comment');
});

it('pastes repeatedly in another scope and includes new roots in explicit views', () => {
  clipboard.copy(session, session.render('main'), ['shop.api']);
  expect(edit('pasteShapes', [], 'inside')).toEqual(['shop.api_2']);
  expect(edit('pasteShapes', [], 'inside')).toEqual(['shop.api_3']);
  expect(edit('pasteShapes', [], 'people')).toEqual(['api']);
  expect(session.state().model.views.people?.include).toContain('api');
  expect(session.render('people').nodes.api).toBeDefined();
});

it('keeps the previous copy after Duplicate and after a rejected selection', () => {
  const drawing = session.render('main');
  clipboard.copy(session, drawing, ['user']);
  expect(edit('duplicateShapes', ['shop'])).toEqual(['shop_2']);
  expect(() => clipboard.copy(session, session.render('people'), ['shop'])).toThrow();
  expect(edit('pasteShapes', [])).toEqual(['user_2']);
});

it('cuts in one edit and can paste in a different document', async () => {
  expect(edit('cutShapes', ['user'])).toEqual([]);
  expect(session.state().model.elements.user).toBeUndefined();
  const destination = (await loadDiaDraw()).createSession('model {\n}\n');
  try {
    const pasted = clipboard.edit(destination, destination.render('default'), 'pasteShapes', []);
    expect(pasted.selection?.elements).toEqual(['user']);
    expect(destination.state().model.elements.user?.name).toBe('Customer');
  } finally {
    destination.dispose();
  }
});

it('rejects invalid requests without modifying the source', () => {
  const drawing = session.render('main');
  for (const ids of [null, [], [1], ['user', '__proto__'], ['absent']]) {
    expect(() => clipboard.edit(session, drawing, 'cutShapes', ids)).toThrow();
  }
  expect(() => clipboard.edit(session, drawing, 'pasteShapes', [])).toThrow();
  expect(() => clipboard.edit(session, drawing, 'unknown', ['user'])).toThrow();
  expect(session.source).toBe(source);
});
