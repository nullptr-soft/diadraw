import type {
  Box,
  EndTarget,
  Placement,
  RenderedView,
  Point,
  Reorder,
  Selection,
  Session,
  SourceUpdate,
  StepGesture,
  TextEdit,
} from '@diadraw/wasm';
import { isLayerCommand } from '@diadraw/web/layer-menu';
import { NEW_GROUP, selectedOnceUngrouped } from '@diadraw/web/selection-edits';

/** Only gestures cross the webview boundary. The host chooses the document, view and edits. */
export const gestures = [
  'drop',
  'move',
  'move-decoration',
  'resize-decoration',
  'fit-decoration',
  'attach-decoration',
  'resize',
  'fit',
  'rotate',
  'reparent',
  'regroup',
  'join',
  'connect',
  'reconnect',
  'reroute',
  'fix-end',
  'rename',
  'relabel',
  'rename-group',
  'delete',
  'step',
] as const;

/**
 * The result of an edit made on the canvas or in a panel: the source update to commit, and what the
 * webview shows after it.
 */
export interface CanvasEdit {
  update: SourceUpdate | undefined;
  /** Destination after VS Code accepts a view change. */
  view?: string;
  openSteps?: boolean;
  selection?: Selection;
  /** The canvas opens the label of what is selected for typing. */
  editLabel?: boolean;
  /** The element that this moved up or down in the text. */
  reordered?: { id: string; way: Extract<Reorder, 'up' | 'down'> };
  row?: number | undefined;
  stepResult?: { replaceRow?: number; error?: string };
}

/** Whether a value from the webview is a string. */
const string = (s: unknown): s is string => typeof s === 'string';
/** Whether a value from the webview is an array of strings. */
const strings = (s: unknown): s is string[] => Array.isArray(s) && s.every(string);
/** Whether a value from the webview is an object, an array included. */
const object = (v: unknown): v is Record<string, unknown> => !!v && typeof v === 'object';
/** Whether a value from the webview is a finite number. */
const finite = (n: unknown): n is number => typeof n === 'number' && Number.isFinite(n);
/** Whether a value from the webview can be an index: a safe integer, not negative. */
const index = (n: unknown): n is number => finite(n) && Number.isSafeInteger(n) && n >= 0;
/** Whether a value from the webview is a point with finite coordinates. */
const point = (p: unknown): p is Point => object(p) && finite(p.x) && finite(p.y);
/** Whether a value from the webview is a box: a point with a finite width and height. */
const box = (b: unknown): b is Box => object(b) && finite(b.width) && finite(b.height) && point(b);
/** Whether a value from the webview is one of the four sides something can be placed on. */
const placement = (s: unknown): s is Placement =>
  s === 'below' || s === 'above' || s === 'left-of' || s === 'right-of';
/** Whether a value from the webview names an end of a line. */
const end = (e: unknown) => e === 'source' || e === 'target';
/** What an end of a line goes to, with nothing else the message may carry; or undefined. */
const endTarget = (t: unknown): EndTarget | undefined =>
  string(t)
    ? t
    : object(t) && string(t.relationship)
      ? { relationship: t.relationship }
      : undefined;

/** Why an element cannot move each way in the text, said of it. */
const STAYS: Readonly<Record<Reorder, string>> = {
  up: 'is the first of those beside it in the text',
  down: 'is the last of those beside it in the text',
  in: 'has no row above it that can hold it',
  out: 'is not inside another row',
};
/**
 * What to say of an element moved up or down in the text when view `view` still draws it where it
 * was: lines, a pin or another hint can say where that is. Undefined when it shows.
 */
export function stayedInPlace(
  { reordered }: CanvasEdit,
  view: string,
  before: RenderedView | undefined,
  after: RenderedView | undefined,
): string | undefined {
  const was = reordered && before?.nodes[reordered.id];
  const now = reordered && after?.nodes[reordered.id];
  return was && now && was.x === now.x && was.y === now.y
    ? `Moved “${reordered.id}” ${reordered.way} in the text. View ${view} keeps it where it was.`
    : undefined;
}

/** Whether a value from the webview is a way to move an element in the text. */
const reorder = (w: unknown): w is Reorder => string(w) && Object.hasOwn(STAYS, w);

/** Whether a value from the webview is a canvas selection. Its ids are not looked up here. */
function selection(s: unknown): s is Selection {
  return (
    object(s) &&
    strings(s.elements) &&
    strings(s.relationships) &&
    (s.groups === undefined || strings(s.groups)) &&
    (s.decorations === undefined || (Array.isArray(s.decorations) && s.decorations.every(index)))
  );
}

