import type {
  Box,
  DiaDraw,
  Diagnostic,
  ExportPage,
  ImportReport,
  LibraryInfo,
  Element as ModelElement,
  Relationship as ModelRelationship,
  Model,
  Operation,
  PaletteItem,
  NotationItem,
  RelationshipKindItem,
  Point,
  RenderedView,
  Selection,
  Session,
  SessionChange,
  SessionState,
  SourceMap,
  StepEdit,
  StepGesture,
} from '@diadraw/wasm';
import { DiaDrawError } from '@diadraw/wasm';
import { insertion } from './library-insert';
import { html, nothing } from 'lit';
import type { PropertyDeclarations } from 'lit';
import { unsafeHTML } from 'lit/directives/unsafe-html.js';
import {
  actionId,
  GRID_SIZE_ID,
  tabId,
  VIEW_ACTIONS_ID,
  CANVAS_ID,
  INSPECTOR_ID,
  STATUS_ID,
  STEPS_ID,
  STYLES_ID,
  VIEWS_ID,
} from './automation-ids';
import { LightElement } from './lit-field';
import { localId } from './element-fields';
import type { AboutDialog } from './about';
import type { ImportDialog } from './import-dialog';
import './import-dialog';
import './about';
import type { HelpDialog } from './help';
import './help';
import type { DiagramCanvas } from './canvas';
import './canvas';
import { clearAction, EMPTY_DIAGRAM } from './clear-canvas';
import { examples } from './examples';
import type { FileHandle } from './files';
import { download, isTauri, openFile, saveFileAs, svgToPng } from './files';
import type { FeedbackKind } from './feedback';
import { describeSystem, feedbackUrl } from './feedback';
import type { HelpPageId } from './help-pages';
import { helpPage, helpPageUrl } from './help-pages';
import type { FieldChoices } from './field-editors';
import { fieldChoices, selectorChoices } from './field-editors';
import type { ElementInspector } from './inspector';
import './inspector';
import type { StepsPanel } from './steps-panel';
import './steps-panel';
import type { StylePanel } from './style-panel';
import './style-panel';
import type { DocumentFields } from './style-fields';
import {
  documentFields,
  documentOperation,
  keepsInlineLook,
  ownStyleOperation,
  sharedStyles,
  sharedStylesOperation,
  wantedLook,
  withOwnLook,
} from './style-fields';
import { isName } from './relationship-fields';
import type { Draft } from './library';
import { DiagramLibrary } from './library';
import { browserClouds, SignInRequired } from './cloud';
import type { LocationId, StorageLocation } from './storage';
import { browserLocation, cloudLocation, editorFileName, plainName } from './storage';
import type { StoragePanel } from './storage-panel';
import './storage-panel';
import type { AddDetail, InsertDetail, ShapePalette } from './palette';
import './palette';
import { ADD_LIBRARIES, insideView } from './add-menu';
import { decodeSource, encodeSource } from './share';
import { attachSplitter } from './splitter';
import { icon, wireMenus } from './menus';
import { MAX_ZOOM, MIN_ZOOM, ZOOM_STEP, zoomLabel } from './zoom';
import { GRID_SIZES, readGrid, shownStep, writeGrid } from './grid-settings';
import type { TextPane } from './text-pane';
import './text-pane';
import { FIRST_RUN_EXAMPLE, welcome } from './first-run';

const FALLBACK = welcome(
  examples.find((e) => e.name.startsWith(FIRST_RUN_EXAMPLE))?.source ?? 'model {\n}\n',
);

/** An icon's `<svg>`, from menus.ts. */
const i = (name: string) => unsafeHTML(icon(name));

/** A menu bar's button, opening the menu `name`. */
const menuButton = (name: string, label: string) =>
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
  readonly id?: string;
  readonly value?: string;
  /** The shortcut shown at the right. */
  readonly key?: string;
  readonly title?: string;
  readonly disabled?: boolean;
  readonly icon?: string;
  /** A command that removes something, in the error colour. */
  readonly danger?: boolean;
}

/** A menu's command: `data-action` and its `data-value`, run by the app's actions. */
const item = (action: string, label: string, o: ItemOptions = {}) =>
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
const check = (action: string, label: string, on: boolean, key: string) =>
  html`<button
    type="button"
    role="menuitemcheckbox"
    data-action=${action}
    id=${actionId(action)}
    aria-checked=${String(on)}
  >
    <span class="check">${on ? i('check') : nothing}</span><span class="text">${label}</span
    ><kbd class="key">${key}</kbd>
  </button>`;

/** One of a menu's choices (a view, a grid size), ticked when it is the current one. */
const radio = (action: string, value: string, label: string, on: boolean) =>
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
const submenuItem = (name: string, label: string) =>
  html`<button
    type="button"
    role="menuitem"
    data-menu=${name}
    aria-haspopup="menu"
    aria-expanded="false"
  >
    <span class="check"></span><span class="text">${label}</span><span class="key">›</span>
  </button>`;

/** A Help menu item that opens one of Help's pages on the website in a new tab. */
const helpItem = (id: HelpPageId) => {
  const page = helpPage(id);
  return item('help-page', page.label, {
    id: `help-${id}`,
    value: id,
    title: `${page.about} (opens the DiaDraw website)`,
    icon: id,
  });
};

/** Whether a key pressed on `target` types text: in a field, the text pane or a canvas label. */
const isTyping = (target: EventTarget | undefined): boolean =>
  target instanceof Element &&
  !!target.closest(
    'input, textarea, select, [contenteditable=""], [contenteditable="true"], dd-text',
  );

/** The grid sizes offered, with `size` among them when it is another (one stored before). */
const gridSizes = (size: number): number[] =>
  (GRID_SIZES as readonly number[]).includes(size) ? [...GRID_SIZES] : [...GRID_SIZES, size];

/**
 * `<dd-app>`: the editor shell. It owns the core session; the text pane owns the text. Typing
 * updates the session; canvas gestures go to the session, whose text updates are applied to the
 * editor as transactions, so the text stays the source of truth and one undo history covers both.
 */
export class DiaDrawApp extends LightElement {
  static override properties: PropertyDeclarations = {
    version: { state: true },
    fileLabel: { state: true },
    fileTitle: { state: true },
    status: { state: true },
    selection: { state: true },
    views: { state: true },
    grid: { state: true },
    zoom: { state: true },
    messages: { state: true },
    report: { state: true },
    note: { state: true },
    panes: { state: true },
    history: { state: true },
    presenting: { state: true },
  };

  /** The core's version, beside the app's name. */
  declare private version: string;
  /** The file's name, where it is saved and whether it has changes, after the app's name. */
  declare private fileLabel: string;
  declare private fileTitle: string;
  /** A short message on the toolbar (`#flash`). */
  declare private status: string;
  /** How many elements and relationships are selected, for the Selection group. */
  declare private selection: { readonly elements: number; readonly relationships: number };
  /** The document's views, for the View group. */
  declare private views: readonly string[];
  declare private grid: { readonly show: boolean; readonly size: number };
  declare private zoom: number;
  /** What the text's errors and the layout say above the canvas. */
  declare private messages: {
    readonly errors: readonly Diagnostic[];
    readonly layoutError: string | undefined;
    readonly ignoredHints: number;
  };
  /** What the last import could not carry over, until dismissed. */
  declare private report: (ImportReport & { file: string }) | undefined;
  /** The properties panel's note when it has nothing to edit, or undefined to hide it. */
  declare private note: string | undefined;
  /** Which side panels show. */
  declare private panes: { readonly text: boolean; readonly properties: boolean };
  /** Whether Undo and Redo have something to do. */
  declare private history: { readonly undo: boolean; readonly redo: boolean };
  /** Presentation mode: the canvas alone, full screen, fitted to it. */
  declare private presenting: boolean;

  dd: DiaDraw | undefined;
  #session: Session | undefined;
  /** The Id problem the inspector last asked about, for the model, element and Id it was for. */
  #idCheck: { model: Model; element: string; id: string; problem: string | undefined } | undefined;
  #model: Model | undefined;
  /** The last text parsed for its source map, and the map. */
  #mapped: { text: string; map: SourceMap } | undefined;
  /** The built-in libraries Add offers kinds of, by name (see add-menu.ts). */
  #addLibraries = new Map<string, LibraryInfo>();
  /** The libraries' palette items for the inspector, and the `use` lines they are for. */
  #libraryItems: readonly PaletteItem[] = [];
  #libraryRelationshipKinds: readonly RelationshipKindItem[] = [];
  /** The libraries' notations, which the style panel offers for the view. */
  #libraryNotations: readonly NotationItem[] = [];
  #paletteFor = '';
  #diagnostics: readonly Diagnostic[] = [];
  #views: readonly string[] = [];
  /** The text the model, diagnostics and views above were read from. */
  #synced: string | undefined;
  #viewId: string | undefined;
  #rendered: RenderedView | undefined;
  #file: OpenDocument | undefined;
  #stopWatching: (() => void) | undefined;
  #timer: ReturnType<typeof setTimeout> | undefined;
  #statusTimer: ReturnType<typeof setTimeout> | undefined;
  #text!: TextPane;
  #canvas!: DiagramCanvas;
  #palette!: ShapePalette;
  #inspector!: ElementInspector;
  #stylePanel!: StylePanel;
  #steps!: StepsPanel;
  /** Diagrams in the browser's IndexedDB; undefined where IndexedDB is unavailable. */
  #library: DiagramLibrary | undefined;
  /** This browser (when IndexedDB works), Google Drive and OneDrive. */
  #locations: StorageLocation[] = [];
  #storagePanel!: StoragePanel;
  #draftTimer: ReturnType<typeof setTimeout> | undefined;
  /** The next view drawn is fitted to the canvas (`#render`): a diagram opened, a view chosen. */
  #fitPending = false;

  constructor() {
    super();
    this.version = '';
    this.fileLabel = '';
    this.fileTitle = '';
    this.status = '';
    this.selection = { elements: 0, relationships: 0 };
    this.views = [];
    this.grid = readGrid();
    this.zoom = 1;
    this.messages = { errors: [], layoutError: undefined, ignoredHints: 0 };
    this.report = undefined;
    this.note = undefined;
    this.panes = { text: true, properties: true };
    this.history = { undo: false, redo: false };
    this.presenting = false;
  }

