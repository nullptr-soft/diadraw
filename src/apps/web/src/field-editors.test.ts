import type { Element, Model, PaletteItem, Relationship } from '@diadraw/wasm';
import { describe, expect, it } from 'vitest';
import {
  CORNERS_KEY,
  LINE_STYLE_KEY,
  blockRows,
  blockText,
  fieldChoices,
  fontStyleBits,
  isColorKey,
  joinTags,
  multiplicityChoices,
  normalizedColor,
  setNamedColors,
  otherStyle,
  propertyRows,
  propertyText,
  selectorChoices,
  selectorTarget,
  splitTags,
  styleControlValue,
  styleKeyCovers,
  styleKeys,
  styleSetting,
  styleTarget,
  styleValue,
  TEXT_STYLE_KEY,
  withOtherStyle,
  withStyleSetting,
  withStyleValue,
} from './field-editors';

const element = (id: string, kind: string, extra: Partial<Element> = {}): Element =>
  ({ id, kind, name: id, tags: [], properties: {}, ...extra }) as Element;

describe('field choices', () => {
  it('offers built-ins, the libraries and what the model uses', () => {
    const model = {
      elements: {
        web: element('web', 'container', { tags: ['external', 'legacy'], classifiers: ['React'] }),
        q: element('q', 'quue'),
      },
      relationships: {
        'web->q': {
          id: 'web->q',
          tags: ['async'],
          classifiers: ['AMQP'],
        } as unknown as Relationship,
      },
      themes: [{ name: 'brand', extends: 'dark' }, { name: 'dark' }],
    } as unknown as Model;
    const palette = [
      { type: 'kind', ref: 'aws:lambda', label: 'Lambda', id: 'lambda', alias: 'aws' },
      { type: 'shape', ref: 'aws:s3', label: '', id: 's3', alias: 'aws' },
      // A shape that names its kind is a kind too, once when a kind has its name.
      { type: 'shape', ref: 'aws:queue', label: 'Queue', id: 'queue', alias: 'aws', kind: 'task' },
      {
        type: 'shape',
        ref: 'aws:lambda',
        label: 'Lambda',
        id: 'lambda',
        alias: 'aws',
        kind: 'aws:lambda',
      },
      { type: 'fragment', ref: 'aws:x', label: 'X', id: 'x', alias: 'aws' },
    ] as unknown as PaletteItem[];
    const c = fieldChoices(model, palette);
    expect(c.kinds[0]).toEqual({ value: 'person', label: 'person', group: '' });
    expect(c.kinds).toContainEqual({ value: 'aws:lambda', label: 'Lambda', group: 'aws' });
    expect(c.kinds.filter((k) => k.value === 'aws:lambda')).toHaveLength(1);
    expect(c.kinds).toContainEqual({ value: 'aws:queue', label: 'Queue', group: 'aws' });
    expect(c.shapes).toContainEqual({ value: 'aws:queue', label: 'Queue', group: 'aws' });
    expect(c.kinds.at(-1)).toEqual({ value: 'quue', label: 'quue', group: 'Used' });
    expect(c.shapes).toContainEqual({ value: 'aws:s3', label: 's3', group: 'aws' });
    expect(c.shapes.some((s) => s.value === 'aws:x')).toBe(false);
    expect(c.tags).toEqual(['async', 'external', 'legacy']);
    expect(c.classifiers).toEqual(['AMQP', 'React']);
    expect(c.themes.map((t) => t.value)).toEqual([
      'default',
      'dark',
      'mono',
      'ocean',
      'forest',
      'sunset',
      'lavender',
      'sand',
      'graphite',
      'pastel',
      'vivid',
      'contrast',
      'blueprint',
      'midnight',
      'aurora',
      'ember',
      'terminal',
      'drawio',
      'brand',
    ]);
    expect(c.themes.at(-1)!.group).toBe('Declared');
  });

  it("offers the multiplicities a line kind's library draws, for a kind standing for it too", () => {
    const model = {
      elements: {},
      relationships: {},
      kinds: [
        { name: 'fk', base: 'er:relates' },
        { name: 'strong', base: 'fk' },
        { name: 'weak', base: 'relationship' },
      ],
    } as unknown as Model;
    const multiplicities = [
      { value: '1', label: '1  exactly one' },
      { value: '0..*', label: '0..*  zero or more' },
    ];
    const c = fieldChoices(
      model,
      [],
      [
        { ref: 'er:relates', label: 'Relates', alias: 'er', multiplicities },
        { ref: 'er:subtype', label: 'Subtype', alias: 'er' },
      ],
    );
    const offered = multiplicities.map((m) => ({ ...m, group: '' }));
    expect(multiplicityChoices(c, 'er:relates')).toEqual(offered);
    expect(multiplicityChoices(c, 'fk')).toEqual(offered);
    expect(multiplicityChoices(c, 'strong')).toEqual(offered);
    expect(multiplicityChoices(c, 'er:subtype')).toEqual([]);
    expect(multiplicityChoices(c, 'weak')).toEqual([]);
    expect(multiplicityChoices(c, 'toString')).toEqual([]);
  });

  it('splits and joins tags', () => {
    expect(splitTags(' external,legacy , ,external')).toEqual(['external', 'legacy']);
    expect(splitTags('')).toEqual([]);
    expect(joinTags(['external', ' legacy ', ''])).toBe('external, legacy');
  });
});

