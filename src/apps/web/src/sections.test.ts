import { describe, expect, it } from 'vitest';
import { readSections, sectionOpen, writeSection } from './sections';

function memory(): Pick<Storage, 'getItem' | 'setItem'> {
  const items = new Map<string, string>();
  return {
    getItem: (k) => items.get(k) ?? null,
    setItem: (k, v) => void items.set(k, v),
  };
}

describe('sections', () => {
  it('opens a section as it does by default until the person opens or closes it', () => {
    const store = memory();
    expect(sectionOpen('element.advanced', false, store)).toBe(false);
    writeSection('element.advanced', true, store);
    expect(sectionOpen('element.advanced', false, store)).toBe(true);
    writeSection('element.general', false, store);
    expect(readSections(store)).toEqual({ 'element.advanced': true, 'element.general': false });
  });

  it('ignores what it cannot read, and works without storage', () => {
    const store = memory();
    store.setItem('diadraw.sections', '[1');
    expect(readSections(store)).toEqual({});
    store.setItem('diadraw.sections', '{"a":true,"b":"yes"}');
    expect(readSections(store)).toEqual({ a: true });
    expect(sectionOpen('a', false, undefined)).toBe(false);
    expect(() => writeSection('a', true, undefined)).not.toThrow();
  });
});
