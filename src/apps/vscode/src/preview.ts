import type { ShownScenario } from '@diadraw/web/steps-panel';
import type { RenderedView, StepRow } from '@diadraw/wasm';
import { formats } from './export-plan';

/** What the preview shows of a document: its views, the one drawn, and the drawing or the error. */
export interface PreviewState {
  readonly views: readonly string[];
  readonly view: string | undefined;
  /** The views that the text writes, in the same order; given with a drawing. */
  readonly writtenViews?: readonly string[];
  readonly drawing?: RenderedView;
  /** The scenario that the view draws: its id, its title, the file it is from and its steps. */
  readonly steps?: ShownScenario & { readonly rows: readonly StepRow[] };
  readonly interfaceLines?: readonly string[];
  readonly names?: Record<string, string>;
  readonly labels?: Record<string, string>;
  readonly svg?: string;
  readonly error?: string;
}

const paths = {
  steps: 'M1 3h2m3 0h9M1 8h2m3 0h9M1 13h2m3 0h9',
  properties: 'M2 4h3m3 0h6M2 12h6m3 0h3M5 2h3v4H5zM8 10h3v4H8z',
  pin: 'M6 2h7v7l-2-2-3 3v3l-5-5h3l3-3zM5.5 10.5 2 14',
  reverse: 'M2 5h12l-3-3M14 11H2l3 3',
  add: 'M8 2v12M2 8h12',
  source: 'M6 4 2 8l4 4m4-8 4 4-4 4',
  guides: 'M8 1v14M2 3h12v4H2zM4 10h8v3H4z',
  grid: 'M1 5h14M1 11h14M5 1v14M11 1v14',
  plus: 'M2 8h12M8 2v12',
  minus: 'M2 8h12',
  fit: 'M1 6V1h5m4 0h5v5m0 4v5h-5m-4 0H1v-5M4 5h8v6H4z',
  undo: 'M6 3 2 7l4 4M2 7h8a4 4 0 0 1 4 4v2',
  redo: 'M10 3l4 4-4 4m4-4H6a4 4 0 0 0-4 4v2',
  svg: 'M6 4 2 8l4 4m4-8 4 4-4 4M9 2 7 14',
  png: 'M1 2h14v12H1zM1 12l4-4 3 3 3-4 4 5M6 5a1 1 0 1 0-2 0 1 1 0 0 0 2 0',
  pdf: 'M3 1h6l4 4v10H3zM9 1v4h4M5 8h6m-6 3h4',
  drawio: 'M1 1h5v5H1zM10 10h5v5h-5zM3.5 6v4a2.5 2.5 0 0 0 2.5 2.5h4',
  bpmn: 'M5 1h6v4H5zM1 11h5v4H1zM10 11h5v4h-5zM8 5v3M3.5 11V8h9v3',
  export: 'M8 11V1m-4 4 4-4 4 4M2 10v4h12v-4',
  close: 'M3 3l10 10M13 3 3 13',
  prev: 'M10 3 5 8l5 5',
  next: 'M6 3l5 5-5 5',
  check: 'M2 8l4 4 8-8',
  chevron: 'M3 6l5 5 5-5',
  layers: 'M1 5l7-4 7 4-7 4zM1 8l7 4 7-4M1 11l7 4 7-4',
};
/** The SVG of a toolbar icon. */
const icon = (name: keyof typeof paths) =>
  `<svg class="icon ${name}" aria-hidden="true" viewBox="0 0 16 16"><path d="${paths[name]}"/></svg>`;

