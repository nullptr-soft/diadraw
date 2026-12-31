import type { DiaDraw, Model } from '@diadraw/wasm';
import { annotateIconSvg, annotateSource, iconSvg } from './add-menu';
import type { AnnotateKind } from './add-menu';

export {
  ANNOTATE_KINDS,
  ANNOTATE_LABELS,
  annotateIconSvg,
  annotateSource,
  BASIC_KINDS,
  iconSource,
} from './add-menu';
export { galleryOrder } from './gallery-order';
export { libraryLabel, libraryOrder } from './menus';
export { insertion, insertFragment } from './library-insert';

/** The default alias of a library, as the core derives it. */
export function defaultAlias(name: string): string {
  const base = name.split('/').pop() ?? name;
  return base.replace(/[^A-Za-z0-9_]+/g, '_').replace(/^(\d)/, '_$1') || 'lib';
}

/** A model that uses the given libraries, for asking the core for their palette. */
export const using = (
  libraries: readonly { name: string; version: string; alias: string }[],
): Model =>
  ({
    elements: {},
    relationships: {},
    groups: {},
    views: {},
    libraries: libraries.map((l) => ({
      name: l.name,
      range: `^${l.version.split('.')[0]}`,
      alias: l.alias,
    })),
  }) as unknown as Model;

/**
 * Whether a search matches an Add entry: the query, trimmed and in any letter case,
 * is part of its label, its kind (`flowchart:terminal`), its library's name or its category; or of
 * one of its keywords. An empty query matches everything.
 */
export function matchesQuery(
  entry: {
    readonly label: string;
    readonly ref: string;
    readonly library: string;
    readonly category: string;
    readonly keywords?: readonly string[];
  },
  query: string,
): boolean {
  const q = query.trim().toLowerCase();
  if (!q) {
    return true;
  }
  const holds = (text: string) => text.toLowerCase().includes(q);
  return (
    holds(entry.label) ||
    holds(entry.ref) ||
    holds(entry.library) ||
    holds(entry.category) ||
    (entry.keywords ?? []).some(holds)
  );
}

/** The built-in libraries, and the kinds, shapes and fragments of all of them. */
export function builtInPalette(dd: DiaDraw) {
  const libraries = dd.libraries().filter((l) => l.builtin);
  const model = using(libraries.map((l) => ({ ...l, alias: defaultAlias(l.name) })));
  return { libraries, items: dd.palette(model).items };
}

/** An element drawn by the core as the canvas draws it, cropped to its box. */
export function drawIcon(dd: DiaDraw | undefined, source: string): string | undefined {
  const session = dd?.createSession(source);
  if (!session) {
    return undefined;
  }
  try {
    const view = session.state().views[0];
    return view && iconSvg(session.render(view.id));
  } catch {
    // A kind that does not lay out keeps a plain square.
    return undefined;
  } finally {
    session.dispose();
  }
}

/** A note, text, box or legend drawn by the core as the canvas draws it, cropped to its box. */
export function drawAnnotateIcon(dd: DiaDraw | undefined, kind: AnnotateKind): string | undefined {
  const session = dd?.createSession(annotateSource(kind));
  if (!session) {
    return undefined;
  }
  try {
    return annotateIconSvg(session.render('icon'));
  } catch {
    return undefined;
  } finally {
    session.dispose();
  }
}
