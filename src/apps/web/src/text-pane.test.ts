// @vitest-environment happy-dom
import { describe, expect, it } from 'vitest';
import { problemsLabel } from './text-pane';

describe('problemsLabel', () => {
  it('counts errors and warnings for the status line', () => {
    expect(problemsLabel([])).toBe('No problems');
    expect(problemsLabel([{ severity: 'error' }])).toBe('1 error');
    expect(
      problemsLabel([{ severity: 'error' }, { severity: 'error' }, { severity: 'warning' }]),
    ).toBe('2 errors, 1 warning');
    expect(problemsLabel([{ severity: 'warning' }, { severity: 'warning' }])).toBe('2 warnings');
  });
});
