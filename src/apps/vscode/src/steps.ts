import type { DiagramCanvas } from '@diadraw/web/canvas';
import '@diadraw/web/steps-panel';
import type { ScenarioTitleDetail, StepsPanel } from '@diadraw/web/steps-panel';
import type { CanvasState } from './canvas';

/**
 * Connects the steps outline of a sequence diagram: its panel, its edits and its selection, which
 * follows the canvas. `suspendProperties` hides the properties panel while the outline is open.
 */
export function mountSteps(
  send: (type: string, data?: object) => void,
  suspendProperties: (active: boolean) => void,
) {
  const get = (id: string) => document.getElementById(id)!;
  const canvas = get('canvas') as DiagramCanvas;
  const outline = document.querySelector('dd-steps') as StepsPanel;
  const panel = get('steps-panel');
  const toggle = get('steps');
  let scenario: string | undefined;
  let view: string | undefined;

  function reveal() {
    void outline.updateComplete.then(() => {
      if (!panel.hidden) {
        outline.querySelector('[aria-selected="true"]')?.scrollIntoView({ block: 'nearest' });
      }
    });
  }

  function open() {
    if (!scenario) {
      return;
    }
    suspendProperties(true);
    panel.hidden = false;
    toggle.setAttribute('aria-expanded', 'true');
    reveal();
    outline.querySelector<HTMLButtonElement>('[data-steps="add"]')?.focus();
  }

  function close(restore = true) {
    if (panel.hidden) {
      return;
    }
    panel.hidden = true;
    toggle.setAttribute('aria-expanded', 'false');
    if (restore) {
      suspendProperties(false);
      canvas.focus();
    }
  }

  toggle.onclick = () => (panel.hidden ? open() : close());
  get('hide-steps').onclick = () => close();
  outline.pickTemplate = (row) => send('pickStep', { row });
  outline.requestEdit = (action, row, text) => send('stepEdit', { action, row, text });
  outline.addEventListener('dd-scenario-title', (e) => {
    send('scenarioTitle', (e as CustomEvent<ScenarioTitleDetail>).detail);
  });
  outline.addEventListener('dd-step-choose', () => {
    canvas.selectedStep = outline.selected;
  });
  canvas.addEventListener('dd-step-select', () => {
    outline.selected = canvas.selectedStep;
    reveal();
  });

  function refresh(state: CanvasState) {
    const changed = view !== state.view || scenario !== state.steps?.id;
    view = state.view;
    scenario = state.steps?.id;
    toggle.hidden = !state.steps;
    get('scenario').textContent = scenario ?? '';
    outline.scenario = state.steps;
    outline.rows = state.steps?.rows;
    if (changed) {
      outline.selected = canvas.selectedStep = undefined;
      outline.finishEdit(undefined);
    }
    if (!state.steps) {
      close();
      return;
    }
    if (state.stepResult) {
      outline.finishEdit(state.stepResult.replaceRow, state.stepResult.error);
    }
    // A replacement may have been committed by tabbing to the next row.
    // Only structural edits should move the selection on an asynchronous reply.
    if (
      state.stepResult?.replaceRow === undefined &&
      (state.row !== undefined || (state.stepResult && !state.stepResult.error))
    ) {
      outline.selected = state.row;
      canvas.selectedStep = outline.selected;
    }
    reveal();
  }

  return { open, close, refresh };
}
