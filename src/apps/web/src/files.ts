/**
 * Opening and saving files on three platforms: the Tauri desktop app (native dialogs, file
 * watching), browsers with the File System Access API, and everything else (file input and
 * download).
 */

import type { ImportSource } from './imports';

/** A file that can be saved back in place. */
export interface FileHandle {
  readonly name: string;
  /** In the desktop app, the file's path on disk. */
  readonly path?: string;
  /** Where the files its `import` lines name are read from; none where nothing beside it can be. */
  readonly imports?: ImportSource;
  save(text: string): Promise<void>;

  /** Calls `onChange` with the new text when the file changes on disk; returns a stop function. */
  watch?(onChange: (text: string) => void): Promise<() => void>;
}

/** A file that the person opened. */
export interface OpenedFile {
  readonly name: string;
  readonly text: string;
  /** The raw bytes, for binary formats such as draw.io PNGs. */
  readonly bytes: Uint8Array;
  /** Present when the file can be saved back in place. */
  readonly handle?: FileHandle;
}

/** Whether the page runs in the desktop app. */
export const isTauri = (): boolean =>
  typeof window !== 'undefined' && '__TAURI_INTERNALS__' in window;

/** A file handle of the File System Access API, which is not in TypeScript's DOM types yet. */
interface FsFileHandle {
  readonly name: string;
  getFile(): Promise<File>;

  createWritable(): Promise<{
    write(data: string): Promise<void>;

    close(): Promise<void>;
  }>;
}
/** The pickers of the File System Access API, which not every browser has. */
interface FsWindow {
  showOpenFilePicker?(options: unknown): Promise<FsFileHandle[]>;

  showSaveFilePicker?(options: unknown): Promise<FsFileHandle>;
}

/** The window, with those pickers. */
const fsWindow = (): FsWindow => window as unknown as FsWindow;

/** The last part of a path, on any platform. */
export const baseName = (path: string): string => path.split(/[\\/]/).pop() ?? path;

/** A handle for a file that the browser's picker gave. */
function browserHandle(h: FsFileHandle): FileHandle {
  return {
    name: h.name,
    async save(text) {
      const w = await h.createWritable();
      await w.write(text);
      await w.close();
    },
  };
}

/** A handle for a file on disk in the desktop app. It can also be watched, and its imports read. */
async function tauriHandle(path: string): Promise<FileHandle> {
  const fs = await import('@tauri-apps/plugin-fs');
  return {
    name: baseName(path),
    path,
    // Imports are read from its folder on disk, as the native apps read them.
    imports: { path: path.replace(/\\/g, '/'), read: (file) => fs.readTextFile(file) },
    save: (text) => fs.writeTextFile(path, text),
    async watch(onChange) {
      const stop = await fs.watch(path, async () => onChange(await fs.readTextFile(path)), {
        delayMs: 200,
      });
      return stop;
    },
  };
}

/**
 * In the desktop app, lets the page read, write and watch the file at `path` again (a recent
 * file, or the one the working copy came from: the permission does not outlast the app).
 * Rejects when there is no such file.
 */
export async function allowPath(path: string): Promise<void> {
  const { invoke } = await import('@tauri-apps/api/core');
  await invoke('allow_path', { path });
}

/** In the desktop app, the save-in-place handle of the file at `path`. */
export const pathHandle = (path: string): Promise<FileHandle> => tauriHandle(path);

/** In the desktop app, reads the file at `path`, to be saved back in place and watched. */
export async function openPath(path: string): Promise<OpenedFile> {
  const fs = await import('@tauri-apps/plugin-fs');
  const bytes = await fs.readFile(path);
  return {
    name: baseName(path),
    text: new TextDecoder().decode(bytes),
    bytes,
    handle: await tauriHandle(path),
  };
}

/**
 * In the desktop app, the files the system asked it to open (a double-click, `open -a`, the
 * command line) that have not been taken yet, oldest first. Each is handed over once.
 */
export async function takeOpenedFiles(): Promise<string[]> {
  const { invoke } = await import('@tauri-apps/api/core');
  return invoke<string[]>('opened_files');
}

/**
 * Answers to the questions `ask` puts, for the test build's scripts (script-shell.ts), which give
 * every confirmation: the desktop app's dialog is the system's, which a script cannot answer.
 */
export const answers: { ask?: (message: string) => Promise<boolean> } = {};

