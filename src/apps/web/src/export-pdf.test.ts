// @vitest-environment happy-dom
import type { DiaDraw, PdfHost } from '@diadraw/wasm';
import { afterEach, expect, it, vi } from 'vitest';

const drawSvg = vi.hoisted(() => vi.fn());
vi.mock('./files', () => ({ drawSvg }));

afterEach(() => {
  vi.unstubAllGlobals();
  vi.resetModules();
  vi.resetAllMocks();
});

/** A core that asks for one picture. */
const core = () => ({
  exportPdf: vi.fn(async (_svgs: readonly string[], host: PdfHost) => {
    await host.draw({ svg: '<svg/>', width: 10, height: 10, scale: 4 });
    return new Uint8Array([1, 2, 3]);
  }),
});

it('fetches the font once, and again after a fetch that failed', async () => {
  const { exportPdf } = await import('./export-pdf');
  const getImageData = vi.fn();
  drawSvg.mockResolvedValue({ canvas: { width: 30, height: 30 }, ctx: { getImageData } });
  const fetch = vi
    .fn()
    .mockResolvedValueOnce(new Response('gone', { status: 404 }))
    .mockImplementation(async () => new Response(new Uint8Array([7])));
  vi.stubGlobal('fetch', fetch);
  const dd = core();
  const run = () => exportPdf(dd as unknown as DiaDraw, ['<svg/>']);
  await expect(run()).rejects.toThrow('404');
  const pdf = (await run()).blob;
  await run();
  expect(pdf.type).toBe('application/pdf');
  expect(pdf.size).toBe(3);
  expect(fetch).toHaveBeenCalledTimes(2);
  expect(dd.exportPdf.mock.calls[0]?.[1].inter).toEqual(new Uint8Array([7]));
});

it('goes on without a picture the browser cannot draw', async () => {
  const { exportPdf } = await import('./export-pdf');
  vi.stubGlobal('fetch', async () => new Response(new Uint8Array([7])));
  const pixels = { width: 40, height: 40 };
  const ctx = { getImageData: vi.fn(() => pixels) };
  drawSvg.mockResolvedValueOnce({ canvas: pixels, ctx });
  expect((await exportPdf(core() as unknown as DiaDraw, ['<svg/>'])).missed).toBe(0);
  expect(drawSvg).toHaveBeenCalledWith('<svg/>', 10, 10, 4);
  drawSvg.mockRejectedValueOnce(new Error('cannot be decoded'));
  const pdf = await exportPdf(core() as unknown as DiaDraw, ['<svg/>']);
  expect(pdf.missed).toBe(1);
  expect(pdf.blob.size).toBe(3);
});
