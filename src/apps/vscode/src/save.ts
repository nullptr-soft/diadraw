import { randomUUID } from 'node:crypto';
import { homedir } from 'node:os';
import * as vscode from 'vscode';
import { type Format, formats } from './export-plan';

/** Only the webview has a canvas. Accept one binary reply for this particular page. */
export function rasterize(panel: vscode.WebviewPanel, svg: string): Promise<Uint8Array> {
  const id = randomUUID();
  const listeners: vscode.Disposable[] = [];
  return new Promise<Uint8Array>((resolve, reject) => {
    const cancel = () =>
      reject(new Error('The preview closed or did not finish drawing the image.'));
    const timeout = setTimeout(cancel, 30000);
    listeners.push(new vscode.Disposable(() => clearTimeout(timeout)), panel.onDidDispose(cancel));
    const reply = panel.webview.onDidReceiveMessage((message) => {
      if (message?.type === 'rasterized' && message.id === id) {
        if (message.png instanceof ArrayBuffer && message.png.byteLength > 0) {
          resolve(new Uint8Array(message.png));
        } else {
          reject(new Error(message.error || 'PNG export failed'));
        }
      }
    });
    listeners.push(reply);
    void panel.webview.postMessage({ type: 'rasterize', id, svg }).then((sent) => {
      if (!sent) {
        cancel();
      }
    }, reject);
  }).finally(() => {
    for (const listener of listeners) {
      listener.dispose();
    }
  });
}

/** Individual file pickers confirm replacement. A folder picker needs its own confirmation. */
export async function saveFiles(
  source: vscode.Uri,
  format: Format,
  names: readonly string[],
  files: readonly Uint8Array[],
): Promise<boolean> {
  const local = source.scheme !== 'untitled';
  if (names.length === 1) {
    const defaultUri = local
      ? vscode.Uri.joinPath(source, '..', names[0]!)
      : vscode.Uri.joinPath(
          vscode.workspace.workspaceFolders?.[0]?.uri ?? vscode.Uri.file(homedir()),
          names[0]!,
        );
    const target = await vscode.window.showSaveDialog({
      defaultUri,
      filters: { [formats[format]]: [format] },
    });
    if (!target) {
      return false;
    }
    if (target.toString() === source.toString()) {
      throw new Error('Choose a different file from the source diagram.');
    }
    await vscode.workspace.fs.writeFile(target, files[0]!);
    return true;
  }
  const picked = await vscode.window.showOpenDialog({
    title: 'Export diagrams',
    openLabel: 'Export here',
    canSelectFiles: false,
    canSelectFolders: true,
    canSelectMany: false,
    ...(local ? { defaultUri: vscode.Uri.joinPath(source, '..') } : {}),
  });
  const folder = picked?.[0];
  if (!folder) {
    return false;
  }
  const targets = names.map((name) => vscode.Uri.joinPath(folder, name));
  const existing: string[] = [];
  for (const [i, uri] of targets.entries()) {
    try {
      const stat = await vscode.workspace.fs.stat(uri);
      if (stat.type !== vscode.FileType.File) {
        throw new Error('Cannot replace ' + names[i] + '. Choose another folder.');
      }
      existing.push(names[i]!);
    } catch (error) {
      if (!(error instanceof vscode.FileSystemError && error.code === 'FileNotFound')) {
        throw error;
      }
    }
  }
  if (existing.length) {
    const choice = await vscode.window.showWarningMessage(
      'Replace existing exports?',
      { modal: true, detail: existing.join('\n') },
      'Replace',
    );
    if (choice !== 'Replace') {
      return false;
    }
  }
  for (const [i, target] of targets.entries()) {
    await vscode.workspace.fs.writeFile(target, files[i]!);
  }
  return true;
}
