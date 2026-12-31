import type { EndTarget, Session, SourceUpdate } from '@diadraw/wasm';
import type { CanvasEdit } from './canvas-edit';
import type { PreviewState } from './preview';
import type { Subject } from './properties';

export const connectionCommands = [
  'addPort',
  'addProvidedInterface',
  'addRequiredInterface',
  'switchInterface',
  'drawAsConnectors',
  'drawAsLine',
] as const;

/** One thing the Connect command can end a line on. */
export interface ConnectionTarget {
  readonly label: string;
  readonly description: string;
  readonly target: EndTarget;
}

/**
 * What a line from `source` can go to in the view shown: its other shapes, then its lines. The two
 * halves a notation draws of one line (`~name:source`) go by the box between them, a shape.
 */
export function connectionTargets(state: PreviewState, source: string): ConnectionTarget[] {
  if (!state.drawing) {
    return [];
  }
  const { elements, ends } = state.drawing;
  return [
    ...elements
      .filter((id) => id !== source)
      .map((id) => {
        // The box a notation draws of a line (`~employs`) goes by the line's name.
        const line = id.startsWith('~') ? id.slice(1) : undefined;
        return line === undefined
          ? { label: state.names?.[id] || id, description: id, target: id }
          : { label: line, description: `line ${line}`, target: id };
      }),
    ...Object.keys(ends)
      .filter((id) => !id.startsWith('~'))
      .map((id) => ({
        label: state.labels?.[id] || id,
        description: `line ${id}`,
        target: { relationship: id },
      })),
  ];
}

/**
 * Runs one connection command on the selected shape or line: adds a port or an interface to a
 * shape, switches a line between a provided and a required interface, or draws a line as a pair of
 * connectors and back. `label` is the text of the connectors; an empty one draws the line.
 */
export function editConnection(
  session: Session,
  view: string,
  subject: Subject,
  action: unknown,
  label?: string,
): CanvasEdit {
  const { kind, id } = subject;
  if (kind === 'element') {
    if (
      action !== 'addPort' &&
      action !== 'addProvidedInterface' &&
      action !== 'addRequiredInterface'
    ) {
      throw new Error('Select one connection on the canvas.');
    }
    const created =
      action === 'addPort'
        ? session.create('port', { parent: id, view })
        : session.addInterface(id, action === 'addProvidedInterface', view);
    return { update: created.update, selection: { elements: [created.id], relationships: [] } };
  }
  if (action === 'switchInterface') {
    if (!session.isInterfaceLine(id)) {
      throw new Error('Select a line that provides or requires an interface.');
    }
    const update = session.switchInterfaceLine(id);
    return { update, selection: { elements: [], relationships: [followed(id, update)] } };
  }
  if (action === 'drawAsLine' || (action === 'drawAsConnectors' && label !== undefined)) {
    const value = action === 'drawAsLine' ? '' : label?.trim();
    const update = value ? session.drawAsConnectors(view, id, value) : session.drawAsLine(view, id);
    return { update, selection: { elements: [], relationships: [followed(id, update)] } };
  }
  throw new Error('Select one shape on the canvas.');
}

/** Line `id` after `update`, which can give a line a name for what it writes. */
function followed(id: string, update: SourceUpdate | undefined): string {
  return update?.renamedLines?.find((line) => line.from === id)?.to ?? id;
}
