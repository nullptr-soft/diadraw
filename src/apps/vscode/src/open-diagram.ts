import { posix } from 'node:path';
import * as vscode from 'vscode';

/**
 * Lets the person pick one of the workspace's `.draw` files. Undefined when there is none, or none
 * is picked.
 */
async function workspaceDiagram() {
  const files = await vscode.window.withProgress(
    {
      location: vscode.ProgressLocation.Notification,
      title: 'Finding DiaDraw diagrams…',
      cancellable: true,
    },
    async (_, token) => {
      const results = await vscode.workspace.findFiles(
        '**/*.[dD][rR][aA][wW]',
        undefined,
        undefined,
        token,
      );
      return token.isCancellationRequested ? undefined : results;
    },
  );
  if (!files) {
    return;
  }
  if (!files.length) {
    void vscode.window.showInformationMessage('No .draw files found in this workspace.');
    return;
  }
  const items = files
    .map((uri) => ({
      label: posix.basename(uri.path),
      description: vscode.workspace.asRelativePath(uri, true),
      uri,
    }))
    .sort((a, b) => a.description.localeCompare(b.description));
  const result = await vscode.window.showQuickPick(items, {
    title: 'DiaDraw · Workspace Diagrams',
    placeHolder: 'Find a diagram by file or folder',
    matchOnDescription: true,
  });
  return result?.uri;
}

/**
 * Opens a `.draw` file and passes it to `show`: the `resource` the command was run on, or else one
 * the person picks from the workspace or the disk. Picking a URL hands over to the Open from URL
 * command.
 */
export async function openDiagram(
  resource: unknown,
  show: (doc: vscode.TextDocument) => Promise<void>,
) {
  try {
    let uri = resource instanceof vscode.Uri ? resource : undefined;
    if (!uri) {
      const options = [
        { label: '$(folder-opened) Browse Files…', id: 'file' },
        { label: '$(link) Open from URL…', id: 'url' },
      ];
      if (vscode.workspace.workspaceFolders?.length) {
        options.splice(1, 0, { label: '$(files) Workspace Diagrams…', id: 'workspace' });
      }
      const choice = await vscode.window.showQuickPick(options, {
        title: 'DiaDraw · Open Diagram',
        placeHolder: 'Select a location',
      });
      if (!choice) {
        return;
      }
      if (choice.id === 'url') {
        await vscode.commands.executeCommand('diadraw.openUrl');
        return;
      }
      uri =
        choice.id === 'workspace'
          ? await workspaceDiagram()
          : (
              await vscode.window.showOpenDialog({
                title: 'Open Diagram',
                filters: { DiaDraw: ['draw'] },
                canSelectMany: false,
              })
            )?.[0];
    }
    if (!uri || !/\.draw$/i.test(uri.path)) {
      return;
    }
    // Preserve the provider URI and reuse dirty buffers. Only VS Code opens the resource.
    const doc = await vscode.workspace.openTextDocument(uri);
    if (doc.languageId !== 'diadraw') {
      void vscode.window.showWarningMessage('Choose DiaDraw as the language mode for this file.');
      return;
    }
    await show(doc);
  } catch (error) {
    if (!(error instanceof vscode.CancellationError)) {
      void vscode.window.showErrorMessage('DiaDraw: ' + String(error));
    }
  }
}
