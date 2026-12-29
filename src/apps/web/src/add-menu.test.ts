import type { Model } from '@diadraw/wasm';
import { describe, expect, it } from 'vitest';
import {
  ANNOTATE_KINDS,
  annotateIconSvg,
  annotateSource,
  iconSource,
  iconSvg,
  insideView,
} from './add-menu';

const model = (parts: Partial<Model>): Model =>
  ({ elements: {}, relationships: {}, groups: {}, views: {}, ...parts }) as Model;

describe('Add panel icons', () => {
  const view = (content: string, nodes = { icon: { x: 10, y: 20, width: 120, height: 60 } }) => ({
    content,
    nodes,
  });

  it('crops the picture to the element with room for its stroke', () => {
    const svg = iconSvg(view('<g data-id="icon"><rect width="120" height="60"/></g>'));
    expect(svg).toContain('viewBox="8 18 124 64"');
    expect(svg).toContain('<g data-id="icon">');
  });

  it("leaves out the page background, not the element's own rects", () => {
    const svg = iconSvg(
      view(
        '<defs></defs><rect class="dd-background" width="200" height="100" fill="#fff"/><rect data-id="icon" width="1" height="1"/>',
      ),
    );
    expect(svg).not.toContain('width="200"');
    expect(svg).toContain('<rect data-id="icon"');
  });

  it('has nothing for an element that was not drawn', () => {
    expect(iconSvg(view('', {} as never))).toBeUndefined();
  });

  it('writes one unnamed element of the kind', () => {
    expect(iconSource('database')).toBe('model {\n  icon = database ""\n}\n');
  });
});

describe('Annotate icons', () => {
  it('writes each decoration in a view of its own, a legend with an element to list', () => {
    expect(annotateSource('note')).toBe('view icon {\n  note "Note" at 0, 0\n}\n');
    expect(annotateSource('box')).toContain('box "Box" at 0, 0 size 72, 44');
    expect(annotateSource('legend')).toContain('  include a\n  legend\n');
    expect(ANNOTATE_KINDS).toEqual(['note', 'text', 'box', 'legend']);
  });

  it("crops the picture to the decoration's box, without the page background", () => {
    const svg = annotateIconSvg({
      content: '<rect class="dd-background" width="500" height="300"/><g data-decoration="0"/>',
      decorations: [{ box: { x: 10, y: 20, width: 100, height: 40 } }],
    });
    expect(svg).toContain('viewBox="8 18 104 44"');
    expect(svg).not.toContain('dd-background');
    expect(annotateIconSvg({ content: '', decorations: [] })).toBeUndefined();
  });
});

describe('Open Inside', () => {
  const views = (...list: { id: string; scope?: string }[]) =>
    Object.fromEntries(
      list.map((v) => [v.id, { include: [], exclude: [], ...v }]),
    ) as unknown as Model['views'];

  it('picks the view of the element when there is one', () => {
    const m = model({ views: views({ id: 'main' }, { id: 'sub', scope: 'post' }) });
    expect(insideView(m, 'post')).toEqual({ view: 'sub', exists: true });
  });

  it('names a new view after the element, numbered when taken', () => {
    expect(insideView(model({ views: views({ id: 'main' }) }), 'app.post')).toEqual({
      view: 'post',
      exists: false,
    });
    const m = model({ views: views({ id: 'post' }, { id: 'post2' }) });
    expect(insideView(m, 'post')).toEqual({ view: 'post3', exists: false });
    expect(insideView(model({}), 'default')).toEqual({ view: 'default2', exists: false });
    const scenario = model({
      views: views({ id: 'main' }),
      scenarios: [{ id: 'pay', name: 'Pay', steps: [] }],
    } as unknown as Partial<Model>);
    expect(insideView(scenario, 'sub.pay')).toEqual({ view: 'pay2', exists: false });
  });
});
