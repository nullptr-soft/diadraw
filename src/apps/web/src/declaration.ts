import type { SourceMap, Span } from '@diadraw/wasm';

/**
 * What the text declares at `offset`: the innermost line declared there, else the innermost
 * element, else the view.
 */
export function declaredAt(
  map: SourceMap | undefined,
  offset: number,
): {
  line?: string | undefined;
  element?: string | undefined;
  view?: string | undefined;
} {
  if (!map) {
    return {};
  }
  const holds = (s: Span) => s.from <= offset && offset <= s.to;
  const innermost = (entries: Readonly<Record<string, { decl: Span }>>): string | undefined => {
    let best: string | undefined;
    let length = Infinity;
    for (const id in entries) {
      if (Object.hasOwn(entries, id)) {
        const { decl } = entries[id]!;
        if (holds(decl) && decl.to - decl.from < length) {
          best = id;
          length = decl.to - decl.from;
        }
      }
    }
    return best;
  };
  const line = innermost(map.relationships);
  if (line !== undefined) {
    return { line };
  }
  const element = innermost(map.elements);
  if (element !== undefined) {
    return { element };
  }
  return { view: innermost(map.views) };
}
