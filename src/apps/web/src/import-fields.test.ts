import type { LibraryInfo, Model } from '@diadraw/wasm';
import { describe, expect, it } from 'vitest';
import { importChoices, importFields, importOperation } from './import-fields';

const LIBRARIES: LibraryInfo[] = [
  { name: 'uml', version: '1.1.0', builtin: true },
  { name: 'er', version: '1.0.0', builtin: true },
  { name: '@acme/team', version: '2.3.1', builtin: false },
];
const MODEL = {
  elements: {},
  relationships: {},
  views: {},
  imports: ['people.draw'],
  libraries: [
    { name: 'uml', range: '*', alias: 'u' },
    { name: 'lost', range: '^1', alias: 'lost' },
    { name: 'er', range: '*', alias: 'er', importedFrom: '/w/people.draw' },
  ],
} as unknown as Model;

const add = (name: string) =>
  importOperation({ type: 'add', name }, LIBRARIES, (library) => `${library.at(-1)}2`);

describe('importFields', () => {
  it('lists the libraries, then the files', () => {
    const library = { file: false, version: '', declaredIn: '' };
    expect(importFields(MODEL, LIBRARIES)).toEqual([
      { ...library, id: 'u', name: 'uml', alias: 'u', builtin: true, found: true },
      {
        ...library,
        id: 'lost',
        name: 'lost',
        alias: 'lost',
        version: '^1',
        builtin: false,
        found: false,
      },
      {
        ...library,
        id: 'er',
        name: 'er',
        alias: 'er',
        builtin: true,
        found: true,
        declaredIn: '/w/people.draw',
      },
      {
        ...library,
        id: 'people.draw',
        file: true,
        name: 'people.draw',
        alias: '',
        builtin: false,
        found: true,
      },
    ]);
  });

  it('suggests the libraries that are not imported', () => {
    // `er` is imported by a file, and the document can import it too.
    expect(importChoices(MODEL, LIBRARIES)).toEqual(['er', '@acme/team']);
  });
});

describe('importOperation', () => {
  it('imports a library or a file, by what is typed', () => {
    const use = (name: string, range: string) => ({
      type: 'useLibrary',
      use: { name, range, alias: `${name.at(-1)}2` },
    });
    expect(add('uml')).toEqual(use('uml', '*'));
    expect(add('uml@')).toEqual(use('uml', '*'));
    expect(add('@acme/team')).toEqual(use('@acme/team', '^2'));
    expect(add('@acme/team@^1.2')).toEqual(use('@acme/team', '^1.2'));
    expect(add('unknown')).toEqual(use('unknown', '*'));
    expect(add('uml @ ^1')).toEqual(use('uml', '^1'));
    expect(add('a@b@^1')).toEqual(use('a@b', '^1'));
    expect(add(' ../People.DRAW ')).toEqual({ type: 'addImport', path: '../People.DRAW' });
    expect(add(' ')).toBeUndefined();
  });

  it('changes and removes one', () => {
    const op = (edit: Parameters<typeof importOperation>[0]) =>
      importOperation(edit, LIBRARIES, (name) => name);
    expect(op({ type: 'alias', id: 'u', value: 'uml' })).toEqual({
      type: 'renameLibrary',
      alias: 'u',
      to: 'uml',
    });
    expect(op({ type: 'version', id: 'u', value: '' })).toEqual({
      type: 'setLibraryRange',
      alias: 'u',
      range: '*',
    });
    expect(op({ type: 'remove', id: 'u', file: false })).toEqual({
      type: 'unuseLibrary',
      alias: 'u',
    });
    expect(op({ type: 'remove', id: 'people.draw', file: true })).toEqual({
      type: 'removeImport',
      path: 'people.draw',
    });
  });
});
