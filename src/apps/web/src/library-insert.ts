import type { DiaDraw, PaletteItem } from '@diadraw/wasm';

/** What inserting a library's palette item creates: the element's kind and, for a shape, its look. */
export interface Insertion {
  /** Built-in (`component`) or a library's (`alias:kind`); nothing for a shape of no kind. */
  readonly kind?: string;
  /** `alias:shape`, the look of a shape's or a composite's element. */
  readonly shape?: string;
}

/**
 * The kind and shape an inserted palette item's element is written with, under `alias`, the alias
 * the document uses for the item's library (the palette may have named it by another).
 */
export function insertion(item: PaletteItem, alias: string): Insertion {
  const own = `${item.alias}:`;
  const kind =
    item.type === 'kind'
      ? `${alias}:${item.id}`
      : item.kind?.startsWith(own)
        ? `${alias}:${item.kind.slice(own.length)}`
        : item.kind;
  return {
    ...(kind !== undefined && { kind }),
    ...(item.type !== 'kind' && { shape: `${alias}:${item.id}` }),
  };
}

/**
 * Insert an expanded fragment in the model, keeping the surrounding document intact. View `view`
 * draws what it adds: a view that lists its elements gets them in its `include`.
 */
export function insertFragment(dd: DiaDraw, before: string, text: string, view: string): string {
  const { model, sourceMap } = dd.parse(before);
  const body = sourceMap.model;
  const indented = text
    .split('\n')
    .map((l) => (l ? `  ${l}` : l))
    .join('\n');
  let after: string;
  if (body) {
    const at = before.lastIndexOf('}', body.to);
    after = `${before.slice(0, at).replace(/\s*$/, '\n')}${indented}\n${before.slice(at)}`;
  } else {
    after = `${before.replace(/\s*$/, '\n\n')}model {\n${indented}\n}\n`;
  }
  const session = dd.createSession(after);
  try {
    const elements = Object.keys(session.state().model.elements).filter(
      (id) => !Object.hasOwn(model.elements, id),
    );
    session.apply({ type: 'batch', operations: [] }, { view, elements });
    return session.source;
  } finally {
    session.dispose();
  }
}