/**
 * Asks a yes-or-no question and resolves to the answer. In the desktop app `window.confirm` is
 * the dialog plugin's, which returns a promise (always truthy) instead of the answer, so this
 * asks through the plugin and waits.
 */
export async function ask(message: string): Promise<boolean> {
  if (answers.ask) {
    return answers.ask(message);
  }
  if (!isTauri()) {
    return confirm(message);
  }
  const dialog = await import('@tauri-apps/plugin-dialog');
  return dialog.ask(message, { title: 'DiaDraw', kind: 'warning' });
}

/** In the desktop app, opens a new window: with the file at `path`, else an empty diagram. */
export async function openWindow(path?: string): Promise<void> {
  const { invoke } = await import('@tauri-apps/api/core');
  await invoke('open_window', { path: path ?? null });
}

/** In the desktop app, the label of this window: `main` for the first one. */
export async function windowLabel(): Promise<string> {
  const { getCurrentWindow } = await import('@tauri-apps/api/window');
  return getCurrentWindow().label;
}

/** In the desktop app, names this window. */
export async function setWindowTitle(title: string): Promise<void> {
  const { getCurrentWindow } = await import('@tauri-apps/api/window');
  await getCurrentWindow().setTitle(title);
}

/**
 * In the desktop app, asks `allow` before this window closes; it stays open on false. The window
 * waits for the answer, so `allow` may ask the user.
 */
export async function onWindowClose(allow: () => Promise<boolean>): Promise<void> {
  const { getCurrentWindow } = await import('@tauri-apps/api/window');
  const window = getCurrentWindow();
  await window.onCloseRequested(async (event) => {
    // The close goes ahead unless it is prevented before this handler first awaits, so prevent
    // it and close the window ourselves once the answer is yes.
    event.preventDefault();
    if (await allow()) {
      await window.destroy();
    }
  });
}

/** In the desktop app, asks for a file to open and returns its path, or undefined. */
export async function pickPath(extensions: readonly string[]): Promise<string | undefined> {
  const { open } = await import('@tauri-apps/plugin-dialog');
  const path = await open({
    multiple: false,
    filters: [{ name: 'Diagrams', extensions: extensions.map((e) => e.replace(/^\./, '')) }],
  });
  return typeof path === 'string' ? path : undefined;
}

/** In the desktop app, calls `onOpen` whenever the system asks it to open a file. */
export async function onFileOpened(onOpen: () => void): Promise<void> {
  const { listen } = await import('@tauri-apps/api/event');
  await listen('open-file', () => onOpen());
}

/**
 * Lets the person pick a file with one of these extensions, and reads it. Undefined when they
 * cancel. In the desktop app, a file that can't be read rejects. A browser without the file picker
 * API uses a file input instead: cancelling that never settles the promise, and the file has no
 * handle to save it with.
 */
export async function openFile(extensions: readonly string[]): Promise<OpenedFile | undefined> {
  if (isTauri()) {
    const path = await pickPath(extensions);
    return path === undefined ? undefined : openPath(path);
  }
  const picker = fsWindow().showOpenFilePicker;
  if (picker) {
    try {
      const [h] = await picker({
        types: [{ description: 'Diagrams', accept: { 'text/plain': [...extensions] } }],
      });
      if (!h) {
        return undefined;
      }
      const file = await h.getFile();
      const bytes = new Uint8Array(await file.arrayBuffer());
      return {
        name: h.name,
        text: new TextDecoder().decode(bytes),
        bytes,
        handle: browserHandle(h),
      };
    } catch {
      return undefined; // cancelled
    }
  }
  return new Promise((resolve) => {
    const input = Object.assign(document.createElement('input'), {
      type: 'file',
      accept: extensions.join(','),
    });
    input.onchange = async () => {
      const file = input.files?.[0];
      if (!file) {
        return resolve(undefined);
      }
      const bytes = new Uint8Array(await file.arrayBuffer());
      resolve({ name: file.name, text: new TextDecoder().decode(bytes), bytes });
    };
    input.click();
  });
}

/** Whether saving can ask where. If not, it downloads the file. */
export const isPickerAvailable = () => isTauri() || !!fsWindow().showSaveFilePicker;

