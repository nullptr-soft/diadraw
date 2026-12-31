// The app's command bars: the menu bar with its menus, and presentation mode's bar. Each is a
// template of the state it shows; the commands are `data-action` buttons that `<dd-app>` runs.

import type { LayerChoice, Reorder } from '@diadraw/wasm';
import { html, nothing } from 'lit';
import { unsafeHTML } from 'lit/directives/unsafe-html.js';
import { actionId, STATUS_ID, tabId } from './automation-ids';
import logo from './diadraw.svg';
import { GRID_SIZES } from './grid-settings';
import type { HelpPageId } from './help-pages';
import { helpPage, MENU_HELP_PAGES } from './help-pages';
import { layerLabel, layerValue, NO_LAYER_CHOICES, RELEASE } from './layer-menu';
import { icon } from './menus';
import { MAX_ZOOM, MIN_ZOOM, zoomLabel } from './zoom';
import { recentLabel } from './recent';
import { shownKeys } from './shortcuts';
import { viewBeside, type ViewsShown } from './view-order';
import { canRemoveView } from './view-removal';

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

/** What a menu item can have besides its command and its label. */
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
  /**
   * Ticked as done (a tutorial taken to its end). The tick is a mark: choosing the command does
   * not switch it.
   */
  readonly done?: boolean;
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
    <span class="check">${o.done ? i('check') : o.icon ? i(o.icon) : nothing}</span
    ><span class="text">${label}</span
    >${o.key ? html`<kbd class="key">${shownKeys(o.key)}</kbd>` : nothing}
  </button>`;

/** What one of several on-off items of the same command has besides. */
interface CheckOptions {
  /** Which of them it is: the command runs with it, and has no automation id then. */
  readonly value?: string;
  readonly title?: string | undefined;
}

/** A menu's on-off command, ticked while on. */
export const check = (
  action: string,
  label: string,
  on: boolean,
  key: string,
  disabled = false,
  { value, title }: CheckOptions = {},
) =>
  html`<button
    type="button"
    role="menuitemcheckbox"
    ?disabled=${disabled}
    data-action=${action}
    data-value=${value ?? nothing}
    title=${title ?? nothing}
    id=${action === 'zoom-fit' || value !== undefined ? nothing : actionId(action)}
    aria-checked=${String(on)}
  >
    <span class="check">${on ? i('check') : nothing}</span><span class="text">${label}</span
    ><kbd class="key">${shownKeys(key)}</kbd>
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
export const submenuItem = (name: string, label: string, current = '', icon?: string) =>
  html`<button
    type="button"
    role="menuitem"
    data-menu=${name}
    title=${current || nothing}
    aria-haspopup="menu"
    aria-expanded="false"
  >
    <span class="check">${icon ? i(icon) : nothing}</span><span class="text">${label}</span>
    <span class="key submenu-value">${current}</span>${i('chevron-right')}
  </button>`;

export const modes = ['Source', 'Split', 'Canvas'] as const;
export const themes = ['Dark', 'Light', 'System'] as const;

/** What the window shows: the text, the canvas or both. */
export type Workspace = (typeof modes)[number];
/** The colours of the app. */
export type Theme = (typeof themes)[number];

/** A tutorial as Help › Tutorials lists it. */
export interface TutorialEntry {
  readonly id: string;
  readonly title: string;
  /** One line on what it teaches: the item's tooltip. */
  readonly about: string;
  /** Taken to its end. */
  readonly done: boolean;
}

/** How many elements, lines, groups and decorations are selected. */
export interface SelectionCount {
  readonly elements: number;
  readonly relationships: number;
  readonly groups: number;
  readonly decorations: number;
}

/**
 * Whether one element, line or group is selected, and which of them it is. A note selected with an
 * element or a line leaves that the one to edit, and a group with a note is not alone: Properties
 * and the canvas take a note the same way.
 */
export function alone({ elements, relationships, groups, decorations }: SelectionCount) {
  const one = elements + relationships + groups === 1;
  return {
    shape: one && elements === 1,
    line: one && relationships === 1,
    group: one && groups === 1 && decorations === 0,
  };
}

/** What the menus show, and what decides which of their items are enabled. */
export interface MenuBarState extends ViewsShown {
  version: string;
  fileLabel: string;
  fileTitle: string;
  dirty: boolean;
  status: string;
  selection: SelectionCount;
  grid: { show: boolean; size: number };
  /** View › Snap to guides (see `guides` on the canvas). */
  guides: boolean;
  zoom: number;
  autoFit?: boolean;
  panes: { properties: boolean };
  /** In the desktop app, the recent files' paths for File › Open recent; the web app has none. */
  recent?: readonly string[];
  /** The tutorials, in the order Help › Tutorials lists them. */
  tutorials: readonly TutorialEntry[];
  mode: Workspace;
  theme: Theme;
  pinned: boolean;
  history: { undo: boolean; redo: boolean };
  /** Whether the text is what the commands are for. */
  source: boolean;
  fix: boolean;
  interfaceLine?: boolean;
  /** The one selected element can't contain others and has no view of it, so there is nothing to open. */
  holdsNothing?: boolean;
  /** A note, a text or a legend is what is selected. */
  fittable?: boolean;
  /** The ways the one selected element can move in the text; none without one. */
  reorders?: readonly Reorder[];
  paste: boolean;
  /** What the layer commands do for the selected elements (Session.layerChoices); empty for none. */
  layers?: readonly LayerChoice[];
  keys: Record<string, string>;
}