describe('style editor', () => {
  it("offers a port's side, for ports only", () => {
    const keys = styleKeys('elements');
    const side = keys.find((k) => k.key === 'side')!;
    expect(side.section).toBe('Port');
    expect(side.choices?.map((c) => c.value)).toEqual(['', 'north', 'south', 'east', 'west']);
    expect(keys.filter((k) => k.portOnly).map((k) => k.key)).toEqual(['side', 'labelAt']);
  });

  it("offers where a port's name and a line's label go", () => {
    const name = styleKeys('elements').find((k) => k.key === 'labelAt')!;
    expect(name.section).toBe('Port');
    expect(name.choices?.map((c) => c.value)).toEqual(['', 'inside']);
    const position = styleKeys('relationships').find((k) => k.key === 'labelAt')!;
    expect(position.section).toBe('Label');
    expect(position.choices?.map((c) => c.value)).toEqual(['', 'start', 'middle', 'end']);
  });

  it("offers a body's fill under Fill, for shapes with a body only", () => {
    const keys = styleKeys('elements');
    expect(keys.filter((k) => k.bodyOnly).map((k) => k.key)).toEqual(['bodyFill']);
    const at = keys.findIndex((k) => k.key === 'bodyFill');
    expect(keys[at - 1]!.key).toBe('fill');
    expect(keys[at]!.control).toBe('color');
  });

  it('sets and removes keys in place', () => {
    const style = 'fill=#dae8fc;stroke=#6c8ebf;rounded=1';
    expect(styleValue(style, 'stroke')).toBe('#6c8ebf');
    expect(styleValue(style, 'dashed')).toBeUndefined();
    expect(withStyleValue(style, 'stroke', '#000000')).toBe(
      'fill=#dae8fc;stroke=#000000;rounded=1',
    );
    expect(withStyleValue(style, 'dashed', '1')).toBe(`${style};dashed=1`);
    expect(withStyleValue(style, 'fill', undefined)).toBe('stroke=#6c8ebf;rounded=1');
    expect(withStyleValue('', 'fill', '#ffffff')).toBe('fill=#ffffff');
    expect(withStyleValue('fill=#fff;;', 'fill', '#fff')).toBe('fill=#fff;;');
    expect(withStyleValue('fill=#fff;;', 'dashed', undefined)).toBe('fill=#fff;;');
  });

  it('removes a key when its control is back at the default', () => {
    const key = (name: string) => styleKeys('elements').find((k) => k.key === name)!;
    expect(styleSetting(key('rounded'), '0')).toBeUndefined();
    expect(styleSetting(key('rounded'), '1')).toBe('1');
    expect(styleSetting(key('align'), '')).toBeUndefined();
    expect(styleSetting(key('align'), 'left')).toBe('left');
    expect(styleSetting(key('fontStyle'), '0')).toBeUndefined();
    expect(styleSetting(key('fill'), '')).toBeUndefined();
    expect(styleSetting(key('fontSize'), '14')).toBe('14');
    const endFill = styleKeys('relationships').find((k) => k.key === 'endFill')!;
    expect(styleSetting(endFill, '1')).toBeUndefined();
    expect(styleSetting(endFill, '0')).toBe('0');
  });

  it('keeps the keys without a control in Other', () => {
    const style = 'fill=#dae8fc;shadow=1;stroke=#6c8ebf;whiteSpace=wrap';
    expect(otherStyle(style, 'elements')).toBe('shadow=1;whiteSpace=wrap');
    expect(withOtherStyle(style, 'elements', 'shadow=1;whiteSpace=wrap')).toBe(style);
    expect(withOtherStyle(style, 'elements', 'whiteSpace=wrap ; shadow=1')).toBe(style);
    expect(withOtherStyle(style, 'elements', 'shadow=0')).toBe(
      'fill=#dae8fc;stroke=#6c8ebf;shadow=0',
    );
    expect(withOtherStyle(style, 'elements', '')).toBe('fill=#dae8fc;stroke=#6c8ebf');
    expect(withOtherStyle('fill=#fff', 'elements', 'fill=#000;glass=1')).toBe('fill=#000;glass=1');
    expect(
      otherStyle('endArrow=open;edgeStyle=orthogonalEdgeStyle;jettySize=auto', 'relationships'),
    ).toBe('jettySize=auto');
    expect(otherStyle('endArrow=open', 'elements')).toBe('endArrow=open');
  });

  it('reads colours and font styles', () => {
    expect(normalizedColor('#ABC')).toBe('#aabbcc');
    expect(normalizedColor(' #DAE8FC ')).toBe('#dae8fc');
    expect(normalizedColor('none')).toBeUndefined();
    expect(normalizedColor('#12345')).toBeUndefined();
    expect(normalizedColor('#ggg')).toBeUndefined();
    setNamedColors({ forestgreen: '#228b22' });
    expect(normalizedColor(' ForestGreen ')).toBe('#228b22');
    expect(normalizedColor('forrestgreen')).toBeUndefined();
    setNamedColors({});
    expect(fontStyleBits('5')).toBe(5);
    expect(fontStyleBits('bold')).toBe(0);
    expect(fontStyleBits('')).toBe(0);
  });

  it('picks the corners and the routing from pop-ups of their own', () => {
    const edge = styleKeys('relationships');
    const corners = edge.find((k) => k.key === CORNERS_KEY)!;
    expect(edge.some((k) => k.key === 'curved')).toBe(false);
    expect(withStyleSetting('stroke=#c00', corners, 'curved')).toBe('stroke=#c00;curved=1');
    expect(withStyleSetting('rounded=1', corners, 'curved')).toBe('curved=1');
    expect(withStyleSetting('curved=1;rounded=1', corners, 'rounded')).toBe('rounded=1');
    expect(withStyleSetting('stroke=#c00;curved=1', corners, '')).toBe('stroke=#c00');
    expect(styleControlValue('stroke=#c00', corners)).toBeUndefined();
    expect(styleControlValue('rounded=1', corners)).toBe('rounded');
    expect(styleControlValue('rounded=1;curved=1', corners)).toBe('curved');
    expect(otherStyle('curved=1;rounded=1;shadow=1', 'relationships')).toBe('shadow=1');
    expect(edge.find((k) => k.key === 'edgeStyle')!.choices!.map((c) => c.value)).toEqual([
      '',
      'none',
      'perpendicular',
      'orthogonalEdgeStyle',
    ]);
  });

  it('picks the line style from one pop-up and lists the ends', () => {
    const edge = styleKeys('relationships');
    for (const target of ['elements', 'relationships'] as const) {
      const keys = styleKeys(target);
      expect(keys.some((k) => k.key === 'dashed' || k.key === 'dashPattern')).toBe(false);
      expect(keys.find((k) => k.key === LINE_STYLE_KEY)!.choices!.map((c) => c.label)).toEqual([
        'Solid',
        'Dashed',
        'Dotted',
        'Short dashes',
        'Long dashes',
        'Dash and dot',
        'Dash and two dots',
      ]);
    }
    const line = edge.find((k) => k.key === LINE_STYLE_KEY)!;
    expect(withStyleSetting('stroke=#c00', line, '1 3')).toBe(
      'stroke=#c00;dashed=1;dashPattern=1 3',
    );
    expect(withStyleSetting('dashed=1;dashPattern=1 3', line, '8 3 1 3')).toBe(
      'dashed=1;dashPattern=8 3 1 3',
    );
    expect(withStyleSetting('dashed=1;dashPattern=1 3', line, 'dashed')).toBe('dashed=1');
    expect(withStyleSetting('stroke=#c00', line, 'dashed')).toBe('stroke=#c00;dashed=1');
    expect(withStyleSetting('stroke=#c00;dashed=1;dashPattern=1 3', line, '')).toBe('stroke=#c00');
    expect(withStyleSetting('dashed=0', line, '')).toBe('');
    expect(styleControlValue('stroke=#c00', line)).toBeUndefined();
    expect(styleControlValue('dashed=0;dashPattern=1 3', line)).toBeUndefined();
    expect(styleControlValue('dashed=1', line)).toBe('dashed');
    expect(styleControlValue('dashPattern=1 3;dashed=1', line)).toBe('1 3');
    expect(styleControlValue('stroke=#c00', edge.find((k) => k.key === 'stroke')!)).toBe('#c00');
    expect(otherStyle('dashed=1;dashPattern=1 3;shadow=1', 'elements')).toBe('shadow=1');
    const end = edge.find((k) => k.key === 'endArrow')!;
    expect(end.choices!.filter((c) => c.group === "Crow's foot").map((c) => c.value)).toEqual([
      'ERone',
      'ERmandOne',
      'ERzeroToOne',
      'ERmany',
      'ERoneToMany',
      'ERzeroToMany',
    ]);
  });

  it('has well-formed keys', () => {
    for (const target of ['elements', 'relationships'] as const) {
      for (const k of styleKeys(target)) {
        expect(k.label, k.key).not.toBe('');
        expect(k.section, k.key).not.toBe('');
        if (k.control === 'choice') {
          expect(k.choices!.length, k.key).toBeGreaterThanOrEqual(2);
          expect(k.choices![0]!.value, k.key).toBe('');
        }
        if (k.control === 'number') {
          expect(k.min!, k.key).toBeLessThan(k.max!);
        }
        if (k.control === 'flag') {
          expect(['0', '1'], k.key).toContain(k.fallback);
        }
      }
    }
  });
});

