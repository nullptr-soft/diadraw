import type { Model, PaletteItem } from '@diadraw/wasm';
import { describe, expect, it } from 'vitest';
import { addSections, insideView } from './add-menu';

const kind = (library: string, id: string, label: string, category: string): PaletteItem => ({
  type: 'kind',
  alias: library,
  library,
  id,
  ref: `${library}.${id}`,
  label,
  category,
  keywords: [],
});

const model = (parts: Partial<Model>): Model =>
  ({ elements: {}, relationships: {}, groups: {}, views: {}, ...parts }) as Model;

describe('Add menu', () => {
  it('lists the er kinds by category after the flowchart and uml ones', () => {
    const sections = addSections([
      kind('er', 'entity', 'Entity', 'Entities and relationships'),
      kind('er', 'attribute', 'Attribute', 'Attributes'),
      kind('flowchart', 'data', 'Data', 'Data and media'),
      kind('er', 'category', 'Category set', 'Subtypes'),
      kind('uml', 'class', 'Class', 'Classifiers'),
    ]);
    expect(sections.map((s) => s.label)).toEqual([
      'Flowchart · Data and media',
      'UML · Classifiers',
      'ER · Entities and relationships',
      'ER · Attributes',
      'ER · Subtypes',
    ]);
    expect(sections[3]!.entries).toEqual([{ value: 'er:attribute', label: 'Attribute' }]);
  });

  it('lists the flowchart and uml kinds by category, in palette order, and nothing else', () => {
    const sections = addSections([
      kind('flowchart', 'predefined', 'Predefined process', 'Operations'),
      kind('uml', 'class', 'Class', 'Classifiers'),
      kind('bpmn', 'task', 'Task', 'Activities'),
      kind('flowchart', 'data', 'Data', 'Data and media'),
      kind('uml', 'initial', 'Initial node', 'Control nodes'),
      kind('flowchart', 'delay', 'Delay', 'Operations'),
      kind('uml', 'datatype', 'Data type', 'Classifiers'),
      { ...kind('flowchart', 'x', 'X', 'Operations'), type: 'shape' },
    ]);
    expect(sections).toEqual([
      {
        label: 'Flowchart · Operations',
        entries: [
          { value: 'flowchart:predefined', label: 'Predefined process' },
          { value: 'flowchart:delay', label: 'Delay' },
        ],
      },
      {
        label: 'Flowchart · Data and media',
        entries: [{ value: 'flowchart:data', label: 'Data' }],
      },
      {
        label: 'UML · Classifiers',
        entries: [
          { value: 'uml:class', label: 'Class' },
          { value: 'uml:datatype', label: 'Data type' },
        ],
      },
      {
        label: 'UML · Control nodes',
        entries: [{ value: 'uml:initial', label: 'Initial node' }],
      },
    ]);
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
