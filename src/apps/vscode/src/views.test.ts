import { loadDiaDraw, type Session } from '@diadraw/wasm';
import { afterEach, beforeEach, expect, it } from 'vitest';
import { renderState } from './diagram';
import { patches } from './canvas-edit';
import {
  createSequence,
  sequencePrompt,
  editView,
  interiorTarget,
  viewChoices,
  viewNameProblem,
  viewPassed,
  viewStays,
} from './views';

const source = `// 🛒 keep this comment
model {
  app = system "Store" {
    api = container "API"
  }
}
view overview {
  include *
}
view detail of app {
  include *
}
`;

let session: Session;
beforeEach(async () => {
  session = (await loadDiaDraw()).createSession(source);
});

afterEach(() => session.dispose());

it('offers the current view and alternatives without changing the document', () => {
  const state = renderState(session, 'detail', true);
  expect(viewChoices(state).map((item) => item.command)).toEqual([
    'switchView',
    'switchView',
    'newView',
    'newSequence',
    'renameView',
    'moveViewUp',
    'removeView',
  ]);
  expect(viewChoices(state)[1]).toMatchObject({ view: 'detail', label: '$(check) detail' });
  expect(
    viewChoices({ view: state.view, views: state.views, error: 'bad source' }).map(
      (item) => item.command,
    ),
  ).toEqual(['switchView', 'switchView']);
  expect(session.source).toBe(source);
});

it('creates and renames a scoped view, then selects the first remaining view after removal', () => {
  const created = editView(session, 'detail', { command: 'newView', name: ' services ' });
  expect(created.view).toBe('services');
  expect(created.update?.source).toContain('view services of app');
  const renamed = editView(session, created.view!, { command: 'renameView', name: ' orders ' });
  expect(renamed.view).toBe('orders');
  expect(renamed.update?.source).toContain('view orders of app');
  const state = renderState(session, renamed.view, true);
  expect(Object.keys(state.drawing!.nodes)).toEqual(['app.api']);
  const removed = editView(session, 'orders', { command: 'removeView' });
  expect(removed.update?.source).not.toContain('orders');
  expect(removed.update?.source).toContain('// 🛒 keep this comment');
  expect(renderState(session, removed.view ?? state.view, true).view).toBe('overview');
});

it('moves a view past the one beside it, and says when there is none', () => {
  const state = renderState(session, 'detail', true);
  const past = viewPassed(state, 'moveViewUp')!;
  expect(past).toBe('overview');
  const moved = editView(session, 'detail', { command: 'moveView', past });
  expect(moved.view).toBe('detail');
  expect(moved.update?.edits.length).toBeGreaterThan(0);
  const after = renderState(session, 'detail', true);
  expect(after.views).toEqual(['detail', 'overview']);
  expect(viewPassed(after, 'moveViewUp')).toBeUndefined();
  expect(viewStays(after, 'moveViewUp')).toBe('“detail” is already the first view in the text.');
  expect(viewChoices(after).map((item) => item.command)).toContain('moveViewDown');
  session.addScenario('login', 'overview');
  expect(viewStays(renderState(session, 'login', true), 'moveViewUp')).toBe(
    'The text does not write “login”, so it has no place there.',
  );
});

it('leaves out removing a scenario that another file declares', async () => {
  const imported = (await loadDiaDraw()).createSession('import "shop.draw"\n');
  imported.setImports(
    '/w/main.draw',
    () => 'model {\n  a = person\n  buy = scenario "Buy" {\n    a -> a "x"\n  }\n}\n',
  );
  try {
    const state = renderState(imported, 'buy', true);
    expect(state.steps).toMatchObject({ id: 'buy', name: 'Buy', importedFrom: '/w/shop.draw' });
    expect(viewChoices(state).map((c) => c.command)).not.toContain('removeScenario');
  } finally {
    imported.dispose();
  }
});

it('removes a scenario from a view of it, with that view', () => {
  expect(viewChoices(renderState(session, 'detail', true)).map((c) => c.command)).not.toContain(
    'removeScenario',
  );
  session.addScenario('login', 'overview');
  const state = renderState(session, 'login', true);
  expect(state.steps).toMatchObject({ id: 'login', name: 'login' });
  // The text does not write the view, so only the scenario can go.
  const commands = viewChoices(state).map((c) => c.command);
  expect(commands).toContain('removeScenario');
  expect(commands).not.toContain('removeView');
  const removed = editView(session, 'login', { command: 'removeScenario', scenario: 'login' });
  expect(removed.update?.source).not.toContain('login');
  expect(renderState(session, 'login', true).views).not.toContain('login');
});

