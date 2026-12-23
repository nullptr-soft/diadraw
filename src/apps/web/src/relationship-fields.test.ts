import type { Relationship } from '@diadraw/wasm';
import { describe, expect, it } from 'vitest';
import {
  END_CHOICES,
  applyRelationshipFields,
  isName,
  relationshipFieldsOf,
  relationshipTitle,
} from './relationship-fields';

const writes: Relationship = {
  id: 'shop.web->shop.db',
  source: { element: 'shop.web' },
  target: { element: 'shop.db.sql' },
  label: 'writes',
  classifiers: ['JDBC'],
  bidirectional: false,
  tags: ['a', 'b'],
  properties: { pool: '8' },
  style: { stroke: '#c00' },
};

describe('relationship inspector fields', () => {
  it('round-trips a relationship unchanged, without a name for a derived id', () => {
    const fields = relationshipFieldsOf(writes);
    expect(fields.name).toBe('');
    expect(fields.arrow).toBe('->');
    expect(applyRelationshipFields(writes, fields)).toEqual({
      relationship: writes,
      name: undefined,
    });
  });

  it('shows an explicit id as the name and in the title', () => {
    const named = { ...writes, id: 'persist' };
    expect(relationshipFieldsOf(named).name).toBe('persist');
    expect(relationshipTitle(named)).toBe('persist = shop.web -> shop.db.sql');
    expect(relationshipTitle(writes)).toBe('shop.web -> shop.db.sql');
    expect(
      relationshipTitle({
        ...writes,
        id: 'rule->enrol',
        source: { element: 'rule' },
        target: { element: '', relationship: 'enrol' },
      }),
    ).toBe('rule -> enrol');
  });

  it('reads what was typed: arrows, trimmed text, cleared optional fields', () => {
    const { relationship, name } = applyRelationshipFields(writes, {
      ...relationshipFieldsOf(writes),
      label: '  ',
      classifiers: ' R2DBC, async ',
      arrow: '<->',
      name: ' persist ',
      tags: 'a, , c ',
      style: '',
      props: 'pool = 16\n\nretries=3',
    });
    expect(name).toBe('persist');
    expect(relationship.id).toBe(writes.id);
    expect(relationship.label).toBeUndefined();
    expect(relationship.classifiers).toEqual(['R2DBC', 'async']);
    expect(relationship.bidirectional).toBe(true);
    expect(relationship.kind).toBeUndefined();
    expect(relationship.tags).toEqual(['a', 'c']);
    expect(relationship.style).toBeUndefined();
    expect(relationship.properties).toEqual({ pool: '16', retries: '3' });

    const inherits = applyRelationshipFields(writes, {
      ...relationshipFieldsOf(writes),
      kind: ' uml:inherits ',
    });
    expect(inherits.relationship.kind).toBe('uml:inherits');
    expect(inherits.relationship.bidirectional).toBe(false);
    expect(relationshipTitle(inherits.relationship)).toBe('shop.web -[uml:inherits]-> shop.db.sql');
    expect(relationshipTitle({ ...writes, kind: 'async' })).toBe('shop.web ->> shop.db.sql');
    expect(relationshipTitle({ ...writes, kind: 'async', bidirectional: true })).toBe(
      'shop.web <-[async]-> shop.db.sql',
    );
  });

  it('keeps a classifier with a comma whole while its field is left alone', () => {
    const spring: Relationship = { ...writes, classifiers: ['Java, Spring MVC'] };
    expect(
      applyRelationshipFields(spring, { ...relationshipFieldsOf(spring), label: 'uses' })
        .relationship.classifiers,
    ).toEqual(['Java, Spring MVC']);
  });

  it('knows names from derived ids', () => {
    expect(isName('calls')).toBe(true);
    expect(isName('_x2')).toBe(true);
    expect(isName('a->b')).toBe(false);
    expect(isName('2fast')).toBe(false);
    expect(isName('')).toBe(false);
  });
});

describe('end fields', () => {
  it('shows each end and reads it back trimmed, an empty end as none', () => {
    const owns: Relationship = { ...writes, sourceEnd: { multiplicity: '1' } };
    const fields = relationshipFieldsOf(owns);
    expect(fields.sourceMultiplicity).toBe('1');
    expect(fields.targetMultiplicity).toBe('');
    expect(fields.sourceRole).toBe('');
    const { relationship } = applyRelationshipFields(owns, {
      ...fields,
      sourceMultiplicity: ' ',
      targetMultiplicity: ' 0..* ',
      targetRole: ' items ',
    });
    expect('sourceEnd' in relationship).toBe(false);
    expect(relationship.targetEnd).toEqual({ multiplicity: '0..*', role: 'items' });
  });

  it("keeps an end's other facts", () => {
    const whole: Relationship = { ...writes, sourceEnd: { aggregation: 'composite', owned: true } };
    const { relationship } = applyRelationshipFields(whole, {
      ...relationshipFieldsOf(whole),
      sourceRole: 'whole',
    });
    expect(relationship.sourceEnd).toEqual({
      aggregation: 'composite',
      owned: true,
      role: 'whole',
    });
  });
});

