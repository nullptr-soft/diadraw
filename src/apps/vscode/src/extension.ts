import { EMPTY_DIAGRAM } from '@diadraw/web/clear-canvas';
import { FIRST_RUN_EXAMPLE, welcome } from '@diadraw/web/first-run';
import { showsElement } from '@diadraw/web/selection-edits';
import { registerHelp } from './help';
import { catalog, choices } from './examples';
import { randomBytes } from 'node:crypto';
import * as path from 'node:path';
import { declarations, destination, shownOf } from './navigation';
import type { DiaDraw, Selection, Session, SourceMap } from '@diadraw/wasm';
import { loadDiaDraw } from '@diadraw/wasm';
import { nodeFileSystem } from '@diadraw/wasm/node';
import * as vscode from 'vscode';
import type { LanguageClientOptions, ServerOptions } from 'vscode-languageclient/node';
import { LanguageClient, TransportKind } from 'vscode-languageclient/node';
import {
  type CanvasEdit,
  editCanvas,
  editStep,
  patches,
  previewDrop,
  stayedInPlace,
} from './canvas-edit';
import { clearDiagram } from './clear';
import { menuCommands } from './canvas-menu';
import { ShapeClipboard, shapeCommands } from './clipboard';
import { connectionTargets, editConnection } from './connections';
import { renderOnce, renderState } from './diagram';
import { formatting } from './formatting';
import { exportFiles, plainMessage } from './export';
import { exportPlan, isFormat, type Format } from './export-plan';
import { layerItems } from './layers';
import { openDiagram } from './open-diagram';
import { present } from './presentation-host';
import { previewHtml, type PreviewState } from './preview';
import {
  diagramOptions,
  describeDiagram,
  describeProperties,
  editDiagram,
  removeTheme,
  editImport,
  editKind,
  editContents,
  editLayout,
  editProperties,
  propertyPlan,
  visibleSubject,
  type Inspection,
} from './properties';
import { quickFixes } from './quick-fixes';
import { rasterize, saveFiles } from './save';
import { DiagramImports } from './import-diagram';
import { diagramLink, diagramUrl, readDiagramLink } from './share-link';
import { Sidebar, type Target } from './sidebar';
import {
  createSequence,
  editView,
  interiorTarget,
  sequencePrompt,
  viewChoices,
  viewCommands,
  viewPassed,
  type ViewCommand,
  viewNameProblem,
  viewStays,
} from './views';
import {
  canRemoveView,
  fileName,
  scenarioRemovalQuestion,
  viewRemovalQuestion,
} from '@diadraw/web/view-removal';

const examples = catalog();

const shapeClipboard = new ShapeClipboard();
let sidebar: Sidebar;
let imports: DiagramImports;
let nextRevision = 0;
let client: LanguageClient | undefined;
let core: Promise<DiaDraw> | undefined;

/** The core, loaded once, reading libraries from disk like the CLI. */
function diadraw(): Promise<DiaDraw> {
  core ??= loadDiaDraw().then((dd) => {
    dd.setFileSystem(nodeFileSystem(), { drawio: process.env.DIADRAW_DRAWIO ?? '' });
    return dd;
  });
  return core;
}

/** The path of a document on disk, or undefined for one that has none, such as an unsaved one. */
const fileOf = (doc: vscode.TextDocument): string | undefined =>
  doc.uri.scheme === 'file' ? doc.uri.fsPath : undefined;

/**
 * Called by VS Code when the extension starts: runs the language server, and registers the sidebar,
 * the quick fixes and every command.
 */
export async function activate(context: vscode.ExtensionContext): Promise<void> {
  const module = context.asAbsolutePath(path.join('dist', 'server.cjs'));
  const serverOptions: ServerOptions = {
    run: { module, transport: TransportKind.stdio },
    debug: {
      module,
      transport: TransportKind.stdio,
      options: { execArgv: ['--nolazy', '--inspect=6009'] },
    },
  };
  // The notation check is off unless `diadraw.checkNotation` is set; a change is sent to the
  // server, which checks every open document again.
  const clientOptions: LanguageClientOptions = {
    documentSelector: [{ language: 'diadraw' }],
    middleware: formatting(diadraw),
    initializationOptions: {
      checkNotation: vscode.workspace
        .getConfiguration('diadraw')
        .get<boolean>('checkNotation', false),
    },
    synchronize: { configurationSection: 'diadraw' },
  };
  client = new LanguageClient('diadraw', 'DiaDraw', serverOptions, clientOptions);
  await client.start();
  imports = new DiagramImports(context, diadraw, (doc, dd) => Preview.show(doc, context, dd));

  registerHelp(context, () => Preview.guide());
  sidebar = new Sidebar(context.extensionUri, diadraw, () => Preview.target());
  context.subscriptions.push(
    vscode.languages.registerCodeActionsProvider({ language: 'diadraw' }, quickFixes(diadraw), {
      providedCodeActionKinds: [vscode.CodeActionKind.QuickFix],
    }),
    vscode.commands.registerCommand('diadraw.openPipeline', () => {
      const pipeline = examples
        .flatMap((group) => group.entries)
        .find((entry) => entry.name.startsWith(FIRST_RUN_EXAMPLE + '-'));
      return pipeline
        ? Preview.createDocument(context, welcome(pipeline.source))
        : Preview.chooseExample(context);
    }),
    vscode.commands.registerCommand('diadraw.newDiagram', () =>
      Preview.createDocument(context, EMPTY_DIAGRAM),
    ),
    vscode.commands.registerCommand('diadraw.openDiagram', (resource: unknown) =>
      openDiagram(resource, (doc) => Preview.showDocument(context, doc)),
    ),
    vscode.commands.registerCommand('diadraw.openExample', () => Preview.chooseExample(context)),
    vscode.window.registerWebviewViewProvider('diadraw.shapes', sidebar),
    ...[...shapeCommands, ...menuCommands].map((action) =>
      vscode.commands.registerCommand(`diadraw.${action}`, () => Preview.shapeCommand(action)),
    ),
    vscode.window.onDidChangeActiveTextEditor(() => sidebar.refresh()),
    vscode.commands.registerCommand('diadraw.addShape', async () => {
      const doc = vscode.window.activeTextEditor?.document;
      if (doc?.languageId === 'diadraw' && !Preview.target()) {
        Preview.show(doc, context, await diadraw());
      }
      await sidebar.focus();
    }),
    ...viewCommands.map((command) =>
      vscode.commands.registerCommand(`diadraw.${command}`, () =>
        Preview.manageActiveView(command),
      ),
    ),
    vscode.commands.registerCommand('diadraw.clearCanvas', () => Preview.clearCanvas()),
    vscode.commands.registerCommand('diadraw.showSteps', () => Preview.showSteps()),
    vscode.commands.registerCommand('diadraw.showProperties', () => Preview.showProperties()),
    vscode.commands.registerCommand('diadraw.showDiagramProperties', () =>
      Preview.showProperties(true),
    ),
    vscode.commands.registerCommand('diadraw.present', () => Preview.present(context)),
    vscode.commands.registerCommand('diadraw.revealOnCanvas', () => Preview.reveal(context)),
    vscode.commands.registerCommand('diadraw.openCanvas', async () => {
      const doc = vscode.window.activeTextEditor?.document;
      if (doc?.languageId === 'diadraw') {
        Preview.show(doc, context, await diadraw(), 'canvas');
      }
    }),
    vscode.commands.registerCommand('diadraw.openPreview', async () => {
      const editor = vscode.window.activeTextEditor;
      if (editor?.document.languageId === 'diadraw') {
        Preview.show(editor.document, context, await diadraw());
      }
    }),
    vscode.commands.registerCommand('diadraw.export', async () => {
      const doc = vscode.window.activeTextEditor?.document;
      if (doc?.languageId === 'diadraw') {
        Preview.show(doc, context, await diadraw(), 'export');
      } else {
        Preview.exportActive();
      }
    }),
    vscode.commands.registerCommand('diadraw.importDiagram', () => Preview.importDiagram()),
    vscode.commands.registerCommand('diadraw.shareLink', () => Preview.share(context)),
    vscode.commands.registerCommand('diadraw.openUrl', () => openUrl(context)),
    vscode.commands.registerCommand('diadraw.exportSvg', exportSvg),
  );
}

