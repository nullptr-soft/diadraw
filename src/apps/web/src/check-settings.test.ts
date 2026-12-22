import { describe, expect, it } from 'vitest';
import { readCheckNotation, writeCheckNotation } from './check-settings';

/** A Storage that keeps its items in a map. */
function memory(): Pick<Storage, 'getItem' | 'setItem'> {
  const items = new Map<string, string>();
  return { getItem: (k) => items.get(k) ?? null, setItem: (k, v) => void items.set(k, v) };
}

describe('Check Notation setting', () => {
  it('is off until it is turned on, and remembers either way', () => {
    const store = memory();
    expect(readCheckNotation(store)).toBe(false);
    writeCheckNotation(true, store);
    expect(readCheckNotation(store)).toBe(true);
    writeCheckNotation(false, store);
    expect(readCheckNotation(store)).toBe(false);
  });

  it('is off when the storage is missing or throws', () => {
    expect(readCheckNotation(undefined)).toBe(false);
    const broken = {
      getItem: () => {
        throw new Error('blocked');
      },
      setItem: () => {
        throw new Error('blocked');
      },
    };
    expect(readCheckNotation(broken)).toBe(false);
    expect(() => writeCheckNotation(true, broken)).not.toThrow();
  });
});
