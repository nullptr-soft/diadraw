import { describe, expect, it } from 'vitest';
import { ImportedFiles, namedSource } from './imports';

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
  });

  it('reads nothing for a diagram with no place yet', async () => {
    const imports = new ImportedFiles(undefined);
    expect(imports.path).toBe('');
    expect(imports.read('/people.draw')).toBeUndefined();
    expect(imports.pending).toBe(false);
    expect(await imports.fetch()).toBe(false);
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
