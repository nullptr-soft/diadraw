import { readFileSync } from 'node:fs';
import { loadDiaDraw } from '@diadraw/wasm';
import { WRAP_CHOICES } from '@diadraw/web/format-settings';
import { expect, it, vi } from 'vitest';
import { formatting } from './formatting';

const prefs = vi.hoisted(() => new Map<string, unknown>());
vi.mock('vscode', () => ({
  workspace: { getConfiguration: () => prefs },
  Range: class {
    constructor(
      readonly from: number,
      readonly to: number,
    ) {}
  },
  TextEdit: { replace: (range: object, insert: string) => ({ ...range, insert }) },
}));

const original =
  '// 📦\r\nmodel {\r\n  a -> b\r\n  a = process "Shop" tag "blue" prop "location" "Somewhere"\r\n  b = process\r\n}\r\n';
const doc = () => ({ version: 1, getText: () => original, positionAt: (offset: number) => offset });
const format = formatting(loadDiaDraw).provideDocumentFormattingEdits!;
const next = vi.fn();
function edits(document = doc(), cancel = false) {
  return format(
    document as unknown as Parameters<typeof format>[0],
    { tabSize: 4, insertSpaces: true },
    { isCancellationRequested: cancel, onCancellationRequested: vi.fn() },
    next,
  );
}

it('exposes all web wrap choices and keeps default formatting on the language server', async () => {
  const manifest = JSON.parse(readFileSync(new URL('../package.json', import.meta.url), 'utf8'));
  const props = manifest.contributes.configuration.properties;
  expect(props['diadraw.format.wrapProperties'].enum).toEqual(WRAP_CHOICES.map((item) => item.key));
  expect(props['diadraw.format.groupStatements'].default).toBe(false);
  prefs.clear();
  await edits();
  expect(next).toHaveBeenCalledOnce();
});

it('matches web formatting with grouping, editor tab size, Unicode and CRLF', async () => {
  const dd = await loadDiaDraw();
  for (const choice of WRAP_CHOICES) {
    prefs.set('groupStatements', true);
    prefs.set('wrapProperties', choice.key);
    const [edit] = (await edits()) as unknown as { from: number; to: number; insert: string }[];
    const result = original.slice(0, edit!.from) + edit!.insert + original.slice(edit!.to);
    expect(result).toBe(
      dd.formatSource(original, {
        indentSize: 4,
        wrap: choice.wrap,
        maxWidth: choice.maxWidth,
        group: true,
      }),
    );
    expect(result).toContain('    a = process');
    expect(result.indexOf('a -> b')).toBeGreaterThan(result.indexOf('b = process'));
    expect(await edits({ ...doc(), getText: () => result })).toEqual([]);
  }
});

it('never returns a replacement for a canceled or changed document', async () => {
  prefs.set('wrapProperties', 'always');
  expect(await edits(doc(), true)).toEqual([]);
  const draft = doc();
  const result = edits(draft);
  draft.version++;
  expect(await result).toEqual([]);
});
