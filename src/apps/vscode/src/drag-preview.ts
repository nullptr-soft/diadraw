import { loadDiaDraw, type Box, type LayoutHint } from '@diadraw/wasm';
import type { DiagramCanvas } from '@diadraw/web/canvas';

/** Snapping is synchronous, including the last pointer move on release. Only
 * geometry goes into this instance of the packaged core, never document text. */
export function mountGuides(
  canvas: DiagramCanvas,
  wasm: string,
  button: HTMLButtonElement,
  enabled: boolean,
  remember: (enabled: boolean) => void,
) {
  let loaded = false;
  function toggle(on: boolean) {
    canvas.guides = on;
    button.setAttribute('aria-pressed', String(on));
  }
  async function load() {
    button.disabled = true;
    button.title = 'Loading alignment guides…';
    try {
      const dd = await loadDiaDraw({ locateFile: () => wasm });
      canvas.guideIndex = (boxes) => dd.createGuideIndex(boxes);
      loaded = true;
      button.disabled = false;
      button.title = 'Snap to guides (hold Ctrl or Command to bypass snapping)';
      toggle(true);
    } catch (error) {
      // The grid and ordinary canvas edits still work without the guide index.
      button.title = 'Alignment guides unavailable. Reopen the preview to retry.';
      console.error('DiaDraw: cannot load alignment guides', error);
      toggle(false);
    }
  }
  button.onclick = () => {
    const on = !canvas.guides;
    remember(on);
    if (on && !loaded) {
      void load();
    } else {
      toggle(on);
    }
    canvas.focus();
  };
  if (enabled) {
    void load();
  } else {
    toggle(false);
  }
}

/** Where a drag would drop a shape: its id, its box, and whether it is placed freely. */
interface Drop {
  id: string;
  box: Box;
  freeform: boolean;
}

/** The document session (including any local libraries) stays in the extension
 * host. Allow one request in flight. A reply redraws the current drag, which
 * asks for its latest position if the pointer moved in the meantime. */
export function mountDropHints(canvas: DiagramCanvas, send: (type: string, data: object) => void) {
  let serial = 0;
  let pending: Drop | undefined;
  let last: (Drop & { hint: LayoutHint | undefined }) | undefined;
  canvas.previewDrop = (id, box, freeform) => {
    if (
      last?.id === id &&
      last.freeform === freeform &&
      last.box.x === box.x &&
      last.box.y === box.y &&
      last.box.width === box.width &&
      last.box.height === box.height
    ) {
      return last.hint;
    }
    if (!pending) {
      pending = { id, box, freeform };
      send('dropHint', { request: ++serial, detail: pending });
    }
    return undefined;
  };
  return {
    reset() {
      pending = undefined;
      last = undefined;
    },

    receive(request: number, hint: LayoutHint | undefined) {
      if (!pending || request !== serial) {
        return;
      }
      last = { ...pending, hint };
      pending = undefined;
      canvas.refreshDropHint();
    },
  };
}
