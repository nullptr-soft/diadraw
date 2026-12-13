import { describe, expect, it } from 'vitest';
import { clampZoom, keepAnchor, MAX_ZOOM, MIN_ZOOM, ZOOM_STEP, zoomLabel } from './zoom';

describe('zoom', () => {
  it('stays between 10% and 800%, as in the native apps', () => {
    expect(clampZoom(0.01)).toBe(MIN_ZOOM);
    expect(clampZoom(20)).toBe(MAX_ZOOM);
    expect(clampZoom(ZOOM_STEP)).toBe(1.25);
    expect(clampZoom(Number.NaN)).toBe(1);
  });

  it('shows the zoom as a percentage', () => {
    expect(zoomLabel(1)).toBe('100%');
    expect(zoomLabel(1 / ZOOM_STEP)).toBe('80%');
  });

  it('keeps the point under the anchor where it is', () => {
    // At 100% scrolled to (100, 50), the point 200 px in is diagram x 300; at 200% it is at 600.
    expect(keepAnchor({ left: 100, top: 50 }, { x: 200, y: 100 }, 1, 2)).toEqual({
      left: 400,
      top: 200,
    });
    expect(keepAnchor({ left: 0, top: 0 }, { x: 0, y: 0 }, 2, 1)).toEqual({ left: 0, top: 0 });
  });
});
