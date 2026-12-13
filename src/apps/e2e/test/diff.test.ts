import { describe, expect, it } from 'vitest';
import { lineDiff } from '../src/diff.ts';

describe('lineDiff', () => {
  it('is empty when the logs agree', () => {
    expect(lineDiff('a\nb\n', 'a\nb\n')).toBe('');
  });

  it('marks what was expected with - and what was written with +, with context', () => {
    const expected = ['1', '2', '3', '4', '5', '6', '7', '8'].join('\n');
    const actual = ['1', '2', '3', '4', 'five', '6', '7', '8'].join('\n');
    expect(lineDiff(expected, actual)).toBe(
      ['…', ' 3', ' 4', '-5', '+five', ' 6', ' 7', '…', ''].join('\n'),
    );
  });

  it('shows lines only one side has', () => {
    expect(lineDiff('a\nc', 'a\nb\nc')).toBe(' a\n+b\n c\n');
  });
});
