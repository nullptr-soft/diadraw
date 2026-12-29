import { readFileSync } from 'node:fs';
import { afterEach, beforeEach, expect, it } from 'vitest';
import { loadDiaDraw, type Session } from '@diadraw/wasm';
import { Presentation } from './presentation';

const source = readFileSync('../web/src/checkout.draw', 'utf8');
let session: Session;
beforeEach(async () => {
  session = (await loadDiaDraw()).createSession(source);
});

afterEach(() => session.dispose());

it('starts on the selected view and wraps in both directions without changing source', () => {
  const slides = new Presentation(session, 'Components');
  const current = slides.render();
  expect(current).toMatchObject({ view: 'Components', index: 2, count: 2 });
  expect(current.svg).toContain('<svg');
  expect(slides.step(1)).toMatchObject({ view: 'Overview', index: 1, count: 2 });
  expect(slides.step(-1)).toEqual(current);
  expect(slides.step('1')).toBeUndefined();
  expect(slides.step(5)).toBeUndefined();
  expect(session.source).toBe(source);
});

it('recovers after a source error and falls back when a view disappears', () => {
  const slides = new Presentation(session, 'Components');
  slides.render();
  session.setSource('model {');
  expect(slides.render().error).toBeTruthy();
  session.setSource('model {\n}\nview remaining {\n include *\n}\n');
  expect(slides.render()).toMatchObject({ view: 'remaining', index: 1, count: 1 });
  expect(slides.step(1)).toBeUndefined();
});