  override connectedCallback(): void {
    super.connectedCallback();
    if (this.#text) return;
    this.classList.add('app');
    // The panes are wired to at once: render the shell now rather than on the next microtask.
    this.performUpdate();
    this.#text = this.querySelector('dd-text')!;
    this.#canvas = this.querySelector('dd-canvas')!;
    this.#palette = this.querySelector('dd-palette')!;
    this.#inspector = this.querySelector('dd-inspector')!;
    this.#stylePanel = this.querySelector('dd-style-panel')!;
    this.#steps = this.querySelector('dd-steps')!;
    this.#steps.editor = (edit, row, text) => this.#editSteps(edit, row, text);
    this.#storagePanel = this.querySelector('dd-storage')!;
    attachSplitter(
      this.querySelector('[data-splitter="text"]')!,
      this.#text,
      'before',
      this.#canvas,
    );
    attachSplitter(
      this.querySelector('[data-splitter="properties"]')!,
      this.querySelector('.properties')!,
      'after',
      this.#canvas,
    );
    this.#wire();
  }

  /** Starts the app once the core is loaded. */
  async start(dd: DiaDraw): Promise<void> {
    this.dd = dd;
    this.version = dd.version;
    this.#palette.dd = dd;
    // The libraries whose kinds the Add tab adds as the native apps' Add does.
    this.#addLibraries = new Map(
      dd
        .libraries()
        .filter((l) => l.builtin && ADD_LIBRARIES.includes(l.name))
        .map((l) => [l.name, l]),
    );
    this.#text.formatter = (text, options) => dd.formatSource(text, options);
    this.#text.folds = (text) => dd.foldRanges(text);
    this.#text.completion = () => {
      const session = this.#session;
      if (!session) return undefined;
      return {
        typed: (inserted, caret) => session.completionTyped(inserted, caret),
        invoke: (caret) => session.completionInvoke(caret),
        caret: (caret) => session.completionCaret(caret),
        close: () => session.completionClose(),
        list: () => session.completionList(),
      };
    };
    this.#text.diagnostics = (text) => {
      this.#sync(text);
      return this.#diagnostics;
    };
    const shared = await decodeSource(location.hash.slice(1));
    await this.#openStorage();
    // A share link wins; otherwise pick up where the last visit left off.
    const draft =
      shared === undefined ? await this.#library?.readDraft().catch(() => undefined) : undefined;
    if (shared !== undefined) this.#load(shared);
    else if (draft) await this.#restore(draft);
    else this.#load(FALLBACK);
    window.addEventListener('hashchange', async () => {
      const text = await decodeSource(location.hash.slice(1));
      if (text !== undefined) this.#load(text);
    });
  }

  // ── Wiring ──

  #wire(): void {
    const actions: Record<string, (value: string) => void | Promise<void>> = {
      open: () => this.#open(),
      save: () => this.#save(),
      storage: () => this.#showStorage(),
      fit: () => this.#fit(),
      connectors: () => this.#askConnectors(),
      undo: () => this.#text.undo(),
      redo: () => this.#text.redo(),
      clear: () => this.#clearCanvas(),
      share: () => this.#share(),
      'open-inside': () => this.#openInside(),
      'add-port': () => this.#addPort(),
      'zoom-in': () => {
        this.#canvas.zoom *= ZOOM_STEP;
      },
      'zoom-out': () => {
        this.#canvas.zoom /= ZOOM_STEP;
      },
      'zoom-actual': () => {
        this.#canvas.zoom = 1;
      },
      'zoom-fit': () => this.#canvas.zoomToFit(),
      import: (value) => {
        // With a value, imports at once, keeping or dropping the draw.io properties.
        if (value === 'keep' || value === 'drop') void this.#import(value);
        else this.querySelector<ImportDialog>('dd-import')!.show();
      },
      // Choosing a format saves the diagram in it.
      export: (value) => {
        if (value === 'svg' || value === 'png') void this.#export(value);
        else if (value === 'drawio' || value === 'bpmn') this.#exportPages(value);
      },
      example: (value) => this.#openExample(value),
      view: (value) => this.#showView(value),
      'view-action': (value) => {
        if (value === 'new' || value === 'rename' || value === 'remove') this.#viewAction(value);
      },
      'grid-size': (value) => this.#pickGridSize(value),
      present: () => this.#present(!this.presenting),
      'present-step': (value) => this.#stepView(Number(value)),
      // After the click that chose it has closed the Edit menu.
      'add-shape': () => void setTimeout(() => this.#palette.open()),
      'text-pane': () => this.#togglePane('text'),
      'properties-panel': () => this.#togglePane('properties'),
      grid: () => {
        const grid = readGrid();
        this.#setGrid({ ...grid, show: !grid.show });
      },
      'report-bug': () => this.#openFeedback('bug'),
      feedback: () => this.#openFeedback('feedback'),
      about: () =>
        this.querySelector<AboutDialog>('dd-about')!.show(
          this.dd?.version ?? '',
          isTauri() ? 'desktop' : 'web',
        ),
      help: () => this.querySelector<HelpDialog>('dd-help')!.show(),
      'help-page': (value) => {
        const url = helpPageUrl(value);
        if (url) window.open(url, '_blank', 'noopener');
      },
    };
    this.addEventListener('dd-insert', (e) =>
      this.#insert((e as CustomEvent<InsertDetail>).detail),
    );
    this.addEventListener('dd-add', (e) => {
      this.#addElement((e as CustomEvent<AddDetail>).detail.kind);
    });
    this.#wireStorage();
    wireMenus(this);
    // The menu bar's, the toolbar's, the zoom control's and the presentation bar's commands; the
    // panels' own buttons have none of these names.
    for (const bar of this.querySelectorAll('header, .toolbar, .canvas-stage'))
      bar.addEventListener('click', (e) => {
        const button = (e.target as Element).closest<HTMLButtonElement>('[data-action]');
        const action = button?.dataset.action;
        if (action && !button.disabled) void actions[action]?.(button.dataset.value ?? '');
      });
    this.#setGrid(readGrid());

    this.#text.addEventListener('dd-change', (e) => {
      this.#sync((e as CustomEvent<{ text: string }>).detail.text);
      this.#updateTitle();
      clearTimeout(this.#timer);
      this.#timer = setTimeout(() => this.#render(), 60);
    });

    const canvas = this.#canvas;
    canvas.nameOf = (id) => this.#model?.elements[id]?.name ?? id;
    canvas.labelOf = (id) => this.#model?.relationships[id]?.label ?? '';
    canvas.previewDrop = (id, box, freeform) => {
      if (!this.#session || this.#viewId === undefined) return undefined;
      try {
        return this.#session.dropHint(this.#viewId, id, box, freeform);
      } catch {
        return undefined;
      }
    };
    const on = <T>(type: string, handler: (detail: T) => void) =>
      canvas.addEventListener(type, (e) => handler((e as CustomEvent<T>).detail));
    on<{ selection: Selection }>('dd-select', ({ selection }) => {
      this.#reveal(selection);
      this.#inspect();
    });
    // A name in the `on` field is a line's when no element has it and a named line does.
    this.#inspector.isLine = (name) => {
      const model = this.#model;
      return (
        !!model &&
        /^[A-Za-z_]\w*$/.test(name) &&
        !model.elements[name] &&
        !!model.relationships[name]
      );
    };
    // While a field is typed in, the inspector outlines the ones the edit would refuse.
    this.#inspector.checkElement = (element, typed) => {
      const model = this.#model;
      const before = model?.elements[element.id];
      if (!this.#session || !model || !before) return {};
      const problems: Record<string, string> = {};
      const own = localId(before);
      const id = typed.id.trim();
      try {
        // The Id apart: its check is a dry run of the rename, kept while only other fields change.
        Object.assign(problems, this.#session.elementProblems(element, own));
        if (id !== own) {
          let check = this.#idCheck;
          if (check?.model !== model || check.element !== element.id || check.id !== id) {
            check = {
              model,
              element: element.id,
              id,
              problem: this.#session.elementProblems(before, id).id,
            };
            this.#idCheck = check;
          }
          if (check.problem !== undefined) problems.id = check.problem;
        }
      } catch (error) {
        // An element the core cannot read back is refused on commit, with the reason. (A
        // compartment's name the language refuses is one of the problems, as in the native apps.)
        if (error instanceof Error && element.compartments?.length)
          problems.compartments = error.message;
      }
      // As #updateElement: shared styles count only when that field was edited.
      if (typed.sharedStyles !== sharedStyles(model, before)) {
        try {
          sharedStylesOperation(model, element, typed.sharedStyles);
        } catch (error) {
          problems.sharedStyles = (error as Error).message;
        }
      }
      return problems;
    };
    this.#inspector.checkRelationship = (relationship, name) => {
      try {
        return this.#session?.relationshipProblems(relationship, name) ?? {};
      } catch {
        return {};
      }
    };
    this.#inspector.addEventListener('dd-update', (e) => {
      const {
        element,
        sharedStyles: typed,
        rename,
      } = (e as CustomEvent<{ element: ModelElement; sharedStyles: string; rename?: string }>)
        .detail;
      if (rename === undefined) {
        this.#updateElement(element, typed);
        return;
      }
      // A new id first; the other fields then apply to the renamed element.
      const was = this.#model?.elements[element.id];
      const id = this.#renameElement(element.id, rename);
      const now = id === undefined ? undefined : this.#model?.elements[id];
      if (!was || !now) return;
      // A name left as it was shown follows the id when the text writes none.
      const name = element.name === was.name ? now.name : element.name;
      this.#updateElement({ ...element, id: now.id, name }, typed);
    });
    this.#stylePanel.addEventListener('dd-rename-view', (e) => {
      const { to } = (e as CustomEvent<{ to: string }>).detail;
      if (to.trim() && to.trim() !== this.#viewId) this.#viewAction('rename', to);
    });
    this.addEventListener('dd-import-choose', (e) => {
      const { drawioProperties } = (e as CustomEvent<{ drawioProperties: 'keep' | 'drop' }>).detail;
      void this.#import(drawioProperties);
    });
    this.#stylePanel.addEventListener('dd-document-update', (e) => {
      const model = this.#model;
      if (!model) return;
      const { fields } = (e as CustomEvent<{ fields: DocumentFields }>).detail;
      try {
        const op = documentOperation(model, this.#viewId, fields);
        if (op) this.#apply(op);
      } catch (error) {
        this.#flash((error as Error).message);
      }
    });
    // A predefined style's swatch: the selection gets its tag, or loses it when it has it.
    this.#inspector.addEventListener('dd-style-tag', (e) => {
      const { tag } = (e as CustomEvent<{ tag: string }>).detail;
      if (this.#viewId === undefined) return;
      const viewId = this.#viewId;
      const selection = this.#canvas.selection;
      this.#change(() => this.#session!.setStyleTag(viewId, selection, tag));
    });
    this.#inspector.addEventListener('dd-update-relationship', (e) => {
      const detail = (
        e as CustomEvent<{ relationship: ModelRelationship; name: string | undefined }>
      ).detail;
      const { relationship } = detail;
      let { name } = detail;
      // Outside a draw.io import the Style field is the line's own style block, which needs a name.
      const model = this.#model;
      const before = model?.relationships[relationship.id];
      let typed = relationship;
      let look: Readonly<Record<string, string>> | undefined;
      if (model && before && !keepsInlineLook(before)) {
        if (
          JSON.stringify(relationship.style ?? {}) !==
          JSON.stringify(withOwnLook(model, before).style ?? {})
        )
          look = wantedLook(undefined, relationship.style);
        // A line with no name, and none typed, gets the name a route would give it (from its
        // label, else its ends). A name typed is checked as typed.
        if (look && Object.keys(look).length > 0 && !name?.trim()) {
          if (isName(relationship.id)) {
            this.#flash('A styled line keeps its name: its look is the style block that names it');
            return;
          }
          name = this.#session?.lineName(relationship.id) || undefined;
        }
        const { style: _style, ...rest } = relationship;
        typed = { ...rest, ...(before.style !== undefined && { style: before.style }) };
      }
      // Clearing the style goes first, so that the name it needed may go with it.
      const clearing = look !== undefined && Object.keys(look).length === 0;
      if (clearing && model) {
        const own = ownStyleOperation(model, relationship.id, {});
        if (own) this.#apply(own);
      }
      let id: string | undefined;
      this.#change(() => {
        id = this.#session!.updateRelationship(typed, name).id;
      });
      const now = this.#model;
      if (look && !clearing && id !== undefined && now?.relationships[id]) {
        try {
          const own = ownStyleOperation(now, id, look);
          if (own) this.#apply(own);
        } catch (error) {
          this.#flash((error as Error).message);
        }
      }
      // A new name is a new id: keep the line selected under it.
      if (id !== undefined && id !== relationship.id) {
        this.#canvas.selection = { elements: [], relationships: [id] };
        this.#inspect();
      }
    });
    on<{ id: string; box: Box; freeform: boolean }>('dd-drop', ({ id, box, freeform }) =>
      this.#change(() => this.#session!.drop(this.#viewId!, id, box, freeform)),
    );
    on<{ id: string; parent: string; box: Box; freeform: boolean }>(
      'dd-reparent',
      ({ id, parent, box, freeform }) => {
        let after: string | undefined;
        this.#change(() => {
          after = this.#session!.reparent(
            this.#viewId!,
            id,
            parent || undefined,
            box,
            freeform,
          )?.id;
        });
        // The element stays selected under its new id (`edge.web` for `shop.web` moved into `edge`).
        if (after !== undefined) this.#canvas.selection = { elements: [after], relationships: [] };
        this.#inspect();
      },
    );
    on<{ ids: string[]; offset: Point }>('dd-move', ({ ids, offset }) =>
      this.#change(() => this.#session!.move(this.#viewId!, ids, offset)),
    );
    on<{ index: number; at: Point }>('dd-move-decoration', ({ index, at }) =>
      this.#change(() => this.#session!.moveDecoration(this.#viewId!, index, at)),
    );
    on<{ id: string; box: Box }>('dd-resize', ({ id, box }) =>
      this.#change(() => this.#session!.resize(this.#viewId!, id, box)),
    );
    on<{ id: string }>('dd-fit', ({ id }) => this.#fit([id]));
    on<{ id: string; degrees: number }>('dd-rotate', ({ id, degrees }) =>
      this.#change(() => this.#session!.rotate(this.#viewId!, id, degrees)),
    );
    on<{ id: string; points: Point[] }>('dd-reroute', ({ id, points }) =>
      this.#change(() => this.#session!.reroute(this.#viewId!, id, points)),
    );
    on<{ source: string; target: string }>('dd-connect', ({ source, target }) =>
      this.#change(() => this.#session!.connect(source, target)),
    );
    on<{ id: string; end: 'source' | 'target'; element: string }>(
      'dd-reconnect',
      ({ id, end, element }) => {
        let after: string | undefined;
        this.#change(() => {
          after = this.#session!.reconnect(id, end, element)?.id;
        });
        // The line stays selected under its new id (a derived id follows its endpoints).
        if (after !== undefined) this.#canvas.selection = { elements: [], relationships: [after] };
        this.#inspect();
      },
    );
    on<{ id: string; name: string }>('dd-rename', ({ id, name }) =>
      this.#apply({ type: 'renameElement', id, name }),
    );
    on<{ id: string; label?: string }>('dd-relabel', ({ id, label }) =>
      this.#apply({ type: 'setRelationshipLabel', id, label }),
    );
    on('dd-rename-element', () => {
      const { elements, relationships } = this.#canvas.selection;
      this.#askRenameElement(
        elements.length === 1 && relationships.length === 0 ? elements[0] : undefined,
      );
    });
    this.#text.addEventListener('dd-reveal', (e) =>
      this.#revealOnCanvas((e as CustomEvent<{ offset: number }>).detail.offset),
    );
    // The text's cursor and pointer point at what they are on, on the canvas.
    this.#text.addEventListener('dd-caret', (e) => {
      const { line, element } = this.#declaredAt(
        (e as CustomEvent<{ offset: number }>).detail.offset,
      );
      const id = line ?? element;
      this.#canvas.linked = id === undefined ? [] : [id];
    });
    this.#text.addEventListener('dd-hover', (e) => {
      const { offset } = (e as CustomEvent<{ offset: number | undefined }>).detail;
      this.#canvas.hovered = offset === undefined ? undefined : this.#elementNamedAt(offset);
    });
    this.#text.addEventListener('dd-rename-element', (e) => {
      const { offset } = (e as CustomEvent<{ offset: number }>).detail;
      this.#askRenameElement(this.#session?.elementAt(offset));
    });
    on<{ selection: Selection }>('dd-delete', ({ selection }) =>
      this.#change(() => this.#session!.remove(selection, this.#viewId)),
    );
    // Sequence views: a step picked on the canvas is the steps panel's row, and an edit made
    // there keeps the step it made selected in both.
    on<{ row: number | undefined }>('dd-step-select', ({ row }) => {
      this.#steps.selected = row;
    });
    on<{ gesture: StepGesture }>('dd-step', ({ gesture }) => {
      const scenario = this.#scenario();
      if (!this.#session || scenario === undefined) return;
      this.#change(() => {
        const result = this.#session!.editStepsOnCanvas(scenario, gesture);
        if (result.update === undefined) return;
        this.#steps.selected = result.row;
        this.#canvas.selectedStep = result.row;
      });
    });
    this.#steps.addEventListener('dd-step-choose', (e) => {
      this.#canvas.selectedStep = (e as CustomEvent<{ row: number }>).detail.row;
    });
    on<{ zoom: number }>('dd-zoom', ({ zoom }) => this.#showZoom(zoom));
    on('dd-undo', () => this.#text.undo());
    on('dd-redo', () => this.#text.redo());

    window.addEventListener('keydown', (e) => {
      if (this.presenting && !e.metaKey && !e.ctrlKey && !e.altKey) {
        // Presenting: Escape ends it; the arrows and Page Up and Down step through the views.
        const step =
          e.key === 'ArrowRight' || e.key === 'PageDown' || e.key === ' '
            ? 1
            : e.key === 'ArrowLeft' || e.key === 'PageUp'
              ? -1
              : 0;
        if (e.key === 'Escape') this.#present(false);
        else if (step && !(e.target as Element).closest?.('input, textarea')) {
          e.preventDefault();
          this.#stepView(step);
        }
        return;
      }
      if (
        e.key === 'A' &&
        e.shiftKey &&
        !e.metaKey &&
        !e.ctrlKey &&
        !e.altKey &&
        !isTyping(e.composedPath()[0])
      ) {
        // ⇧A opens Add shape with the keyboard in its search, as in Blender.
        e.preventDefault();
        this.#palette.open();
        return;
      }
      if (!(e.metaKey || e.ctrlKey)) return;
      if (e.altKey && e.code === 'KeyP' && !e.getModifierState('AltGraph')) {
        // ⌥⌘P / Ctrl+Alt+P starts or ends presentation mode.
        e.preventDefault();
        this.#present(!this.presenting);
        return;
      }
      if (e.altKey && e.code === 'Equal') {
        // ⌥⌘= / Ctrl+Alt+= sizes the selected elements to fit their content, as in the native apps.
        e.preventDefault();
        this.#fit();
        return;
      }
      // Not AltGr+B, which Windows reports as Ctrl+Alt and which types a character on some layouts.
      if (e.code === 'KeyB' && !e.shiftKey && !e.getModifierState('AltGraph')) {
        // ⌘B / Ctrl+B shows or hides the text pane, ⌥⌘B / Ctrl+Alt+B the properties panel, as
        // VS Code does its side bars and as the native apps' View menus do.
        e.preventDefault();
        this.#togglePane(e.altKey ? 'properties' : 'text');
        return;
      }
      // ⌘+ / ⌘- / ⌘0 (Ctrl elsewhere) zoom the canvas as the native apps' View menus do, not the page.
      if (!e.altKey && (e.key === '+' || e.key === '=' || e.key === '-' || e.key === '0')) {
        e.preventDefault();
        const canvas = this.#canvas;
        canvas.zoom =
          e.key === '0' ? 1 : e.key === '-' ? canvas.zoom / ZOOM_STEP : canvas.zoom * ZOOM_STEP;
        return;
      }
      if (e.key === "'") {
        // ⌘' / Ctrl+' shows or hides the grid, as in the native apps.
        e.preventDefault();
        const grid = readGrid();
        this.#setGrid({ ...grid, show: !grid.show });
        return;
      }
      if (e.shiftKey && !e.altKey && e.code === 'KeyH') {
        // ⇧⌘H / Ctrl+Shift+H zooms so that the whole diagram shows, as in the native apps (and
        // draw.io's Fit Window).
        e.preventDefault();
        this.#canvas.zoomToFit();
        return;
      }
      if (e.key.toLowerCase() === 's') {
        e.preventDefault();
        void this.#save(e.shiftKey);
      } else if (e.key.toLowerCase() === 'o') {
        e.preventDefault();
        void this.#open();
      }
    });
  }

  // ── Document ──

  /** Loads a new document: a fresh editor history, layouts and selection. */
  #load(text: string): void {
    this.#session?.dispose();
    const session = this.dd!.createSession(text);
    this.#session = session;
    // The session reports every change, whoever made it: typing, an undo, or a canvas gesture.
    session.on('change', (change) => this.#changed(change));
    session.on('libraries', () => this.#render());
    this.#canvas.selection = { elements: [], relationships: [] };
    this.#adopt(session.state());
    this.#text.load(text);
    this.#updateTitle();
    this.#fitPending = true;
    this.#render();
  }

  /**
   * Clear Canvas: the whole text becomes an empty diagram as one change in the shared undo
   * history. With unsaved changes it asks first.
   */
  #clearCanvas(): void {
    const action = clearAction(this.#text.text, this.#file?.saved);
    if (action === 'nothing') return;
    if (
      action === 'ask' &&
      !confirm(
        'Clear the canvas? Everything in this diagram is removed, including changes that are not saved. Undo brings it back.',
      )
    )
      return;
    this.#canvas.selection = { elements: [], relationships: [] };
    this.#text.replace(EMPTY_DIAGRAM, 'input.clear');
    this.#inspect();
  }

  /** Brings the session to the editor's text (after typing or an undo). */
  #sync(text: string): void {
    // After a canvas change the session is already at this text; after typing it is not, and
    // setting it reports the change.
    if (this.#session && text !== this.#synced) this.#session.setSource(text);
  }

  /** The session changed: take its state, and bring the editor along when a gesture made it. */
  #changed(change: SessionChange): void {
    const update = change.update;
    // Lines named for their routes stay selected under their names (before the inspector reads
    // the selection).
    if (update?.renamedLines?.length) {
      const renamed = new Map(update.renamedLines.map(({ from, to }) => [from, to]));
      const { elements, relationships } = this.#canvas.selection;
      this.#canvas.selection = {
        elements,
        relationships: relationships.map((id) => renamed.get(id) ?? id),
      };
    }
    this.#adopt(change.state);
    const before = this.#text.text;
    if (!update || update.source === before) return;
    // The editor follows the session as one transaction (it then reports the text we have).
    // A minimal change lights up the lines it wrote (a whole reformatted file would light up all).
    this.#text.applyEdits(
      update.edits.length ? update.edits : [{ from: 0, to: before.length, insert: update.source }],
      undefined,
      update.minimal && update.edits.length > 0,
    );
    if (!update.minimal) this.#flash('Reformatted the file to apply that change');
  }

  #adopt(state: SessionState): void {
    this.#model = state.model;
    this.#diagnostics = state.diagnostics;
    this.#views = state.views.map((v) => v.id);
    this.#synced = this.#session?.source;
    this.#inspect();
  }

  /**
   * The properties panel, always beside the canvas, shows the one selected element or
   * relationship, as the model has it now; with nothing selected, the document's theme and
   * styles; with several, a note saying so.
   */
  #inspect(): void {
    const { elements, relationships } = this.#canvas.selection;
    if (
      elements.length !== this.selection.elements ||
      relationships.length !== this.selection.relationships
    )
      this.selection = { elements: elements.length, relationships: relationships.length };
    const model = this.#model;
    const [line] = relationships;
    const relationship =
      line !== undefined && relationships.length === 1 && elements.length === 0
        ? model?.relationships[line]
        : undefined;
    if (relationship) {
      this.#inspector.factsHint = this.#session?.relationshipFactsHint(relationship.id) ?? '';
      this.#inspector.relationship = model ? withOwnLook(model, relationship) : relationship;
    } else {
      const id = elements.length === 1 && relationships.length === 0 ? elements[0] : undefined;
      const element = id === undefined ? undefined : model?.elements[id];
      this.#inspector.sharedStyles = model && element ? sharedStyles(model, element) : '';
      this.#inspector.factsHint = element
        ? (this.#session?.elementFactsHint(element.id) ?? '')
        : '';
      this.#inspector.factPickers = element
        ? (this.#session?.elementFactPickers(element.id) ?? [])
        : [];
      this.#inspector.port = element !== undefined && (this.#session?.isPort(element.id) ?? false);
      const inspected = model && element ? withOwnLook(model, element) : element;
      // A bodyFill the element already has stays in view, so it can be seen and cleared.
      this.#inspector.body =
        element !== undefined &&
        ((this.#session?.takesBodyFill(element.id) ?? false) ||
          inspected?.style?.['bodyFill'] !== undefined);
      this.#inspector.element = inspected;
    }
    const selected = elements.length + relationships.length;
    const shown = selected === 1 ? (elements[0] ?? relationships[0]) : undefined;
    this.#inspector.drawn = shown === undefined ? {} : this.#canvas.drawnStyle(shown);
    this.#inspector.swatches =
      shown !== undefined && this.#viewId !== undefined && this.#session
        ? this.#session.styleSwatches(this.#viewId, { elements, relationships })
        : [];
    const choices = this.#choices();
    this.#inspector.choices = choices;
    this.#stylePanel.themes = (model?.themes ?? []).map((t) => t.name);
    this.#stylePanel.notations = this.#libraryNotations;
    this.#stylePanel.selectors = selectorChoices(choices);
    const view = this.#viewId === undefined ? undefined : model?.views[this.#viewId];
    this.#stylePanel.view = view && {
      id: view.id,
      layout: this.#rendered?.algorithm ?? view.layout.algorithm,
      direction: view.layout.direction,
    };
    this.#stylePanel.fields =
      model && selected === 0 ? documentFields(model, this.#viewId) : undefined;
    // A view of a scenario shows its steps below, whatever is selected.
    const scenario = this.#scenario();
    if (scenario !== undefined && this.#session) {
      const panel = this.#session.scenarioSteps(scenario);
      this.#steps.templates = panel.templates;
      this.#steps.rows = panel.rows;
    } else {
      this.#steps.rows = undefined;
    }
    this.note =
      !this.#inspector.hidden || !this.#stylePanel.hidden || (selected === 0 && !this.#steps.hidden)
        ? undefined
        : selected > 1
          ? `${selected} items selected. Select one element or relationship to edit its properties.`
          : 'Nothing to edit here.';
  }

  /** The scenario the current view draws, if it draws one. */
  #scenario(): string | undefined {
    return this.#viewId === undefined ? undefined : this.#model?.views[this.#viewId]?.scenario;
  }

  /** A steps panel edit, as one undo step: the error to show, or undefined when it applied. */
  #editSteps(edit: StepEdit, row: number | undefined, text: string): string | undefined {
    const scenario = this.#scenario();
    if (!this.#session || scenario === undefined) return 'This view draws no scenario';
    try {
      const result = this.#session.editSteps(scenario, edit, row, text);
      this.#steps.selected = result.row;
      this.#canvas.selectedStep = result.row;
      return undefined;
    } catch (error) {
      return (error as Error).message;
    }
  }

  /** What the inspector's pickers offer; the libraries' items are asked for when they change. */
  #choices(): FieldChoices {
    const model = this.#model;
    const libraries = JSON.stringify(model?.libraries ?? []);
    if (this.dd && model && libraries !== this.#paletteFor) {
      this.#paletteFor = libraries;
      try {
        const palette = this.dd.palette(model);
        this.#libraryItems = palette.items;
        this.#libraryRelationshipKinds = palette.relationshipKinds;
        this.#libraryNotations = palette.notations ?? [];
      } catch {
        this.#libraryItems = [];
        this.#libraryRelationshipKinds = [];
        this.#libraryNotations = [];
      }
    }
    return fieldChoices(model, this.#libraryItems, this.#libraryRelationshipKinds);
  }

  /** An inspector edit: the element's own properties and the style blocks that apply to it, as one undo step. */
  #updateElement(typedElement: ModelElement, typedStyles: string): void {
    const model = this.#model;
    const before = model?.elements[typedElement.id];
    if (!model || !before) return;
    // Outside a draw.io import the Shape and Style fields are the element's own style block,
    // written after the rest, and only when one of them was edited.
    let element = typedElement;
    let look: Readonly<Record<string, string>> | undefined;
    if (!keepsInlineLook(before)) {
      const shown = withOwnLook(model, before);
      if (
        element.shape !== shown.shape ||
        JSON.stringify(element.style ?? {}) !== JSON.stringify(shown.style ?? {})
      )
        look = wantedLook(element.shape, element.style);
      const { shape: _shape, style: _style, ...rest } = element;
      element = {
        ...rest,
        ...(before.shape !== undefined && { shape: before.shape }),
        ...(before.style !== undefined && { style: before.style }),
      };
    }
    // A value written for a fact that names an element (picked, or typed) is marked as one, as
    // the native apps' update does, so the text writes the shortest name that reaches it.
    if (this.#session) {
      try {
        element = this.#session.markElementFacts(element);
      } catch (error) {
        // An element the core cannot read back: apply refuses it below, with the reason.
        if (!(error instanceof DiaDrawError)) throw error;
      }
    }
    const operations: Operation[] = [];
    if (JSON.stringify(element) !== JSON.stringify(before))
      operations.push({ type: 'updateElement', element });
    // Shared styles only when that field was edited, so a kind or tag change alone never touches them.
    if (typedStyles !== sharedStyles(model, before)) {
      try {
        const op = sharedStylesOperation(model, element, typedStyles);
        if (op) operations.push(op);
      } catch (error) {
        this.#flash((error as Error).message);
        return;
      }
    }
    const sharedEdited = operations.some((o) => o.type !== 'updateElement');
    let own: Operation | undefined;
    try {
      // The element's own edit leaves the blocks as they are, so its block's index holds; after
      // a Shared styles edit it is computed against the blocks that edit left, below.
      if (look && !sharedEdited) own = ownStyleOperation(model, element.id, look);
    } catch (error) {
      this.#flash((error as Error).message);
      return;
    }
    if (own) operations.push(own);
    if (operations.length > 0)
      this.#apply(operations.length === 1 ? operations[0]! : { type: 'batch', operations });
    const now = this.#model;
    if (look && sharedEdited && now && now.elements[element.id]) {
      try {
        const after = ownStyleOperation(now, element.id, look);
        if (after) this.#apply(after);
      } catch (error) {
        this.#flash((error as Error).message);
      }
    }
  }

  /** Runs a session change; the editor follows through the session's `change` event. */
  /** Sizes elements (by default the selected ones) to fit their content in the current view. */
  #fit(ids: readonly string[] = this.#canvas.selection.elements): void {
    if (!this.#session || this.#viewId === undefined || ids.length === 0) return;
    this.#change(() => this.#session!.fit(this.#viewId!, [...ids]));
  }

  /**
   * Draw as Connectors: asks for the label of the selected line's connectors, starting from the one
   * it has or a free one; an empty label draws it as a line again (the native apps' Draw as Line).
   */
  #askConnectors(): void {
    const { elements, relationships } = this.#canvas.selection;
    const [line] = relationships;
    const session = this.#session;
    const view = this.#viewId;
    if (
      !session ||
      view === undefined ||
      line === undefined ||
      relationships.length !== 1 ||
      elements.length !== 0
    ) {
      this.#flash('Select one line to draw it as connectors');
      return;
    }
    const label = prompt(
      "Label of the line's connectors, such as A (empty draws it as a line again):",
      session.connectorLabel(view, line) ?? session.freeConnectorLabel(view),
    );
    if (label === null) return;
    this.#change(() =>
      label.trim() === ''
        ? session.drawAsLine(view, line)
        : session.drawAsConnectors(view, line, label.trim()),
    );
  }

  #change(run: () => void): void {
    try {
      run();
    } catch (error) {
      if (error instanceof DiaDrawError) this.#flash(error.message);
      else throw error;
    }
  }

  #apply(operation: Operation): void {
    this.#change(() => this.#session!.apply(operation));
  }

  #addElement(kind: string): void {
    const view = this.#viewId === undefined ? undefined : this.#model?.views[this.#viewId];
    // A row (an ER attribute) goes into the one selected table or row (an entity); anything else
    // into the view's scope.
    const { elements } = this.#canvas.selection;
    const parent =
      (elements.length === 1 && this.#viewId !== undefined
        ? this.#session!.rowParent(this.#viewId, kind, elements[0])
        : undefined) ?? view?.scope;
    let created: string | undefined;
    this.#change(() => {
      created = this.#session!.create(kind, parent === undefined ? {} : { parent }).id;
    });
    if (created) this.#canvas.selection = { elements: [created], relationships: [] };
    this.#inspect();
  }

  /** Add Port: a port on the one selected element, selected in its place. */
  #addPort(): void {
    const { elements } = this.#canvas.selection;
    const owner = elements.length === 1 ? elements[0] : undefined;
    if (owner === undefined) {
      this.#flash('Select one element to add a port to it');
      return;
    }
    let created: string | undefined;
    this.#change(() => {
      created = this.#session!.create('port', { parent: owner }).id;
    });
    if (created) this.#canvas.selection = { elements: [created], relationships: [] };
    this.#inspect();
  }

  /**
   * Adds an element of a built-in library's kind (`flowchart:loop`) under the alias the document
   * uses for the library, adding its `use` line first when it has none (`use "flowchart@^1" as fc`).
   */
  #addLibraryKind(value: string): void {
    const [name = '', id = ''] = value.split(':');
    const info = this.#addLibraries.get(name);
    if (!info || !this.#session) return;
    let alias = this.#model?.libraries?.find((u) => u.name === name)?.alias;
    if (!alias) {
      const free = this.#session.newLibraryAlias(name);
      this.#apply({
        type: 'useLibrary',
        use: { name, range: `^${info.version.split('.')[0]}`, alias: free },
      });
      if (!this.#model?.libraries?.some((u) => u.alias === free)) return; // refused
      alias = free;
      // Two steps here (the WASM session has no create operation to batch with the use line):
      // the use goes away again when the element is refused.
      const before = Object.keys(this.#model?.elements ?? {}).length;
      this.#addElement(`${alias}:${id}`);
      if (Object.keys(this.#model?.elements ?? {}).length === before)
        this.#apply({ type: 'unuseLibrary', alias: free });
      return;
    }
    this.#addElement(`${alias}:${id}`);
  }

  /**
   * Open Inside: shows what the one selected element holds in a view of it, adding one when there
   * is none, in which Add then makes children of it.
   */
  #openInside(): void {
    const session = this.#session;
    const { elements } = this.#canvas.selection;
    const element = elements.length === 1 ? elements[0] : undefined;
    if (!session) return;
    if (element === undefined) {
      this.#flash('Select one element to open what it holds');
      return;
    }
    const { view, exists } = insideView(this.#model, element);
    let opened = exists;
    if (!exists)
      this.#change(() => {
        session.addView(view, element);
        opened = true;
      });
    if (opened) this.#viewId = view;
    this.#render();
  }

  /**
   * Renames an element (its id) and every reference to it; the canvas keeps it selected under
   * its new id. Returns the id afterwards, or undefined when the rename was refused.
   */
  #renameElement(id: string, to: string): string | undefined {
    let renamed: string | undefined;
    this.#change(() => {
      renamed = this.#session!.renameElement(id, to).id;
    });
    if (renamed !== undefined && renamed !== id) {
      const selection = this.#canvas.selection;
      const relationships = this.#model?.relationships ?? {};
      this.#canvas.selection = {
        elements: selection.elements.map((e) =>
          e === id || e.startsWith(`${id}.`) ? renamed + e.slice(id.length) : e,
        ),
        // A line whose id is derived from its ends gets a new id with them.
        relationships: selection.relationships.filter((r) => r in relationships),
      };
      this.#inspect();
    }
    return renamed;
  }

  /**
   * Rename Element (F2): asks for a new name for the element named at the text cursor, or the one
   * selected on the canvas, then renames it everywhere.
   */
  #askRenameElement(id: string | undefined): void {
    if (id === undefined || !this.#model?.elements[id]) {
      this.#flash("Put the cursor on an element's name, or select one element, to rename it");
      return;
    }
    const to = prompt(
      `Rename ${id} to (letters, digits and _):`,
      id.slice(id.lastIndexOf('.') + 1),
    );
    if (to !== null) this.#renameElement(id, to);
  }

  /** New, Rename or Remove View: asks for a name where one is needed, then edits the text. */
  #viewAction(action: 'new' | 'rename' | 'remove', given?: string): void {
    const session = this.#session;
    const current = this.#viewId;
    if (!session || current === undefined) return;
    let name: string | null = given ?? null;
    if (action !== 'remove' && name === null) {
      name = prompt(
        action === 'new' ? 'New view name (letters, digits and _):' : 'Rename the view to:',
        action === 'new' ? session.freshViewId() : current,
      );
      if (name === null) return;
    }
    let applied = false;
    this.#change(() => {
      const scope = this.#model?.views[current]?.scope;
      if (action === 'new') session.addView(name!, scope);
      else if (action === 'rename') session.renameView(current, name!);
      else session.removeView(current);
      applied = true;
    });
    // Show the new or renamed view (the core trims the name); after a removal #render moves to
    // the first view left.
    if (applied && name !== null) this.#viewId = name.trim();
    this.#render();
  }

  /** The source map of the current text, parsed once per text. */
  #sourceMap(): SourceMap | undefined {
    if (!this.dd) return undefined;
    const text = this.#text.text;
    if (this.#mapped?.text !== text) this.#mapped = { text, map: this.dd.parse(text).sourceMap };
    return this.#mapped.map;
  }

  /**
   * What the text declares at `offset`: the innermost line declared there, else the innermost
   * element, else the view.
   */
  #declaredAt(offset: number): {
    line?: string | undefined;
    element?: string | undefined;
    view?: string | undefined;
  } {
    const map = this.#sourceMap();
    if (!map) return {};
    const holds = (s: { from: number; to: number }) => s.from <= offset && offset <= s.to;
    const innermost = <T extends { decl: { from: number; to: number } }>(
      entries: [string, T][],
    ): string | undefined =>
      entries
        .filter(([, e]) => holds(e.decl))
        .sort(([, a], [, b]) => a.decl.to - a.decl.from - (b.decl.to - b.decl.from))[0]?.[0];
    const line = innermost(Object.entries(map.relationships));
    if (line !== undefined) return { line };
    const element = innermost(Object.entries(map.elements));
    if (element !== undefined) return { element };
    return { view: innermost(Object.entries(map.views)) };
  }

  /**
   * The element whose name the text has at `offset`: its declaration's name, or a reference to it
   * (its id, or a name that only one element's id ends with).
   */
  #elementNamedAt(offset: number): string | undefined {
    const map = this.#sourceMap();
    const model = this.#model;
    if (!map || !model) return undefined;
    for (const [id, e] of Object.entries(map.elements))
      if (e.name.from <= offset && offset <= e.name.to) return id;
    const text = this.#text.text;
    const word = /[\w.-]/;
    let from = offset;
    let to = offset;
    while (from > 0 && word.test(text[from - 1]!)) from--;
    while (to < text.length && word.test(text[to]!)) to++;
    const name = text.slice(from, to).replace(/^\.+|\.+$/g, '');
    if (!name) return undefined;
    if (model.elements[name]) return name;
    const ends = Object.keys(model.elements).filter((id) => id.endsWith(`.${name}`));
    return ends.length === 1 ? ends[0] : undefined;
  }

  /**
   * Selecting on the canvas marks the selection's declarations in the text, and one element moves
   * the text cursor to its name.
   */
  #reveal(selection: Selection): void {
    const map = this.#sourceMap();
    if (!map) return;
    const decorations =
      this.#viewId === undefined ? undefined : map.views[this.#viewId]?.decorations;
    this.#text.link([
      ...selection.elements.flatMap((id) => {
        const e = map.elements[id];
        // The declaration's head, not its body's children.
        return e ? [{ from: e.decl.from, to: e.body ? e.body.from : e.decl.to }] : [];
      }),
      ...selection.relationships.flatMap((id) => map.relationships[id]?.decl ?? []),
      ...(selection.groups ?? []).flatMap((id) => {
        const g = map.groups[id];
        return g ? [{ from: g.decl.from, to: g.body.from }] : [];
      }),
      ...(selection.decorations ?? []).flatMap((i) => decorations?.[i] ?? []),
    ]);
    const id = selection.elements.length === 1 ? selection.elements[0] : undefined;
    const span = id === undefined ? undefined : map.elements[id];
    if (span) {
      this.#text.select(span.name.from, span.name.to);
      return;
    }
    // Only a decoration: its line.
    const line =
      !selection.elements.length && !selection.groups?.length && selection.decorations?.length === 1
        ? decorations?.[selection.decorations[0]!]
        : undefined;
    if (line) {
      this.#text.select(line.from, line.to);
      return;
    }
    // Only a group: its head (`group "Backend"`), up to its body's brace.
    const only = selection.groups?.length === 1 && !selection.elements.length;
    const group = only ? map.groups[selection.groups![0]!] : undefined;
    if (!group) return;
    const text = this.#text.text;
    let to = group.body.from;
    while (to > group.decl.from && /[ \t]/.test(text[to - 1]!)) to--;
    this.#text.select(group.decl.from, to);
  }

  /**
   * Reveal on Canvas: selects what the text declares at `offset` on the canvas and scrolls it into
   * sight: the element (the innermost one) or the line declared there, or the view, which is shown.
   */
  #revealOnCanvas(offset: number): void {
    const { line, element, view } = this.#declaredAt(offset);
    const id = line ?? element;
    if (id === undefined) {
      if (view !== undefined && this.#views.includes(view)) this.#showView(view);
      else this.#flash('Nothing on the canvas is declared there');
      return;
    }
    const drawn = this.#rendered;
    if (drawn && !(element ? drawn.nodes[id] : drawn.ends[id])) {
      this.#flash(`${id} is not in this view`);
      return;
    }
    this.#canvas.selection = line
      ? { elements: [], relationships: [line] }
      : { elements: [element!], relationships: [] };
    this.#canvas.scrollToItem(id);
    this.#inspect();
    this.#canvas.focus();
  }

  // ── Rendering ──

  #render(): void {
    const session = this.#session;
    if (!session) return;
    const views = this.#views;
    if (this.#viewId === undefined || !views.includes(this.#viewId)) this.#viewId = views[0];
    // With one view, the picker has nothing to choose between and Remove is off: a document keeps one.
    if (views !== this.views) this.views = views;
    // The picker shows the view drawn once its options are there (`updated`).
    this.requestUpdate();
    let layoutError: string | undefined;
    if (this.#viewId !== undefined) {
      try {
        this.#rendered = session.render(this.#viewId);
      } catch (error) {
        layoutError = error instanceof Error ? error.message : String(error);
      }
    }
    this.#canvas.view = this.#rendered;
    // A diagram just opened, or a view just chosen, shows whole: zoomed out when it is larger than
    // the canvas, at 100% otherwise (and centred, by the canvas).
    if (this.#fitPending && this.#rendered) {
      this.#fitPending = false;
      requestAnimationFrame(() => this.#canvas.zoomToFit(this.presenting ? Infinity : 1));
    }
    this.#showMessages(layoutError);
    this.#inspect();
  }

  #showMessages(layoutError?: string): void {
    this.messages = {
      errors: this.#diagnostics.filter((d) => d.severity === 'error'),
      layoutError,
      ignoredHints: this.#rendered?.ignoredHints.length ?? 0,
    };
  }

  #messagesTemplate() {
    const { errors, layoutError, ignoredHints } = this.messages;
    const first = errors[0];
    return html`${
      first
        ? html`<p class="error" role="alert">
            ${errors.length} error${errors.length > 1 ? 's' : ''}, first on line ${first.line}:
            ${first.message}. The diagram shows what could be read.
          </p>`
        : nothing
    }${layoutError ? html`<p class="error">Layout failed: ${layoutError}</p>` : nothing}${
      ignoredHints > 0
        ? html`<p class="warning">
            ${ignoredHints} layout hint${ignoredHints > 1 ? 's' : ''} could not be honoured.
          </p>`
        : nothing
    }`;
  }

  /** What the last import could not carry over, until dismissed. */
  #reportTemplate() {
    const r = this.report;
    if (!r || (r.dropped.length === 0 && r.notes.length === 0)) return nothing;
    return html`<details class="report">
      <summary>
        Imported ${r.file}: ${r.dropped.length} item${r.dropped.length === 1 ? '' : 's'} not carried
        over <button type="button" data-dismiss @click=${this.#dismissReport}>Dismiss</button>
      </summary>
      <ul>
        ${r.dropped.map(
          (d) => html`<li>${d.line === undefined ? '' : `line ${d.line}: `}${d.message}</li>`,
        )}${r.notes.map((n) => html`<li>${n}</li>`)}
      </ul>
    </details>`;
  }

  #dismissReport(e: Event): void {
    e.preventDefault();
    this.report = undefined;
  }

  protected override render() {
    const view = this.#viewId;
    const one = this.selection.elements === 1 && this.selection.relationships === 0;
    const line = this.selection.relationships === 1 && this.selection.elements === 0;
    return html`<header class="menubar">
        <h1>DiaDraw<small class="app-version" title="DiaDraw version">${this.version}</small></h1>
        <nav class="menus" aria-label="Menu">
          ${menuButton('file', 'File')} ${menuButton('edit', 'Edit')} ${menuButton('view', 'View')}
          ${menuButton('help', 'Help')}
        </nav>
        <span class="file-name" title=${this.fileTitle}>${this.fileLabel}</span>
        <span class="status" role="status" id=${STATUS_ID}>${this.status}</span>
        <span class="quick">
          <button
            type="button"
            class="tool icon-only"
            data-action="text-pane"
            aria-pressed=${String(this.panes.text)}
            title="Show or hide the source (⌘B)"
            aria-label="Source pane"
          >
            ${i('source-pane')}
          </button>
          <button
            type="button"
            class="tool icon-only"
            data-action="properties-panel"
            aria-pressed=${String(this.panes.properties)}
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
        <div class="menu" role="menu" data-menu-for="file" aria-label="File" hidden>
          ${item('open', 'Open…', { id: 'open', key: '⌘O' })}
          ${item('save', 'Save', { id: 'save', key: '⌘S' })}
          ${item('storage', 'Storage…', {
            id: 'storage',
            title: 'Open or save diagrams in this browser, Google Drive or OneDrive',
          })}
          <hr />
          ${item('import', 'Import…', {
            id: 'import',
            title: 'Import Mermaid, PlantUML, Structurizr, draw.io, BPMN, DMN or CMMN',
          })}
          <hr />
          ${submenuItem('export', 'Export')}
        </div>
        <div class="menu" role="menu" data-menu-for="export" aria-label="Export" hidden>
          ${item('export', 'SVG', { value: 'svg', title: 'Export the view as SVG' })}
          ${item('export', 'PNG', { value: 'png', title: 'Export the view as PNG' })}
          ${item('export', 'draw.io', {
            value: 'drawio',
            title: 'Export all views as a draw.io file',
          })}
          ${item('export', 'BPMN', { value: 'bpmn', title: 'Export all views as BPMN 2.0' })}
        </div>
        <div class="menu" role="menu" data-menu-for="edit" aria-label="Edit" hidden>
          ${item('undo', 'Undo', { id: 'undo', key: '⌘Z' })}
          ${item('redo', 'Redo', { id: 'redo', key: '⇧⌘Z' })}
          <hr />
          ${item('add-shape', 'Add shape…', { key: '⇧A', icon: 'plus' })}
          <hr />
          ${item('fit', 'Fit to content', {
            id: 'fit',
            key: '⌥⌘=',
            title: 'Size the selected elements to fit their content',
            disabled: this.selection.elements === 0,
          })}
          ${item('connectors', 'Connectors…', {
            id: 'connectors',
            title: 'Draw the selected line as a pair of labelled connectors, or as a line again',
            disabled: !line,
          })}
          ${item('open-inside', 'Open inside', {
            id: 'open-inside',
            title: 'Open the view that shows what the selected element holds',
            disabled: !one,
          })}
          ${item('add-port', 'Add port', {
            id: 'add-port',
            title: 'Add a port to the selected element, drawn on its edge',
            disabled: !one,
          })}
          <hr />
          ${item('clear', 'Clear canvas', {
            id: 'clear',
            title: 'Start again from an empty diagram (Undo brings it back)',
          })}
        </div>
        <div class="menu" role="menu" data-menu-for="view" aria-label="View" hidden>
          ${check('text-pane', 'Source', this.panes.text, '⌘B')}
          ${check('properties-panel', 'Properties', this.panes.properties, '⌥⌘B')}
          <hr />
          ${check('grid', 'Grid', this.grid.show, "⌘'")}
          <button
            type="button"
            role="menuitem"
            id=${GRID_SIZE_ID}
            data-menu="grid-sizes"
            data-choice="grid-size"
            data-value=${String(this.grid.size)}
            aria-haspopup="menu"
            aria-expanded="false"
            title="Grid size (choosing one shows the grid)"
          >
            <span class="check"></span><span class="text">Grid size</span
            ><span class="key">${this.grid.size} ›</span>
          </button>
          <hr />
          ${item('zoom-in', 'Zoom in', { key: '⌘+', disabled: this.zoom >= MAX_ZOOM })}
          ${item('zoom-out', 'Zoom out', { key: '⌘−', disabled: this.zoom <= MIN_ZOOM })}
          ${item('zoom-actual', 'Actual size', { key: '⌘0' })}
          ${item('zoom-fit', 'Fit view', { key: '⇧⌘H' })}
          <hr />
          ${item('present', 'Presentation mode', { key: '⌥⌘P', icon: 'present' })}
        </div>
        <div class="menu" role="menu" data-menu-for="grid-sizes" aria-label="Grid size" hidden>
          ${gridSizes(this.grid.size).map((n) =>
            radio('grid-size', String(n), String(n), n === this.grid.size),
          )}
        </div>
        <div class="menu" role="menu" data-menu-for="help" aria-label="Help" hidden>
          ${helpItem('concepts')} ${helpItem('tutorial')} ${submenuItem('examples', 'Examples')}
          <hr />
          ${helpItem('language')} ${helpItem('guide')} ${helpItem('libraries')}
          ${item('help', 'Mouse and keyboard', {
            id: 'help',
            title: 'What the canvas does with the mouse and the keyboard',
          })}
          <hr />
          ${item('report-bug', 'Report a bug', {
            id: 'report-bug',
            title: 'Report a bug (opens a form on GitHub)',
          })}
          ${item('feedback', 'Give feedback', {
            id: 'feedback',
            title: 'Send an idea, a wish or anything that could be easier (opens a form on GitHub)',
          })}
          <hr />
          ${item('about', 'About DiaDraw', {
            id: 'about',
            title: 'Version, licence and the open-source software DiaDraw uses',
          })}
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
      </header>
      <section class="panes">
        <dd-text></dd-text>
        <div
          class="splitter"
          role="separator"
          aria-orientation="vertical"
          aria-label="Resize the text pane"
          tabindex="0"
          data-splitter="text"
        ></div>
        <div class="canvas-pane">
          <div class="canvas-row">
            <div class="canvas-column">
              <div class="toolbar" role="toolbar" aria-label="Canvas">
                <button
                  type="button"
                  class="tool"
                  data-action="undo"
                  title="Undo (⌘Z)"
                  ?disabled=${!this.history.undo}
                >
                  ${i('undo')}<span class="label">Undo</span>
                </button>
                <button
                  type="button"
                  class="tool"
                  data-action="redo"
                  title="Redo (⇧⌘Z)"
                  ?disabled=${!this.history.redo}
                >
                  ${i('redo')}<span class="label">Redo</span>
                </button>
                <span class="separator"></span>
                <dd-palette></dd-palette>
                <span class="contextual" ?hidden=${this.selection.elements === 0 && !line}>
                  <span class="separator"></span>
                  <button
                    type="button"
                    class="tool"
                    data-action="fit"
                    title="Size the selected elements to fit their content (⌥⌘=)"
                    ?hidden=${this.selection.elements === 0}
                  >
                    ${i('fit')}<span class="label">Fit to content</span>
                  </button>
                  <button
                    type="button"
                    class="tool"
                    data-action="add-port"
                    title="Add a port to the selected element, drawn on its edge"
                    ?hidden=${!one}
                  >
                    ${i('port')}<span class="label">Add port</span>
                  </button>
                  <button
                    type="button"
                    class="tool"
                    data-action="connectors"
                    title="Draw the selected line as a pair of labelled connectors, or as a line again"
                    ?hidden=${!line}
                  >
                    ${i('connectors')}<span class="label">Connectors…</span>
                  </button>
                </span>
                <span class="spacer"></span>
                <span class="view-picker">
                  <button
                    type="button"
                    class="view-name"
                    id=${VIEWS_ID}
                    data-menu="views"
                    data-align="end"
                    data-choice="view"
                    data-value=${view ?? ''}
                    aria-haspopup="menu"
                    aria-expanded="false"
                    title="The view shown: pick another, or add, rename or remove one"
                  >
                    ${view ?? 'no view'}
                  </button>
                  <button
                    type="button"
                    class="view-more"
                    id=${VIEW_ACTIONS_ID}
                    data-menu="views"
                    data-align="end"
                    data-choice="view-action"
                    aria-haspopup="menu"
                    aria-expanded="false"
                    aria-label="View actions"
                    title="Add, rename or remove views"
                  >
                    ${i('chevron')}
                  </button>
                </span>
                <div class="menu" role="menu" data-menu-for="views" aria-label="Views" hidden>
                  ${this.views.map((v) => radio('view', v, v, v === view))}
                  <hr />
                  ${item('view-action', 'New view…', { value: 'new', icon: 'plus' })}
                  ${item('view-action', 'Rename view…', { value: 'rename' })}
                  ${item('view-action', 'Remove view', {
                    value: 'remove',
                    disabled: this.views.length <= 1,
                    danger: true,
                  })}
                </div>
              </div>
              <div class="report-slot">${this.#reportTemplate()}</div>
              <div class="messages">${this.#messagesTemplate()}</div>
              <div class="canvas-stage">
                <dd-canvas id=${CANVAS_ID}></dd-canvas>
                <div class="zoom-control" role="group" aria-label="Zoom">
                  <button
                    type="button"
                    data-action="zoom-out"
                    id=${actionId('zoom-out')}
                    title="Zoom out (⌘−)"
                    aria-label="Zoom out"
                    ?disabled=${this.zoom <= MIN_ZOOM}
                  >
                    ${i('minus')}
                  </button>
                  <button
                    type="button"
                    class="zoom-level"
                    data-action="zoom-actual"
                    id=${actionId('zoom-actual')}
                    title="Actual size (⌘0)"
                  >
                    ${zoomLabel(this.zoom)}
                  </button>
                  <button
                    type="button"
                    data-action="zoom-in"
                    id=${actionId('zoom-in')}
                    title="Zoom in (⌘+)"
                    aria-label="Zoom in"
                    ?disabled=${this.zoom >= MAX_ZOOM}
                  >
                    ${i('plus')}
                  </button>
                  <button
                    type="button"
                    class="zoom-fit"
                    data-action="zoom-fit"
                    id=${actionId('zoom-fit')}
                    title="Zoom so the whole diagram shows (⇧⌘H)"
                  >
                    Fit view
                  </button>
                </div>
                ${this.presenting ? this.#presentationBar() : nothing}
              </div>
            </div>
            <div
              class="splitter"
              role="separator"
              aria-orientation="vertical"
              aria-label="Resize the properties panel"
              tabindex="0"
              data-splitter="properties"
            ></div>
            <aside class="properties">
              <dd-inspector id=${INSPECTOR_ID}></dd-inspector>
              <dd-style-panel id=${STYLES_ID}></dd-style-panel>
              <p class="properties-note" ?hidden=${this.note === undefined}>${this.note}</p>
              <dd-steps hidden id=${STEPS_ID}></dd-steps>
            </aside>
          </div>
          <dd-storage></dd-storage>
          <dd-about></dd-about>
          <dd-import></dd-import>
          <dd-help></dd-help>
        </div>
      </section>`;
  }

  /** Shows another view, fitted to the canvas. */
  #showView(id: string): void {
    if (id === this.#viewId) return;
    this.#viewId = id;
    this.#fitPending = true;
    this.#render();
  }

  /** Shows the view `step` places after the current one (before it when negative), wrapping. */
  #stepView(step: number): void {
    const views = this.#views;
    if (views.length < 2 || !step) return;
    const at = Math.max(0, views.indexOf(this.#viewId ?? ''));
    this.#showView(views[(at + step + views.length) % views.length]!);
  }

  /**
   * Starts or ends presentation mode: the canvas alone, the window full screen where the browser
   * allows it, the drawing fitted to the screen. Leaving full screen (Escape) ends it too.
   */
  #present(on: boolean): void {
    if (on === this.presenting) return;
    this.presenting = on;
    this.classList.toggle('presenting', on);
    const fit = () => this.#canvas.zoomToFit(on ? Infinity : 1);
    if (on) {
      this.#canvas.selection = { elements: [], relationships: [] };
      this.#inspect();
      document.documentElement.requestFullscreen?.().catch(() => {});
      const ended = () => {
        if (document.fullscreenElement) {
          fit();
          return;
        }
        document.removeEventListener('fullscreenchange', ended);
        this.#present(false);
      };
      document.addEventListener('fullscreenchange', ended);
      this.#canvas.focus();
    } else if (document.fullscreenElement) {
      void document.exitFullscreen().catch(() => {});
    }
    // Once the panels have gone or come back.
    void this.updateComplete.then(() => requestAnimationFrame(fit));
  }

  /** Presentation mode's bar: the view, steps through the views, and the way out. */
  #presentationBar() {
    const views = this.views;
    const at = views.indexOf(this.#viewId ?? '');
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
        >${this.#viewId ?? ''}${views.length > 1 ? html` <small>${at + 1} / ${views.length}</small>` : nothing}</span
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
  }

  /** Choosing a size is asking for the grid. */
  #pickGridSize(value: string): void {
    this.#setGrid({ show: true, size: Number(value) });
  }

  // ── Files, sharing, export ──

  #updateTitle(): void {
    this.history = this.#text.history;
    const file = this.#file;
    const dirty = file !== undefined && this.#text.text !== file.saved;
    const stored = this.#stored;
    const where = stored && this.#locationOf(stored.location);
    const place = where ? (where.id === 'browser' ? 'this browser' : where.label) : '';
    this.fileLabel = file
      ? ` · ${file.name}${place ? ` (in ${place})` : ''}${dirty ? ' •' : ''}`
      : '';
    this.fileTitle = place ? `Saved in ${place}; ⌘S saves it there` : '';
    // Every change of text or file ends here: keep the working copy for the next visit.
    this.#scheduleDraft();
  }

  #flash(text: string): void {
    this.status = text;
    clearTimeout(this.#statusTimer);
    this.#statusTimer = setTimeout(() => (this.status = ''), 2500);
  }

  async #open(): Promise<void> {
    const opened = await openFile(['.draw']);
    if (!opened) return;
    this.#file = {
      name: opened.name,
      saved: opened.text,
      ...(opened.handle && { handle: opened.handle }),
    };
    this.#watchFile();
    history.replaceState(null, '', location.pathname);
    this.#viewId = undefined;
    this.report = undefined;
    this.#load(opened.text);
  }

  /** Imports a file; `drawioProperties` `drop` leaves out the `drawio.*` properties but `drawio.id`. */
  async #import(drawioProperties: 'keep' | 'drop'): Promise<void> {
    const dd = this.dd;
    if (!dd) return;
    const opened = await openFile([
      '.mmd',
      '.mermaid',
      '.puml',
      '.plantuml',
      '.dsl',
      '.json',
      '.drawio',
      '.xml',
      '.svg',
      '.png',
      '.vsdx',
      '.bpmn',
      '.dmn',
      '.cmmn',
    ]);
    if (!opened) return;
    // draw.io's stencils import as icon boxes: the web app does not ship the drawio-* sets.
    const binary = /\.(png|svg|vsdx)$/i.test(opened.name);
    try {
      const { source, report } = dd.importDiagram(
        binary ? opened.bytes : opened.text,
        opened.name,
        { drawioProperties },
      );
      this.#file = { name: opened.name.replace(/\.[^.]+$/, '.draw'), saved: '' };
      this.#watchFile();
      this.report = { ...report, file: opened.name };
      this.#viewId = undefined;
      history.replaceState(null, '', location.pathname);
      this.#load(source);
    } catch (error) {
      if (error instanceof DiaDrawError) this.#flash(error.message);
      else throw error;
    }
  }

  /** Opens the issue form for `kind` in a new tab, with the app, version and system filled in. */
  #openFeedback(kind: FeedbackKind): void {
    const url = feedbackUrl(kind, {
      app: isTauri() ? 'Desktop (Tauri)' : 'Web',
      version: this.dd?.version ?? '',
      os: describeSystem(navigator.userAgent),
    });
    window.open(url, '_blank', 'noopener');
  }

  /** Shows or hides the grid, remembers the choice and updates the toolbar. */
  #setGrid(grid: { show: boolean; size: number }): void {
    writeGrid(grid);
    this.#canvas.grid = shownStep(grid);
    this.grid = grid;
  }

  /**
   * Shows or hides a side panel and its splitter: the text pane on the left or the properties panel
   * on the right. The canvas takes the room; showing the panel again gives it back its width.
   */
  #togglePane(pane: 'text' | 'properties', show?: boolean): void {
    const panel = this.querySelector<HTMLElement>(pane === 'text' ? 'dd-text' : '.properties')!;
    const shown = show ?? panel.hidden;
    panel.hidden = !shown;
    this.querySelector<HTMLElement>(`[data-splitter="${pane}"]`)!.hidden = !shown;
    this.panes = { ...this.panes, [pane]: shown };
    // Focus left in a hidden pane would take the keys with it: hand it to the canvas.
    if (!shown && panel.contains(document.activeElement)) this.#canvas.focus();
  }

  /** Shows the zoom on the View tab, and which way it can still go. */
  #showZoom(zoom: number): void {
    this.zoom = zoom;
  }

  /** Opens an example as a new, untitled document. */
  #openExample(name: string): void {
    const example = examples.find((x) => x.name === name);
    if (!example) return;
    this.#file = undefined;
    this.#watchFile();
    this.#viewId = undefined;
    history.replaceState(null, '', location.pathname);
    this.#load(example.source);
  }

  /** Adds a palette item: its library's `use` if missing, then the shape, the kind or the fragment's text. */
  #insert({ item, library }: InsertDetail): void {
    // A kind of a library Add knows is added as the native apps' Add panel adds it: into the
    // selected table when drawn as a row.
    if (item.type === 'kind' && this.#addLibraries.has(library.name)) {
      this.#addLibraryKind(`${library.name}:${item.id}`);
      return;
    }
    const dd = this.dd;
    const session = this.#session;
    if (!dd || !session || this.#viewId === undefined) return;
    let model = this.#model;
    let alias = model?.libraries?.find((u) => u.name === library.name)?.alias;
    if (!alias) {
      // The alias Add gives the library (`fc` for the flowchart), else its default, numbered
      // when a name in the document has it.
      alias = session.newLibraryAlias(library.name);
      const use = { name: library.name, range: `^${library.version.split('.')[0]}`, alias };
      this.#apply({ type: 'useLibrary', use });
      model = this.#model;
    }
    if (item.type === 'fragment') {
      // Parameters that would clash with existing element ids get a number.
      const values: Record<string, string> = {};
      const current = model;
      const fragment = dd
        .palette(current!)
        .items.find((i) => i.type === 'fragment' && i.alias === alias && i.id === item.id);
      if (!fragment || !current) return;
      const text = dd.expandFragment(current, alias, item.id, values);
      const before = this.#text.text;
      const body = dd.parse(before).sourceMap.model;
      const indented = text
        .split('\n')
        .map((l) => (l ? `  ${l}` : l))
        .join('\n');
      let after: string;
      if (body) {
        const at = before.lastIndexOf('}', body.to);
        after = `${before.slice(0, at).replace(/\s*$/, '\n')}${indented}\n${before.slice(at)}`;
      } else after = `${before.replace(/\s*$/, '\n\n')}model {\n${indented}\n}\n`;
      this.#text.applyEdits([{ from: 0, to: before.length, insert: after }]);
      return;
    }
    const scope = model?.views[this.#viewId]?.scope;
    // A library kind is written under the alias the document uses for its library.
    const { kind, shape } = insertion(item, alias);
    let created: string | undefined;
    this.#change(() => {
      // A kind's element is named by the session, as Add names it ("New accept event action",
      // or nothing for a kind whose elements draw no name); a shape's after the shape.
      created = session.create(kind ?? 'component', {
        ...(shape !== undefined && { name: item.label, shape }),
        ...(scope !== undefined && { parent: scope }),
      }).id;
    });
    if (created) this.#canvas.selection = { elements: [created], relationships: [] };
    this.#inspect();
  }

  /** Every view as a page of a draw.io or BPMN file. */
  #exportPages(format: 'drawio' | 'bpmn'): void {
    const dd = this.dd;
    const session = this.#session;
    const model = this.#model;
    if (!dd || !session || !model) return;
    const pages: ExportPage[] = [];
    for (const id of this.#views) {
      try {
        pages.push(session.exportPage(id));
      } catch {
        // A view that does not lay out is left out.
      }
    }
    const xml = format === 'drawio' ? dd.exportDrawio(model, pages) : dd.exportBpmn(model, pages);
    const name = `${(this.#file?.name ?? 'diagram.draw').replace(/\.draw$/, '')}.${format}`;
    download(new Blob([xml], { type: 'application/xml' }), name);
  }

  /** In the desktop app, reloads the file when it changes on disk and there are no unsaved edits. */
  #watchFile(): void {
    this.#stopWatching?.();
    this.#stopWatching = undefined;
    const handle = this.#file?.handle;
    if (!handle?.watch) return;
    const current = () => this.#file?.handle === handle;
    void handle
      .watch((text) => {
        const file = this.#file;
        if (!file || !current() || this.#text.text !== file.saved || text === file.saved) return;
        this.#file = { ...file, saved: text };
        this.#load(text);
      })
      .then((stop) => {
        if (current()) this.#stopWatching = stop;
        else stop();
      });
  }

  override disconnectedCallback(): void {
    super.disconnectedCallback();
    this.#stopWatching?.();
  }

  async #save(as = false): Promise<void> {
    const text = this.#text.text;
    const file = this.#file;
    if (file?.handle && !as) {
      try {
        await file.handle.save(text);
      } catch (error) {
        const stored = (file.handle as StoredHandle).stored;
        // A cloud save after the sign-in ran out: sign in from the dialog (popups need a click).
        if (error instanceof SignInRequired && stored) {
          await this.#showStorage(stored.location, `${error.message}, then press ⌘S again.`);
        } else {
          this.#flash(
            `Could not save ${file.name}: ${error instanceof Error ? error.message : String(error)}`,
          );
        }
        return;
      }
      this.#file = { ...file, saved: text };
      this.#flash(`Saved ${file.name}`);
    } else {
      const handle = await saveFileAs(text, file?.name ?? 'diagram.draw');
      this.#file = {
        name: handle?.name ?? file?.name ?? 'diagram.draw',
        saved: text,
        ...(handle && { handle }),
      };
      this.#watchFile();
      if (handle) this.#flash(`Saved ${handle.name}`);
    }
    this.#updateTitle();
  }

  // ── Diagrams in this browser, Google Drive and OneDrive ──

  /** Opens the browser's diagram library (left out where IndexedDB is unavailable) and the clouds. */
  async #openStorage(): Promise<void> {
    try {
      this.#library = await DiagramLibrary.open();
    } catch {
      this.#library = undefined;
    }
    const clouds = browserClouds();
    this.#locations = [
      ...(this.#library ? [browserLocation(this.#library)] : []),
      cloudLocation(clouds.gdrive),
      cloudLocation(clouds.onedrive),
    ];
    this.#storagePanel.locations = this.#locations;
  }

  #locationOf(id: LocationId): StorageLocation | undefined {
    return this.#locations.find((l) => l.id === id);
  }

  /** Where the document is stored, when it was opened from or saved to a storage location. */
  get #stored(): { location: LocationId; id: string } | undefined {
    return (this.#file?.handle as StoredHandle | undefined)?.stored;
  }

  /** A file handle whose saves go to diagram `id` in `location`. */
  #storedHandle(location: StorageLocation, id: string, name: string): StoredHandle {
    return {
      name: editorFileName(name),
      stored: { location: location.id, id },
      save: async (text) => {
        await location.save(id, text, plainName(name));
      },
    };
  }

  /** Makes a stored diagram the document being edited. */
  #setStored(location: StorageLocation, id: string, name: string, saved: string): void {
    this.#file = {
      name: editorFileName(name),
      handle: this.#storedHandle(location, id, name),
      saved,
    };
    this.#watchFile();
  }

  #wireStorage(): void {
    const panel = this.#storagePanel;
    const on = <T extends { location: LocationId }>(
      type: string,
      handler: (detail: T, location: StorageLocation) => void | Promise<void>,
    ) =>
      panel.addEventListener(type, (e) => {
        const detail = (e as CustomEvent<T>).detail;
        const location = this.#locationOf(detail.location);
        if (!location) return;
        void Promise.resolve(handler(detail, location)).catch(async (error: unknown) => {
          if (error instanceof SignInRequired) {
            await panel.refresh();
            return;
          }
          const message = error instanceof Error ? error.message : String(error);
          if (panel.isOpen)
            await panel.show(plainName(this.#file?.name ?? 'Untitled'), location.id, message);
          else this.#flash(`${location.label}: ${message}`);
        });
      });
    on<{ location: LocationId; name: string }>('dd-storage-save', async ({ name }, location) => {
      const text = this.#text.text;
      const saved = await location.create(name, text);
      this.#setStored(location, saved.id, saved.name, text);
      this.#updateTitle();
      panel.close();
      this.#flash(
        `Saved ${plainName(saved.name)} in ${location.id === 'browser' ? 'this browser' : location.label}`,
      );
    });
    on<{ location: LocationId; id: string }>('dd-storage-open', async ({ id }, location) => {
      const diagram = await location.read(id);
      if (!diagram) {
        this.#flash(
          `That diagram is no longer in ${location.id === 'browser' ? 'this browser' : location.label}`,
        );
        await panel.refresh();
        return;
      }
      this.#setStored(location, id, diagram.file.name, diagram.text);
      history.replaceState(null, '', window.location.pathname);
      this.#viewId = undefined;
      this.report = undefined;
      panel.close();
      this.#load(diagram.text);
    });
    on<{ location: LocationId; id: string; name: string }>(
      'dd-storage-renamed',
      ({ id, name }, location) => {
        const file = this.#file;
        const stored = this.#stored;
        if (!file || stored?.location !== location.id || stored.id !== id) return;
        this.#file = {
          ...file,
          name: editorFileName(name),
          handle: this.#storedHandle(location, id, name),
        };
        this.#updateTitle();
      },
    );
    on<{ location: LocationId; id: string }>('dd-storage-removed', ({ id }, location) => {
      const file = this.#file;
      const stored = this.#stored;
      if (!file || stored?.location !== location.id || stored.id !== id) return;
      // The text stays in the editor, unsaved: saving again asks where.
      this.#file = { name: file.name, saved: '' };
      this.#updateTitle();
      this.#flash(`Deleted ${file.name}`);
    });
    // Write the working copy right away when the tab is hidden, closed or reloaded.
    document.addEventListener('visibilitychange', () => {
      if (document.visibilityState === 'hidden') this.#writeDraft();
    });
  }

  async #showStorage(location?: LocationId, message?: string): Promise<void> {
    const panel = this.#storagePanel;
    panel.editing = this.#stored;
    await panel.show(
      plainName(this.#file?.name ?? 'Untitled'),
      location ?? this.#stored?.location,
      message,
    );
  }

  /** Picks up the working copy saved by the last visit. */
  async #restore(draft: Draft): Promise<void> {
    let file: OpenDocument | undefined;
    const where: LocationId | undefined =
      draft.location ?? (draft.libraryId !== undefined ? 'browser' : undefined);
    const id = draft.fileId ?? draft.libraryId;
    const location = where && this.#locationOf(where);
    if (location && id !== undefined && draft.name !== undefined) {
      // Saves go back to where the diagram came from. Its text there is not read again (a cloud
      // needs a sign-in for that); the working copy remembers what was last saved.
      file = {
        name: draft.name,
        handle: this.#storedHandle(location, id, draft.name),
        saved: draft.saved ?? '',
      };
      // A browser diagram deleted meanwhile (in another tab) is no longer where it was.
      if (where === 'browser' && !(await this.#library?.get(id).catch(() => undefined))) {
        file = { name: draft.name, saved: '' };
      }
    } else if (draft.name !== undefined) {
      // A file from disk: its handle does not survive a reload, so saving asks where again.
      file = { name: draft.name, saved: draft.saved ?? '' };
    }
    this.#file = file;
    this.#load(draft.text);
    if (file || draft.text !== FALLBACK) this.#flash('Restored your last diagram');
  }

  #scheduleDraft(): void {
    if (!this.#library) return;
    clearTimeout(this.#draftTimer);
    this.#draftTimer = setTimeout(() => this.#writeDraft(), 400);
  }

  #writeDraft(): void {
    clearTimeout(this.#draftTimer);
    const library = this.#library;
    if (!library || !this.#session) return;
    const file = this.#file;
    const stored = this.#stored;
    const draft: Draft = {
      text: this.#text.text,
      ...(file && { name: file.name, saved: file.saved }),
      ...(stored && { location: stored.location, fileId: stored.id }),
    };
    library.writeDraft(draft).catch(() => {
      // Out of quota or storage cleared: the working copy is a convenience, editing goes on.
    });
  }

  async #share(): Promise<void> {
    history.replaceState(null, '', `#${await encodeSource(this.#text.text)}`);
    try {
      await navigator.clipboard.writeText(location.href);
      this.#flash('Link copied');
    } catch {
      this.#flash('Link is in the address bar');
    }
  }

  async #export(format: 'svg' | 'png'): Promise<void> {
    if (!this.#session || this.#viewId === undefined) return;
    const svg = this.#session.exportSvg(this.#viewId);
    const blob =
      format === 'svg' ? new Blob([svg], { type: 'image/svg+xml' }) : await svgToPng(svg);
    download(blob, `${this.#viewId}.${format}`);
  }
}

/** The file being edited: its name, where saves go, and its text as last opened or saved. */
interface OpenDocument {
  name: string;
  handle?: FileHandle;
  saved: string;
}

/** A file handle for a diagram in this browser, Google Drive or OneDrive. */
interface StoredHandle extends FileHandle {
  readonly stored: { readonly location: LocationId; readonly id: string };
}

customElements.define('dd-app', DiaDrawApp);

declare global {
  interface HTMLElementTagNameMap {
    'dd-app': DiaDrawApp;
  }
}
