// The app's command bars: the menu bar with its menus, and presentation mode's bar. Each is a
// template of the state it shows; the commands are `data-action` buttons that `<dd-app>` runs.

import { html, nothing } from 'lit';
import { unsafeHTML } from 'lit/directives/unsafe-html.js';
import { actionId, STATUS_ID, tabId } from './automation-ids';
import logo from '../../icons/diadraw.svg';
import { GRID_SIZES } from './grid-settings';
import type { HelpPageId } from './help-pages';
import { HELP_PAGES, helpPage } from './help-pages';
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
  current: string;
  mode: Workspace;
  theme: Theme;
  pinned: boolean;
  history: { undo: boolean; redo: boolean };
  source: boolean;
  fix: boolean;
  inside: boolean;
  interfaceLine?: boolean;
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

export const viewActions = (views: readonly string[], current: string) =>
  html` ${item('view-action', 'New view…', { value: 'new', icon: 'plus' })}
  ${item('view-action', 'New sequence diagram…', { value: 'scenario' })}
  <hr />
  ${item('view-action', `Rename “${current}”…`, { value: 'rename', disabled: !current })}
  ${item('view-action', `Remove “${current}”`, { value: 'remove', disabled: views.length < 2, danger: true })}`;

const tabs = ['File', 'Edit', 'View', 'Diagram', 'Help'];
const toolbarIds = ['present', 'share', 'zoom-in', 'zoom-out', 'zoom-fit', 'zoom-actual'];
const menu = (name: string, body: unknown) =>
  html`<div role="menu" class="menu" data-menu-for=${name} aria-label=${name} hidden>${body}</div>`;
export const menuBar = (s: MenuBarState) => {
  const shape = s.selection.elements === 1 && !s.selection.relationships;
  const line = s.selection.relationships === 1 && !s.selection.elements;
  const nodes = !!s.selection.elements;
  const canvas = s.mode !== 'Source';
  const cmd = (action: string, label: string, disabled = false, icon?: string) =>
    item(action, label, {
      key: s.keys[action],
      disabled,
      icon,
      id: toolbarIds.includes(action) ? undefined : action,
    });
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
    ${menu(
      'file',
      html`${cmd('new', 'New', false, 'plus')}${cmd('open', 'Open…', false, 'open')}${cmd('examples', 'Examples…', false, 'examples')}
        <hr />
        ${cmd('save', 'Save', false, 'save')}${cmd('save-as', 'Save as…')}
        <hr />
        ${cmd('import', 'Import…', false, 'import')}${item('export', 'Export…', { icon: 'export' })}
        <hr />
        ${cmd('share', 'Share link', false, 'share')}`,
    )}
    ${menu(
      'edit',
      html`${cmd('undo', 'Undo', !s.history.undo, 'undo')}${cmd('redo', 'Redo', !s.history.redo, 'redo')}
        <hr />
        ${cmd('cut', 'Cut', !s.source && !nodes)}${cmd('copy', 'Copy', !s.source && !nodes)}${cmd('paste', 'Paste', !s.source && !s.paste)}${cmd('duplicate', 'Duplicate', !s.source && !nodes)}${cmd('delete', 'Delete', !s.source && !nodes && !line)}
        <hr />
        ${cmd('select-all', 'Select all')}
        <hr />
        ${cmd('rename', 'Rename', !shape && !s.source)}${cmd('edit-label', 'Edit label', !shape && !line)}
        <hr />
        ${cmd('format', 'Format source', s.mode === 'Canvas')}${cmd('complete', 'Show completions', !s.source)}${cmd('check', 'Check notation')}${cmd('quick-fix', 'Quick fix…', !s.fix)}`,
    )}
    ${menu(
      'view',
      html`${submenuItem('workspace', 'Workspace', s.mode)}${check('properties-panel', 'Properties', s.panes.properties, s.keys['properties-panel'] ?? '')}
        ${check('pin', 'Pin Properties', s.panes.properties && s.pinned, '', !s.panes.properties)}
        <hr />
        ${cmd('zoom-in', 'Zoom in', !canvas || s.zoom >= MAX_ZOOM, 'plus')}${cmd('zoom-out', 'Zoom out', !canvas || s.zoom <= MIN_ZOOM, 'minus')}${cmd('zoom-actual', 'Actual size', !canvas)}${canvas ? check('zoom-fit', 'Fit view', !!s.autoFit, s.keys['zoom-fit'] ?? '') : cmd('zoom-fit', 'Fit view', true)}
        <hr />
        ${submenuItem('theme', 'Theme', s.theme)}${cmd('appearance', 'Appearance…')}
        <hr />
        ${check('grid', 'Show grid', s.grid.show, s.keys.grid ?? '')}
        ${submenuItem('grid-size', 'Grid spacing', `${s.grid.size} px`)}
        <hr />
        ${cmd('present', 'Present', false, 'present')}`,
    )}
    ${menu(
      'diagram',
      html`${cmd('add-shape', 'Add shape…', false, 'plus')}${cmd('add-port', 'Add port', !shape)}${cmd('add-provided-interface', 'Add provided interface', !shape)}${cmd('add-required-interface', 'Add required interface', !shape)}
        <hr />
        ${cmd('connect', 'Connect', !shape)}${cmd('draw-connectors', 'Draw connectors…', !line)}${cmd('reverse', 'Reverse connection', !line)}${cmd('style', 'Connection style', !line)}${cmd('switch-interface', 'Switch interface', !s.interfaceLine)}
        <hr />
        ${cmd('fit', 'Size to fit', !nodes)}${cmd('open-inside', 'Open inside', !s.inside)}${cmd('new-inside', 'New interior view', !shape || s.inside)}
        <hr />
        ${submenuItem('diagram-views', 'Views', s.current)}
        <hr />
        ${cmd('rename-diagram', 'Rename diagram…')}${cmd('diagram-properties', 'Properties')}${item('clear-canvas', 'Clear canvas…', { id: 'clear-canvas', danger: true })}`,
    )}
    ${menu(
      'help',
      html`${HELP_PAGES.map((page) => helpItem(page.id))}${cmd('help', 'Mouse and keyboard', false, 'keyboard')}
        <hr />
        ${cmd('report-bug', 'Report a bug…')}${cmd('send-feedback', 'Give feedback…')}
        <hr />
        ${cmd('about', 'About DiaDraw')}`,
    )}
    ${menu(
      'workspace',
      modes.map((m) => radio('workspace', m, m, s.mode === m)),
    )}
    ${menu(
      'grid-size',
      [...new Set([...GRID_SIZES, s.grid.size])].map((size) =>
        radio('grid-size', String(size), `${size} px`, size === s.grid.size),
      ),
    )}
    ${menu(
      'theme',
      themes.map((m) => radio('theme', m, m, s.theme === m)),
    )}
    ${menu(
      'diagram-views',
      html`${s.views.map((v) => radio('view', v, v, s.current === v))}
        <hr />
        ${viewActions(s.views, s.current)}`,
    )}
  </header>`;
};

/** Presentation mode's bar: the view, steps through the views, and the way out. */
export const presentationBar = (views: readonly string[], view: string | undefined) => {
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
    <button type="button" data-action="present" title="End the presentation (Esc)">
      ${i('close')}<span>Exit</span>
    </button>
  </div>`;
};
