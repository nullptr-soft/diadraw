import { loadDiaDraw } from '@diadraw/wasm';
import { declaredAt } from '@diadraw/web/declaration';
import { expect, it } from 'vitest';
import { declarations, destination } from './navigation';
import { renderState } from './diagram';

const source = `// 🛒
model {
  shop = system "Store"
  api = process "Checkout"
  shop -> api "Buy"
}
view main {
  include *
}
view single {
  include shop
}
`.replaceAll('\n', '\r\n');

it('round trips shapes and lines with UTF-16 offsets and CRLF, and opens a view by declaration', async () => {
  const dd = await loadDiaDraw();
  const map = dd.parse(source).sourceMap;
  const session = dd.createSession(source);
  try {
    const state = renderState(session, 'main', true);
    for (const [label, expected] of [
      ['Checkout', 'api'],
      ['Buy', 'shop -> api "Buy"'],
    ] as const) {
      const target = destination(map, source.indexOf(label), state);
      const spans = declarations(map, state.view, target.selection!);
      expect(spans.map(({ from, to }) => source.slice(from, to))).toEqual([expected]);
    }
    expect(destination(map, source.indexOf('single'), state)).toEqual({ view: 'single' });
    expect(destination(map, 0, state).message).toContain('Nothing');
    expect(
      destination(map, source.indexOf('Checkout'), renderState(session, 'single', true)).message,
    ).toContain('not in this view');
    expect(
      declarations(map, state.view, { elements: ['constructor', 'notHere'], relationships: [] }),
    ).toEqual([]);
  } finally {
    session.dispose();
  }
});

it('finds the innermost declaration and ignores an unavailable map', async () => {
  const text = 'model {\n app = system {\n child = container\n }\n}\n';
  const map = (await loadDiaDraw()).parse(text).sourceMap;
  expect(declaredAt(map, text.indexOf('container'))).toEqual({ element: 'app.child' });
  expect(declaredAt(undefined, 0)).toEqual({});
});
