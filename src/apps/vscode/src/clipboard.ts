import type { RenderedView, Session } from '@diadraw/wasm';
import {
  type Clipboard,
  copyShapes,
  pasteShapes,
  showsElement,
} from '@diadraw/web/selection-edits';
import type { CanvasEdit } from './canvas-edit';

export const shapeCommands = ['cutShapes', 'copyShapes', 'pasteShapes', 'duplicateShapes'] as const;

/** A command that copies, cuts, pastes or duplicates shapes. */
export type ShapeCommand = (typeof shapeCommands)[number];

/** The host owns the shape data. Only visible element ids come from the webview. */
function selectedShapes(session: Session, drawing: RenderedView, ids: unknown) {
  if (
    !Array.isArray(ids) ||
    !ids.length ||
    !ids.every((id) => typeof id === 'string' && showsElement(drawing, id))
  ) {
    throw new Error('Select one or more shapes on the canvas.');
  }
  const { model } = session.state();
  if (!ids.every((id) => Object.hasOwn(model.elements, id))) {
    throw new Error('The selected shapes are no longer available.');
  }
  return { shapes: copyShapes(model, ids), elements: ids };
}

/** Shared by the previews in one extension host, independent of the text clipboard. */
export class ShapeClipboard {
  #shapes: Clipboard | undefined;

  /**
   * Keeps a copy of the shapes with these ids. Throws unless each one is an element of the view.
   */
  copy(session: Session, drawing: RenderedView, ids: unknown) {
    this.#shapes = selectedShapes(session, drawing, ids).shapes;
  }

  /**
   * Cuts, pastes or duplicates shapes. A paste or duplicate that leaves an error in the text is
   * undone and throws; so does an unknown action, or a paste with nothing copied.
   */
  edit(session: Session, drawing: RenderedView, action: unknown, ids: unknown): CanvasEdit {
    if (action === 'cutShapes') {
      const { shapes, elements } = selectedShapes(session, drawing, ids);
      this.#shapes = shapes;
      const selection = { elements: [], relationships: [] };
      return { update: session.remove({ elements, relationships: [] }, drawing.view), selection };
    }
    if (action !== 'pasteShapes' && action !== 'duplicateShapes') {
      throw new Error('Unknown clipboard action.');
    }
    const shapes =
      action === 'duplicateShapes' ? selectedShapes(session, drawing, ids).shapes : this.#shapes;
    if (!shapes) {
      throw new Error('Copy or cut shapes on a DiaDraw canvas first.');
    }
    const { model } = session.state();
    const view = model.views[drawing.view];
    if (!view) {
      throw new Error('The destination view is no longer available.');
    }
    const { operations, selection, show } = pasteShapes(model, view, shapes);
    const before = session.source;
    try {
      const update = session.apply({ type: 'batch', operations }, show);
      const error = update.diagnostics.find((d) => d.severity === 'error');
      if (error) {
        throw new Error(error.message);
      }
      return { update, selection: { elements: selection, relationships: [] } };
    } catch (error) {
      if (session.source !== before) {
        session.setSource(before);
      }
      throw error;
    }
  }
}
