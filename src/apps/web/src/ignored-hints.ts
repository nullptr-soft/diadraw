import type { LayoutHint, ParseResult, Span } from '@diadraw/wasm';

/** A layout hint the layout could not honour, as the message above the canvas lists it. */
export interface IgnoredHint {
  /** The statement as the text writes it, or a phrase for one that is not in this text. */
  readonly text: string;
  /** Where the text writes it: its line, from 1, and its range. */
  readonly at?: Span & { readonly line: number };
}

/** What a hint the text does not have asks for, close to how the text would write it. */
function phrase(hint: LayoutHint): string {
  switch (hint.kind) {
    case 'pin':
      return `pin ${hint.element} ${hint.placement.replace('-', ' ')} ${hint.reference}`;
    case 'pinAt':
      return `pin ${hint.element} at ${hint.x}, ${hint.y}`;
    case 'align':
      return `align ${hint.elements.join(' ')} ${hint.axis === 'vertical' ? 'vertically' : 'horizontally'}`;
    case 'order':
      return `order ${hint.elements.join(' ')}`;
    case 'route':
      return `route ${hint.relationship}`;
    case 'size':
      return `size ${hint.element} ${hint.width}, ${hint.height}`;
    case 'rotate':
      return `rotate ${hint.element} ${hint.degrees}`;
    case 'connector':
      return `connector "${hint.label}" ${hint.relationship}`;
    case 'direction':
      return `layout of ${hint.element} direction ${hint.direction}`;
  }
}

/**
 * Finds the hints a render of `view` reports as ignored in the text they come from. `parsed` is
 * that text's own parse: its hints and their spans are in the same order. A hint is found by what
 * it says, as an imported file can give the session's model more hints than the text has; one
 * written twice is found once for each time it is reported.
 */
export function ignoredHintsIn(
  text: string,
  parsed: Pick<ParseResult, 'model' | 'sourceMap'>,
  view: string,
  ignored: readonly LayoutHint[],
): IgnoredHint[] {
  const spans = new Map<string, Span[]>();
  const written = parsed.sourceMap.views[view]?.hints ?? [];
  parsed.model.views[view]?.hints.forEach((hint, i) => {
    const span = written[i];
    if (span) {
      const key = JSON.stringify(hint);
      spans.set(key, [...(spans.get(key) ?? []), span]);
    }
  });
  const found = ignored.map((hint): IgnoredHint => {
    const span = spans.get(JSON.stringify(hint))?.shift();
    if (!span) {
      return { text: phrase(hint) };
    }
    return {
      text: text.slice(span.from, span.to).replace(/\s+/g, ' ').trim(),
      at: { from: span.from, to: span.to, line: text.slice(0, span.from).split('\n').length },
    };
  });
  // In the text's order, those it does not have last.
  return found.sort((a, b) => (a.at?.from ?? Infinity) - (b.at?.from ?? Infinity) || 0);
}
