import type { Session } from '@diadraw/wasm';
import { renderState } from './diagram';

export interface Slide {
  view: string | undefined;
  index: number;
  count: number;
  svg?: string;
  error?: string;
}

/** Keep the view by name as edits reorder the document. Render only the current slide. */
export class Presentation {
  private views: readonly string[] = [];

  constructor(
    private readonly session: Session,
    private view: string | undefined,
  ) {}

  render(): Slide {
    const { view, views, svg, error } = renderState(this.session, this.view);
    this.views = views;
    this.view = view;
    return {
      view,
      index: view === undefined ? 0 : views.indexOf(view) + 1,
      count: views.length,
      ...(svg && { svg }),
      ...(error && { error }),
    };
  }

  step(direction: unknown): Slide | undefined {
    if ((direction !== 1 && direction !== -1) || this.views.length < 2 || !this.view) {
      return;
    }
    const at = this.views.indexOf(this.view);
    this.view = this.views[(at + direction + this.views.length) % this.views.length];
    return this.render();
  }
}

export function presentationHtml(nonce: string, cspSource: string, assets: string) {
  return `<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; img-src data:; style-src ${cspSource}; script-src 'nonce-${nonce}';">
<meta name="viewport" content="width=device-width, initial-scale=1">
<link rel="stylesheet" href="${assets}/presentation.css">
</head>
<body>
<main>
  <img hidden alt="" draggable="false">
  <p role="alert"></p>
</main>
<nav aria-label="Presentation">
  <button id="back" title="Previous view (←)" aria-label="Previous view" disabled>‹</button>
  <span aria-live="polite" aria-atomic="true"><strong></strong><small></small></span>
  <button id="forward" title="Next view (→)" aria-label="Next view" disabled>›</button>
  <button id="exit" title="End presentation (Esc)">Exit <kbd>Esc</kbd></button>
</nav>
<script nonce="${nonce}" src="${assets}/presentation-webview.js"></script>
</body>
</html>`;
}
