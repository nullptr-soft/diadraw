import type {
  Direction,
  LayoutHint,
  LayoutOptions,
  Model,
  Operation,
  RenderedView,
  View,
} from '@diadraw/wasm';

// How a view is laid out, as the properties panels show and change it: the view's `layout` line
// (style-panel.ts) and a container's own `layout of … direction` line (inspector.ts). The web app
// and the VS Code extension both write through the operations here.

/** A layout algorithm, as the View section offers it. */
export interface LayoutChoice {
  readonly algorithm: string;
  readonly label: string;
  /** What it does with the boxes, shown under the picker. */
  readonly about: string;
  /** Whether it reads the view's `direction` and `spacing`; the panel hides one it does not. */
  readonly direction: boolean;
  readonly spacing: boolean;
}

export const LAYOUTS: readonly LayoutChoice[] = [
  {
    algorithm: 'layered',
    label: 'Layered',
    about: 'In layers that follow the lines',
    direction: true,
    spacing: true,
  },
  {
    algorithm: 'tree',
    label: 'Tree',
    about: 'Parents centred over their children',
    direction: true,
    spacing: true,
  },
  {
    algorithm: 'grid',
    label: 'Grid',
    about: 'In rows and columns, in the order they are listed',
    direction: true,
    spacing: true,
  },
  {
    algorithm: 'radial',
    label: 'Radial',
    about: 'On rings around the best-connected box',
    direction: false,
    spacing: true,
  },
  {
    algorithm: 'force',
    label: 'Force',
    about: 'Connected boxes pull together, others push apart',
    direction: false,
    spacing: true,
  },
  {
    algorithm: 'fixed',
    label: 'Fixed',
    about: 'Where you put them; boxes you have not placed line up in a row',
    direction: false,
    spacing: false,
  },
  {
    algorithm: 'sequence',
    label: 'Sequence',
    about: "Lifelines with the scenario's steps between them",
    direction: false,
    spacing: false,
  },
];

export const DIRECTIONS: readonly { readonly value: Direction; readonly label: string }[] = [
  { value: 'down', label: 'Down' },
  { value: 'right', label: 'Right' },
  { value: 'up', label: 'Up' },
  { value: 'left', label: 'Left' },
];

/** The layout of the view the canvas shows, as the View section shows it. */
export interface ViewLayout {
  readonly view: string;
  readonly options: LayoutOptions;
  /** Whether the view draws a scenario, the only one a sequence has steps for. */
  readonly scenario: boolean;
}

/** The layout of a view, as the panel shows it. Undefined when there is no such view. */
export function viewLayout(model: Model, id: string | undefined): ViewLayout | undefined {
  const view = viewOf(model, id);
  return view && { view: view.id, options: view.layout, scenario: view.scenario !== undefined };
}

/** An algorithm by name; one DiaDraw does not know is drawn as `layered`, which it is taken for. */
export const layoutChoice = (algorithm: string): LayoutChoice =>
  LAYOUTS.find((l) => l.algorithm === algorithm) ?? LAYOUTS[0]!;

/** The parts of a view's `layout` line, each a field of the View section. */
export type LayoutField = keyof LayoutOptions;

/**
 * Sets one part of a view's layout to a field's text (an empty `spacing` is the algorithm's own),
 * or undefined when the view has it already. Throws for a text the field does not take.
 */
export function layoutOperation(
  model: Model,
  id: string | undefined,
  field: LayoutField,
  text: string,
): Operation | undefined {
  const view = viewOf(model, id);
  if (!view) {
    return undefined;
  }
  const layout = changedLayout(view.layout, field, text.trim());
  const same = (['algorithm', 'direction', 'spacing'] as const).every(
    (key) => layout[key] === view.layout[key],
  );
  return same ? undefined : { type: 'setLayout', view: view.id, layout };
}

