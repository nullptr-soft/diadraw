import { describe, expect, it } from 'vitest';
import { hexToHsv, hsvToHex } from './hsv';

describe('hsv', () => {
  it('reads and writes the primaries, greys and black', () => {
    expect(hexToHsv('#ff0000')).toEqual({ h: 0, s: 1, v: 1 });
    expect(hexToHsv('#00ff00')).toEqual({ h: 120, s: 1, v: 1 });
    expect(hexToHsv('#0000ff')).toEqual({ h: 240, s: 1, v: 1 });
    expect(hexToHsv('#808080')).toEqual({ h: 0, s: 0, v: 128 / 255 });
    expect(hexToHsv('#000000')).toEqual({ h: 0, s: 0, v: 0 });
    expect(hsvToHex({ h: 60, s: 1, v: 1 })).toBe('#ffff00');
    expect(hsvToHex({ h: 300, s: 0.5, v: 0.5 })).toBe('#804080');
  });

  it('gives back every colour it reads', () => {
    for (let n = 0; n < 0x1000000; n += 0x010307) {
      const hex = `#${n.toString(16).padStart(6, '0')}`;
      expect(hsvToHex(hexToHsv(hex))).toBe(hex);
    }
  });
});