/** Document text and the drawing arrive by message and are never interpolated into markup. */
export function previewHtml(
  nonce: string,
  cspSource: string,
  assets: string,
  wasm: string,
): string {
  // Use VS Code's CSP source for the scheme and host. Its concrete resource
  // host can contain a '+' which browsers reject in a CSP host expression.
  const coreSource = cspSource + new URL(wasm).pathname;
  const choices = (Object.keys(formats) as (keyof typeof formats)[])
    .map(
      (format) =>
        `<button data-format="${format}" aria-pressed="false">${icon(format)}${formats[format]}${icon('check')}</button>`,
    )
    .join('');
  return `<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; img-src data:; style-src ${cspSource} 'nonce-${nonce}'; connect-src ${coreSource}; script-src 'nonce-${nonce}' 'wasm-unsafe-eval';">
<meta name="viewport" content="width=device-width, initial-scale=1">
<link rel="stylesheet" href="${assets}/preview.css">
</head>
<body>
<header>
  <button id="view" disabled title="Switch or manage views">${icon('layers')}<span id="view-name"></span>${icon('chevron')}</button>
  <button id="source" disabled aria-label="Show source" title="Show source">${icon('source')}</button>
  <button id="add" disabled aria-label="Add Shape" title="Add Shape (Shift+A)">${icon('add')}<span>Add Shape</span></button>
  <button id="properties" disabled aria-label="Show Properties" aria-controls="panel" aria-expanded="false" title="Show Properties">${icon('properties')}<span>Properties</span></button>
  <button id="export" disabled aria-label="Export…" title="Export…">${icon('export')}<span>Export…</span></button>
</header>
<p id="error" role="alert"></p>
<div id="workspace">
<div id="start-diagram" hidden>
  <button id="first-shape">${icon('add')}Add your first shape</button>
  <button id="browse-examples">Open Example…</button>
</div>
<div id="canvas-root" data-wasm="${wasm}"></div>
<aside id="panel" aria-label="Inspector" hidden>
  <header>
    <strong id="panel-title">Properties</strong>
    <button id="inside" hidden aria-label="Open Inside">${icon('layers')}</button>
    <button id="reverse" hidden title="Reverse connection" aria-label="Reverse connection">${icon('reverse')}</button>
    <button id="pin" title="Pin Properties" aria-label="Pin Properties" aria-pressed="false">${icon('pin')}</button>
    <button id="hide" title="Close Properties" aria-label="Close Properties">${icon('close')}</button>
  </header>
  <p id="problems" role="alert"></p>
  <div id="prompt">Select a shape or connection to edit its properties.</div>
  <dd-inspector></dd-inspector>
  <dd-style-panel></dd-style-panel>
</aside>
<aside id="steps-panel" aria-label="Sequence Steps" hidden>
  <header>
    <strong id="steps-title">Sequence Steps</strong>
    <button id="hide-steps" title="Close Sequence Steps" aria-label="Close Sequence Steps">${icon('close')}</button>
  </header>
  <div id="scenario"></div>
  <dd-steps></dd-steps>
</aside>
</div>
<div class="tools" role="group" aria-label="Canvas controls" hidden>
  <button id="undo" aria-label="Undo" title="Undo">${icon('undo')}</button>
  <button id="redo" aria-label="Redo" title="Redo">${icon('redo')}</button>
  <button id="steps" hidden aria-label="Show Sequence Steps" aria-expanded="false" aria-controls="steps-panel" title="Show Sequence Steps">${icon('steps')}Steps</button>
  <span class="space"></span>
  <button id="guides" aria-label="Snap to guides" aria-pressed="false" title="Snap to guides">${icon('guides')}</button>
  <button id="grid" aria-label="Show grid" aria-pressed="false" title="Show grid and snap">${icon('grid')}</button>
  <select id="spacing" aria-label="Grid spacing" title="Grid spacing"></select>
  <button id="minus" aria-label="Zoom out" title="Zoom out">${icon('minus')}</button>
  <button id="actual" aria-label="Actual size" title="Actual size">100%</button>
  <button id="plus" aria-label="Zoom in" title="Zoom in">${icon('plus')}</button>
  <button id="fit" aria-label="Fit view" title="Fit view">${icon('fit')}</button>
</div>
<dialog aria-labelledby="heading">
  <header>
    ${icon('export')}<strong id="heading">Export diagram</strong>
    <span id="file"></span>
    <button id="close" aria-label="Close Export">${icon('close')}</button>
  </header>
  <main>
    <section>
      <div class="proof"><img id="proof" alt="Export preview"></div>
      <div class="pager">
        ${icon('layers')}<span id="page" aria-live="polite"></span>
        <div id="paging">
          <button id="prev" aria-label="Previous view">${icon('prev')}</button>
          <span id="position"></span>
          <button id="next" aria-label="Next view">${icon('next')}</button>
        </div>
      </div>
    </section>
    <div>
      <h3>Format</h3>
      <div class="formats" role="group" aria-label="Format">${choices}</div>
      <h3>Views</h3>
      <div class="scope" role="group" aria-label="Views">
        <button id="one" aria-pressed="true">Current view</button>
        <button id="all" aria-pressed="false">All views</button>
      </div>
      <div id="summary" aria-live="polite"></div>
    </div>
  </main>
  <p id="problem" role="alert"></p>
  <footer>
    <span id="target"></span>
    <button id="cancel">Cancel</button>
    <button id="save"></button>
  </footer>
</dialog>
<dialog id="examples" aria-labelledby="examples-heading">
  <header><strong id="examples-heading">Examples</strong>
    <button aria-label="Close Examples">${icon('close')}</button>
  </header>
  <div class="example-list"></div>
</dialog>
<dialog id="guide-dialog" aria-labelledby="guide-title">
  <header><strong id="guide-title">Mouse and keyboard</strong></header>
  <div class="gestures" tabindex="0" role="region" aria-label="Canvas controls"></div>
  <footer>
    <button class="shortcuts">Open Keyboard Shortcuts</button>
    <button class="close">Close</button>
  </footer>
</dialog>
<dialog id="share-dialog" aria-labelledby="share-title">
  <header><strong id="share-title">Share link</strong></header>
  <div class="share-body">
    <strong></strong>
    <p>Anyone with the link can read the entire source, including comments and unsaved edits.</p>
    <label>Diagram link<input type="text" readonly spellcheck="false"></label>
    <p role="alert"></p>
  </div>
  <footer>
    <button class="cancel">Cancel</button>
    <button class="copy-link">Copy Link</button>
  </footer>
</dialog>
<script nonce="${nonce}" src="${assets}/webview.js"></script>
</body>
</html>`;
}
