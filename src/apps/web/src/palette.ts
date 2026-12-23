import { html, nothing } from 'lit';
import type { PropertyDeclarations } from 'lit';
import { unsafeHTML } from 'lit/directives/unsafe-html.js';
import { unsafeSVG } from 'lit/directives/unsafe-svg.js';
import type { DiaDraw, LibraryInfo, Model, PaletteItem } from '@diadraw/wasm';
import { BASIC_KINDS, iconSource, iconSvg } from './add-menu';
import { ADD_ID, ADD_SEARCH_ID, addId } from './automation-ids';
import { galleryOrder } from './gallery-order';
import { LightElement } from './lit-field';
import { icon, libraryLabel, libraryOrder, showMenu } from './menus';

/** The library an item comes from, as a `use` line names it. */
export interface PaletteLibrary {
  readonly name: string;
  readonly version: string;
}

export interface InsertDetail {
  readonly item: PaletteItem;
  readonly library: PaletteLibrary;
}

/** A Basic entry was clicked: a built-in kind (`process`). */
export interface AddDetail {
  readonly kind: string;
}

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
 * Whether a search matches an Add entry, as the native apps' Add panel matches one
 * (`add_choice_matches` in src/host/src/add_choices.cpp): the query, trimmed and in any letter case,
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

/** The gallery of the built-in kinds; no library has this name. */
const BASIC = ':basic';

/** An icon's `<svg>` from menus.ts or the core: markup this app or the core wrote. */
const markup = (svg: string) => unsafeHTML(svg);

const PLAIN_ICON = html`<span class="palette-icon palette-icon-text">□</span>`;

/**
 * `<dd-palette>`, the toolbar's Add Shape button and its pop-up: the libraries down the left
 * (Common shapes, the built-in kinds, first), and the chosen one's kinds, shapes, composites and
 * fragments, by category, on the right.
 * Clicking a Common shapes entry fires `dd-add` with its kind; clicking any other item fires
 * `dd-insert` with the item and its library.
 *
 * The pop-up opens and closes as a menu (`[data-menu]`, wired by the app with `wireMenus`), which
 * owns its `hidden`, its place and the button's `aria-expanded`; the template sets them only once.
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

  /** Opens the pop-up (Shift+A), with the keyboard in its search field. */
  open(): void {
    const button = this.querySelector<HTMLElement>('.add-shape');
    const popup = this.querySelector<HTMLElement>('.palette-popup');
    if (!button || !popup) {
      return;
    }
    if (popup.hidden) {
      showMenu(popup, button);
    }
    this.#focusSearch();
  }

  /** Puts the keyboard in the search field, its text selected, once the pop-up shows. */
  #focusSearch(): void {
    requestAnimationFrame(() => {
      const search = this.querySelector<HTMLInputElement>('.palette-search input');
      if (!search || search.closest<HTMLElement>('.palette-popup')?.hidden) {
        return;
      }
      search.focus();
      search.select();
    });
  }

  set dd(dd: DiaDraw) {
    this.#dd = dd;
    const builtins: LibraryInfo[] = dd.libraries().filter((l) => l.builtin);
    for (const l of builtins) {
      this.#libraries.set(defaultAlias(l.name), l);
    }
    const palette = dd.palette(using(builtins.map((l) => ({ ...l, alias: defaultAlias(l.name) }))));
    for (const kind of BASIC_KINDS) {
      const picture = this.#draw(iconSource(kind));
      if (picture) {
        this.#basicIcons.set(kind, picture);
      }
    }
    this.builtin = [...palette.items];
  }

  override connectedCallback(): void {
    super.connectedCallback();
    this.classList.add('palette');
  }

  protected override render() {
    return html`<button
        type="button"
        class="tool add-shape"
        id=${ADD_ID}
        data-menu="add-shape"
        aria-haspopup="dialog"
        aria-expanded="false"
        title="Add a shape: the built-in kinds and every library's kinds, shapes and fragments (⇧A)"
        @click=${this.#focusSearch}
      >
        ${markup(icon('plus'))}<span class="label">Add shape</span>${markup(icon('chevron'))}
      </button>
      <div
        class="menu palette-popup"
        data-menu-for="add-shape"
        role="dialog"
        aria-label="Kinds and shapes"
        hidden
      >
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
      </div>`;
  }

  /** A tab for each built-in library with items, after Common shapes and a rule. */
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
      'The built-in kinds: process, decision, person, system, database…',
    )}
      <hr />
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
    return html`${
      basic.length
        ? html`<section>
            <h2>Common shapes</h2>
            <div class="palette-grid">${basic.map((kind) => this.#basicItem(kind))}</div>
          </section>`
        : nothing
    }${[...groups].map(
      ([group, list]) =>
        html`<section>
          <h2>${group}</h2>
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

  #picture(item: PaletteItem) {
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
    if (basic.length === 0 && libraries.length === 0) {
      return html`<p class="palette-empty">No shapes match “${query.trim()}”.</p>`;
    }
    return html`${
      basic.length
        ? html`<section>
            <h2>Common shapes</h2>
            <div class="palette-grid">${basic.map((kind) => this.#basicItem(kind))}</div>
          </section>`
        : nothing
    }${libraries.map(
      (l) =>
        html`<section>
          <h2>${libraryLabel(l.name)}</h2>
          <div class="palette-grid">${l.items.map((i) => this.#item(i))}</div>
        </section>`,
    )}`;
  }

  #search(e: Event): void {
    this.query = (e.target as HTMLInputElement).value;
    void this.updateComplete.then(() =>
      this.querySelector('.palette-gallery')?.scrollTo({ top: 0 }),
    );
  }

  /** Enter adds the first match; the down arrow moves to the items. */
  #searchKey(e: KeyboardEvent): void {
    const first = this.querySelector<HTMLElement>('.palette-gallery .palette-item');
    if (e.key === 'Enter' && first) {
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

  #add(kind: string): void {
    this.dispatchEvent(new CustomEvent<AddDetail>('dd-add', { bubbles: true, detail: { kind } }));
  }

  #insert(item: PaletteItem): void {
    const owner = this.#libraries.get(item.alias);
    if (owner) {
      this.dispatchEvent(
        new CustomEvent<InsertDetail>('dd-insert', {
          bubbles: true,
          detail: { item, library: owner },
        }),
      );
    }
  }

  /** An element drawn by the core as the canvas draws it, cropped to its box. */
  #draw(source: string): string | undefined {
    const session = this.#dd?.createSession(source);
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

  /** A library kind without a picture of its own, drawn as the canvas draws it. */
  #kindIcon(item: PaletteItem): string | undefined {
    if (!this.#kindIcons.has(item.ref)) {
      const library = this.#libraries.get(item.alias);
      this.#kindIcons.set(
        item.ref,
        library &&
          this.#draw(
            `use "${library.name}@^${library.version.split('.')[0]}" as ${item.alias}\n${iconSource(item.ref)}`,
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
