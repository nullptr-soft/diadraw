import type {
  Box,
  RenderedView,
  Point,
  Selection,
  Session,
  SourceUpdate,
  StepGesture,
  TextEdit,
} from '@diadraw/wasm';

/** Only gestures cross the webview boundary. The host chooses the document, view and edits. */
export const gestures = [
  'drop',
  'move',
  'move-decoration',
  'resize',
  'fit',
  'rotate',
  'reparent',
  'join',
  'connect',
  'reconnect',
  'reroute',
  'rename',
  'relabel',
  'delete',
  'step',
] as const;

export interface CanvasEdit {
  update: SourceUpdate | undefined;
  /** Destination after VS Code accepts a view change. */
  view?: string;
  openSteps?: boolean;
  selection?: Selection;
  row?: number | undefined;
  stepResult?: { replaceRow?: number; error?: string };
}

const string = (s: unknown): s is string => typeof s === 'string';
const strings = (s: unknown): s is string[] => Array.isArray(s) && s.every(string);
const object = (v: unknown): v is Record<string, unknown> => !!v && typeof v === 'object';
const finite = (n: unknown): n is number => typeof n === 'number' && Number.isFinite(n);
const index = (n: unknown): n is number => finite(n) && Number.isSafeInteger(n) && n >= 0;
const point = (p: unknown): p is Point => object(p) && finite(p.x) && finite(p.y);
const box = (b: unknown): b is Box => object(b) && finite(b.width) && finite(b.height) && point(b);
const end = (e: unknown) => e === 'source' || e === 'target';

function selection(s: unknown): s is Selection {
  return (
    object(s) &&
    strings(s.elements) &&
    strings(s.relationships) &&
    (s.groups === undefined || strings(s.groups)) &&
    (s.decorations === undefined || (Array.isArray(s.decorations) && s.decorations.every(index)))
  );
}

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
        const result = session.reparent(view, id, d.parent || undefined, d.box, d.freeform);
        return result
          ? { update: result.update, selection: { elements: [result.id], relationships: [] } }
          : { update: undefined };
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
    case 'connect':
      if (string(d.source) && string(d.target)) {
        return { update: session.connect(d.source, d.target) };
      }
      break;
    case 'reconnect':
      if (string(id) && end(d.end) && string(d.element)) {
        const result = session.reconnect(id, d.end, d.element);
        return result
          ? { update: result.update, selection: { elements: [], relationships: [result.id] } }
          : { update: undefined };
      }
      break;
    case 'reroute':
      if (string(id) && Array.isArray(d.points) && d.points.every(point)) {
        return { update: session.reroute(view, id, d.points) };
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
