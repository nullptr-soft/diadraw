import type { DiaDraw, PaletteItem, Session } from '@diadraw/wasm';
import {
  BASIC_KINDS,
  builtInPalette,
  drawIcon,
  galleryOrder,
  iconSource,
  insertFragment,
  insertion,
  libraryLabel,
  libraryOrder,
  matchesQuery,
} from '@diadraw/web/shape-catalog';
import type { CanvasEdit } from './canvas-edit';

/** A shape the gallery offers: a basic kind, or an item of a library. */
interface Shape {
  label: string;
  ref: string;
  library: string;
  category: string;
  item?: PaletteItem;
}

const common = 'Common shapes';
const pageSize = 24;

/** Only the extension host holds the actual items and chooses the operations to apply. */
export class Shapes {
  readonly libraries: string[];
  readonly #versions = new Map<string, string>();
  readonly #choices: Shape[] = [];
  readonly #icons = new Map<number, string>();

  constructor(private readonly dd: DiaDraw) {
    const { libraries, items } = builtInPalette(dd);
    for (const { name, version } of libraries) {
      this.#versions.set(name, '^' + version.split('.')[0]);
    }
    const names = libraryOrder(items.map((i) => i.library));
    this.libraries = [common, ...names.map(libraryLabel)];
    for (const kind of BASIC_KINDS) {
      this.#choices.push({ label: kind, ref: kind, library: common, category: common });
    }
    for (const name of names) {
      for (const item of galleryOrder(items.filter((i) => i.library === name))) {
        this.#choices.push({
          label: item.label,
          ref: item.ref,
          library: libraryLabel(name),
          category: item.category,
          item,
        });
      }
    }
  }

  /** Render only the requested page, even when the library holds hundreds of SVGs. */
  page(library: string, query: string, offset: number) {
    const found: number[] = [];
    this.#choices.forEach((shape, key) => {
      const match = query.trim()
        ? matchesQuery(
            shape.item
              ? { ...shape.item, library: shape.item.library + ' ' + shape.library }
              : shape,
            query,
          )
        : shape.library === library;
      if (match) {
        found.push(key);
      }
    });
    const tiles = found.slice(offset, offset + pageSize).map((key) => {
      const shape = this.#choices[key]!;
      const { item, label, ref } = shape;
      const group = query.trim() ? shape.library : shape.category || shape.library;
      return {
        key,
        label,
        group,
        title: item?.description || ref,
        icon: this.icon(key, shape),
        fragment: item?.type === 'fragment',
      };
    });
    return { tiles, total: found.length };
  }

  /** The picture of a shape, as SVG text, kept after the first time. Empty when it has none. */
  private icon(key: number, { ref, item }: Shape): string {
    const cached = this.#icons.get(key);
    if (cached !== undefined) {
      return cached;
    }
    const art = item?.art;
    let svg: string | undefined;
    if (art?.body) {
      const box = art.viewBox ?? `0 0 ${art.width ?? 48} ${art.height ?? 48}`;
      svg = `<svg viewBox="${box}">${art.body}</svg>`;
    } else if (!item || item.type === 'kind') {
      const use = item
        ? `import "${item.library}@${this.#versions.get(item.library)}" as ${item.alias}\n`
        : '';
      svg = drawIcon(this.dd, use + iconSource(ref));
    }
    // A standalone image needs an SVG namespace, unlike the web app's inline gallery.
    const picture = svg?.replace('<svg ', '<svg xmlns="http://www.w3.org/2000/svg" ') ?? '';
    this.#icons.set(key, picture);
    return picture;
  }

  /**
   * Adds the shape with this key to the view, importing its library first if needed, and inside the
   * selected element when that takes it. When something fails, the source stays as it was.
   */
  insert(session: Session, view: string, key: number, selected?: string): CanvasEdit {
    const shape = this.#choices[key];
    if (!shape || !Number.isSafeInteger(key)) {
      throw new Error('Unknown shape');
    }
    const before = session.source;
    try {
      const { item } = shape;
      let kind = shape.ref;
      let look: string | undefined;
      let addedUse = false;
      let model = session.state().model;
      if (item) {
        const name = item.library;
        let alias = model.libraries?.find((l) => l.name === name)?.alias;
        if (!alias) {
          if (!this.#versions.has(name)) {
            throw new Error('Missing built-in library');
          }
          alias = session.newLibraryAlias(name);
          // No range: a built-in library comes with the app (`import "flowchart" as fc`).
          const use = { name, range: '*', alias };
          session.apply({ type: 'useLibrary', use });
          model = session.state().model;
          addedUse = true;
        }
        if (item.type === 'fragment') {
          const text = this.dd.expandFragment(model, alias, item.id);
          session.setSource(insertFragment(this.dd, session.source, text, view));
          const { diagnostics } = session.state();
          const error = diagnostics.find((d) => d.severity === 'error');
          if (error) {
            throw new Error(error.message);
          }
          return { update: { source: session.source, diagnostics, edits: [], minimal: false } };
        }
        const entry = insertion(item, alias);
        kind = entry.kind ?? 'component';
        look = entry.shape;
      }
      const parent =
        (selected && session.rowParent(view, kind, selected)) ?? model.views[view]?.scope;
      const { id, update } = session.create(kind, {
        view,
        ...(parent && { parent }),
        ...(look && { name: shape.label, shape: look }),
      });
      // With a new use line the create patches refer to intermediate text. Commit both
      // operations together against the original document, in one native undo step.
      return {
        update: addedUse ? { ...update, edits: [], minimal: false } : update,
        selection: { elements: [id], relationships: [] },
      };
    } catch (error) {
      if (session.source !== before) {
        session.setSource(before);
      }
      throw error;
    }
  }
}

/** One page of the gallery, and how many shapes match in all. */
export type ShapePage = ReturnType<Shapes['page']>;