describe('the look of a decoration', () => {
  const key = (target: Parameters<typeof styleKeys>[0], name: string) =>
    styleKeys(target).find((k) => k.key === name)!;

  it('is dashed by default for a box and an arrow, and solid is written', () => {
    for (const target of ['box', 'arrow'] as const) {
      const line = key(target, LINE_STYLE_KEY);
      const offered = line.choices!.map((c) => c.label);
      expect(offered.slice(0, 2)).toEqual(['Default (dashed)', 'Solid']);
      expect(offered).not.toContain('Dashed');
      expect(withStyleSetting('fill=red', line, 'solid')).toBe('fill=red;dashed=0');
      expect(withStyleSetting('dashed=0', line, '1 3')).toBe('dashPattern=1 3');
      expect(withStyleSetting('dashPattern=1 3', line, 'solid')).toBe('dashed=0');
      expect(withStyleSetting('dashed=0', line, '')).toBe('');
      const shown = ['', 'dashed=0', 'dashed=1', 'dashPattern=1 3', 'dashed=0;dashPattern=1 3'];
      expect(shown.map((style) => styleControlValue(style, line))).toEqual([
        undefined,
        'solid',
        undefined,
        '1 3',
        'solid',
      ]);
    }
    const note = key('note', LINE_STYLE_KEY);
    expect(withStyleSetting('', note, '1 3')).toBe('dashed=1;dashPattern=1 3');
    expect(withStyleSetting('dashed=1', note, '')).toBe('');
  });

  it('has rounded corners by default for a box alone', () => {
    expect(withStyleSetting('', key('box', 'rounded'), '0')).toBe('rounded=0');
    expect(withStyleSetting('rounded=0', key('box', 'rounded'), '1')).toBe('');
    expect(withStyleSetting('', key('legend', 'rounded'), '1')).toBe('rounded=1');
    expect(key('note', 'rounded')).toBeUndefined();
  });

  it('says bold and italic by themselves, and the rest as a fontStyle', () => {
    const style = key('note', TEXT_STYLE_KEY);
    expect(withStyleSetting('fill=red', style, '3')).toBe('fill=red;bold=1;italic=1');
    expect(withStyleSetting('bold=1', style, '5')).toBe('bold=1;fontStyle=4');
    expect(withStyleSetting('bold=1;fontStyle=4', style, '4')).toBe('fontStyle=4');
    expect(withStyleSetting('bold=1;fontStyle=4', style, '0')).toBe('');
    // Bits of a fontStyle count too: struck through (8) stays, and bold moves to its own key.
    expect(styleControlValue('fontStyle=9', style)).toBe('9');
    expect(withStyleSetting('fontStyle=9', style, '9')).toBe('fontStyle=8;bold=1');
    expect(styleControlValue('italic=1', style)).toBe('2');
    expect(styleControlValue('fill=red', style)).toBeUndefined();
    expect(styleKeyCovers(style, 'italic')).toBe(true);
  });

  it('is asked for by the name of the kind', () => {
    expect(['relationships', 'elements', 'legend', 'toString', ''].map(styleTarget)).toEqual([
      'relationships',
      'elements',
      'legend',
      'elements',
      'elements',
    ]);
  });
});