/** Whether a value from the webview is a gesture on the steps of a sequence diagram. */
function step(g: unknown): g is StepGesture {
  if (!object(g)) {
    return false;
  }
  switch (g.kind) {
    case 'move':
      return index(g.line) && index(g.gap);
    case 'add':
      return string(g.from) && string(g.to) && index(g.gap);
    case 'remove':
      return index(g.row);
    case 'reconnect':
      return index(g.row) && end(g.end) && string(g.to);
    default:
      return false;
  }
}

/** The host supplies the exact hint that a drop at this position would write.
 * A failed preview must still acknowledge the request so the next move can retry. */
export function previewDrop(
  session: Session,
  view: string,
  drawing: RenderedView,
  detail: unknown,
) {
  if (
    !object(detail) ||
    !string(detail.id) ||
    !Object.hasOwn(drawing.nodes, detail.id) ||
    !box(detail.box) ||
    typeof detail.freeform !== 'boolean'
  ) {
    return;
  }
  try {
    return session.dropHint(view, detail.id, detail.box, detail.freeform);
  } catch {
    return undefined;
  }
}

/** Resolve the scenario from the active view. Row indices only apply to this revision. */
export function editStep(session: Session, view: string, detail: unknown): CanvasEdit {
  const id = session.state().model.views[view]?.scenario;
  if (!id || !object(detail)) {
    throw new Error('Missing scenario');
  }
  const { action, row, text } = detail;
  const rows = session.scenarioSteps(id).rows;
  if (!(action === 'insert' && row === undefined) && (!index(row) || !rows[row])) {
    throw new Error('Invalid step row');
  }
  if (
    action !== 'insert' &&
    action !== 'replace' &&
    action !== 'remove' &&
    action !== 'moveUp' &&
    action !== 'moveDown'
  ) {
    throw new Error('Invalid step action');
  }
  if ((action === 'insert' || action === 'replace') && !string(text)) {
    throw new Error('Missing step text');
  }
  const stepResult = action === 'replace' && row !== undefined ? { replaceRow: row } : {};
  try {
    const result = session.editSteps(id, action, row, string(text) ? text : '');
    return { ...result, stepResult };
  } catch (error) {
    return {
      update: undefined,
      stepResult: {
        ...stepResult,
        error: error instanceof Error ? error.message : String(error),
      },
    };
  }
}

/** What a drop into another place changes; the element stays selected under its id there. */
const moved = (result: ReturnType<Session['reparent']>): CanvasEdit =>
  result
    ? { update: result.update, selection: { elements: [result.id], relationships: [] } }
    : { update: undefined };

/**
 * Applies one canvas gesture to `view`. The action and its detail come from the webview, so both
 * are checked first: throws when the action is unknown or its detail has the wrong form.
 */
