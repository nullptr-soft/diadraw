import { html, nothing } from 'lit';
import type { PropertyDeclarations } from 'lit';
import { unsafeHTML } from 'lit/directives/unsafe-html.js';
import { unsafeSVG } from 'lit/directives/unsafe-svg.js';
import type { DiaDraw, PaletteItem } from '@diadraw/wasm';
import {
  ANNOTATE_KINDS,
  ANNOTATE_LABELS,
  BASIC_KINDS,
  iconSource,
  builtInPalette,
  defaultAlias,
  drawAnnotateIcon,
  drawIcon,
  matchesQuery,
} from './shape-catalog';
import type { AnnotateKind } from './add-menu';

export { matchesQuery, using, defaultAlias } from './shape-catalog';

import { ADD_ID, ADD_SEARCH_ID, addId } from './automation-ids';
import { umlIcon } from './uml-icon';
import { galleryOrder } from './gallery-order';
import { LightElement } from './lit-field';
import { icon, libraryLabel, libraryOrder } from './menus';

/** The library an item comes from, as its `import` names it. */
export interface PaletteLibrary {
  readonly name: string;
  readonly version: string;
}

/** The library item to insert, and its library. */
export interface InsertDetail {
  readonly item: PaletteItem;
  readonly library: PaletteLibrary;
}

/** A Basic entry was clicked: a built-in kind (`process`). */
export interface AddDetail {
  readonly kind: string;
}

/** An Annotate entry was clicked: a view's note, text, box or legend. */
export interface AnnotateDetail {
  readonly kind: AnnotateKind;
}

/** The gallery of the built-in kinds; no library has this name. */
const BASIC = ':basic';

/** An icon's `<svg>` from menus.ts or the core: markup this app or the core wrote. */
const markup = (svg: string) => unsafeHTML(svg);

const PLAIN_ICON = html`<span class="palette-icon palette-icon-text">□</span>`;

/**
 * `<dd-palette>`, the toolbar's Add Shape button and its pop-up: the libraries down the left
 * (Common shapes, the built-in kinds, first), and the chosen one's kinds, shapes, composites and
 * fragments, by category, on the right.
 * Clicking a Common shapes entry fires `dd-add` with its kind, an Annotate entry (a view's note,
 * text, box or legend) `dd-annotate`; clicking any other item fires `dd-insert` with the item and
 * its library.
 */
export class ShapePalette extends LightElement {
  static override properties: PropertyDeclarations = {
    builtin: { state: true },
    gallery: { state: true },
    query: { state: true },
  };

  declare private builtin: readonly PaletteItem[];
  /** The library whose items the pop-up shows, by name. */
  declare private gallery: { library: string };
  /** What the search field holds: while it holds anything, the gallery shows every match. */
  declare private query: string;
  /** The Basic kinds' pictures, drawn by the core as the canvas draws them, by kind. */
  #basicIcons = new Map<string, string>();
  /** The Annotate entries' pictures, drawn by the core, by kind. */
  #annotateIcons = new Map<AnnotateKind, string>();
  /** Library kinds' pictures, drawn by the core when a gallery first shows them, by `ref`. */
  #kindIcons = new Map<string, string | undefined>();
  #dd: DiaDraw | undefined;
  #libraries = new Map<string, PaletteLibrary>();

  constructor() {
    super();
    this.builtin = [];
    this.gallery = { library: BASIC };
    this.query = '';
  }

  /** The toolbar button and Shift+A open the same modal above the whole workspace. */
  open(): void {
    const dialog = this.querySelector('dialog')!;
    dialog.showModal();
    const search = dialog.querySelector('input')!;
    search.focus();
    search.select();
  }

