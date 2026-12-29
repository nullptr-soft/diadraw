import { randomBytes } from 'node:crypto';
import { basename } from 'node:path';
import type { DiaDraw } from '@diadraw/wasm';
import * as vscode from 'vscode';
import { Presentation, presentationHtml, type Slide } from './presentation';

const panels = new Map<string, vscode.WebviewPanel>();

/** A separate reader leaves the editing canvas, selection and zoom untouched. */
export function present(
  context: vscode.ExtensionContext,
  dd: DiaDraw,
  doc: vscode.TextDocument,
  view: string | undefined,
) {
  const key = doc.uri.toString();
  const existing = panels.get(key);
  if (existing) {
    existing.reveal();
    return;
  }
  const assets = vscode.Uri.joinPath(context.extensionUri, 'dist', 'preview');
  const panel = vscode.window.createWebviewPanel(
    'diadraw.presentation',
    'Present ' + basename(doc.fileName),
    vscode.ViewColumn.Active,
    { enableScripts: true, localResourceRoots: [assets] },
  );
  const session = dd.createSession(
    doc.getText(),
    doc.uri.scheme === 'file' ? { path: doc.uri.fsPath } : {},
  );
  const slides = new Presentation(session, view);
  panels.set(key, panel);
  let timer: ReturnType<typeof setTimeout> | undefined;
  const show = (slide: Slide | undefined) => {
    if (slide && panel.visible) {
      void panel.webview.postMessage(slide);
    }
  };
  panel.webview.onDidReceiveMessage((message) => {
    if (message?.type === 'ready') {
      show(slides.render());
    } else if (message?.type === 'step') {
      show(slides.step(message.direction));
    } else if (message?.type === 'exit') {
      panel.dispose();
    }
  });
  const changed = vscode.workspace.onDidChangeTextDocument((event) => {
    if (event.document.uri.toString() !== key || !event.contentChanges.length) {
      return;
    }
    clearTimeout(timer);
    timer = setTimeout(() => {
      session.setSource(event.document.getText());
      if (panel.visible) {
        show(slides.render());
      }
    }, 250);
  });
  session.on('libraries', () => {
    if (panel.visible) {
      show(slides.render());
    }
  });
  panel.onDidDispose(() => {
    clearTimeout(timer);
    changed.dispose();
    panels.delete(key);
    session.dispose();
  });
  context.subscriptions.push(panel);
  panel.webview.html = presentationHtml(
    randomBytes(16).toString('base64'),
    panel.webview.cspSource,
    panel.webview.asWebviewUri(assets).toString(),
  );
}
