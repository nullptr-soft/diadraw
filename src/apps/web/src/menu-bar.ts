// The app's command bars: the menu bar with its menus, and presentation mode's bar. Each is a
// template of the state it shows; the commands are \`data-action\` buttons that \`<dd-app>\` runs.

import { html, nothing } from 'lit';
import { unsafeHTML } from 'lit/directives/unsafe-html.js';
import { actionId, GRID_SIZE_ID, STATUS_ID, tabId } from './automation-ids';
import { isApple, platform } from './canvas-help';
import type { Command, CommandMenu } from './commands';
import { commandEnabled, menusOf, sentenceCase, shortcutText } from './commands';
import { examples } from './examples';
import type { HelpPageId } from './help-pages';
import { HELP_PAGES, helpPage } from './help-pages';
import { GRID_SIZES } from './grid-settings';
import { icon } from './menus';
import { MAX_ZOOM, MIN_ZOOM } from './zoom';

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
  readonly key?: string;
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
export const check = (action: string, label: string, on: boolean, key: string, title = '') =>
  html`<button
    type="button"
    role="menuitemcheckbox"
    data-action=${action}
    id=${actionId(action)}
    title=${title || nothing}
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
export const submenuItem = (name: string, label: string, title = '') =>
  html`<button
    type="button"
    role="menuitem"
    data-menu=${name}
    title=${title || nothing}
    aria-haspopup="menu"
    aria-expanded="false"
  >
    <span class="check"></span><span class="text">${label}</span><span class="key">›</span>
  </button>`;

/** A Help menu item that opens one of Help's pages on the website in a new tab. */
export const helpItem = (id: HelpPageId) => {
  const page = helpPage(id);
  return item('help-page', page.label, {
    id: `help-${id}`,
    value: id,
    title: `${page.about} (opens the DiaDraw website)`,
    icon: id,
  });
};

/** The menus' commands, from the table every app shares (commands.ts), as the web app has them. */
const MENUS = menusOf('web');

/** Shortcuts the web app leaves to the browser: Ctrl+Shift+I opens its developer tools, F1 its help. */
const BROWSER_KEYS = new Set(['import', 'help']);

/** Commands whose automation id is on a toolbar button rather than on their menu item. */
const ID_ON_TOOLBAR = new Set([
  'zoom-in',
  'zoom-out',
  'zoom-actual',
  'zoom-fit',
  'present',
  'share',
]);

/** The icons beside some menu items. */
const ICONS: Readonly<Record<string, string>> = { 'add-shape': 'plus', present: 'present' };

/** The menus' keys are named as a Mac's or as a PC's, as Help's list is. */
const KEY_STYLE = isApple(platform()) ? 'mac' : 'pc';

/** The menu bar's name for a menu, in `data-menu` and its tab's automation id (`tab.file`). */
const menuName = (menu: CommandMenu) => menu.title.toLowerCase();

/** The grid sizes offered, with `size` among them when it is another (one stored before). */
const gridSizes = (size: number): number[] =>
  (GRID_SIZES as readonly number[]).includes(size) ? [...GRID_SIZES] : [...GRID_SIZES, size];

/** What the menu bar shows. */
export interface MenuBarState {
  /** The core's version, beside the app's name. */
  readonly version: string;
  /** The file's name, where it is saved and whether it has changes, and its tooltip. */
  readonly fileLabel: string;
  readonly fileTitle: string;
  /** A short message (\`#flash\`). */
  readonly status: string;
  readonly selection: { readonly elements: number; readonly relationships: number };
  readonly grid: { readonly show: boolean; readonly size: number };
  /** View › Snap to guides (see `guides` on the canvas). */
  readonly guides: boolean;
  readonly zoom: number;
  readonly panes: { readonly text: boolean; readonly properties: boolean };
  /** The document's views. */
  readonly views: number;
}

/** Whether `id`'s on-off command is on. */
const isOn = (id: string, state: MenuBarState): boolean => {
  switch (id) {
    case 'text-pane':
      return state.panes.text;
    case 'properties-panel':
      return state.panes.properties;
    case 'grid':
      return state.grid.show;
    case 'guides':
      return state.guides;
    default:
      return false;
  }
};

/** Whether the app can run `command` now: what the table asks, and the zoom's limits. */
const enabled = (command: Command, state: MenuBarState): boolean =>
  commandEnabled(command.when, {
    elements: state.selection.elements,
    lines: state.selection.relationships,
    views: state.views,
  }) &&
  !(command.id === 'zoom-in' && state.zoom >= MAX_ZOOM) &&
  !(command.id === 'zoom-out' && state.zoom <= MIN_ZOOM);

/** The Grid size item: its submenu, with the size at the right. */
const gridSizeItem = (label: string, title: string, size: number) =>
  html`<button
    type="button"
    role="menuitem"
    id=${GRID_SIZE_ID}
    data-menu="grid-sizes"
    data-choice="grid-size"
    data-value=${String(size)}
    aria-haspopup="menu"
    aria-expanded="false"
    title=${title}
  >
    <span class="check"></span><span class="text">${label}</span><span class="key">${size} ›</span>
  </button>`;

/** A command as its menu shows it. */
const commandItem = (command: Command, state: MenuBarState) => {
  const label = sentenceCase(command.label);
  const key = BROWSER_KEYS.has(command.id) ? '' : shortcutText(command, KEY_STYLE);
  switch (command.kind) {
    case 'toggle':
      return check(command.id, label, isOn(command.id, state), key, command.tip);
    case 'submenu':
      return command.id === 'grid-size'
        ? gridSizeItem(label, command.tip, state.grid.size)
        : submenuItem(command.id, label, command.tip);
    case 'list':
      return command.id === 'help-pages' ? HELP_PAGES.map((page) => helpItem(page.id)) : nothing;
    case 'run':
      return item(command.id, label, {
        id: ID_ON_TOOLBAR.has(command.id) ? undefined : command.id,
        key,
        title: command.tip || undefined,
        disabled: !enabled(command, state),
        icon: ICONS[command.id],
      });
  }
};

/** A menu of the menu bar, its groups between separators. */
const commandMenu = (menu: CommandMenu, state: MenuBarState) =>
  html`<div
    class="menu"
    role="menu"
    data-menu-for=${menuName(menu)}
    aria-label=${menu.title}
    hidden
  >
    ${menu.groups.map(
      (group, n) =>
        html`${n > 0 ? html`<hr />` : nothing}${group.map((command) => commandItem(command, state))}`,
    )}
  </div>`;

/** The menu bar: the File, Edit, View and Help menus, the file's name and the quick commands. */
export const menuBar = (state: MenuBarState) =>
  html`<header class="menubar">
    <h1>DiaDraw<small class="app-version" title="DiaDraw version">${state.version}</small></h1>
    <nav class="menus" aria-label="Menu">
      ${MENUS.map((menu) => menuButton(menuName(menu), menu.title))}
    </nav>
    <span class="file-name" title=${state.fileTitle}>${state.fileLabel}</span>
    <span class="status" role="status" id=${STATUS_ID}>${state.status}</span>
    <span class="quick">
      <button
        type="button"
        class="tool icon-only"
        data-action="text-pane"
        aria-pressed=${String(state.panes.text)}
        title="Show or hide the source (⌘B)"
        aria-label="Source pane"
      >
        ${i('source-pane')}
      </button>
      <button
        type="button"
        class="tool icon-only"
        data-action="properties-panel"
        aria-pressed=${String(state.panes.properties)}
        title="Show or hide the properties (⌥⌘B)"
        aria-label="Properties panel"
      >
        ${i('properties-pane')}
      </button>
      <button
        type="button"
        class="tool"
        data-action="present"
        id=${actionId('present')}
        title="Present the diagram full screen; the arrows step through the views (⌥⌘P)"
      >
        ${i('present')}<span class="label">Present</span>
      </button>
      <button
        type="button"
        class="tool"
        data-action="share"
        id=${actionId('share')}
        title="Copy a link that opens this diagram"
      >
        ${i('share')}<span class="label">Share link</span>
      </button>
      <button
        type="button"
        class="tool primary"
        data-menu="export"
        data-align="end"
        aria-haspopup="menu"
        aria-expanded="false"
        title="Save the view as SVG or PNG, or every view as draw.io or BPMN"
      >
        ${i('export')}<span class="label">Export</span>
      </button>
    </span>
    ${MENUS.map((menu) => commandMenu(menu, state))}
    <div class="menu" role="menu" data-menu-for="export" aria-label="Export" hidden>
      ${item('export', 'SVG', { value: 'svg', title: 'Export the view as SVG' })}
      ${item('export', 'PNG', { value: 'png', title: 'Export the view as PNG' })}
      ${item('export', 'draw.io', {
        value: 'drawio',
        title: 'Export all views as a draw.io file',
      })}
      ${item('export', 'BPMN', { value: 'bpmn', title: 'Export all views as BPMN 2.0' })}
    </div>
    <div class="menu" role="menu" data-menu-for="grid-sizes" aria-label="Grid size" hidden>
      ${gridSizes(state.grid.size).map((n) =>
        radio('grid-size', String(n), String(n), n === state.grid.size),
      )}
    </div>
    <div
      class="menu examples-menu"
      role="menu"
      data-role="examples"
      data-menu-for="examples"
      aria-label="Examples"
      hidden
    >
      ${examples.map((e) => item('example', e.name, { value: e.name }))}
    </div>
  </header>`;

/** Presentation mode's bar: the view, steps through the views, and the way out. */
export const presentationBar = (views: readonly string[], view: string | undefined) => {
  const at = views.indexOf(view ?? '');
  return html`<div class="presentation-bar" role="toolbar" aria-label="Presentation">
    ${
      views.length > 1
        ? html`<button
            type="button"
            data-action="present-step"
            data-value="-1"
            title="Previous view (←)"
            aria-label="Previous view"
          >
            ${i('chevron-left')}
          </button>`
        : nothing
    }
    <span class="presentation-view"
      >${view ?? ''}${views.length > 1 ? html` <small>${at + 1} / ${views.length}</small>` : nothing}</span
    >
    ${
      views.length > 1
        ? html`<button
            type="button"
            data-action="present-step"
            data-value="1"
            title="Next view (→)"
            aria-label="Next view"
          >
            ${i('chevron-right')}
          </button>`
        : nothing
    }
    <button type="button" data-action="present" title="End the presentation (Esc)">
      ${i('close')}<span>Exit</span>
    </button>
  </div>`;
};
