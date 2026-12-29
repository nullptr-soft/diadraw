// The app's command bars: the menu bar with its menus, and presentation mode's bar. Each is a
// template of the state it shows; the commands are `data-action` buttons that `<dd-app>` runs.

import { html, nothing } from 'lit';
import { unsafeHTML } from 'lit/directives/unsafe-html.js';
import { actionId, STATUS_ID, tabId } from './automation-ids';
import logo from './diadraw.svg';
import { GRID_SIZES } from './grid-settings';
import type { HelpPageId } from './help-pages';
import { HELP_PAGES, helpPage } from './help-pages';
import { icon } from './menus';
import { MAX_ZOOM, MIN_ZOOM, zoomLabel } from './zoom';
import { recentLabel } from './recent';

/** An icon's `<svg>`, from menus.ts. */
export const i = (name: string) => unsafeHTML(icon(name));

/** A menu bar's button, opening the menu `name`. */
export const menuButton = (name: string, label: string) =>
  html`<button
    type="button"
    data-menu=${name}
    id=${tabId(name)}
    aria-haspopup="menu"
    aria-expanded="false"
  >
    ${label}
  </button>`;

interface ItemOptions {
  /** The automation id's key (`action.<id>`), for the one control a command has an id on. */
  readonly id?: string | undefined;
  readonly value?: string;
  /** The shortcut shown at the right. */
  readonly key?: string | undefined;
  readonly title?: string | undefined;
  readonly disabled?: boolean;
  readonly icon?: string | undefined;
  /** A command that removes something, in the error colour. */
  readonly danger?: boolean;
}

/** A menu's command: `data-action` and its `data-value`, run by the app's actions. */
export const item = (action: string, label: string, o: ItemOptions = {}) =>
  html`<button
    type="button"
    role="menuitem"
    class=${o.danger ? 'danger' : ''}
    data-action=${action}
    data-value=${o.value ?? nothing}
    id=${o.id ? actionId(o.id) : nothing}
    title=${o.title ?? nothing}
    ?disabled=${o.disabled ?? false}
  >
    <span class="check">${o.icon ? i(o.icon) : nothing}</span
    ><span class="text">${label}</span>${o.key ? html`<kbd class="key">${o.key}</kbd>` : nothing}
  </button>`;

/** A menu's on-off command, ticked while on. */
export const check = (action: string, label: string, on: boolean, key: string, disabled = false) =>
  html`<button
    type="button"
    role="menuitemcheckbox"
    ?disabled=${disabled}
    data-action=${action}
    id=${action === 'zoom-fit' ? nothing : actionId(action)}
    aria-checked=${String(on)}
  >
    <span class="check">${on ? i('check') : nothing}</span><span class="text">${label}</span
    ><kbd class="key">${key}</kbd>
  </button>`;

/** One of a menu's choices (a view, a grid size), ticked when it is the current one. */
export const radio = (action: string, value: string, label: string, on: boolean) =>
  html`<button
    type="button"
    role="menuitemradio"
    data-action=${action}
    data-value=${value}
    aria-checked=${String(on)}
  >
    <span class="check">${on ? i('check') : nothing}</span><span class="text">${label}</span>
  </button>`;

/** A menu's item that opens the submenu `name` beside it. */
export const submenuItem = (name: string, label: string, current = '') =>
  html`<button
    type="button"
    role="menuitem"
    data-menu=${name}
    title=${current || nothing}
    aria-haspopup="menu"
    aria-expanded="false"
  >
    <span class="check"></span><span class="text">${label}</span>
    <span class="key submenu-value">${current}</span>${i('chevron-right')}
  </button>`;

export const modes = ['Source', 'Split', 'Canvas'] as const;
export const themes = ['Dark', 'Light', 'System'] as const;

export type Workspace = (typeof modes)[number];
export type Theme = (typeof themes)[number];

