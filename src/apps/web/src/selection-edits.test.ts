import { describe, expect, it } from 'vitest';
import type { Model, View, Relationship } from '@diadraw/wasm';
import {
  copyShapes,
  pasteShapes,
  reverseLine,
  fixes,
  selectedOnceUngrouped,
} from './selection-edits';
import { styleOrigins } from './style-fields';

const view: View = {
  id: 'main',
  include: ['service'],
  exclude: [],
  layout: { algorithm: 'layered', direction: 'down' },
  hints: [],
};
const line: Relationship = {
  id: 'call',
  source: { element: 'service.a' },
  target: { element: 'service.b' },
  bidirectional: false,
  sourceEnd: { role: 'client' },
  targetEnd: { role: 'server' },
  label: 'calls',
  tags: [],
  properties: {},
};
const base = { kind: 'process', tags: [], properties: {} };
const model: Model = {
  elements: {
    service: { ...base, id: 'service', name: 'Service' },
    'service.a': { ...base, id: 'service.a', parent: 'service', name: 'A' },
    'service.b': { ...base, id: 'service.b', parent: 'service', name: 'B' },
  },
  groups: {},
  relationships: { call: line },
  views: { main: view },
  styles: [
    { target: 'elements', kind: 'service', style: { strokeWidth: '2' } },
    { target: 'elements', kind: 'process', style: { fill: '#334455' } },
  ],
};

describe('Canvas edits', () => {
  it('leaves what was right in the dissolved groups selected', () => {
    const [a, b] = [model.elements['service.a']!, model.elements['service.b']!];
    const grouped: Model = {
      ...model,
      elements: {
        ...model.elements,
        'service.a': { ...a, group: 'service/G' },
        'service.b': { ...b, group: 'service/G/Inner' },
      },
    };
    const selected = { elements: ['service'], relationships: ['call'], decorations: [0] };
    expect(selectedOnceUngrouped(grouped, { ...selected, groups: ['service/G'] })).toEqual({
      elements: ['service', 'service.a'],
      relationships: ['call'],
      decorations: [0],
    });
  });

  it('copies a subtree and its internal lines once, without reusing ids', () => {
    const copy = copyShapes(model, ['service', 'service.a']);
    const { selection, operations, show } = pasteShapes(model, view, copy);
    expect(selection).toEqual(['service_2']);
    expect(show).toEqual({ view: 'main', elements: ['service_2'] });
    expect(operations.filter((op) => op.type === 'addElement')).toHaveLength(3);
    expect(operations).toContainEqual({
      type: 'addStyleRule',
      rule: { target: 'elements', kind: 'service_2', style: { strokeWidth: '2' } },
    });
    expect(operations.find((op) => op.type === 'addRelationship')).toMatchObject({
      relationship: { source: { element: 'service_2.a' }, target: { element: 'service_2.b' } },
    });
  });

  it('shows the copies of what the view lists inside a copied shape', () => {
    const listed = { ...view, include: ['service', 'service.b'] };
    const { selection, show } = pasteShapes(model, listed, copyShapes(model, ['service']));
    expect(selection).toEqual(['service_2']);
    expect(show.elements).toEqual(['service_2', 'service_2.b']);
  });

  it('names a copied line whose look is a block of its own', () => {
    const styled: Model = {
      ...model,
      styles: [{ target: 'elements', kind: 'call', style: { labelAt: '-0.5' } }],
    };
    const { operations } = pasteShapes(styled, view, copyShapes(styled, ['service']));
    const added = operations.find((op) => op.type === 'addRelationship');
    expect(added).toMatchObject({ relationship: { id: 'a_b' } });
    expect(added).not.toHaveProperty('relationship.style');
    expect(operations).toContainEqual({
      type: 'addStyleRule',
      rule: { target: 'elements', kind: 'a_b', style: { labelAt: '-0.5' } },
    });
  });

  it('leaves lines to unselected shapes behind', () => {
    expect(copyShapes(model, ['service.a']).lines).toEqual([]);
  });

  it('keeps roles with their elements when reversing a line', () => {
    expect(reverseLine(line)).toMatchObject({
      type: 'batch',
      operations: [
        { type: 'reconnectRelationship', source: line.target, target: line.source },
        {
          type: 'updateRelationship',
          relationship: { label: 'calls', sourceEnd: line.targetEnd, targetEnd: line.sourceEnd },
        },
      ],
    });
  });

  it('distinguishes kind styling from an active view theme', () => {
    const origins = styleOrigins(
      { ...model, views: { main: { ...view, theme: 'dark' } } },
      model.elements.service!,
      'main',
    );
    expect(origins).toMatchObject({ default: 'View', fill: 'Kind' });
    expect(origins.strokeWidth).toBeUndefined();
  });
});

describe('Quick fix', () => {
  const text = 'a -> stok';
  const diagnostic = {
    from: 5,
    to: 9,
    line: 1,
    column: 6,
    severity: 'error' as const,
    message: 'Unknown element "stok"',
  };
  it('offers nearby identifiers only at the erroneous reference', () => {
    const names = ['stock', 'stop', 'orders'];
    expect(fixes(text, 4, [diagnostic], names)).toBeUndefined();
    const result = fixes(text, 9, [diagnostic], names);
    expect(result?.choices.map((c) => c.name)).toEqual(['stock', 'stop']);
    expect(result).toMatchObject({ word: 'stok', from: 5, to: 9 });
    expect(fixes(text, 5, [], names)).toBeUndefined();
  });
});
