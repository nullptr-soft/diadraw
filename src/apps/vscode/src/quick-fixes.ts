import type { DiaDraw } from '@diadraw/wasm';
import { fixes } from '@diadraw/web/selection-edits';
import * as vscode from 'vscode';

/** Offers the names that a misspelt word in a DiaDraw problem may stand for, as quick fixes. */
export function quickFixes(load: () => Promise<DiaDraw>): vscode.CodeActionProvider {
  return {
    async provideCodeActions(doc, range, context, token) {
      const kind = vscode.CodeActionKind.QuickFix;
      if (token.isCancellationRequested || (context.only && !context.only.contains(kind))) {
        return [];
      }
      const diagnostic = context.diagnostics.find(
        (item) => item.source === 'diadraw' && item.range.contains(range.start),
      );
      if (!diagnostic) {
        return [];
      }
      const version = doc.version;
      const dd = await load();
      if (token.isCancellationRequested || doc.isClosed || doc.version !== version) {
        return [];
      }
      // A server diagnostic can outlive an edit. Require the current parse to agree
      // before offering an edit and take every candidate from the current model.
      const text = doc.getText();
      const session = dd.createSession(
        text,
        doc.uri.scheme === 'file' ? { path: doc.uri.fsPath } : {},
      );
      try {
        const { model, diagnostics } = session.state();
        const from = doc.offsetAt(diagnostic.range.start);
        const to = doc.offsetAt(diagnostic.range.end);
        const current = diagnostics.filter(
          (d) => d.from === from && d.to === to && d.message === diagnostic.message,
        );
        const fix = fixes(text, doc.offsetAt(range.start), current, Object.keys(model.elements));
        if (!fix) {
          return [];
        }
        const target = new vscode.Range(doc.positionAt(fix.from), doc.positionAt(fix.to));
        return fix.choices.map(({ name }) => {
          const action = new vscode.CodeAction(`Replace “${fix.word}” with “${name}”`, kind);
          action.diagnostics = [diagnostic];
          action.edit = new vscode.WorkspaceEdit();
          action.edit.replace(doc.uri, target, name);
          return action;
        });
      } finally {
        session.dispose();
      }
    },
  };
}