export interface MenuBarState {
  version: string;
  fileLabel: string;
  fileTitle: string;
  dirty: boolean;
  status: string;
  selection: { elements: number; relationships: number };
  grid: { show: boolean; size: number };
  zoom: number;
  autoFit?: boolean;
  panes: { properties: boolean };
  views: readonly string[];
  /** In the desktop app, the recent files' paths for File › Open recent; the web app has none. */
  recent?: readonly string[];
  current: string;
  mode: Workspace;
  theme: Theme;
  pinned: boolean;
  history: { undo: boolean; redo: boolean };
  source: boolean;
  fix: boolean;
  interfaceLine?: boolean;
  /** The one selected element can't contain others and has no view of it, so there is nothing to open. */
  holdsNothing?: boolean;
  paste: boolean;
  keys: Record<string, string>;
}

export const tool = (action: string, label: string, name: string, on?: boolean, disabled = false) =>
  html`<button
    type="button"
    class="tool icon-only"
    data-action=${action}
    title=${label}
    aria-label=${label}
    ?disabled=${disabled}
    aria-pressed=${on === undefined ? nothing : String(on)}
  >
    ${i(name)}
  </button>`;

/** One entry of a menu, as data: the page draws it as a button, the desktop app as a native item. */
export type MenuEntry =
  | {
      readonly kind: 'item';
      readonly action: string;
      readonly label: string;
      readonly options?: ItemOptions;
    }
  | {
      readonly kind: 'check';
      readonly action: string;
      readonly label: string;
      readonly on: boolean;
      readonly key: string;
      readonly disabled?: boolean;
    }
  | {
      readonly kind: 'radio';
      readonly action: string;
      readonly value: string;
      readonly label: string;
      readonly on: boolean;
    }
  | {
      readonly kind: 'submenu';
      readonly name: string;
      readonly label: string;
      readonly current: string;
    }
  | { readonly kind: 'separator' };

/** A menu: its name (`file`, or a submenu's, `grid-size`), its title and its entries. */
export interface MenuModel {
  readonly name: string;
  readonly title: string;
  readonly entries: readonly MenuEntry[];
}

const SEPARATOR: MenuEntry = { kind: 'separator' };

const itemEntry = (action: string, label: string, options: ItemOptions = {}): MenuEntry => ({
  kind: 'item',
  action,
  label,
  options,
});

const radioEntry = (action: string, value: string, label: string, on: boolean): MenuEntry => ({
  kind: 'radio',
  action,
  value,
  label,
  on,
});

const submenuEntry = (name: string, label: string, current = ''): MenuEntry => ({
  kind: 'submenu',
  name,
  label,
  current,
});

const helpEntry = (id: HelpPageId): MenuEntry => {
  const page = helpPage(id);
  return itemEntry('help-page', page.label, {
    id: `help-${id}`,
    value: id,
    title: `${page.about} (opens the DiaDraw website)`,
    icon: id,
  });
};

const viewActionEntries = (views: readonly string[], current: string): MenuEntry[] => [
  itemEntry('view-action', 'New view…', { value: 'new', icon: 'plus' }),
  itemEntry('view-action', 'New sequence diagram…', { value: 'scenario' }),
  SEPARATOR,
  itemEntry('view-action', `Rename “${current}”…`, { value: 'rename', disabled: !current }),
  itemEntry('view-action', `Remove “${current}”`, {
    value: 'remove',
    disabled: views.length < 2,
    danger: true,
  }),
];

/** Draws a menu's entries as the page's buttons. */
export const menuEntries = (entries: readonly MenuEntry[]) =>
  entries.map((e) => {
    switch (e.kind) {
      case 'item':
        return item(e.action, e.label, e.options);
      case 'check':
        return check(e.action, e.label, e.on, e.key, e.disabled);
      case 'radio':
        return radio(e.action, e.value, e.label, e.on);
      case 'submenu':
        return submenuItem(e.name, e.label, e.current);
      default:
        return html`<hr />`;
    }
  });

