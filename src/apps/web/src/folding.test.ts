import { foldable } from '@codemirror/language';
import { EditorState } from '@codemirror/state';
import { type DiaDraw, loadDiaDraw } from '@diadraw/wasm';
import { beforeAll, describe, expect, it } from 'vitest';
import { diadraw } from './language';

describe('folding', () => {
  let dd: DiaDraw;
  beforeAll(async () => {
    dd = await loadDiaDraw();
  });

  /** An editor's state, and how often it asked the core for the fold ranges. */
  function folded(doc: string): { state: EditorState; asked: () => number } {
    let asked = 0;
    const folds = (text: string) => {
      asked += 1;
      return dd.foldRanges(text);
    };
    const state = EditorState.create({ doc, extensions: [diadraw(() => [], folds)] });
    return { state, asked: () => asked };
  }

  /** What each line of the state folds, as the fold gutter asks for it. */
  const shown = (state: EditorState) =>
    Array.from({ length: state.doc.lines }, (_, i) => {
      const line = state.doc.line(i + 1);
      const fold = foldable(state, line.from, line.to);
      return fold ? [i, fold.from, fold.to] : undefined;
    }).filter((f) => f !== undefined);

  const core = (text: string) => dd.foldRanges(text).map((f) => [f.startLine, f.from, f.to]);

  const TEXT =
    'model { // the shop\n  shop = system "Shop" {\n    web = container "W\\"eb" tag x\n  }\n  /* } */\n  a = process """\n{\n\n}\n"""\n}\nview v {\n  include *\n}\n';

  it('carries the ranges through typing that cannot move a block', () => {
    const { state, asked } = folded(TEXT);
    let now = state;
    // In a string, in a name, at the end of a `{` line and at the end of a block's last line.
    for (const before of ['eb"', 'web', '\n  shop', '\n  }\n  /*']) {
      const at = now.doc.toString().indexOf(before);
      now = now.update({ changes: { from: at, insert: 'é😀' } }).state;
      expect(shown(now)).toEqual(core(now.doc.toString()));
    }
    const name = now.doc.toString().indexOf('include');
    now = now.update({ changes: { from: name, to: name + 3 } }).state;
    expect(shown(now)).toEqual(core(now.doc.toString()));
    expect(asked()).toBe(1);
  });

  it('asks the core again when a change can move a block', () => {
    const cases: readonly [string, number, string][] = [
      ['{ // the', 0, '}'],
      ['{ // the', 1, ''],
      ['/ the', 0, 'x'], // parts `//`
      ['\\"eb', 1, 'x'], // parts `\\"`
      ['"""\n{', 1, ' '],
      ['include', 0, '\n'],
    ];
    for (const [where, taken, insert] of cases) {
      const { state, asked } = folded(TEXT);
      const from = TEXT.indexOf(where);
      const now = state.update({ changes: { from, to: from + taken, insert } }).state;
      expect(asked()).toBe(2);
      expect(shown(now)).toEqual(core(now.doc.toString()));
    }
  });

  it('shows what the core finds after any edits', () => {
    // A small generator, seeded so a failure repeats.
    let seed = 7;
    const random = (below: number) => {
      seed = (seed * 48271) % 2147483647;
      return seed % below;
    };
    const pieces = ['a', ' ', 'xy', '{', '}', '"', '"""', '/', '*', '//', '\\', '\n', '😀', ''];
    let now = folded(TEXT).state;
    for (let i = 0; i < 2000; i++) {
      if (i % 40 === 0) {
        now = folded(TEXT).state;
      }
      const edit = () => {
        const from = random(now.doc.length + 1);
        const to = Math.min(now.doc.length, from + (random(3) ? 0 : random(4)));
        return { from, to, insert: pieces[random(random(2) ? 3 : pieces.length)]! };
      };
      const first = edit();
      const second = edit();
      // One edit, or two apart from each other, as with two cursors.
      const changes = second.from > first.to ? [first, second] : [first];
      now = now.update({ changes }).state;
      expect(shown(now), JSON.stringify(now.doc.toString())).toEqual(core(now.doc.toString()));
    }
  });
});
