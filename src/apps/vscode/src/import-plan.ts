import type { DiaDraw, ImportReport } from '@diadraw/wasm';
import { formats as importFormats } from '@diadraw/web/import-formats';

export { importFormats };

/** A file format that can be imported. */
export type ImportFormat = keyof typeof importFormats;

/** Whether a value from the webview names an import format. */
export function isImportFormat(value: unknown): value is ImportFormat {
  return typeof value === 'string' && Object.hasOwn(importFormats, value);
}

/** Keep embedded draw.io images byte-for-byte intact. */
export function convertDiagram(dd: DiaDraw, bytes: Uint8Array, name: string, keep: boolean) {
  const input = /\.(png|svg)$/i.test(name) ? bytes : new TextDecoder().decode(bytes);
  return dd.importDiagram(input, name, { drawioProperties: keep ? 'keep' : 'drop' });
}

/** The importer numbers lines from one in the original document. */
export function importIssues(report: ImportReport) {
  return [
    ...report.dropped.map(({ line, message }) => ({
      row: Math.max(0, (line ?? 1) - 1),
      message,
      warning: true,
    })),
    ...report.notes.map((message) => ({ row: 0, message, warning: false })),
  ];
}
