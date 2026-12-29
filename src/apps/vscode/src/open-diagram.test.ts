import { beforeEach, expect, it, vi } from 'vitest';
import { openDiagram } from './open-diagram';

const api = vi.hoisted(() => ({
  pick: vi.fn(),
  browse: vi.fn(),
  find: vi.fn(),
  open: vi.fn(),
  show: vi.fn(),
  command: vi.fn(),
  warn: vi.fn(),
  error: vi.fn(),
  Uri: class {
    constructor(
      readonly path: string,
      readonly scheme = 'remote',
    ) {}
  },
}));
vi.mock('vscode', () => ({
  Uri: api.Uri,
  CancellationError: class extends Error {},
  ProgressLocation: { Notification: 15 },
  commands: { executeCommand: api.command },
  workspace: {
    workspaceFolders: [{}],
    findFiles: api.find,
    asRelativePath: (uri: { path: string }) => uri.path,
    openTextDocument: api.open,
  },
  window: {
    showQuickPick: api.pick,
    showOpenDialog: api.browse,
    showErrorMessage: api.error,
    showWarningMessage: api.warn,
    withProgress: (_: unknown, run: (progress: object, token: object) => unknown) => run({}, {}),
  },
}));
const doc = { languageId: 'diadraw', isDirty: true };
beforeEach(() => {
  vi.resetAllMocks();
  api.open.mockResolvedValue(doc);
});

it('keeps duplicate filenames distinct and passes the workspace URI through unchanged', async () => {
  const selected = new api.Uri('/b/shop.draw');
  api.find.mockResolvedValue([selected, new api.Uri('/a/shop.draw')]);
  api.pick.mockResolvedValueOnce({ id: 'workspace' }).mockImplementationOnce((items) => items[1]);
  await openDiagram(undefined, api.show);
  expect(
    api.pick.mock.calls[1]![0].map((item: { description: string }) => item.description),
  ).toEqual(['/a/shop.draw', '/b/shop.draw']);
  expect(api.open.mock.calls[0]![0]).toBe(selected);
  expect(api.show).toHaveBeenCalledWith(doc);
});

it('reuses open documents and accepts Explorer and file picker resources', async () => {
  const file = new api.Uri('/m/Store.draw', 'file');
  await openDiagram(file, api.show);
  expect(api.pick).not.toHaveBeenCalled();
  api.pick.mockResolvedValueOnce({ id: 'file' });
  api.browse.mockResolvedValueOnce([file]);
  await openDiagram(undefined, api.show);
  expect(api.show).toHaveBeenCalledTimes(2);
  expect(api.open).toHaveBeenCalledWith(file);
});

it('delegates URL input, respects cancellation and ignores other file types', async () => {
  api.pick.mockResolvedValueOnce({ id: 'url' }).mockResolvedValueOnce({ id: 'file' });
  await openDiagram(undefined, api.show);
  await openDiagram(undefined, api.show);
  await openDiagram(undefined, api.show);
  await openDiagram(new api.Uri('/foo.txt'), api.show);
  expect(api.command).toHaveBeenCalledWith('diadraw.openUrl');
  expect(api.open).not.toHaveBeenCalled();
  expect(api.show).not.toHaveBeenCalled();
});
