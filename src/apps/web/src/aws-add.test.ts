import { describe, expect, it } from 'vitest';
import { ADD_LIBRARIES } from './add-menu';
import { galleryOrder } from './gallery-order';
import { libraryLabel, libraryOrder } from './ribbon';

// Add > AWS: the aws library's kinds are added as the native apps' Add adds them, and its button
// on the Add tab comes after Google Cloud's, named as the native apps' group is.
describe('Add > AWS', () => {
  it('adds the aws kinds with their use line', () => {
    expect(ADD_LIBRARIES).toContain('aws');
  });

  it('shows the aws button after Google Cloud, as AWS', () => {
    expect(libraryOrder(['plantuml-aws', 'aws', 'gcp', 'c4'])).toEqual([
      'c4',
      'gcp',
      'aws',
      'plantuml-aws',
    ]);
    expect(libraryLabel('aws')).toBe('AWS');
  });
});

describe("A library's gallery order", () => {
  const item = (type: string, category: string, id: string) => ({ type, category, id });

  it("follows the kinds when every shape is another look of a kind (AWS's)", () => {
    const items = [
      item('shape', 'Databases', 'aurorainstancealternate'),
      item('kind', 'Groups', 'cloud'),
      item('kind', 'Databases', 'aurora'),
      item('kind', 'Groups', 'region'),
    ];
    expect(galleryOrder(items).map((i) => i.id)).toEqual([
      'cloud',
      'region',
      'aurora',
      'aurorainstancealternate',
    ]);
  });

  it("keeps the core's order when a shape has a category of its own (C4's)", () => {
    const items = [
      item('shape', 'People', 'person'),
      item('shape', 'Containers', 'container'),
      item('kind', 'Containers', 'webapp'),
      item('kind', 'Deployment', 'node'),
    ];
    expect(galleryOrder(items)).toEqual(items);
  });
});
