/** The order of a document's views, which is their order in the text. */

/** The views as a menu lists them, and the one shown. */
export interface ViewsShown {
  readonly views: readonly string[];
  /** Those that the text writes, in the same order: only they have a place in it. */
  readonly writtenViews: readonly string[];
  readonly current: string;
  /** The scenario that the view shown draws, if this file declares one that it does. */
  readonly scenario?: string | undefined;
}

/**
 * The view that `current` changes places with when it moves `way` among the views; undefined at the
 * end of the list, and for a view that the text does not write.
 */
export function viewBeside(
  { writtenViews, current }: Pick<ViewsShown, 'writtenViews' | 'current'>,
  way: 'up' | 'down',
): string | undefined {
  const at = writtenViews.indexOf(current);
  return at < 0 ? undefined : writtenViews[way === 'up' ? at - 1 : at + 1];
}
