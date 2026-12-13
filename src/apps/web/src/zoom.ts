/**
 * The canvas's zoom, as the native apps have it (`Canvas::set_zoom` in src/canvas): Zoom In and
 * Zoom Out multiply by 1.25, Ctrl+scroll by 1.1, and the zoom stays between 10% and 800%.
 */
export const ZOOM_STEP = 1.25;
export const WHEEL_STEP = 1.1;
export const MIN_ZOOM = 0.1;
export const MAX_ZOOM = 8;

export function clampZoom(zoom: number): number {
  return Number.isFinite(zoom) ? Math.min(MAX_ZOOM, Math.max(MIN_ZOOM, zoom)) : 1;
}

/** The zoom as a percentage, for the View tab: `125%`. */
export const zoomLabel = (zoom: number): string => `${Math.round(zoom * 100)}%`;

/**
 * Where to scroll so that the diagram point under `anchor` (a position inside the scrolling box,
 * in pixels) stays under it when the zoom goes from `from` to `to`.
 */
export function keepAnchor(
  scroll: { left: number; top: number },
  anchor: { x: number; y: number },
  from: number,
  to: number,
): { left: number; top: number } {
  const k = to / from;
  return {
    left: (scroll.left + anchor.x) * k - anchor.x,
    top: (scroll.top + anchor.y) * k - anchor.y,
  };
}