it('keeps the only view and materializes an implicit default when adding a second', () => {
  session.setSource('model {\n  a = person\n}\n');
  expect(
    viewChoices(renderState(session, 'default', true)).some(
      (item) => item.command === 'removeView',
    ),
  ).toBe(false);
  expect(() => editView(session, 'default', { command: 'removeView' })).toThrow();
  const added = editView(session, 'default', { command: 'newView', name: session.freshViewId() });
  expect(renderState(session, added.view, true).views).toEqual(['default', 'view1']);
});

it('checks names before submission and leaves invalid identifiers to the core', () => {
  const views = ['overview', 'detail'];
  expect(viewNameProblem(views, '   ')).toBeTruthy();
  expect(viewNameProblem(views, ' detail ')).toBeTruthy();
  expect(viewNameProblem(views, ' detail ', 'detail')).toBeUndefined();
  expect(
    editView(session, 'detail', { command: 'renameView', name: 'detail' }).update,
  ).toBeUndefined();
  expect(() => editView(session, 'detail', { command: 'newView', name: '9bad' })).toThrow();
  expect(session.source).toBe(source);
});

it('opens an existing scoped view by its scope regardless of its name', () => {
  const overview = renderState(session, 'overview', true);
  const target = interiorTarget(session, overview, 'app');
  expect(target).toEqual({ element: 'app', view: 'detail', exists: true });
  const commands = viewChoices(overview, target).map((item) => item.command);
  expect(commands).toContain('openInside');
  expect(commands).not.toContain('newInteriorView');
  expect(Object.keys(renderState(session, target!.view, true).drawing!.nodes)).toEqual(['app.api']);
  expect(session.source).toBe(source);
});

it('creates an interior using a free local name and the full element path', () => {
  session.setSource(source + 'view api { include * }\n');
  const state = renderState(session, 'detail', true);
  const interior = interiorTarget(session, state, 'app.api')!;
  expect(interior).toEqual({ element: 'app.api', view: 'api2', exists: false });
  expect(viewChoices(state, interior).some((i) => i.command === 'newInteriorView')).toBe(true);
  const created = editView(session, 'detail', { command: 'newInteriorView', ...interior });
  expect(created.update?.source).toContain('view api2 of app.api');
  expect(renderState(session, created.view, true).drawing?.view).toBe('api2');
  const outer = renderState(session, 'detail', true);
  expect(interiorTarget(session, outer, 'app.api')?.exists).toBe(true);
});

it('does not offer interior actions for missing, hidden or stale selections', () => {
  const detail = renderState(session, 'detail', true);
  for (const selection of [undefined, 'app', 'unknown', '__proto__']) {
    expect(interiorTarget(session, detail, selection)).toBeUndefined();
  }
  expect(
    viewChoices(detail).some((i) => i.command === 'openInside' || i.command === 'newInteriorView'),
  ).toBe(false);
});

it('starts a sequence with two participants drawn by the selected view and opens Steps', () => {
  session.setSource(
    'model {\n  a = person\n  b = system\n  c = database\n}\nview pair {\n  include b c\n}\n',
  );
  expect(sequencePrompt(session).empty).toBe(false);
  const created = createSequence(session, 'pair', ' checkout ', false);
  expect(created.openSteps).toBe(true);
  expect(created.view).toBe('checkout');
  const state = renderState(session, created.view, true);
  expect(state.steps?.rows.map((row) => row.text)).toEqual(['b -> c "message"']);
  expect(state.drawing?.algorithm).toBe('sequence');
});

it('applies starter participants and the first message as one source replacement', () => {
  session.setSource('');
  const prompt = sequencePrompt(session);
  expect(prompt.empty).toBe(true);
  const result = createSequence(session, 'default', prompt.value, true);
  const edits = patches('', result.update!);
  expect(edits).toEqual([{ from: 0, to: 0, insert: session.source }]);
  expect(session.source).toContain('person "User"');
  expect(session.source).toContain('system "System"');
  expect(renderState(session, result.view, true).steps?.rows).toHaveLength(1);
});

it('allows an empty sequence and checks names against views, scenarios and elements', () => {
  const { validateInput } = sequencePrompt(session);
  for (const name of ['  ', '9bad', 'app', ' detail ']) {
    expect(validateInput(name)).toBeTruthy();
  }
  session.setSource('model {\n}\n');
  const created = createSequence(session, 'default', 'empty', false);
  expect(renderState(session, created.view, true).steps).toEqual({
    id: 'empty',
    name: 'empty',
    rows: [],
  });
  expect(sequencePrompt(session).validateInput('empty')).toBeTruthy();
  expect(Object.keys(session.state().model.elements)).toEqual([]);
});

it('rolls back both starter participants when scenario creation is refused', () => {
  session.setSource('');
  expect(() => createSequence(session, 'default', 'person1', true)).toThrow();
  expect(session.source).toBe('');
});
