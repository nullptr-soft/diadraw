import { html, nothing } from 'lit';
import type { PropertyDeclarations } from 'lit';
import { unsafeHTML } from 'lit/directives/unsafe-html.js';
import { unsafeSVG } from 'lit/directives/unsafe-svg.js';
import type { DiaDraw, LibraryInfo, Model, PaletteItem } from '@diadraw/wasm';
import { BASIC_KINDS, iconSource, iconSvg } from './add-menu';
import { addId } from './automation-ids';
import { galleryOrder } from './gallery-order';
import { LightElement } from './lit-field';
import { closeMenu, icon, libraryLabel, libraryOrder, showMenu } from './ribbon';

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

/** The gallery of the built-in kinds; no library has this name. */
const BASIC = ':basic';

/** An icon's `<svg>` from ribbon.ts or the core: markup this app or the core wrote. */
const markup = (svg: string) => unsafeHTML(svg);

const PLAIN_ICON = html`<span class="palette-icon palette-icon-text">□</span>`;

/**
 * `<dd-palette>`, the Edit tab's Add group: Basic (the built-in kinds) and a button for each
 * built-in library, each opening a gallery: the library's kinds, shapes, composites and fragments,
 * by category.
 * Clicking a Basic entry fires `dd-add` with its kind; clicking any other item fires `dd-insert`
 * with the item and its library.
 *
 * The gallery opens and closes as a ribbon menu (`showMenu`, `closeMenu`), which own its
 * `hidden`, its place and the buttons' `aria-expanded`; the template sets them only once.
 */
export class ShapePalette extends LightElement {
  static override properties: PropertyDeclarations = {
    builtin: { state: true },
    gallery: { state: true },
  };

  declare private builtin: readonly PaletteItem[];
  /** The library whose items the gallery shows, by name. */
  declare private gallery: { library: string } | undefined;
  /** The Basic kinds' pictures, drawn by the core as the canvas draws them, by kind. */
  #basicIcons = new Map<string, string>();
  /** Library kinds' pictures, drawn by the core when a gallery first shows them, by `ref`. */
  #kindIcons = new Map<string, string | undefined>();
  #dd: DiaDraw | undefined;
  #libraries = new Map<string, PaletteLibrary>();

  constructor() {
    super();
    this.builtin = [];
    this.gallery = undefined;
  }

  set dd(dd: DiaDraw) {
    this.#dd = dd;
    const builtins: LibraryInfo[] = dd.libraries().filter((l) => l.builtin);
    for (const l of builtins) this.#libraries.set(defaultAlias(l.name), l);
    const palette = dd.palette(using(builtins.map((l) => ({ ...l, alias: defaultAlias(l.name) }))));
    for (const kind of BASIC_KINDS) {
      const picture = this.#draw(iconSource(kind));
      if (picture) this.#basicIcons.set(kind, picture);
    }
    this.builtin = [...palette.items];
  }

  override connectedCallback(): void {
    super.connectedCallback();
    this.classList.add('palette');
    this.setAttribute('aria-label', 'Add');
  }

  protected override render() {
    return html`<div class="rb-group foldable">
        <button type="button" class="rb-fold" aria-expanded="false">
          ${markup(icon('shapes'))}<span>Add</span>
        </button>
        <div class="rb-items palette-libraries">${this.#libraryButtons()}</div>
        <div class="rb-label">Add</div>
      </div>
      <div class="menu palette-gallery" role="dialog" aria-label="Kinds and shapes" hidden>
        ${this.#galleryContent()}
      </div>`;
  }

  /** A big button for each built-in library with items, its first picture as its icon. */
  #libraryButtons() {
    const basic = this.#basicIcons.get(BASIC_KINDS[0]!);
    return html`<button
        type="button"
        class="rb-big"
        data-gallery=${BASIC}
        aria-haspopup="dialog"
        title="The built-in kinds: process, decision, person, system, database…"
        @click=${this.#openGallery}
      >
        ${basic ? markup(basic) : PLAIN_ICON}<span>Basic ▾</span></button
      >${libraryOrder(this.builtin.map((i) => i.library)).map((name) => {
        const items = this.builtin.filter((i) => i.library === name);
        const pictured = items.find((i) => i.art?.body) ?? items[0]!;
        return html`<button
          type="button"
          class="rb-big"
          data-gallery=${name}
          aria-haspopup="dialog"
          title=${`${libraryLabel(name)}: ${items.length} kinds and shapes`}
          @click=${this.#openGallery}
        >
          ${this.#picture(pictured)}<span>${libraryLabel(name)} ▾</span>
        </button>`;
      })}`;
  }

  /** The gallery: the built-in kinds (Basic), or a library's items by category. */
  #galleryContent() {
    const shown = this.gallery;
    if (!shown) return nothing;
    const items = galleryOrder(this.builtin.filter((i) => i.library === shown.library));
    const groups = new Map<string, PaletteItem[]>();
    for (const i of items) groups.set(i.category, [...(groups.get(i.category) ?? []), i]);
    const basic = shown.library === BASIC ? BASIC_KINDS : [];
    return html`${
      basic.length
        ? html`<section>
            <h2>Basic</h2>
            <div class="palette-grid">
              ${basic.map((kind) => {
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
              })}
            </div>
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
      if (drawn) return markup(drawn);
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

  /** A library's button: opens its gallery, or closes it when it is open. */
  #openGallery(e: Event): void {
    const library = e.currentTarget as HTMLElement;
    const name = library.dataset.gallery!;
    if (!this.#galleryElement.hidden && this.gallery?.library === name) {
      closeMenu();
      return;
    }
    // Chosen from the folded Libraries group: the gallery opens under the group's button.
    const anchor =
      library.closest('.rb-group.open')?.querySelector<HTMLElement>('.rb-fold') ?? library;
    this.gallery = { library: name };
    void this.#show(anchor);
  }

  /** Opens the gallery under `anchor` once it shows what was chosen, so it is placed by its size. */
  async #show(anchor: HTMLElement): Promise<void> {
    await this.updateComplete;
    showMenu(this.#galleryElement, anchor);
  }

  get #galleryElement(): HTMLElement {
    return this.querySelector<HTMLElement>('.palette-gallery')!;
  }

  #add(kind: string): void {
    this.dispatchEvent(new CustomEvent<AddDetail>('dd-add', { bubbles: true, detail: { kind } }));
  }

  #insert(item: PaletteItem): void {
    const owner = this.#libraries.get(item.alias);
    if (owner)
      this.dispatchEvent(
        new CustomEvent<InsertDetail>('dd-insert', {
          bubbles: true,
          detail: { item, library: owner },
        }),
      );
  }

  /** An element drawn by the core as the canvas draws it, cropped to its box. */
  #draw(source: string): string | undefined {
    const session = this.#dd?.createSession(source);
    if (!session) return undefined;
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
