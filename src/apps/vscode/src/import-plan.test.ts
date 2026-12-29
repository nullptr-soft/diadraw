import { readFileSync } from 'node:fs';
import { beforeAll, expect, it } from 'vitest';
import { type DiaDraw, loadDiaDraw } from '@diadraw/wasm';
import { convertDiagram, importIssues, isImportFormat } from './import-plan';

let dd: DiaDraw;
beforeAll(async () => {
  dd = await loadDiaDraw();
});
const bytes = (text: string) => new TextEncoder().encode(text);

it('converts Mermaid and reports the original location of unsupported interactions', () => {
  const { source, report } = convertDiagram(
    dd,
    bytes('flowchart LR\n  a[Start] --> b{Ok?}\n  click a callback\n'),
    'shop.mmd',
    true,
  );
  expect(source).toContain('Start');
  expect(importIssues(report)).toContainEqual({
    row: 2,
    warning: true,
    message: expect.stringContaining('click'),
  });
  expect(importIssues({ dropped: [{ message: 'Dropped' }], notes: ['Note'] })).toEqual([
    { row: 0, warning: true, message: 'Dropped' },
    { row: 0, warning: false, message: 'Note' },
  ]);
});

it('leaves out every draw.io property, the id too, when asked to', () => {
  const input = bytes(
    '<mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/><mxCell id="box" value="Box" style="rounded=1;fillColor=#ff0000;" vertex="1" parent="1"><mxGeometry x="10" y="20" width="100" height="80" as="geometry"/></mxCell></root></mxGraphModel>',
  );
  expect(convertDiagram(dd, input, 'box.drawio', true).source).toContain('drawio.style');
  const { source } = convertDiagram(dd, input, 'box.xml', false);
  expect(source).toContain('theme drawio');
  expect(source).not.toContain('drawio.');
});

it.each(['diagrams_from-ochre-to-online.drawio.png', 'diagrams_flowchart.drawio.svg'])(
  'reads the embedded diagram in %s',
  (name) => {
    const input = readFileSync(
      new URL('../../../../corpus/drawio/drawio-diagrams/' + name, import.meta.url),
    );
    const result = convertDiagram(dd, input, name, true);
    expect(Object.keys(result.model.elements).length).toBeGreaterThan(1);
    expect(result.source).toContain('drawio.id');
  },
);

it.each([
  'fixtures/shop.puml',
  'fixtures/bank.dsl',
  'bpmn/bpmn-miwg_bpmn-miwg-test-suite/Reference/A.1.0.bpmn',
])('converts %s into editable source', (file) => {
  const input = readFileSync(new URL('../../../../corpus/' + file, import.meta.url));
  const { source } = convertDiagram(dd, input, file.split('/').pop()!, true);
  expect(Object.keys(dd.parse(source).model.elements).length).toBeGreaterThan(0);
});

it.each([
  [
    'risk.dmn',
    '<definitions xmlns="https://www.omg.org/spec/DMN/20191111/MODEL/"><decision id="risk" name="Risk"/></definitions>',
    'Risk',
  ],
  [
    'claim.cmmn',
    '<definitions xmlns="http://www.omg.org/spec/CMMN/20151109/MODEL"><case id="c"><casePlanModel id="p"><planItem id="step" definitionRef="t"/><humanTask id="t" name="Review"/></casePlanModel></case></definitions>',
    'Review',
  ],
] as const)('converts %s', (file, xml, label) => {
  expect(convertDiagram(dd, bytes(xml), file, true).source).toContain(label);
});

it('rejects invalid format names and unsupported data', () => {
  expect(isImportFormat('Mermaid')).toBe(true);
  expect(isImportFormat('toString')).toBe(false);
  expect(isImportFormat({})).toBe(false);
  expect(() => convertDiagram(dd, bytes('not a diagram'), 'bad.xml', false)).toThrow();
});