/**
 * A toolbar button that shows only an icon, named by `label`. With `on`, it is a toggle button,
 * pressed when `on` is true.
 */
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
      readonly options?: CheckOptions;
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
      readonly icon?: string;
    }
  | { readonly kind: 'separator' };

/** A menu: its name (`file`, or a submenu's, `grid-size`), its title and its entries. */
export interface MenuModel {
  readonly name: string;
  readonly title: string;
  readonly entries: readonly MenuEntry[];
}

const SEPARATOR: MenuEntry = { kind: 'separator' };

/** A menu item that runs a command. */
const itemEntry = (action: string, label: string, options: ItemOptions = {}): MenuEntry => ({
  kind: 'item',
  action,
  label,
  options,
});

/** A menu item that is one of several choices. */
const radioEntry = (action: string, value: string, label: string, on: boolean): MenuEntry => ({
  kind: 'radio',
  action,
  value,
  label,
  on,
});

/** A menu item that opens another menu. `current` is the choice shown beside it. */
const submenuEntry = (name: string, label: string, current = '', icon?: string): MenuEntry => ({
  kind: 'submenu',
  name,
  label,
  current,
  ...(icon !== undefined && { icon }),
});

/** The Help menu's item for a page of the documentation. */
const helpEntry = (id: HelpPageId): MenuEntry => {
  const page = helpPage(id);
  return itemEntry('help-page', page.label, {
    id: `help-${id}`,
    value: id,
    title: `${page.about} (opens the DiaDraw website)`,
    icon: id,
  });
};

/** The commands that move an element by one place in the text, as Edit › Order lists them. */
export const ORDER: readonly {
  readonly way: Reorder;
  readonly action: `move-${Reorder}`;
  readonly label: string;
  /** What it does, as a tooltip. */
  readonly title: string;
}[] = [
  {
    way: 'up',
    action: 'move-up',
    label: 'Move up',
    title: 'Write it before the previous one in the text',
  },
  {
    way: 'down',
    action: 'move-down',
    label: 'Move down',
    title: 'Write it after the next one in the text',
  },
  {
    way: 'in',
    action: 'move-in',
    label: 'Move into the row above',
    title: 'Put the table row inside the row above it',
  },
  {
    way: 'out',
    action: 'move-out',
    label: 'Move out of its row',
    title: 'Put the table row after the row it is in',
  },
];

/** The items that add, rename, move and remove views. */
const viewActionEntries = (shown: ViewsShown): MenuEntry[] => [
  itemEntry('view-action', 'New view…', { value: 'new', icon: 'plus' }),
  itemEntry('view-action', 'New sequence diagram…', { value: 'scenario' }),
  SEPARATOR,
  itemEntry('view-action', `Rename “${shown.current}”…`, {
    value: 'rename',
    disabled: !shown.current,
  }),
  itemEntry('view-action', `Move “${shown.current}” up`, {
    value: 'up',
    disabled: viewBeside(shown, 'up') === undefined,
  }),
  itemEntry('view-action', `Move “${shown.current}” down`, {
    value: 'down',
    disabled: viewBeside(shown, 'down') === undefined,
  }),
  itemEntry('view-action', `Remove “${shown.current}”`, {
    value: 'remove',
    disabled: !canRemoveView(shown),
    danger: true,
  }),
  ...(shown.scenario === undefined
    ? []
    : [
        itemEntry('view-action', `Remove scenario “${shown.scenario}”`, {
          value: 'remove-scenario',
          danger: true,
        }),
      ]),
];

/** Draws a menu's entries as the page's buttons. */
export const menuEntries = (entries: readonly MenuEntry[]) =>
  entries.map((e) => {
    switch (e.kind) {
      case 'item':
        return item(e.action, e.label, e.options);
      case 'check':
        return check(e.action, e.label, e.on, e.key, e.disabled, e.options);
      case 'radio':
        return radio(e.action, e.value, e.label, e.on);
      case 'submenu':
        return submenuItem(e.name, e.label, e.current, e.icon);
      default:
        return html`<hr />`;
    }
  });

/**
 * The Layer menu: the commands for the selected elements, and those for each tag they share. The
 * ones that hold are ticked, and choosing one of those takes it back.
 */
