import { readFileSync } from 'node:fs';
import { loadDiaDraw, type Session, type SourceUpdate } from '@diadraw/wasm';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { editCanvas, editStep, patches, previewDrop } from './canvas-edit';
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
    const result = change('reconnect', { id: 'b->c', end: 'source', element: 'a' });
    expect(result.selection?.relationships).toEqual(['a->c']);
    change('delete', { selection: result.selection });
    expect(session.source).not.toContain('a -> c');
  });

  it('leaves a shape out of the active view alone', () => {
    const { update } = change('remove-from-view', {
      selection: { elements: ['a'], relationships: [] },
    });
    expect(update?.model.elements.a).toBeDefined();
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
