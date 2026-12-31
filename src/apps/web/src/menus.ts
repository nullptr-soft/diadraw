/**
 * The web app's menus: the menu bar (File, Edit, View, Help), the toolbar's pop-ups (Add shape,
 * the view picker, Export) and their submenus (Examples, Grid size).
 *
 * Markup conventions, read by {@link wireMenus}:
 * - `[data-menu="examples"]` opens or closes `[data-menu-for="examples"]`. An opener inside an open
 *   menu opens its menu as a submenu, beside the item.
 * - Clicking a `[data-action]` inside an open menu closes it; so do Escape and a click outside.
 */

/** Icons drawn on a 20 × 20 grid with the current colour, for the menus and toolbars. */
const PATHS: Record<string, string> = {
  duplicate: 'M7 7h10v10H7zM4 13H3V3h10v1',
  pin: 'M6 3h8M7 3v5l-3 4h12l-3-4V3M10 12v6',
  rename: 'M3 17l1-5L14 2l4 4L8 16zM12 4l4 4',
  reverse: 'M3 7h14l-4-4M17 13H3l4 4',
  connect: 'M2 3h5v5H2zM13 12h5v5h-5zM7 6h3v9h3',
  undo: 'M7 5 3 9l4 4M3 9h9a5 5 0 0 1 0 10h-3',
  redo: 'm13 5 4 4-4 4m4-4H8a5 5 0 0 0 0 10h3',
  fit: 'M3 7V3h4M13 3h4v4M17 13v4h-4M7 17H3v-4M7 8h6v4H7z',
  group:
    'M3 6V3h3M9 3h2M14 3h3v3M17 9v2M17 14v3h-3M11 17H9M6 17H3v-3M3 11V9M6 6h4v3H6zM10 11h4v3h-4z',
  ungroup: 'M3 3h6v5H3zM11 12h6v5h-6zM12 8l4-4M4 16l4-4',
  connectors: 'M3 6h5v4H3zM12 10h5v4h-5zM8 8h2v4h2',
  inside: 'M3 3h14v14H3zM7 7h6v6H7z',
  grid: 'M3 3h14v14H3zM3 8h14M3 12.5h14M8 3v14M12.5 3v14',
  clear: 'M4 6h12M8 6V4h4v2M6 6l1 11h6l1-11',
  text: 'M3 3h14v14H3zM9 3v14M5 7h2M5 10h2M5 13h2',
  properties: 'M3 3h14v14H3zM11 3v14M13 7h2M13 10h2M13 13h2',
  view: 'M2 10s3-6 8-6 8 6 8 6-3 6-8 6-8-6-8-6zM10 8a2 2 0 1 0 0 4 2 2 0 0 0 0-4z',
  open: 'M3 5h5l2 2h7v9H3zM3 9h14',
  save: 'M4 3h10l3 3v11H4zM7 3v4h6V3M7 17v-5h6v5',
  share: 'M8 12a4 4 0 0 0 6 0l3-3a4 4 0 0 0-6-6l-1 1M12 8a4 4 0 0 0-6 0l-3 3a4 4 0 0 0 6 6l1-1',
  feedback: 'M3 4h14v10H8l-4 3v-3H3z',
  bug: 'M7 7h6v8a3 3 0 0 1-6 0zM8 7V5a2 2 0 0 1 4 0v2M4 9l3 1M16 9l-3 1M4 15l3-1M16 15l-3-1',
  help: 'M10 18a8 8 0 1 0 0-16 8 8 0 0 0 0 16zM7.5 7.5a2.5 2.5 0 1 1 3.5 2.3c-.6.3-1 .8-1 1.5V12M10 14.5v.5',
  about: 'M10 18a8 8 0 1 0 0-16 8 8 0 0 0 0 16zM10 9v5M10 6v.5',
  'zoom-in': 'M8.5 14a5.5 5.5 0 1 0 0-11 5.5 5.5 0 0 0 0 11zM12.5 12.5 17 17M6 8.5h5M8.5 6v5',
  'zoom-out': 'M8.5 14a5.5 5.5 0 1 0 0-11 5.5 5.5 0 0 0 0 11zM12.5 12.5 17 17M6 8.5h5',
  'zoom-fit': 'M3 7V3h4M13 3h4v4M17 13v4h-4M7 17H3v-4M7 7h6v6H7z',
  'zoom-actual': 'M3 3h14v14H3zM7 8l1.5-1v6M12 8l1.5-1v6M10.5 9v.01M10.5 12v.01',
  search: 'M8.5 14a5.5 5.5 0 1 0 0-11 5.5 5.5 0 0 0 0 11zM12.5 12.5 17 17',
  port: 'M3 5h10v10H3zM13 8h4v4h-4z',
  menu: 'M3 5h14M3 10h14M3 15h14',
  storage:
    'M3 5c0-1.1 3.1-2 7-2s7 .9 7 2-3.1 2-7 2-7-.9-7-2zM3 5v10c0 1.1 3.1 2 7 2s7-.9 7-2V5M3 10c0 1.1 3.1 2 7 2s7-.9 7-2',
  import: 'M10 3v9m-4-4 4 4 4-4M3 13v4h14v-4',
  export: 'M10 12V3M6 7l4-4 4 4M3 13v4h14v-4',
  examples: 'M4 3h9l3 3v11H4zM7 8h6M7 11h6M7 14h4',
  shapes: 'M3 11h6v6H3zM14 3l4 6h-8zM14 12a3 3 0 1 0 0 6 3 3 0 0 0 0-6z',
  more: 'M5 10h.01M10 10h.01M15 10h.01',
  plus: 'M10 4v12M4 10h12',
  present: 'M3 4h14v10H3zM10 14v3M7 17h6M8.5 7v4l3.5-2z',
  'chevron-left': 'm12 5-5 5 5 5',
  'chevron-right': 'm8 5 5 5-5 5',
  close: 'm5 5 10 10M15 5 5 15',
  minus: 'M4 10h12',
  chevron: 'm6 8 4 4 4-4',
  check: 'm4.5 10.5 3.5 3.5 7.5-8',
  // The source pane: lines of text with a typing caret.
  'source-pane': 'M3 5h14M3 9h9M3 13h6M3 17h9M15.5 11v7M14 11h3M14 18h3',
  // The properties panel: sliders.
  'properties-pane': 'M3 5h4M11 5h6M7 3v4M3 10h9M16 10h1M12 8v4M3 15h2M9 15h8M5 13v4',
  // Help's tour (a flag), its pages (help-pages.ts) and Mouse and keyboard.
  tour: 'M5 17.5V3M5 4h10.5l-2.5 3.5 2.5 3.5H5',
  concepts:
    'M7.5 14.5h5M8 17h4M10 2.5a5 5 0 0 0-3 9c.6.5 1 1.2 1 2v1h4v-1c0-.8.4-1.5 1-2a5 5 0 0 0-3-9z',
  tutorial: 'M10 18a8 8 0 1 0 0-16 8 8 0 0 0 0 16zM8 6.5v7l5.5-3.5z',
  language:
    'M7 3c-2 0-2 1.5-2 3s0 2.5-2 4c2 1.5 2 2.5 2 4s0 3 2 3M13 3c2 0 2 1.5 2 3s0 2.5 2 4c-2 1.5-2 2.5-2 4s0 3-2 3',
  guide: 'M10 5c-2-1.5-4.5-2-7-2v12c2.5 0 5 .5 7 2 2-1.5 4.5-2 7-2V3c-2.5 0-5 .5-7 2zM10 5v12',
  libraries: 'M3 11h6v6H3zM14 3l4 6h-8zM14 12a3 3 0 1 0 0 6 3 3 0 0 0 0-6z',
  keyboard: 'M2 5h16v10H2zM5 8h1M8 8h1M11 8h1M14 8h1M5 11h1M14 11h1M8 12h4',
};

