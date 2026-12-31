import { randomBytes } from 'node:crypto';
import type { DiaDraw } from '@diadraw/wasm';
import * as vscode from 'vscode';
import { Shapes } from './shapes';
import { sidebarHtml } from './sidebar-html';

/** The preview the sidebar acts on, as it was at `revision`. */
export interface Target {
  revision: number;
  views: readonly string[];
  view: string | undefined;
  file: string;
  switchView(view: string): void;

  add(shapes: Shapes, key: number): void;
}

/** One native sidebar follows the active editor. A revision identifies both the
 * preview and its rendering, so a delayed click can't edit another document. */
export class Sidebar implements vscode.WebviewViewProvider {
  #view: vscode.WebviewView | undefined;
  #shapes?: Shapes;
  #focus = false;

  constructor(
    private readonly root: vscode.Uri,
    private readonly load: () => Promise<DiaDraw>,
    private readonly target: () => Target | undefined,
  ) {}

  /** Tells the sidebar which diagram and views it acts on now. */
  refresh() {
    if (!this.#view?.visible) {
      return;
    }
    const target = this.target();
    void this.#view.webview.postMessage({
      type: 'target',
      revision: target?.revision,
      views: target?.views,
      view: target?.view,
      file: target?.file,
      source: vscode.window.activeTextEditor?.document.languageId === 'diadraw',
    });
  }

  /** Shows the sidebar and puts the cursor in its search field. */
  async focus() {
    this.#focus = true;
    await vscode.commands.executeCommand('diadraw.shapes.focus');
    this.refresh();
    this.focusSearch();
  }

  /** Puts the cursor in the search field, if the sidebar is visible and that was asked for. */
  private focusSearch() {
    if (this.#view?.visible && this.#focus) {
      void this.#view.webview.postMessage({ type: 'focus' });
    }
  }

  /**
   * Called by VS Code when it creates the sidebar's webview: loads its page and answers its
   * messages.
   */
  resolveWebviewView(view: vscode.WebviewView) {
    this.#view = view;
    const webview = view.webview;
    const assets = vscode.Uri.joinPath(this.root, 'dist', 'preview');
    webview.options = { enableScripts: true, localResourceRoots: [assets] };
    const visible = view.onDidChangeVisibility(() => this.refresh());
    const messages = webview.onDidReceiveMessage(async (m) => {
      if (this.#view !== view) {
        return;
      }
      if (m?.type === 'ready') {
        this.refresh();
        this.focusSearch();
        try {
          this.#shapes ??= new Shapes(await this.load());
          void webview.postMessage({ type: 'libraries', names: this.#shapes.libraries });
        } catch (error) {
          void vscode.window.showErrorMessage('DiaDraw: ' + String(error));
        }
      } else if (m?.type === 'focused') {
        this.#focus = false;
      } else if (m?.type === 'open') {
        await vscode.commands.executeCommand('diadraw.openPreview');
      } else if (
        m?.type === 'search' &&
        this.#shapes &&
        typeof m.query === 'string' &&
        this.#shapes.libraries.includes(m.library) &&
        Number.isSafeInteger(m.offset) &&
        m.offset >= 0 &&
        Number.isSafeInteger(m.request)
      ) {
        const page = this.#shapes.page(m.library, m.query, m.offset);
        void webview.postMessage({ type: 'results', request: m.request, ...page });
      } else {
        const target = this.target();
        if (!target || target.revision !== m?.revision) {
          this.refresh();
          return;
        }
        if (m.type === 'switch' && target.views.includes(m.view)) {
          target.switchView(m.view);
        } else if (m.type === 'insert' && this.#shapes && Number.isSafeInteger(m.key)) {
          target.add(this.#shapes, m.key);
        }
      }
    });
    view.onDidDispose(() => {
      visible.dispose();
      messages.dispose();
      if (this.#view === view) {
        this.#view = undefined;
      }
    });
    webview.html = sidebarHtml(
      randomBytes(16).toString('base64'),
      webview.cspSource,
      webview.asWebviewUri(assets).toString(),
    );
  }
}
