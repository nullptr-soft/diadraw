import { loadDiaDraw } from '@diadraw/wasm';
import { expect, it, vi } from 'vitest';
import type { CodeActionProvider } from 'vscode';
import { quickFixes } from './quick-fixes';

const api = vi.hoisted(() => ({ replace: vi.fn() }));
vi.mock('vscode', () => ({
  CodeActionKind: { QuickFix: 'quickfix' },
  CodeAction: class {
    constructor(
      readonly title: string,
      readonly kind: string,
    ) {}
  },
  Range: class {
    constructor(
      readonly start: number,
      readonly end: number,
    ) {}
  },
  WorkspaceEdit: class {
    replace = api.replace;
  },
}));

const text =
  '// 🛒 stok\r\nmodel {\r\n  a = process\r\n  stock = process\r\n  stop = process\r\n  a -> stok\r\n}\r\n';
const start = text.lastIndexOf('stok');
const doc = () => ({
  version: 1,
  uri: 'untitled:shop',
  getText: () => text,
  offsetAt: (i: number) => i,
  positionAt: (i: number) => i,
});
const range = { start, end: start + 4, contains: (i: number) => i >= start && i <= start + 4 };
const dd = await loadDiaDraw();
const issue = { range, source: 'diadraw', message: dd.parse(text).diagnostics[0]!.message };

function actions(document = doc(), diagnostic = issue, caret = start, canceled = false) {
  const args = [
    document,
    { start: caret },
    { diagnostics: [diagnostic] },
    { isCancellationRequested: canceled },
  ] as unknown as Parameters<CodeActionProvider['provideCodeActions']>;
  return quickFixes(loadDiaDraw).provideCodeActions(...args);
}

it('offers the web suggestions as individual edits only on the unresolved reference', async () => {
  api.replace.mockClear();
  const result = await actions();
  expect(result?.map((item) => item.title)).toEqual([
    'Replace “stok” with “stock”',
    'Replace “stok” with “stop”',
  ]);
  expect(api.replace.mock.calls).toEqual(
    ['stock', 'stop'].map((name) => ['untitled:shop', { start, end: start + 4 }, name]),
  );
});

it('ignores unrelated diagnostics, old ranges, cancellations and valid references', async () => {
  expect(await actions(doc(), { ...issue, source: 'other' })).toEqual([]);
  expect(await actions(doc(), { ...issue, message: 'old diagnostic' })).toEqual([]);
  expect(await actions(doc(), issue, text.indexOf('stok'))).toEqual([]);
  expect(await actions(doc(), issue, start, true)).toEqual([]);
  expect(await actions({ ...doc(), getText: () => text.replace('-> stok', '-> stop') })).toEqual(
    [],
  );
});

it('discards suggestions when a document changes during loading', async () => {
  const draft = doc();
  const pending = actions(draft);
  draft.version++;
  expect(await pending).toEqual([]);
});
