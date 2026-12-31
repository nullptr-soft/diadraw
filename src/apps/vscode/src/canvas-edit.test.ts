import { readFileSync } from 'node:fs';
import { loadDiaDraw, type Session, type SourceUpdate } from '@diadraw/wasm';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { editCanvas, editStep, patches, previewDrop, stayedInPlace } from './canvas-edit';
import { layerItems } from './layers';
import { renderState } from './diagram';

const source = `// 🛒 keep this comment
model {
  a = process "Basket"
  b = process "Orders"
  c = database "Inventory"
  a -> b "Buy"
}
view shop {
  include *
  layout fixed
  pin a at 10, 20 size 120, 80
  pin b at 210, 20 size 120, 80
  pin c at 210, 180 size 120, 80
}
`;

function patched(text: string, update: SourceUpdate) {
  for (const { from, to, insert } of [...patches(text, update)].sort((a, b) => b.from - a.from)) {
    text = text.slice(0, from) + insert + text.slice(to);
  }
  return text;
}

describe('canvas edits in the source document', () => {
  let session: Session;
  beforeEach(async () => {
    session = (await loadDiaDraw()).createSession(source);
    session.render('shop');
  });

  afterEach(() => session.dispose());

  const change = (action: string, detail: object) => {
    const before = session.source;
    const result = editCanvas(session, 'shop', action, detail);
    expect(result.update).toBeDefined();
    expect(patched(before, result.update!)).toBe(session.source);
    expect(session.state().diagnostics.filter((d) => d.severity === 'error')).toEqual([]);
    session.render('shop');
    return result;
  };

  it('renders the live view with the element names and line labels used for inline editing', () => {
    const state = renderState(session, 'shop', true);
    expect(state.drawing?.nodes.a?.x).toBe(10);
    expect(state.names?.a).toBe('Basket');
    expect(Object.values(state.labels!)).toContain('Buy');
    expect(state.svg).toBeUndefined();
    change('rename', { id: 'a', name: 'Order 🛒' });
    expect(session.source).toBe(source.replace('Basket', 'Order 🛒'));
    change('relabel', { id: 'a->b', label: 'Submit' });
    expect(session.source).toContain('a -> b "Submit"');
    expect(change('identifier', { id: 'b', to: 'orders' }).selection?.elements).toEqual(['orders']);
    expect(session.source).toContain('a -> orders "Submit"');
  });

  it('fits the selected shapes together without resizing their neighbours', () => {
    change('fit', { ids: ['a', 'b'] });
    expect(session.source).not.toContain('pin a at 10, 20 size 120, 80');
    expect(session.source).not.toContain('pin b at 210, 20 size 120, 80');
    expect(session.source).toContain('pin c at 210, 180 size 120, 80');
    expect(() => editCanvas(session, 'shop', 'fit', { ids: [] })).toThrow();
  });

  it('resizes a note, attaches it to a shape and fits it again', () => {
    session.setSource(
      source.replace('layout fixed', 'layout fixed\n  note "Hi" at 400, 40 // why'),
    );
    session.render('shop');
    change('resize-decoration', { index: 0, box: { x: 390, y: 40, width: 200, height: 80 } });
    expect(session.source).toContain('note "Hi" at 390, 40 size 200, 80 // why');
    change('attach-decoration', { index: 0, element: 'b', side: 'right-of' });
    expect(session.source).toContain('note "Hi" right of b size 200, 80 // why');
    change('fit-decoration', { index: 0 });
    expect(session.source).toContain('note "Hi" right of b // why');
    for (const [action, detail] of [
      ['resize-decoration', { index: 0 }],
      ['fit-decoration', { index: -1 }],
      ['attach-decoration', { index: 0, element: 'b', side: 'over' }],
    ] as const) {
      expect(() => editCanvas(session, 'shop', action, detail)).toThrow();
    }
  });

  it('keeps comments and translates a drag, resize, turn and group move to text changes', () => {
    change('drop', { id: 'a', box: { x: 50, y: 60, width: 120, height: 80 }, freeform: true });
    expect(session.source).toContain('pin a at 50, 60');
    change('resize', { id: 'a', box: { x: 50, y: 60, width: 155, height: 90 } });
    expect(session.source).toContain('size 155, 90');
    change('rotate', { id: 'a', degrees: 45 });
    expect(session.source).toContain('rotate a 45');
    change('move', { ids: ['b', 'c'], offset: { x: 30, y: 0 } });
    expect(session.source).toContain('pin c at 240, 180');
    expect(session.source).toContain('// 🛒 keep this comment');
  });

  it('moves a shape into a group and out of it, and keeps it selected', () => {
    session.setSource(
      'model {\n  group "Team" {\n    a = process // first\n    b = process\n  }\n  shop = system {\n    c = process\n  }\n}\n\nview shop {\n  include **\n}\n',
    );
    const at = { box: { x: 0, y: 0, width: 120, height: 80 }, freeform: true };
    const into = change('regroup', { id: 'shop.c', group: 'Team', ...at });
    expect(session.source).toContain('    b = process\n    c = process\n  }\n');
    expect(into.selection).toEqual({ elements: ['c'], relationships: [] });
    const out = change('regroup', { id: 'a', group: '', ...at });
    expect(session.source).toContain('  }\n  a = process // first\n');
    expect(out.selection).toEqual({ elements: ['a'], relationships: [] });
    for (const detail of [
      { id: 'a', ...at },
      { id: 'a', group: 'Team' },
    ]) {
      expect(() => editCanvas(session, 'shop', 'regroup', detail)).toThrow('Invalid canvas');
    }
  });

  it('previews the same placement as a drop without touching the document', () => {
    const drawing = session.render('shop');
    const move = { id: 'a', box: { ...drawing.nodes.a!, x: 54.2, y: 80.8 }, freeform: true };
    expect(previewDrop(session, 'shop', drawing, move)).toMatchObject({
      kind: 'pinAt',
      element: 'a',
      x: 54,
      y: 81,
    });
    for (const invalid of [
      { ...move, id: 'missing' },
      { ...move, box: { ...move.box, x: NaN } },
      { ...move, freeform: 1 },
    ]) {
      expect(previewDrop(session, 'shop', drawing, invalid)).toBeUndefined();
    }
    expect(session.source).toBe(source);
    change('drop', move);
    expect(session.source).toContain('pin a at 54, 81');
  });

  it('previews relative order in a layered view before committing it', () => {
    session.setSource(`model {
  a = process
  b = process
  c = process
  a -> b
  a -> c
}
view shop {
  include *
}
`);
    const before = session.source;
    const drawing = session.render('shop');
    const b = drawing.nodes.b!;
    const c = drawing.nodes.c!;
    const move = { id: 'c', box: { ...c, x: b.x + (c.x > b.x ? -400 : 400) }, freeform: false };
    const hint = previewDrop(session, 'shop', drawing, move);
    expect(hint?.kind).toBe('order');
    expect(session.source).toBe(before);
    change('drop', move);
    expect(session.source).toContain(c.x > b.x ? 'order c b' : 'order b c');
  });

  it('updates line selection after a reconnection and handles delete', () => {
    change('connect', { source: 'b', target: 'c' });
    const result = change('reconnect', { id: 'b->c', end: 'source', target: 'a' });
    expect(result.selection?.relationships).toEqual(['a->c']);
    change('delete', { selection: result.selection });
    expect(session.source).not.toContain('a -> c');
  });

  it('ends a line on another line', () => {
    change('connect', { source: 'c', target: { relationship: 'a->b' } });
    expect(session.source).toContain('Buy = a -> b "Buy"');
    expect(session.source).toContain('c -> Buy\n');
    change('connect', { source: 'b', target: 'c' });
    const result = change('reconnect', {
      id: 'b->c',
      end: 'target',
      target: { relationship: 'Buy', element: 'a' },
    });
    expect(result.selection?.relationships).toEqual(['b->Buy']);
    const before = session.source;
    for (const target of [{ relationship: 1 }, { element: 'a' }, null, undefined]) {
      expect(() => editCanvas(session, 'shop', 'connect', { source: 'c', target })).toThrow();
      expect(() =>
        editCanvas(session, 'shop', 'reconnect', { id: 'b->Buy', end: 'target', target }),
      ).toThrow();
    }
    expect(session.source).toBe(before);
  });

  it('fixes a line’s end on the border of its box and lets it go', () => {
    const before = session.source;
    change('fix-end', { id: 'a->b', end: 'source', at: { x: 1, y: 0.25 } });
    expect(session.source).toContain('  route a -> b from 1, 0.25\n');
    expect(change('fix-end', { id: 'a->b', end: 'source' }).update).toBeDefined();
    expect(session.source).toBe(before);
    expect(() =>
      editCanvas(session, 'shop', 'fix-end', { id: 'a->b', end: 'middle', at: { x: 1, y: 1 } }),
    ).toThrow();
  });

  it('leaves a shape out of the active view alone', () => {
    change('remove-from-view', { selection: { elements: ['a'], relationships: [] } });
    expect(session.state().model.elements.a).toBeDefined();
    expect(session.render('shop').elements).not.toContain('a');
    // Its pin goes with it: a pin for a shape the view does not draw is a warning.
    expect(session.source).toBe(
      source
        .replace('  include *\n', '  include *\n  exclude a\n')
        .replace('  pin a at 10, 20 size 120, 80\n', ''),
    );
    const line = { selection: { elements: [], relationships: ['a->b'] } };
    expect(editCanvas(session, 'shop', 'remove-from-view', line).update).toBeUndefined();
  });

  it('puts shapes in a layer, and lists what can be chosen', () => {
    const ids = ['a', 'b'];
    const items = () => layerItems(session.layerChoices('shop', ids));
    expect(items()).toEqual([]); // a fixed view has no layers
    const layered = source.replace(/ {2}layout fixed\n( {2}pin .*\n)*/, '');
    session.setSource(layered);
    expect(items().map((i) => i.label)).toEqual(['First layer', 'Last layer', 'Same layer']);
    editCanvas(session, 'shop', 'layer', { command: 'same', ids });
    expect(session.source).toContain('  align a b\n');
    expect(items().find((i) => i.command === 'same')?.description).toMatch(/^on/);
    editCanvas(session, 'shop', 'layer', { command: 'release', ids });
    expect(session.source).toBe(layered);
    expect(() => editCanvas(session, 'shop', 'layer', { command: 'up', ids })).toThrow();
  });

  it('groups shapes, names the group and dissolves it', () => {
    const selection = { elements: ['a', 'b'], relationships: [] };
    const made = change('group', { selection });
    expect(made.editLabel).toBe(true); // its title is typed next
    expect(made.selection).toEqual({ elements: [], relationships: [], groups: ['Group'] });
    expect(session.source).toContain(
      '  group "Group" {\n    a = process "Basket"\n    b = process "Orders"\n  }\n  c = ',
    );
    const named = change('rename-group', { id: 'Group', name: 'Backend' });
    expect(named.selection?.groups).toEqual(['Backend']);
    expect(session.source).toContain('  group "Backend" {\n');
    expect(() => change('rename-group', { id: 'Backend', name: ' ' })).toThrow(/needs a title/);
    const groups = { elements: [], relationships: [], groups: ['Backend'] };
    expect(change('ungroup', { selection: groups }).selection).toEqual(selection);
    expect(session.source).toBe(source);
    expect(() => editCanvas(session, 'shop', 'group', {})).toThrow();
    expect(() => editCanvas(session, 'shop', 'ungroup', { selection })).toThrow(/Select a group/);
    expect(session.source).toBe(source);
  });

  it('moves an element in the text, and says why when it cannot', () => {
    const moved = change('reorder', { id: 'b', way: 'up' });
    expect(moved.selection).toEqual({ elements: ['b'], relationships: [] });
    expect(session.source.indexOf('  b = ')).toBeLessThan(session.source.indexOf('  a = '));
    expect(() => change('reorder', { id: 'b', way: 'up' })).toThrow(
      '“b” is the first of those beside it in the text.',
    );
    expect(() => change('reorder', { id: 'b', way: 'in' })).toThrow(/no row above it/);
    expect(() => change('reorder', { id: 'b', way: 'toString' })).toThrow(/gesture/);
    change('reorder', { id: 'b', way: 'down' });
    expect(session.source).toBe(source);
    session.setSource(
      'model {\n  a = process\n  b = process\n  sequence = scenario "S" {\n    a -> b "x"\n  }\n}\n',
    );
    session.render('sequence');
    expect(() => editCanvas(session, 'sequence', 'reorder', { id: 'b', way: 'up' })).toThrow(
      '“b” has nothing to pass in the text in this view.',
    );
  });

  it('says when a view keeps an element that moved in the text where it was', () => {
    const text = 'model {\n  a = process\n  b = process\n}\n\nview v {\n  include *\n';
    const move = (hint: string) => {
      session.setSource(`${text}${hint}}\n`);
      const before = session.render('v');
      const edit = editCanvas(session, 'v', 'reorder', { id: 'b', way: 'up' });
      return stayedInPlace(edit, 'v', before, session.render('v'));
    };
    expect(move('  order a b\n')).toBe('Moved “b” up in the text. View v keeps it where it was.');
    expect(move('')).toBeUndefined();
    expect(stayedInPlace({ update: undefined }, 'v', undefined, undefined)).toBeUndefined();
  });

  it('edits the sequence referenced by the active view', () => {
    session.setSource(`model {
  a = person
  b = person
  login = scenario "Log in" {
    a -> b "Hi"
    b -> a "OK"
  }
}
view seq of login {
}
`);
    session.render('seq');
    const before = session.source;
    const { row, update } = editCanvas(session, 'seq', 'step', {
      gesture: { kind: 'move', line: 1, gap: 0 },
    });
    expect(row).toBe(0);
    expect(patched(before, update!)).toContain('b -> a "OK"\n    a -> b "Hi"');
  });

  it('edits the active scenario outline and removes frames together with their contents', () => {
    session.setSource(readFileSync('../shell-tests/steps.draw', 'utf8'));
    const outline = () => renderState(session, 'login', true).steps!;
    expect(outline().rows.map(({ kind, depth }) => [kind, depth])).toEqual([
      ['step', 0],
      ['frame', 0],
      ['step', 1],
      ['section', 0],
      ['step', 1],
    ]);
    const changeRow = (action: string, row?: number, text?: string) => {
      const before = session.source;
      const result = editStep(session, 'login', { action, row, text });
      expect(result.stepResult?.error).toBeUndefined();
      expect(patched(before, result.update!)).toBe(session.source);
      return result.row;
    };
    expect(changeRow('replace', 1, 'alt "accepted"')).toBe(1);
    expect(outline().rows[1]?.text).toBe('alt "accepted"');
    expect(changeRow('moveUp', 1)).toBe(0);
    expect(changeRow('moveDown', 0)).toBe(1);
    changeRow('remove', 1);
    expect(outline().rows).toHaveLength(1);
    changeRow('remove', 0);
    expect(outline().rows).toHaveLength(0);
    expect(changeRow('insert', undefined, 'loop "retry"')).toBe(0);
    expect(outline().rows[0]?.kind).toBe('frame');
  });

  it('rejects invalid outline requests and returns the core error without changing the source', () => {
    expect(renderState(session, 'shop', true).steps).toBeUndefined();
    expect(() => editStep(session, 'shop', { action: 'remove', row: 0 })).toThrow();
    const before = readFileSync('../shell-tests/steps.draw', 'utf8');
    session.setSource(before);
    for (const row of [undefined, -1, 0.1, 5, '1']) {
      expect(() => editStep(session, 'login', { action: 'remove', row })).toThrow();
    }
    expect(() => editStep(session, 'login', { action: 'replace', row: 1 })).toThrow();
    expect(() => editStep(session, 'login', { action: 'setSource', row: 1 })).toThrow();
    const refused = editStep(session, 'login', { action: 'replace', row: 1, text: 'wrong step' });
    expect(refused.stepResult).toEqual({ replaceRow: 1, error: expect.stringMatching(/frame/i) });
    expect(session.source).toBe(before);
  });

  it('refuses malformed gestures and does not accept a replacement source from the webview', () => {
    expect(() => editCanvas(session, 'shop', 'resize', { id: 'a', box: {} })).toThrow();
    expect(() => editCanvas(session, 'shop', 'rotate', { id: 'a', degrees: NaN })).toThrow();
    expect(() => editCanvas(session, 'shop', 'setSource', { source: '' })).toThrow();
    expect(session.source).toBe(source);
  });
});
