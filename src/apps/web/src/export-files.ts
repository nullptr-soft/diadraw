/**
 * Names and saves what Export writes. The dialog asks for the name in every app. The desktop app
 * then asks where, in the system's dialog; a browser puts the files where its downloads go.
 */
import {
  ask,
  baseName,
  download,
  fileIn,
  isTauri,
  pickFolder,
  pickSavePath,
  writeBlob,
} from './files';

/** A file to save. */
export interface ExportedFile {
  readonly name: string;
  readonly blob: Blob;
}

/** Each format's name in the save dialog, by the extension of its files. */
const formats: Readonly<Record<string, string>> = {
  svg: 'SVG',
  png: 'PNG',
  pdf: 'PDF',
  drawio: 'draw.io',
  bpmn: 'BPMN',
};

/** A name every system accepts for a file: a separator would make it a path. */
const safeName = (name: string): string =>
  name
    // biome-ignore lint/suspicious/noControlCharactersInRegex: Windows refuses them in a name.
    .replace(/[\\/:*?"<>|\u0000-\u001f]/g, '_')
    .trim()
    .replace(/[. ]+$/, '') || 'diagram';

/** The name typed in the dialog without the extension, which the format gives. */
export function exportBaseName(typed: string): string {
  const extension = new RegExp(`\\.(${Object.keys(formats).join('|')})$`, 'i');
  return safeName(typed.trim().replace(extension, ''));
}

/**
 * The files an export writes: one named `base`, or, for several views in a format that holds one,
 * a file per view named `base` and the view.
 */
export function exportNames(base: string, views: readonly string[], format: string): string[] {
  if (views.length === 1 || (format !== 'svg' && format !== 'png')) {
    return [`${base}.${format}`];
  }
  // Two views whose names differ only in case are one file on macOS and Windows.
  const used = new Set<string>();
  return views.map((view) => {
    const stem = `${base}-${safeName(view)}`;
    let name = stem;
    for (let i = 2; used.has(name.toLowerCase()); i++) {
      name = `${stem}-${i}`;
    }
    used.add(name.toLowerCase());
    return `${name}.${format}`;
  });
}

/**
 * Saves the files of an export. In the desktop app it asks where: a file for one, a folder for
 * several. Resolves to what was written there, or to undefined when the user cancels and in a
 * browser, which shows its own downloads.
 */
export async function saveExport(
  files: readonly ExportedFile[],
  format: string,
): Promise<string | undefined> {
  if (!isTauri()) {
    for (const { blob, name } of files) {
      download(blob, name);
    }
    return undefined;
  }
  const [first] = files;
  if (files.length === 1 && first) {
    const path = await pickSavePath(first.name, formats[format] ?? format, format);
    if (path === undefined) {
      return undefined;
    }
    await writeBlob(path, first.blob);
    return baseName(path);
  }
  const folder = await pickFolder('Export diagrams to a folder');
  if (folder === undefined) {
    return undefined;
  }
  const targets: { file: ExportedFile; path: string; exists: boolean }[] = [];
  for (const file of files) {
    targets.push({ file, ...(await fileIn(folder, file.name)) });
  }
  // The folder dialog does not know the names, so it cannot ask this as the save dialog does.
  const existing = targets.filter((t) => t.exists).map((t) => t.file.name);
  if (existing.length > 0 && !(await ask(`Replace ${existing.join(', ')}?`))) {
    return undefined;
  }
  for (const { file, path } of targets) {
    await writeBlob(path, file.blob);
  }
  return `${files.length} files`;
}
