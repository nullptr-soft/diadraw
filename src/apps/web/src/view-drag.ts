/**
 * Dragging a view of a menu that lists the views to another place among them, which changes their
 * order in the text. With pointer events: HTML drag and drop does not work inside the desktop app's
 * window on Windows. A finger scrolls the menu instead, and moves a view with the menu's commands.
 */

/** How far the pointer moves before a press on a view becomes a drag, in CSS pixels. */
const DRAG_THRESHOLD = 4;

/** The items that show a view, in a menu. */
const VIEW_ITEMS = '[role="menuitemradio"][data-action="view"]';

/**
 * The last view that the one at `from` passes on its way to the pointer at `y`, or undefined while
 * it passes none. `middles` holds the height of the middle of every item, in the list's order.
 */
export function lastPassed(
  from: number,
  middles: readonly number[],
  y: number,
): number | undefined {
  const passed = middles.flatMap((middle, i) =>
    (i > from && y > middle) || (i < from && y < middle) ? [i] : [],
  );
  // All of them are on one side of the item, the side the pointer is on.
  return passed[0] !== undefined && passed[0] > from ? passed.at(-1) : passed[0];
}

/**
 * Lets the pointer drag the views in the menus under `root`, those that `movable` has: a view that
 * the text does not write has no place in it. `move` moves the view `id` past the view `past`: right after
 * it when the drag went down, right in front of it when it went up.
 */
export function wireViewDrag(
  root: HTMLElement,
  movable: () => readonly string[],
  move: (id: string, past: string) => void,
): void {
  root.addEventListener('pointerdown', (press) => {
    const item = (press.target as Element).closest<HTMLElement>(`.menu > ${VIEW_ITEMS}`);
    if (!item || press.button !== 0 || !press.isPrimary || press.pointerType === 'touch') {
      return;
    }
    const ids = movable();
    const items = [
      ...item.parentElement!.querySelectorAll<HTMLElement>(`:scope > ${VIEW_ITEMS}`),
    ].filter((other) => ids.includes(other.dataset.value!));
    const from = items.indexOf(item);
    if (from < 0 || items.length < 2) {
      return;
    }
    const drag = new AbortController();
    let dragging = false;
    let past: number | undefined;

    /** Marks the place that the view would take: the edge of the last item it passes. */
    const mark = (to: number | undefined): void => {
      if (to === past) {
        return;
      }
      if (past !== undefined) {
        delete items[past]!.dataset.drop;
      }
      past = to;
      if (past !== undefined) {
        items[past]!.dataset.drop = past > from ? 'after' : 'before';
      }
    };

    /** Ends the drag and takes its marks away. */
    const end = (): void => {
      drag.abort();
      mark(undefined);
      delete item.dataset.dragged;
    };

    /** Follows the pointer. Ends the drag when the menu has closed under it. */
    const follow = (e: PointerEvent): void => {
      if (!item.getClientRects().length) {
        // Without the pointer, the item gets no click when it is let go.
        item.releasePointerCapture(press.pointerId);
        end();
        return;
      }
      if (!dragging && Math.abs(e.clientY - press.clientY) <= DRAG_THRESHOLD) {
        return;
      }
      // Measured each time, because the wheel can scroll the menu under the pointer.
      const middles = items.map((other) => {
        const box = other.getBoundingClientRect();
        return (box.top + box.bottom) / 2;
      });
      if (!dragging) {
        dragging = true;
        item.dataset.dragged = '';
      }
      mark(lastPassed(from, middles, e.clientY));
    };

    /**
     * Drops the view where the pointer is. A press that never became a drag stays a click, unless
     * the menu has closed under it.
     */
    const drop = (e: PointerEvent): void => {
      const closed = !item.getClientRects().length;
      follow(e);
      const to = past;
      end();
      if (!dragging && !closed) {
        return;
      }
      swallowClick();
      if (to !== undefined) {
        move(item.dataset.value!, items[to]!.dataset.value!);
      }
    };

    // The item gets every event of the pointer, wherever it goes.
    item.setPointerCapture(press.pointerId);
    const { signal } = drag;
    item.addEventListener('pointermove', follow, { signal });
    item.addEventListener('pointerup', drop, { signal });
    item.addEventListener('pointercancel', end, { signal });
    item.addEventListener('lostpointercapture', end, { signal });
  });
}

/** Keeps the click that follows the release of a drag, if one does, from choosing the item. */
function swallowClick(): void {
  const click = new AbortController();
  window.addEventListener(
    'click',
    (e) => {
      e.preventDefault();
      e.stopPropagation();
    },
    { capture: true, signal: click.signal },
  );
  setTimeout(() => click.abort());
}
