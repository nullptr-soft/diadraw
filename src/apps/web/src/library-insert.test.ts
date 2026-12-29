import { describe, expect, it } from 'vitest';
import { loadDiaDraw, type PaletteItem } from '@diadraw/wasm';
import { insertFragment, insertion } from './library-insert';

const item = (
  type: PaletteItem['type'],
  alias: string,
  id: string,
  kind?: string,
): PaletteItem => ({
  type,
  alias,
  library: alias,
  id,
  ref: `${alias}:${id}`,
  label: id,
  category: '',
  ...(kind !== undefined && { kind }),
  keywords: [],
});

// Inserting a library's item from the palette writes its kind and shape as the language names a
// library's: `alias:name`, never the `alias.name` the core refuses.
describe('insertion', () => {
  it("writes a library shape and its kind with the library's colon", () => {
    expect(insertion(item('shape', 'c4', 'person', 'person'), 'c4')).toEqual({
      kind: 'person',
      shape: 'c4:person',
    });
    expect(insertion(item('shape', 'c4', 'web_browser', 'c4:web_browser'), 'c4')).toEqual({
      kind: 'c4:web_browser',
      shape: 'c4:web_browser',
    });
  });

  it("writes a library kind with the library's colon", () => {
    expect(insertion(item('kind', 'bpmn', 'transaction', 'bpmn:transaction'), 'bpmn')).toEqual({
      kind: 'bpmn:transaction',
    });
  });

  it('writes a composite as a shape', () => {
    expect(insertion(item('composite', 'gcp', 'zone'), 'gcp')).toEqual({ shape: 'gcp:zone' });
  });

  it('writes under the alias the document uses for the library', () => {
    expect(insertion(item('shape', 'c4', 'queue', 'c4:queue'), 'arch')).toEqual({
      kind: 'arch:queue',
      shape: 'arch:queue',
    });
    expect(insertion(item('kind', 'bpmn', 'task'), 'bp')).toEqual({ kind: 'bp:task' });
  });

  it("keeps another library's kind as it is", () => {
    expect(insertion(item('shape', 'mine', 'box', 'uml:class'), 'm')).toEqual({
      kind: 'uml:class',
      shape: 'm:box',
    });
  });
});

describe('insertFragment', () => {
  const source = `model {
  shop = system "Shop" // ours
}
view some {
  include shop // the main part
}
view all {
  include * // everything
}
`;
  const text = 'a = system "A" {\n  b = container "B"\n}\na -> shop\n';
  const added = source.replace(
    '// ours\n',
    '// ours\n  a = system "A" {\n    b = container "B"\n  }\n  a -> shop\n\n',
  );

  it('shows the fragment in a view that lists its elements', async () => {
    const dd = await loadDiaDraw();
    expect(insertFragment(dd, source, text, 'some')).toBe(
      added.replace('include shop //', 'include shop a a.b //'),
    );
  });

  it('leaves a view that shows everything as it is, and a document with an error', async () => {
    const dd = await loadDiaDraw();
    expect(insertFragment(dd, source, text, 'all')).toBe(added);
    const broken = source.replace('include *', 'include * ghost');
    expect(insertFragment(dd, broken, text, 'all')).toBe(
      added.replace('include *', 'include * ghost'),
    );
  });
});
