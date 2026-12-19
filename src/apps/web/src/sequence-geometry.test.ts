import { describe, expect, it } from 'vitest';
import type { SequenceSteps, StepLine } from '@diadraw/wasm';
import {
  canMoveStepLine,
  lifelineAt,
  movableStepGaps,
  moveGap,
  nearestGap,
  stepAt,
} from './canvas-geometry';

// The same cases as the C++ core's (src/editor/tests/sequence_canvas_test.cpp), so a drag on the
// web canvas offers the gaps the native canvas offers.

const line = (kind: StepLine['kind'], depth: number, row: number, end: number): StepLine => ({
  kind,
  depth,
  row,
  end,
});

// alt { a  opt { b }  c } d   — lines: 0 alt, 1 a, 2 opt, 3 b, 4 }, 5 c, 6 }, 7 d
const lines = [
  line('open', 0, 0, 6),
  line('step', 1, 1, 1),
  line('open', 1, 2, 4),
  line('step', 2, 3, 3),
  line('close', 1, 2, 4),
  line('step', 1, 4, 5),
  line('close', 0, 0, 6),
  line('step', 0, 5, 7),
];

describe('canMoveStepLine', () => {
  it('moves a step anywhere but where it is', () => {
    expect(canMoveStepLine(lines, 1, 1)).toBe(false);
    expect(canMoveStepLine(lines, 1, 2)).toBe(false);
    expect(canMoveStepLine(lines, 1, 4)).toBe(true);
    expect(canMoveStepLine(lines, 7, 0)).toBe(true);
  });

  it('never moves a frame into itself', () => {
    expect(canMoveStepLine(lines, 2, 3)).toBe(false);
    expect(canMoveStepLine(lines, 2, 5)).toBe(false);
    expect(canMoveStepLine(lines, 2, 1)).toBe(true);
    expect(canMoveStepLine(lines, 2, 8)).toBe(true);
  });

  it('moves a brace past steps at its depth, not into a nested frame', () => {
    expect(canMoveStepLine(lines, 6, 5)).toBe(true);
    expect(canMoveStepLine(lines, 6, 2)).toBe(true);
    expect(canMoveStepLine(lines, 6, 4)).toBe(false);
    expect(canMoveStepLine(lines, 6, 3)).toBe(false);
    expect(canMoveStepLine(lines, 6, 1)).toBe(true);
    expect(canMoveStepLine(lines, 6, 0)).toBe(false);
    expect(canMoveStepLine(lines, 6, 8)).toBe(true);
    expect(canMoveStepLine(lines, 4, 3)).toBe(true);
    expect(canMoveStepLine(lines, 4, 6)).toBe(true);
    expect(canMoveStepLine(lines, 4, 7)).toBe(false);
    expect(canMoveStepLine(lines, 4, 8)).toBe(false);
  });

  it('finds every gap in one pass as it does one at a time', () => {
    lines.forEach((_, l) => {
      const one = lines
        .map((__, g) => canMoveStepLine(lines, l, g))
        .concat(canMoveStepLine(lines, l, lines.length));
      expect(movableStepGaps(lines, l)).toEqual(one);
    });
  });
});

describe('sequence hit-testing', () => {
  const seq: SequenceSteps = {
    lines: [
      line('step', 0, 0, 0),
      line('open', 0, 1, 3),
      line('step', 1, 2, 2),
      line('close', 0, 1, 3),
    ],
    gaps: [10, 40, 70, 100, 130],
    hits: [
      { box: { x: 0, y: 30, width: 200, height: 20 }, line: 0, message: 0 },
      { box: { x: 0, y: 60, width: 200, height: 80 }, line: 1 },
      { box: { x: 50, y: 80, width: 40, height: 10 }, line: 2, message: 1 },
    ],
    lifelines: { a: { x: 50, top: 20, bottom: 200 }, b: { x: 150, top: 20, bottom: 200 } },
    messages: [],
    left: 0,
    right: 200,
  };

  it('picks the smallest part under the pointer', () => {
    expect(stepAt(seq, { x: 60, y: 85 }, 2)).toBe(2);
    expect(stepAt(seq, { x: 150, y: 100 }, 2)).toBe(1);
    expect(stepAt(seq, { x: 10, y: 39 }, 2)).toBe(0);
    expect(stepAt(seq, { x: 10, y: 5 }, 2)).toBeUndefined();
  });

  it('finds the nearest lifeline, or the one whose head is pressed', () => {
    expect(lifelineAt(seq, {}, { x: 52, y: 100 }, 6)).toBe('a');
    expect(lifelineAt(seq, {}, { x: 100, y: 100 }, 6)).toBeUndefined();
    expect(
      lifelineAt(seq, { b: { x: 120, y: 0, width: 60, height: 20 } }, { x: 125, y: 5 }, 6),
    ).toBe('b');
  });

  it('snaps to gaps, leaving out where a line already is', () => {
    expect(nearestGap(seq, 64)).toBe(2);
    expect(moveGap(seq, 0, movableStepGaps(seq.lines, 0), 12)).toBeUndefined();
    expect(moveGap(seq, 0, movableStepGaps(seq.lines, 0), 125)).toBe(4);
    // The frame cannot go inside itself: near its brace, the nearest place it can take is where it is.
    expect(moveGap(seq, 1, movableStepGaps(seq.lines, 1), 95)).toBeUndefined();
    expect(moveGap(seq, 1, movableStepGaps(seq.lines, 1), 15)).toBe(0);
  });
});
