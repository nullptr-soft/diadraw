import type { Session } from '@diadraw/wasm';
import { isName } from '@diadraw/web/relationship-fields';
import { insideView } from '@diadraw/web/add-menu';
import type { CanvasEdit } from './canvas-edit';
import type { PreviewState } from './preview';

export const viewCommands = [
  'switchView',
  'newView',
  'newSequence',
  'renameView',
  'removeView',
  'openInside',
  'newInteriorView',
] as const;

export type ViewCommand = (typeof viewCommands)[number];
export type ViewAction =
  { command: 'switchView'; view: string } | { command: Exclude<ViewCommand, 'switchView'> };

// The selection comes from the preview. Only visible model elements can own a view.
export function interiorTarget(session: Session, state: PreviewState, element?: string) {
  if (!element || !state.drawing || !Object.hasOwn(state.drawing.nodes, element)) {
    return;
  }
  const { model } = session.state();
  if (Object.hasOwn(model.elements, element)) {
    return { element, ...insideView(model, element) };
  }
}

export function viewChoices(state: PreviewState, interior?: ReturnType<typeof interiorTarget>) {
  const choices: (ViewAction & { label: string })[] = state.views.map((view) => ({
    command: 'switchView',
    view,
    label: (view === state.view ? '$(check) ' : '$(layers) ') + view,
  }));
  if (state.drawing && state.view) {
    if (interior) {
      choices.push(
        interior.exists
          ? { command: 'openInside', label: `$(go-to-file) Open Inside “${interior.element}”` }
          : {
              command: 'newInteriorView',
              label: `$(add) New Interior View for “${interior.element}”`,
            },
      );
    }
    choices.push(
      { command: 'newView', label: '$(add) New View…' },
      { command: 'newSequence', label: '$(symbol-event) New Sequence Diagram…' },
      { command: 'renameView', label: `$(edit) Rename “${state.view}”…` },
    );
    if (state.views.length > 1) {
      choices.push({ command: 'removeView', label: `$(trash) Remove “${state.view}”…` });
    }
  }
  return choices;
}

export function viewNameProblem(views: readonly string[], input: string, current?: string) {
  const name = input.trim();
  if (!name) {
    return 'Enter a view name.';
  }
  if (name !== current && views.includes(name)) {
    return `A view named “${name}” already exists.`;
  }
  return undefined;
}

export function editView(
  session: Session,
  current: string,
  action:
    | { command: 'newView' | 'renameView'; name: string }
    | { command: 'removeView' }
    | { command: 'newInteriorView'; element: string; view: string },
): CanvasEdit {
  if (action.command === 'newInteriorView') {
    return { update: session.addView(action.view, action.element), view: action.view };
  }
  if (action.command === 'removeView') {
    // When the current name disappears, renderState chooses the first remaining view.
    return { update: session.removeView(current) };
  }
  const view = action.name.trim();
  const update =
    action.command === 'newView'
      ? session.addView(view, session.state().model.views[current]?.scope)
      : session.renameView(current, view);
  return { update, view };
}

export function sequencePrompt(session: Session) {
  const { model, views } = session.state();
  const taken = new Set([
    ...Object.keys(model.elements),
    ...views.map((view) => view.id),
    ...(model.scenarios ?? []).map((s) => s.id),
  ]);
  return {
    value: session.freshScenarioId(),
    empty: !Object.keys(model.elements).length,
    validateInput(input: string) {
      const name = input.trim();
      if (!isName(name)) {
        return 'Start with a letter or underscore and use only letters, digits and underscores.';
      }
      return taken.has(name) ? `The name “${name}” is already in use.` : undefined;
    },
  };
}

export function createSequence(
  session: Session,
  current: string,
  input: string,
  starter: boolean,
): CanvasEdit {
  const view = input.trim();
  const before = session.source;
  try {
    if (starter) {
      session.create('person', { name: 'User' });
      session.create('system', { name: 'System' });
    }
    const update = session.addScenario(view, current);
    // The scenario patch alone is relative to the intermediate participant edits.
    // Send the complete result as one workspace edit when creating all three.
    return {
      update: starter ? { ...update, edits: [], minimal: false } : update,
      view,
      openSteps: true,
    };
  } catch (error) {
    if (session.source !== before) {
      session.setSource(before);
    }
    throw error;
  }
}
