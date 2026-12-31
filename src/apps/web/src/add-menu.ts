import type { Model } from '@diadraw/wasm';

/**
 * The libraries whose kinds the Add panel adds: into the selected table when drawn as a row, and
 * under the alias the core gives a new `import` of the library (`Session.newLibraryAlias`).
 */
export const ADD_LIBRARIES: readonly string[] = ['flowchart', 'uml', 'er', 'c4', 'gcp', 'aws'];

/** The built-in kinds the Add panel shows first, under Basic. */
export const BASIC_KINDS: readonly string[] = [
  'process',
  'decision',
  'start',
  'end',
  'person',
  'system',
  'container',
  'component',
  'database',
  'queue',
];

/**
 * The Annotate group of the Add panel: a view's note, text, box and legend, which belong to the view
 * shown, not to the model.
 */
export const ANNOTATE_KINDS = ['note', 'text', 'box', 'legend'] as const;

/** What Annotate can add to a view. */
export type AnnotateKind = (typeof ANNOTATE_KINDS)[number];

/** What each Annotate entry says, under its picture and as its tooltip. */
export const ANNOTATE_LABELS: Readonly<Record<AnnotateKind, { label: string; title: string }>> = {
  note: { label: 'Note', title: 'A note beside the selected element, in this view only' },
  text: { label: 'Text', title: 'A line of text, such as a title, in this view only' },
  box: { label: 'Box', title: 'A dashed box around the selected elements, in this view only' },
  legend: { label: 'Legend', title: 'A legend of what the view draws, in this view only' },
};

/**
 * An Annotate icon's document: the decoration in a view of its own, a legend with one element to
 * list (left out of the picture, which shows the decoration alone).
 */
export const annotateSource = (kind: AnnotateKind): string =>
  kind === 'legend'
    ? `model {\n  a = process "A"\n}\nview icon {\n  include a\n  legend\n}\n`
    : `view icon {\n  ${kind} "${ANNOTATE_LABELS[kind].label}" at 0, 0${kind === 'box' ? ' size 72, 44' : ''}\n}\n`;

/**
 * An Annotate icon from its document's rendered view: the first decoration alone, cropped to its
 * box, without the page's background. Nothing when no decoration was drawn.
 */
export function annotateIconSvg(view: {
  readonly content: string;
  readonly decorations?: readonly {
    readonly box: { x: number; y: number; width: number; height: number };
  }[];
}): string | undefined {
  const box = view.decorations?.[0]?.box;
  if (!box) {
    return undefined;
  }
  const room = 2;
  const content = view.content.replace(/<rect class="dd-background"[^>]*\/>/, '');
  return `<svg class="palette-icon" viewBox="${box.x - room} ${box.y - room} ${box.width + 2 * room} ${box.height + 2 * room}" preserveAspectRatio="xMidYMid meet" aria-hidden="true">${content}</svg>`;
}

/** The id of the one element an Add icon's document declares. */
const ICON_ELEMENT = 'icon';

/** An Add icon's document: one unnamed element of a built-in kind. */
export const iconSource = (kind: string): string => `model {\n  ${ICON_ELEMENT} = ${kind} ""\n}\n`;

/**
 * An Add icon from its document's rendered view: the element alone, cropped to its box with room
 * for the outline's stroke, without the page's background (`dd-background`). Nothing when the
 * element was not drawn.
 */
export function iconSvg(view: {
  readonly content: string;
  readonly nodes: Readonly<Record<string, { x: number; y: number; width: number; height: number }>>;
}): string | undefined {
  const box = view.nodes[ICON_ELEMENT];
  if (!box) {
    return undefined;
  }
  const room = 2;
  const content = view.content.replace(/<rect class="dd-background"[^>]*\/>/, '');
  return `<svg class="palette-icon" viewBox="${box.x - room} ${box.y - room} ${box.width + 2 * room} ${box.height + 2 * room}" preserveAspectRatio="xMidYMid meet" aria-hidden="true">${content}</svg>`;
}

/** The last part of an element's full id. */
const lastName = (id: string) => id.slice(id.lastIndexOf('.') + 1);

/**
 * Open Inside: the view that shows what `element` holds, an existing `view … of` it, or the name
 * of a new one (`post`, or `post2`, `post3`… when that view exists).
 */
export function insideView(
  model: Model | undefined,
  element: string,
): { view: string; exists: boolean } {
  const views = Object.values(model?.views ?? {});
  const existing = views.find((v) => v.scope === element);
  if (existing) {
    return { view: existing.id, exists: true };
  }
  // Views the document draws without writing them are taken too: `default`, and a scenario's
  // (named after it) when no view draws it.
  const taken = new Set(views.map((v) => v.id));
  if (taken.size === 0) {
    taken.add('default');
  }
  const drawn = new Set(views.map((v) => v.scenario));
  for (const s of model?.scenarios ?? []) {
    if (!drawn.has(s.id)) {
      taken.add(lastName(s.id));
    }
  }
  const base = lastName(element);
  let view = base;
  for (let n = 2; taken.has(view); n++) {
    view = `${base}${n}`;
  }
  return { view, exists: false };
}
