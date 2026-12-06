import { describe, expect, it } from 'vitest';
import type { StepRow } from '@diadraw/wasm';
import { stepButtons } from './steps';

const row = (over: Partial<StepRow>): StepRow => ({
  kind: 'step',
  depth: 0,
  text: 'a -> b',
  canMoveUp: true,
  canMoveDown: true,
  ...over,
});

describe('steps panel buttons', () => {
  it('work with the selected row only', () => {
    const rows = [
      row({ canMoveUp: false }),
      row({ kind: 'section', canMoveUp: false, canMoveDown: false }),
    ];
    expect(stepButtons(rows, undefined)).toEqual({ up: false, down: false, remove: false });
    expect(stepButtons(rows, 0)).toEqual({ up: false, down: true, remove: true });
    expect(stepButtons(rows, 1)).toEqual({ up: false, down: false, remove: true });
    expect(stepButtons(rows, 5)).toEqual({ up: false, down: false, remove: false });
  });
});
