import { describe, expect, it } from 'vitest';
import { commandOf, fieldValue, parseScript, restOf } from '../src/script.ts';

describe('parseScript', () => {
  it('skips blank lines and comments, and keeps each line as written', () => {
    const steps = parseScript('# a comment\n\nselect shop\n  type    note   =  x\n');
    expect(steps.map((s) => s.line)).toEqual(['select shop', '  type    note   =  x']);
    expect(steps.map(commandOf)).toEqual(['select', 'type']);
  });

  it('joins the words after a command with single spaces, as the native shells do', () => {
    const [step] = parseScript('type    note   =   process "Typed"');
    expect(restOf(step!, 1)).toBe('note = process "Typed"');
  });

  it('reads \\n in a field value as a new line', () => {
    const [step] = parseScript('set props owner=Ann\\ntier=1');
    expect(fieldValue(step!, 2)).toBe('owner=Ann\ntier=1');
  });
});
