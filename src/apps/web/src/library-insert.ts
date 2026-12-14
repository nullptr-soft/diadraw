import type { PaletteItem } from '@diadraw/wasm';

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
