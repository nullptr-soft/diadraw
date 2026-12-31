import type {
  ArrowTarget,
  Box,
  DiaDraw,
  Declared,
  Diagnostic,
  EndTarget,
  ExportPage,
  ImportReport,
  LayoutHint,
  LibraryInfo,
  Element as ModelElement,
  Relationship as ModelRelationship,
  Model,
  Operation,
  PaletteItem,
  NotationItem,
  RelationshipKindItem,
  Placement,
  LayerChoice,
  Point,
  RenderedView,
  Reorder,
  Selection,
  Session,
  SessionChange,
  SessionState,
  SourceMap,
  StepEdit,
  StepGesture,
} from '@diadraw/wasm';
import { DiaDrawError } from '@diadraw/wasm';
import { insertion, insertFragment } from './library-insert';
import { html, nothing } from 'lit';
import type { PropertyDeclarations } from 'lit';
import { actionId, CANVAS_ID, INSPECTOR_ID, STEPS_ID, STYLES_ID, VIEWS_ID } from './automation-ids';
import { LightElement } from './lit-field';
import { localId } from './element-fields';
import type { AboutDialog } from './about';
import type { ImportDialog } from './import-dialog';
import './import-dialog';
import './about';
import type { HelpDialog } from './help';
import './help';
import { type DiagramCanvas, endTargetAt } from './canvas';
import { isApple, platform } from './canvas-help';
import { clearAction, EMPTY_DIAGRAM } from './clear-canvas';
import type { IgnoredHint } from './ignored-hints';
import { ignoredHintsIn } from './ignored-hints';
import { examples } from './examples';
import {
  allowPath,
  ask,
  isTauri,
  onFileOpened,
  onWindowClose,
  openFile,
  openWindow,
  pickPath,
  readDiagramUrl,
  setWindowTitle,
  svgToPng,
  takeOpenedFiles,
  windowLabel,
} from './files';
import type { FeedbackKind } from './feedback';
import { describeSystem, feedbackUrl } from './feedback';
import { helpPageUrl } from './help-pages';
import type { FieldChoices } from './field-editors';
import { fieldChoices, selectorChoices, setNamedColors } from './field-editors';
import type { KindEdit } from './kind-fields';
import { kindChoices, kindFields, kindOperation } from './kind-fields';
import type { ElementInspector } from './inspector';
import './inspector';
import { startPrompt } from './start-prompt';
import type { ScenarioTitleDetail, StepsPanel } from './steps-panel';
import './steps-panel';
import type { StylePanel } from './style-panel';
import './style-panel';
import type { DocumentFields } from './style-fields';
import {
  documentFields,
  kindTextOperation,
  showsKindText,
  documentOperation,
  ownStyleOperation,
  restyled,
  sharedStyles,
  styleOrigins,
  ownStyle,
  sharedStylesOperation,
  wantedLook,
  withOwnLook,
  writeRelationship,
} from './style-fields';
import type { ContentsField } from './view-contents';
import { contentsOperation, viewContents } from './view-contents';
import { wireViewDrag } from './view-drag';
import type { LayoutField } from './view-layout';
import { containerFlow, flowOperation, layoutOperation, viewLayout } from './view-layout';
import { viewBeside, type ViewsShown } from './view-order';
import {
  canRemoveView,
  ownScenario,
  scenarioRemovalQuestion,
  viewRemovalQuestion,
} from './view-removal';
import type { StorageHost } from './app-storage';
import { AppStorage, FALLBACK } from './app-storage';
import type { ImportEdit } from './import-fields';
import { importChoices, importFields, importOperation } from './import-fields';
import { ImportedFiles, importFile } from './imports';
import './storage-panel';
import type { AddDetail, AnnotateDetail, InsertDetail, ShapePalette } from './palette';
import type { DecorationEditDetail, DecorationInspector } from './decoration-inspector';
import './decoration-inspector';
import type { GroupEditDetail, GroupInspector } from './group-inspector';
import './group-inspector';
import type { DecorationField } from './decoration-fields';
import { editedDecoration } from './decoration-fields';
import './palette';
import { ADD_LIBRARIES, insideView } from './add-menu';
import { decodeSource, shareUrl } from './share';
import { attachSplitter } from './splitter';
import {
  type EditorDialog,
  exampleTitle,
  exampleList,
  exportOptions,
  nameField,
  appearanceOptions,
} from './editor-dialog';
import { bindings, chord, isTyping, shortcuts } from './shortcuts';
import { plainName, editorFileName } from './storage';
import { exportBaseName, exportNames, saveExport } from './export-files';
import { exportPdf } from './export-pdf';
import {
  type Clipboard,
  copyShapes,
  fixes,
  NEW_GROUP,
  pasteShapes,
  reverseLine,
  selectedOnceUngrouped,
  showsElement,
} from './selection-edits';
import { showMenu, wireMenus } from './menus';
import { commandsWithout } from './commands';
import { type LayerPick, readLayerValue, RELEASE } from './layer-menu';
import { clearRecent, recentFiles, removeRecent } from './recent';
import type { DesktopMenu } from './desktop-menu';
import {
  alone,
  i,
  item,
  layerEntries,
  menuBar,
  type MenuBarState,
  menuEntries,
  menuModel,
  ORDER,
  presentationBar,
  radio,
  releaseEntry,
  submenuItem,
  tool,
  viewActions,
  type Theme,
  type Workspace,
} from './menu-bar';
import { MAX_ZOOM, MIN_ZOOM, WHEEL_STEP, ZOOM_STEP, zoomLabel } from './zoom';
import { readGrid, readGuides, shownStep, writeGrid, writeGuides } from './grid-settings';
import type { TextPane } from './text-pane';
import './text-pane';
import { TOUR } from './tour';
import './tutorial-bar';
import type { TutorialBarElement } from './tutorial-bar';
import {
  type Change,
  drawsOf,
  drawnIn,
  redrawsOf,
  isTutorialButton,
  stepsAdded,
  TutorialDriver,
  type TutorialHost,
} from './tutorial-driver';
import { TUTORIALS } from './tutorial-list';
import {
  asksFirst,
  newcomer,
  readFinished,
  readPlace,
  rememberFinished,
  rememberOffer,
  resumable,
  writePlace,
} from './tutorial-record';
import {
  type DemoAction,
  NO_RINGS,
  type Rings,
  type Snapshot,
  type Tutorial,
  type TutorialBar,
} from './tutorials';

/**
 * What the app asks before a tutorial's practice diagram takes the place of a diagram that came
 * by a share link and has no changes to lose.
 */
const LEAVE_LINKED =
  'Leave this diagram for a practice diagram? The link you came by opens it again.';

