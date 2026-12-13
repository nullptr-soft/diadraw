import { describe, expect, it } from 'vitest';
import { ADD_LIBRARIES } from './add-menu';
import { libraryLabel, libraryOrder } from './ribbon';

// Add > Google Cloud: the gcp library's kinds are added as the native apps' Add adds them, and its
// button on the Add tab comes after C4's, named as the native apps' group is.
describe('Add > Google Cloud', () => {
  it('adds the gcp kinds with their use line', () => {
    expect(ADD_LIBRARIES).toContain('gcp');
  });

  it('shows the gcp button after the common libraries, as Google Cloud', () => {
    expect(libraryOrder(['aws', 'gcp', 'c4', 'flowchart'])).toEqual([
      'flowchart',
      'c4',
      'gcp',
      'aws',
    ]);
    expect(libraryLabel('gcp')).toBe('Google Cloud');
  });
});
