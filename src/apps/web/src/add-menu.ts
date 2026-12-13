import type { Model } from '@diadraw/wasm';

/**
 * The libraries whose kinds the Add panel adds as the native apps' Add panel does
 * (`kAddLibraries` in src/host/src/document.cpp): into the selected table when drawn as a row, and
 * under the alias the core gives a new `use` of the library (`Session.newLibraryAlias`).
 */
export const ADD_LIBRARIES: readonly string[] = ['flowchart', 'uml', 'er', 'c4', 'gcp', 'aws'];

/** The built-in kinds the Add panel shows first, under Basic, as the native apps' Add does. */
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
  'note',
];

/** The Basic entry that adds a port to the selected element (no kind has this name). */
export const ADD_PORT = ':port';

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
  if (!box) return undefined;
  const room = 2;
  const content = view.content.replace(/<rect class="dd-background"[^>]*\/>/, '');
  return `<svg class="palette-icon" viewBox="${box.x - room} ${box.y - room} ${box.width + 2 * room} ${box.height + 2 * room}" preserveAspectRatio="xMidYMid meet" aria-hidden="true">${content}</svg>`;
}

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
  if (existing) return { view: existing.id, exists: true };
  // Views the document draws without writing them are taken too: `default`, and a scenario's
  // (named after it) when no view draws it.
  const taken = new Set(views.map((v) => v.id));
  if (taken.size === 0) taken.add('default');
  const drawn = new Set(views.map((v) => v.scenario));
  for (const s of model?.scenarios ?? []) if (!drawn.has(s.id)) taken.add(lastName(s.id));
  const base = lastName(element);
  let view = base;
  for (let n = 2; taken.has(view); n++) view = `${base}${n}`;
  return { view, exists: false };
}