/** Called by VS Code when the extension stops: shuts the language server down. */
export async function deactivate(): Promise<void> {
  await client?.stop();
}

/**
 * Asks for a URL or a share link, reads the diagram there with a 30-second limit, and opens it as a
 * new document.
 */
async function openUrl(context: vscode.ExtensionContext) {
  const input = await vscode.window.showInputBox({
    title: 'Open Diagram from URL',
    prompt: 'Paste a DiaDraw share link or an HTTP(S) URL to a .draw file.',
    ignoreFocusOut: true,
    validateInput(value) {
      try {
        diagramUrl(value);
      } catch (error) {
        return (error as Error).message;
      }
      return undefined;
    },
  });
  if (!input) {
    return;
  }
  try {
    const url = diagramUrl(input);
    const source = await vscode.window.withProgress(
      {
        location: vscode.ProgressLocation.Notification,
        title: 'Opening diagram…',
        cancellable: true,
      },
      async (_, token) => {
        const controller = new AbortController();
        const cancel = token.onCancellationRequested(() => controller.abort());
        const timer = setTimeout(() => controller.abort(), 30000);
        try {
          const text = await readDiagramLink(url, controller.signal);
          return token.isCancellationRequested ? undefined : text;
        } catch (error) {
          if (token.isCancellationRequested) {
            return;
          }
          if (controller.signal.aborted) {
            throw new Error('Opening the diagram timed out.');
          }
          throw error;
        } finally {
          clearTimeout(timer);
          cancel.dispose();
        }
      },
    );
    if (source !== undefined) {
      await Preview.createDocument(context, source);
    }
  } catch (error) {
    void vscode.window.showErrorMessage(
      'DiaDraw: ' + (error instanceof Error ? error.message : String(error)),
    );
  }
}

/**
 * Saves one view of the active document as an SVG file, without opening a preview. Asks which view
 * when there are several.
 */
async function exportSvg(): Promise<void> {
  const doc = vscode.window.activeTextEditor?.document;
  if (doc?.languageId !== 'diadraw') {
    return;
  }
  const dd = await diadraw();
  const { views } = renderOnce(dd, doc.getText(), fileOf(doc));
  const view =
    views.length > 1
      ? await vscode.window.showQuickPick([...views], { placeHolder: 'View to export' })
      : views[0];
  if (view === undefined) {
    return;
  }
  const outcome = renderOnce(dd, doc.getText(), fileOf(doc), view);
  if (outcome.svg === undefined) {
    void vscode.window.showErrorMessage(
      `DiaDraw: ${plainMessage(outcome.error ?? 'nothing to export')}`,
    );
    return;
  }
  const target = await vscode.window.showSaveDialog({
    defaultUri: doc.uri.with({ path: doc.uri.path.replace(/\.draw$/, `.${view}.svg`) }),
    filters: { SVG: ['svg'] },
  });
  if (target) {
    await vscode.workspace.fs.writeFile(target, Buffer.from(outcome.svg, 'utf8'));
  }
}

/**
 * A live preview beside the editor. It keeps one core session for the document (so layouts stay
 * put across edits), feeds it the text as it changes, and draws again when the session reports
 * a change.
 */
class Preview {
  static readonly #open = new Map<string, Preview>();