export const viewActions = (views: readonly string[], current: string) =>
  menuEntries(viewActionEntries(views, current));

/** The menu bar's menus. */
export const MENU_TITLES = ['File', 'Edit', 'View', 'Diagram', 'Help'] as const;
const tabs = MENU_TITLES;
const toolbarIds = ['present', 'share', 'zoom-in', 'zoom-out', 'zoom-fit', 'zoom-actual'];

/**
 * The menu bar's menus and their submenus, as data, for the state `s`: the page draws them
 * (`menuBar`), and the desktop app builds its native menu bar from the same list.
 */
export function menuModel(s: MenuBarState): MenuModel[] {
  const shape = s.selection.elements === 1 && !s.selection.relationships;
  const line = s.selection.relationships === 1 && !s.selection.elements;
  const nodes = !!s.selection.elements;
  const canvas = s.mode !== 'Source';
  const cmd = (action: string, label: string, disabled = false, icon?: string): MenuEntry =>
    itemEntry(action, label, {
      key: s.keys[action],
      disabled,
      icon,
      id: toolbarIds.includes(action) ? undefined : action,
    });
  const checkEntry = (
    action: string,
    label: string,
    on: boolean,
    key: string,
    disabled = false,
  ): MenuEntry => ({ kind: 'check', action, label, on, key, disabled });
  return [
    {
      name: 'file',
      title: 'File',
      entries: [
        cmd('new', 'New', false, 'plus'),
        cmd('open', 'Open…', false, 'open'),
        ...(s.recent ? [submenuEntry('open-recent', 'Open recent')] : []),
        cmd('examples', 'Examples…', false, 'examples'),
        SEPARATOR,
        cmd('save', 'Save', false, 'save'),
        cmd('save-as', 'Save as…'),
        SEPARATOR,
        cmd('import', 'Import…', false, 'import'),
        itemEntry('export', 'Export…', { icon: 'export' }),
        SEPARATOR,
        cmd('share', 'Share link', false, 'share'),
      ],
    },
    {
      name: 'edit',
      title: 'Edit',
      entries: [
        cmd('undo', 'Undo', !s.history.undo, 'undo'),
        cmd('redo', 'Redo', !s.history.redo, 'redo'),
        SEPARATOR,
        cmd('cut', 'Cut', !s.source && !nodes),
        cmd('copy', 'Copy', !s.source && !nodes),
        cmd('paste', 'Paste', !s.source && !s.paste),
        cmd('duplicate', 'Duplicate', !s.source && !nodes),
        cmd('delete', 'Delete', !s.source && !nodes && !line),
        cmd('remove-from-view', 'Remove from this view', !nodes),
        SEPARATOR,
        cmd('select-all', 'Select all'),
        SEPARATOR,
        cmd('rename', 'Rename', !shape && !s.source),
        cmd('edit-label', 'Edit label', !shape && !line),
        SEPARATOR,
        cmd('format', 'Format source', s.mode === 'Canvas'),
        cmd('complete', 'Show completions', !s.source),
        cmd('check', 'Check notation'),
        cmd('quick-fix', 'Quick fix…', !s.fix),
      ],
    },
    {
      name: 'view',
      title: 'View',
      entries: [
        submenuEntry('workspace', 'Workspace', s.mode),
        checkEntry(
          'properties-panel',
          'Properties',
          s.panes.properties,
          s.keys['properties-panel'] ?? '',
        ),
        checkEntry(
          'pin',
          'Pin Properties',
          s.panes.properties && s.pinned,
          '',
          !s.panes.properties,
        ),
        SEPARATOR,
        cmd('zoom-in', 'Zoom in', !canvas || s.zoom >= MAX_ZOOM, 'plus'),
        cmd('zoom-out', 'Zoom out', !canvas || s.zoom <= MIN_ZOOM, 'minus'),
        cmd('zoom-actual', 'Actual size', !canvas),
        canvas
          ? checkEntry('zoom-fit', 'Fit view', !!s.autoFit, s.keys['zoom-fit'] ?? '')
          : cmd('zoom-fit', 'Fit view', true),
        SEPARATOR,
        submenuEntry('theme', 'Theme', s.theme),
        cmd('appearance', 'Appearance…'),
        SEPARATOR,
        checkEntry('grid', 'Show grid', s.grid.show, s.keys.grid ?? ''),
        submenuEntry('grid-size', 'Grid spacing', `${s.grid.size} px`),
        SEPARATOR,
        cmd('present', 'Present', false, 'present'),
      ],
    },
    {
      name: 'diagram',
      title: 'Diagram',
      entries: [
        cmd('add-shape', 'Add shape…', false, 'plus'),
        cmd('add-port', 'Add port', !shape),
        cmd('add-provided-interface', 'Add provided interface', !shape),
        cmd('add-required-interface', 'Add required interface', !shape),
        SEPARATOR,
        cmd('connect', 'Connect', !shape),
        cmd('draw-connectors', 'Draw connectors…', !line),
        cmd('reverse', 'Reverse connection', !line),
        cmd('style', 'Connection style', !line),
        cmd('switch-interface', 'Switch interface', !s.interfaceLine),
        SEPARATOR,
        cmd('fit', 'Size to fit', !nodes),
        cmd('open-inside', 'Open inside', !shape || !!s.holdsNothing),
        SEPARATOR,
        submenuEntry('diagram-views', 'Views', s.current),
        SEPARATOR,
        cmd('rename-diagram', 'Rename diagram…'),
        cmd('diagram-properties', 'Properties'),
        itemEntry('clear-canvas', 'Clear canvas…', { id: 'clear-canvas', danger: true }),
      ],
    },
    {
      name: 'help',
      title: 'Help',
      entries: [
        ...HELP_PAGES.map((page) => helpEntry(page.id)),
        cmd('help', 'Mouse and keyboard', false, 'keyboard'),
        SEPARATOR,
        cmd('report-bug', 'Report a bug…'),
        cmd('send-feedback', 'Give feedback…'),
        SEPARATOR,
        cmd('about', 'About DiaDraw'),
      ],
    },
    ...(s.recent
      ? [
          {
            name: 'open-recent',
            title: 'Open recent',
            entries: s.recent.length
              ? [
                  ...s.recent.map((path) =>
                    itemEntry('open-recent', recentLabel(path), { value: path, title: path }),
                  ),
                  SEPARATOR,
                  itemEntry('clear-recent', 'Clear menu'),
                ]
              : [itemEntry('open-recent', 'No recent files', { disabled: true })],
          },
        ]
      : []),
    {
      name: 'workspace',
      title: 'Workspace',
      entries: modes.map((m) => radioEntry('workspace', m, m, s.mode === m)),
    },
    {
      name: 'grid-size',
      title: 'Grid spacing',
      entries: [...new Set([...GRID_SIZES, s.grid.size])].map((size) =>
        radioEntry('grid-size', String(size), `${size} px`, size === s.grid.size),
      ),
    },
    {
      name: 'theme',
      title: 'Theme',
      entries: themes.map((m) => radioEntry('theme', m, m, s.theme === m)),
    },
    {
      name: 'diagram-views',
      title: 'Views',
      entries: [
        ...s.views.map((v) => radioEntry('view', v, v, s.current === v)),
        SEPARATOR,
        ...viewActionEntries(s.views, s.current),
      ],
    },
  ];
}