describe('end facts', () => {
  it('shows every fact and writes each one picked', () => {
    const shown = relationshipFieldsOf({
      ...writes,
      sourceEnd: { navigable: false, aggregation: 'shared', owned: true, qualifiers: ['a', 'b'] },
    });
    expect(shown.sourceNavigable).toBe('not navigable');
    expect(shown.sourceAggregation).toBe('shared');
    expect(shown.sourceOwned).toBe('owned');
    expect(shown.sourceQualifiers).toBe('a\nb');
    expect(shown.targetNavigable).toBe('');

    const { relationship } = applyRelationshipFields(writes, {
      ...relationshipFieldsOf(writes),
      sourceAggregation: 'composite',
      sourceQualifiers: ' id: UUID \n\n kind ',
      targetNavigable: 'navigable',
      targetOwned: 'owned',
    });
    expect(relationship.sourceEnd).toEqual({
      aggregation: 'composite',
      qualifiers: ['id: UUID', 'kind'],
    });
    expect(relationship.targetEnd).toEqual({ navigable: true, owned: true });
  });

  it("leaves the line's groups and kind facts as written", () => {
    const identifying: Relationship = {
      ...writes,
      in: ['g'],
      facts: [{ name: 'identifying', values: ['true'] }],
      sourceEnd: { multiplicity: '1' },
    };
    const { relationship } = applyRelationshipFields(identifying, {
      ...relationshipFieldsOf(identifying),
      sourceAggregation: 'composite',
      targetOwned: 'owned',
    });
    expect(relationship.in).toEqual(['g']);
    expect(relationship.facts).toEqual([{ name: 'identifying', values: ['true'] }]);
    expect(relationship.sourceEnd).toEqual({ multiplicity: '1', aggregation: 'composite' });
    expect(relationship.targetEnd).toEqual({ owned: true });
  });

  it('takes a fact away when its pop-up goes back to the first value', () => {
    const whole: Relationship = {
      ...writes,
      sourceEnd: { navigable: true, aggregation: 'composite', owned: true, qualifiers: ['id'] },
    };
    const { relationship } = applyRelationshipFields(whole, {
      ...relationshipFieldsOf(whole),
      sourceNavigable: '',
      sourceAggregation: '',
      sourceOwned: '',
      sourceQualifiers: '',
    });
    expect('sourceEnd' in relationship).toBe(false);
  });

  it('leaves a fact as written for a value its pop-up does not offer', () => {
    const shared: Relationship = {
      ...writes,
      sourceEnd: { aggregation: 'shared', navigable: true },
    };
    const { relationship } = applyRelationshipFields(shared, {
      ...relationshipFieldsOf(shared),
      sourceAggregation: 'diamond',
      sourceNavigable: 'sometimes',
      sourceOwned: 'yes',
    });
    expect(relationship.sourceEnd).toEqual({ aggregation: 'shared', navigable: true });
  });

  it('offers the unsaid value first', () => {
    for (const choices of Object.values(END_CHOICES)) {
      expect(choices[0].value).toBe('');
    }
  });
});

describe('end fields left as they were', () => {
  it('keep an end with blanks around it', () => {
    const padded: Relationship = { ...writes, sourceEnd: { multiplicity: ' 1', role: ' r ' } };
    const { relationship } = applyRelationshipFields(padded, {
      ...relationshipFieldsOf(padded),
      label: 'reads',
    });
    expect(relationship).toEqual({ ...padded, label: 'reads' });
  });
});

describe('a relationship facts field', () => {
  it('shows and reads the facts of a line', () => {
    const flow: Relationship = {
      ...writes,
      facts: [{ name: 'condition', values: ['paid'], valueKind: 'text' }],
    };
    expect(relationshipFieldsOf(flow).facts).toBe('condition "paid"');
    expect(applyRelationshipFields(flow, relationshipFieldsOf(flow)).relationship).toEqual(flow);
    const typed = { ...relationshipFieldsOf(flow), facts: 'condition "paid"\ndefault true' };
    expect(applyRelationshipFields(flow, typed).relationship.facts).toEqual([
      { name: 'condition', values: ['paid'], valueKind: 'text' },
      { name: 'default', values: ['true'] },
    ]);
  });
});

describe('groups field', () => {
  it('shows the groups of a line and reads them back', () => {
    const fields = relationshipFieldsOf(writes);
    expect(fields.in).toBe('');
    const { relationship } = applyRelationshipFields(writes, { ...fields, in: 'cancellable' });
    expect(relationship.in).toEqual(['cancellable']);
    expect(relationshipFieldsOf(relationship).in).toBe('cancellable');
  });
});