/** Asks where to save; resolves to a handle for later saves, or undefined if cancelled. */
export async function saveFileAs(
  text: string,
  suggestedName: string,
): Promise<FileHandle | undefined> {
  if (isTauri()) {
    const path = await pickSavePath(suggestedName, 'DiaDraw', 'draw');
    if (!path) {
      return undefined;
    }
    const handle = await tauriHandle(path);
    await handle.save(text);
    return handle;
  }
  const picker = fsWindow().showSaveFilePicker;
  if (picker) {
    try {
      const handle = browserHandle(
        await picker({
          suggestedName,
          types: [{ description: 'DiaDraw', accept: { 'text/plain': ['.draw'] } }],
        }),
      );
      await handle.save(text);
      return handle;
    } catch {
      return undefined;
    }
  }
  download(new Blob([text], { type: 'text/plain' }), suggestedName);
  return undefined;
}

/** In the desktop app, asks where to save a file and returns its path, or undefined. */
export async function pickSavePath(
  suggestedName: string,
  type: string,
  extension: string,
): Promise<string | undefined> {
  const { save } = await import('@tauri-apps/plugin-dialog');
  const path = await save({
    defaultPath: suggestedName,
    filters: [{ name: type, extensions: [extension] }],
  });
  return path ?? undefined;
}

/** In the desktop app, asks for a folder and returns its path, or undefined. */
export async function pickFolder(title: string): Promise<string | undefined> {
  const { open } = await import('@tauri-apps/plugin-dialog');
  const path = await open({ directory: true, title });
  return typeof path === 'string' ? path : undefined;
}

/** In the desktop app, the path of the file `name` in `folder`, and whether it is there. */
export async function fileIn(
  folder: string,
  name: string,
): Promise<{ path: string; exists: boolean }> {
  const { join } = await import('@tauri-apps/api/path');
  const { exists } = await import('@tauri-apps/plugin-fs');
  const path = await join(folder, name);
  return { path, exists: await exists(path) };
}

/** In the desktop app, writes a file at a path the user picked. */
export async function writeBlob(path: string, blob: Blob): Promise<void> {
  const { writeFile } = await import('@tauri-apps/plugin-fs');
  await writeFile(path, new Uint8Array(await blob.arrayBuffer()));
}

/** Read a public, CORS-enabled diagram without sharing the editor's session. */
export async function readDiagramUrl(url: URL): Promise<string> {
  const worker = new Worker(new URL('./open-url-worker.ts', import.meta.url), { type: 'module' });
  try {
    return await new Promise<string>((resolve, reject) => {
      worker.onerror = () => reject(new Error('Could not start the URL reader'));
      worker.onmessage = (e: MessageEvent<{ text: string } | { error: string }>) => {
        if ('error' in e.data) {
          reject(new Error(e.data.error));
        } else {
          resolve(e.data.text);
        }
      };
      worker.postMessage(url.href);
    });
  } finally {
    worker.terminate();
  }
}

/** Downloads a file through the browser. */
export function download(blob: Blob, name: string): void {
  const url = URL.createObjectURL(blob);
  const a = Object.assign(document.createElement('a'), { href: url, download: name });
  a.click();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}

/** Draws an SVG document of `width` × `height` units, `scale` pixels to a unit. */
export async function drawSvg(
  svg: string,
  width: number,
  height: number,
  scale: number,
): Promise<{ canvas: HTMLCanvasElement; ctx: CanvasRenderingContext2D }> {
  const url = URL.createObjectURL(new Blob([svg], { type: 'image/svg+xml' }));
  try {
    const img = new Image();
    img.src = url;
    await img.decode();
    const canvas = Object.assign(document.createElement('canvas'), {
      width: Math.max(1, width * scale),
      height: Math.max(1, height * scale),
    });
    const ctx = canvas.getContext('2d');
    if (!ctx) {
      throw new Error('the browser could not draw the picture');
    }
    ctx.drawImage(img, 0, 0, canvas.width, canvas.height);
    return { canvas, ctx };
  } finally {
    URL.revokeObjectURL(url);
  }
}

/** Rasterises an SVG string in the browser. */
export async function svgToPng(svg: string, scale = 2): Promise<Blob> {
  const width = Number(/<svg[^>]*\swidth="([\d.]+)"/.exec(svg)?.[1] ?? 800);
  const height = Number(/<svg[^>]*\sheight="([\d.]+)"/.exec(svg)?.[1] ?? 600);
  const { canvas } = await drawSvg(svg, width, height, scale);
  return new Promise<Blob>((resolve, reject) =>
    canvas.toBlob((b) => (b ? resolve(b) : reject(new Error('PNG export failed'))), 'image/png'),
  );
}
