import type { KindDef, Model } from '@diadraw/wasm';
import { describe, expect, it } from 'vitest';
import { fieldChoices } from './field-editors';
import type { KindFields } from './kind-fields';
import { kindChoices, kindFields, kindOperation } from './kind-fields';

const MODEL = {
  elements: {},
  relationships: {},
  views: {},
  kinds: [
    {
      name: 'phase',
      base: 'process',
      shape: 'rounded',
      style: { fill: '#fff', bold: '' },
      compartments: ['risk', { name: 'owner', title: 'Owned by', placement: 'corner' }],
    },
    { name: 'flow', base: 'relationship' },
    { name: 'bold-flow', base: 'flow', importedFrom: '/w/house.draw' },
    { name: 'plain' },
    { name: 'a', base: 'b' },
    { name: 'b', base: 'a' },
  ],
} as unknown as Model;

const CHOICES = fieldChoices(MODEL);
const [PHASE] = kindFields(MODEL, CHOICES) as [KindFields];

describe('kindFields', () => {
  it('reads every part of the declared kinds, and which of them are for lines', () => {
    expect(PHASE).toEqual({
      name: 'phase',
      base: 'process',
      shape: 'rounded',
      style: 'fill=#fff;bold',
      compartments: [{ name: 'risk' }, { name: 'owner', title: 'Owned by', placement: 'corner' }],
      lines: false,
      declaredIn: '',
    });
    const all = kindFields(MODEL, CHOICES);
    expect(all.filter((k) => k.lines).map((k) => k.name)).toEqual(['flow', 'bold-flow']);
    expect(all.find((k) => k.name === 'bold-flow')!.declaredIn).toBe('/w/house.draw');
    expect(all.find((k) => k.name === 'plain')!.base).toBe('');
    expect(kindFields({ ...MODEL, kinds: undefined } as unknown as Model, CHOICES)).toEqual([]);
  });

  it('suggests built-in, declared and line kinds to build on', () => {
    const { bases, lineBases, shapes } = kindChoices(CHOICES);
    for (const base of ['process', 'note', 'relationship', 'phase', 'flow']) {
      expect(bases.filter((b) => b === base)).toEqual([base]);
    }
    expect(lineBases).toContain('flow');
    expect(lineBases).not.toContain('phase');
    expect(shapes).toContain('hexagon');
  });
});

describe('kindOperation', () => {
  it('writes only what the fields say', () => {
    const fields = { ...PHASE, name: ' stage ', base: '', shape: '', style: '', compartments: [] };
    expect(kindOperation(undefined, { name: undefined, fields })).toEqual({
      type: 'addKind',
      kind: { name: 'stage' },
    });
    expect(kindOperation(PHASE, { name: 'phase', fields: undefined })).toEqual({
      type: 'removeKind',
      name: 'phase',
    });
  });

  it('keeps the order of the look', () => {
    const fields = { ...PHASE, style: 'bold;stroke=#000;fill=#eee' };
    const update = kindOperation(PHASE, { name: 'phase', fields }) as { kind: KindDef };
    expect(Object.keys(update.kind.style!)).toEqual(['fill', 'bold', 'stroke']);
    const same = { ...PHASE, style: 'bold;fill=#fff' };
    expect(kindOperation(PHASE, { name: 'phase', fields: same })).toBeUndefined();
  });

  it('renames, updates, does both at once, or nothing', () => {
    expect(kindOperation(PHASE, { name: 'phase', fields: { ...PHASE } })).toBeUndefined();
    const rename = { type: 'renameKind', name: 'phase', to: 'stage' };
    expect(kindOperation(PHASE, { name: 'phase', fields: { ...PHASE, name: 'stage' } })).toEqual(
      rename,
    );
    const update = kindOperation(PHASE, { name: 'phase', fields: { ...PHASE, shape: 'hexagon' } });
    expect(update).toEqual({
      type: 'updateKind',
      kind: {
        name: 'phase',
        base: 'process',
        shape: 'hexagon',
        style: { fill: '#fff', bold: '' },
        compartments: PHASE.compartments,
      },
    });
    expect(
      kindOperation(PHASE, { name: 'phase', fields: { ...PHASE, name: 'stage', base: 'system' } }),
    ).toMatchObject({
      type: 'batch',
      operations: [rename, { type: 'updateKind', kind: { name: 'stage', base: 'system' } }],
    });
  });
});
