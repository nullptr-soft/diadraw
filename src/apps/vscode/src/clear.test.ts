import type { TextDocument } from 'vscode';
import { beforeEach, expect, it, vi } from 'vitest';
import { clearDiagram } from './clear';
import { EMPTY_DIAGRAM } from '@diadraw/web/clear-canvas';

const api = vi.hoisted(() => ({
  ask: vi.fn(),
  apply: vi.fn(),
  replace: vi.fn(),
  error: vi.fn(),
  writable: vi.fn(),
  stat: vi.fn(),
}));
vi.mock('vscode', () => ({
  workspace: {
    applyEdit: api.apply,
    asRelativePath: () => 'shop.draw',
    fs: { isWritableFileSystem: api.writable, stat: api.stat },
  },
  window: { showWarningMessage: api.ask, showErrorMessage: api.error },
  FilePermission: { Readonly: 1 },
  WorkspaceEdit: class {
    replace = api.replace;
  },
  Range: class {
    constructor(
      readonly start: number,
      readonly end: number,
    ) {}
  },
}));

const text = '// 🛒\nmodel { a = process }\nview one { include * }\nview two { include * }\n';
function document(overrides = {}) {
  return {
    version: 2,
    languageId: 'diadraw',
    uri: { scheme: 'mem' },
    getText: () => text,
    positionAt: (i: number) => i,
    ...overrides,
  } as unknown as TextDocument;
}
beforeEach(() => {
  vi.resetAllMocks();
  api.apply.mockResolvedValue(true);
  api.writable.mockReturnValue(true);
  api.stat.mockResolvedValue({});
});

it('clears a saved document with one native edit on the original URI', async () => {
  const doc = document();
  await clearDiagram(doc, () => true);
  expect(api.ask).not.toHaveBeenCalled();
  expect(api.replace).toHaveBeenCalledWith(doc.uri, { start: 0, end: text.length }, EMPTY_DIAGRAM);
  expect(api.apply).toHaveBeenCalledTimes(1);
});

it('leaves empty and read-only diagrams alone', async () => {
  await clearDiagram(document({ getText: () => 'model {\r\n}\r\n', isDirty: true }), () => true);
  expect(api.ask).not.toHaveBeenCalled();
  api.writable.mockReturnValueOnce(false);
  await clearDiagram(document(), () => true);
  api.stat.mockResolvedValue({ permissions: 1 });
  await clearDiagram(document(), () => true);
  expect(api.ask).toHaveBeenCalledTimes(2);
  expect(api.apply).not.toHaveBeenCalled();
});

it('respects dismissal, focus changes and source edits during confirmation', async () => {
  const doc = document({ isDirty: true });
  await clearDiagram(doc, () => true);
  api.ask.mockResolvedValue('Clear Canvas');
  await clearDiagram(doc, vi.fn().mockReturnValueOnce(true).mockReturnValue(false));
  api.ask.mockImplementationOnce(() => {
    Object.assign(doc, { version: 3 });
    return 'Clear Canvas';
  });
  await clearDiagram(doc, () => true);
  expect(api.apply).not.toHaveBeenCalled();
  await clearDiagram(document({ isUntitled: true }), () => true);
  expect(api.ask).toHaveBeenCalledTimes(4);
  expect(api.apply).toHaveBeenCalledTimes(1);
});
