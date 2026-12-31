import { posix } from 'node:path';
import type { DiaDraw, ImportReport } from '@diadraw/wasm';
import * as vscode from 'vscode';
import { importFormats, importIssues, convertDiagram, isImportFormat } from './import-plan';

const preference = 'diadraw.import.keepDrawio';

/**
 * Imports diagrams from other tools, and lists what could not be carried over in the Problems
 * panel.
 */
export class DiagramImports {
  private readonly diagnostics = vscode.languages.createDiagnosticCollection('diadraw-import');

  constructor(
    private readonly context: vscode.ExtensionContext,
    private readonly load: () => Promise<DiaDraw>,
    private readonly preview: (doc: vscode.TextDocument, dd: DiaDraw) => void,
  ) {
    context.subscriptions.push(
      this.diagnostics,
      vscode.commands.registerCommand('diadraw.dismissImports', () => {
        this.diagnostics.clear();
        this.updateContext();
      }),
      vscode.workspace.onDidChangeTextDocument((event) => {
        if (event.contentChanges.length && this.diagnostics.has(event.document.uri)) {
          this.diagnostics.delete(event.document.uri);
          this.updateContext();
        }
      }),
    );
  }

  /** Whether an import keeps draw.io's styles and layers as properties, as last chosen. */
  get keep() {
    return this.context.globalState.get<boolean>(preference, true);
  }

  /** Without an active preview the Command Palette can still import the first diagram. */
  async pick() {
    const choice = await vscode.window.showQuickPick(
      Object.entries(importFormats).map(([label, extensions]) => ({
        label,
        description: extensions.join(', '),
      })),
      { title: 'Import Diagram', matchOnDescription: true },
    );
    if (!choice) {
      return;
    }
    let keep = this.keep;
    if (choice.label === 'draw.io') {
      const options = [
        { label: 'Keep draw.io properties', keep: true },
        { label: 'Leave out draw.io properties', keep: false },
      ];
      const picked = await vscode.window.showQuickPick(keep ? options : options.reverse(), {
        title: 'Import draw.io styles and layers as properties',
      });
      if (!picked) {
        return;
      }
      keep = picked.keep;
    }
    await this.chooseFile(choice.label, keep);
  }

  /**
   * Asks for a file of this format, converts it, and opens the result as a new document in `column`
   * with its preview. Remembers `keep` for the next draw.io import.
   */
  async chooseFile(format: unknown, keep: unknown, column?: vscode.ViewColumn) {
    if (!isImportFormat(format) || typeof keep !== 'boolean') {
      return;
    }
    try {
      if (format === 'draw.io' && keep !== this.keep) {
        await this.context.globalState.update(preference, keep);
      }
      const [uri] =
        (await vscode.window.showOpenDialog({
          title: 'Import ' + format + ' diagram',
          openLabel: 'Import',
          canSelectMany: false,
          filters: { [format]: importFormats[format].map((ext) => ext.slice(1)) },
        })) ?? [];
      if (!uri) {
        return;
      }
      const name = posix.basename(uri.path);
      // Prefer the visible source when a text file has unsaved edits. Keep images binary.
      const open = vscode.workspace.textDocuments.find(
        (doc) => doc.uri.toString() === uri.toString() && doc.isDirty,
      );
      const [dd, bytes] = await Promise.all([
        this.load(),
        open && !/\.png$/i.test(name)
          ? new TextEncoder().encode(open.getText())
          : vscode.workspace.fs.readFile(uri),
      ]);
      const { source, report } = convertDiagram(dd, bytes, name, keep);
      const doc = await vscode.workspace.openTextDocument({ language: 'diadraw', content: source });
      await vscode.window.showTextDocument(doc, {
        preview: false,
        viewColumn: column ?? vscode.ViewColumn.Active,
      });
      this.preview(doc, dd);
      this.publish(uri, name, report);
    } catch (error) {
      void vscode.window.showErrorMessage(
        'DiaDraw: ' + (error instanceof Error ? error.message : String(error)),
      );
    }
  }

  /** Tells VS Code whether there are import notes, which its menus use to offer Dismiss. */
  private updateContext() {
    void vscode.commands.executeCommand(
      'setContext',
      'diadraw.hasImportReports',
      !this.diagnostics[Symbol.iterator]().next().done,
    );
  }

  /** Lists the notes of an import on the imported file, and offers to show them. */
  private publish(uri: vscode.Uri, name: string, report: ImportReport) {
    const diagnostics = importIssues(report).map(({ row, message, warning }) => {
      const issue = new vscode.Diagnostic(
        new vscode.Range(row, 0, row, 0),
        message,
        warning ? vscode.DiagnosticSeverity.Warning : vscode.DiagnosticSeverity.Information,
      );
      issue.source = 'DiaDraw import';
      return issue;
    });
    this.diagnostics.set(uri, diagnostics.length ? diagnostics : undefined);
    this.updateContext();
    if (!diagnostics.length) {
      return;
    }
    const count = report.dropped.length;
    const summary = count
      ? `${count} item${count === 1 ? '' : 's'} not carried over`
      : 'Import notes available';
    const notify = count ? vscode.window.showWarningMessage : vscode.window.showInformationMessage;
    void notify(`Imported ${name}. ${summary}.`, 'Show Problems', 'Dismiss').then((action) => {
      if (action === 'Show Problems') {
        void vscode.commands.executeCommand('workbench.actions.view.problems');
      }
      if (action === 'Dismiss' && this.diagnostics.get(uri)?.[0] === diagnostics[0]) {
        this.diagnostics.delete(uri);
        this.updateContext();
      }
    });
  }
}