/** An icon's `<svg>`, or nothing for a name without one. */
export function icon(name: string): string {
  const d = PATHS[name];
  return d
    ? `<svg class="ui-icon" viewBox="0 0 20 20" aria-hidden="true"><path d="${d}"/></svg>`
    : '';
}

/** The order of the libraries' buttons on the Add tab: the common ones first, then the rest by name. */
const LIBRARY_ORDER = ['flowchart', 'uml', 'er', 'bpmn', 'dmn', 'cmmn', 'c4', 'gcp', 'aws'];
const LIBRARY_LABELS: Record<string, string> = {
  flowchart: 'Flowchart',
  uml: 'UML',
  er: 'ER',
  bpmn: 'BPMN',
  dmn: 'DMN',
  cmmn: 'CMMN',
  c4: 'C4',
  gcp: 'Google Cloud',
  aws: 'AWS',
};

/**
 * The names of libraries, each once, in the order the Add shape palette lists them: the known ones
 * first, then the others by name.
 */
export function libraryOrder(names: Iterable<string>): string[] {
  const rank = (n: string) => {
    const i = LIBRARY_ORDER.indexOf(n);
    return i < 0 ? LIBRARY_ORDER.length : i;
  };
  return [...new Set(names)].sort((a, b) => rank(a) - rank(b) || a.localeCompare(b));
}

/** How a library's button names it: `UML`, `Flowchart`, or a capitalised last path part. */
export function libraryLabel(name: string): string {
  const known = LIBRARY_LABELS[name];
  if (known) {
    return known;
  }
  const base = name.slice(name.lastIndexOf('/') + 1);
  return base.charAt(0).toUpperCase() + base.slice(1);
}

/**
 * Where a menu `width` wide goes below an anchor whose left edge is at `left`: at the anchor,
 * moved left as far as needed to stay inside a viewport `viewport` wide, with `margin` to spare.
 */
