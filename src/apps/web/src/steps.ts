import type { StepRow } from '@diadraw/wasm';

/** Which of the steps panel's buttons work with `selected` (a row's index, or undefined). */
export function stepButtons(
  rows: readonly StepRow[],
  selected: number | undefined,
): { up: boolean; down: boolean; remove: boolean } {
  const row = selected === undefined ? undefined : rows[selected];
  return {
    up: row?.canMoveUp ?? false,
    down: row?.canMoveDown ?? false,
    remove: row !== undefined,
  };
}
