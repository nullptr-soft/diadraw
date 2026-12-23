/** What the gallery's order needs of a palette item. */
interface Placed {
  readonly type: string;
  readonly category: string;
}

/**
 * A library's gallery items in the order its sections show: as the core lists them (shapes, then
 * kinds), unless every shape is another look of the library's kinds, in a category that holds
 * kinds too (aws's alternate icons). Then the categories come in the order of the kinds, as the
 * native apps' Add lists them (AWS's groups first), each category's kinds before its shapes.
 */
export function galleryOrder<T extends Placed>(items: readonly T[]): T[] {
  const kinds = items.filter((i) => i.type === 'kind');
  const kindCategories = [...new Set(kinds.map((i) => i.category))];
  const others = items.filter((i) => i.type !== 'kind');
  if (!kinds.length || others.some((i) => !kindCategories.includes(i.category))) {
    return [...items];
  }
  return kindCategories.flatMap((c) => [
    ...kinds.filter((i) => i.category === c),
    ...others.filter((i) => i.category === c),
  ]);
}