  #state: PreviewState | undefined;
  #timer: NodeJS.Timeout | undefined;
  #busy = false;
  #editing = false;
  #disposed = false;
  #revision = 0;
  #selected: string | undefined;
  #inspected: Inspection | undefined;
  #shareId = 0;
  #link: string | undefined;
  #openGuide = false;
  #openShare = false;
  #ready = false;
  #returnToSource = false;
  #pendingReveal: { doc: vscode.TextDocument; version: number; offset: number } | undefined;
  #mapped: { version: number; map: SourceMap } | undefined;
  #marks = vscode.window.createTextEditorDecorationType({
    backgroundColor: new vscode.ThemeColor('editor.rangeHighlightBackground'),
    border: '1px solid',
    borderColor: new vscode.ThemeColor('editor.findMatchHighlightBorder'),
  });

  /**
   * Shows what the text cursor is on in the preview, opening the preview if needed. The request
   * waits until the webview is ready.
   */
  static async reveal(context: vscode.ExtensionContext) {
    const editor = vscode.window.activeTextEditor;
    if (editor?.document.languageId !== 'diadraw') {
      return;
    }
    const dd = await diadraw();
    if (editor !== vscode.window.activeTextEditor || editor.document.isClosed) {
      return;
    }
    const doc = editor.document;
    const request = { doc, version: doc.version, offset: doc.offsetAt(editor.selection.active) };
    const preview = Preview.show(doc, context, dd);
    preview.#pendingReveal = request;
    if (preview.#ready) {
      preview.revealPending();
    }
  }

  /** Whether the session has the document's text, so what it says of offsets holds there. */
  private inStep(): boolean {
    return this.session.source === this.doc.getText();
  }

  /** The source map of the document, from the session's own parse; undefined before a sync. */
  private sourceMap(): SourceMap | undefined {
    if (this.#mapped?.version !== this.doc.version) {
      if (!this.inStep()) {
        return undefined;
      }
      this.#mapped = { version: this.doc.version, map: this.session.sourceMap() };
    }
    return this.#mapped.map;
  }

  /**
   * Carries out the waiting `reveal` request: switches to the view the cursor was on, or selects
   * and scrolls to the element or line. Drops the request if the text changed in the meantime.
   */
  private revealPending() {
    const request = this.#pendingReveal;
    this.#pendingReveal = undefined;
    if (
      !request ||
      request.doc !== this.doc ||
      this.doc.isClosed ||
      request.version !== this.doc.version ||
      this.#editing ||
      this.#busy
    ) {
      return;
    }
    if (!this.inStep()) {
      this.sync();
    }
    const state = this.#state;
    if (!state) {
      return;
    }
    const target = destination(this.session.declaredAt(request.offset), state);
    if (target.view !== undefined) {
      this.render(target.view);
      this.send({ type: 'focusCanvas' });
    } else if (target.selection) {
      this.send({ type: 'reveal', id: target.id, selection: target.selection });
    } else {
      void vscode.window.showInformationMessage('DiaDraw: ' + plainMessage(target.message));
    }
  }

  /**
   * Highlights on the canvas what the text cursor of `editor` is on, or clears the highlight when
   * the cursor is elsewhere or the drawing is behind the text.
   */
  private linkCursor(editor: vscode.TextEditor | undefined) {
    if (!this.#ready || !this.panel.visible || !this.#state?.drawing || this.#editing) {
      return;
    }
    const id =
      editor?.document === this.doc && !this.#timer && this.inStep()
        ? destination(
            this.session.declaredAt(this.doc.offsetAt(editor.selection.active)),
            this.#state,
          ).id
        : undefined;
    this.send({ type: 'linked', id });
  }

  /**
   * Highlights the declarations of `selection` in the editors that show the document, scrolls to
   * the first one, and returns their ranges. Without a selection it clears them.
   */
  private mark(selection?: Selection) {
    const map = selection && !this.#timer && !this.doc.isClosed ? this.sourceMap() : undefined;
    const ranges =
      selection && map
        ? declarations(map, this.#state?.view, selection).map(
            ({ from, to }) =>
              new vscode.Selection(this.doc.positionAt(from), this.doc.positionAt(to)),
          )
        : [];
    for (const editor of vscode.window.visibleTextEditors) {
      if (editor.document === this.doc) {
        editor.setDecorations(this.#marks, ranges);
        if (ranges[0]) {
          editor.revealRange(ranges[0], vscode.TextEditorRevealType.InCenterIfOutsideViewport);
        }
      }
    }
    return ranges;
  }

  /**
   * Shares the active diagram: the one in the text editor, or else the one in the active preview.
   */
  static async share(context: vscode.ExtensionContext) {
    const doc = vscode.window.activeTextEditor?.document;
    if (doc?.languageId === 'diadraw') {
      Preview.show(doc, context, await diadraw(), 'share');
      return;
    }
    const active = [...Preview.#open.values()].find((p) => p.panel.active);
    if (active) {
      await active.requestShare();
    }
  }

  /** Makes a share link of the current text and shows it in the preview's dialog. */
  private async requestShare() {
    if (this.doc.isClosed || this.#link) {
      return;
    }
    const id = ++this.#shareId;
    try {
      const link = await diagramLink(this.doc.getText());
      if (this.#disposed || id !== this.#shareId || !this.panel.visible) {
        return;
      }
      this.#link = link;
      this.send({ type: 'share', id, file: path.basename(this.doc.fileName), link });
    } catch (error) {
      void vscode.window.showErrorMessage(
        'DiaDraw: ' + (error instanceof Error ? error.message : String(error)),
      );
    }
  }

  /**
   * Copies the link shown in the share dialog `id` to the clipboard, and tells the dialog if it
   * worked.
   */
  private async copyShare(id: number) {
    // Only copy the host-generated snapshot that the dialog displayed.
    if (!this.#link || id !== this.#shareId || !this.panel.active) {
      return;
    }
    try {
      await vscode.env.clipboard.writeText(this.#link);
      this.send({ type: 'shared', id, failed: false });
      vscode.window.setStatusBarMessage('DiaDraw: Link copied', 2000);
    } catch {
      this.send({ type: 'shared', id, failed: true });
    }
  }

  /** Opens a new unsaved document with this content, and its preview beside it. */
  static async createDocument(context: vscode.ExtensionContext, content: string) {
    const doc = await vscode.workspace.openTextDocument({ language: 'diadraw', content });
    await Preview.showDocument(context, doc);
  }

  /** Shows a document as text and opens its preview beside it. */
  static async showDocument(context: vscode.ExtensionContext, doc: vscode.TextDocument) {
    // Reuse the current source group when invoked from its adjacent canvas.
    const active = [...Preview.#open.values()].find((p) => p.panel.active);
    const column = vscode.window.visibleTextEditors.find(
      (e) => e.document === active?.doc,
    )?.viewColumn;
    const existing = vscode.window.visibleTextEditors.find((e) => e.document === doc);
    await vscode.window.showTextDocument(doc, {
      preview: false,
      viewColumn: existing?.viewColumn ?? column ?? vscode.ViewColumn.Active,
    });
    Preview.show(doc, context, await diadraw());
  }

  /** Shows the interaction guide in the active preview. Returns false when no preview is active. */
  static guide() {
    const preview = [...Preview.#open.values()].find((item) => item.panel.active);
    if (!preview) {
      return false;
    }
    if (preview.#ready) {
      preview.send({ type: 'showGuide' });
    } else {
      preview.#openGuide = true;
    }
    return true;
  }

  /** Shows the examples: in the active preview's dialog, or else in a VS Code picker. */
  static async chooseExample(context: vscode.ExtensionContext) {
    const active = [...Preview.#open.values()].find((p) => p.panel.active);
    if (active) {
      active.send({ type: 'examples', groups: choices(examples) });
      return;
    }
    const items: vscode.QuickPickItem[] = [];
    for (const group of examples) {
      items.push({ label: group.label, kind: vscode.QuickPickItemKind.Separator });
      for (const entry of group.entries) {
        items.push({ label: entry.title, description: entry.name });
      }
    }
    const picked = await vscode.window.showQuickPick(items, {
      title: 'Open DiaDraw Example',
      matchOnDescription: true,
    });
    if (picked) {
      await Preview.openExample(context, picked.description);
    }
  }

  /** Opens the example with this name as a new document. An unknown name does nothing. */
  private static async openExample(context: vscode.ExtensionContext, name: unknown) {
    const entry = examples.flatMap((g) => g.entries).find((item) => item.name === name);
    if (entry) {
      await Preview.createDocument(context, entry.source);
    }
  }

  /** Runs a view command, such as New View, on the active preview. */
  static manageActiveView(command: ViewCommand) {
    return [...Preview.#open.values()].find((preview) => preview.panel.active)?.manageView(command);
  }

  /** Runs a shape or canvas menu command in the active preview. */
  static shapeCommand(action: string) {
    for (const preview of Preview.#open.values()) {
      if (preview.panel.active && action === 'revealInSource' && !preview.#ready) {
        preview.#returnToSource = true;
        return;
      }
      if (preview.panel.active && preview.#state?.drawing && !preview.#editing && !preview.#busy) {
        preview.send({ type: 'shapeCommand', action });
      }
    }
  }

  /**
   * Empties the active diagram, from its preview or its text editor, with `clearDiagram`, which
   * asks first when unsaved text would be lost.
   */
  static async clearCanvas() {
    // VS Code can retain the adjacent text editor while the webview is active.
    const active = () => [...Preview.#open.values()].find((item) => item.panel.active);
    const target = () => active()?.doc ?? vscode.window.activeTextEditor?.document;
    const doc = target();
    if (!doc) {
      return;
    }
    const preview = Preview.#open.get(doc.uri.toString());
    const current = () =>
      target() === doc && !(preview && (preview.#busy || preview.#editing || preview.#disposed));
    if (current()) {
      await clearDiagram(doc, current);
    }
  }

  /** Opens the steps outline in the active preview, or says that its view has no scenario. */
  static showSteps(): void {
    for (const preview of Preview.#open.values()) {
      if (preview.panel.active) {
        if (preview.#state?.steps) {
          preview.send({ type: 'showSteps' });
        } else {
          void vscode.window.showInformationMessage(
            'DiaDraw: Choose a view of a scenario to edit its steps.',
          );
        }
      }
    }
  }

  /**
   * Opens the properties panel in the active preview: those of the selection, or of the diagram.
   */
  static showProperties(diagram = false): void {
    for (const preview of Preview.#open.values()) {
      if (preview.panel.active) {
        preview.send({ type: 'showProperties', diagram });
      }
    }
  }

  /**
   * What the sidebar acts on: the preview of the active text editor, or else the active preview.
   * Undefined when there is none, or it has nothing drawn.
   */
  static target(): Target | undefined {
    const doc = vscode.window.activeTextEditor?.document;
    const preview = doc
      ? Preview.#open.get(doc.uri.toString())
      : [...Preview.#open.values()].find((p) => p.panel.active);
    if (!preview?.panel.visible || preview.doc.isClosed || !preview.#state?.drawing) {
      return;
    }
    return {
      revision: preview.#revision,
      views: preview.#state.views,
      view: preview.#state.view,
      file: path.basename(preview.doc.fileName),
      switchView: (view) => {
        if (!preview.#editing && !preview.#busy) {
          preview.render(view);
        }
      },
      add: (shapes, key) =>
        void preview.edit(
          (view) => shapes.insert(preview.session, view, key, preview.#selected),
          true,
        ),
    };
  }

  private constructor(
    private doc: vscode.TextDocument,
    private readonly panel: vscode.WebviewPanel,
    private readonly dd: DiaDraw,
    private readonly session: Session,
    private openExport: boolean,
  ) {}

  /** Starts an import: in the active preview's dialog, or else with VS Code's own pickers. */
  static async importDiagram() {
    const active = [...Preview.#open.values()].find((p) => p.panel.active);
    if (active) {
      active.send({ type: 'showImport', keep: imports.keep });
    } else {
      await imports.pick();
    }
  }

  /** Presents the active diagram in its own panel, starting at the view its preview shows. */
  static async present(context: vscode.ExtensionContext) {
    const editor = vscode.window.activeTextEditor;
    const preview = editor
      ? Preview.#open.get(editor.document.uri.toString())
      : [...Preview.#open.values()].find((p) => p.panel.active);
    const doc = editor?.document ?? preview?.doc;
    if (doc?.languageId === 'diadraw' && !doc.isClosed) {
      present(context, await diadraw(), doc, preview ? preview.#state?.view : undefined);
    }
  }

  /** Opens the export dialog of the active preview. */
  static exportActive(): void {
    for (const preview of Preview.#open.values()) {
      if (preview.panel.active) {
        preview.requestExport();
      }
    }
  }

  /**
   * Opens the preview of a document, or brings the existing one forward: there is one for each
   * document. `mode` says where it goes (beside the text, or in its place) and which dialog to
   * open.
   */
  static show(
    doc: vscode.TextDocument,
    context: vscode.ExtensionContext,
    dd: DiaDraw,
    mode: 'split' | 'canvas' | 'export' | 'share' = 'split',
  ): Preview {
    const key = doc.uri.toString();
    const existing = Preview.#open.get(key);
    const exporting = mode === 'export';
    const column = mode === 'canvas' ? vscode.ViewColumn.Active : vscode.ViewColumn.Beside;
    if (existing) {
      if (existing.doc !== doc) {
        existing.#pendingReveal = undefined;
        existing.#mapped = undefined;
        existing.doc = doc;
      }
      const beside = existing.panel.viewColumn !== vscode.window.activeTextEditor?.viewColumn;
      existing.panel.reveal(
        exporting || mode === 'share' || (mode === 'split' && beside)
          ? existing.panel.viewColumn
          : column,
      );
      if (mode === 'share') {
        if (existing.#ready) {
          void existing.requestShare();
        } else {
          existing.#openShare = true;
        }
      } else if (exporting) {
        existing.requestExport();
      } else if (existing.session.source !== doc.getText()) {
        existing.sync();
      }
      return existing;
    }
    const assets = vscode.Uri.joinPath(context.extensionUri, 'dist', 'preview');
    const coreAssets = vscode.Uri.joinPath(context.extensionUri, 'dist', 'core');
    const panel = vscode.window.createWebviewPanel(
      'diadraw.preview',
      `Preview ${path.basename(doc.fileName)}`,
      column,
      { enableScripts: true, localResourceRoots: [assets, coreAssets] },
    );
    const file = fileOf(doc);
    const session = dd.createSession(doc.getText(), file === undefined ? {} : { path: file });
    const preview = new Preview(doc, panel, dd, session, exporting);
    preview.#openShare = mode === 'share';
    Preview.#open.set(key, preview);
    session.on('libraries', () => {
      if (!preview.#editing) {
        preview.render();
      }
    });
    // Closing and reopening the editor can replace the TextDocument while its preview stays open.
    const opened = vscode.workspace.onDidOpenTextDocument((document) => {
      if (document.uri.toString() === key) {
        preview.#mapped = undefined;
        preview.doc = document;
        preview.sync();
      }
    });
    const changes = vscode.workspace.onDidChangeTextDocument((e) => {
      if (e.document.uri.toString() === key && !preview.#editing && e.contentChanges.length) {
        preview.schedule();
      }
    });
    const caret = vscode.window.onDidChangeTextEditorSelection(({ textEditor }) => {
      if (textEditor.document === preview.doc && textEditor === vscode.window.activeTextEditor) {
        preview.linkCursor(textEditor);
      }
    });
    const focus = vscode.window.onDidChangeActiveTextEditor((editor) => preview.linkCursor(editor));
    panel.onDidChangeViewState(() => {
      if (!panel.visible) {
        preview.#ready = false;
        preview.mark();
        preview.#returnToSource = false;
        preview.#link = undefined;
        preview.#openGuide = false;
        ++preview.#shareId;
      }
      sidebar.refresh();
    });
    panel.webview.onDidReceiveMessage((m) => {
      if (m?.type === 'ready') {
        preview.#selected = undefined;
        preview.render();
        preview.#ready = true;
        preview.revealPending();
        // Order matters when both navigation commands arrive during startup.
        if (preview.#returnToSource) {
          preview.#returnToSource = false;
          preview.send({ type: 'shapeCommand', action: 'revealInSource' });
        }
        if (preview.#openShare) {
          preview.#openShare = false;
          void preview.requestShare();
        } else if (preview.#openGuide) {
          preview.send({ type: 'showGuide' });
        }
        preview.#openGuide = false;
      } else if (m?.type === 'shortcuts' && panel.active) {
        void vscode.commands.executeCommand('diadraw.keyboardShortcuts');
      } else if (m?.type === 'copyShare') {
        void preview.copyShare(m.id);
      } else if (m?.type === 'dismissShare' && m.id === preview.#shareId) {
        preview.#link = undefined;
      } else if (m?.type === 'chooseImport' && panel.active) {
        const column = vscode.window.visibleTextEditors.find(
          (e) => e.document === preview.doc,
        )?.viewColumn;
        void imports.chooseFile(m.format, m.keep, column);
      } else if (m?.type === 'opened') {
        preview.openExport = false;
      } else if (m?.revision === preview.#revision && preview.#state && !preview.#editing) {
        const state = preview.#state;
        if (m.type === 'source' || m.type === 'undo' || m.type === 'redo') {
          void preview.sourceCommand(m.type, m.selection);
        } else if (
          m.type === 'dropHint' &&
          state.view &&
          state.drawing &&
          Number.isSafeInteger(m.request)
        ) {
          const hint = previewDrop(session, state.view, state.drawing, m.detail);
          preview.send({ type: 'dropHint', request: m.request, hint });
        } else if (m.type === 'connectTo' && state.drawing && !preview.#busy) {
          const source = visibleSubject(state.drawing, 'element', m.id);
          if (source) {
            void preview.connectTo(source.id, state);
          }
        } else if (m.type === 'layer' && state.drawing && state.view && !preview.#busy) {
          const { drawing } = state;
          const ids: unknown[] = Array.isArray(m.ids) ? m.ids : [];
          void preview.pickLayer(
            state.view,
            ids.filter(
              (id): id is string => typeof id === 'string' && Object.hasOwn(drawing.nodes, id),
            ),
          );
        } else if (m.type === 'connection' && state.drawing && state.view && !preview.#busy) {
          const subject = visibleSubject(state.drawing, m.kind, m.id);
          if (!subject) {
            void vscode.window.showInformationMessage(
              'DiaDraw: Select one shape or connection on the canvas.',
            );
          } else if (m.action === 'drawAsConnectors' && subject.kind === 'relationship') {
            void preview.promptConnectors(state.view, subject.id);
          } else {
            void preview.edit((view) => editConnection(session, view, subject, m.action));
          }
        } else if (m.type === 'reverse' && state.drawing) {
          const line = visibleSubject(state.drawing, 'relationship', m.id);
          if (line) {
            void preview.edit((view) => editProperties(session, view, line, 'reverse', undefined));
          }
        } else if (m.type === 'clipboard' && state.drawing && !preview.#busy) {
          const drawing = state.drawing;
          if (m.action === 'copyShapes') {
            if (preview.doc.isClosed || session.source !== preview.doc.getText()) {
              preview.sync();
              return;
            }
            try {
              shapeClipboard.copy(session, drawing, m.elements);
              vscode.window.setStatusBarMessage('DiaDraw: Shapes copied', 2000);
            } catch (error) {
              void vscode.window.showWarningMessage('DiaDraw: ' + String(error));
            }
          } else {
            void preview.edit(() => shapeClipboard.edit(session, drawing, m.action, m.elements));
          }
        } else if (m.type === 'edit' && state.drawing) {
          void preview.edit((view) => editCanvas(session, view, m.action, m.detail));
        } else if (m.type === 'stepEdit' && state.steps) {
          void preview.edit((view) => editStep(session, view, m));
        } else if (
          m.type === 'scenarioTitle' &&
          m.id === state.steps?.id &&
          typeof m.title === 'string'
        ) {
          void preview.edit((view) => ({
            update: session.setScenarioTitle(m.id, m.title),
            view,
          }));
        } else if (
          m.type === 'pickStep' &&
          state.steps &&
          (m.row === undefined || (Number.isSafeInteger(m.row) && state.steps.rows[m.row]))
        ) {
          void preview.pickStep(state.steps.id, m.row);
        } else if (m.type === 'shapes' && state.drawing) {
          void sidebar.focus();
        } else if (m.type === 'inspect' && state.drawing && state.view) {
          const subject: Inspection | undefined =
            m.kind === 'document' && m.id === state.view
              ? { kind: 'document', id: state.view }
              : visibleSubject(state.drawing, m.kind, m.id);
          preview.#inspected = subject;
          if (subject) {
            try {
              if (subject.kind === 'document') {
                const diagram = describeDiagram(dd, session, state.view);
                preview.send({ type: 'properties', ...subject, diagram });
              } else {
                const properties = describeProperties(
                  dd,
                  session,
                  state.view,
                  subject,
                  state.drawing,
                );
                preview.send({ type: 'properties', ...subject, properties });
              }
            } catch (error) {
              preview.send({ type: 'propertyError', ...subject, message: String(error) });
            }
          }
        } else if (
          (m.type === 'property' || m.type === 'validate' || m.type === 'pickDiagramField') &&
          preview.#inspected &&
          m.kind === preview.#inspected.kind &&
          m.id === preview.#inspected.id
        ) {
          const subject = preview.#inspected;
          if (m.type === 'pickDiagramField') {
            if (subject.kind === 'document') {
              void preview.pickDiagramField(subject.id, m.field);
            }
          } else if (subject.kind === 'document') {
            if (m.type === 'property' && m.action === 'fields') {
              void preview.edit((view) => editDiagram(session, view, m.value));
            } else if (m.type === 'property' && m.action === 'removeTheme') {
              void preview.edit((view) => removeTheme(session, view, m.value));
            } else if (m.type === 'property' && m.action === 'kind') {
              void preview.edit((view) => editKind(session, view, m.value));
            } else if (m.type === 'property' && m.action === 'import') {
              void preview.edit((view) => editImport(dd, session, view, m.value));
            } else if (m.type === 'property' && m.action === 'layout') {
              void preview.edit((view) => editLayout(session, view, m.value));
            } else if (m.type === 'property' && m.action === 'contents') {
              void preview.edit((view) => editContents(dd, session, view, m.value));
            }
          } else if (m.type === 'validate') {
            try {
              const { problems } = propertyPlan(session, subject, m.value);
              preview.send({ type: 'validation', ...subject, request: m.request, problems });
            } catch (error) {
              preview.send({
                type: 'propertyError',
                ...subject,
                request: m.request,
                message: String(error),
              });
            }
          } else {
            void preview.edit((view) => editProperties(session, view, subject, m.action, m.value));
          }
        } else if (m.type === 'selected' && state.drawing) {
          preview.mark(m.selection);
          preview.#selected =
            typeof m.element === 'string' && showsElement(state.drawing, m.element)
              ? m.element
              : undefined;
        } else if (
          m.type === 'identifier' &&
          typeof m.id === 'string' &&
          state.drawing &&
          showsElement(state.drawing, m.id)
        ) {
          void preview.rename(m.id);
        } else if (
          m.type === 'inside' &&
          preview.#inspected?.kind === 'element' &&
          preview.#inspected.id === m.id &&
          preview.#selected === m.id
        ) {
          void preview.manageView(m.create === true ? 'newInteriorView' : 'openInside');
        } else if (m.type === 'examples') {
          preview.send({ type: 'examples', groups: choices(examples) });
        } else if (m.type === 'example') {
          void Preview.openExample(context, m.name);
        } else if (m.type === 'views') {
          void preview.manageView('switchView');
        } else if (m.type === 'page' && state.views.includes(m.view)) {
          const page = renderState(session, m.view);
          preview.send({ type: 'page', view: m.view, svg: page.svg, error: page.error });
        } else if (m.type === 'export' && isFormat(m.format) && typeof m.all === 'boolean') {
          void preview.export(m.format, m.all);
        }
      }
    });
    panel.onDidDispose(() => {
      preview.#disposed = true;
      clearTimeout(preview.#timer);
      caret.dispose();
      focus.dispose();
      preview.#marks.dispose();
      opened.dispose();
      changes.dispose();
      session.dispose();
      Preview.#open.delete(key);
      sidebar.refresh();
    });
    context.subscriptions.push(panel);
    panel.webview.html = previewHtml(
      randomBytes(16).toString('base64'),
      panel.webview.cspSource,
      panel.webview.asWebviewUri(assets).toString(),
      panel.webview.asWebviewUri(vscode.Uri.joinPath(coreAssets, 'diadraw.wasm')).toString(),
    );
    return preview;
  }

  /** Posts a message to the webview, with the revision of the drawing it belongs to. */
  private send(message: object): void {
    if (!this.#disposed) {
      void this.panel.webview.postMessage({ ...message, revision: this.#revision });
    }
  }

  /**
   * Shows the source with the selection's declarations selected, or runs undo or redo there. Undo
   * belongs to the text editor, so it gets the focus for the command and the canvas takes it back.
   */
  private async sourceCommand(
    command: 'source' | 'undo' | 'redo',
    selection?: Selection,
  ): Promise<void> {
    const revision = this.#revision;
    const visible = vscode.window.visibleTextEditors.find((editor) => editor.document === this.doc);
    const column = this.panel.viewColumn;
    try {
      const editor = await vscode.window.showTextDocument(this.doc.uri, {
        viewColumn:
          visible?.viewColumn ??
          (command === 'source' ? vscode.ViewColumn.Beside : (column ?? vscode.ViewColumn.Active)),
        preview: false,
      });
      if (
        command === 'source' &&
        revision === this.#revision &&
        editor === vscode.window.activeTextEditor &&
        editor.document === this.doc &&
        !this.#disposed &&
        selection &&
        this.session.source === this.doc.getText()
      ) {
        const ranges = this.mark(selection);
        if (ranges.length) {
          editor.selections = ranges;
        }
      }
      // Undo/redo must target this document's native undo stack, never another editor.
      if (
        command !== 'source' &&
        editor === vscode.window.activeTextEditor &&
        editor.document === this.doc &&
        !this.#disposed
      ) {
        await vscode.commands.executeCommand(command);
        if (!this.#disposed && editor === vscode.window.activeTextEditor) {
          this.sync();
          this.panel.reveal(column);
          this.send({ type: 'focusCanvas' });
        }
      }
    } catch (error) {
      void vscode.window.showErrorMessage('DiaDraw: ' + String(error));
    }
  }

  /**
   * Runs one view command, asking for the name or the confirmation it needs. Stops when the drawing
   * changed while a prompt was open.
   */
  private async manageView(command: ViewCommand): Promise<void> {
    const state = this.#state;
    if (!state?.view || this.#editing || this.#busy) {
      return;
    }
    const revision = this.#revision;
    const current = () =>
      !this.#disposed && revision === this.#revision && !this.#editing && !this.#busy;
    try {
      const interior = interiorTarget(this.session, state, this.#selected);
      if (command === 'switchView') {
        const picked = await vscode.window.showQuickPick(viewChoices(state, interior), {
          title: 'DiaDraw · Switch View',
          placeHolder: 'Find a view or choose an action',
        });
        if (!picked || !current()) {
          return;
        }
        if (picked.command === 'switchView') {
          if (picked.view !== state.view) {
            this.render(picked.view);
          }
          return;
        }
        command = picked.command;
      }
      if (!state.drawing) {
        void vscode.window.showWarningMessage(
          'DiaDraw: Fix the diagram errors before editing views.',
        );
        return;
      }
      if (command === 'newSequence') {
        const { empty, value, validateInput } = sequencePrompt(this.session);
        const name = await vscode.window.showInputBox({
          title: 'New Sequence Diagram',
          prompt: 'Scenario name',
          value,
          validateInput,
        });
        if (!name || !current()) {
          return;
        }
        let starter = false;
        if (empty) {
          const choice = await vscode.window.showQuickPick(
            [
              {
                label: 'Add a person and a system',
                description: 'Include a first message',
                starter: true,
              },
              { label: 'Start with no participants', starter: false },
            ],
            { title: 'Sequence Participants' },
          );
          if (!choice || !current()) {
            return;
          }
          starter = choice.starter;
        }
        await this.edit((view) => createSequence(this.session, view, name, starter));
        return;
      }
      if (command === 'openInside' || command === 'newInteriorView') {
        if (!interior || interior.element !== this.#selected) {
          void vscode.window.showInformationMessage(
            'DiaDraw: Select one shape to open its interior.',
          );
        } else if (interior.exists) {
          this.render(interior.view);
        } else if (command === 'newInteriorView') {
          await this.edit((view) =>
            editView(this.session, view, {
              command: 'newInteriorView',
              element: interior.element,
              view: interior.view,
            }),
          );
        } else {
          void vscode.window.showInformationMessage(
            'DiaDraw: This shape has no interior view. Use New Interior View to create one.',
          );
        }
        return;
      }
      if (command === 'removeView') {
        const { view = '', writtenViews = [] } = state;
        if (!canRemoveView({ current: view, writtenViews })) {
          void vscode.window.showInformationMessage(
            writtenViews.includes(view)
              ? 'DiaDraw: Keep at least one view in the diagram.'
              : `DiaDraw: The text does not write “${view}”, so there is no view to remove.`,
          );
          return;
        }
        const answer = await vscode.window.showWarningMessage(
          viewRemovalQuestion(this.session.state().model.views, view),
          { modal: true },
          'Remove',
        );
        if (answer === 'Remove' && current()) {
          await this.edit((view) => editView(this.session, view, { command: 'removeView' }));
        }
        return;
      }
      if (command === 'removeScenario') {
        const { model } = this.session.state();
        const scenario = model.scenarios?.find((s) => s.id === state.steps?.id);
        if (!scenario || scenario.importedFrom !== undefined) {
          void vscode.window.showInformationMessage(
            scenario
              ? `DiaDraw: “${scenario.id}” is declared in ${fileName(scenario.importedFrom!)}. Remove it there.`
              : 'DiaDraw: Choose a view of a scenario to remove the scenario.',
          );
          return;
        }
        const answer = await vscode.window.showWarningMessage(
          scenarioRemovalQuestion(model.views, scenario),
          { modal: true },
          'Remove',
        );
        if (answer === 'Remove' && current()) {
          await this.edit((view) =>
            editView(this.session, view, { command: 'removeScenario', scenario: scenario.id }),
          );
        }
        return;
      }
      if (command === 'moveViewUp' || command === 'moveViewDown') {
        const past = viewPassed(state, command);
        if (past === undefined) {
          void vscode.window.showInformationMessage(`DiaDraw: ${viewStays(state, command)}`);
        } else {
          await this.edit((view) => editView(this.session, view, { command: 'moveView', past }));
        }
        return;
      }
      const rename = command === 'renameView';
      const name = await vscode.window.showInputBox({
        title: rename ? 'Rename View' : 'New View',
        prompt: 'View name',
        value: rename ? state.view : this.session.freshViewId(),
        validateInput: (input) =>
          viewNameProblem(state.views, input, rename ? state.view : undefined),
      });
      if (name !== undefined && current() && !(rename && name.trim() === state.view)) {
        const action = { command, name };
        await this.edit((view) => editView(this.session, view, action));
      }
    } catch (error) {
      void vscode.window.showErrorMessage('DiaDraw: ' + String(error));
    }
  }

  /**
   * Asks for the connectors' label, then draws the relationship as connectors. An empty label draws
   * it as a line again.
   */
  private async promptConnectors(view: string, id: string) {
    const revision = this.#revision;
    try {
      const value = await vscode.window.showInputBox({
        title: 'Draw as Connectors',
        prompt: 'Connector label. Leave empty to draw a line again.',
        value: this.session.connectorLabel(view, id) ?? this.session.freeConnectorLabel(view),
      });
      if (value !== undefined && !this.#disposed && revision === this.#revision) {
        await this.edit((active) =>
          editConnection(
            this.session,
            active,
            { kind: 'relationship', id },
            'drawAsConnectors',
            value,
          ),
        );
      }
    } catch (error) {
      void vscode.window.showErrorMessage('DiaDraw: ' + String(error));
    } finally {
      this.focusAfterPicker();
    }
  }

  /** Asks what to connect the shape `source` to, and draws the line. */
  private async connectTo(source: string, state: PreviewState) {
    const revision = this.#revision;
    const items = connectionTargets(state, source);
    if (!items.length) {
      void vscode.window.showInformationMessage('DiaDraw: Add another shape to connect to.');
      return;
    }
    const picked = await vscode.window.showQuickPick(items, {
      title: `Connect ${state.names?.[source] || source} to…`,
      matchOnDescription: true,
    });
    if (picked && !this.#disposed && revision === this.#revision) {
      await this.edit((view) =>
        editCanvas(this.session, view, 'connect', { source, target: picked.target }),
      );
    }
    // A native picker returns focus to the webview frame. Restore the canvas
    // so the next keyboard shortcut (in particular Undo) reaches the diagram.
    this.focusAfterPicker();
  }

  /** Asks where the layout is to put the shapes `ids` of `view`, and tells it. */
  private async pickLayer(view: string, ids: readonly string[]) {
    const revision = this.#revision;
    try {
      const choices = this.session.layerChoices(view, ids);
      const items = layerItems(choices);
      if (!items.length) {
        const why = choices.find((c) => c.problem !== undefined)?.problem;
        void vscode.window.showInformationMessage(
          `DiaDraw: ${why ?? 'Select a shape that the layout places'}.`,
        );
        return;
      }
      const picked = await vscode.window.showQuickPick(items, { title: 'Layer' });
      if (picked && !this.#disposed && revision === this.#revision) {
        await this.edit((now) =>
          editCanvas(this.session, now, 'layer', {
            command: picked.command,
            ids,
            ...(picked.tag !== undefined && { tag: picked.tag }),
          }),
        );
      }
    } catch (error) {
      void vscode.window.showErrorMessage('DiaDraw: ' + String(error));
    } finally {
      this.focusAfterPicker();
    }
  }

  /** Gives the focus back to the canvas after a VS Code picker, if the preview is still active. */
  private focusAfterPicker() {
    if (!this.#disposed && this.panel.active) {
      this.send({ type: 'focusCanvas' });
    }
  }

  /** Asks for a kind of step and inserts it into the scenario at `row`. */
  private async pickStep(id: string, row: number | undefined): Promise<void> {
    const revision = this.#revision;
    try {
      const items = this.session.scenarioSteps(id).templates.map(({ label, text }) => ({
        label,
        description: text,
        text,
      }));
      const picked = await vscode.window.showQuickPick(items, {
        title: 'Add Sequence Step',
        matchOnDescription: true,
      });
      if (picked && !this.#disposed && revision === this.#revision) {
        await this.edit((view) =>
          editStep(this.session, view, { action: 'insert', row, text: picked.text }),
        );
      }
    } catch (error) {
      void vscode.window.showErrorMessage('DiaDraw: ' + String(error));
    }
  }

  /** Asks for the theme, base theme or notation of the diagram, and sets it. */
  private async pickDiagramField(view: string, field: string): Promise<void> {
    const revision = this.#revision;
    const inspected = this.#inspected;
    try {
      const { items, title } = diagramOptions(this.dd, this.session, view, field);
      const picked = await vscode.window.showQuickPick(items, { title, matchOnDescription: true });
      if (
        picked &&
        !this.#disposed &&
        revision === this.#revision &&
        this.#inspected === inspected
      ) {
        await this.edit(() => editDiagram(this.session, view, { [field]: picked.value }));
      }
    } catch (error) {
      void vscode.window.showErrorMessage('DiaDraw: ' + String(error));
    }
  }

  /** Asks for a new identifier for the element and renames it. */
  private async rename(id: string): Promise<void> {
    const revision = this.#revision;
    const value = await vscode.window.showInputBox({
      title: 'Rename element',
      prompt: 'Identifier',
      value: id.split('.').pop() ?? id,
    });
    if (value?.trim() && revision === this.#revision && !this.#disposed) {
      await this.edit((view) =>
        editCanvas(this.session, view, 'identifier', { id, to: value.trim() }),
      );
    }
  }

  /**
   * Applies one change to the diagram: `change` edits the session, and the text edits it returns go
   * to the document as one undo step. Draws again whether or not it worked. `adding` tells the
   * person when the new shape is not in the view shown.
   */
  private async edit(change: (view: string) => CanvasEdit, adding = false): Promise<void> {
    const view = this.#state?.view;
    if (!view || this.#editing || this.#busy) {
      return;
    }
    if (this.doc.isClosed) {
      void vscode.window.showWarningMessage(
        'DiaDraw: Reopen the source before editing the canvas.',
      );
      return;
    }
    const before = this.doc.getText();
    if (this.session.source !== before) {
      this.sync();
      void vscode.window.showWarningMessage(
        'DiaDraw: The source changed. Check the updated diagram before editing again.',
      );
      return;
    }
    clearTimeout(this.#timer);
    this.#editing = true;
    const drawn = this.#state?.drawing;
    let applied: CanvasEdit | undefined;
    try {
      const result = change(view);
      const update = result.update;
      if (update && update.source !== before) {
        const edit = new vscode.WorkspaceEdit();
        for (const patch of patches(before, update)) {
          edit.replace(
            this.doc.uri,
            new vscode.Range(this.doc.positionAt(patch.from), this.doc.positionAt(patch.to)),
            patch.insert,
          );
        }
        if (!(await vscode.workspace.applyEdit(edit))) {
          throw new Error('The editor could not apply the canvas change.');
        }
        applied = result;
      } else if (result.stepResult) {
        // Even a refused or whitespace-only edit needs a reply to the outline.
        applied = result;
      }
    } catch (error) {
      void vscode.window.showErrorMessage(
        'DiaDraw: ' + (error instanceof Error ? error.message : String(error)),
      );
    } finally {
      this.#editing = false;
      if (!this.#disposed) {
        // The core applies a gesture synchronously. VS Code owns the final text, even after
        // a rejected edit, line-ending normalization or a concurrent change.
        this.sync(applied);
        if (applied?.openSteps && this.#state?.view === applied.view && this.#state?.steps) {
          this.send({ type: 'showSteps' });
        }
        const id = applied?.selection?.elements[0];
        if (adding && id && this.#state?.drawing && !Object.hasOwn(this.#state.drawing.nodes, id)) {
          void vscode.window.showInformationMessage(
            `DiaDraw: Added ${id} to the model. View ${view} does not show it.`,
          );
        }
        const stays = applied && stayedInPlace(applied, view, drawn, this.#state?.drawing);
        if (stays) {
          void vscode.window.showInformationMessage(`DiaDraw: ${stays}`);
        }
      }
    }
  }

  /** Opens the export dialog, drawing the latest text first. */
  private requestExport(): void {
    this.openExport = true;
    if (this.session.source !== this.doc.getText()) {
      this.sync();
    } else {
      this.send({ type: 'open' });
    }
  }

  /** Exports the view shown, or all of them, asks where to save, and says what was left out. */
  private async export(format: Format, all: boolean): Promise<void> {
    const state = this.#state;
    if (this.#busy || !state?.view || !state.drawing) {
      return;
    }
    if (this.session.source !== this.doc.getText()) {
      this.sync();
      this.send({ type: 'done', error: 'The diagram changed. Check the preview and try again.' });
      return;
    }
    this.#busy = true;
    const views = all ? state.views : [state.view];
    const { names } = exportPlan(path.basename(this.doc.fileName), views, format);
    try {
      const notes: string[] = [];
      const files = await exportFiles(
        this.dd,
        this.session,
        views,
        format,
        (svg) => rasterize(this.panel, svg),
        (note) => notes.push(note),
      );
      if (!this.#disposed) {
        const saved = await saveFiles(this.doc.uri, format, names, files);
        if (saved && notes.length > 0) {
          const more = notes.length > 1 ? ` (and ${notes.length - 1} more like it)` : '';
          void vscode.window.showWarningMessage(`DiaDraw: ${plainMessage(notes[0]!)}${more}`);
        }
        this.send({ type: 'done', saved });
      }
    } catch (error) {
      this.send({ type: 'done', error: error instanceof Error ? error.message : String(error) });
    } finally {
      this.#busy = false;
    }
  }

  /**
   * Gives the session the document's text now, and draws it. `applied` is the edit that led here.
   */
  private sync(applied?: CanvasEdit): void {
    clearTimeout(this.#timer);
    this.#timer = undefined;
    const source = this.doc.getText();
    if (this.session.source !== source) {
      this.session.setSource(source);
    }
    this.render(applied?.view ?? this.#state?.view, applied);
  }

  /** Draws the document again 250 ms after the last change to its text. */
  schedule(): void {
    clearTimeout(this.#timer);
    this.mark();
    this.#timer = setTimeout(() => this.sync(), 250);
  }

  /**
   * Draws `view` and sends it to the webview under a new revision, with the selection and step the
   * edit `applied` leaves. Messages about older revisions are ignored from here on.
   */
  render(view = this.#state?.view, applied?: CanvasEdit): void {
    this.mark();
    const previous = this.#state?.view;
    this.#state = renderState(this.session, view, true);
    if (applied?.selection || this.#state.view !== previous) {
      this.#selected = applied?.selection?.elements[0];
    }
    if (
      !this.#state.drawing ||
      (this.#selected && !showsElement(this.#state.drawing, this.#selected))
    ) {
      this.#selected = undefined;
    }
    this.#inspected = undefined;
    this.#revision = ++nextRevision;
    sidebar.refresh();
    this.send({
      type: 'render',
      ...this.#state,
      selection: applied?.selection && shownOf(this.#state.drawing, applied.selection),
      editLabel: applied?.editLabel,
      row: applied?.row,
      stepResult: applied?.stepResult,
      renamedLines: applied?.update?.renamedLines,
      file: path.basename(this.doc.fileName),
      open: this.openExport,
      busy: this.#busy,
    });
    this.linkCursor(vscode.window.activeTextEditor);
  }
}
