/** Writes a PDF: the core draws the pages, and the browser what the core cannot. */
import type { DiaDraw, PdfPicture } from '@diadraw/wasm';
// The core embeds the glyphs a document uses from this file; it reads no WOFF2, which the app's
// own faces are. Fetched on the first export only.
import interUrl from '../../../../assets/fonts/Inter.ttc?url';
import { drawSvg } from './files';

let inter: Promise<Uint8Array> | undefined;

/** Loads the font that PDFs are set in. Throws when it can't be loaded. */
async function fetchInter(): Promise<Uint8Array> {
  const response = await fetch(interUrl, { signal: AbortSignal.timeout(60_000) });
  if (!response.ok) {
    throw new Error(`the font could not be loaded (${response.status})`);
  }
  return new Uint8Array(await response.arrayBuffer());
}

/** Inter's four faces. A fetch that failed is tried again on the next export. */
function loadInter(): Promise<Uint8Array> {
  inter ??= fetchInter().catch((error: unknown) => {
    inter = undefined;
    throw error;
  });
  return inter;
}

/** A PDF, and how much of it was drawn more simply. */
export interface PdfExport {
  readonly blob: Blob;
  /** Pictures the browser could not draw, which the core drew more simply. */
  readonly missed: number;
}

/** One PDF with a page for each of `svgs`, the size of its drawing. */
export async function exportPdf(dd: DiaDraw, svgs: readonly string[]): Promise<PdfExport> {
  let missed = 0;
  const draw = async ({ svg, width, height, scale }: PdfPicture) => {
    try {
      const { canvas, ctx } = await drawSvg(svg, width, height, scale);
      return ctx.getImageData(0, 0, canvas.width, canvas.height);
    } catch {
      // One picture the browser cannot read is no reason to lose the document.
      missed++;
      return undefined;
    }
  };
  const bytes = await dd.exportPdf(svgs, { inter: await loadInter(), draw });
  return { blob: new Blob([bytes], { type: 'application/pdf' }), missed };
}
