import * as vscode from 'vscode';
import { clearAction, EMPTY_DIAGRAM } from '@diadraw/web/clear-canvas';

/** Clear the whole diagram, including declarations outside the active view. */
export async function clearDiagram(doc: vscode.TextDocument, current: () => boolean) {
  if (doc.languageId !== 'diadraw' || doc.isClosed) {
    return;
  }
  const version = doc.version;
  const text = doc.getText();
  const normalized = text.replaceAll('\r\n', '\n');
  const action = clearAction(normalized, doc.isDirty || doc.isUntitled ? undefined : normalized);
  if (action === 'nothing') {
    return;
  }
  try {
    if (
      !doc.isUntitled &&
      (vscode.workspace.fs.isWritableFileSystem(doc.uri.scheme) !== true ||
        (await vscode.workspace.fs.stat(doc.uri)).permissions === vscode.FilePermission.Readonly)
    ) {
      void vscode.window.showWarningMessage('DiaDraw: This diagram is read-only.');
      return;
    }
    const valid = () => !doc.isClosed && version === doc.version && current();
    if (!valid()) {
      return;
    }
    if (action === 'ask') {
      const answer = await vscode.window.showWarningMessage(
        `Clear all of ${vscode.workspace.asRelativePath(doc.uri)}?`,
        {
          modal: true,
          detail: 'This removes all views and unsaved changes. Undo restores the whole diagram.',
        },
        'Clear Canvas',
      );
      if (answer !== 'Clear Canvas' || !valid()) {
        return;
      }
    }
    const edit = new vscode.WorkspaceEdit();
    edit.replace(
      doc.uri,
      new vscode.Range(doc.positionAt(0), doc.positionAt(text.length)),
      EMPTY_DIAGRAM,
    );
    if (!(await vscode.workspace.applyEdit(edit))) {
      throw new Error('VS Code could not clear the diagram.');
    }
  } catch (error) {
    void vscode.window.showErrorMessage('DiaDraw: ' + String(error));
  }
}