const menu = (name: string, body: unknown) =>
  html`<div role="menu" class="menu" data-menu-for=${name} aria-label=${name} hidden>${body}</div>`;
export const menuBar = (s: MenuBarState) => {
  return html`<header class="menubar">
    <button
      class="tool compact-menu"
      type="button"
      data-menu="main"
      aria-label="Main menu"
      aria-haspopup="menu"
      aria-expanded="false"
    >
      ${i('menu')}
    </button>
    <h1><img src=${logo} alt="" />DiaDraw<small class="app-version">${s.version}</small></h1>
    <nav class="menus" aria-label="Menu">
      ${tabs.map((label) => menuButton(label.toLowerCase(), label))}
    </nav>
    <label class="diagram-name" title=${s.fileTitle}>
      <input
        aria-label="Diagram title"
        .value=${s.fileLabel}
        @keydown=${(e: KeyboardEvent) => {
          const input = e.target as HTMLInputElement;
          if (e.key === 'Escape') {
            input.value = s.fileLabel;
          }
          if (e.key === 'Enter' || e.key === 'Escape') {
            input.blur();
          }
        }}
      />
      ${s.dirty ? html`<span title="Unsaved changes" aria-label="Unsaved changes">*</span>` : nothing}</label
    >
    <div class="workspace" role="group" aria-label="Workspace">
      ${modes.map((m) => html`<button data-action="workspace" data-value=${m} aria-pressed=${String(s.mode === m)}>${m}</button>`)}
    </div>
    <span class="quick"
      >${['present', 'share', 'export'].map((action, n) => html`<button type="button" class="tool icon-only" data-action=${action} id=${actionId(action)} aria-label=${['Present', 'Share link', 'Export'][n]} title=${['Present', 'Share link', 'Export'][n]}>${i(action)}</button>`)}</span
    >
    <span class="status" role="status" id=${STATUS_ID}>${s.status}</span>
    ${menu(
      'main',
      tabs.map((label) => submenuItem(label.toLowerCase(), label)),
    )}
    ${menuModel(s).map((m) => menu(m.name, menuEntries(m.entries)))}
  </header>`;
};

