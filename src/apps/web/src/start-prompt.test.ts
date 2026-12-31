import { expect, it } from 'vitest';
import { startPrompt } from './start-prompt';

const empty = { elements: {} };
const started = { elements: { a: {} } };
const note = { decorations: [{}] };

it('offers the first shape while the model has no elements', () => {
  expect(startPrompt(empty, { decorations: [] }, undefined)).toBe('shape');
  expect(startPrompt(empty, undefined, undefined)).toBe('shape');
  expect(startPrompt(started, { decorations: [] }, undefined)).toBeUndefined();
  expect(startPrompt(undefined, undefined, undefined)).toBeUndefined();
});

it('offers the first step in a scenario without steps', () => {
  expect(startPrompt(started, { decorations: [] }, 0)).toBe('step');
  expect(startPrompt(started, { decorations: [] }, 2)).toBeUndefined();
});

it('offers nothing over a decoration', () => {
  expect(startPrompt(empty, note, undefined)).toBeUndefined();
  expect(startPrompt(started, note, 0)).toBeUndefined();
});
