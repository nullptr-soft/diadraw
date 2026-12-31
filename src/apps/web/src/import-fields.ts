import type { LibraryInfo, Model, Operation } from '@diadraw/wasm';

// What a document's `import` lines bring in (`import "uml"`, `import "people.draw"`) as the
// diagram's properties show it, and the operations that write it back. The core says what an alias,
// a range and a path can be, so nothing here checks them.

/** An imported library or file as the panel edits it. */
export interface ImportFields {
  /** What an edit names it by: a library's alias, or a file's path as the text writes it. */
  readonly id: string;
  /** Whether it is a file: that has a path alone. */
  readonly file: boolean;
  /** The library's name, or the file's path. */
  readonly name: string;
  /** The name the document writes before the library's own (`uml` in `uml:class`). */
  readonly alias: string;
  /** The versions of the library that will do, as a semver range; empty for any. */
  readonly version: string;
  /** Whether it comes with DiaDraw, and so in one version. */
  readonly builtin: boolean;
  /** Whether a library by that name is here to draw with. */
  readonly found: boolean;
  /** The file that imports it, when another `import` brought it: it is changed there. */
  readonly declaredIn: string;
}

/** An edit of the imports: one is added, one goes, or a library's alias or versions change. */
export type ImportEdit =
  | { readonly type: 'add'; readonly name: string }
  | { readonly type: 'remove'; readonly id: string; readonly file: boolean }
  | { readonly type: 'alias' | 'version'; readonly id: string; readonly value: string };

/** What a document imports, as fields: its libraries, then its files, each in its order. */
export function importFields(model: Model, libraries: readonly LibraryInfo[]): ImportFields[] {
  const known = new Map(libraries.map((l) => [l.name, l]));
  return [
    ...(model.libraries ?? []).map((use) => ({
      id: use.alias,
      file: false,
      name: use.name,
      alias: use.alias,
      version: use.range === '*' ? '' : use.range,
      builtin: known.get(use.name)?.builtin ?? false,
      found: known.has(use.name),
      declaredIn: use.importedFrom ?? '',
    })),
    ...(model.imports ?? []).map((path) => ({
      id: path,
      file: true,
      name: path,
      alias: '',
      version: '',
      builtin: false,
      found: true,
      declaredIn: '',
    })),
  ];
}

/** The libraries a document can import that it does not import itself yet, by name. */
export function importChoices(model: Model, libraries: readonly LibraryInfo[]): string[] {
  const used = new Set(
    (model.libraries ?? []).filter((use) => !use.importedFrom).map((use) => use.name),
  );
  return libraries.map((l) => l.name).filter((name) => !used.has(name));
}

/** Whether what a person typed names a file, as the text's `import` tells the two apart. */
export const namesFile = (name: string): boolean => /\.draw$/i.test(name);

/**
 * What a person typed for an import, read as the core reads the text's: a file's path, or a
 * library's name with its versions after the last `@` (`@acme/shapes@^1`), if it says any.
 */
export function parseImport(typed: string): { readonly name: string; readonly range: string } {
  const text = typed.trim();
  const at = namesFile(text) ? -1 : text.lastIndexOf('@');
  return at > 0
    ? { name: text.slice(0, at).trim(), range: text.slice(at + 1).trim() || '*' }
    : { name: text, range: '' };
}

/** The operation that imports a library, as `uml` or `team-shapes@^2`. */
function libraryOperation(
  typed: string,
  libraries: readonly LibraryInfo[],
  newAlias: (name: string) => string,
): Operation {
  const { name, range } = parseImport(typed);
  // Without versions, one that does not come with DiaDraw takes those that work as this one does.
  const info = libraries.find((l) => l.name === name);
  const major = info && !info.builtin ? `^${info.version.split('.')[0]}` : '*';
  return { type: 'useLibrary', use: { name, range: range || major, alias: newAlias(name) } };
}

/**
 * The operation that makes an edit of the imports, or undefined for an empty name. `newAlias` gives
 * a library the alias it has when the person says none.
 */
export function importOperation(
  edit: ImportEdit,
  libraries: readonly LibraryInfo[],
  newAlias: (name: string) => string,
): Operation | undefined {
  switch (edit.type) {
    case 'add': {
      const name = edit.name.trim();
      if (!name) {
        return undefined;
      }
      return namesFile(name)
        ? { type: 'addImport', path: name }
        : libraryOperation(name, libraries, newAlias);
    }
    case 'remove':
      return edit.file
        ? { type: 'removeImport', path: edit.id }
        : { type: 'unuseLibrary', alias: edit.id };
    case 'alias':
      return { type: 'renameLibrary', alias: edit.id, to: edit.value };
    case 'version':
      return { type: 'setLibraryRange', alias: edit.id, range: edit.value || '*' };
  }
}
