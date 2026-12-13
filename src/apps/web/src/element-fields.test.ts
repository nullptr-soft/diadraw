import type { Element } from '@diadraw/wasm';
import { describe, expect, it } from 'vitest';
import {
  applyFields,
  compartmentsFromText,
  compartmentsProblem,
  factValue,
  factsProblem,
  fieldsOf,
  parseStyleText,
  printStyleText,
  withFact,
} from './element-fields';

const db: Element = {
  id: 'shop.db',
  kind: 'container',
  name: 'Orders',
  parent: 'shop',
  classifiers: ['entity', 'Postgres'],
  tags: ['a', 'b'],
  properties: { owner: 'Ann' },
  style: { fill: '#eee' },
};

describe('inspector fields', () => {
  it('shows and takes a named line in the on field', () => {
    const enrolment: Element = {
      id: 'enrolment',
      kind: 'uml:class',
      name: 'Enrolment',
      tags: [],
      properties: {},
      onRelationship: 'enrol',
    };
    expect(fieldsOf(enrolment).on).toBe('enrol');
    expect(applyFields(enrolment, fieldsOf(enrolment))).toEqual(enrolment);
    const isLine = (name: string) => name === 'takes';
    expect(
      applyFields(enrolment, { ...fieldsOf(enrolment), on: 'takes' }, isLine).onRelationship,
    ).toBe('takes');
    const onElement = applyFields(enrolment, { ...fieldsOf(enrolment), on: 'student' }, isLine);
    expect(onElement.on).toBe('student');
    expect(onElement.onRelationship).toBeUndefined();
    expect(
      applyFields(enrolment, { ...fieldsOf(enrolment), on: '' }, isLine).onRelationship,
    ).toBeUndefined();
  });

  it('shows the last part of the id, which the fields do not apply', () => {
    expect(fieldsOf(db).id).toBe('db');
    expect(applyFields(db, { ...fieldsOf(db), id: 'orders' })).toEqual(db);
  });

  it('round-trips an element unchanged', () => {
    expect(applyFields(db, fieldsOf(db))).toEqual(db);
  });

  it('reads what was typed, trimming and dropping empty optional fields', () => {
    const updated = applyFields(db, {
      ...fieldsOf(db),
      kind: ' database ',
      classifiers: ' , ',
      shape: 'cylinder',
      tags: 'a, , c ',
      props: 'owner = Bob\n\ntier=1',
    });
    expect(updated).toEqual({
      ...db,
      kind: 'database',
      classifiers: undefined,
      shape: 'cylinder',
      tags: ['a', 'c'],
      properties: { owner: 'Bob', tier: '1' },
    });
    expect('classifiers' in updated).toBe(false);
    expect(updated.parent).toBe('shop');
  });

  it('keeps a classifier with a comma whole while its field is left alone', () => {
    const spring: Element = { ...db, classifiers: ['Java, Spring MVC'] };
    expect(applyFields(spring, { ...fieldsOf(spring), name: 'Orders DB' }).classifiers).toEqual([
      'Java, Spring MVC',
    ]);
    expect(
      applyFields(spring, { ...fieldsOf(spring), classifiers: 'Java, Spring' }).classifiers,
    ).toEqual(['Java', 'Spring']);
  });

  it('falls back to the identifier for an empty name', () => {
    expect(applyFields(db, { ...fieldsOf(db), name: ' ' }).name).toBe('db');
  });

  it('keeps an empty style, which still draws the element as its own shape', () => {
    const styled = { ...db, style: {} };
    expect(applyFields(styled, fieldsOf(styled)).style).toEqual({});
    expect('style' in applyFields(db, { ...fieldsOf(db), style: '' })).toBe(false);
  });

  it('reads and writes styles as inline style text', () => {
    expect(parseStyleText('fill=#fff;dashed;;rounded=1')).toEqual({
      fill: '#fff',
      dashed: '',
      rounded: '1',
    });
    expect(printStyleText({ fill: '#fff', dashed: '' })).toBe('fill=#fff;dashed');
  });
});

