/**
 * The web app's ribbon: tabs (File, Edit, View, Help) over a band of labelled groups, as in
 * Office. On narrow windows each group folds into one button that opens it as a menu, and on
 * phones the tabs fold into one too.
 *
 * Markup conventions, read by {@link wireRibbon}:
 * - `[data-tab="edit"]` switches to `[data-panel="edit"]`.
 * - `[data-menu="examples"]` opens or closes `[data-menu-for="examples"]` below itself.
 * - `.rb-fold` in a `.rb-group` opens or closes that group's items as a menu.
 * Clicking a `[data-action]` inside an open menu closes it; so do Escape and a click outside.
 */

/** Icons drawn on a 20 × 20 grid with the current colour, for the ribbon's buttons. */
const PATHS: Record<string, string> = {
  undo: 'M7 5 3 9l4 4M3 9h9a5 5 0 0 1 0 10h-3',
  redo: 'm13 5 4 4-4 4m4-4H8a5 5 0 0 0 0 10h3',
  fit: 'M3 7V3h4M13 3h4v4M17 13v4h-4M7 17H3v-4M7 8h6v4H7z',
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
  // Help's pages (help-pages.ts) and Mouse and keyboard.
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
    ? `<svg class="rb-icon" viewBox="0 0 20 20" aria-hidden="true"><path d="${d}"/></svg>`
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
  if (known) return known;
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

let openMenu: { menu: HTMLElement; anchor: HTMLElement } | undefined;

/** Closes the open menu or folded group, if any. */
export function closeMenu(): void {
  if (!openMenu) return;
  const { menu, anchor } = openMenu;
  openMenu = undefined;
  // The tabs' own row is a menu only on phones; it is never hidden.
  if (menu.classList.contains('menu')) menu.hidden = true;
  menu.classList.remove('open');
  menu.closest('.rb-group')?.classList.remove('open');
  anchor.setAttribute('aria-expanded', 'false');
}

/** Places `menu` below the box `below`, kept inside the window. */
function place(menu: HTMLElement, below: DOMRect): void {
  menu.style.top = `${Math.round(below.bottom + 2)}px`;
  menu.style.left = `${Math.round(menuLeft(below.left, menu.offsetWidth, window.innerWidth))}px`;
}

/**
 * Opens `menu` below `anchor`, closing any other. The anchor is measured first: closing the other
 * menu can hide it (File chosen from the tabs' menu on a phone), and the new one then opens where
 * the anchor was.
 */
export function showMenu(menu: HTMLElement, anchor: HTMLElement): void {
  const box = anchor.getBoundingClientRect();
  if (openMenu?.menu !== menu) closeMenu();
  openMenu = { menu, anchor };
  menu.hidden = false;
  menu.classList.add('open');
  anchor.setAttribute('aria-expanded', 'true');
  place(menu, box);
}

const toggleMenu = (menu: HTMLElement, anchor: HTMLElement) =>
  openMenu?.menu === menu ? closeMenu() : showMenu(menu, anchor);

/** Shows the tab `name`'s band and marks its tab selected. */
export function selectTab(root: HTMLElement, name: string): void {
  for (const tab of root.querySelectorAll<HTMLElement>('[data-tab]'))
    tab.setAttribute('aria-selected', String(tab.dataset.tab === name));
  for (const panel of root.querySelectorAll<HTMLElement>('[data-panel]'))
    panel.hidden = panel.dataset.panel !== name;
  const current = root.querySelector('.current-tab');
  const label = root.querySelector<HTMLElement>(`[data-tab="${name}"]`)?.textContent;
  if (current && label) current.textContent = label;
}

/** Wires the ribbon's tabs, menus and folded groups. Actions are the app's to handle. */
export function wireRibbon(root: HTMLElement): void {
  root.addEventListener('click', (e) => {
    const target = e.target as Element;
    const tab = target.closest<HTMLElement>('[data-tab]');
    if (tab) {
      closeMenu();
      selectTab(root, tab.dataset.tab!);
      return;
    }
    const opener = target.closest<HTMLElement>('[data-menu]');
    if (opener) {
      const menu = root.querySelector<HTMLElement>(`[data-menu-for="${opener.dataset.menu}"]`);
      if (menu) toggleMenu(menu, opener);
      return;
    }
    const fold = target.closest<HTMLElement>('.rb-fold');
    if (fold) {
      const group = fold.closest('.rb-group');
      const items = group?.querySelector<HTMLElement>('.rb-items');
      if (!items) return;
      const opening = openMenu?.menu !== items;
      closeMenu();
      if (opening) {
        group!.classList.add('open');
        openMenu = { menu: items, anchor: fold };
        fold.setAttribute('aria-expanded', 'true');
        place(items, fold.getBoundingClientRect());
      }
      return;
    }
    // An action chosen from a menu or a folded group closes it.
    if (openMenu && target.closest('[data-action], [data-add], [data-ref]')) closeMenu();
  });
  // A change in a folded group's list (a view, a grid size) is a choice made: close it.
  root.addEventListener('change', (e) => {
    if (openMenu && (e.target as Element).closest('.rb-group.open')) closeMenu();
  });
  document.addEventListener('pointerdown', (e) => {
    if (!openMenu) return;
    const target = e.target as Node;
    if (openMenu.menu.contains(target) || openMenu.anchor.contains(target)) return;
    closeMenu();
  });
  document.addEventListener('keydown', (e) => {
    if (e.key !== 'Escape' || !openMenu) return;
    const { anchor } = openMenu;
    closeMenu();
    anchor.focus();
  });
  window.addEventListener('resize', () => closeMenu());
}
