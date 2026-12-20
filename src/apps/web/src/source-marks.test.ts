import { EditorState } from '@codemirror/state';
import { describe, expect, it } from 'vitest';
import { changedRanges, lineMarks } from './source-marks';

const starts = (doc: string, ranges: { from: number; to: number }[]) => {
  const state = EditorState.create({ doc });
  const out: number[] = [];
  lineMarks(state, ranges, 'x').between(0, doc.length, (from) => {
    out.push(state.doc.lineAt(from).number);
  });
  return out;
};

describe('lineMarks', () => {
  const doc = 'a\nbb\nccc\ndddd';

  it('marks every line a range covers, once and in order', () => {
    expect(
      starts(doc, [
        { from: 6, to: 8 },
        { from: 0, to: 3 },
        { from: 2, to: 2 },
      ]),
    ).toEqual([1, 2, 3]);
  });

  it('marks the line of an empty range and clamps ranges past the end', () => {
    expect(starts(doc, [{ from: 12, to: 99 }])).toEqual([4]);
    expect(starts(doc, [{ from: 1, to: 1 }])).toEqual([1]);
  });

  it('marks nothing for no ranges', () => {
    expect(starts(doc, [])).toEqual([]);
  });
});

describe('changedRanges', () => {
  it('gives the ranges of the new text that a change wrote', () => {
    const state = EditorState.create({ doc: 'abcdef' });
    const changes = state.changes([
      { from: 1, to: 2, insert: 'XY' },
      { from: 4, insert: 'Z' },
    ]);
    expect(changedRanges(changes)).toEqual([
      { from: 1, to: 3 },
      { from: 5, to: 6 },
    ]);
  });
});
