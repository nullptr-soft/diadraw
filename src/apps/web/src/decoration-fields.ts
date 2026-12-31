import type { Box, Decoration, Model, Placement, View } from '@diadraw/wasm';
import { DiaDrawError } from '@diadraw/wasm';
import type { Choice } from './field-editors';
import { styleEntries, styleText } from './field-editors';
import { elementNamed, elementPath, selectorText } from './view-contents';

// What the properties of a view's note, text, box, legend or arrow show, and the decoration with
// one of them changed, which the app writes back in its place (decoration-inspector.ts, app.ts).

/** The decoration that the properties show. */
export interface ShownDecoration {
  /** Its index in the view's decorations. */
  readonly index: number;
  readonly model: Model;
  readonly view: View;
  readonly decoration: Decoration;
  /** What the canvas draws. */
  readonly drawn: {
    /** The box it is drawn in; absent while it is not drawn. */
    readonly box?: Box;
    /** What it is drawn with, for the keys its look does not set (canvas.ts drawnDecoration). */
    readonly look: Readonly<Record<string, string>>;
    /** The boxes the view draws, by the id of the element. */
    readonly nodes: Readonly<Record<string, Box>>;
  };
}

/** What the properties change of a decoration. */
export type DecorationField = 'text' | 'name' | 'place' | 'reference' | 'around' | 'style';

/** How many elements the pickers offer: a note is attached to any other in the text. */
const OFFERED = 1000;

/** Whether a record has a key of its own by this name. */
const has = (record: object, key: string): boolean => Object.hasOwn(record, key);

// ── Where it is ──────────────────────────────────────────────────────────────────────────────

const SIDES: readonly { readonly value: Placement; readonly label: string }[] = [
  { value: 'below', label: 'Below' },
  { value: 'above', label: 'Above' },
  { value: 'left-of', label: 'Left of' },
  { value: 'right-of', label: 'Right of' },
];

/** The value of the Place pop-up for a decoration at a place of its own (`at 40, -80`). */
const AT = 'at';

/**
 * What the Place pop-up offers a note, a text or a legend: where it fits, a side of an element, or
 * the place it is at.
 */
export const PLACES: readonly { readonly value: string; readonly label: string }[] = [
  { value: '', label: 'Where it fits' },
  ...SIDES,
  { value: AT, label: 'At a place of its own' },
];

/**
 * The value of the Place pop-up for a decoration: a side, a place of its own, or empty where it
 * fits.
 */
export const placeOf = (decoration: Decoration): string =>
  decoration.placement ?? (decoration.at ? AT : '');

/**
 * `decoration` without its place: what it is attached to, or its point. A note, a text and a legend
 * keep their size wherever they go; a box around elements is as large as they need.
 */
function unplaced(decoration: Decoration): Decoration {
  const {
    placement: _placement,
    reference: _reference,
    around: _around,
    at: _at,
    width,
    height,
    ...rest
  } = decoration;
  return decoration.kind === 'box' || width === undefined || height === undefined
    ? rest
    : { ...rest, width, height };
}

/** Its box as the text writes it: whole numbers, as a drag writes them. */
function pinned({ drawn: { box }, decoration }: ShownDecoration): Decoration {
  if (!box) {
    throw new DiaDrawError('The view does not draw it, so it has no place to keep');
  }
  const at = { x: Math.round(box.x), y: Math.round(box.y) };
  return decoration.kind === 'box'
    ? { ...unplaced(decoration), at, width: Math.round(box.width), height: Math.round(box.height) }
    : { ...unplaced(decoration), at };
}

/** The elements the view draws, in its order. */
const drawnElements = ({ model, drawn }: ShownDecoration): string[] =>
  Object.keys(drawn.nodes).filter((id) => has(model.elements, id));

/** The drawn element whose middle is nearest the decoration's, of two as near the smaller. */
function nearest(shown: ShownDecoration): string {
  const { box, nodes } = shown.drawn;
  const middle = (b: Box) => ({ x: b.x + b.width / 2, y: b.y + b.height / 2 });
  const from = box ? middle(box) : { x: 0, y: 0 };
  let best: { readonly id: string; readonly far: number; readonly area: number } | undefined;
  for (const id of drawnElements(shown)) {
    const b = nodes[id]!;
    const to = middle(b);
    const far = Math.hypot(to.x - from.x, to.y - from.y);
    const area = b.width * b.height;
    if (!best || far < best.far || (far === best.far && area < best.area)) {
      best = { id, far, area };
    }
  }
  if (!best) {
    throw new DiaDrawError('The view draws no element to put it beside');
  }
  return best.id;
}

/**
 * The decoration put where the Place pop-up says: beside the element it refers to already or else
 * the nearest one drawn, at the place it is drawn at, or where it fits. Throws when the view draws
 * no element to put it beside, or does not draw the decoration.
 */
