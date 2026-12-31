import { describe, expect, it } from 'vitest';
import { ImportedFiles, importFile, namedSource } from './imports';

describe('ImportedFiles', () => {
  it('notes what the session asks for, fetches it, and answers from it afterwards', async () => {
    const disk: Record<string, string> = { '/work/people.draw': 'model { a = person }' };
    const imports = new ImportedFiles({
      path: '/work/main.draw',
      read: async (path) => disk[path],
    });
    expect(imports.path).toBe('/work/main.draw');
    expect(imports.read('/work/people.draw')).toBeUndefined();
    expect(imports.read('/work/gone.draw')).toBeUndefined();
    expect(imports.pending).toBe(true);
    expect(await imports.fetch()).toBe(true);
    expect(imports.pending).toBe(false);
    expect(imports.read('/work/people.draw')).toBe('model { a = person }');
    // A file that is not there is asked for once.
    expect(imports.read('/work/gone.draw')).toBeUndefined();
    expect(imports.pending).toBe(false);
    expect(await imports.fetch()).toBe(false);

    expect(await imports.refresh()).toBe(false);
    disk['/work/people.draw'] = 'model { a = person "A" }';
    expect(await imports.refresh()).toBe(true);
    expect(imports.read('/work/people.draw')).toBe('model { a = person "A" }');

    // One that was not there is asked for again once that is forgotten.
    disk['/work/gone.draw'] = 'model {}';
    imports.forgetMissing();
    expect(imports.read('/work/gone.draw')).toBeUndefined();
    expect(await imports.fetch()).toBe(true);
    expect(imports.read('/work/gone.draw')).toBe('model {}');
  });

  it('reads nothing for a diagram with no place yet', async () => {
    const imports = new ImportedFiles(undefined);
    expect(imports.path).toBe('');
    expect(imports.read('/people.draw')).toBeUndefined();
    expect(imports.pending).toBe(false);
    expect(await imports.fetch()).toBe(false);
  });
});

describe('importFile', () => {
  /** An import of `/people.draw`, which imports `/base.draw`, from what these places hold. */
  function people(...places: Record<string, string>[]) {
    const files = places.map(
      (disk) => new ImportedFiles({ path: '/main.draw', read: async (path) => disk[path] }),
    );
    const it = { place: 0, wanted: true, tries: 0 };
    const done = importFile({
      edit: () => {
        it.tries++;
        const missing = ['/people.draw', '/base.draw'].find(
          (path) => files[it.place]!.read(path) === undefined,
        );
        return missing && `Cannot read ${missing}`;
      },
      files: () => files[it.place],
      wanted: () => it.wanted,
    });
    return { it, done };
  }
  const BOTH = { '/people.draw': 'import "base.draw"', '/base.draw': 'model {}' };

  it('fetches the file and those it imports, then makes the edit', async () => {
    const { it: state, done } = people(BOTH);
    expect(await done).toBeUndefined();
    expect(state.tries).toBe(3);
  });

  it('gives the message for a file that is not there', async () => {
    expect(await people({ '/people.draw': '' }).done).toBe('Cannot read /base.draw');
    expect(await people({}).done).toBe('Cannot read /people.draw');
  });

  it('makes no edit once it is not wanted, and says nothing', async () => {
    const { it: state, done } = people(BOTH);
    state.wanted = false;
    expect(await done).toBeUndefined();
    expect(state.tries).toBe(1);
  });

  it('reads from the new place when the document is saved there meanwhile', async () => {
    const { it: state, done } = people({}, BOTH);
    state.place = 1;
    expect(await done).toBeUndefined();
    expect(state.tries).toBe(4);
  });
});

describe('namedSource', () => {
  it('finds a diagram beside this one by its name, and none in a folder', async () => {
    const asked: string[] = [];
    const source = namedSource('main.draw', async (name) => {
      asked.push(name);
      return name === 'people.draw' ? 'model {}' : undefined;
    });
    expect(source.path).toBe('/main.draw');
    expect(await source.read('/people.draw')).toBe('model {}');
    expect(await source.read('/shared/people.draw')).toBeUndefined();
    expect(asked).toEqual(['people.draw']);
  });
});
