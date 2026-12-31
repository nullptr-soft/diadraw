/**
 * The button in the middle of the canvas that starts an empty drawing: `step` in a scenario
 * without steps, `shape` in a model without elements. None while the view draws a decoration (a
 * note, a box, a legend), which the button could cover; the toolbar and the steps panel still add.
 * `scenarioSteps` counts the steps of the scenario the view draws, undefined when it draws none.
 */
export function startPrompt(
  model: { readonly elements: Readonly<Record<string, unknown>> } | undefined,
  drawn: { readonly decorations: readonly unknown[] } | undefined,
  scenarioSteps: number | undefined,
): 'step' | 'shape' | undefined {
  if (drawn?.decorations.length) {
    return undefined;
  }
  if (scenarioSteps === 0) {
    return 'step';
  }
  return model && !Object.keys(model.elements).length ? 'shape' : undefined;
}
