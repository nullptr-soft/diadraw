import type { Session } from '@diadraw/wasm';
import type { CanvasEdit } from './canvas-edit';
import type { Subject } from './properties';

export const connectionCommands = [
  'addPort',
  'addProvidedInterface',
  'addRequiredInterface',
  'switchInterface',
  'drawAsConnectors',
  'drawAsLine',
] as const;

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
    const next = update.renamedLines?.find((line) => line.from === id)?.to ?? id;
    return { update, selection: { elements: [], relationships: [next] } };
  }
  if (action === 'drawAsLine' || (action === 'drawAsConnectors' && label !== undefined)) {
    const value = action === 'drawAsLine' ? '' : label?.trim();
    const update = value ? session.drawAsConnectors(view, id, value) : session.drawAsLine(view, id);
    return { update, selection: { elements: [], relationships: [id] } };
  }
  throw new Error('Select one shape on the canvas.');
}
