import { showGuide } from './guide-dialog';
import { showExamples } from './example-picker';
import { exportPlan, type Format, formats, isFormat } from './export-plan';
import { mountShareDialog } from './share-dialog';
import { showImport } from './import-picker';
import { mountSteps } from './steps';
import { mountProperties } from './properties-panel';
import { mountCanvas, type CanvasState } from './canvas';

declare function acquireVsCodeApi(): {
  postMessage(message: object): void;

  getState():
    | { grid: boolean; spacing: number; pinned?: boolean; backdrop?: string; guides?: boolean }
    | undefined;

  setState(value: object): void;
};

const host = acquireVsCodeApi();
/** The page's element with this id. */
const get = <T extends HTMLElement = HTMLElement>(id: string) => document.getElementById(id) as T;
const dialog = document.querySelector('dialog')!;
const picker = get<HTMLButtonElement>('view');
const settings = host.getState();
/** Keeps changed settings with the others the webview remembers. */
const saveSettings = (change: object) => host.setState({ ...host.getState(), ...change });
const { draw, navigate, shapeCommand, receiveHint } = mountCanvas(send, settings, saveSettings);
const properties = mountProperties(
  send,
  settings?.pinned === true,
  (pinned) => saveSettings({ pinned }),
  () => steps.close(false),
);
const steps = mountSteps(send, properties.suspend);
const sharing = mountShareDialog(send);
const proof = get<HTMLImageElement>('proof');
const save = get<HTMLButtonElement>('save');
const choices = document.querySelectorAll<HTMLButtonElement>('[data-format]');
/** A data URL that shows this SVG as an image. */
const imageUrl = (svg: string) => 'data:image/svg+xml;charset=utf-8,' + encodeURIComponent(svg);
/** The message of whatever was thrown. */
const message = (error: unknown) => (error instanceof Error ? error.message : String(error));

/** What the extension sends to draw: the canvas state, and that of the export dialog. */
interface Preview extends CanvasState {
  file: string;
  revision: number;
  busy: boolean;
  open: boolean;
}

let state: Preview;
let format: Format = 'svg';
let all = false;
let page = 0;
let busy = false;

/** Posts a message to the extension, with the revision of the drawing it belongs to. */
function send(type: string, data = {}) {
  host.postMessage({ type, revision: state.revision, ...data });
}

/** Shows the chosen format and views in the export dialog, and the files they will make. */
function updateOptions() {
  const views = all ? state.views : [state.view!];
  const { names, separate } = exportPlan(state.file, views, format);
  for (const button of choices) {
    button.setAttribute('aria-pressed', String(button.dataset.format === format));
  }
  get('one').setAttribute('aria-pressed', String(!all));
  get('all').setAttribute('aria-pressed', String(all));
  get('summary').textContent = separate
    ? `${names.length} separate files`
    : all
      ? `${views.length} pages in one ${format === 'pdf' ? 'PDF' : 'file'}`
      : '1 view';
  get('target').textContent = separate ? 'Choose a destination folder' : names[0]!;
  save.textContent = busy
    ? 'Exporting…'
    : separate
      ? 'Choose Folder…'
      : `Export ${formats[format]}…`;
}

/** Disables the export dialog's buttons while an export runs. */
function setBusy(value: boolean) {
  busy = value;
  for (const button of dialog.querySelectorAll('button')) {
    button.disabled = busy;
  }
  get<HTMLButtonElement>('all').disabled = busy || state.views.length < 2;
  updateOptions();
}

/** Shows a view in the export dialog and asks for its picture. The index goes around the ends. */
function showPage(index: number) {
  page = (index + state.views.length) % state.views.length;
  const view = state.views[page]!;
  get('page').textContent = view;
  get('paging').hidden = !all;
  get('position').textContent = `${page + 1} of ${state.views.length}`;
  get('problem').textContent = '';
  proof.hidden = true;
  send('page', { view });
}

/** Opens the export dialog on the view shown, unless there is no drawing or a dialog is open. */
function openExport() {
  send('opened');
  if (!state.drawing || !state.view || document.querySelector('dialog[open]')) {
    return;
  }
  get('file').textContent = state.file;
  all = false;
  setBusy(state.busy);
  showPage(state.views.indexOf(state.view));
  dialog.showModal();
  dialog.querySelector<HTMLButtonElement>('[data-format][aria-pressed=true]')?.focus();
}

get('first-shape').onclick = () => send('shapes');
get('browse-examples').onclick = () => send('examples');
picker.onclick = () => send('views');
get('export').onclick = openExport;
get('close').onclick = get('cancel').onclick = () => dialog.close();
dialog.oncancel = (event) => {
  if (busy) {
    event.preventDefault();
  }
};
for (const button of choices) {
  button.onclick = () => {
    if (isFormat(button.dataset.format)) {
      format = button.dataset.format;
      updateOptions();
    }
  };
}
for (const id of ['one', 'all']) {
  get(id).onclick = () => {
    all = id === 'all';
    updateOptions();
    showPage(state.views.indexOf(state.view!));
  };
}
get('prev').onclick = () => showPage(page - 1);
get('next').onclick = () => showPage(page + 1);
save.onclick = () => {
  get('problem').textContent = '';
  setBusy(true);
  send('export', { format, all });
};

