import type { Selection, SourceUpdate } from '@diadraw/wasm';
import { DiagramCanvas } from '@diadraw/web/canvas';
import { DEFAULT_GRID_SIZE, GRID_SIZES } from '@diadraw/web/grid-settings';
import { ZOOM_STEP, zoomLabel } from '@diadraw/web/zoom';
import { mountGuides, mountDropHints } from './drag-preview';
import { type CanvasEdit, gestures } from './canvas-edit';
import { mountCanvasMenu, type MenuCommand } from './canvas-menu';
import type { ShapeCommand } from './clipboard';
import type { PreviewState } from './preview';

/**
 * What the canvas draws, with what the last edit left: the selection, the step row, the title to
 * type and the renamed lines.
 */
export interface CanvasState extends PreviewState, Pick<CanvasEdit, 'stepResult' | 'editLabel'> {
  selection?: Selection;
  row?: number;
  renamedLines?: SourceUpdate['renamedLines'];
}

/** The canvas settings the webview keeps between visits. */
interface Settings {
  grid: boolean;
  spacing: number;
  backdrop?: string;
  guides?: boolean;
}

/**
 * Puts the web app's canvas into the preview and connects it to the toolbar, the grid, zoom, the
 * keyboard, the canvas menu and the drop hints. `send` posts a message to the extension; `saved`
 * and `remember` read and keep the settings.
 */
