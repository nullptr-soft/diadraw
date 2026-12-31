import { describe, expect, it } from 'vitest';
import { isLayerCommand, layerLabel, layerValue, readLayerValue } from './layer-menu';

describe('the Layer menu', () => {
  it('names each command, for the selection and for a tag', () => {
    expect(layerLabel({ command: 'same' })).toBe('Same layer');
    expect(layerLabel({ command: 'last', tag: 'db' })).toBe('Every “db” in the last layer');
  });

  it('reads back the value an item carries, whatever the tag', () => {
    for (const pick of [
      { command: 'first' },
      { command: 'release' },
      { command: 'last', tag: 'db' },
      { command: 'same', tag: 'two words ' },
    ] as const) {
      expect(readLayerValue(layerValue(pick))).toEqual(pick);
    }
    expect(readLayerValue('')).toBeUndefined();
    expect(readLayerValue('toString')).toBeUndefined();
    expect(isLayerCommand(1)).toBe(false);
  });
});