export function editCanvas(
  session: Session,
  view: string,
  action: unknown,
  detail: unknown,
): CanvasEdit {
  if (!object(detail)) {
    throw new Error('Missing canvas gesture');
  }
  const d = detail;
  const { id } = d;
  switch (action) {
    case 'drop':
      if (string(id) && box(d.box) && typeof d.freeform === 'boolean') {
        return { update: session.drop(view, id, d.box, d.freeform) };
      }
      break;
    case 'move':
      if (strings(d.ids) && point(d.offset)) {
        return { update: session.move(view, d.ids, d.offset) };
      }
      break;
    case 'move-decoration':
      if (index(d.index) && point(d.at)) {
        return { update: session.moveDecoration(view, d.index, d.at) };
      }
      break;
    case 'resize-decoration':
      if (index(d.index) && box(d.box)) {
        return { update: session.resizeDecoration(view, d.index, d.box) };
      }
      break;
    case 'fit-decoration':
      if (index(d.index)) {
        return { update: session.fitDecoration(view, d.index) };
      }
      break;
    case 'attach-decoration':
      if (index(d.index) && string(d.element) && placement(d.side)) {
        return { update: session.attachDecoration(view, d.index, d.element, d.side) };
      }
      break;
    case 'resize':
      if (string(id) && box(d.box)) {
        return { update: session.resize(view, id, d.box) };
      }
      break;
    case 'fit':
      if (strings(d.ids) && d.ids.length) {
        return { update: session.fit(view, d.ids) };
      }
      if (string(id)) {
        return { update: session.fit(view, [id]) };
      }
      break;
    case 'rotate':
      if (string(id) && finite(d.degrees)) {
        return { update: session.rotate(view, id, d.degrees) };
      }
      break;
    case 'reparent':
      if (string(id) && string(d.parent) && box(d.box) && typeof d.freeform === 'boolean') {
        return moved(session.reparent(view, id, d.parent || undefined, d.box, d.freeform));
      }
      break;
    case 'regroup':
      if (string(id) && string(d.group) && box(d.box) && typeof d.freeform === 'boolean') {
        return moved(session.regroup(view, id, d.group || undefined, d.box, d.freeform));
      }
      break;
    case 'join':
      if (string(d.dropped) && string(d.onto)) {
        return {
          update: session.joinInterfaces(view, d.dropped, d.onto),
          selection: { elements: [d.onto], relationships: [] },
        };
      }
      break;
    case 'connect': {
      const target = endTarget(d.target);
      if (string(d.source) && target !== undefined) {
        return { update: session.connect(d.source, target) };
      }
      break;
    }
    case 'reconnect': {
      const target = endTarget(d.target);
      if (string(id) && end(d.end) && target !== undefined) {
        const result = session.reconnect(id, d.end, target);
        return result
          ? { update: result.update, selection: { elements: [], relationships: [result.id] } }
          : { update: undefined };
      }
      break;
    }
    case 'reroute':
      if (string(id) && Array.isArray(d.points) && d.points.every(point)) {
        return { update: session.reroute(view, id, d.points) };
      }
      break;
    case 'fix-end':
      if (string(id) && end(d.end) && (d.at === undefined || point(d.at))) {
        return { update: session.fixEnd(view, id, d.end, d.at) };
      }
      break;
    case 'identifier':
      if (string(id) && string(d.to)) {
        const result = session.renameElement(id, d.to);
        return { update: result.update, selection: { elements: [result.id], relationships: [] } };
      }
      break;
    case 'rename':
      if (string(id) && string(d.name)) {
        return { update: session.apply({ type: 'renameElement', id, name: d.name }) };
      }
      break;
    case 'relabel':
      if (string(id) && (d.label === undefined || string(d.label))) {
        return { update: session.apply({ type: 'setRelationshipLabel', id, label: d.label }) };
      }
      break;
    case 'delete':
      if (selection(d.selection)) {
        return { update: session.remove(d.selection, view) };
      }
      break;
    case 'rename-group':
      if (string(id) && string(d.name)) {
        const result = session.renameGroup(id, d.name);
        return {
          update: result.update,
          selection: { elements: [], relationships: [], groups: [result.id] },
        };
      }
      break;
    case 'layer':
      if (isLayerCommand(d.command) && strings(d.ids) && (d.tag === undefined || string(d.tag))) {
        return { update: session.layer(view, d.command, d.ids, d.tag) };
      }
      break;
    case 'group':
      if (selection(d.selection)) {
        const result = session.group(view, d.selection, NEW_GROUP);
        return {
          update: result.update,
          selection: { elements: [], relationships: [], groups: [result.id] },
          editLabel: true,
        };
      }
      break;
    case 'ungroup':
      if (selection(d.selection)) {
        const { model } = session.state();
        return {
          update: session.ungroup(d.selection),
          selection: selectedOnceUngrouped(model, d.selection),
        };
      }
      break;
    case 'reorder':
      if (string(id) && reorder(d.way)) {
        const moved = session.reorder(view, id, d.way);
        if (!moved) {
          throw new Error(
            d.way === 'in' || d.way === 'out' || session.reorders(view, id).length
              ? `“${id}” ${STAYS[d.way]}.`
              : `“${id}” has nothing to pass in the text in this view.`,
          );
        }
        return {
          update: moved.update,
          selection: { elements: [moved.id], relationships: [] },
          ...(d.way === 'up' || d.way === 'down'
            ? { reordered: { id: moved.id, way: d.way } }
            : {}),
        };
      }
      break;
    case 'remove-from-view':
      if (selection(d.selection)) {
        return { update: session.removeFromView(view, d.selection) };
      }
      break;
    case 'step':
      if (step(d.gesture)) {
        const scenario = session.state().model.views[view]?.scenario;
        if (scenario !== undefined) {
          return session.editStepsOnCanvas(scenario, d.gesture);
        }
      }
      break;
  }
  throw new Error('Invalid canvas gesture');
}

/** Both APIs count UTF-16 offsets. A core reprint can have no individual edits. */
export function patches(before: string, update: SourceUpdate): readonly TextEdit[] {
  return update.edits.length
    ? update.edits
    : [{ from: 0, to: before.length, insert: update.source }];
}
