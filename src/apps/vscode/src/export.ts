import type { DiaDraw, Session } from '@diadraw/wasm';
import { PDFDocument } from 'pdf-lib';
import type { Format } from './export-plan';

/**
 * `text` for a VS Code notification, which would turn a name from the document written
 * `[label](command:…)` into a link that runs the command: a zero-width space keeps it text.
 */
export function plainMessage(text: string): string {
  return text.replaceAll('](', ']\u200b(');
}

/**
 * Snapshot every page before yielding to the webview or a file picker. `note` hears what the
 * format leaves out.
 */
export async function exportFiles(
  dd: DiaDraw,
  session: Session,
  views: readonly string[],
  format: Format,
  rasterize: (svg: string) => Promise<Uint8Array>,
  note: (text: string) => void = () => {},
): Promise<Uint8Array[]> {
  if (format === 'drawio' || format === 'bpmn') {
    const { model } = session.state();
    const pages = views.map((view) => session.exportPage(view));
    const xml =
      format === 'drawio' ? dd.exportDrawio(model, pages, note) : dd.exportBpmn(model, pages);
    return [Buffer.from(xml)];
  }
  const pages = views.map((view) => session.exportSvg(view));
  if (format === 'svg') {
    return pages.map((svg) => Buffer.from(svg));
  }
  // Rasterize one page at a time to bound canvas memory.
  if (format === 'png') {
    const images = [];
    for (const svg of pages) {
      images.push(await rasterize(svg));
    }
    return images;
  }
  const pdf = await PDFDocument.create();
  for (const svg of pages) {
    const image = await pdf.embedPng(await rasterize(svg));
    // The preview draws at 2x. Convert CSS pixels (96 dpi) to PDF points (72 dpi).
    const { width, height } = image.scale(72 / 192);
    pdf.addPage([width, height]).drawImage(image, { width, height });
    await image.embed();
  }
  return [await pdf.save()];
}
