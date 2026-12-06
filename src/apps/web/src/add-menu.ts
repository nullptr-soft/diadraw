import type { Model, PaletteItem } from '@diadraw/wasm';

/**
 * The libraries whose kinds the toolbar's Add offers beside the built-in kinds, as the native apps'
 * Add offers them (`kAddLibraries` in src/host/src/document.cpp). A new `use` of one gets the
 * alias the core gives it (`Session.newLibraryAlias`).
 */
export const ADD_LIBRARIES: readonly { name: string; group: string }[] = [
  { name: 'flowchart', group: 'Flowchart' },
  { name: 'uml', group: 'UML' },
  { name: 'er', group: 'ER' },
];

/** One section of Add: an `<optgroup>` with its entries. */
export interface AddSection {
  readonly label: string;
  readonly entries: readonly { value: string; label: string }[];
}

/**
 * The library sections of Add, from the built-in palette: one per library and category
 * (`Flowchart · Operations`), each entry's value `library:kind` (`flowchart:loop`).
 */
export function addSections(palette: readonly PaletteItem[]): AddSection[] {
  const sections = new Map<string, { value: string; label: string }[]>();
  for (const library of ADD_LIBRARIES)
    for (const item of palette)
      if (item.type === 'kind' && item.library === library.name) {
        const label = `${library.group} · ${item.category}`;
        sections.set(label, [
          ...(sections.get(label) ?? []),
          { value: `${library.name}:${item.id}`, label: item.label },
        ]);
      }
  return [...sections].map(([label, entries]) => ({ label, entries }));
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