/** Takes a new drawing into the canvas, the toolbar, the panels and the export dialog. */
function render(next: Preview) {
  state = next;
  get('view-name').textContent = state.view ?? 'Views';
  picker.setAttribute(
    'aria-label',
    state.view ? `Switch view, current view ${state.view}` : 'Switch view',
  );
  picker.disabled = !state.view || (!state.drawing && state.views.length < 2);
  get<HTMLButtonElement>('source').disabled = false;
  get('error').textContent = state.error ?? '';
  draw(state);
  get('start-diagram').hidden =
    !state.drawing ||
    !!state.steps ||
    !!state.drawing.elements.length ||
    !!state.drawing.decorations.length;
  steps.refresh(state);
  properties.refresh(state.file);
  get<HTMLButtonElement>('export').disabled = !state.drawing;
  if (dialog.open) {
    if (!state.drawing) {
      dialog.close();
    } else {
      all = all && state.views.length > 1;
      setBusy(state.busy);
      showPage(state.views.indexOf(state.view!));
    }
  } else if (state.open) {
    openExport();
  }
}

/**
 * Draws an SVG as a PNG at twice its size, for the extension, which has no canvas. Sends back the
 * picture or what went wrong, such as a diagram too large to draw.
 */
async function rasterize(id: string, svg: string) {
  const canvas = document.createElement('canvas');
  try {
    const image = new Image();
    image.src = imageUrl(svg);
    await image.decode();
    const width = 2 * image.naturalWidth;
    const height = 2 * image.naturalHeight;
    if (!width || !height || width > 16384 || height > 16384 || width * height > 64 * 1024 * 1024) {
      throw new Error('This diagram is too large to rasterize. Try SVG instead.');
    }
    canvas.width = width;
    canvas.height = height;
    const context = canvas.getContext('2d');
    if (!context) {
      throw new Error('Could not create a canvas.');
    }
    context.drawImage(image, 0, 0, width, height);
    const blob = await new Promise<Blob | null>((resolve) => canvas.toBlob(resolve, 'image/png'));
    if (!blob) {
      throw new Error('Could not encode the diagram as PNG.');
    }
    send('rasterized', { id, png: await blob.arrayBuffer() });
  } catch (error) {
    send('rasterized', { id, error: message(error) });
  } finally {
    canvas.width = 0;
  }
}

window.addEventListener('message', ({ data }) => {
  switch (data.type) {
    case 'render':
      render(data);
      break;
    case 'linked':
    case 'reveal':
      if (state && data.revision === state.revision) {
        navigate(data);
      }
      break;
    case 'shapeCommand':
      if (data.revision === state?.revision) {
        shapeCommand(data.action);
      }
      break;
    case 'dropHint':
      if (state && data.revision === state.revision) {
        receiveHint(data.request, data.hint);
      }
      break;
    case 'showGuide':
      showGuide(() => send('shortcuts'));
      break;
    case 'examples':
      showExamples(data.groups, (name) => send('example', { name }));
      break;
    case 'showSteps':
      steps.open();
      break;
    case 'showProperties':
      if (state?.drawing) {
        properties.open(data.diagram === true);
      }
      break;
    case 'properties':
    case 'validation':
    case 'propertyError':
      if (data.revision === state?.revision) {
        properties.receive(data);
      }
      break;
    case 'focusCanvas':
      requestAnimationFrame(() => {
        if (!document.querySelector('dialog[open]')) {
          get('canvas').focus({ preventScroll: true });
        }
      });
      break;
    case 'share':
      sharing.show(data);
      break;
    case 'shared':
      sharing.result(data.id, data.failed);
      break;
    case 'showImport':
      showImport(data.keep, (format, keep) => send('chooseImport', { format, keep }));
      break;
    case 'open':
      if (state) {
        openExport();
      }
      break;
    case 'page':
      if (data.revision === state.revision && data.view === state.views[page]) {
        get('problem').textContent = data.error ?? '';
        if (data.svg) {
          proof.src = imageUrl(data.svg);
          proof.hidden = false;
        }
      }
      break;
    case 'rasterize':
      void rasterize(data.id, data.svg);
      break;
    case 'done':
      state.busy = false;
      setBusy(false);
      if (data.saved) {
        dialog.close();
      } else {
        get('problem').textContent = data.error ?? '';
        save.focus();
      }
      break;
  }
});
host.postMessage({ type: 'ready' });