function placed(shown: ShownDecoration, place: string): Decoration {
  const { decoration } = shown;
  if (place === placeOf(decoration)) {
    return decoration;
  }
  const side = SIDES.find((s) => s.value === place)?.value;
  if (side) {
    const reference = decoration.reference ?? nearest(shown);
    return { ...unplaced(decoration), placement: side, reference };
  }
  return place === AT ? pinned(shown) : unplaced(decoration);
}

/** The elements it can be put beside: those the view draws, and the one it is beside. */
export function referenceChoices(shown: ShownDecoration): Choice[] {
  const { model, view, decoration } = shown;
  const ids = drawnElements(shown).slice(0, OFFERED);
  const { reference } = decoration;
  if (reference !== undefined && !ids.includes(reference)) {
    ids.push(reference);
  }
  const paths = new Map<string, string>();
  const labels = ids.map((id) => elementPath(model, id, paths));
  // Two of one name are told apart by what the text calls them.
  const times = new Map<string, number>();
  for (const label of labels) {
    times.set(label, (times.get(label) ?? 0) + 1);
  }
  return ids.map((id, i) => ({
    value: id,
    label:
      times.get(labels[i]!)! > 1 ? `${labels[i]} (${selectorText(model, view, id)})` : labels[i]!,
    group: '',
  }));
}

// ── What a box goes around ───────────────────────────────────────────────────────────────────

/** The elements a box goes around, one a line, as the view's text calls them. */
export const aroundLines = ({ model, view, decoration }: ShownDecoration): string =>
  (decoration.around ?? []).map((id) => selectorText(model, view, id)).join('\n');

/** The elements that can be added to them. */
export function aroundSuggestions(shown: ShownDecoration): Choice[] {
  const { model, view, decoration } = shown;
  const paths = new Map<string, string>();
  return drawnElements(shown)
    .filter((id) => !decoration.around?.includes(id))
    .slice(0, OFFERED)
    .map((id) => ({
      value: selectorText(model, view, id),
      label: elementPath(model, id, paths),
      group: '',
    }));
}

/**
 * The box around the elements `lines` name. Around none it stays where it is drawn, at a place of
 * its own.
 */
function framed(shown: ShownDecoration, lines: string): Decoration {
  const { model, view, decoration, drawn } = shown;
  const listed = decoration.around ?? [];
  const known = new Map(listed.map((id) => [selectorText(model, view, id), id] as const));
  const around: string[] = [];
  for (const name of lines.split(/[\s,]+/).filter(Boolean)) {
    const id = known.get(name) ?? elementNamed(model, view, name);
    if (id === undefined || !(listed.includes(id) || has(drawn.nodes, id))) {
      throw new DiaDrawError(`"${name}" is not an element that this view draws`);
    }
    if (around.includes(id)) {
      throw new DiaDrawError(`The box goes around "${name}" already`);
    }
    around.push(id);
  }
  if (around.length === listed.length && around.every((id, i) => id === listed[i])) {
    return decoration;
  }
  return around.length ? { ...unplaced(decoration), around } : pinned(shown);
}

// ── Its text, its name and its look ──────────────────────────────────────────────────────────

/** A decoration's look as a style editor's text, and back; an empty one goes away. */
export const lookText = (decoration: Decoration): string =>
  styleText(Object.entries(decoration.style ?? {}));

/** The decoration with this look; an empty one removes its style. */
function looked(decoration: Decoration, look: string): Decoration {
  if (look === lookText(decoration)) {
    return decoration;
  }
  const { style: _style, ...rest } = decoration;
  const entries = styleEntries(look);
  return entries.length ? { ...rest, style: Object.fromEntries(entries) } : rest;
}

/** A box's label is optional, so a blank one goes away; a note or a text keeps its text. */
function worded(decoration: Decoration, text: string): Decoration {
  if (decoration.kind === 'legend' || decoration.kind === 'arrow' || text === decoration.text) {
    return decoration;
  }
  if (text.trim() !== '') {
    return { ...decoration, text };
  }
  if (decoration.kind !== 'box' || decoration.text === undefined) {
    return decoration;
  }
  const { text: _text, ...unlabelled } = decoration;
  return unlabelled;
}

/** The decoration with this name; an empty one removes it. */
function named(decoration: Decoration, name: string): Decoration {
  if (name === (decoration.name ?? '')) {
    return decoration;
  }
  const { name: _name, ...unnamed } = decoration;
  return name ? { ...unnamed, name } : unnamed;
}

/**
 * The decoration with `field` set to `value`, as its control in the properties writes it, or the
 * decoration itself when that changes nothing. Throws, with what to tell the person, for what the
 * view cannot do.
 */
export function editedDecoration(
  shown: ShownDecoration,
  field: DecorationField,
  value: string,
): Decoration {
  const { decoration } = shown;
  switch (field) {
    case 'text':
      return worded(decoration, value);
    case 'name':
      return named(decoration, value.trim());
    case 'place':
      return placed(shown, value);
    case 'reference':
      return value === decoration.reference ? decoration : { ...decoration, reference: value };
    case 'around':
      return framed(shown, value);
    case 'style':
      return looked(decoration, value);
  }
}
