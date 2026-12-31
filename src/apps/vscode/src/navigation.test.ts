import { loadDiaDraw } from '@diadraw/wasm';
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
  const session = dd.createSession(source);
  const map = session.sourceMap();
  const declared = (text: string) => session.declaredAt(source.indexOf(text));
  try {
    const state = renderState(session, 'main', true);
    for (const [label, expected] of [
      ['Checkout', 'api'],
      ['Buy', 'shop -> api "Buy"'],
    ] as const) {
      const target = destination(declared(label), state);
      const spans = declarations(map, state.view, target.selection!);
      expect(spans.map(({ from, to }) => source.slice(from, to))).toEqual([expected]);
    }
    expect(destination(declared('single'), state)).toEqual({ view: 'single' });
    expect(destination(session.declaredAt(0), state).message).toContain('Nothing');
    expect(
      destination(declared('Checkout'), renderState(session, 'single', true)).message,
    ).toContain('not in this view');
    expect(
      declarations(map, state.view, { elements: ['constructor', 'notHere'], relationships: [] }),
    ).toEqual([]);
  } finally {
    session.dispose();
  }
});