  /** Closes the palette. */
  #close(): void {
    this.querySelector('dialog')!.close();
  }

  set dd(dd: DiaDraw) {
    this.#dd = dd;
    const { libraries: builtins, items } = builtInPalette(dd);
    for (const l of builtins) {
      this.#libraries.set(defaultAlias(l.name), l);
    }
    for (const kind of BASIC_KINDS) {
      const picture = drawIcon(this.#dd, iconSource(kind));
      if (picture) {
        this.#basicIcons.set(kind, picture);
      }
    }
    for (const kind of ANNOTATE_KINDS) {
      const picture = drawAnnotateIcon(this.#dd, kind);
      if (picture) {
        this.#annotateIcons.set(kind, picture);
      }
    }
    this.builtin = [...items];
  }

  override connectedCallback(): void {
    super.connectedCallback();
    this.classList.add('palette');
  }

  /** Draws the Add shape button and the palette it opens. */
  protected override render() {
    return html`<button
        type="button"
        class="tool add-shape"
        id=${ADD_ID}
        aria-haspopup="dialog"
        title="Add a shape: the built-in kinds and every library's kinds, shapes and fragments (⇧A)"
        @click=${this.open}
      >
        ${markup(icon('plus'))}<span class="label">Add shape</span>
      </button>
      <dialog class="editor-dialog palette-popup" aria-label="Add shape" closedby="any">
        <div class="modal-head">
          <h2>Add shape</h2>
          <button type="button" class="tool" aria-label="Close" @click=${this.#close}>
            ${markup(icon('close'))}
          </button>
        </div>
        <label class="palette-search">
          ${markup(icon('search'))}
          <input
            type="search"
            id=${ADD_SEARCH_ID}
            placeholder="Search all shapes…"
            aria-label="Search all shapes"
            autocomplete="off"
            spellcheck="false"
            .value=${this.query}
            @input=${this.#search}
            @keydown=${this.#searchKey}
          />
          <kbd>Esc</kbd>
        </label>
        <div class="palette-body">
          <div
            class="palette-libraries"
            role="tablist"
            aria-label="Libraries"
            ?data-searching=${this.query.trim() !== ''}
          >
            ${this.#libraryButtons()}
          </div>
          <div class="palette-gallery" role="tabpanel">
            ${this.query.trim() ? this.#results() : this.#galleryContent()}
          </div>
        </div>
      </dialog>`;
  }

  /** A tab for each built-in library with items, after Common shapes. */
  #libraryButtons() {
    const tab = (name: string, label: string, title: string) =>
      html`<button
        type="button"
        role="tab"
        data-gallery=${name}
        aria-selected=${String(this.gallery.library === name)}
        title=${title}
        @click=${this.#openGallery}
      >
        ${label}
      </button>`;
    return html`${tab(
      BASIC,
      'Common shapes',
      "The built-in kinds, and a view's notes, text, boxes and legends",
    )}
    ${libraryOrder(this.builtin.map((i) => i.library)).map((name) => {
      const count = this.builtin.filter((i) => i.library === name).length;
      return tab(name, libraryLabel(name), `${libraryLabel(name)}: ${count} kinds and shapes`);
    })}`;
  }

  /** The gallery: the built-in kinds (Common shapes), or a library's items by category. */
  #galleryContent() {
    const shown = this.gallery;
    const items = galleryOrder(this.builtin.filter((i) => i.library === shown.library));
    const groups = new Map<string, PaletteItem[]>();
    for (const i of items) {
      groups.set(i.category, [...(groups.get(i.category) ?? []), i]);
    }
    const basic = shown.library === BASIC ? BASIC_KINDS : [];
    const annotate = shown.library === BASIC ? ANNOTATE_KINDS : [];
    return html`${
      basic.length
        ? html`<section>
            <h2>Common shapes <span>${basic.length}</span></h2>
            <div class="palette-grid">${basic.map((kind) => this.#basicItem(kind))}</div>
          </section>`
        : nothing
    }${this.#annotateSection(annotate)}${[...groups].map(
      ([group, list]) =>
        html`<section>
          <h2>${group} <span>${list.length}</span></h2>
          <div class="palette-grid">${list.map((i) => this.#item(i))}</div>
        </section>`,
    )}`;
  }

  /** A built-in kind's entry, under Common shapes. */
  #basicItem(kind: string) {
    const picture = this.#basicIcons.get(kind);
    return html`<button
      type="button"
      class="palette-item"
      title=${`${kind}\nkind ${kind}`}
      data-add=${kind}
      id=${addId(kind)}
      @click=${() => this.#add(kind)}
    >
      ${picture ? markup(picture) : PLAIN_ICON}<span>${kind}</span>
    </button>`;
  }

  /** The Annotate group: the view's own note, text, box and legend. */
  #annotateSection(kinds: readonly AnnotateKind[]) {
    return kinds.length
      ? html`<section>
          <h2>Annotate <span>${kinds.length}</span></h2>
          <div class="palette-grid">${kinds.map((kind) => this.#annotateItem(kind))}</div>
        </section>`
      : nothing;
  }

  /** An Annotate entry: a decoration of the view shown. */
  #annotateItem(kind: AnnotateKind) {
    const picture = this.#annotateIcons.get(kind);
    const { label, title } = ANNOTATE_LABELS[kind];
    return html`<button
      type="button"
      class="palette-item"
      title=${title}
      data-annotate=${kind}
      @click=${() => this.#annotate(kind)}
    >
      ${picture ? markup(picture) : PLAIN_ICON}<span>${label}</span>
    </button>`;
  }

  /** The button that inserts an item. */
  #item(item: PaletteItem) {
    const what =
      item.type === 'fragment'
        ? 'Fragment'
        : item.type === 'kind'
          ? `kind ${item.ref}`
          : `shape ${item.ref}`;
    const title = `${item.label}${item.description ? ` — ${item.description}` : ''}\n${what}`;
    return html`<button
      type="button"
      class="palette-item"
      title=${title}
      data-ref=${`${item.type}:${item.ref}`}
      id=${item.type === 'kind' ? addId(item.ref) : nothing}
      @click=${() => this.#insert(item)}
    >
      ${this.#picture(item)}<span>${item.label}</span>
    </button>`;
  }

  /**
   * The picture on an item's button: a symbol for UML's kinds, the item's own artwork, or an
   * example of it drawn. A sign stands in for one that has none.
   */
  #picture(item: PaletteItem) {
    if (item.library === 'uml' && item.type === 'kind') {
      const symbol = umlIcon(item.id);
      if (symbol) {
        return symbol;
      }
    }
    const art = item.art;
    if (!art?.body && item.type === 'kind') {
      const drawn = this.#kindIcon(item);
      if (drawn) {
        return markup(drawn);
      }
    }
    // The markup was sanitised when the library was built.
    return art?.body
      ? html`<svg
          class="palette-icon"
          viewBox=${art.viewBox ?? `0 0 ${art.width ?? 48} ${art.height ?? 48}`}
          preserveAspectRatio="xMidYMid meet"
          aria-hidden="true"
        >
          ${unsafeSVG(art.body)}
        </svg>`
      : html`<span class="palette-icon palette-icon-text"
          >${item.type === 'fragment' ? '{ }' : '□'}</span
        >`;
  }

  /** Everything the search matches: Common shapes first, then each library's, in menu order. */
  #results() {
    const query = this.query;
    const basic = BASIC_KINDS.filter((kind) =>
      matchesQuery({ label: kind, ref: kind, library: 'Common shapes', category: '' }, query),
    );
    const annotate = ANNOTATE_KINDS.filter((kind) =>
      matchesQuery(
        { label: ANNOTATE_LABELS[kind].label, ref: kind, library: 'Annotate', category: '' },
        query,
      ),
    );
    const libraries = libraryOrder(this.builtin.map((i) => i.library))
      .map((name) => ({
        name,
        items: galleryOrder(
          this.builtin.filter(
            (i) =>
              i.library === name &&
              matchesQuery({ ...i, library: `${name} ${libraryLabel(name)}` }, query),
          ),
        ),
      }))
      .filter((l) => l.items.length > 0);
    if (basic.length === 0 && annotate.length === 0 && libraries.length === 0) {
      return html`<p class="palette-empty">No shapes match “${query.trim()}”.</p>`;
    }
    return html`${
      basic.length
        ? html`<section>
            <h2>Common shapes <span>${basic.length}</span></h2>
            <div class="palette-grid">${basic.map((kind) => this.#basicItem(kind))}</div>
          </section>`
        : nothing
    }${this.#annotateSection(annotate)}${libraries.map(
      (l) =>
        html`<section>
          <h2>${libraryLabel(l.name)} <span>${l.items.length}</span></h2>
          <div class="palette-grid">${l.items.map((i) => this.#item(i))}</div>
        </section>`,
    )}`;
  }

  /** Filters the gallery by what is typed, and scrolls it to the top. */
  #search(e: Event): void {
    this.query = (e.target as HTMLInputElement).value;
    void this.updateComplete.then(() =>
      this.querySelector('.palette-gallery')?.scrollTo({ top: 0 }),
    );
  }

  /** Enter adds the first match; the down arrow moves to the items. */
  #searchKey(e: KeyboardEvent): void {
    const first = this.querySelector<HTMLElement>('.palette-gallery .palette-item');
    if (e.key === 'Escape') {
      // A search input would otherwise consume Escape to clear its text.
      e.preventDefault();
      this.#close();
    } else if (e.key === 'Enter' && first) {
      e.preventDefault();
      first.click();
    } else if (e.key === 'ArrowDown' && first) {
      e.preventDefault();
      first.focus();
    }
  }

  /** A library's tab: shows its items, from the top, leaving any search. */
  #openGallery(e: Event): void {
    this.query = '';
    this.gallery = { library: (e.currentTarget as HTMLElement).dataset.gallery! };
    void this.updateComplete.then(() => {
      this.querySelector('.palette-gallery')?.scrollTo({ top: 0 });
    });
  }

  /** Asks the app for an element of a built-in kind. */
  #add(kind: string): void {
    this.#close();
    this.dispatchEvent(new CustomEvent<AddDetail>('dd-add', { bubbles: true, detail: { kind } }));
  }

  /** Asks the app for a note, a text, a box or a legend. */
  #annotate(kind: AnnotateKind): void {
    this.#close();
    this.dispatchEvent(
      new CustomEvent<AnnotateDetail>('dd-annotate', { bubbles: true, detail: { kind } }),
    );
  }

  /** Asks the app to insert a library's item. */
  #insert(item: PaletteItem): void {
    const owner = this.#libraries.get(item.alias);
    if (owner) {
      this.#close();
      this.dispatchEvent(
        new CustomEvent<InsertDetail>('dd-insert', {
          bubbles: true,
          detail: { item, library: owner },
        }),
      );
    }
  }

  /** A library kind without a picture of its own, drawn as the canvas draws it. */
  #kindIcon(item: PaletteItem): string | undefined {
    if (!this.#kindIcons.has(item.ref)) {
      const library = this.#libraries.get(item.alias);
      this.#kindIcons.set(
        item.ref,
        library &&
          drawIcon(
            this.#dd,
            `import "${library.name}@^${library.version.split('.')[0]}" as ${item.alias}\n${iconSource(item.ref)}`,
          ),
      );
    }
    return this.#kindIcons.get(item.ref);
  }
}

customElements.define('dd-palette', ShapePalette);

declare global {
  interface HTMLElementTagNameMap {
    'dd-palette': ShapePalette;
  }
}
