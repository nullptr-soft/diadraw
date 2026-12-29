import type { DiaDraw } from '@diadraw/wasm';
import { changeBetween, DEFAULT_WRAP, WRAP_CHOICES } from '@diadraw/web/format-settings';
import * as vscode from 'vscode';
import type { Middleware } from 'vscode-languageclient/node';

/** Keep the language client's single Format Document provider and its default behavior. */
export function formatting(load: () => Promise<DiaDraw>): Middleware {
  return {
    async provideDocumentFormattingEdits(doc, options, token, next) {
      const config = vscode.workspace.getConfiguration('diadraw.format', doc);
      const key = config.get('wrapProperties');
      const choice = WRAP_CHOICES.find((entry) => entry.key === key) ?? DEFAULT_WRAP;
      const group = config.get('groupStatements') === true;
      if (choice === DEFAULT_WRAP && !group) {
        return next(doc, options, token);
      }
      const version = doc.version;
      const dd = await load();
      if (token.isCancellationRequested || doc.isClosed || doc.version !== version) {
        return [];
      }
      const text = doc.getText();
      const formatted = dd.formatSource(text, {
        indentSize: Math.min(8, Math.max(1, options.tabSize)),
        wrap: choice.wrap,
        maxWidth: choice.maxWidth,
        group,
      });
      const edit = changeBetween(text, formatted);
      if (!edit) {
        return [];
      }
      const range = new vscode.Range(doc.positionAt(edit.from), doc.positionAt(edit.to));
      return [vscode.TextEdit.replace(range, edit.insert)];
    },
  };
}
