// The colour model of the custom colour picker (controls.ts): hue, saturation and brightness,
// which the picker's square and hue slider show, and the `#rrggbb` a style writes.

/** A colour as hue (0 to 360 degrees), saturation and brightness (value), each 0 to 1. */
export interface Hsv {
  readonly h: number;
  readonly s: number;
  readonly v: number;
}

/** `#rrggbb` (lower case) as hue, saturation and brightness; a grey has hue 0. */
export function hexToHsv(hex: string): Hsv {
  const n = Number.parseInt(hex.slice(1), 16);
  const r = ((n >> 16) & 255) / 255;
  const g = ((n >> 8) & 255) / 255;
  const b = (n & 255) / 255;
  const max = Math.max(r, g, b);
  const d = max - Math.min(r, g, b);
  let h = 0;
  if (d > 0) {
    if (max === r) {
      h = ((g - b) / d) % 6;
    } else if (max === g) {
      h = (b - r) / d + 2;
    } else {
      h = (r - g) / d + 4;
    }
    h *= 60;
    if (h < 0) {
      h += 360;
    }
  }
  return { h, s: max === 0 ? 0 : d / max, v: max };
}

/** Hue, saturation and brightness as `#rrggbb`, lower case. */
export function hsvToHex({ h, s, v }: Hsv): string {
  const f = (k: number) => {
    const at = (k + h / 60) % 6;
    const c = v - v * s * Math.max(0, Math.min(at, 4 - at, 1));
    return Math.round(c * 255)
      .toString(16)
      .padStart(2, '0');
  };
  return `#${f(5)}${f(3)}${f(1)}`;
}
