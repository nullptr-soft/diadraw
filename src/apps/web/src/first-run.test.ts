import { describe, expect, it } from 'vitest';
import { WELCOME, welcome } from './first-run';

describe('welcome', () => {
  it('replaces the leading comment lines with the welcome', () => {
    expect(welcome('// Flowchart: a CI pipeline.\n// Second line.\nmodel {\n}\n')).toBe(
      `${WELCOME}model {\n}\n`,
    );
  });

  it('adds the welcome to a text without a leading comment', () => {
    expect(welcome('model {\n}\n')).toBe(`${WELCOME}model {\n}\n`);
  });
});
