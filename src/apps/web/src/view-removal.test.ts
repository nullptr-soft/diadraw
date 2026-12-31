import type { View } from '@diadraw/wasm';
import { describe, expect, it } from 'vitest';
import {
  canRemoveView,
  fileName,
  ownScenario,
  scenarioRemovalQuestion,
  viewRemovalQuestion,
} from './view-removal';

/** The views of a document by id, each with the scenario it draws, if it draws one. */
const views = (drawn: Record<string, string | undefined>) =>
  Object.fromEntries(
    Object.entries(drawn).map(([id, scenario]) => [
      id,
      { id, include: [], exclude: [], layout: { algorithm: 'layered' }, hints: [], scenario },
    ]),
  ) as unknown as Record<string, View>;

describe('removing a view or a scenario', () => {
  it('removes a view that the text writes, except the last one', () => {
    expect(canRemoveView({ writtenViews: ['a', 'b'], current: 'a' })).toBe(true);
    expect(canRemoveView({ writtenViews: ['a'], current: 'a' })).toBe(false);
    expect(canRemoveView({ writtenViews: ['a', 'b'], current: 'login' })).toBe(false);
  });

  it('offers the scenario that this file declares, not one from another file', () => {
    const scenarios = [
      { id: 'login', name: 'login', steps: [] },
      { id: 'buy', name: 'Buy', steps: [], importedFrom: 'shop.draw' },
    ];
    const model = { views: views({ main: undefined, a: 'login', b: 'buy' }), scenarios };
    expect(ownScenario(model, 'a')?.id).toBe('login');
    expect(ownScenario(model, 'b')).toBeUndefined();
    expect(ownScenario(model, 'main')).toBeUndefined();
    expect(ownScenario(undefined, undefined)).toBeUndefined();
    expect(['/w/shop.draw', 'C:\\w\\shop.draw', 'shop.draw'].map(fileName)).toEqual(
      Array(3).fill('shop.draw'),
    );
  });

  it('says that a scenario stays when its only view goes', () => {
    const drawn = views({ main: undefined, login: 'login', a: 'buy', b: 'buy' });
    expect(viewRemovalQuestion(drawn, 'main')).toBe('Remove “main” from this diagram?');
    expect(viewRemovalQuestion(drawn, 'a')).toBe('Remove “a” from this diagram?');
    expect(viewRemovalQuestion(drawn, 'login')).toBe(
      'Remove “login” from this diagram? The scenario “login” stays, so a view of its own still ' +
        'shows it.',
    );
  });

  it('names the views that go with a scenario', () => {
    const drawn = views({ main: undefined, login: 'shop.login', a: 'buy', b: 'buy' });
    expect(scenarioRemovalQuestion(drawn, { id: 'shop.login', name: 'login' })).toBe(
      'Remove the scenario “shop.login” from this diagram with its steps and the view “login”?',
    );
    expect(scenarioRemovalQuestion(drawn, { id: 'buy', name: 'Buy it' })).toBe(
      'Remove the scenario “buy”, “Buy it”, from this diagram with its steps and the views “a”, “b”?',
    );
  });
});
