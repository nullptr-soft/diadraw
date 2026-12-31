import { loadDiaDraw } from '@diadraw/wasm';
import { PDFDocument } from 'pdf-lib';
import { describe, expect, it, vi } from 'vitest';
import { exportFiles, plainMessage } from './export';
import { exportPlan, isFormat } from './export-plan';

const text = `model {
  a = process "First"
  b = process "Second"
}
view One { include a }
view Two { include b }
`;
const views = ['One', 'Two'];

describe('export destinations', () => {
  it('only accepts the five format keys', () => {
    expect(['svg', 'png', 'pdf', 'drawio', 'bpmn'].every(isFormat)).toBe(true);
    expect(['constructor', null, 'exe', '__proto__'].some(isFormat)).toBe(false);
  });

  it('keeps pages together for document formats and separates images', () => {
    for (const format of ['pdf', 'drawio', 'bpmn'] as const) {
      expect(exportPlan('shop.draw', views, format).names).toEqual(['shop.' + format]);
    }
    expect(exportPlan('shop.draw', ['Two'], 'svg').names).toEqual(['shop-Two.svg']);
    expect(exportPlan('shop.draw', views, 'png').names).toEqual(['shop-One.png', 'shop-Two.png']);
  });

  it('keeps view names inside the chosen folder and resolves collisions', () => {
    const { names } = exportPlan('shop.draw', ['a/b', 'A_b', 'a_b-2', '../outside'], 'svg');
    expect(names).toEqual([
      'shop-a_b.svg',
      'shop-A_b-2.svg',
      'shop-a_b-2-2.svg',
      'shop-.._outside.svg',
    ]);
  });
});

describe('export files', () => {
  it('uses the unsaved session and writes the selected pages in order', async () => {
    const dd = await loadDiaDraw();
    const session = dd.createSession('');
    const raster = vi.fn();
    try {
      session.setSource(text);
      const svg = await exportFiles(dd, session, views, 'svg', raster);
      expect(svg.map((bytes) => Buffer.from(bytes).toString())).toEqual(
        views.map((v) => session.exportSvg(v)),
      );
      expect(svg[0]?.toString()).toContain('First');
      expect(svg[1]?.toString()).toContain('Second');
      const [drawio] = await exportFiles(dd, session, views, 'drawio', raster);
      expect(drawio?.toString().match(/<diagram\b/g)).toHaveLength(2);
      const [bpmn] = await exportFiles(dd, session, views, 'bpmn', raster);
      expect(bpmn?.toString().match(/<bpmndi:BPMNDiagram\b/g)).toHaveLength(2);
      expect(raster).not.toHaveBeenCalled();
    } finally {
      session.dispose();
    }
  });

  it('says what a draw.io file leaves out, and nothing for the other formats', async () => {
    const dd = await loadDiaDraw();
    const session = dd.createSession(
      'import "uml"\nmodel {\n  shop = uml:component "Shop" provided "IOrders" {\n    cart = uml:component "Cart"\n  }\n}\nview main {\n  include *\n}\n',
    );
    try {
      for (const [format, count] of [
        ['drawio', 1],
        ['bpmn', 0],
        ['svg', 0],
      ] as const) {
        const note = vi.fn();
        await exportFiles(dd, session, ['main'], format, vi.fn(), note);
        expect(note).toHaveBeenCalledTimes(count);
      }
    } finally {
      session.dispose();
    }
  });

  it('keeps a name from the document from becoming a link in a notification', () => {
    const text = plainMessage('left out of "[Fix](command:evil)"');
    expect(text).not.toContain('](');
    expect(text.replaceAll('\u200b', '')).toBe('left out of "[Fix](command:evil)"');
  });

  it('exports PNG per view and creates a readable multi-page PDF', async () => {
    const dd = await loadDiaDraw();
    const session = dd.createSession(text);
    const png = Buffer.from(
      'iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMCAO+jRZkAAAAASUVORK5CYII=',
      'base64',
    );
    const raster = vi.fn(async (_svg: string) => png);
    try {
      expect(await exportFiles(dd, session, views, 'png', raster)).toEqual([png, png]);
      expect(raster.mock.calls.map(([svg]) => svg)).toEqual(views.map((v) => session.exportSvg(v)));
      const [pdf] = await exportFiles(dd, session, views, 'pdf', raster);
      const doc = await PDFDocument.load(pdf!);
      expect(doc.getPageCount()).toBe(2);
      expect(doc.getPage(0).getWidth()).toBe(72 / 192);
      raster.mockRejectedValueOnce(new Error('Image failed'));
      await expect(exportFiles(dd, session, views, 'pdf', raster)).rejects.toThrow('Image failed');
    } finally {
      session.dispose();
    }
  });
});
