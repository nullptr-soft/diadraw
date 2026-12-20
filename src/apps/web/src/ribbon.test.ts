import { describe, expect, it } from 'vitest';
import { icon, libraryLabel, libraryOrder, menuLeft } from './ribbon';

describe('ribbon', () => {
  it('puts the common libraries first, then the rest by name', () => {
    expect(libraryOrder(['c4', 'zeta', 'uml', 'alpha', 'flowchart', 'uml'])).toEqual([
      'flowchart',
      'uml',
      'c4',
      'alpha',
      'zeta',
    ]);
  });

  it('names a library as its button shows it', () => {
    expect(libraryLabel('uml')).toBe('UML');
    expect(libraryLabel('bpmn')).toBe('BPMN');
    expect(libraryLabel('dmn')).toBe('DMN');
    expect(libraryLabel('cmmn')).toBe('CMMN');
    expect(libraryLabel('acme/network')).toBe('Network');
  });

  it('keeps a menu inside the window', () => {
    expect(menuLeft(100, 200, 1000)).toBe(100);
    expect(menuLeft(900, 200, 1000)).toBe(792);
    expect(menuLeft(-20, 200, 1000)).toBe(8);
    // Wider than the window: it starts at the margin.
    expect(menuLeft(50, 2000, 1000)).toBe(8);
  });

  it('draws the icons it knows and nothing for others', () => {
    expect(icon('undo')).toMatch(/^<svg class="rb-icon"[^>]*><path d="[^"]+"\/><\/svg>$/);
    expect(icon('nope')).toBe('');
  });
});