describe('compartment and attachment fields', () => {
  const { parent: _parent, ...topLevel } = db;
  const order: Element = {
    ...topLevel,
    id: 'Order',
    kind: 'uml:class',
    compartments: [{ name: 'attribute', lines: ['+ id: Int'] }],
    on: 'shop',
  };

  it('shows the lines one per line, each its word first, and the full id it is attached to', () => {
    const fields = fieldsOf(order);
    expect(fields.compartments).toBe('attribute + id: Int');
    expect(fields.on).toBe('shop');
    expect(applyFields(order, fields)).toEqual(order);
  });

  it('reads one line each, its first word its compartment, and drops what was emptied', () => {
    const updated = applyFields(order, {
      ...fieldsOf(order),
      compartments: ' attribute + id: Int \n\nmethod   + pay()\nattribute + total: Money\nslot',
      on: '  ',
    });
    expect(updated.compartments).toEqual([
      { name: 'attribute', lines: ['+ id: Int', '+ total: Money'] },
      { name: 'method', lines: ['+ pay()'] },
      { name: 'slot', lines: [''] },
    ]);
    expect('on' in updated).toBe(false);
    const bare = applyFields(order, { ...fieldsOf(order), compartments: '\n ' });
    expect('compartments' in bare).toBe(false);
  });

  it('says when a line starts with a word no compartment can have', () => {
    expect(compartmentsFromText('attribute x\ntag y')).toEqual([
      { name: 'attribute', lines: ['x'] },
      { name: 'tag', lines: ['y'] },
    ]);
    expect(compartmentsProblem(compartmentsFromText('attribute x\nmethod y()'))).toBeUndefined();
    expect(compartmentsProblem(compartmentsFromText('tag y'))).toMatch(
      /"tag" cannot name a compartment/,
    );
    expect(compartmentsProblem(compartmentsFromText('+ id: Int'))).toMatch(/"\+" cannot name/);
  });
});

describe('compartment fields left as they were', () => {
  it('keep lines a field cannot show apart: empty, padded or with a line break', () => {
    const odd: Element = {
      ...db,
      compartments: [
        { name: 'attribute', lines: ['', '  padded', 'a\nb'] },
        { name: 'method', lines: ['m()'] },
      ],
    };
    expect(applyFields(odd, { ...fieldsOf(odd), name: 'Renamed' })).toEqual({
      ...odd,
      name: 'Renamed',
    });
  });
});

describe('the facts field', () => {
  const deal: Element = {
    ...db,
    facts: [
      { name: 'party', values: ['shop.buyer', 'shop.seller'], valueKind: 'element' },
      { name: 'note', values: ['say "hi"'], valueKind: 'text' },
      { name: 'loop', values: ['standard'] },
    ],
  };

  it('shows one clause per line, a text in quotes, an element by its full id', () => {
    expect(fieldsOf(deal).facts).toBe(
      'party shop.buyer\nparty shop.seller\nnote "say \\"hi\\""\nloop standard',
    );
    expect(fieldsOf(db).facts).toBe('');
    expect(applyFields(deal, fieldsOf(deal))).toEqual(deal);
  });

  it('reads the lines back: an element stays one, a quoted value is a text', () => {
    const updated = applyFields(deal, {
      ...fieldsOf(deal),
      facts:
        'party shop.buyer\n  loop  none \nnote "bye"\nwhen "now"\ncount 3\nparty shop.x\nempty',
    });
    expect(updated.facts).toEqual([
      { name: 'party', values: ['shop.buyer', 'shop.x'], valueKind: 'element' },
      { name: 'loop', values: ['none'] },
      { name: 'note', values: ['bye'], valueKind: 'text' },
      { name: 'when', values: ['now'], valueKind: 'text' },
      { name: 'count', values: ['3'] },
    ]);
    expect('facts' in applyFields(deal, { ...fieldsOf(deal), facts: ' ' })).toBe(false);
  });

  it('says when a line has no value', () => {
    expect(factsProblem('loop none\nempty')).toBe('Give "empty" a value: empty value');
    expect(factsProblem('loop none')).toBeUndefined();
  });
});

describe('groups field', () => {
  it('shows the groups comma-separated and reads them back, an empty field as none', () => {
    const bill: Element = { ...db, in: ['finance', 'cancellable'] };
    const fields = fieldsOf(bill);
    expect(fields.in).toBe('finance, cancellable');
    expect(applyFields(bill, fields)).toEqual(bill);
    expect(applyFields(bill, { ...fields, in: ' finance ,europe' }).in).toEqual([
      'finance',
      'europe',
    ]);
    expect('in' in applyFields(bill, { ...fields, in: ' ' })).toBe(false);
  });
});

describe("a fact's picker", () => {
  it("sets the fact's line, as the native apps do", () => {
    expect(withFact('', 'of', 'bank.api')).toBe('of bank.api');
    expect(withFact('of bank.web', 'of', 'bank.api')).toBe('of bank.api');
    expect(withFact('note "x"\n  of bank.web\nof bank.db\n\nother 1', 'of', 'bank.api')).toBe(
      'note "x"\nof bank.api\nother 1',
    );
    expect(withFact('note "x"', 'of', 'bank.api')).toBe('note "x"\nof bank.api');
    // Unsaid: its lines go.
    expect(withFact('of bank.web\nnote "x"\nof bank.db', 'of', '')).toBe('note "x"');
    // A fact whose name starts another's is not it.
    expect(withFact('offset 2', 'of', 'a')).toBe('offset 2\nof a');
  });

  it('reads what the field says of the fact', () => {
    expect(factValue('offset 2\n of  bank.api \n', 'of')).toBe('bank.api');
    expect(factValue('offset 2', 'of')).toBe('');
  });
});
