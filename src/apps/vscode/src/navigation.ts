import type { Declared, RenderedView, Selection, SourceMap, Span } from '@diadraw/wasm';
import { showsElement } from '@diadraw/web/selection-edits';
import type { PreviewState } from './preview';

/** What of a selection the drawing shows: what the preview selects after an edit. */
export const shownOf = (
  drawing: RenderedView | undefined,
  { elements, relationships, groups }: Selection,
) => ({
  elements: elements.filter((id) => drawing && showsElement(drawing, id)),
  relationships: relationships.filter((id) => drawing && Object.hasOwn(drawing.ends, id)),
  groups: groups?.filter((id) => drawing?.groups.some((group) => group.id === id)),
});

/** Where a reveal of what the text declares goes: a selection in the view drawn, or another view. */
export function destination({ element, line, view }: Declared, state: PreviewState) {
  const id = line ?? element;
  if (id !== undefined) {
    const drawing = state.drawing;
    const shown =
      drawing && (line !== undefined ? Object.hasOwn(drawing.ends, id) : showsElement(drawing, id));
    if (!shown) {
      return { message: `${id} is not in this view` };
    }
    return {
      id,
      selection: { elements: element ? [element] : [], relationships: line ? [line] : [] },
    };
  }
  if (view !== undefined && state.views.includes(view)) {
    return { view };
  }
  return { message: 'Nothing on the canvas is declared there.' };
}

/**
 * The places in the source where the items of `selection` are declared. Offsets come only from the
 * host's map, never from a webview message.
 */
export function declarations(
  map: SourceMap,
  view: string | undefined,
  selection: Selection,
): Span[] {
  const { elements, relationships, groups = [], decorations = [] } = selection;
  if (![elements, relationships, groups, decorations].every(Array.isArray)) {
    return [];
  }
  const spans: Span[] = [];
  for (const id of elements) {
    if (typeof id === 'string' && Object.hasOwn(map.elements, id)) {
      spans.push(map.elements[id]!.name);
    }
  }
  for (const id of relationships) {
    if (typeof id === 'string' && Object.hasOwn(map.relationships, id)) {
      spans.push(map.relationships[id]!.decl);
    }
  }
  for (const id of groups) {
    if (typeof id === 'string' && Object.hasOwn(map.groups, id)) {
      const group = map.groups[id]!;
      spans.push({ from: group.decl.from, to: group.body.from });
    }
  }
  for (const index of decorations) {
    const span = view && Number.isSafeInteger(index) && map.views[view]?.decorations?.[index];
    if (span) {
      spans.push(span);
    }
  }
  return spans;
}