export function layerEntries(choices: readonly LayerChoice[]): MenuEntry[] {
  const entries: MenuEntry[] = [];
  let tag: string | undefined;
  for (const c of choices.length ? choices : NO_LAYER_CHOICES) {
    if (c.command === 'release') {
      continue; // a command of its own: other layouts have it too
    }
    if (c.tag !== tag) {
      tag = c.tag;
      entries.push(SEPARATOR);
    }
    entries.push({
      kind: 'check',
      action: 'layer',
      label: layerLabel(c),
      on: c.on,
      key: '',
      disabled: c.problem !== undefined,
      options: { value: layerValue(c), title: c.problem },
    });
  }
  return entries;
}

/**
 * The item that takes the selected elements out of the hints that place them. `id` is its
 * automation id, for the one of the menu bar.
 */
export function releaseEntry(choices: readonly LayerChoice[], id?: string): MenuEntry {
  const release = [...choices, ...NO_LAYER_CHOICES].find((c) => c.command === 'release');
  const problem = release?.problem;
  return itemEntry('place-by-layout', layerLabel(RELEASE), {
    id,
    disabled: problem !== undefined,
    title: problem ?? 'Takes its pins and its place in every align and order out of the view',
  });
}

/** The items that add, rename, move and remove views, as HTML for the menu of the view picker. */
export const viewActions = (shown: ViewsShown) => menuEntries(viewActionEntries(shown));

/** The menu bar's menus. */
export const MENU_TITLES = ['File', 'Edit', 'View', 'Diagram', 'Help'] as const;
const tabs = MENU_TITLES;
const toolbarIds = ['present', 'share', 'zoom-in', 'zoom-out', 'zoom-fit', 'zoom-actual'];

/**
 * The menu bar's menus and their submenus, as data, for the state `s`: the page draws them
 * (`menuBar`), and the desktop app builds its native menu bar from the same list.
 */
export function menuModel(s: MenuBarState): MenuModel[] {
  const { shape, line, group } = alone(s.selection);
  const nodes = !!s.selection.elements;
  const groups = !!s.selection.groups;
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
        cmd('delete', 'Delete', !s.source && !nodes && !groups && !line),
        cmd('remove-from-view', 'Remove from this view', !nodes && !groups),
        SEPARATOR,
        cmd('select-all', 'Select all'),
        SEPARATOR,
        // Not from the text: on the desktop the menu gets the keys that the text pane leaves.
        cmd('group', 'Group selection', s.source || (!nodes && !groups)),
        cmd('ungroup', 'Ungroup', s.source || !groups),
        submenuEntry('order', 'Order'),
        SEPARATOR,
        cmd('rename', 'Rename', !shape && !group && !s.source),
        cmd('edit-label', 'Edit label', !shape && !group && !line),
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
        checkEntry('guides', 'Snap to guides', s.guides, ''),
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
        cmd('fit', 'Size to fit', !nodes && !s.fittable),
        submenuEntry('layer', 'Layer'),
        releaseEntry(s.layers ?? [], 'place-by-layout'),
        cmd('open-inside', 'Open inside', !shape || !!s.holdsNothing),
        SEPARATOR,
        submenuEntry('diagram-views', 'Views', s.current),
        SEPARATOR,
        cmd('rename-diagram', 'Rename diagram…'),
        cmd('diagram-properties', 'Properties'),
        cmd('remove-import-properties', 'Remove import properties'),
        itemEntry('clear-canvas', 'Clear canvas…', { id: 'clear-canvas', danger: true }),
      ],
    },
    {
      name: 'help',
      title: 'Help',
      entries: [
        submenuEntry('tutorials', 'Tutorials', '', 'tour'),
        SEPARATOR,
        ...MENU_HELP_PAGES.map((page) => helpEntry(page.id)),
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
      name: 'order',
      title: 'Order',
      entries: ORDER.map(({ way, action, label, title }) =>
        itemEntry(action, label, {
          key: s.keys[action],
          id: action,
          title,
          disabled: s.source || !s.reorders?.includes(way),
        }),
      ),
    },
    {
      name: 'tutorials',
      title: 'Tutorials',
      entries: s.tutorials.map((t) =>
        itemEntry('take-tutorial', t.title, {
          value: t.id,
          id: `tutorial-${t.id}`,
          // The tick is drawn; the words say it to someone who does not see it.
          title: t.done ? `${t.about}. Finished.` : t.about,
          done: t.done,
        }),
      ),
    },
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
    { name: 'layer', title: 'Layer', entries: layerEntries(s.layers ?? []) },
    {
      name: 'diagram-views',
      title: 'Views',
      entries: [
        ...s.views.map((v) => radioEntry('view', v, v, s.current === v)),
        SEPARATOR,
        ...viewActionEntries(s),
      ],
    },
  ];
}

/** A menu, hidden until its button opens it. */
const menu = (name: string, body: unknown) =>
  html`<div role="menu" class="menu" data-menu-for=${name} aria-label=${name} hidden>${body}</div>`;
/** The bar at the top of the page: the menus, the diagram's name and the controls beside it. */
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
