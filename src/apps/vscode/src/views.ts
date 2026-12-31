import type { Session } from '@diadraw/wasm';
import { isName } from '@diadraw/web/relationship-fields';
import { insideView } from '@diadraw/web/add-menu';
import { viewBeside } from '@diadraw/web/view-order';
import { canRemoveView } from '@diadraw/web/view-removal';
import type { CanvasEdit } from './canvas-edit';
import type { PreviewState } from './preview';

export const viewCommands = [
  'switchView',
  'newView',
  'newSequence',
  'renameView',
  'moveViewUp',
  'moveViewDown',
  'removeView',
  'removeScenario',
  'openInside',
  'newInteriorView',
] as const;

/** A command that switches, adds, renames, moves, removes or opens a view, or removes a scenario. */
export type ViewCommand = (typeof viewCommands)[number];
/** A command that moves a view one place among the views. */
export type ViewMove = 'moveViewUp' | 'moveViewDown';
/** An entry of the view picker: a view to switch to, or a command. */
export type ViewAction =
  { command: 'switchView'; view: string } | { command: Exclude<ViewCommand, 'switchView'> };

/**
 * The view of the inside of the element selected in the preview, and whether it exists yet. Only
 * visible model elements can own a view, so it is undefined for anything else.
 */
export function interiorTarget(session: Session, state: PreviewState, element?: string) {
  if (!element || !state.drawing || !Object.hasOwn(state.drawing.nodes, element)) {
    return;
  }
  const { model } = session.state();
  if (Object.hasOwn(model.elements, element)) {
    return { element, ...insideView(model, element) };
  }
}

/** The view that the one shown changes places with when it moves up or down among the views. */
export function viewPassed({ view = '', writtenViews = [] }: PreviewState, way: ViewMove) {
  return viewBeside({ current: view, writtenViews }, way === 'moveViewUp' ? 'up' : 'down');
}

/** Why the view shown cannot move that way, when `viewPassed` finds none. */
export function viewStays({ view = '', writtenViews = [] }: PreviewState, way: ViewMove): string {
  return writtenViews.includes(view)
    ? `“${view}” is already the ${way === 'moveViewUp' ? 'first' : 'last'} view in the text.`
    : `The text does not write “${view}”, so it has no place there.`;
}

/** The entries of the view picker: the views, then the commands that apply to the one shown. */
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
    if (viewPassed(state, 'moveViewUp') !== undefined) {
      choices.push({ command: 'moveViewUp', label: `$(arrow-up) Move “${state.view}” Up` });
    }
    if (viewPassed(state, 'moveViewDown') !== undefined) {
      choices.push({ command: 'moveViewDown', label: `$(arrow-down) Move “${state.view}” Down` });
    }
    if (canRemoveView({ current: state.view, writtenViews: state.writtenViews ?? [] })) {
      choices.push({ command: 'removeView', label: `$(trash) Remove “${state.view}”…` });
    }
    if (state.steps && state.steps.importedFrom === undefined) {
      choices.push({
        command: 'removeScenario',
        label: `$(trash) Remove Scenario “${state.steps.id}”…`,
      });
    }
  }
  return choices;
}

/**
 * What is wrong with a view's name, or undefined. `current` is the name it has now, when renaming.
 */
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

/** Adds, renames, moves or removes a view, removes a scenario with its views, or adds the view of an element's inside. */
export function editView(
  session: Session,
  current: string,
  action:
    | { command: 'newView' | 'renameView'; name: string }
    | { command: 'removeView' }
    | { command: 'removeScenario'; scenario: string }
    | { command: 'moveView'; past: string }
    | { command: 'newInteriorView'; element: string; view: string },
): CanvasEdit {
  if (action.command === 'newInteriorView') {
    return { update: session.addView(action.view, action.element), view: action.view };
  }
  if (action.command === 'removeView') {
    // When the current name disappears, renderState chooses the first remaining view.
    return { update: session.removeView(current) };
  }
  if (action.command === 'removeScenario') {
    return { update: session.removeScenario(action.scenario) };
  }
  if (action.command === 'moveView') {
    return { update: session.moveView(current, action.past), view: current };
  }
  const view = action.name.trim();
  const update =
    action.command === 'newView'
      ? session.addView(view, session.state().model.views[current]?.scope)
      : session.renameView(current, view);
  return { update, view };
}

/**
 * What the New Sequence Diagram prompt needs: a free name, the check of the name typed, and whether
 * the model is still empty.
 */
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

/**
 * Adds a scenario and its view. `starter` also adds a person and a system for it to start with.
 * When something fails, the source stays as it was.
 */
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