describe('properties', () => {
  it('reads rows as the field is read', () => {
    expect(propertyRows(' owner = Ann \n\ntier=1\nflag\n=orphan\nowner=Bob')).toEqual([
      ['owner', 'Bob'],
      ['tier', '1'],
      ['flag', ''],
    ]);
    expect(propertyRows('')).toEqual([]);
    expect(propertyRows('url=https://x?a=b')).toEqual([['url', 'https://x?a=b']]);
  });

  it('writes one line per row', () => {
    expect(
      propertyText([
        ['owner', 'Ann'],
        ['', 'dropped'],
        ['a=b', 'two\nlines'],
        [' tier ', ' 1 '],
      ]),
    ).toBe('owner=Ann\na_b=two lines\ntier=1');
    expect(propertyText([])).toBe('');
    expect(propertyText(propertyRows('owner=Ann\ntier=1'))).toBe('owner=Ann\ntier=1');
  });
});

describe('style blocks', () => {
  it('split at the first colon outside quotes', () => {
    const rows = blockRows('container: fill=#438dd5\n\n  tag "a:b" :dashed=1\nrelationship\n');
    expect(rows).toEqual([
      { selector: 'container', style: 'fill=#438dd5' },
      { selector: 'tag "a:b"', style: 'dashed=1' },
      { selector: 'relationship', style: '' },
    ]);
    expect(blockText(rows)).toBe('container: fill=#438dd5\ntag "a:b": dashed=1\nrelationship: ');
    expect(
      blockText([
        { selector: '', style: 'fill=#fff' },
        { selector: 'person', style: 'fill=#08427b;fontColor=#ffffff' },
      ]),
    ).toBe('person: fill=#08427b;fontColor=#ffffff');
    // A block just added is written once it has a key; one read from the text is written without.
    expect(
      blockText([
        { selector: 'relationship', style: '', fresh: true },
        { selector: 'person', style: '' },
      ]),
    ).toBe('person: ');
    expect(blockText([{ selector: 'relationship', style: 'dashed=1', fresh: true }])).toBe(
      'relationship: dashed=1',
    );
  });

  it('know what they style', () => {
    expect(selectorTarget('relationship')).toBe('relationships');
    expect(selectorTarget(' relationship tag "async"')).toBe('relationships');
    expect(selectorTarget('relationships')).toBe('elements');
    expect(selectorTarget('tag "external"')).toBe('elements');
    expect(selectorTarget('*')).toBe('elements');
    const c = fieldChoices(undefined);
    expect(
      selectorChoices({
        ...c,
        kinds: [{ value: 'container', label: '', group: '' }],
        relationshipKinds: [{ value: 'async', label: '', group: '' }],
        tags: ['a"b', 'two\nlines'],
      }),
    ).toEqual([
      '*',
      'relationship',
      'container',
      'relationship async',
      'tag "a\\"b"',
      'tag "two\\nlines"',
      'relationship tag "a\\"b"',
      'relationship tag "two\\nlines"',
    ]);
    expect(isColorKey('background')).toBe(true);
    expect(isColorKey('fontFamily')).toBe(false);
  });
});