/** A zoom while presenting: in or out a step, back to the whole view, or to 100%. */
type PresentZoom = 'in' | 'out' | 'fit' | 'actual';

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
    guides: { state: true },
    zoom: { state: true },
    messages: { state: true },
    report: { state: true },
    note: { state: true },
    panes: { state: true },
    history: { state: true },
    presenting: { state: true },
    tutorial: { state: true },
  };

  /** The core's version, beside the app's name. */
  declare private version: string;
  /** The file's name, where it is saved and whether it has changes, after the app's name. */
  declare private fileLabel: string;
  declare private fileTitle: string;
  /** A short message on the toolbar (`#flash`). */
  declare private status: string;
  /** How many elements, relationships and groups are selected, for the Selection group. */
  declare private selection: MenuBarState['selection'];
  /** The document's views, for the View group. */
  declare private views: readonly string[];
  declare private grid: { readonly show: boolean; readonly size: number };
  /** View › Snap to guides (see `guides` on the canvas). */
  declare private guides: boolean;
  declare private zoom: number;
  /** What the text's errors and the layout say above the canvas. */
  declare private messages: {
    readonly errors: readonly Diagnostic[];
    readonly layoutError: string | undefined;
    readonly ignoredHints: readonly IgnoredHint[];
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
  /** What the bar of the tutorial being taken says; undefined while none shows. */
  declare private tutorial: TutorialBar | undefined;
  dd: DiaDraw | undefined;
  #session: Session | undefined;
  /** The Id problem the inspector last asked about, for the model, element and Id it was for. */
  #idCheck: { model: Model; element: string; id: string; problem: string | undefined } | undefined;
  #model: Model | undefined;
  /** The last answer of `#layers`, and what it was for. */
  #layerChoices:
    | {
        readonly model: Model;
        readonly view: string;
        readonly ids: readonly string[];
        readonly choices: readonly LayerChoice[];
      }
    | undefined;
  /** The source map of the session's text, once asked for (see #sourceMap). */
  #mapped: SourceMap | undefined;
  /** The built-in libraries Add offers kinds of, by name (see add-menu.ts). */
  #addLibraries = new Map<string, LibraryInfo>();
  /** The libraries' palette items for the inspector, and the library imports they are for. */
  #libraryItems: readonly PaletteItem[] = [];
  #libraryRelationshipKinds: readonly RelationshipKindItem[] = [];
  /** The libraries' notations, which the style panel offers for the view. */
  #libraryNotations: readonly NotationItem[] = [];
  #paletteFor = '';
  #diagnostics: readonly Diagnostic[] = [];
  #views: readonly string[] = [];
  /** Those of them that the text writes. */
  #writtenViews: readonly string[] = [];
  /** The text the model, diagnostics and views above were read from. */
  #synced: string | undefined;
  #viewId: string | undefined;
  #rendered: RenderedView | undefined;
  #timer: ReturnType<typeof setTimeout> | undefined;
  #statusTimer: ReturnType<typeof setTimeout> | undefined;
  #text!: TextPane;
  #canvas!: DiagramCanvas;
  #palette!: ShapePalette;
  #inspector!: ElementInspector;
  #decorationInspector!: DecorationInspector;
  #groupInspector!: GroupInspector;
  #stylePanel!: StylePanel;
  #steps!: StepsPanel;
  /** The document's file, the storage locations and the working copy. */
  #files!: AppStorage;
  /** The files the document's `import` lines read, fetched from where it was opened. */
  #imports: ImportedFiles | undefined;
  /** Counts the imports asked for in the panel: a newer one, or none, takes a waiting one back. */
  #importAsked = 0;
  /** The next view drawn is fitted to the canvas (`#render`): a diagram opened, a view chosen. */
  #fitPending = false;
  #autoFit = true;
  /** Fit view as editing had it before presenting, which fits the slide while not zoomed. */
  #autoFitEditing = true;
  #fitting = false;
  #mode: Workspace = 'Split';
  #pinned = false;
  #source = false;
  #dirty = false;
  /**
   * The open document came by a share link and was not saved since: only that link holds it.
   * Every load clears it, so it is set after the load of a link's text, and a save clears it.
   */
  #fromLink = false;
  #initial = '';
  #theme: Theme = 'System';
  #backdrop = 'Follow editor';
  #connecting: string | undefined;
  #clip: Clipboard | undefined;
  /** The element just added, until the next draw shows whether the view has it. */
  #added: string | undefined;
  /** The element just moved up or down in the text, and where it was, until the next draw. */
  #reordered: { id: string; way: Reorder; was: Point } | undefined;
  #keys = shortcuts();
  #dialog!: EditorDialog;
  #resize: ResizeObserver | undefined;
  /** Runs the tutorial being taken (tutorial-driver.ts). */
  #tutorials!: TutorialDriver;
  /** The ids of the tutorials taken to their end, for the ticks in Help › Tutorials. */
  #finished = new Set(readFinished());
  /** What the tutorial's step points at. */
  #rings: Rings = NO_RINGS;
  /** How the session's last change was made, until the canvas has drawn it. */
  #changedHow: Change | undefined;

  constructor() {
    super();
    this.version = '';
    this.fileLabel = '';
    this.fileTitle = '';
    this.status = '';
    this.selection = { elements: 0, relationships: 0, groups: 0, decorations: 0 };
    this.views = [];
    this.grid = readGrid();
    this.guides = readGuides();
    this.zoom = 1;
    this.messages = { errors: [], layoutError: undefined, ignoredHints: [] };
    this.report = undefined;
    this.note = undefined;
    this.panes = { text: true, properties: false };
    this.history = { undo: false, redo: false };
    this.presenting = false;
    this.tutorial = undefined;
  }

  override connectedCallback(): void {
    super.connectedCallback();
    if (this.#text) {
      return;
    }
    this.classList.add('app');
    // The panes are wired to at once: render the shell now rather than on the next microtask.
    this.performUpdate();
    this.#text = this.querySelector('dd-text')!;
    this.#canvas = this.querySelector('dd-canvas')!;
    this.#palette = this.querySelector('dd-palette')!;
    this.#inspector = this.querySelector('dd-inspector')!;
    this.#decorationInspector = this.querySelector('dd-decoration-inspector')!;
    this.#groupInspector = this.querySelector('dd-group-inspector')!;
    this.#stylePanel = this.querySelector('dd-style-panel')!;
    this.#steps = this.querySelector('dd-steps')!;
    this.#steps.editor = (edit, row, text) => this.#editSteps(edit, row, text);
    this.#tutorials = new TutorialDriver(this.#tutorialHost(), TUTORIALS);
    this.#files = new AppStorage(this.#storageHost(), this.querySelector('dd-storage')!);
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
    this.#dialog = this.querySelector<EditorDialog>('dd-editor-dialog')!;
    this.#pinned = matchMedia('(min-width: 1400px)').matches;
    this.#togglePane('properties', this.#pinned);
    this.#wire();
  }

  /** Starts the app once the core is loaded. */
  async start(dd: DiaDraw): Promise<void> {
    this.dd = dd;
    this.version = dd.version;
    setNamedColors(dd.namedColors);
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
      if (!session) {
        return undefined;
      }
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
    // In the desktop app only the first window keeps the working copy for the next visit.
    const desktop = isTauri();
    const main = !desktop || (await windowLabel()) === 'main';
    this.#files.keepsDraft = main;
    await this.#files.openStorage();
    // In the desktop app, a file the system opened it with (a double-click) wins; each further
    // one gets a window of its own.
    const [opened, ...more] = desktop ? await takeOpenedFiles() : [];
    for (const path of more) {
      await openWindow(path);
    }
    // The working copy the last visit left, read now, before this visit writes its own. A share
    // link wins next and does not wait for it; otherwise pick up where the last visit left off.
    const left = this.#files.readDraft();
    const draft = shared === undefined && opened === undefined ? await left : undefined;
    if (opened !== undefined) {
      await this.#files.openPath(opened);
    } else if (shared !== undefined) {
      this.#load(shared);
      this.#fromLink = true;
    } else if (draft) {
      await this.#files.restore(draft);
    } else if (main) {
      this.#load(FALLBACK, 'Welcome');
    } else {
      this.#load(EMPTY_DIAGRAM, 'Untitled');
    }
    // Only the first window restores a working copy, so only it picks a tutorial up again.
    if (main) {
      this.#resumeTutorial(draft !== undefined);
    }
    // A newcomer is offered the tour, once. The end-to-end build makes no offer: each of its
    // scenarios starts as a newcomer would. Only the offer waits for the working copy, not the
    // rest of the start: WebKitGTK can leave the read without an answer after a page change.
    if (import.meta.env.MODE !== 'e2e') {
      void left.then((returning) => {
        const arrival = newcomer({
          main,
          returning: returning !== undefined,
          opened: opened !== undefined,
          shared: shared !== undefined,
        });
        if (arrival) {
          this.#tutorials.offer(TOUR, arrival);
        }
      });
    }
    window.addEventListener('hashchange', async () => {
      const text = await decodeSource(location.hash.slice(1));
      if (text !== undefined) {
        this.#fresh(text, 'Untitled');
        this.#fromLink = true;
      }
    });
    if (desktop) {
      // A file opened while the app runs goes into this window while it holds nothing of its
      // own, else into a new one, as do the files after it.
      await onFileOpened(async () => {
        for (const path of await takeOpenedFiles()) {
          await this.#openHereOrInWindow(path);
        }
      });
      await onWindowClose(async () => {
        // The first window keeps its unsaved changes as the working copy for the next start,
        // as the web app does when its tab closes, so it closes without asking; the others
        // would lose them.
        if (this.#files.keepsDraft) {
          await this.#files.writeDraft();
          return true;
        }
        return this.#replaceable();
      });
    }
  }

  /**
   * Whether this window holds nothing of its own yet: no file and no unsaved edits (the welcome
   * diagram, a new one, or a draft without a file). The desktop app reuses it for the next file.
   */
  #untouched(): boolean {
    return !this.#dirty && !this.#files.file;
  }

  /** In the desktop app, opens the file at `path` here when this window is untouched, else in a new window. */
  async #openHereOrInWindow(path: string): Promise<void> {
    if (this.#untouched()) {
      await this.#files.openPath(path);
    } else {
      await openWindow(path);
    }
  }

  // ── Wiring ──

  /** The desktop app's native menu bar, once built; the page's own menu bar is hidden then. */
  #desktopMenu: DesktopMenu | undefined;

  /** In the desktop app, builds the native menu bar from the page's menus and hides the page's. */
  async #nativeMenus(
    actions: Record<string, (value: string) => void | Promise<void>>,
  ): Promise<void> {
    const { DesktopMenu, runsNow } = await import('./desktop-menu');
    const ua = navigator.userAgent;
    const kind = /Mac/.test(ua) ? 'mac' : /Windows/.test(ua) ? 'windows' : 'linux';
    const menu = new DesktopMenu(kind, (action, value) => {
      if (!runsNow(action)) {
        this.#flash('Click the canvas first: this is for what is selected there');
      } else if (action === 'about' || !this.presenting) {
        void actions[action]?.(value);
      } else if (action.startsWith('zoom-')) {
        // The menu's zoom keys reach the menu before the page; presenting, they zoom the slide.
        this.#presentZoom(action.slice(5) as PresentZoom);
      }
    });
    this.#desktopMenu = menu;
    menu.update(menuModel(this.#menuState()));
    this.classList.add('native-menus');
    if (kind === 'mac') {
      const { getCurrentWindow } = await import('@tauri-apps/api/window');
      await getCurrentWindow().onFocusChanged(({ payload: focused }) => {
        if (focused) {
          void menu.activate();
        }
      });
    }
  }

  /**
   * Connects the page: the actions of the menus, buttons and shortcuts, and the events of the text,
   * the canvas, the panels and the window.
   */
  #wire(): void {
    const actions: Record<string, (value: string) => void | Promise<void>> = {
      new: async () => {
        // The desktop app keeps this diagram and opens a new window, unless this one is untouched.
        if (isTauri() && !this.#untouched()) {
          return openWindow();
        }
        if (await this.#replaceable()) {
          this.#fresh(EMPTY_DIAGRAM, 'Untitled');
        }
      },
      open: async () => {
        // The desktop app opens a file beside this diagram, in a new window.
        if (isTauri() && !this.#untouched()) {
          const path = await pickPath(['.draw']);
          if (path !== undefined) {
            await openWindow(path);
          }
          return;
        }
        if (await this.#replaceable()) {
          return this.#files.showStorage('open');
        }
      },
      'open-recent': async (path) => {
        try {
          await allowPath(path);
        } catch {
          removeRecent(path);
          this.requestUpdate();
          this.#flash(`${path} is not there any more`);
          return;
        }
        await this.#openHereOrInWindow(path);
      },
      'clear-recent': () => {
        clearRecent();
        this.requestUpdate();
      },
      examples: () =>
        this.#dialog.show('Examples', exampleList(), '', async (value) => {
          if (await this.#replaceable()) {
            this.#openExample(value);
          }
        }),
      save: () =>
        this.#files.file?.handle && !this.#files.title
          ? this.#files.save()
          : this.#files.showStorage('save', this.fileLabel),
      'save-as': () => this.#files.showStorage('save', this.fileLabel),
      'rename-diagram': () => this.querySelector<HTMLInputElement>('.diagram-name input')?.select(),
      'diagram-properties': () => this.#properties(false),
      style: () => this.#properties(true),
      pin: () => {
        this.#pinned = !this.#pinned;
        this.requestUpdate();
      },
      workspace: (value) => this.#workspace(value as Workspace),
      theme: (value) => {
        this.#theme = value as Theme;
        this.#appearance();
      },
      appearance: () => this.#appearanceDialog(),
      shortcuts: () => this.#dialog.editKeys(this.#keys, () => this.requestUpdate()),
      format: () => {
        this.#text.format();
      },
      complete: () => this.#text.edit('complete'),
      check: () => {
        this.#session?.setCheckNotation(true);
        if (this.#session) {
          this.#adopt(this.#session.state());
        }
        this.#text.relint();
        this.#flash(
          this.#diagnostics.length
            ? this.#diagnostics.map((d) => d.message).join(' · ')
            : 'No problems',
        );
        this.#session?.setCheckNotation(this.#text.checkNotation);
      },
      'quick-fix': () => this.#quickFix(),
      rename: () => {
        if (this.#source) {
          this.#askRenameElement(this.#session?.elementAt(this.#text.caret));
        } else {
          this.#renameSelected();
        }
      },
      'edit-label': () => this.#canvas.editLabel(),
      connect: () => {
        this.#connecting = this.#canvas.selection.elements[0];
        if (this.#mode === 'Source') {
          this.#workspace('Split');
        }
        this.requestUpdate();
      },
      cancel: () => {
        this.#connecting = undefined;
        this.requestUpdate();
      },
      reverse: () => {
        const line = this.#model?.relationships[this.#canvas.selection.relationships[0] ?? ''];
        if (line) {
          const before = this.#model!.relationships;
          this.#change(() => {
            this.#session!.apply(reverseLine(line));
            const id = Object.values(this.#model!.relationships).find(
              (r) =>
                r.source.element === line.target.element &&
                r.target.element === line.source.element &&
                (!before[r.id] || r.id === line.id),
            )?.id;
            if (id) {
              this.#canvas.selection = { elements: [], relationships: [id] };
            }
            this.#inspect();
          });
        }
      },
      cloud: () => actions.open!(''),
      fit: () => this.#fit(),
      'draw-connectors': () => this.#askConnectors(),
      undo: () => this.#text.undo(),
      redo: () => this.#text.redo(),
      'clear-canvas': () => void this.#clearCanvas(),
      'remove-import-properties': () => this.#removeImportProperties(),
      'sequence-steps': () => {
        this.#togglePane('properties', true);
        requestAnimationFrame(() => this.#steps.querySelector('select')?.focus());
      },
      share: () => this.#share(),
      'open-inside': () => this.#openInside(),
      'add-port': () => this.#addPort(),
      'remove-from-view': () => this.#removeFromView(),
      group: () => this.#group(),
      ungroup: () => this.#ungroup(),
      layer: (value) => this.#layer(readLayerValue(value)),
      'place-by-layout': () => this.#layer(RELEASE),
      'move-up': () => this.#reorder('up'),
      'move-down': () => this.#reorder('down'),
      'move-in': () => this.#reorder('in'),
      'move-out': () => this.#reorder('out'),
      'add-provided-interface': () => this.#addInterface(true),
      'add-required-interface': () => this.#addInterface(false),
      'switch-interface': () => this.#switchInterface(),
      'zoom-in': () => {
        this.#canvas.zoom *= ZOOM_STEP;
      },
      'zoom-out': () => {
        this.#canvas.zoom /= ZOOM_STEP;
      },
      'zoom-actual': () => {
        this.#autoFit = false;
        this.requestUpdate();
        this.#canvas.zoom = 1;
      },
      'zoom-fit': (value) => {
        this.#autoFit = value === 'once' || !this.#autoFit;
        if (this.#autoFit) {
          this.#fitView();
        }
        this.requestUpdate();
      },
      import: async (value) => {
        // With a value, imports at once, keeping or dropping the draw.io properties.
        if (value === 'keep' || value === 'drop') {
          await this.#import(value);
        } else if (await this.#replaceable()) {
          this.querySelector<ImportDialog>('dd-import')!.show();
        }
      },
      // Choosing a format saves the diagram in it.
      export: () => this.#exportDialog(),
      example: (value) => this.#openExample(value),
      view: (value) => this.#showView(value),
      'view-action': (value) => {
        if (value === 'new' || value === 'rename' || value === 'remove') {
          this.#viewAction(value);
        } else if (value === 'scenario') {
          this.#newScenario();
        } else if (value === 'remove-scenario') {
          this.#askRemoveScenario();
        } else if (value === 'up' || value === 'down') {
          const shown = this.#viewsShown();
          const past = viewBeside(shown, value);
          if (past !== undefined) {
            this.#moveView(shown.current, past);
          }
        }
      },
      'grid-size': (value) => this.#pickGridSize(value),
      present: () => this.#present(!this.presenting),
      'present-step': (value) => this.#stepView(Number(value)),
      'present-zoom': (value) => this.#presentZoom(value as PresentZoom),
      // Open after the Diagram menu closes and the canvas becomes visible.
      'add-shape': () => {
        if (this.#mode === 'Source') {
          this.#workspace('Split');
        }
        setTimeout(() => this.#palette.open());
      },
      'text-pane': () => this.#workspace(this.panes.text ? 'Canvas' : 'Split'),
      'properties-panel': () => this.#togglePane('properties'),
      grid: () => {
        this.#setGrid({ ...this.grid, show: !this.grid.show });
      },
      // Flips what the View menu shows, not the stored choice: another window may have changed
      // that one, and without storage it always reads as on.
      guides: () => this.#setGuides(!this.guides),
      'report-bug': () => this.#openFeedback('bug'),
      'send-feedback': () => this.#openFeedback('feedback'),
      about: () =>
        this.querySelector<AboutDialog>('dd-about')!.show(
          this.dd?.version ?? '',
          isTauri() ? 'desktop' : 'web',
        ),
      help: () => this.querySelector<HelpDialog>('dd-help')!.show(),
      // Help › Tutorials, and the next tutorial a finish leads on to.
      'take-tutorial': (value) => {
        const tutorial = TUTORIALS.find((t) => t.id === value);
        return tutorial && this.#takeTutorial(tutorial);
      },
      // The tutorial bar's buttons (tutorial-bar.ts). Its finish also offers two of the menus'
      // commands, which end the tutorial first.
      tutorial: (value) => {
        if (isTutorialButton(value)) {
          this.#tutorials.press(value);
        }
      },
      'tutorial-examples': () => {
        this.#tutorials.end();
        return actions.examples!('');
      },
      'tutorial-import': () => {
        this.#tutorials.end();
        return actions.import!('');
      },
      'help-page': (value) => {
        const url = helpPageUrl(value);
        if (url) {
          window.open(url, '_blank', 'noopener');
        }
      },
    };
    this.addEventListener('dd-insert', (e) =>
      this.#insert((e as CustomEvent<InsertDetail>).detail),
    );
    this.addEventListener('dd-add', (e) => {
      this.#addElement((e as CustomEvent<AddDetail>).detail.kind);
    });
    this.addEventListener('dd-annotate', (e) => {
      this.#annotate((e as CustomEvent<AnnotateDetail>).detail.kind);
    });
    this.addEventListener('dd-decoration-edit', (e) => {
      const { field, value } = (e as CustomEvent<DecorationEditDetail>).detail;
      this.#editDecoration(field, value);
    });
    this.addEventListener('dd-group-edit', (e) => {
      const { id, name } = (e as CustomEvent<GroupEditDetail>).detail;
      this.#renameGroup(id, name);
    });
    this.#decorationInspector.nameProblem = ({ view, index }, name) =>
      this.#session?.decorationNameProblem(view.id, index, name);
    // Every command the table (commands.ts) gives the web app needs its action here.
    for (const action of ['copy', 'cut', 'paste', 'delete', 'duplicate', 'select-all']) {
      actions[action] = () => this.#edit(action);
    }
    for (const id of commandsWithout('web', (id) => id in actions)) {
      reportError(new Error(`The menus' command ${id} has no action`));
    }
    wireMenus(this);
    wireViewDrag(
      this,
      () => this.#writtenViews,
      (id, past) => this.#moveView(id, past),
    );
    if (isTauri()) {
      void this.#nativeMenus(actions);
    }
    this.addEventListener('click', (e) => {
      const button = (e.target as Element).closest<HTMLButtonElement>('[data-action]');
      const action = button?.dataset.action;
      if (action && !button.disabled) {
        void actions[action]?.(button.dataset.value ?? '');
      }
    });
    this.addEventListener('focusin', (e) => {
      const target = e.target as Element;
      if (target.closest('dd-text,dd-canvas,.toolbar,.canvas-stage,.properties')) {
        this.#source = target === this.#text;
        this.requestUpdate();
      }
    });
    this.querySelector<HTMLInputElement>('.diagram-name input')!.addEventListener('change', (e) => {
      const input = e.target as HTMLInputElement;
      const title = input.value.trim() || this.fileLabel;
      input.value = title;
      this.#files.title =
        title === plainName(this.#files.file?.name ?? 'Untitled') ? undefined : title;
      this.#updateTitle();
    });
    this.addEventListener('change', (e) => {
      const el = e.target as HTMLSelectElement;
      if (el.name === 'theme' && el.closest('.appearance-options') && this.#model) {
        const fields = documentFields(this.#model, this.#viewId);
        const op = documentOperation(this.#model, this.#viewId, { ...fields, theme: el.value });
        if (op) {
          this.#apply(op);
        }
      }
      // Show kind text: `kindText false` in the document's `*` block, or out of it.
      if (el.name === 'kindText' && el.closest('.kind-text-field') && this.#model) {
        const op = kindTextOperation(this.#model, (el as unknown as HTMLInputElement).checked);
        if (op) {
          this.#apply(op);
        }
      }
      if (el.name === 'backdrop' && el.closest('.properties, .appearance-options')) {
        this.#backdrop = el.value;
        this.#appearance();
      }
    });
    matchMedia('(prefers-color-scheme: dark)').addEventListener('change', () => this.#appearance());
    try {
      this.#theme = (localStorage.getItem('diadraw.theme') as Theme) ?? 'System';
      this.#backdrop = localStorage.getItem('diadraw.background') ?? 'Follow editor';
    } catch {
      /* Defaults work with storage blocked. */
    }
    this.#appearance();
    this.#canvasEvents();
    let grid = readGrid();
    try {
      if (localStorage.getItem('diadraw.grid.show') === null) {
        grid = { show: true, size: 20 };
      }
    } catch {
      /* Optional. */
    }
    this.#setGrid(grid);
    this.#setGuides(readGuides());

    this.#text.addEventListener('dd-check-notation', (e) => {
      this.#session?.setCheckNotation((e as CustomEvent<{ on: boolean }>).detail.on);
      if (this.#session) {
        this.#adopt(this.#session.state());
      }
      this.#text.relint();
    });

    this.#text.addEventListener('dd-change', (e) => {
      this.#sync((e as CustomEvent<{ text: string }>).detail.text);
      this.#updateTitle();
      clearTimeout(this.#timer);
      this.#timer = setTimeout(() => this.#render(), 60);
    });

    const canvas = this.#canvas;
    canvas.nameOf = (id) => this.#model?.elements[id]?.name ?? id;
    canvas.labelOf = (id) => this.#model?.relationships[id]?.label ?? '';
    canvas.guideIndex = (boxes) => this.dd?.createGuideIndex(boxes);
    canvas.previewDrop = (id, box, freeform) => {
      if (!this.#session || this.#viewId === undefined) {
        return undefined;
      }
      try {
        return this.#session.dropHint(this.#viewId, id, box, freeform);
      } catch {
        return undefined;
      }
    };
    const on = <T>(type: string, handler: (detail: T) => void) =>
      canvas.addEventListener(type, (e) => handler((e as CustomEvent<T>).detail));
    on<{ selection: Selection }>('dd-select', ({ selection }) => {
      // Redrawing after typing can prune a stale canvas selection.
      if (document.activeElement === this.#text) {
        this.#inspect();
        return;
      }
      this.#source = false;
      if (
        !selection.elements.length &&
        !selection.relationships.length &&
        !selection.groups?.length &&
        !selection.decorations?.length &&
        !this.#pinned &&
        this.panes.properties
      ) {
        this.#togglePane('properties', false);
      }
      this.#reveal(selection);
      this.#inspect();
    });
    // A name in the `on` field is a line's when no element has it and a named line does.
    this.#inspector.resetValue = (key) => this.#resetValue(key);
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
      if (!this.#session || !model || !before) {
        return {};
      }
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
          if (check.problem !== undefined) {
            problems.id = check.problem;
          }
        }
      } catch (error) {
        // An element the core cannot read back is refused on commit, with the reason. (A
        // compartment's name the language refuses is one of the problems, as in the native apps.)
        if (error instanceof Error && element.compartments?.length) {
          problems.compartments = error.message;
        }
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
      if (!was || !now) {
        return;
      }
      // A name left as it was shown follows the id when the text writes none.
      const name = element.name === was.name ? now.name : element.name;
      this.#updateElement({ ...element, id: now.id, name }, typed);
    });

    this.addEventListener('dd-import-choose', (e) => {
      const { drawioProperties, extensions } = (
        e as CustomEvent<{ drawioProperties: 'keep' | 'drop'; extensions: string[] }>
      ).detail;
      void this.#import(drawioProperties, extensions);
    });
    this.#stylePanel.addEventListener('dd-document-update', (e) => {
      const model = this.#model;
      if (!model) {
        return;
      }
      const { fields } = (e as CustomEvent<{ fields: DocumentFields }>).detail;
      try {
        const op = documentOperation(model, this.#viewId, fields);
        if (op) {
          this.#apply(op);
        }
      } catch (error) {
        this.#flash((error as Error).message);
      }
    });
    this.#stylePanel.addEventListener('dd-theme-remove', (e) => {
      const { name } = (e as CustomEvent<{ name: string }>).detail;
      this.#apply({ type: 'removeTheme', name });
    });
    this.#stylePanel.addEventListener('dd-kind-update', (e) => {
      const edit = (e as CustomEvent<KindEdit>).detail;
      const op = kindOperation(
        this.#stylePanel.kinds.find((k) => k.name === edit.name),
        edit,
      );
      if (op) {
        this.#apply(op);
      }
    });
    this.#stylePanel.addEventListener('dd-import-update', (e) => {
      const { dd } = this;
      const session = this.#session;
      const edit = (e as CustomEvent<ImportEdit>).detail;
      if (edit.type === 'add') {
        this.#importAsked++;
      }
      const op =
        dd &&
        session &&
        importOperation(edit, dd.libraries(), (name) => session.newLibraryAlias(name));
      if (op?.type === 'addImport') {
        void this.#importFile(op);
      } else if (op) {
        this.#apply(op);
      }
    });
    this.#stylePanel.addEventListener('dd-import-cancel', () => {
      this.#importAsked++;
    });
    this.#stylePanel.addEventListener('dd-layout-update', (e) => {
      const { field, value } = (e as CustomEvent<{ field: LayoutField; value: string }>).detail;
      this.#layOut((model) => layoutOperation(model, this.#viewId, field, value));
    });
    this.#stylePanel.addEventListener('dd-contents-update', (e) => {
      const { field, value } = (e as CustomEvent<{ field: ContentsField; value: string }>).detail;
      const kinds = this.#choices().kinds.map((k) => k.value);
      try {
        this.#layOut((model) => contentsOperation(model, this.#viewId, field, value, kinds));
      } catch (error) {
        this.#flash((error as Error).message);
      }
    });
    this.#inspector.addEventListener('dd-flow-update', (e) => {
      const { element, direction } = (e as CustomEvent<{ element: string; direction: string }>)
        .detail;
      this.#layOut((model) => flowOperation(model, this.#viewId, element, direction));
    });
    // A predefined style's swatch: the selection gets its tag, or loses it when it has it.
    this.#inspector.addEventListener('dd-style-tag', (e) => {
      const { tag } = (e as CustomEvent<{ tag: string }>).detail;
      if (this.#viewId === undefined) {
        return;
      }
      const viewId = this.#viewId;
      const selection = this.#canvas.selection;
      this.#change(() => this.#session!.setStyleTag(viewId, selection, tag));
    });
    this.#inspector.addEventListener('dd-update-relationship', (e) => {
      const { relationship, name } = (
        e as CustomEvent<{ relationship: ModelRelationship; name: string | undefined }>
      ).detail;
      this.#updateRelationship(relationship, name);
    });
    on<{ id: string; box: Box; freeform: boolean }>('dd-drop', ({ id, box, freeform }) =>
      this.#change(() => this.#session!.drop(this.#viewId!, id, box, freeform)),
    );
    // The element stays selected under its new id (`edge.web` for `shop.web` moved into `edge`).
    const moveInto = (move: () => { id: string } | undefined) => {
      let after: string | undefined;
      this.#change(() => {
        after = move()?.id;
      });
      if (after !== undefined) {
        this.#canvas.selection = { elements: [after], relationships: [] };
      }
      this.#inspect();
    };
    on<{ id: string; parent: string; box: Box; freeform: boolean }>(
      'dd-reparent',
      ({ id, parent, box, freeform }) =>
        moveInto(() =>
          this.#session!.reparent(this.#viewId!, id, parent || undefined, box, freeform),
        ),
    );
    on<{ id: string; group: string; box: Box; freeform: boolean }>(
      'dd-regroup',
      ({ id, group, box, freeform }) =>
        moveInto(() =>
          this.#session!.regroup(this.#viewId!, id, group || undefined, box, freeform),
        ),
    );
    on<{ dropped: string; onto: string }>('dd-join', ({ dropped, onto }) => {
      let joined = false;
      this.#change(() => {
        this.#session!.joinInterfaces(this.#viewId!, dropped, onto);
        joined = true;
      });
      // The interface it joined stays, selected.
      if (joined) {
        this.#canvas.selection = { elements: [onto], relationships: [] };
      }
      this.#inspect();
    });
    on<{ ids: string[]; offset: Point }>('dd-move', ({ ids, offset }) =>
      this.#change(() => this.#session!.move(this.#viewId!, ids, offset)),
    );
    on<{ index: number; at: Point }>('dd-move-decoration', ({ index, at }) =>
      this.#change(() => this.#session!.moveDecoration(this.#viewId!, index, at)),
    );
    on<{ index: number; box: Box }>('dd-resize-decoration', ({ index, box }) =>
      this.#change(() => this.#session!.resizeDecoration(this.#viewId!, index, box)),
    );
    on<{ index: number }>('dd-fit-decoration', ({ index }) =>
      this.#change(() => this.#session!.fitDecoration(this.#viewId!, index)),
    );
    on<{ index: number; element: string; side: Placement }>(
      'dd-attach-decoration',
      ({ index, element, side }) =>
        this.#change(() => this.#session!.attachDecoration(this.#viewId!, index, element, side)),
    );
    on<{ from: ArrowTarget; to: ArrowTarget }>('dd-draw-arrow', ({ from, to }) =>
      this.#change(() => this.#session!.drawArrow(this.#viewId!, from, to)),
    );
    on<{ index: number; end: 'source' | 'target'; onto: ArrowTarget }>(
      'dd-reconnect-arrow',
      ({ index, end, onto }) =>
        this.#change(() => this.#session!.reconnectArrow(this.#viewId!, index, end, onto)),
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
    on<{ id: string; end: 'source' | 'target'; at: Point | undefined }>(
      'dd-fix-end',
      ({ id, end, at }) => this.#change(() => this.#session!.fixEnd(this.#viewId!, id, end, at)),
    );
    on<{ source: string; target: EndTarget }>('dd-connect', ({ source, target }) =>
      this.#change(() => this.#session!.connect(source, target)),
    );
    on<{ id: string; end: 'source' | 'target'; target: EndTarget }>(
      'dd-reconnect',
      ({ id, end, target }) => this.#reconnect(id, end, target),
    );
    on<{ id: string; name: string }>('dd-rename', ({ id, name }) =>
      this.#apply({ type: 'renameElement', id, name }),
    );
    on<{ id: string; label?: string }>('dd-relabel', ({ id, label }) =>
      this.#apply({ type: 'setRelationshipLabel', id, label }),
    );
    on<{ id: string; name: string }>('dd-rename-group', ({ id, name }) =>
      this.#renameGroup(id, name),
    );
    on('dd-rename-element', () => this.#renameSelected());
    this.#text.addEventListener('dd-reveal', (e) =>
      this.#revealOnCanvas((e as CustomEvent<{ offset: number }>).detail.offset),
    );
    // The text's cursor and pointer point at what they are on, on the canvas.
    this.#text.addEventListener('dd-caret', (e) => {
      this.#source = true;
      this.requestUpdate();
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
      if (!this.#session || scenario === undefined) {
        return;
      }
      this.#change(() => {
        this.#selectStep(this.#session!.editStepsOnCanvas(scenario, gesture));
      });
    });
    this.#steps.addEventListener('dd-scenario-title', (e) => {
      const { id, title } = (e as CustomEvent<ScenarioTitleDetail>).detail;
      this.#change(() => this.#session?.setScenarioTitle(id, title));
      this.#inspect();
    });
    this.#steps.addEventListener('dd-step-choose', (e) => {
      this.#canvas.selectedStep = (e as CustomEvent<{ row: number }>).detail.row;
    });
    on<{ zoom: number }>('dd-zoom', ({ zoom }) => this.#showZoom(zoom));
    on('dd-undo', () => this.#text.undo());
    on('dd-redo', () => this.#text.redo());

    // Global commands that CodeMirror also binds (notably Ctrl+Enter)
    // have to run before its own keymap. Leave normal text editing alone.
    this.addEventListener(
      'keydown',
      (e) => {
        if (
          this.presenting ||
          e.isComposing ||
          (e.target !== this.#text && e.target !== this.#canvas)
        ) {
          return;
        }
        const key = chord(e);
        if (!key) {
          return;
        }
        // A reassigned key must not also run the built-in canvas or editor command.
        const canvas = e.target === this.#canvas;
        const defaults = canvas
          ? ['rename', 'delete', 'undo', 'redo', 'select-all']
          : ['format', 'rename', 'complete'];
        if (
          defaults.some((id) => bindings[id] === key && this.#keys[id] !== key) &&
          (!canvas || !isTyping(e.composedPath()[0]))
        ) {
          e.stopPropagation();
          e.preventDefault();
          const assigned = Object.keys(this.#keys).find((id) => this.#keys[id] === key);
          if (assigned) {
            void actions[assigned]?.('');
          }
          return;
        }
        if (canvas) {
          return;
        }
        const action = [
          'present',
          'save',
          'save-as',
          'format',
          'complete',
          'quick-fix',
          'rename',
          'properties-panel',
          'text-pane',
        ].find((id) => this.#keys[id] === key);
        if (!action || (action === 'quick-fix' && !this.#fix())) {
          return;
        }
        e.stopPropagation();
        e.preventDefault();
        void actions[action]?.('');
      },
      true,
    );
    // Back in the window, an imported file edited meanwhile is read again.
    window.addEventListener('focus', () => void this.#refreshImports());
    // Another desktop window opened or saved a file: Open recent lists it here too.
    window.addEventListener('storage', (e) => {
      if (e.key === 'diadraw.recent') {
        this.requestUpdate();
      }
    });
    window.addEventListener('keydown', (e) => {
      if (this.presenting && !(e.target as Element).closest?.('input, textarea')) {
        // Presenting: + and - zoom, 0 fits the view again, and so do the editor's zoom keys.
        const key = chord(e);
        const bound = (id: string) =>
          !!key &&
          (key === this.#keys[id] ||
            (id === 'zoom-in' && key === 'Ctrl+Shift++' && this.#keys[id] === 'Ctrl+='));
        const plain = !e.metaKey && !e.ctrlKey && !e.altKey;
        const zoom: PresentZoom | undefined =
          (plain && (e.key === '+' || e.key === '=')) || bound('zoom-in')
            ? 'in'
            : (plain && e.key === '-') || bound('zoom-out')
              ? 'out'
              : (plain && e.key === '0') || bound('zoom-fit')
                ? 'fit'
                : bound('zoom-actual')
                  ? 'actual'
                  : undefined;
        if (zoom) {
          e.preventDefault();
          this.#presentZoom(zoom);
          return;
        }
      }
      if (this.presenting && !e.metaKey && !e.ctrlKey && !e.altKey) {
        // Presenting: Escape ends it; the arrows and Page Up and Down step through the views.
        const step =
          e.key === 'ArrowRight' || e.key === 'PageDown' || e.key === ' '
            ? 1
            : e.key === 'ArrowLeft' || e.key === 'PageUp'
              ? -1
              : 0;
        if (e.key === 'Escape') {
          this.#present(false);
        } else if (step && !(e.target as Element).closest?.('input, textarea')) {
          e.preventDefault();
          this.#stepView(step);
        }
        return;
      }
      if (e.defaultPrevented || this.presenting || this.querySelector('dialog[open]')) {
        return;
      }
      if (
        e.key === 'Escape' &&
        !this.#connecting &&
        !isTyping(e.composedPath()[0]) &&
        !this.querySelector('.menu.open')
      ) {
        this.#canvas.selection = { elements: [], relationships: [] };
        this.#inspect();
        this.#reveal(this.#canvas.selection);
        this.#canvas.focus();
        return;
      }
      if (e.key === 'Escape' && this.#connecting) {
        e.preventDefault();
        actions.cancel!('');
        return;
      }
      const field = isTyping(e.composedPath()[0]);
      const key = chord(e);
      if (!key) {
        return;
      }
      const action =
        Object.keys(this.#keys).find((id) => this.#keys[id] === key) ??
        (key === 'Ctrl+Shift++' && this.#keys['zoom-in'] === 'Ctrl+=' ? 'zoom-in' : undefined);
      if (!action) {
        return;
      }
      if (
        field &&
        !['save', 'save-as', 'open', 'help', 'present', 'format', 'quick-fix', 'complete'].includes(
          action,
        )
      ) {
        return;
      }
      const command = this.querySelector<HTMLButtonElement>(
        `header .menu [data-action="${action}"]`,
      );
      if (command?.disabled) {
        return;
      }
      e.preventDefault();
      void actions[action]?.('');
    });
  }

  // ── Document ──

  /** Loads a new document: a fresh editor history, layouts and selection. */
  #load(text: string, title?: string): void {
    // A tutorial runs in its practice diagram, which this replaces; an offer of one waits on.
    this.#tutorials.replaced();
    this.#fromLink = false;
    this.#initial = text;
    this.#connecting = undefined;
    this.#autoFit = true;
    if (title) {
      this.#files.file = { name: editorFileName(title), saved: text };
    }
    this.#session?.dispose();
    const session = this.dd!.createSession(text);
    this.#session = session;
    session.setCheckNotation(this.#text.checkNotation);
    // The session reports every change, whoever made it: typing, an undo, or a canvas gesture.
    session.on('change', (change) => this.#changed(change));
    session.on('libraries', () => this.#render());
    this.#bindImports(false);
    this.#canvas.selection = { elements: [], relationships: [] };
    this.#adopt(session.state());
    this.#text.load(text);
    this.#updateTitle();
    this.#fitPending = true;
    this.#render();
    void this.#fetchImports();
  }

  /**
   * Clear Canvas: the whole text becomes an empty diagram as one change in the shared undo
   * history. With unsaved changes it asks first.
   */
  async #clearCanvas(): Promise<void> {
    const action = clearAction(this.#text.text, this.#files.file?.saved);
    if (action === 'nothing') {
      return;
    }
    if (
      action === 'ask' &&
      !(await ask(
        'Clear the canvas? Everything in this diagram is removed, including changes that are not saved. Undo brings it back.',
      ))
    ) {
      return;
    }
    this.#canvas.selection = { elements: [], relationships: [] };
    this.#text.replace(EMPTY_DIAGRAM, 'input.clear');
    this.#inspect();
  }

  /**
   * Remove Import Properties: takes what an import wrote for its own format out of the text, as
   * one change in the shared undo history.
   */
  #removeImportProperties(): void {
    const dd = this.dd;
    if (!dd) {
      return;
    }
    const { edits, removed } = dd.removeImportProperties(this.#text.text);
    if (removed === 0) {
      this.#flash('No import properties to remove');
      return;
    }
    this.#text.applyEdits(edits, 'input.strip');
    this.#flash(`Removed ${removed} import ${removed === 1 ? 'property' : 'properties'}`);
  }

  /**
   * Reads the document's imports from where it is now (opened, or saved somewhere else): fetched
   * then, and read again when they arrive. `fetch` false leaves the fetching to the caller.
   */
  #bindImports(fetch = true): void {
    const session = this.#session;
    if (!session) {
      return;
    }
    const imports = new ImportedFiles(this.#files.file?.handle?.imports);
    this.#imports = imports;
    session.setImports(imports.path, imports.read);
    if (fetch) {
      this.#adopt(session.state());
      void this.#fetchImports();
    }
  }

  /**
   * Fetches the files the session asked for and has not got, and reads the text again with them
   * (and again for the files those import), while the session is still the document's.
   */
  async #fetchImports(): Promise<void> {
    const session = this.#session;
    const imports = this.#imports;
    if (!session || !imports) {
      return;
    }
    while (await imports.fetch()) {
      if (this.#session !== session) {
        return;
      }
      session.reloadImports();
      this.#adopt(session.state());
    }
  }

  /** Reads the imported files again (back in the window: one may have changed meanwhile). */
  async #refreshImports(): Promise<void> {
    const session = this.#session;
    const imports = this.#imports;
    if (!session || !imports || !(await imports.refresh()) || this.#session !== session) {
      return;
    }
    session.reloadImports();
    this.#adopt(session.state());
    void this.#fetchImports();
  }

  /** Brings the session to the editor's text (after typing or an undo). */
  #sync(text: string): void {
    // After a canvas change the session is already at this text; after typing it is not, and
    // setting it reports the change.
    if (this.#session && text !== this.#synced) {
      this.#session.setSource(text);
    }
  }

  /** The session changed: take its state, and bring the editor along when a gesture made it. */
  #changed(change: SessionChange): void {
    const update = change.update;
    // A gesture's change comes with the text it wrote; typing and undo bring the text themselves.
    this.#changedHow = update ? 'drawn' : 'typed';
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
    // A new `import` line asks for a file not fetched yet.
    if (this.#imports?.pending) {
      void this.#fetchImports();
    }
    const before = this.#text.text;
    if (!update || update.source === before) {
      return;
    }
    // The editor follows the session as one transaction (it then reports the text we have).
    // A minimal change lights up the lines it wrote (a whole reformatted file would light up all).
    this.#text.applyEdits(
      update.edits.length ? update.edits : [{ from: 0, to: before.length, insert: update.source }],
      undefined,
      update.minimal && update.edits.length > 0,
    );
    if (!update.minimal) {
      this.#flash('Reformatted the file to apply that change');
    }
  }

  /**
   * Takes over the state of the session, the model, its problems and its views, and refreshes the
   * properties. `#render` draws the view.
   */
  #adopt(state: SessionState): void {
    this.#model = state.model;
    this.#diagnostics = state.diagnostics;
    this.#views = state.views.map((v) => v.id);
    this.#writtenViews = state.views.filter((v) => !v.implied).map((v) => v.id);
    this.#synced = this.#session?.source;
    this.#mapped = undefined;
    this.#inspect();
  }

  /**
   * The properties panel, always beside the canvas, shows the one selected element or
   * relationship, as the model has it now; with nothing selected, the document's theme and
   * styles; with several, a note saying so.
   */
  #inspect(): void {
    this.requestUpdate();
    const { elements, relationships, decorations = [], groups = [] } = this.#canvas.selection;
    if (
      elements.length !== this.selection.elements ||
      relationships.length !== this.selection.relationships ||
      groups.length !== this.selection.groups ||
      decorations.length !== this.selection.decorations
    ) {
      this.selection = {
        elements: elements.length,
        relationships: relationships.length,
        groups: groups.length,
        decorations: decorations.length,
      };
    }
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
      this.#inspector.origins = model && element ? styleOrigins(model, element, this.#viewId) : {};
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
          inspected?.style?.bodyFill !== undefined);
      this.#inspector.element = inspected;
    }
    // One note, text, box, legend or arrow alone: its own properties, of this view only.
    const [index] = decorations;
    const decoration =
      index !== undefined &&
      decorations.length === 1 &&
      elements.length === 0 &&
      relationships.length === 0 &&
      groups.length === 0 &&
      this.#viewId !== undefined
        ? model?.views[this.#viewId]?.decorations?.[index]
        : undefined;
    this.#decorationInspector.decoration =
      model && decoration
        ? {
            index: index!,
            model,
            view: model.views[this.#viewId!]!,
            decoration,
            drawn: { ...this.#canvas.drawnDecoration(index!), nodes: this.#canvas.boxes },
          }
        : undefined;
    // One group alone: its title.
    const [group] = groups;
    const items = elements.length + relationships.length + groups.length + decorations.length;
    const one = items === 1;
    this.#groupInspector.group = one && group !== undefined ? model?.groups[group] : undefined;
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
    this.#stylePanel.kinds = model ? kindFields(model, choices) : [];
    this.#stylePanel.kindChoices = kindChoices(choices);
    const libraries = this.dd?.libraries() ?? [];
    this.#stylePanel.imports = model ? importFields(model, libraries) : [];
    this.#stylePanel.importChoices = model ? importChoices(model, libraries) : [];
    this.#inspector.flow =
      model && elements.length === 1 && shown !== undefined
        ? containerFlow(model, this.#rendered, shown)
        : undefined;

    // The document's fields when nothing is selected (a note, text, box or legend has its own).
    const document =
      selected === 0 && decorations.length === 0 && groups.length === 0 ? model : undefined;
    this.#stylePanel.kindText = model ? showsKindText(model) : true;
    this.#stylePanel.layout = document && viewLayout(document, this.#viewId);
    this.#stylePanel.contents = document && viewContents(document, this.#viewId);
    this.#stylePanel.fields = document && documentFields(document, this.#viewId);
    // A view of a scenario shows its steps below, whatever is selected.
    const scenario = this.#scenario();
    this.#steps.scenario = this.#model?.scenarios?.find((s) => s.id === scenario);
    if (scenario !== undefined && this.#session) {
      const panel = this.#session.scenarioSteps(scenario);
      this.#steps.templates = panel.templates;
      this.#steps.rows = panel.rows;
    } else {
      this.#steps.rows = undefined;
    }
    this.note =
      !this.#inspector.hidden ||
      !this.#decorationInspector.hidden ||
      !this.#groupInspector.hidden ||
      !this.#stylePanel.hidden ||
      (selected === 0 && !this.#steps.hidden)
        ? undefined
        : items > 1
          ? `${items} items selected. Select one element, relationship or group to edit its properties.`
          : 'Nothing to edit here.';
  }

  /** The scenario the current view draws, if it draws one. */
  #scenario(): string | undefined {
    return this.#viewId === undefined ? undefined : this.#model?.views[this.#viewId]?.scenario;
  }

  /** A steps panel edit, as one undo step: the error to show, or undefined when it applied. */
  #editSteps(edit: StepEdit, row: number | undefined, text: string): string | undefined {
    const scenario = this.#scenario();
    if (!this.#session || scenario === undefined) {
      return 'This view draws no scenario';
    }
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
    if (!model || !before) {
      return;
    }
    // The Shape and Style fields are the element's own style block,
    // written after the rest, and only when one of them was edited.
    let element = typedElement;
    let look: Readonly<Record<string, string>> | undefined;
    const shown = withOwnLook(model, before);
    if (
      element.shape !== shown.shape ||
      JSON.stringify(element.style ?? {}) !== JSON.stringify(shown.style ?? {})
    ) {
      look = wantedLook(element.shape, element.style);
    }
    const { shape: _shape, style: _style, ...rest } = element;
    element = {
      ...rest,
      ...(before.shape !== undefined && { shape: before.shape }),
      ...(before.style !== undefined && { style: before.style }),
    };
    // A value written for a fact that names an element (picked, or typed) is marked as one, as
    // the native apps' update does, so the text writes the shortest name that reaches it.
    if (this.#session) {
      try {
        element = this.#session.markElementFacts(element);
      } catch (error) {
        // An element the core cannot read back: apply refuses it below, with the reason.
        if (!(error instanceof DiaDrawError)) {
          throw error;
        }
      }
    }
    const operations: Operation[] = [];
    if (JSON.stringify(element) !== JSON.stringify(before)) {
      operations.push({ type: 'updateElement', element });
    }
    // Shared styles only when that field was edited, so a kind or tag change alone never touches them.
    if (typedStyles !== sharedStyles(model, before)) {
      try {
        const op = sharedStylesOperation(model, element, typedStyles);
        if (op) {
          operations.push(op);
        }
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
      if (look && !sharedEdited) {
        own = ownStyleOperation(model, element.id, look);
      }
    } catch (error) {
      this.#flash((error as Error).message);
      return;
    }
    if (own) {
      operations.push(own);
    }
    if (operations.length > 0) {
      this.#apply(operations.length === 1 ? operations[0]! : { type: 'batch', operations });
    }
    const now = this.#model;
    if (look && sharedEdited && now?.elements[element.id]) {
      try {
        const after = ownStyleOperation(now, element.id, look);
        if (after) {
          this.#apply(after);
        }
      } catch (error) {
        this.#flash((error as Error).message);
      }
    }
  }

  /** Runs a session change; the editor follows through the session's `change` event. */
  /**
   * Sizes elements (by default the selected ones, or the selected note, text or legend) to fit
   * their content in the current view.
   */
  #fit(ids: readonly string[] = this.#canvas.selection.elements): void {
    const viewId = this.#viewId;
    if (!this.#session || viewId === undefined) {
      return;
    }
    const decoration = this.#canvas.fittable;
    if (ids.length) {
      this.#change(() => this.#session!.fit(viewId, [...ids]));
    } else if (decoration !== undefined) {
      this.#change(() => this.#session!.fitDecoration(viewId, decoration));
    }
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
    if (label === null) {
      return;
    }
    this.#change(() =>
      label.trim() === ''
        ? session.drawAsLine(view, line)
        : session.drawAsConnectors(view, line, label.trim()),
    );
  }

  /**
   * Runs an edit of the session. What the core refuses shows as a message; any other error is
   * thrown.
   */
  #change(run: () => void): void {
    try {
      run();
    } catch (error) {
      if (error instanceof DiaDrawError) {
        this.#flash(error.message);
      } else {
        throw error;
      }
    }
  }

  /** Writes a field of the note, text, box, legend or arrow that the properties show. */
  #editDecoration(field: DecorationField, value: string): void {
    const shown = this.#decorationInspector.decoration;
    if (!shown || !this.#session) {
      return;
    }
    const { index, view } = shown;
    const session = this.#session;
    this.#change(() => {
      const decoration = editedDecoration(shown, field, value);
      const problem =
        field === 'name'
          ? session.decorationNameProblem(view.id, index, decoration.name ?? '')
          : undefined;
      if (problem !== undefined) {
        throw new DiaDrawError(problem);
      }
      if (decoration !== shown.decoration) {
        const { edits } = session.apply({
          type: 'replaceDecoration',
          view: view.id,
          index,
          decoration,
        });
        if (edits.length > 0) {
          this.#canvas.keepWhenDrawn(index);
        }
      }
    });
    this.#inspect();
  }

  /** Applies one operation to the session, and shows why when the core refuses it. */
  #apply(operation: Operation): void {
    this.#change(() => this.#session!.apply(operation));
  }

  /** Imports a file, once it is here to be read, unless another import is asked for meanwhile. */
  async #importFile(operation: Operation): Promise<void> {
    const session = this.#session;
    const asked = ++this.#importAsked;
    const refused = await importFile({
      edit: () => {
        try {
          session?.apply(operation);
          return undefined;
        } catch (error) {
          if (error instanceof DiaDrawError) {
            return error.message;
          }
          throw error;
        }
      },
      files: () => this.#imports,
      wanted: () => this.#session === session && this.#importAsked === asked,
    });
    if (refused !== undefined) {
      this.#flash(refused);
    }
  }

  /** Changes how the view is laid out; a refused change puts the panel's pickers back. */
  #layOut(edit: (model: Model) => Operation | undefined): void {
    this.#change(() => {
      const operation = this.#model && edit(this.#model);
      if (operation) {
        this.#session!.apply(operation);
      }
    });
    this.#inspect();
  }

  /** Adds an element of this kind to the view shown, and selects it. */
  #addElement(kind: string): void {
    const view = this.#viewId === undefined ? undefined : this.#model?.views[this.#viewId];
    // A row (an ER attribute) goes into the one selected table or row (an entity), a port (a UML
    // pin) onto the one selected element; anything else into the view's scope.
    const { elements } = this.#canvas.selection;
    const parent =
      (elements.length === 1 && this.#viewId !== undefined
        ? this.#session!.rowParent(this.#viewId, kind, elements[0])
        : undefined) ?? view?.scope;
    let created: string | undefined;
    this.#change(() => {
      created = this.#session!.create(kind, {
        ...(parent !== undefined && { parent }),
        ...(view !== undefined && { view: view.id }),
      }).id;
    });
    this.#selectAdded(created);
  }

  /**
   * Selects an element just added. When the next draw leaves it out (the view's `exclude` takes it,
   * or it is no participant of the view's scenario yet), a message says so: it is in the file.
   */
  #selectAdded(created: string | undefined): void {
    if (created !== undefined) {
      this.#canvas.selection = { elements: [created], relationships: [] };
      this.#added = created;
    }
    this.#inspect();
  }

  /**
   * Annotate: a note, text, box or legend in the view shown, where the palette puts it (a note
   * beside the one selected element, a box around the selection, else in the middle of what the
   * canvas shows), selected and shown in the properties in its place.
   */
  #annotate(kind: AnnotateDetail['kind']): void {
    const view = this.#viewId;
    const session = this.#session;
    if (view === undefined || !session) {
      return;
    }
    const before = this.#model?.views[view]?.decorations?.length ?? 0;
    const { elements } = this.#canvas.selection;
    this.#change(() => {
      session.addDecoration(view, kind, elements, this.#canvas.visibleCentre());
    });
    if ((this.#model?.views[view]?.decorations?.length ?? 0) > before) {
      this.#canvas.selectWhenDrawn(before);
    }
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
      created = this.#session!.create('port', {
        parent: owner,
        ...(this.#viewId !== undefined && { view: this.#viewId }),
      }).id;
    });
    this.#selectAdded(created);
  }

  /**
   * Add Provided Interface or Add Required Interface: a ball or a socket beside the one selected
   * element or port, with its line; the interface is selected in its place.
   */
  #addInterface(provided: boolean): void {
    const { elements } = this.#canvas.selection;
    const owner = elements.length === 1 ? elements[0] : undefined;
    if (owner === undefined) {
      this.#flash('Select one element or port to add an interface to it');
      return;
    }
    let created: string | undefined;
    this.#change(() => {
      created = this.#session!.addInterface(owner, provided, this.#viewId).id;
    });
    this.#selectAdded(created);
  }

  /** Remove from This View: the selected shapes leave the view shown; the file keeps them. */
  #removeFromView(): void {
    const view = this.#viewId;
    const session = this.#session;
    const { selection } = this.#canvas;
    if (
      view === undefined ||
      !session ||
      !(selection.elements.length || selection.groups?.length)
    ) {
      this.#flash('Select a shape to leave it out of this view');
      return;
    }
    this.#change(() => {
      if (session.removeFromView(view, selection)) {
        this.#canvas.selection = { elements: [], relationships: [] };
      }
    });
    this.#inspect();
  }

  /** Group Selection: the selected shapes go in a new group, whose title is then open for typing. */
  #group(): void {
    const view = this.#viewId;
    const session = this.#session;
    if (view === undefined || !session) {
      return;
    }
    this.#change(() => {
      this.#canvas.editWhenDrawn(session.group(view, this.#canvas.selection, NEW_GROUP).id);
      this.#reveal(this.#canvas.selection);
    });
    this.#inspect();
  }

  /** Ungroup: dissolves the selected groups, and selects what was in them. */
  #ungroup(): void {
    const session = this.#session;
    const model = this.#model;
    if (!session || !model) {
      return;
    }
    const { selection } = this.#canvas;
    this.#change(() => {
      session.ungroup(selection);
      this.#canvas.selection = selectedOnceUngrouped(model, selection);
      this.#reveal(this.#canvas.selection);
    });
    this.#inspect();
  }

  /** Gives a layer command for the selected elements. */
  #layer(pick: LayerPick | undefined): void {
    const view = this.#viewId;
    const session = this.#session;
    if (view === undefined || !session || !pick) {
      return;
    }
    this.#change(() => {
      session.layer(view, pick.command, this.#canvas.selection.elements, pick.tag);
    });
  }

  /** What the layer commands do for the selection, worked out again when it or the model changes. */
  #layers(): readonly LayerChoice[] {
    const view = this.#viewId;
    const model = this.#model;
    if (!this.selection.elements || view === undefined || !this.#session || !model) {
      return [];
    }
    const ids = this.#canvas.selection.elements;
    const known = this.#layerChoices;
    if (
      known?.model !== model ||
      known.view !== view ||
      known.ids.length !== ids.length ||
      known.ids.some((id, n) => id !== ids[n])
    ) {
      const choices = this.#session.layerChoices(view, ids);
      this.#layerChoices = { model, view, ids: [...ids], choices };
      return choices;
    }
    return known.choices;
  }

  /** The ways the one selected element can move in the text; none without one. */
  #reorders(): readonly Reorder[] {
    const view = this.#viewId;
    // The first draw comes before the canvas is there, with nothing selected.
    const element = alone(this.selection).shape ? this.#canvas.selection.elements[0] : undefined;
    return element === undefined || view === undefined
      ? []
      : (this.#session?.reorders(view, element) ?? []);
  }

  /** Edit › Order: moves the selected element by one place in the text. */
  #reorder(way: Reorder): void {
    const view = this.#viewId;
    const session = this.#session;
    const element = alone(this.selection).shape ? this.#canvas.selection.elements[0] : undefined;
    if (view === undefined || !session || element === undefined) {
      return;
    }
    const was = this.#rendered?.nodes[element];
    this.#change(() => {
      const id = session.reorder(view, element, way)?.id;
      if (id === undefined) {
        return;
      }
      if (was && (way === 'up' || way === 'down')) {
        this.#reordered = { id, way, was };
      }
      this.#canvas.selection = { elements: [id], relationships: [] };
      this.#reveal(this.#canvas.selection);
    });
    this.#inspect();
  }

  /** Changes a group's title; it stays selected under the id that the new title gives it. */
  #renameGroup(id: string, name: string): void {
    const session = this.#session;
    if (!session) {
      return;
    }
    this.#change(() => {
      const now = session.renameGroup(id, name).id;
      const { selection } = this.#canvas;
      this.#canvas.selection = {
        ...selection,
        groups: (selection.groups ?? []).map((g) => (g === id ? now : g)),
      };
      this.#reveal(this.#canvas.selection);
    });
    this.#inspect();
  }

  /** Provided ⇄ Required: switches the one selected line between providing and requiring. */
  #switchInterface(): void {
    const { elements, relationships } = this.#canvas.selection;
    const [line] = relationships;
    const session = this.#session;
    if (
      !session ||
      line === undefined ||
      relationships.length !== 1 ||
      elements.length !== 0 ||
      !session.isInterfaceLine(line)
    ) {
      this.#flash('Select one line that provides or requires an interface to switch it');
      return;
    }
    this.#change(() => session.switchInterfaceLine(line));
  }

  /**
   * Adds an element of a built-in library's kind (`flowchart:loop`) under the alias the document
   * uses for the library, adding its library import first when it has none (`import "flowchart" as fc`).
   */
  #addLibraryKind(value: string): void {
    const [name = '', id = ''] = value.split(':');
    const info = this.#addLibraries.get(name);
    if (!info || !this.#session) {
      return;
    }
    let alias = this.#model?.libraries?.find((u) => u.name === name)?.alias;
    if (!alias) {
      const free = this.#session.newLibraryAlias(name);
      this.#apply({
        type: 'useLibrary',
        // No range: a built-in library comes with the app (`import "flowchart" as fc`).
        use: { name, range: '*', alias: free },
      });
      if (!this.#model?.libraries?.some((u) => u.alias === free)) {
        return; // refused
      }
      alias = free;
      // Two steps here (the WASM session has no create operation to batch with the use line):
      // the use goes away again when the element is refused.
      const before = Object.keys(this.#model?.elements ?? {}).length;
      this.#addElement(`${alias}:${id}`);
      if (Object.keys(this.#model?.elements ?? {}).length === before) {
        this.#apply({ type: 'unuseLibrary', alias: free });
      }
      return;
    }
    this.#addElement(`${alias}:${id}`);
  }

  /** Open the existing view scoped to the selected element. */
  /** Shows the view of what the selected element holds, writing one the first time. */
  #openInside(): void {
    const { elements } = this.#canvas.selection;
    const element = elements.length === 1 ? elements[0] : undefined;
    if (element === undefined) {
      this.#flash('Select one element to open what it holds');
      return;
    }
    const { view, exists } = insideView(this.#model, element);
    if (exists) {
      this.#showView(view);
      return;
    }
    if (!this.#session!.canContain(element)) {
      this.#flash('This element can’t contain other elements');
      return;
    }
    this.#change(() => {
      this.#session!.addView(view, element);
      this.#showView(view);
    });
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

  /** F2 on the canvas: renames the one selected element, or types over the selected group's title. */
  #renameSelected(): void {
    const { elements } = this.#canvas.selection;
    const { shape, group } = alone(this.selection);
    if (group) {
      this.#canvas.editLabel();
    } else {
      this.#askRenameElement(shape ? elements[0] : undefined);
    }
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
    this.#dialog.show(
      'Rename',
      nameField(localId(this.#model.elements[id]), 'Identifier'),
      'Rename',
      (_, data) => {
        this.#renameElement(id, String(data.get('name')).trim());
      },
    );
  }

  /** The views, for the menus that list them. */
  #viewsShown(): ViewsShown {
    return {
      views: this.views,
      writtenViews: this.#writtenViews,
      current: this.#viewId ?? '',
      scenario: ownScenario(this.#model, this.#viewId)?.id,
    };
  }

  /** Remove Scenario: asks first, then takes the scenario the view draws out with its views. */
  #askRemoveScenario(): void {
    const scenario = ownScenario(this.#model, this.#viewId);
    if (!this.#model || !scenario) {
      return;
    }
    this.#dialog.show(
      'Remove scenario',
      html`${scenarioRemovalQuestion(this.#model.views, scenario)}`,
      'Remove',
      () => {
        this.#change(() => this.#session?.removeScenario(scenario.id));
        this.#render();
      },
    );
  }

  /** Moves a view past another one in the text, which is the order the menus list them in. */
  #moveView(id: string, past: string): void {
    this.#change(() => this.#session?.moveView(id, past));
    this.#render();
  }

  /** New, Rename or Remove View: asks for a name where one is needed, then edits the text. */
  #viewAction(action: 'new' | 'rename' | 'remove', given?: string): void {
    const session = this.#session;
    const current = this.#viewId;
    if (!session || current === undefined) {
      return;
    }
    if (given === undefined) {
      if (action === 'remove') {
        if (canRemoveView(this.#viewsShown())) {
          this.#dialog.show(
            'Remove view',
            html`${viewRemovalQuestion(this.#model?.views ?? {}, current)}`,
            'Remove',
            () => this.#viewAction(action, ''),
          );
        }
      } else {
        this.#dialog.show(
          action === 'new' ? 'New view' : 'Rename view',
          nameField(action === 'new' ? session.freshViewId() : current, 'View name'),
          action === 'new' ? 'Create' : 'Rename',
          (_, data) => this.#viewAction(action, String(data.get('name'))),
        );
      }
      return;
    }
    const name = action === 'remove' ? null : given;
    let applied = false;
    this.#change(() => {
      const scope = this.#model?.views[current]?.scope;
      if (action === 'new') {
        session.addView(name!, scope);
      } else if (action === 'rename') {
        session.renameView(current, name!);
      } else {
        session.removeView(current);
      }
      applied = true;
    });
    // Show the new or renamed view (the core trims the name); after a removal #render moves to
    // the first view left.
    if (applied && name !== null) {
      this.#viewId = name.trim();
    }
    this.#render();
  }

  /**
   * New Sequence Diagram: asks for the scenario's name, adds it with a first message between two
   * elements of the current view, and shows the view that draws it.
   */
  #newScenario(given?: string, starter = false): void {
    const session = this.#session;
    if (!session) {
      return;
    }
    if (given === undefined) {
      const empty = !Object.keys(this.#model?.elements ?? {}).length;
      this.#dialog.show(
        'New sequence diagram',
        html`${nameField(session.freshScenarioId(), 'Scenario name')}
        ${
          empty
            ? html`<label
                >Participants
                <select name="participants">
                  <option value="starter">Add a person and a system with a first message</option>
                  <option value="empty">Start with no participants</option>
                </select>
              </label>`
            : nothing
        }`,
        'Create',
        (_, data) =>
          this.#newScenario(String(data.get('name')), data.get('participants') === 'starter'),
      );
      return;
    }
    const name = given.trim();
    this.#change(() => {
      if (starter) {
        // Prepare the participants and the scenario together so Undo removes all three.
        const draft = this.dd!.createSession(this.#text.text);
        try {
          draft.create('person', { name: 'User' });
          draft.create('system', { name: 'System' });
          const update = draft.addScenario(name, this.#viewId);
          this.#text.replace(update.source, 'input.sequence');
        } finally {
          draft.dispose();
        }
      } else {
        session.addScenario(name, this.#viewId);
      }
      this.#canvas.selection = { elements: [], relationships: [] };
      if (this.#mode === 'Source') {
        this.#workspace('Split');
      }
      this.#showView(name);
      this.#togglePane('properties', true);
      requestAnimationFrame(() => this.#steps.scrollIntoView({ block: 'nearest' }));
    });
  }

  /**
   * The session, while it has the editor's text, so that offsets mean the same in both; undefined
   * in the middle of an edit.
   */
  #inStep(): Session | undefined {
    return this.#text.text === this.#synced ? this.#session : undefined;
  }

  /** The source map of the current text, from the session's own parse of it. */
  #sourceMap(): SourceMap | undefined {
    const session = this.#inStep();
    if (!session) {
      return undefined;
    }
    this.#mapped ??= session.sourceMap();
    return this.#mapped;
  }

  /** What the text declares at `offset`. */
  #declaredAt(offset: number): Declared {
    return this.#inStep()?.declaredAt(offset) ?? {};
  }

  /**
   * The element whose name the text has at `offset`: its declaration's name, or a reference to it
   * (its id, or a name that only one element's id ends with).
   */
  #elementNamedAt(offset: number): string | undefined {
    const map = this.#sourceMap();
    const model = this.#model;
    if (!map || !model) {
      return undefined;
    }
    for (const [id, e] of Object.entries(map.elements)) {
      if (e.name.from <= offset && offset <= e.name.to) {
        return id;
      }
    }
    const text = this.#text.text;
    const word = /[\w.-]/;
    let from = offset;
    let to = offset;
    while (from > 0 && word.test(text[from - 1]!)) {
      from--;
    }
    while (to < text.length && word.test(text[to]!)) {
      to++;
    }
    const name = text.slice(from, to).replace(/^\.+|\.+$/g, '');
    if (!name) {
      return undefined;
    }
    if (model.elements[name]) {
      return name;
    }
    const ends = Object.keys(model.elements).filter((id) => id.endsWith(`.${name}`));
    return ends.length === 1 ? ends[0] : undefined;
  }

  /**
   * Selecting on the canvas marks the selection's declarations in the text, and one element moves
   * the text cursor to its name.
   */
  #reveal(selection: Selection): void {
    const map = this.#sourceMap();
    if (!map) {
      return;
    }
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
    if (!group) {
      return;
    }
    const text = this.#text.text;
    let to = group.body.from;
    while (to > group.decl.from && /[ \t]/.test(text[to - 1]!)) {
      to--;
    }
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
      if (view !== undefined && this.#views.includes(view)) {
        this.#showView(view);
      } else {
        this.#flash('Nothing on the canvas is declared there');
      }
      return;
    }
    const drawn = this.#rendered;
    if (drawn && !(element ? showsElement(drawn, id) : drawn.ends[id])) {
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

  // ── Tutorials ──

  /**
   * Help › Tutorials: opens `tutorial`'s practice diagram and starts it there, asking first when
   * that discards changes. A tutorial whose bar was closed with its practice diagram still open
   * goes on at the step it was on.
   */
  async #takeTutorial(tutorial: Tutorial): Promise<void> {
    const taken = this.#tutorials.tutorial === tutorial && !this.#tutorials.finished;
    if (!(taken && this.#tutorials.reopen())) {
      if (!(await this.#leavable())) {
        return;
      }
      // An offer that waits is re-worded for the practice diagram as that opens (`#load`), and
      // the first step's bar takes its place at once.
      this.#fresh(tutorial.document, tutorial.name);
      this.#tutorials.start(tutorial);
    }
    // Its steps are done in the text and on the canvas.
    if (this.#mode !== 'Split') {
      this.#workspace('Split');
    }
  }

  /**
   * Whether a tutorial's practice diagram may take the open diagram's place. It asks first when
   * that loses unsaved changes, or a diagram that came by a share link and was not saved since:
   * no undo reaches it afterwards, and only its link opens it again.
   */
  async #leavable(): Promise<boolean> {
    switch (asksFirst({ dirty: this.#dirty, linked: this.#fromLink })) {
      case 'changes':
        return this.#replaceable();
      case 'link':
        return ask(LEAVE_LINKED);
      default:
        return true;
    }
  }

  /**
   * At the start: the tutorial the last visit left goes on at its step when the working copy
   * restored (`restored`) is its practice diagram; a place that is no longer true is forgotten.
   */
  #resumeTutorial(restored: boolean): void {
    const place = readPlace();
    if (!place) {
      return;
    }
    const tutorial = resumable(place, TUTORIALS, restored ? this.#files.file : undefined);
    const origin = tutorial && this.#opened(tutorial.document);
    if (tutorial && origin) {
      this.#tutorials.resume(tutorial, origin, place);
    } else {
      writePlace(undefined);
    }
  }

  /** The document as a tutorial sees it now; none before one is open. */
  #snapshot(): Snapshot | undefined {
    const model = this.#model;
    return (
      model && {
        model,
        view: this.#viewId,
        source: this.#text.text,
        map: this.#sourceMap(),
        errors: this.#diagnostics.some((d) => d.severity === 'error'),
        warnings: this.#diagnostics.filter((d) => d.severity === 'warning'),
        draws: this.#draws(model, this.#text.text),
        redraws: this.#redraws(this.#text.text),
      }
    );
  }

  /**
   * What a tutorial's snapshot of the document with this `model` and text says its views draw
   * (`drawsOf`): the app's session lays a view out while the app still has that document, and a
   * session opened with the text does after that. Laid out afresh either way, since the drawing
   * on the canvas is the last one that could be laid out.
   */
  #draws(model: Model, source: string): NonNullable<Snapshot['draws']> {
    return drawsOf(
      () => this.#model === model,
      (view) => this.#laidOut(view),
      (view) => this.#laidOutIn(source, view),
    );
  }

  /**
   * What a tutorial's snapshot of the document `source` says of its drawing after a change
   * (`redrawsOf`): a session opened with the text does the operations and draws the view
   * (`drawnIn`), so the document the app has stays as it is.
   */
  #redraws(source: string): NonNullable<Snapshot['redraws']> {
    return redrawsOf(drawnIn(this.dd, source));
  }

  /** `view` as the session lays it out now; none when it cannot be laid out. */
  #laidOut(view: string): RenderedView | undefined {
    try {
      return this.#session?.render(view);
    } catch {
      return undefined;
    }
  }

  /**
   * The hint that dropping `element` at `box` in `view` would write, placed by its neighbours;
   * none when it would write none, or the view cannot be laid out.
   */
  #placed(view: string, element: string, box: Box): LayoutHint | undefined {
    try {
      return this.#session?.dropHint(view, element, box, false);
    } catch {
      return undefined;
    }
  }

  /** `view` of the document `text`, laid out by a session of its own; none when it cannot be. */
  #laidOutIn(text: string, view: string): RenderedView | undefined {
    const session = this.dd?.createSession(text);
    try {
      return session?.render(view);
    } catch {
      return undefined;
    } finally {
      session?.dispose();
    }
  }

  /** `text` as a tutorial sees a document just opened with it, before a view is drawn. */
  #opened(text: string): Snapshot | undefined {
    const dd = this.dd;
    if (!dd) {
      return undefined;
    }
    const session = dd.createSession(text);
    try {
      const { model, diagnostics } = session.state();
      return {
        model,
        view: undefined,
        source: text,
        map: dd.parse(text).sourceMap,
        errors: diagnostics.some((d) => d.severity === 'error'),
        warnings: diagnostics.filter((d) => d.severity === 'warning'),
        draws: this.#draws(model, text),
        redraws: this.#redraws(text),
      };
    } finally {
      session.dispose();
    }
  }

  /**
   * What the tutorials may use of the app: its document, its drawing, its status line and its bar.
   */
  #tutorialHost(): TutorialHost {
    return {
      alt: isApple(platform()) ? 'Option' : 'Alt',
      snapshot: () => this.#snapshot(),
      read: (text) => this.#opened(text),
      drawn: (view) => (view === this.#viewId ? this.#rendered : this.#laidOut(view)),
      placed: (view, element, box) => this.#placed(view, element, box),
      perform: (action) => this.#perform(action),
      replace: (text) => this.#text.replace(text),
      tell: (message) => this.#flash(message),
      take: (tutorial) => void this.#takeTutorial(tutorial),
      offering: () => rememberOffer(),
      show: (bar) => {
        // The bar goes with the focus in it (its close button, a choice of its finish): the
        // canvas takes the focus, so the keys still have somewhere to act.
        if (!bar && this.querySelector<TutorialBarElement>('dd-tutorial')?.focused) {
          this.#canvas.focus();
        }
        this.tutorial = bar;
      },
      mark: (rings, written) => {
        this.#rings = rings;
        this.#text.tutorialMarks(rings.text, written);
        this.#showRings();
      },
      // Only the first window restores a working copy, so only it keeps a place to go back to:
      // a second window would overwrite, or forget, the place of the first.
      remember: (place) => {
        if (this.#files.keepsDraft) {
          writePlace(place);
        }
      },
      // Every window may add to the list of finished tutorials: it only grows.
      finished: (tutorial) => {
        if (!this.#finished.has(tutorial.id)) {
          this.#finished.add(tutorial.id);
          rememberFinished(tutorial.id);
          this.requestUpdate();
        }
      },
    };
  }

  /**
   * An edit of a relationship in the properties panel: `relationship` as the panel shows it, its
   * look of its own in `style`, and `name` as its Name field has it (none: an id derived from its
   * ends). A look needs the `style` block that names the line, so a line without a name is named
   * first. Show me styles a line through here too.
   */
  #updateRelationship(relationship: ModelRelationship, name: string | undefined): void {
    const id = writeRelationship(
      {
        model: () => this.#model,
        lineName: (line) => this.#session?.lineName(line) ?? '',
        apply: (operation) => this.#apply(operation),
        update: (typed, named) => {
          let written: string | undefined;
          this.#change(() => {
            written = this.#session!.updateRelationship(typed, named).id;
          });
          return written;
        },
        tell: (message) => this.#flash(message),
      },
      relationship,
      name,
    );
    // A new name is a new id: keep the line selected under it.
    if (id !== undefined && id !== relationship.id) {
      this.#canvas.selection = { elements: [], relationships: [id] };
      this.#inspect();
    }
  }

  /** An end of line `id` dropped on `target`: by a drag of the circle at that end, or by Show me. */
  #reconnect(id: string, end: 'source' | 'target', target: EndTarget): void {
    let after: string | undefined;
    this.#change(() => {
      after = this.#session!.reconnect(id, end, target)?.id;
    });
    // The line stays selected under its new id (a derived id follows its endpoints).
    if (after !== undefined) {
      this.#canvas.selection = { elements: [], relationships: [after] };
    }
    this.#inspect();
  }

  /** Show me: does a step for the person, through what their own gesture would call. */
  #perform(action: DemoAction): void {
    const session = this.#session;
    if (!session) {
      return;
    }
    switch (action.kind) {
      case 'apply': {
        // What it adds is drawn in the view shown, as a box added on the canvas is.
        const view = this.#viewId;
        const show =
          view !== undefined && action.show?.length ? { view, elements: action.show } : undefined;
        this.#change(() => session.apply(action.operation, show));
        // The view the step is about (one just added, one that now picks otherwise) is shown.
        if (action.view !== undefined && this.#views.includes(action.view)) {
          this.#showView(action.view);
        }
        break;
      }
      case 'connect':
        this.#change(() => session.connect(action.from, action.to));
        break;
      case 'leave-out':
        this.#showView(action.view);
        this.#change(() => {
          const left = { elements: [action.element], relationships: [] };
          // As Remove from this view leaves it: the box it took out is not selected. What else
          // the person selected stays.
          if (session.removeFromView(action.view, left)) {
            const { selection } = this.#canvas;
            this.#canvas.selection = {
              ...selection,
              elements: selection.elements.filter((id) => id !== action.element),
            };
          }
        });
        this.#inspect();
        break;
      case 'drop':
        this.#showView(action.view);
        this.#change(() => session.drop(action.view, action.element, action.box, action.freeform));
        break;
      case 'show-view':
        this.#showView(action.view);
        break;
      case 'style-line': {
        // As the properties panel sends the line once this look is picked in it.
        const asked = this.#model && restyled(this.#model, action.id, action.style);
        if (asked) {
          this.#updateRelationship(asked.relationship, asked.name);
        }
        break;
      }
      case 'reconnect':
        this.#reconnect(action.id, action.end, action.onto);
        break;
      case 'step-gesture':
        this.#showView(action.view);
        this.#change(() => {
          this.#selectStep(session.editStepsOnCanvas(action.scenario, action.gesture));
        });
        break;
      case 'add-steps':
        this.#showView(action.view);
        this.#change(() => {
          const added = stepsAdded(this.dd!, this.#text.text, action.scenario, action.steps);
          if (added) {
            this.#text.applyEdits([added], 'input.sequence', true);
          }
        });
        break;
    }
  }

  /** Selects the row that a step gesture left, in the Steps panel and on the canvas. */
  #selectStep(edited: ReturnType<Session['editStepsOnCanvas']>): void {
    if (edited.update !== undefined) {
      this.#steps.selected = edited.row;
      this.#canvas.selectedStep = edited.row;
    }
  }

  /** Rings what the tutorial's step points at on the canvas and among the controls (`updated`). */
  #showRings(): void {
    this.#canvas.rings = this.presenting ? [] : this.#rings.canvas;
    this.requestUpdate();
  }

  // ── Rendering ──

  /**
   * Draws the view shown, or the first one when that is gone, and then the messages and the
   * properties that go with it. When the layout fails, the last drawing stays.
   */
  #render(): void {
    const session = this.#session;
    if (!session) {
      return;
    }
    const views = this.#views;
    if (this.#viewId === undefined || !views.includes(this.#viewId)) {
      this.#viewId = views[0];
    }
    // With one view, the picker has nothing to choose between and Remove is off: a document keeps one.
    if (views !== this.views) {
      this.views = views;
    }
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
    this.#sayIfNotShown();
    this.#sayIfNotMoved(layoutError === undefined);

    // A diagram just opened, or a view just chosen, shows whole: zoomed out when it is larger than
    // the canvas, at 100% otherwise (and centred, by the canvas).
    if ((this.#fitPending || this.#autoFit) && this.#rendered) {
      this.#fitPending = false;
      requestAnimationFrame(() => this.#fitView());
    }
    this.#showMessages(layoutError);
    this.#inspect();
    // The tutorial reads the document as drawn: after a change, or with another view shown.
    this.#tutorials.observed(this.#changedHow ?? 'drawn');
    this.#changedHow = undefined;
  }

  /** A message when the element just added is not in the view drawn. */
  #sayIfNotShown(): void {
    const id = this.#added;
    this.#added = undefined;
    const drawn = this.#rendered;
    if (id === undefined || !drawn || drawn.elements.includes(id) || drawn.listed.includes(id)) {
      return;
    }
    const element = this.#model?.elements[id];
    if (element) {
      this.#flash(`Added “${element.name || id}”, but view ${this.#viewId} does not show it`);
    }
  }

  /**
   * A message when the element just moved in the text is drawn where it was: lines, a pin or another
   * hint can say where a view has it. Not when the view could not be drawn again (`drawn`).
   */
  #sayIfNotMoved(drawn: boolean): void {
    const moved = this.#reordered;
    this.#reordered = undefined;
    const box = moved && drawn ? this.#rendered?.nodes[moved.id] : undefined;
    if (moved && box && box.x === moved.was.x && box.y === moved.was.y) {
      const name = this.#model?.elements[moved.id]?.name || moved.id;
      this.#flash(
        `Moved “${name}” ${moved.way} in the text; this view keeps it where it was`,
        4000,
      );
    }
  }

  /**
   * Puts together the messages over the canvas: the errors, a failed layout, and the ignored hints.
   */
  #showMessages(layoutError?: string): void {
    this.messages = {
      errors: this.#diagnostics.filter((d) => d.severity === 'error'),
      layoutError,
      ignoredHints: this.#ignoredHints(),
    };
  }

  /** The hints the drawn view could not honour, as the text writes them. */
  #ignoredHints(): IgnoredHint[] {
    const drawn = this.#rendered;
    if (!drawn?.ignoredHints.length) {
      return [];
    }
    const sourceMap = this.#sourceMap();
    const model = this.#model;
    return sourceMap && model
      ? ignoredHintsIn(this.#text.text, { model, sourceMap }, drawn.view, drawn.ignoredHints)
      : [];
  }

  /** Shows an ignored hint in the text: selects its statement, opening the text when hidden. */
  #showHint(at: { readonly from: number; readonly to: number }): void {
    if (!this.panes.text) {
      this.#workspace('Split');
    }
    this.#text.select(at.from, at.to);
    this.#text.focus();
  }

  /**
   * The messages over the canvas. A hint that was ignored is a button that shows it in the text.
   */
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
      ignoredHints.length > 0
        ? html`<div class="warning">
            ${ignoredHints.length} layout hint${ignoredHints.length > 1 ? 's' : ''} could not be
            honoured:
            <ul>
              ${ignoredHints.map(({ text, at }) =>
                at
                  ? html`<li>
                      <button
                        type="button"
                        title="Show it in the text"
                        @click=${() => this.#showHint(at)}
                      >line ${at.line}: <code>${text}</code></button>
                    </li>`
                  : html`<li><code>${text}</code></li>`,
              )}
            </ul>
          </div>`
        : nothing
    }`;
  }

  /** What the last import could not carry over, until dismissed. */
  #reportTemplate() {
    const r = this.report;
    if (!r || (r.dropped.length === 0 && r.notes.length === 0)) {
      return nothing;
    }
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

  /** Closes the report of the last import. */
  #dismissReport(e: Event): void {
    e.preventDefault();
    this.report = undefined;
  }

  /** Whether the one selected element can't contain others, and no view of it is there to open. */
  #holdsNothing(): boolean {
    // The first draw comes before the canvas is there, with nothing selected.
    const element = alone(this.selection).shape ? this.#canvas.selection.elements[0] : undefined;
    return (
      element !== undefined &&
      !!this.#session &&
      !this.#session.canContain(element) &&
      !insideView(this.#model, element).exists
    );
  }

  /**
   * What the menus show: the page draws it, and so does the desktop app's native menu bar.
   * `reorders`: the ways the selected element can move, when the caller has asked already.
   */
  #menuState(reorders: readonly Reorder[] = this.#reorders()): MenuBarState {
    const { line } = alone(this.selection);
    return {
      version: this.version,
      fileLabel: this.fileLabel,
      fileTitle: this.fileTitle,
      status: this.status,
      selection: this.selection,
      grid: this.grid,
      guides: this.guides,
      dirty: this.#dirty,
      mode: this.#mode,
      pinned: this.#pinned,
      theme: this.#theme,
      history: this.history,
      source: this.#source || this.#mode === 'Source',
      fix: !!this.#fix(),
      interfaceLine:
        line && !!this.#session?.isInterfaceLine(this.#canvas.selection.relationships[0]!),
      holdsNothing: this.#holdsNothing(),
      fittable: this.hasUpdated && this.#canvas.fittable !== undefined,
      reorders,
      paste: !!this.#clip,
      layers: this.#layers(),
      keys: this.#keys,
      zoom: this.zoom,
      autoFit: this.#autoFit,
      panes: this.panes,
      ...this.#viewsShown(),
      ...(isTauri() && { recent: recentFiles() }),
      tutorials: TUTORIALS.map(({ id, title, about }) => ({
        id,
        title,
        about,
        done: this.#finished.has(id),
      })),
    };
  }

  /** Draws the whole page: the menu bar, the text pane, the canvas and the properties. */
  protected override render() {
    const view = this.#viewId;
    const reorders = this.#reorders();
    return html`${menuBar(this.#menuState(reorders))}
      <section
        class="panes"
        data-mode=${this.presenting ? 'Canvas' : this.#mode}
        ?data-properties=${this.panes.properties}
      >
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
                ${tool('undo', 'Undo', 'undo', undefined, !this.history.undo)}
                ${tool('redo', 'Redo', 'redo', undefined, !this.history.redo)}
                <dd-palette></dd-palette>
                <button
                  class="view-name"
                  id=${VIEWS_ID}
                  data-menu="views"
                  data-align="end"
                  data-choice="view"
                  data-value=${view ?? ''}
                  aria-haspopup="menu"
                  aria-expanded="false"
                >
                  ${view ?? 'No view'}${i('chevron')}
                </button>
                ${tool('properties-panel', 'Properties', 'properties-pane', this.panes.properties)}
                <div class="menu" role="menu" data-menu-for="views" aria-label="Views" hidden>
                  ${this.views.map((v) => radio('view', v, v, v === view))}
                  <hr />
                  ${viewActions(this.#viewsShown())}
                </div>
              </div>
              <div class="report-slot">${this.#reportTemplate()}</div>
              <div class="messages">${this.#messagesTemplate()}</div>
              <div class="canvas-stage ${this.presenting && !this.#autoFit ? 'zoomed' : ''}">
                <dd-canvas id=${CANVAS_ID}></dd-canvas>
                ${this.presenting ? nothing : this.#context(reorders)}
                <div class="grid-control">${tool('grid', 'Show grid', 'grid', this.grid.show)}</div>
                <div class="zoom-control" role="group" aria-label="Zoom">
                  <button
                    type="button"
                    data-action="zoom-out"
                    id=${actionId('zoom-out')}
                    title=${'Zoom out (' + this.#keys['zoom-out'] + ')'}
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
                    title=${'Actual size (' + this.#keys['zoom-actual'] + ')'}
                  >
                    ${zoomLabel(this.zoom)}
                  </button>
                  <button
                    type="button"
                    data-action="zoom-in"
                    id=${actionId('zoom-in')}
                    title=${'Zoom in (' + this.#keys['zoom-in'] + ')'}
                    aria-label="Zoom in"
                    ?disabled=${this.zoom >= MAX_ZOOM}
                  >
                    ${i('plus')}
                  </button>
                  <button
                    type="button"
                    class="zoom-fit"
                    aria-pressed=${String(this.#autoFit)}
                    data-action="zoom-fit"
                    id=${actionId('zoom-fit')}
                    title=${'Fit view (' + this.#keys['zoom-fit'] + ')'}
                  >
                    ${i('zoom-fit')} Fit view
                  </button>
                </div>
                ${
                  this.presenting
                    ? presentationBar(this.views, this.#viewId, this.zoom, this.#autoFit)
                    : nothing
                }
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
              <div class="panel-head">
                <strong>Properties</strong
                >${tool('pin', 'Pin Properties', 'pin', this.#pinned)}${tool('properties-panel', 'Close Properties', 'close')}
              </div>
              <dd-inspector id=${INSPECTOR_ID}></dd-inspector>
              <dd-decoration-inspector hidden></dd-decoration-inspector>
              <dd-group-inspector hidden></dd-group-inspector>
              <dd-style-panel id=${STYLES_ID}></dd-style-panel>
              <p class="properties-note" ?hidden=${this.note === undefined}>${this.note}</p>
              <dd-steps hidden id=${STEPS_ID}></dd-steps>
            </aside>
          </div>
          <dd-storage
            @dd-storage-url=${(e: CustomEvent<string>) => this.#openUrl(e.detail)}
          ></dd-storage>
          <dd-about></dd-about>
          <dd-import></dd-import>
          <dd-help></dd-help>
          <dd-editor-dialog></dd-editor-dialog>
        </div>
      </section>
      <dd-tutorial .bar=${this.presenting ? undefined : this.tutorial}></dd-tutorial>`;
  }

  /** Shows another view, fitted to the canvas. */
  #showView(id: string): void {
    if (id === this.#viewId) {
      return;
    }
    this.#viewId = id;
    this.#autoFit = true;
    this.#connecting = undefined;
    this.#fitPending = true;
    this.#render();
  }

  /** Shows the view `step` places after the current one (before it when negative), wrapping. */
  #stepView(step: number): void {
    const views = this.#views;
    if (views.length < 2 || !step) {
      return;
    }
    const at = Math.max(0, views.indexOf(this.#viewId ?? ''));
    this.#showView(views[(at + step + views.length) % views.length]!);
  }

  /**
   * Starts or ends presentation mode: the canvas alone, the window full screen where the browser
   * allows it, the drawing fitted to the screen. Leaving full screen (Escape) ends it too.
   */
  #present(on: boolean): void {
    if (on === this.presenting) {
      return;
    }
    this.presenting = on;
    this.#canvas.inert = on;
    this.#showRings();
    this.#connecting = undefined;
    this.classList.toggle('presenting', on);
    // Presenting starts fitted and stays so until zoomed; editing gets back its own Fit view.
    if (on) {
      this.#autoFitEditing = this.#autoFit;
    }
    this.#autoFit = on || this.#autoFitEditing;
    const fit = () => {
      if (this.#autoFit || !on) {
        this.#fitView();
      }
    };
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
      void this.updateComplete.then(() =>
        this.querySelector<HTMLButtonElement>('.presentation-bar [data-action=present]')?.focus(),
      );
    } else if (document.fullscreenElement) {
      void document.exitFullscreen().catch(() => {});
    }
    // Once the panels have gone or come back.
    void this.updateComplete.then(() => requestAnimationFrame(fit));
  }

  /**
   * Zooms while presenting: a step in or out about the middle of the screen, the whole view again
   * (`fit`, kept fitted as the screen changes), or 100%. Another view starts fitted again.
   */
  #presentZoom(zoom: PresentZoom): void {
    if (zoom === 'fit') {
      this.#autoFit = true;
      this.#fitView();
    } else {
      this.#canvas.zoom =
        zoom === 'actual' ? 1 : this.#canvas.zoom * (zoom === 'in' ? ZOOM_STEP : 1 / ZOOM_STEP);
    }
    this.requestUpdate();
  }

  /**
   * Presenting, the canvas takes no input (it is inert), so the stage around it moves the slide:
   * Ctrl+scroll or a pinch zooms at the pointer, scrolling and dragging pan a zoomed slide.
   */
  #presentGestures(stage: HTMLElement): void {
    const canvas = this.#canvas;
    const outside = (e: Event) =>
      !this.presenting || !!(e.target as Element).closest?.('.presentation-bar');
    stage.addEventListener(
      'wheel',
      (e) => {
        if (outside(e)) {
          return;
        }
        e.preventDefault();
        if (e.ctrlKey || e.metaKey) {
          canvas.zoomAround(canvas.zoom * (e.deltaY < 0 ? WHEEL_STEP : 1 / WHEEL_STEP), e);
          this.requestUpdate();
          return;
        }
        // Lines and pages are a mouse wheel's notches: a line is about 16 pixels.
        const unit = e.deltaMode === 1 ? 16 : e.deltaMode === 2 ? canvas.clientHeight : 1;
        canvas.scrollBy(e.deltaX * unit, e.deltaY * unit);
      },
      { passive: false },
    );
    let drag: { id: number; x: number; y: number } | undefined;
    stage.addEventListener('pointerdown', (e) => {
      if (outside(e) || e.button !== 0) {
        return;
      }
      drag = { id: e.pointerId, x: e.clientX, y: e.clientY };
      stage.setPointerCapture(e.pointerId);
      stage.classList.add('panning');
    });
    stage.addEventListener('pointermove', (e) => {
      if (drag?.id !== e.pointerId) {
        return;
      }
      canvas.scrollBy(drag.x - e.clientX, drag.y - e.clientY);
      drag.x = e.clientX;
      drag.y = e.clientY;
    });
    const end = (e: PointerEvent) => {
      if (drag?.id === e.pointerId) {
        drag = undefined;
        stage.classList.remove('panning');
      }
    };
    stage.addEventListener('pointerup', end);
    stage.addEventListener('pointercancel', end);
  }

  /** Choosing a size is asking for the grid. */
  #pickGridSize(value: string): void {
    this.#setGrid({ show: true, size: Number(value) });
  }

  // ── Files, sharing, export ──

  /**
   * Works out the diagram's name and whether it has unsaved changes, shows both in the window's
   * title, and has the working copy written soon.
   */
  #updateTitle(): void {
    this.history = this.#text.history;
    const file = this.#files.file;
    this.#dirty = this.#text.text !== (file?.saved ?? this.#initial) || !!this.#files.title;
    this.fileLabel = this.#files.title ?? plainName(file?.name ?? 'Untitled');
    this.#stylePanel.diagram = this.fileLabel;
    this.fileTitle = this.#files.place || this.fileLabel;
    if (isTauri()) {
      void setWindowTitle(`${this.fileLabel}${this.#dirty ? ' (edited)' : ''} — DiaDraw`);
    }
    document.title = `${this.fileLabel}${this.#dirty ? '*' : ''} · DiaDraw`;
    this.requestUpdate();
    this.#files.scheduleDraft();
  }

  /** Shows a message in the status line for `ms` milliseconds. */
  #flash(text: string, ms = 2500): void {
    this.status = text;
    clearTimeout(this.#statusTimer);
    this.#statusTimer = setTimeout(() => (this.status = ''), ms);
  }

  /** Imports a file; `drawioProperties` `drop` leaves out the `drawio.*` properties. */
  async #import(drawioProperties: 'keep' | 'drop', extensions?: string[]): Promise<void> {
    const dd = this.dd;
    if (!dd) {
      return;
    }
    const opened = await openFile(
      extensions ?? [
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
      ],
    );
    if (!opened) {
      return;
    }
    // draw.io's stencils import as icon boxes: the web app does not ship the drawio-* sets.
    const binary = /\.(png|svg|vsdx)$/i.test(opened.name);
    try {
      const { source, report } = dd.importDiagram(
        binary ? opened.bytes : opened.text,
        opened.name,
        { drawioProperties },
      );
      this.#files.file = { name: opened.name.replace(/\.[^.]+$/, '.draw'), saved: '' };
      this.report = { ...report, file: opened.name };
      this.#viewId = undefined;
      history.replaceState(null, '', location.pathname);
      this.#load(source);
    } catch (error) {
      if (error instanceof DiaDrawError) {
        this.#flash(error.message);
      } else {
        throw error;
      }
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

  /** Turns alignment guides on or off, remembers the choice and updates the View menu. */
  #setGuides(on: boolean): void {
    writeGuides(on);
    this.#canvas.guides = on;
    this.guides = on;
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
    if (!shown && panel.contains(document.activeElement)) {
      this.#canvas.focus();
    }
  }

  /** Shows the zoom on the View tab, and which way it can still go. */
  #showZoom(zoom: number): void {
    if (!this.#fitting) {
      this.#autoFit = false;
    }
    this.zoom = zoom;
  }

  /** Opens an example as a new, untitled document. */
  #openExample(name: string): void {
    const example = examples.find((x) => x.name === name);
    if (!example) {
      return;
    }
    this.#files.file = undefined;
    this.#viewId = undefined;
    history.replaceState(null, '', location.pathname);
    this.#load(example.source, exampleTitle(name));
  }

  /** Adds a palette item: its library's `import` if missing, then the shape, the kind or the fragment's text. */
  #insert({ item, library }: InsertDetail): void {
    // A kind of a library Add knows is added as the native apps' Add panel adds it: into the
    // selected table when drawn as a row.
    if (item.type === 'kind' && this.#addLibraries.has(library.name)) {
      this.#addLibraryKind(`${library.name}:${item.id}`);
      return;
    }
    const dd = this.dd;
    const session = this.#session;
    if (!dd || !session || this.#viewId === undefined) {
      return;
    }
    let model = this.#model;
    let alias = model?.libraries?.find((u) => u.name === library.name)?.alias;
    if (!alias) {
      // The alias Add gives the library (`fc` for the flowchart), else its default, numbered
      // when a name in the document has it.
      alias = session.newLibraryAlias(library.name);
      // A built-in library without a range, as completion writes it; one the person added
      // with its major version.
      const builtin = dd.libraries().some((l) => l.name === library.name && l.builtin);
      const range = builtin ? '*' : `^${library.version.split('.')[0]}`;
      const use = { name: library.name, range, alias };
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
      if (!fragment || !current) {
        return;
      }
      const text = dd.expandFragment(current, alias, item.id, values);
      const before = this.#text.text;
      const after = insertFragment(dd, before, text, this.#viewId);
      this.#text.applyEdits([{ from: 0, to: before.length, insert: after }]);
      return;
    }
    // A library kind is written under the alias the document uses for its library.
    const { kind, shape } = insertion(item, alias);
    // A row goes into the selected table and a port onto the selected element, as Add puts them.
    const { elements } = this.#canvas.selection;
    const scope =
      (kind !== undefined && elements.length === 1
        ? session.rowParent(this.#viewId, kind, elements[0])
        : undefined) ?? model?.views[this.#viewId]?.scope;
    let created: string | undefined;
    this.#change(() => {
      // A kind's element is named by the session, as Add names it ("New accept event action",
      // or nothing for a kind whose elements draw no name); a shape's after the shape.
      created = session.create(kind ?? 'component', {
        ...(shape !== undefined && { name: item.label, shape }),
        ...(scope !== undefined && { parent: scope }),
        ...(this.#viewId !== undefined && { view: this.#viewId }),
      }).id;
    });
    this.#selectAdded(created);
  }

  /** Every view as a page of a draw.io or BPMN file, and what the file leaves out. */
  #exportPages(
    format: 'drawio' | 'bpmn',
    views: readonly string[],
  ): { blob: Blob; notes: readonly string[] } | undefined {
    const dd = this.dd;
    const session = this.#session;
    const model = this.#model;
    if (!dd || !session || !model) {
      return undefined;
    }
    const pages: ExportPage[] = [];
    for (const id of views) {
      try {
        pages.push(session.exportPage(id));
      } catch {
        // A view that does not lay out is left out.
      }
    }
    const notes: string[] = [];
    const xml =
      format === 'drawio'
        ? dd.exportDrawio(model, pages, (note) => notes.push(note))
        : dd.exportBpmn(model, pages);
    return { blob: new Blob([xml], { type: 'application/xml' }), notes };
  }

  override disconnectedCallback(): void {
    super.disconnectedCallback();
    this.#resize?.disconnect();
    this.#files.stop();
  }

  /** What the document's storage asks of the app. */
  #storageHost(): StorageHost {
    return {
      text: () => this.#text.text,
      loaded: () => this.#session !== undefined,
      load: (text) => this.#load(text),
      open: (text) => {
        history.replaceState(null, '', location.pathname);
        this.#viewId = undefined;
        this.report = undefined;
        this.#files.title = undefined;
        this.#load(text);
      },
      flash: (text) => this.#flash(text),
      fileChanged: () => {
        // Saved somewhere, a download included: a share link no longer holds the only copy.
        this.#fromLink = false;
        this.#files.title = undefined;
        // Saved somewhere else, or opened from a storage location: its imports are read there.
        if (this.#files.file?.handle?.imports !== this.#imports?.source) {
          this.#bindImports();
        }
        this.#updateTitle();
      },
    };
  }

  /** Opens the Share dialog with a link to the current text. */
  #share(): void {
    const session = this.#session;
    void this.#dialog.share(
      this.fileLabel,
      shareUrl(this.#text.text, location.href, isTauri()),
      () => session === this.#session,
      (message) => this.#flash(message),
    );
  }

  /** Opens the Export dialog, with a preview of the view shown. */
  #exportDialog(): void {
    if (!this.#session || !this.#viewId) {
      return;
    }
    this.#change(() =>
      this.#dialog.show(
        'Export diagram',
        exportOptions(this.#session!.exportSvg(this.#viewId!), this.fileLabel),
        'Export',
        (_, data) => {
          const views = data.get('include') === 'All views' ? this.#views : [this.#viewId!];
          const name = exportBaseName(String(data.get('name')));
          void this.#export(String(data.get('format')).toLowerCase(), views, name).catch((e) =>
            this.#flash(`Could not export ${name}: ${e instanceof Error ? e.message : String(e)}`),
          );
        },
      ),
    );
  }

  /**
   * Exports these views in one format and saves the files, then says what was left out or drawn
   * more simply.
   */
  async #export(format: string, views: readonly string[], name: string): Promise<void> {
    const names = exportNames(name, views, format);
    const blobs: Blob[] = [];
    let missed = 0;
    let notes: readonly string[] = [];
    if (format === 'drawio' || format === 'bpmn') {
      const file = this.#exportPages(format, views);
      if (!file) {
        return;
      }
      blobs.push(file.blob);
      notes = file.notes;
    } else {
      const svgs = views.map((id) => this.#session!.exportSvg(id));
      if (format === 'pdf') {
        const pdf = await exportPdf(this.dd!, svgs);
        blobs.push(pdf.blob);
        missed = pdf.missed;
      } else {
        for (const svg of svgs) {
          blobs.push(
            format === 'svg' ? new Blob([svg], { type: 'image/svg+xml' }) : await svgToPng(svg),
          );
        }
      }
    }
    const saved = await saveExport(
      blobs.map((blob, i) => ({ name: names[i]!, blob })),
      format,
    );
    // Without a name in the desktop app, the person cancelled.
    if (missed > 0 && (saved || !isTauri())) {
      this.#flash(
        `Exported ${saved ?? names[0]}, with ${missed} of its pictures drawn more simply`,
      );
    } else if (notes.length > 0 && (saved || !isTauri())) {
      const more = notes.length > 1 ? ` (and ${notes.length - 1} more like it)` : '';
      this.#flash(`Exported ${saved ?? names[0]}: ${notes[0]}${more}`, 10000);
    } else if (saved) {
      this.#flash(`Exported ${saved}`);
    }
  }

  /**
   * Whether the document may be replaced: it has no unsaved changes, or the person agrees to lose
   * them.
   */
  async #replaceable(): Promise<boolean> {
    return !this.#dirty || ask('Discard unsaved changes to ' + this.fileLabel + '?');
  }

  /**
   * Loads `text` as a new document with this name, which has no place to be saved in yet, and
   * clears what follows the path in the page's address, such as a share link.
   */
  #fresh(text: string, title: string): void {
    history.replaceState(null, '', location.pathname);
    this.#viewId = undefined;
    this.report = undefined;
    this.#load(text, title);
  }

  /**
   * Opens the diagram at a URL or in a share link. It is dropped if the document changed while it
   * was being read.
   */
  async #openUrl(value: string): Promise<void> {
    const original = this.#session;
    const before = this.#text.text;
    try {
      const url = new URL(value);
      if (!['http:', 'https:'].includes(url.protocol)) {
        throw new Error('Use an HTTP or HTTPS address');
      }
      const linked =
        url.hash && url.origin === location.origin
          ? await decodeSource(url.hash.slice(1))
          : undefined;
      const text = linked ?? (await readDiagramUrl(url));
      if (original === this.#session && before === this.#text.text) {
        this.#fresh(
          text,
          linked === undefined
            ? decodeURIComponent(url.pathname.split('/').pop() || 'Untitled')
            : 'Untitled',
        );
        // A share link holds this diagram, as one in the address does.
        this.#fromLink = linked !== undefined;
      }
    } catch (error) {
      this.#flash('Could not open diagram. ' + String(error));
    }
  }

  /** Shows the text, the canvas or both, and gives the focus to the text or the canvas. */
  #workspace(mode: Workspace): void {
    this.#mode = mode;
    this.#togglePane('text', mode !== 'Canvas');
    this.#source = mode === 'Source';
    if (this.#source) {
      this.#text.focus();
    } else {
      this.#canvas.focus();
    }
  }

  /**
   * Applies the theme, the canvas background and the grid to the page, and remembers the first two.
   */
  #appearance(): void {
    const dark =
      this.#theme === 'Dark' ||
      (this.#theme === 'System' && matchMedia('(prefers-color-scheme: dark)').matches);
    document.documentElement.classList.toggle('dark', dark);
    this.#text.dark = dark;
    const background = this.#backdrop === 'Follow editor' ? dark : this.#backdrop === 'Dark';
    this.#canvas.classList.toggle('night', background);
    this.#canvas.grid = shownStep(this.grid);
    this.#stylePanel.backdrop = this.#backdrop;
    try {
      localStorage.setItem('diadraw.theme', this.#theme);
      localStorage.setItem('diadraw.background', this.#backdrop);
    } catch {
      /* Changes still apply for this visit. */
    }
    this.requestUpdate();
  }

  /** Opens the Appearance dialog. */
  #appearanceDialog(): void {
    const model = this.#model;
    if (!model) {
      return;
    }
    this.#dialog.show(
      'Appearance',
      appearanceOptions(this.#backdrop, model.theme, !!this.#viewId, showsKindText(model)),
      '',
      (choice) => {
        if (choice === 'export') {
          this.#exportDialog();
        }
      },
    );
  }

  /** Resolve the inherited colour or size on demand, without editing the session. */
  #resetValue(key: string): string | undefined {
    const model = this.#model;
    const view = this.#viewId;
    const id = this.#canvas.selection.elements[0];
    if (!id || !model || !view || !this.dd) {
      return;
    }
    const element = model.elements[id];
    if (!element) {
      return;
    }
    const own = ownStyle(model, id);
    const { style, ...base } = element;
    const inherited = {
      ...model,
      elements: { ...model.elements, [id]: base },
      styles: (model.styles ?? []).filter((_, n) => n !== own),
    };
    try {
      const svg = this.dd.renderSvg(inherited, view);
      const drawing = new DOMParser().parseFromString(svg, 'image/svg+xml');
      return this.#canvas.drawnStyle(id, drawing)[key];
    } catch {
      return undefined;
    }
  }

  /**
   * Shows the properties and puts the focus on the style of the selected line; or, when `line` is
   * false, selects nothing and puts it on the diagram's theme.
   */
  #properties(line: boolean): void {
    if (!line) {
      this.#canvas.selection = { elements: [], relationships: [] };
      this.#reveal(this.#canvas.selection);
      this.#inspect();
    }
    this.#togglePane('properties', true);
    requestAnimationFrame(() => {
      const field = this.querySelector<HTMLElement>(
        line
          ? 'dd-inspector [data-panel=relationship] dd-style-editor select'
          : 'dd-style-panel [data-field=theme]',
      );
      const details = field?.closest('details');
      if (details) {
        details.open = true;
      }
      field?.focus();
    });
  }

  /**
   * The word at the text cursor and the names it could be meant for, while the text is being edited
   * and has problems. Undefined when there are none.
   */
  #fix() {
    if (!this.#source || !this.#text || !this.#diagnostics.length) {
      return;
    }
    return fixes(
      this.#text.text,
      this.#text.caret,
      this.#diagnostics,
      Object.keys(this.#model?.elements ?? {}),
    );
  }

  /** Offers those names in a dialog, and writes the one chosen into the text. */
  #quickFix(): void {
    const fix = this.#fix();
    if (!fix) {
      return;
    }
    this.#dialog.show(
      'Quick fix',
      html`${fix.choices.map(({ name }) => html`<button class="tool" value=${name}>Replace “${fix.word}” with “${name}”</button>`)}`,
      '',
      (insert) => {
        this.#text.applyEdits([{ from: fix.from, to: fix.to, insert }]);
        this.#text.focus();
      },
    );
  }

  /** Runs an Edit menu command on the text or on the canvas, whichever was used last. */
  #edit(action: string): void {
    if (this.#source || this.#mode === 'Source') {
      void this.#text.edit(action).catch(() => this.#flash('Clipboard access unavailable'));
      return;
    }
    const model = this.#model;
    const view = model?.views[this.#viewId ?? ''];
    if (!model || !view) {
      return;
    }
    const selection = this.#canvas.selection;
    if (action === 'select-all') {
      this.#canvas.selectAll();
      return;
    }
    if (action === 'copy' || action === 'cut') {
      if (!selection.elements.length) {
        return;
      }
      this.#clip = copyShapes(model, selection.elements);
      this.requestUpdate();
    }
    if (action === 'cut' || action === 'delete') {
      this.#change(() => {
        this.#session!.remove(selection, this.#viewId);
        this.#canvas.selection = { elements: [], relationships: [] };
        this.#inspect();
      });
    } else if (action === 'paste' || action === 'duplicate') {
      const copy = action === 'paste' ? this.#clip : copyShapes(model, selection.elements);
      if (!copy?.elements.length) {
        return;
      }
      const result = pasteShapes(model, view, copy);
      this.#change(() => {
        this.#session!.apply({ type: 'batch', operations: result.operations }, result.show);
        this.#canvas.selection = { elements: result.selection, relationships: [] };
        this.#inspect();
      });
    }
  }

  /** Zooms so that the whole view shows, no larger than 100% except when presenting. */
  #fitView(): void {
    if (!this.#canvas.clientWidth) {
      return;
    }
    this.#fitting = true;
    try {
      this.#canvas.zoomToFit(this.presenting ? Infinity : 1);
    } finally {
      this.#fitting = false;
    }
  }

  /**
   * Connects the canvas to the parts of the page around it: choosing the target of a connection,
   * the context menu, fitting as the canvas changes size, and the toolbar beside the selection.
   */
  #canvasEvents(): void {
    const canvas = this.#canvas;
    this.#presentGestures(this.querySelector<HTMLElement>('.canvas-stage')!);
    canvas.addEventListener(
      'keydown',
      (e) => {
        if (this.#connecting && e.key === 'Escape') {
          e.stopImmediatePropagation();
          this.#connecting = undefined;
          this.requestUpdate();
        }
      },
      true,
    );
    this.#resize = new ResizeObserver(() => {
      if (this.#autoFit) {
        this.#fitView();
      }
      this.#positionToolbar();
    });
    this.#resize.observe(canvas);
    canvas.addEventListener('scroll', () => this.#positionToolbar());
    canvas.addEventListener(
      'pointerdown',
      (e) => {
        this.#source = false;
        const source = this.#connecting;
        if (!source) {
          return;
        }
        e.preventDefault();
        e.stopImmediatePropagation();
        const on = e.composedPath()[0] as Element;
        const target = endTargetAt(on, source, this.#rendered?.ends ?? {});
        if (target !== undefined) {
          this.#connecting = undefined;
          this.#change(() => this.#session!.connect(source, target));
          this.requestUpdate();
        }
      },
      true,
    );
    canvas.addEventListener('contextmenu', (e) => {
      if (this.presenting) {
        return;
      }
      e.preventDefault();
      this.#source = false;
      const el = (e.composedPath()[0] as Element).closest('.dd-node,.dd-edge');
      const id = el?.getAttribute('data-id');
      const selected = canvas.selection;
      const group = canvas.groupUnder(e);
      if (group !== undefined) {
        if (!selected.groups?.includes(group)) {
          canvas.selection = { elements: [], relationships: [], groups: [group] };
          this.#reveal(canvas.selection);
          this.#inspect();
        }
      } else if (!id || (!selected.elements.includes(id) && !selected.relationships.includes(id))) {
        canvas.selection =
          el?.classList.contains('dd-node') && id
            ? { elements: [id], relationships: [] }
            : { elements: [], relationships: id ? [id] : [] };
        this.#reveal(canvas.selection);
        this.#inspect();
      }
      void this.updateComplete.then(() => {
        const anchor = this.querySelector<HTMLElement>('.context-anchor')!;
        anchor.style.left = e.clientX + 'px';
        anchor.style.top = e.clientY + 'px';
        showMenu(this.querySelector('[data-menu-for=context]')!, anchor);
      });
    });
  }

  /**
   * After each draw: places the selection's toolbar, brings the desktop app's menus up to date, and
   * rings the controls a tutorial points at.
   */
  protected override updated(): void {
    // The elements inside this one draw after it: the properties panel makes its fields anew
    // when the selection changes, and a field made after the rings were set would have none.
    // By the next frame they have all drawn.
    requestAnimationFrame(() => {
      this.#positionToolbar();
      this.#ringControls();
    });
    this.#desktopMenu?.update(menuModel(this.#menuState()));
    this.#ringControls();
  }

  /** Rings the controls a tutorial's step points at, by their automation ids, and no others. */
  #ringControls(): void {
    const ringed = this.presenting ? [] : this.#rings.controls;
    for (const control of this.querySelectorAll('.tutorial-ring')) {
      control.classList.toggle('tutorial-ring', ringed.includes(control.id));
    }
    for (const id of ringed) {
      document.getElementById(id)?.classList.add('tutorial-ring');
    }
  }

  /**
   * Places the toolbar beside the selection, inside the canvas and off the drawing's text where it
   * can. Hides it when the selection is out of sight.
   */
  #positionToolbar(): void {
    const toolbar = this.querySelector<HTMLElement>('.selection-tools');
    if (!toolbar) {
      return;
    }
    const bounds = this.#canvas.selectionBounds();
    const stage = this.#canvas.getBoundingClientRect();
    const visible =
      bounds &&
      bounds.right > stage.left &&
      bounds.left < stage.right &&
      bounds.top < stage.bottom &&
      bounds.bottom > stage.top;
    toolbar.hidden = !visible;
    if (!bounds || !visible) {
      return;
    }
    const width = toolbar.offsetWidth;
    const height = toolbar.offsetHeight;
    const x = Math.max(
      stage.left + 6,
      Math.min(bounds.left + (bounds.width - width) / 2, stage.right - width - 6),
    );
    const y = bounds.top + (bounds.height - height) / 2;
    const choices = [
      new DOMRect(x, bounds.top - height - 16, width, height),
      new DOMRect(x, bounds.bottom + 14, width, height),
      new DOMRect(bounds.right + 20, y, width, height),
      new DOMRect(bounds.left - width - 20, y, width, height),
      // On a narrow canvas, leave room for a label directly above the shape.
      new DOMRect(bounds.left + bounds.width / 2 + 40, bounds.top - height - 16, width, height),
      new DOMRect(
        bounds.left + bounds.width / 2 - width - 40,
        bounds.top - height - 16,
        width,
        height,
      ),
    ].filter(
      (box) =>
        box.left >= stage.left &&
        box.right <= stage.right &&
        box.top >= stage.top + 4 &&
        box.bottom <= stage.bottom - 6,
    );
    const position = choices.length
      ? this.#canvas.toolbarPosition(choices)
      : new DOMRect(x, stage.top + 4);
    toolbar.style.left = position.left - stage.left + 'px';
    toolbar.style.top = position.top - stage.top + 'px';
  }

  /**
   * What goes over the canvas: the toolbar of the selection, or, while a connection waits for its
   * target, a banner that asks for it; the button that starts an empty model or a scenario without
   * steps; and the context menu, with the ways the selected element can move in the text.
   */
  #context(reorders: readonly Reorder[]) {
    const { elements, relationships, groups } = this.selection;
    const any = !!(elements || relationships || groups);
    const { shape: one, line, group } = alone(this.selection);
    const actions = line
      ? [
          ['edit-label', 'Edit label', 'rename'],
          ['reverse', 'Reverse', 'reverse'],
          ['style', 'Style', 'properties-pane'],
        ]
      : one
        ? [
            ['rename', 'Rename', 'rename'],
            ['connect', 'Connect', 'connect'],
            ['duplicate', 'Duplicate', 'duplicate'],
          ]
        : group
          ? [
              ['edit-label', 'Edit title', 'rename'],
              ['ungroup', 'Ungroup', 'ungroup'],
              ['delete', 'Delete', 'clear'],
            ]
          : [
              ...(elements || groups ? [['group', 'Group', 'group']] : []),
              ...(groups ? [['ungroup', 'Ungroup', 'ungroup']] : []),
              ...(elements && !groups ? [['fit', 'Size to fit', 'fit']] : []),
              ...(elements ? [['duplicate', 'Duplicate', 'duplicate']] : []),
              ['delete', 'Delete', 'clear'],
            ];
    const prompt = startPrompt(
      this.#model,
      this.#rendered,
      this.#scenario() === undefined ? undefined : this.#steps.rows.length,
    );
    return html` ${
      this.#connecting
        ? html`<div class="connecting">
              Choose a target shape or line <button data-action="cancel">Cancel</button>
            </div>`
        : any
          ? html`<div class="selection-tools" role="toolbar" aria-label="Selection">
                ${actions.map(([action, label, icon]) => html`<button data-action=${action}>${i(icon!)}${label}</button>`)}
                <button data-menu="context" aria-label="More">${i('more')}</button>
              </div>`
          : nothing
    }
      ${prompt === 'step' ? html`<button class="tool first-shape" data-action="sequence-steps">Add a step in Properties</button>` : prompt === 'shape' ? html`<button class="tool first-shape" data-action="add-shape">${i('plus')}Add your first shape</button>` : nothing}
      <span class="context-anchor"></span>
      <div class="menu" data-menu-for="context-layer" role="menu" aria-label="Layer" hidden>
        ${menuEntries(layerEntries(this.#layers()))}
      </div>
      <div class="menu" data-menu-for="context" role="menu" hidden>
        ${
          any
            ? html`${actions.filter(([a]) => a !== 'delete').map(([a, l]) => item(a!, l!))}
                ${one ? html`${item('edit-label', 'Edit label')}${item('add-port', 'Add port')}${item('fit', 'Size to fit')}` : nothing}
                ${one || group ? item('group', 'Group') : nothing}
                ${elements ? html`${submenuItem('context-layer', 'Layer')}${menuEntries([releaseEntry(this.#layers())])}` : nothing}
                ${ORDER.filter(({ way }) => reorders.includes(way)).map((o) => item(o.action, o.label, { title: o.title }))}
                <hr />
                ${elements ? html`${item('cut', 'Cut')}${item('copy', 'Copy')}` : nothing}
                ${elements || groups ? item('remove-from-view', 'Remove from this view') : nothing}
                ${item('delete', 'Delete', { danger: true })}`
            : html`${item('add-shape', 'Add shape…')}${item('paste', 'Paste', { disabled: !this.#clip })}${item('select-all', 'Select all')}${item('zoom-fit', 'Fit view', { value: 'once' })}`
        }
      </div>`;
  }
}

customElements.define('dd-app', DiaDrawApp);

declare global {
  interface HTMLElementTagNameMap {
    'dd-app': DiaDrawApp;
  }
}