/** The layout with one field set to what was typed. Throws when the field can't have that value. */
function changedLayout(now: LayoutOptions, field: LayoutField, text: string): LayoutOptions {
  if (field === 'algorithm') {
    if (text !== now.algorithm && !LAYOUTS.some((l) => l.algorithm === text)) {
      throw new Error(`"${text}" is not a layout`);
    }
    // A sequence warns about both. The others leave what they do not read alone, so it is still
    // there for the next layout tried.
    return text === 'sequence' && text !== now.algorithm
      ? { algorithm: text, direction: 'down' }
      : { ...now, algorithm: text };
  }
  if (field === 'direction') {
    return { ...now, direction: directionNamed(text) };
  }
  const { spacing: _, ...rest } = now;
  if (!text) {
    return rest;
  }
  const spacing = Number(text);
  if (!Number.isFinite(spacing) || spacing < 0) {
    throw new Error('Spacing is a number of pixels, 0 or more');
  }
  return { ...rest, spacing };
}

/** Which way a container's children flow, as the inspector's Layout section shows it. */
export interface ContainerFlow {
  /** The direction its own `layout of` line gives it. */
  readonly own?: Direction;
  /** The direction it takes without one: that of the container around it, else the view's. */
  readonly around: Direction;
  /** Whether the view flows it its own way: a layered view that draws its children in it. */
  readonly read: boolean;
}

/**
 * How `element` flows in the view drawn as `drawing`. Undefined for one that has no direction to
 * set; one that has a `layout of` line shows it even where the view does not read it, so it can be
 * seen and cleared.
 */
export function containerFlow(
  model: Model,
  drawing: RenderedView | undefined,
  element: string,
): ContainerFlow | undefined {
  const view = viewOf(model, drawing?.view);
  if (!drawing || !view) {
    return undefined;
  }
  const layered = layoutChoice(view.layout.algorithm).algorithm === 'layered';
  const read =
    layered && Object.hasOwn(drawing.nodes, element) && drawing.holders.includes(element);
  const own = ownDirection(view, element);
  if (!read && !own) {
    return undefined;
  }
  let around = view.layout.direction;
  if (layered) {
    let at = drawing.parents[element];
    // The parents are the model's tree; the set only keeps a broken one from hanging the walk.
    for (const seen = new Set<string>(); at !== undefined && !seen.has(at); ) {
      seen.add(at);
      const flows = Object.hasOwn(drawing.nodes, at) ? ownDirection(view, at) : undefined;
      if (flows) {
        around = flows;
        break;
      }
      at = drawing.parents[at];
    }
  }
  return { ...(own && { own }), around, read };
}

/**
 * Gives `element` a direction of its own in a view (`layout of element direction right`), or with
 * an empty text takes it away; undefined when that changes nothing.
 */
export function flowOperation(
  model: Model,
  id: string | undefined,
  element: string,
  text: string,
): Operation | undefined {
  const view = viewOf(model, id);
  if (!view) {
    return undefined;
  }
  const lines = view.hints.flatMap((hint, index) => (flows(hint, element) ? [index] : []));
  const last = lines.at(-1);
  if (!text) {
    // Every line of it, from the end so that the indexes hold.
    const operations = lines
      .reverse()
      .map((index): Operation => ({ type: 'removeHint', view: view.id, index }));
    return operations.length > 1 ? { type: 'batch', operations } : operations[0];
  }
  const hint: LayoutHint = { kind: 'direction', element, direction: directionNamed(text) };
  if (last === undefined) {
    return { type: 'addHint', view: view.id, hint };
  }
  return ownDirection(view, element) === hint.direction
    ? undefined
    : { type: 'replaceHint', view: view.id, index: last, hint };
}

/** The view with this id, if the model has it. */
const viewOf = (model: Model, id: string | undefined): View | undefined =>
  id !== undefined && Object.hasOwn(model.views, id) ? model.views[id] : undefined;

/** Whether a hint gives the direction inside this element. */
const flows = (
  hint: LayoutHint,
  element: string,
): hint is Extract<LayoutHint, { kind: 'direction' }> =>
  hint.kind === 'direction' && hint.element === element;

/** The direction a view gives an element itself: the last of its lines, as the layout reads them. */
const ownDirection = (view: View, element: string): Direction | undefined =>
  view.hints.filter((hint) => flows(hint, element)).at(-1)?.direction;

/** The direction by this name. Throws when there is none. */
function directionNamed(text: string): Direction {
  const found = DIRECTIONS.find((d) => d.value === text);
  if (!found) {
    throw new Error(`"${text}" is not a direction: down, right, up or left`);
  }
  return found.value;
}
