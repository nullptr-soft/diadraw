import { posix } from 'node:path';
import { afterEach, expect, it, vi } from 'vitest';
import type { Uri } from 'vscode';
import { saveFiles } from './save';

const api = vi.hoisted(() => ({
  showSaveDialog: vi.fn(),
  showOpenDialog: vi.fn(),
  showWarningMessage: vi.fn(),
  stat: vi.fn(),
  writeFile: vi.fn(),
}));

vi.mock('vscode', () => ({
  Uri: { joinPath: posix.join },
  window: api,
  workspace: { fs: api },
  FileType: { File: 1 },
  FileSystemError: class extends Error {},
}));

afterEach(() => vi.resetAllMocks());

const source = '/work/site.draw' as unknown as Uri;
const names = ['site-one.png', 'site-two.png'];
const files = [Buffer.from('one'), Buffer.from('two')];

it('does not write on save cancellation or overwrite the source', async () => {
  const save = () => saveFiles(source, 'svg', ['site-one.svg'], [files[0]!]);
  expect(await save()).toBe(false);
  expect(api.showSaveDialog).toHaveBeenCalledWith({
    defaultUri: '/work/site-one.svg',
    filters: { SVG: ['svg'] },
  });
  api.showSaveDialog.mockResolvedValue(source);
  await expect(save()).rejects.toThrow('source diagram');
  expect(api.writeFile).not.toHaveBeenCalled();
});

it('cancels the whole batch before writing if replacement is declined', async () => {
  api.showOpenDialog.mockResolvedValue(['/out']);
  api.stat.mockResolvedValue({ type: 1 });
  expect(await saveFiles(source, 'png', names, files)).toBe(false);
  expect(api.showWarningMessage).toHaveBeenCalledWith(
    'Replace existing exports?',
    { modal: true, detail: names.join('\n') },
    'Replace',
  );
  expect(api.writeFile).not.toHaveBeenCalled();
});

it('keeps pages in order after the user confirms replacement', async () => {
  api.showOpenDialog.mockResolvedValue(['/out']);
  api.stat.mockResolvedValue({ type: 1 });
  api.showWarningMessage.mockResolvedValue('Replace');
  expect(await saveFiles(source, 'png', names, files)).toBe(true);
  expect(api.writeFile.mock.calls).toEqual(names.map((name, i) => ['/out/' + name, files[i]]));
});

it('refuses to write a batch over a directory or a symbolic link', async () => {
  api.showOpenDialog.mockResolvedValue(['/out']);
  api.stat.mockResolvedValueOnce({ type: 1 }).mockResolvedValueOnce({ type: 65 });
  await expect(saveFiles(source, 'png', names, files)).rejects.toThrow(
    'Cannot replace site-two.png',
  );
  expect(api.writeFile).not.toHaveBeenCalled();
});