/**
 * Presentation mode's bar: the view, steps through the views, the zoom (its level fits the view
 * again; pressed while fitted), and the way out.
 */
export const presentationBar = (
  views: readonly string[],
  view: string | undefined,
  zoom = 1,
  fitted = true,
) => {
  const at = views.indexOf(view ?? '');
  return html`<div class="presentation-bar" role="toolbar" aria-label="Presentation">
    <button
      type="button"
      data-action="present-step"
      data-value="-1"
      title="Previous view (←)"
      aria-label="Previous view"
      ?disabled=${views.length < 2}
    >
      ${i('chevron-left')}
    </button>
    <span class="presentation-view"
      >${view ?? ''}${views.length > 1 ? html` <small>${at + 1} / ${views.length}</small>` : nothing}</span
    >
    <button
      type="button"
      data-action="present-step"
      data-value="1"
      title="Next view (→)"
      aria-label="Next view"
      ?disabled=${views.length < 2}
    >
      ${i('chevron-right')}
    </button>
    <span class="presentation-zoom" role="group" aria-label="Zoom">
      <button
        type="button"
        data-action="present-zoom"
        data-value="out"
        title="Zoom out (-)"
        aria-label="Zoom out"
        ?disabled=${zoom <= MIN_ZOOM}
      >
        ${i('minus')}
      </button>
      <button
        type="button"
        class="zoom-level"
        data-action="present-zoom"
        data-value="fit"
        title="Fit to screen (0)"
        aria-label=${`Zoom ${zoomLabel(zoom)}, fit to screen`}
        aria-pressed=${String(fitted)}
      >
        ${zoomLabel(zoom)}
      </button>
      <button
        type="button"
        data-action="present-zoom"
        data-value="in"
        title="Zoom in (+)"
        aria-label="Zoom in"
        ?disabled=${zoom >= MAX_ZOOM}
      >
        ${i('plus')}
      </button>
    </span>
    <button type="button" data-action="present" title="End the presentation (Esc)">
      ${i('close')}<span>Exit</span>
    </button>
  </div>`;
};
