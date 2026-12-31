import { ownStyles, withOwnLook } from './style-fields';
import type {
  Diagnostic,
  Element,
  Model,
  Operation,
  Relationship,
  RenderedView,
  Selection,
  View,
} from '@diadraw/wasm';

/** The title Group Selection gives a new group, which the canvas then opens for typing. */
export const NEW_GROUP = 'Group';

/**
 * What Ungroup leaves selected: the elements that were right in the selected groups of `model`, and
 * whatever else was selected.
 */
export function selectedOnceUngrouped(model: Model, selection: Selection): Selection {
  const groups = new Set(selection.groups);
  const freed = Object.values(model.elements).filter(
    (e) => e.group !== undefined && groups.has(e.group),
  );
  const { groups: _, ...others } = selection;
  return {
    ...others,
    elements: [...new Set([...selection.elements, ...freed.map((e) => e.id)])],
  };
}

/**
 * Whether a drawing shows element `id`: in a box of its own, or as a row in another (`listed`),
 * which has no box to outline or drag.
 */
export const showsElement = (
  drawing: Pick<RenderedView, 'nodes' | 'listed'>,
  id: string,
): boolean => Object.hasOwn(drawing.nodes, id) || drawing.listed.includes(id);

/** Copied shapes, with the lines between them. */
export interface Clipboard {
  elements: Element[];
  lines: Relationship[];
}

/** Copy children with their parent, and lines whose ends are both in the copy. */
export function copyShapes(model: Model, ids: readonly string[]): Clipboard {
  const elements = Object.values(model.elements)
    .filter((e) => ids.some((id) => e.id === id || e.id.startsWith(id + '.')))
    .sort((a, b) => a.id.length - b.id.length);
  const included = new Set(elements.map((e) => e.id));
  const own = ownStyles(model);
  const styled = <T extends Element | Relationship>(item: T) =>
    withOwnLook(model, item, own(item.id));
  return {
    elements: elements.map(styled),
    lines: Object.values(model.relationships)
      .filter((r) => included.has(r.source.element) && included.has(r.target.element))
      .map(styled),
  };
}

/**
 * The operations that add a copy to `view`, the ids of its outermost elements to select, and those
 * the view is to draw (Session.apply's `show`): the outermost, and what is inside them where the
 * view's `include` names what it is a copy of.
 */
export function pasteShapes(model: Model, view: View, clip: Clipboard) {
  const renamed = new Map<string, string>();
  const taken = new Set(Object.keys(model.elements));
  const lines = new Set(Object.keys(model.relationships));
  const operations: Operation[] = [];
  const selection: string[] = [];
  for (const element of clip.elements) {
    const { parent: original, group, style, shape, ...props } = element;
    const container = original && renamed.get(original);
    const parent = container ?? view.scope;
    const local = element.id.slice(element.id.lastIndexOf('.') + 1);
    const base = parent ? parent + '.' + local : local;
    let id = base;
    for (let n = 2; taken.has(id); n++) {
      id = base + '_' + n;
    }
    taken.add(id);
    renamed.set(element.id, id);
    if (!container) {
      selection.push(id);
    }
    const copy = {
      ...props,
      id,
      ...(parent && { parent }),
      ...(group && model.groups[group] && { group }),
    };
    operations.push({ type: 'addElement', element: copy });
    if (style || shape) {
      operations.push({
        type: 'addStyleRule',
        rule: { kind: id, target: 'elements', style: { ...style, ...(shape && { shape }) } },
      });
    }
  }
  for (const line of clip.lines) {
    const source = { element: renamed.get(line.source.element)! };
    const target = { element: renamed.get(line.target.element)! };
    const base = source.element + '->' + target.element;
    const { style, ...props } = line;
    let id = base;
    if (style) {
      // The style block that says the look names the line, so the copy needs a name.
      const last = (element: string) => element.slice(element.lastIndexOf('.') + 1);
      const name = last(source.element) + '_' + last(target.element);
      id = name;
      for (let n = 2; lines.has(id) || taken.has(id); n++) {
        id = name + n;
      }
    } else {
      for (let n = 2; lines.has(id); n++) {
        id = base + '#' + n;
      }
    }
    lines.add(id);
    operations.push({ type: 'addRelationship', relationship: { ...props, id, source, target } });
    if (style) {
      operations.push({ type: 'addStyleRule', rule: { kind: id, target: 'elements', style } });
    }
  }
  const shown = clip.elements
    .filter(({ id }) => selection.includes(renamed.get(id)!) || view.include.includes(id))
    .map(({ id }) => renamed.get(id)!);
  return { selection, operations, show: { view: view.id, elements: shown } };
}

/** The operation that swaps the ends of a line, along with what the line says about each. */
export function reverseLine(line: Relationship): Operation {
  const { sourceEnd, targetEnd, ...rest } = line;
  if (!sourceEnd && !targetEnd) {
    return { type: 'reconnectRelationship', id: line.id, source: line.target, target: line.source };
  }
  return {
    type: 'batch',
    operations: [
      { type: 'reconnectRelationship', id: line.id, source: line.target, target: line.source },
      {
        type: 'updateRelationship',
        relationship: {
          ...rest,
          source: line.target,
          target: line.source,
          ...(targetEnd && { sourceEnd: targetEnd }),
          ...(sourceEnd && { targetEnd: sourceEnd }),
        },
      },
    ],
  };
}

/** Bounded edit distance for nearby identifiers at an unresolved reference. */
function distance(a: string, b: string): number {
  if (Math.abs(a.length - b.length) > 2) {
    return 3;
  }
  let row = Array.from({ length: b.length + 1 }, (_, n) => n);
  for (let i = 0; i < a.length; i++) {
    const next = [i + 1];
    for (let j = 0; j < b.length; j++) {
      next.push(Math.min(next[j]! + 1, row[j + 1]! + 1, row[j]! + Number(a[i] !== b[j])));
    }
    row = next;
  }
  return row[b.length]!;
}
/**
 * The names that the word at `caret` may be meant for, when a diagnostic there reads like an
 * unknown name: up to five, the nearest first, with the word and where it is. Undefined when there
 * is no such diagnostic or no name is close enough.
 */
export function fixes(
  text: string,
  caret: number,
  diagnostics: readonly Diagnostic[],
  names: string[],
) {
  const problem = diagnostics.find(
    (d) =>
      caret >= d.from &&
      caret <= d.to &&
      /unknown|undefined|unresolved|not found|no such|not declared|does not exist/i.test(d.message),
  );
  if (!problem) {
    return;
  }
  let from = caret,
    to = caret;
  while (from > 0 && /[\w.]/.test(text[from - 1]!)) {
    from--;
  }
  while (to < text.length && /[\w.]/.test(text[to]!)) {
    to++;
  }
  const word = text.slice(from, to);
  if (!word || word.length > 100 || names.includes(word)) {
    return;
  }
  const choices = names
    .map((name) => ({ name, d: distance(word, name) }))
    .filter((x) => x.d <= Math.min(2, Math.ceil(word.length / 3)))
    .sort((a, b) => a.d - b.d)
    .slice(0, 5);
  if (choices.length) {
    return { word, from, to, choices };
  }
}