export function menuLeft(left: number, width: number, viewport: number, margin = 8): number {
  return Math.max(margin, Math.min(left, viewport - width - margin));
}

/** The open menus, outermost first: a menu, then the submenus opened from its items. */
const openMenus: { menu: HTMLElement; anchor: HTMLElement }[] = [];

/** The innermost open menu, if any. */
export const currentMenu = (): HTMLElement | undefined => openMenus.at(-1)?.menu;

/** Closes the open menus from `depth` on (0, the default: all of them). */
function closeFrom(depth: number): void {
  for (const { menu, anchor } of openMenus.splice(depth).reverse()) {
    menu.hidden = true;
    menu.classList.remove('open');
    anchor.setAttribute('aria-expanded', 'false');
  }
}

/** Closes every open menu, submenus included. */
export function closeMenu(): void {
  closeFrom(0);
}

/**
 * Places `menu` by the box `anchor`: below it, or beside it for a submenu (`aside`), kept inside
 * the window, its right edge under the anchor's for an opener marked `data-align="end"`. A menu
 * that would run off the bottom opens above its anchor instead.
 */
function place(menu: HTMLElement, anchor: DOMRect, aside: boolean, end: boolean): void {
  const height = menu.offsetHeight;
  let top = aside ? anchor.top - 4 : anchor.bottom + 4;
  if (top + height > window.innerHeight - 8) {
    top = Math.max(8, (aside ? anchor.bottom + 4 : anchor.top - 4) - height);
  }
  const left = aside ? anchor.right + 2 : end ? anchor.right - menu.offsetWidth : anchor.left;
  menu.style.top = `${Math.round(top)}px`;
  menu.style.left = `${Math.round(menuLeft(left, menu.offsetWidth, window.innerWidth))}px`;
}

/**
 * Opens `menu` by `anchor`. An anchor that is an item of an open menu opens a submenu beside it,
 * closing only the submenus already open from that menu; any other anchor closes every menu
 * first. The anchor is measured before anything closes.
 */
export function showMenu(menu: HTMLElement, anchor: HTMLElement): void {
  const box = anchor.getBoundingClientRect();
  const aside = anchor.closest('.menu') !== null;
  const end = anchor.dataset.align === 'end';
  const parent = openMenus.findIndex((m) => m.menu.contains(anchor));
  closeFrom(parent + 1);
  openMenus.push({ menu, anchor });
  menu.hidden = false;
  menu.classList.add('open');
  anchor.setAttribute('aria-expanded', 'true');
  place(menu, box, aside, end);
}

/** Opens `menu`, or closes it (with its submenus) when it is open. */
function toggleMenu(menu: HTMLElement, anchor: HTMLElement): void {
  const at = openMenus.findIndex((m) => m.menu === menu);
  if (at >= 0) {
    closeFrom(at);
  } else {
    showMenu(menu, anchor);
  }
}

let pageWired = false;

/** Wires the menus under `root`: openers, closing on a choice, Escape or a click outside. */
export function wireMenus(root: HTMLElement): void {
  root.addEventListener('click', (e) => {
    const target = e.target as Element;
    const opener = target.closest<HTMLElement>('[data-menu]');
    if (opener && !(opener as HTMLButtonElement).disabled) {
      const menu = root.querySelector<HTMLElement>(`[data-menu-for="${opener.dataset.menu}"]`);
      if (menu) {
        toggleMenu(menu, opener);
      }
      return;
    }
    // An action chosen from a menu closes it.
    if (openMenus.length && target.closest('[data-action], [data-add], [data-ref]')) {
      closeMenu();
    }
  });
  // Moving across the menu bar with a menu open opens the menu pointed at, as desktop menus do.
  root.addEventListener('pointerover', (e) => {
    const opener = (e.target as Element).closest<HTMLElement>('.menus > [data-menu]');
    const root0 = openMenus[0];
    if (!opener || !root0 || root0.anchor === opener) {
      return;
    }
    if (!root0.anchor.closest('.menus')) {
      return;
    }
    const menu = root.querySelector<HTMLElement>(`[data-menu-for="${opener.dataset.menu}"]`);
    if (menu) {
      showMenu(menu, opener);
    }
  });
  // The page-wide listeners serve every root's menus: added once.
  if (pageWired) {
    return;
  }
  pageWired = true;
  document.addEventListener('pointerdown', (e) => {
    if (!openMenus.length) {
      return;
    }
    const target = e.target as Node;
    if (openMenus.some((m) => m.menu.contains(target) || m.anchor.contains(target))) {
      return;
    }
    closeMenu();
  });
  document.addEventListener('keydown', (e) => {
    // Escape closes the innermost menu, and puts the focus back on what opened it.
    const last = openMenus.at(-1);
    if (e.key !== 'Escape' || !last) {
      return;
    }
    e.preventDefault();
    closeFrom(openMenus.length - 1);
    last.anchor.focus();
  });
  window.addEventListener('resize', () => closeMenu());
}
