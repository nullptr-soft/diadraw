import type { Selection, SourceMap, Span } from '@diadraw/wasm';
import { declaredAt } from '@diadraw/web/declaration';
import type { PreviewState } from './preview';

export function destination(map: SourceMap, offset: number, state: PreviewState) {
  const { element, line, view } = declaredAt(map, offset);
  const id = line ?? element;
  if (id !== undefined) {
    const drawing = state.drawing;
    if (!drawing || !Object.hasOwn(line !== undefined ? drawing.ends : drawing.nodes, id)) {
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

// Read offsets only from the host's map, never from a webview message.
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