export function mountCanvas(
  send: (type: string, data?: object) => void,
  saved: Settings | undefined,
  remember: (settings: Settings) => void,
) {
  const get = (id: string) => document.getElementById(id)!;
  const canvas = new DiagramCanvas((document.currentScript as HTMLScriptElement | null)?.nonce);
  canvas.id = 'canvas';
  canvas.hidden = true;
  const root = get('canvas-root');
  root.replaceWith(canvas);
  const hints = mountDropHints(canvas, send);
  const tools = document.querySelector<HTMLElement>('.tools')!;
  const spacing = get('spacing') as HTMLSelectElement;
  for (const size of GRID_SIZES) {
    spacing.append(
      Object.assign(document.createElement('option'), {
        value: String(size),
        textContent: String(size),
      }),
    );
  }
  spacing.value = String(GRID_SIZES.find((size) => size === saved?.spacing) ?? DEFAULT_GRID_SIZE);

  mountGuides(
    canvas,
    root.dataset.wasm!,
    get('guides') as HTMLButtonElement,
    saved?.guides !== false,
    (guides) => remember({ grid: !!canvas.grid, spacing: Number(spacing.value), guides }),
  );

  function grid(on: boolean) {
    get('grid').setAttribute('aria-pressed', String(on));
    canvas.grid = on ? Number(spacing.value) : 0;
  }
  function toggle(on: boolean) {
    grid(on);
    remember({ grid: on, spacing: Number(spacing.value) });
    canvas.focus();
  }
  const styles = document.querySelector(
    'dd-style-panel',
  ) as import('@diadraw/web/style-panel').StylePanel;
  let backdrop = saved?.backdrop ?? 'Follow editor';
  function theme() {
    styles.backdrop = backdrop;
    canvas.dataset.tone = backdrop;
    const dark =
      backdrop === 'Dark' ||
      (backdrop === 'Follow editor' &&
        document.body.matches('.vscode-dark, .vscode-high-contrast'));
    canvas.classList.toggle('night', dark);
    grid(get('grid').getAttribute('aria-pressed') === 'true');
  }
  styles.addEventListener('change', (event) => {
    if (event.target instanceof HTMLSelectElement && event.target.name === 'backdrop') {
      backdrop = event.target.value;
      theme();
      remember({ grid: !!canvas.grid, spacing: Number(spacing.value), backdrop });
    }
  });
  grid(saved?.grid === true);
  theme();
  new MutationObserver(theme).observe(document.body, {
    attributes: true,
    attributeFilter: ['class'],
  });
  get('grid').onclick = () => toggle(!canvas.grid);
  spacing.onchange = () => toggle(true);

  // Resize to fit until a manual zoom. Changing views starts fresh.
  let fitLimit: number | undefined = 1;
  let fitting = false;
  function fit() {
    if (canvas.view && fitLimit !== undefined && canvas.clientWidth) {
      fitting = true;
      canvas.zoomToFit(fitLimit);
      fitting = false;
    }
  }
  new ResizeObserver(fit).observe(canvas);
  canvas.addEventListener('dd-zoom', () => {
    if (!fitting) {
      fitLimit = undefined;
    }
    get('actual').textContent = zoomLabel(canvas.zoom);
  });
  const zoom = (factor: number) => {
    fitLimit = undefined;
    canvas.zoom = factor;
    canvas.focus();
  };
  get('plus').onclick = () => zoom(canvas.zoom * ZOOM_STEP);
  get('minus').onclick = () => zoom(canvas.zoom / ZOOM_STEP);
  get('actual').onclick = () => zoom(1);
  get('fit').onclick = () => {
    fitLimit = Infinity;
    fit();
    canvas.focus();
  };
  for (const action of gestures) {
    canvas.addEventListener('dd-' + action, (event) => {
      send('edit', { action, detail: (event as CustomEvent).detail });
    });
  }
  get('add').onclick = () => send('shapes');
  canvas.addEventListener('dd-select', () => {
    const { elements } = canvas.selection;
    send('selected', {
      selection: canvas.selection,
      element: elements.length === 1 ? elements[0] : undefined,
    });
  });
  get('source').onclick = () => send('source', { selection: canvas.selection });
  function navigate(
    message: { type: 'linked'; id?: string } | { type: 'reveal'; id: string; selection: Selection },
  ) {
    if (!canvas.view) {
      return;
    }
    if (message.type === 'linked') {
      canvas.linked = message.id ? [message.id] : [];
      return;
    }
    if (!document.querySelector('dialog[open]')) {
      canvas.selectedStep = undefined;
      canvas.selection = message.selection;
      canvas.dispatchEvent(
        new CustomEvent('dd-select', { detail: { selection: canvas.selection } }),
      );
      canvas.scrollToItem(message.id);
      canvas.focus({ preventScroll: true });
    }
  }
  for (const type of ['undo', 'redo']) {
    get(type).onclick = () => send(type);
    canvas.addEventListener('dd-' + type, () => send(type));
  }
  const menu = mountCanvasMenu(canvas, send);
  function shapeCommand(action: ShapeCommand | MenuCommand) {
    if (!canvas.view || document.querySelector('dialog[open]')) {
      return;
    }
    switch (action) {
      case 'copyShapes':
      case 'pasteShapes':
      case 'cutShapes':
      case 'duplicateShapes':
        send('clipboard', { action, elements: canvas.selection.elements });
        break;
      default:
        menu.run(action);
    }
  }
  const shortcuts: Record<string, ShapeCommand> = {
    x: 'cutShapes',
    c: 'copyShapes',
    v: 'pasteShapes',
    d: 'duplicateShapes',
  };
  // VS Code can route system clipboard shortcuts through the webview's
  // native editing commands without dispatching a keydown to the canvas.
  for (const type of ['cut', 'copy', 'paste'] as const) {
    window.addEventListener(type, (event) => {
      if (
        !event.defaultPrevented &&
        canvas.view &&
        document.activeElement === canvas &&
        !canvas.shadowRoot?.activeElement &&
        !document.querySelector('dialog[open]')
      ) {
        event.preventDefault();
        shapeCommand(`${type}Shapes`);
      }
    });
  }
  // A webview revealed after native Undo may regain focus on the document itself.
  // Leave native input undo (including the inline label editor) alone.
  window.addEventListener('keydown', (event) => {
    const onCanvas = event.composedPath()[0] === canvas || event.target === document.body;
    if (
      onCanvas &&
      canvas.view &&
      !event.defaultPrevented &&
      !event.altKey &&
      !event.shiftKey &&
      (event.ctrlKey || event.metaKey) &&
      !document.querySelector('dialog[open]')
    ) {
      const action = shortcuts[event.key.toLowerCase()];
      if (action) {
        event.preventDefault();
        shapeCommand(action);
        return;
      }
    }
    if (
      event.shiftKey &&
      event.key.toLowerCase() === 'a' &&
      !event.altKey &&
      !event.ctrlKey &&
      !event.metaKey &&
      !event.defaultPrevented &&
      canvas.view &&
      !document.querySelector('dialog[open]') &&
      onCanvas
    ) {
      event.preventDefault();
      send('shapes');
      return;
    }
    if (
      event.target !== document.body ||
      event.defaultPrevented ||
      !canvas.view ||
      (!event.ctrlKey && !event.metaKey) ||
      event.altKey ||
      document.querySelector('dialog[open]')
    ) {
      return;
    }
    const key = event.key.toLowerCase();
    if (key === 'z' || key === 'y') {
      event.preventDefault();
      send(key === 'y' || event.shiftKey ? 'redo' : 'undo');
    }
  });
  canvas.addEventListener('dd-rename-element', () => {
    const { elements, relationships, groups } = canvas.selection;
    if (elements.length === 1 && !relationships.length) {
      send('identifier', { id: elements[0] });
    } else if (groups?.length) {
      canvas.editLabel(); // a group's title, when only it is selected
    }
  });
  function draw(state: CanvasState) {
    hints.reset();
    const changed = canvas.view?.view !== state.view;
    const selected = canvas.selection;
    if (changed) {
      fitLimit = 1;
      canvas.selection = { elements: [], relationships: [] };
      canvas.selectedStep = undefined;
    }
    canvas.nameOf = (id) => state.names?.[id] ?? id;
    canvas.labelOf = (id) => state.labels?.[id] ?? '';
    get('add').toggleAttribute('disabled', !state.drawing);
    tools.hidden = canvas.hidden = !state.drawing;
    canvas.view = state.drawing;
    if (!state.drawing) {
      return;
    }
    if (state.selection) {
      canvas.selection = state.selection;
    } else if (state.renamedLines?.length) {
      const renamed = new Map(state.renamedLines.map(({ from, to }) => [from, to]));
      canvas.selection = {
        ...selected,
        relationships: selected.relationships.map((id) => renamed.get(id) ?? id),
      };
    }
    menu.draw(state.interfaceLines);
    fit();
    if (state.editLabel) {
      canvas.editLabel();
    }
  }
  return { draw, navigate, shapeCommand, receiveHint: hints.receive };
}
