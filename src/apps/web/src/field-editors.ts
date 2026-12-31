import type { Decoration, Model, PaletteItem, RelationshipKindItem } from '@diadraw/wasm';
import { quote } from './element-fields';
import { BUILT_IN_THEMES } from './style-fields';

// What the inspector's controls need beyond the fields themselves: the choices its pickers offer
// and the keys of the visual style editor. The fields stay text, so a control writes the same
// string a person could have typed.

// ── Choices ──────────────────────────────────────────────────────────────────────────────────

/** One entry of a picker. */
export interface Choice {
  /** What the field is set to: `container`, `cylinder`, `aws:lambda`. */
  readonly value: string;
  /** What the picker shows; the value itself for built-in kinds and shapes. */
  readonly label: string;
  /** Built-in entries have none; a library's entries have its alias, to group them under. */
  readonly group: string;
}

/** What the fields of an item can be set to in this document. */
export interface FieldChoices {
  /** The built-in kinds, the libraries' (`alias:kind`), the declared ones, then kinds only the model uses. */
  readonly kinds: readonly Choice[];
  /** The base shapes, then the libraries' (`alias:shape`). */
  readonly shapes: readonly Choice[];
  /** Every tag used on an element or a relationship, sorted, without repeats. */
  readonly tags: readonly string[];
  /** Every classifier used on an element or a relationship, sorted, without repeats. */
  readonly classifiers: readonly string[];
  /** The built-in themes, then the ones the document declares (group `Declared`). */
  readonly themes: readonly Choice[];
  /**
   * The kinds a relationship can have: `async`, the libraries' (`alias:kind`), the document's
   * relationship kinds (group `Declared`), then others relationships use (group `Used`).
   */
  readonly relationshipKinds: readonly Choice[];
  /**
   * The multiplicities a line's ends offer, by its kind: those its library draws in their own way
   * (`endArrows`: er:relates' crow's feet), for a library's kind and a declared kind standing for
   * one. Other kinds offer none.
   */
  readonly endMultiplicities: Readonly<Record<string, readonly Choice[]>>;
}

/** What an end of a line of `kind` offers as its multiplicity; empty for none. */
export function multiplicityChoices(choices: FieldChoices, kind: string): readonly Choice[] {
  return Object.hasOwn(choices.endMultiplicities, kind) ? choices.endMultiplicities[kind]! : [];
}

/** Whether a declared kind is a relationship kind: its bases come down to `relationship` or `async`. */
function isRelationshipKind(model: Model | undefined, name: string): boolean {
  const kinds = model?.kinds ?? [];
  for (let n = 0; n <= kinds.length; n++) {
    if (name === 'async') {
      return true;
    }
    const def = kinds.find((k) => k.name === name);
    if (!def?.base) {
      return false;
    }
    if (def.base === 'relationship') {
      return true;
    }
    name = def.base;
  }
  return false;
}

/** The built-in element kinds, in the order a picker lists them. UML's and BPMN's are their libraries'. */
export const BUILTIN_KINDS: readonly string[] = [
  'person',
  'system',
  'container',
  'component',
  'database',
  'queue',
  'process',
  'decision',
  'start',
  'end',
  'group',
  'port',
];

/** The base shapes `shape` takes (docs/dsl/freeform.md). */
export const BASE_SHAPES: readonly string[] =
  'rect rounded ellipse circle rhombus triangle hexagon octagon cylinder parallelogram trapezoid document cloud actor person note card step arrow process stadium cube swimlane folder queue interface text image invisible bar frame module lifeline port delay display stored internal tape drum documents papertape manualinput manual merge extract collate sort offline parallel bracket cardfile looplimit table row category arc pushpin'.split(
    ' ',
  );

/** These values as choices, each shown as it is. */
const plain = (values: readonly string[]): Choice[] =>
  values.map((v) => ({ value: v, label: v, group: '' }));

/** The choices for a document's inspector: built-in, its libraries' (`palette`) and its own. */
export function fieldChoices(
  model: Model | undefined,
  palette: readonly PaletteItem[] = [],
  relationshipKindItems: readonly RelationshipKindItem[] = [],
): FieldChoices {
  const kinds = plain(BUILTIN_KINDS);
  const shapes = plain(BASE_SHAPES);
  const libraryKinds = new Set(palette.filter((p) => p.type === 'kind').map((p) => p.ref));
  for (const item of palette) {
    const choice = { value: item.ref, label: item.label || item.id, group: item.alias };
    // A shape that says which kind it draws is a kind too (`team.store "Orders"`), once when a
    // kind has its name.
    if (item.type === 'shape' && item.kind && !libraryKinds.has(item.ref)) {
      kinds.push(choice);
    }
    if (item.type === 'kind') {
      kinds.push(choice);
    } else if (item.type === 'shape' || item.type === 'composite') {
      shapes.push(choice);
    }
  }
  const tags = new Set<string>();
  const classifiers = new Set<string>();
  const known = new Set(kinds.map((k) => k.value));
  const relationshipKinds: Choice[] = [{ value: 'async', label: 'Asynchronous', group: '' }];
  const endMultiplicities: Record<string, readonly Choice[]> = {};
  for (const k of relationshipKindItems) {
    relationshipKinds.push({ value: k.ref, label: k.label, group: k.alias });
    if (k.multiplicities?.length) {
      endMultiplicities[k.ref] = k.multiplicities.map((m) => ({ ...m, group: '' }));
    }
  }
  // A declared kind standing for a library's (`kind fk = er:relates`) offers its multiplicities.
  const declared = model?.kinds ?? [];
  for (const k of declared) {
    let base: string | undefined = k.base;
    for (let n = 0; base && n <= declared.length; n++) {
      if (Object.hasOwn(endMultiplicities, base)) {
        endMultiplicities[k.name] ??= endMultiplicities[base]!;
        break;
      }
      base = declared.find((d) => d.name === base)?.base;
    }
  }
  const knownLines = new Set(relationshipKinds.map((k) => k.value));
  // The kinds the document declares (`kind state = process { … }`), a relationship kind's
  // (`kind weak = relationship { … }`) apart.
  for (const k of model?.kinds ?? []) {
    const relationship = isRelationshipKind(model, k.name);
    const seen = relationship ? knownLines : known;
    if (seen.has(k.name)) {
      continue;
    }
    seen.add(k.name);
    (relationship ? relationshipKinds : kinds).push({
      value: k.name,
      label: k.name,
      group: 'Declared',
    });
  }
  for (const e of Object.values(model?.elements ?? {})) {
    for (const t of e.tags) {
      tags.add(t);
    }
    for (const c of e.classifiers ?? []) {
      classifiers.add(c);
    }
    // A kind no entry has (a typo, or a library not loaded), so the picker still shows it.
    if (e.kind && !known.has(e.kind)) {
      known.add(e.kind);
      kinds.push({ value: e.kind, label: e.kind, group: 'Used' });
    }
  }
  for (const r of Object.values(model?.relationships ?? {})) {
    if (r.kind && !knownLines.has(r.kind)) {
      knownLines.add(r.kind);
      relationshipKinds.push({ value: r.kind, label: r.kind, group: 'Used' });
    }
    for (const t of r.tags) {
      tags.add(t);
    }
    for (const c of r.classifiers ?? []) {
      classifiers.add(c);
    }
  }
  const themes = plain(BUILT_IN_THEMES);
  for (const t of model?.themes ?? []) {
    if (!themes.some((c) => c.value === t.name)) {
      themes.push({ value: t.name, label: t.name, group: 'Declared' });
    }
  }
  const sorted = (set: Set<string>) => [...set].sort((a, b) => (a < b ? -1 : a > b ? 1 : 0));
  return {
    kinds,
    shapes,
    tags: sorted(tags),
    classifiers: sorted(classifiers),
    themes,
    relationshipKinds,
    endMultiplicities,
  };
}

/** A Tags field (`external, legacy`) as a list, trimmed, without empty entries or repeats. */
export function splitTags(text: string): string[] {
  const out: string[] = [];
  for (const part of text.split(',')) {
    const tag = part.trim();
    if (tag && !out.includes(tag)) {
      out.push(tag);
    }
  }
  return out;
}

/** The other way: `external, legacy`. */
export const joinTags = (tags: readonly string[]): string =>
  tags
    .map((t) => t.trim())
    .filter(Boolean)
    .join(', ');

// ── Properties ───────────────────────────────────────────────────────────────────────────────

/** A property and its value. */
export type Row = readonly [key: string, value: string];

/**
 * A Properties field (one `key=value` per line) as rows of a key/value table, as the inspector
 * reads it: trimmed, a line without `=` a key with an empty value, lines without a key skipped,
 * a repeated key's later value winning in the first one's place.
 */
export function propertyRows(text: string): Row[] {
  const out: [string, string][] = [];
  for (const raw of text.split('\n')) {
    const line = raw.trim();
    const eq = line.indexOf('=');
    const key = (eq < 0 ? line : line.slice(0, eq)).trim();
    if (!key) {
      continue;
    }
    const value = eq < 0 ? '' : line.slice(eq + 1).trim();
    const at = out.find((r) => r[0] === key);
    if (at) {
      at[1] = value;
    } else {
      out.push([key, value]);
    }
  }
  return out;
}

/** The other way. Rows without a key are left out; `=` in a key becomes `_`, a line break a space. */
export function propertyText(rows: readonly Row[]): string {
  const clean = (s: string, key: boolean) => {
    const out = s.trim().replace(/[\r\n]/g, ' ');
    return key ? out.replace(/=/g, '_') : out;
  };
  return rows
    .map(([k, v]) => [clean(k, true), clean(v, false)] as const)
    .filter(([k]) => k)
    .map(([k, v]) => `${k}=${v}`)
    .join('\n');
}

// ── Style blocks and themes ──────────────────────────────────────────────────────────────────

/**
 * One line of the Style blocks field (`container: fill=#438dd5`) or of a theme's Rules
 * (`person: fill=#08427b;fontColor=#ffffff`): what comes before the first colon outside quotes, and
 * the `key=value;…` after it, both trimmed.
 */
export interface BlockRow {
  readonly selector: string;
  readonly style: string;
  /**
   * Added with Add style block and not written yet: it is written once it has a key, so that
   * adding a block in steps writes no empty one (`style relationship {}`).
   */
  readonly fresh?: boolean;
}

/** Empty lines are skipped; a line without a colon is all selector. */
export function blockRows(text: string): BlockRow[] {
  const out: BlockRow[] = [];
  for (const raw of text.split('\n')) {
    const line = raw.trim();
    if (!line) {
      continue;
    }
    let colon = -1;
    let quoted = false;
    for (let i = 0; i < line.length && colon < 0; i++) {
      if (line[i] === '\\' && quoted) {
        i++;
      } else if (line[i] === '"') {
        quoted = !quoted;
      } else if (line[i] === ':' && !quoted) {
        colon = i;
      }
    }
    out.push(
      colon < 0
        ? { selector: line, style: '' }
        : { selector: line.slice(0, colon).trim(), style: line.slice(colon + 1).trim() },
    );
  }
  return out;
}

/** Whether blockText writes `row`: it has a selector and, when fresh, a key. */
export const blockWritten = (row: BlockRow): boolean =>
  !!row.selector.trim() && !(row.fresh && !row.style.trim());

/** The other way, one `selector: style` per line; rows blockWritten leaves out are left out. */
export const blockText = (rows: readonly BlockRow[]): string =>
  rows
    .filter(blockWritten)
    .map((r) => `${r.selector.trim()}: ${r.style.trim()}`)
    .join('\n');

/** What a style editor edits the look of: elements, lines, or one kind of a view's decorations. */
export type StyleTarget = 'elements' | 'relationships' | Decoration['kind'];

/** Whether a style block's selector picks relationships (`relationship`, `relationship tag "…"`). */
export const selectorTarget = (selector: string): 'elements' | 'relationships' =>
  /^relationship(?:[ \t]|$)/.test(selector.trim()) ? 'relationships' : 'elements';

/**
 * The selectors a block picker offers: `*`, `relationship`, every kind, every relationship kind
 * after `relationship`, and tag selectors.
 */
export function selectorChoices(choices: FieldChoices): string[] {
  return [
    '*',
    'relationship',
    ...choices.kinds.map((k) => k.value),
    ...choices.relationshipKinds.map((k) => `relationship ${k.value}`),
    ...choices.tags.map((t) => `tag ${quote(t)}`),
    ...choices.tags.map((t) => `relationship tag ${quote(t)}`),
  ];
}

/** Whether a theme-wide key (`background`, `fontFamily`, …) holds a colour. */
export const isColorKey = (key: string): boolean =>
  key !== 'fontFamily' && key !== 'fontSize' && key !== 'smallFontSize';

// ── Style editor ─────────────────────────────────────────────────────────────────────────────

/** The control that a style key gets. */
export type StyleControl = 'color' | 'number' | 'flag' | 'choice' | 'fontStyle';

/** One key the style editor has a control for. */
export interface StyleKey {
  /** `fill`, `strokeWidth`, `endArrow` */
  readonly key: string;
  /** What the text calls it, for a key that stands for several (LINE_STYLE_KEY). */
  readonly dsl?: string;
  readonly label: string;
  readonly control: StyleControl;
  /** For `choice`: the values, in order; the first is the default, which the key's absence means. */
  readonly choices?: readonly Choice[];
  /** For `number`: the range and the step. */
  readonly min?: number;
  readonly max?: number;
  readonly step?: number;
  /**
   * What the key's absence means, for `flag` (`0` or `1`) and as a hint for `number`. A control
   * set back to it removes the key, so the text stays as short as before.
   */
  readonly fallback?: string;
  /** For `fontStyle`: the styles that show (bold 1, italic 2, underline 4); all when absent. */
  readonly bits?: number;
  /** The section the editor shows it under. */
  readonly section: string;
  /** Shown only for a port (`side`): on any other element the key does nothing but warn. */
  readonly portOnly?: boolean;
  /**
   * Shown only for an element drawn with a body apart from its header or tab (`bodyFill`): a
   * frame, a swimlane, a UML container that holds others.
   */
  readonly bodyOnly?: boolean;
}

/**
 * The key of the Line style pop-up, which stands for two style keys: `dashed` and `dashPattern`.
 * Its values are an empty value (solid), `dashed` (the plain dashes) and the dash patterns.
 */
export const LINE_STYLE_KEY = 'lineStyle';
const PLAIN_DASHES = 'dashed';
/** Its value for a line without dashes where dashes are the default (a box, an arrow). */
const SOLID = 'solid';

/**
 * The key of the Corners pop-up, which stands for two style keys: `rounded` and `curved`. Its
 * values are an empty value (sharp corners), `rounded` and `curved`; `curved` wins when a style
 * sets both.
 */
export const CORNERS_KEY = 'corners';

/**
 * The key of a decoration's Style buttons, which stand for three style keys: its `bold` and
 * `italic`, which a decoration has as keys of their own, and the rest of its `fontStyle`.
 */
export const TEXT_STYLE_KEY = 'textStyle';

/** Choices from pairs of a value and its label. */
const pick = (...pairs: [string, string][]): Choice[] =>
  pairs.map(([value, label]) => ({ value, label, group: '' }));

/** The same, under a heading. */
const grouped = (group: string, ...pairs: [string, string][]): Choice[] =>
  pairs.map(([value, label]) => ({ value, label, group }));

// draw.io's names, so a file it wrote shows its ends here; the group sections the pop-up.
const ARROWHEADS = [
  ...pick(['', 'Automatic'], ['none', 'None']),
  ...grouped(
    'Arrows',
    ['classic', 'Arrow'],
    ['block', 'Triangle'],
    ['open', 'Open arrow'],
    ['async', 'Half arrow'],
    ['openAsync', 'Open half arrow'],
    ['doubleBlock', 'Double triangle'],
  ),
  ...grouped(
    'Shapes',
    ['diamond', 'Diamond'],
    ['oval', 'Circle'],
    ['box', 'Square'],
    ['circlePlus', 'Circle with plus'],
    ['halfCircle', 'Socket'],
  ),
  ...grouped('Lines', ['baseDash', 'Bar'], ['dash', 'Slash'], ['cross', 'Cross']),
  ...grouped(
    "Crow's foot",
    ['ERone', 'One'],
    ['ERmandOne', 'Exactly one'],
    ['ERzeroToOne', 'Zero or one'],
    ['ERmany', 'Many'],
    ['ERoneToMany', 'One or many'],
    ['ERzeroToMany', 'Zero or many'],
  ),
];

const LINE_STYLES = pick(
  ['', 'Solid'],
  [PLAIN_DASHES, 'Dashed'],
  ['1 3', 'Dotted'],
  ['3 3', 'Short dashes'],
  ['12 6', 'Long dashes'],
  ['8 3 1 3', 'Dash and dot'],
  ['8 3 1 3 1 3', 'Dash and two dots'],
);

const ELEMENT_KEYS: readonly StyleKey[] = [
  { key: 'fill', label: 'Fill', control: 'color', section: 'Fill and line' },
  // The body under a frame's tab, a swimlane's header or a package's tab, shown for those.
  {
    key: 'bodyFill',
    label: 'Body fill',
    control: 'color',
    section: 'Fill and line',
    bodyOnly: true,
  },
  { key: 'stroke', label: 'Line', control: 'color', section: 'Fill and line' },
  {
    key: 'strokeWidth',
    label: 'Line width',
    control: 'number',
    min: 0,
    max: 20,
    step: 0.5,
    fallback: '1',
    section: 'Fill and line',
  },
  {
    key: LINE_STYLE_KEY,
    dsl: 'dashed, dashPattern',
    label: 'Line style',
    control: 'choice',
    choices: LINE_STYLES,
    section: 'Fill and line',
  },
  { key: 'rounded', label: 'Rounded', control: 'flag', fallback: '0', section: 'Fill and line' },
  {
    key: 'opacity',
    label: 'Opacity',
    control: 'number',
    min: 0,
    max: 100,
    step: 5,
    fallback: '100',
    section: 'Fill and line',
  },
  { key: 'fontColor', label: 'Text colour', control: 'color', section: 'Text' },
  {
    key: 'fontSize',
    label: 'Size',
    control: 'number',
    min: 6,
    max: 96,
    step: 1,
    fallback: '12',
    section: 'Text',
  },
  { key: 'fontStyle', label: 'Style', control: 'fontStyle', fallback: '0', section: 'Text' },
  // The kind's text beside the name (`[Container: Java]`'s Container, a product's "Cloud SQL", a
  // stereotype's «dataType»): unticked writes `kindText false`.
  { key: 'kindText', label: 'Kind text', control: 'flag', fallback: '1', section: 'Text' },
  {
    key: 'align',
    label: 'Align',
    control: 'choice',
    choices: pick(['', 'Default'], ['left', 'Left'], ['center', 'Centre'], ['right', 'Right']),
    section: 'Text',
  },
  {
    key: 'verticalAlign',
    label: 'Vertical',
    control: 'choice',
    choices: pick(['', 'Default'], ['top', 'Top'], ['middle', 'Middle'], ['bottom', 'Bottom']),
    section: 'Text',
  },
  {
    key: 'labelPosition',
    label: 'Label beside',
    control: 'choice',
    choices: pick(['', 'Inside'], ['left', 'Left'], ['right', 'Right']),
    section: 'Text',
  },
  {
    key: 'verticalLabelPosition',
    label: 'Label above/below',
    control: 'choice',
    choices: pick(['', 'Inside'], ['top', 'Above'], ['bottom', 'Below']),
    section: 'Text',
  },
  // A port's side of its owner (`style api.ops { side north }`), shown for ports only: on
  // anything else the key is a warning. Without it a port sits where its first line meets its
  // owner, or on the west side without a line.
  {
    key: 'side',
    label: 'Side',
    control: 'choice',
    choices: pick(
      ['', 'From its line (west without one)'],
      ['north', 'North (top)'],
      ['south', 'South (bottom)'],
      ['east', 'East (right)'],
      ['west', 'West (left)'],
    ),
    section: 'Port',
    portOnly: true,
  },
  // Where a port's name goes (`style api.ops { labelAt inside }`), shown for ports only.
  {
    key: 'labelAt',
    label: 'Name',
    control: 'choice',
    choices: pick(['', 'Outside its owner'], ['inside', 'Inside its owner']),
    section: 'Port',
    portOnly: true,
  },
];

const RELATIONSHIP_KEYS: readonly StyleKey[] = [
  { key: 'stroke', label: 'Line', control: 'color', section: 'Line' },
  {
    key: 'strokeWidth',
    label: 'Line width',
    control: 'number',
    min: 0,
    max: 20,
    step: 0.5,
    fallback: '1.25',
    section: 'Line',
  },
  {
    key: LINE_STYLE_KEY,
    dsl: 'dashed, dashPattern',
    label: 'Line pattern',
    control: 'choice',
    choices: LINE_STYLES,
    section: 'Line',
  },
  { key: 'double', label: 'Double line', control: 'flag', fallback: '0', section: 'Line' },
  {
    key: 'edgeStyle',
    label: 'Routing',
    control: 'choice',
    choices: pick(
      ['', 'Default'],
      ['none', 'Straight'],
      ['perpendicular', 'Straight+ (square ends)'],
      ['orthogonalEdgeStyle', 'Right angles'],
    ),
    section: 'Line',
  },
  {
    key: CORNERS_KEY,
    dsl: 'rounded, curved',
    label: 'Corners',
    control: 'choice',
    choices: pick(['', 'Sharp'], ['rounded', 'Rounded'], ['curved', 'Curved']),
    section: 'Line',
  },
  {
    key: 'startArrow',
    label: 'Source',
    control: 'choice',
    choices: ARROWHEADS,
    section: 'Marker overrides',
  },
  {
    key: 'startFill',
    label: 'Filled start',
    control: 'flag',
    fallback: '1',
    section: 'Marker overrides',
  },
  {
    key: 'endArrow',
    label: 'Target',
    control: 'choice',
    choices: ARROWHEADS,
    section: 'Marker overrides',
  },
  {
    key: 'endFill',
    label: 'Filled end',
    control: 'flag',
    fallback: '1',
    section: 'Marker overrides',
  },
  { key: 'fontColor', label: 'Text colour', control: 'color', section: 'Label' },
  {
    key: 'fontSize',
    label: 'Size',
    control: 'number',
    min: 6,
    max: 96,
    step: 1,
    fallback: '11',
    section: 'Label',
  },
  // Where the label goes along the line (`style pay { labelAt end }`); by default the layout
  // finds it a clear place.
  {
    key: 'labelAt',
    label: 'Position',
    control: 'choice',
    choices: pick(['', 'Where it fits'], ['start', 'Start'], ['middle', 'Middle'], ['end', 'End']),
    section: 'Label',
  },
];

/** The key `key` of ELEMENT_KEYS as a decoration has it, with what differs. */
const asElement = (key: string, differs: Partial<StyleKey> = {}): StyleKey => ({
  ...ELEMENT_KEYS.find((k) => k.key === key)!,
  ...differs,
});

/** The Line style pop-up of what is dashed unless its look says otherwise: plain dashes are that. */
const DASHED_BY_DEFAULT: Partial<StyleKey> = {
  choices: [
    ...pick(['', 'Default (dashed)'], [SOLID, 'Solid']),
    ...LINE_STYLES.filter((c) => c.value !== '' && c.value !== PLAIN_DASHES),
  ],
  fallback: PLAIN_DASHES,
};

/** What a note, a text, a box and a legend all draw of a look. */
const FRAME_KEYS = [
  asElement('fill'),
  asElement('stroke'),
  asElement('strokeWidth'),
  asElement(LINE_STYLE_KEY),
  asElement('rounded'),
  asElement('opacity'),
  asElement('fontColor'),
  asElement('fontSize'),
  asElement('fontStyle', { key: TEXT_STYLE_KEY, dsl: 'bold, italic, fontStyle' }),
];

const HEADS = ARROWHEADS.filter((c) => c.value !== '');

/**
 * What the core draws of each kind of decoration's look (src/render/src/svg.cpp: decoration_svg,
 * arrow_svg; legend.cpp): a note's corners are its own shape's, a box's label is always bold and
 * at its top left, and a legend's text takes only italic.
 */
const DECORATION_KEYS: Readonly<Record<Decoration['kind'], readonly StyleKey[]>> = {
  note: [
    ...FRAME_KEYS.filter((k) => k.key !== 'rounded'),
    asElement('align'),
    asElement('verticalAlign'),
  ],
  text: [...FRAME_KEYS, asElement('align'), asElement('verticalAlign')],
  box: FRAME_KEYS.map((k) =>
    k.key === 'strokeWidth'
      ? { ...k, fallback: '1.25' }
      : k.key === LINE_STYLE_KEY
        ? { ...k, ...DASHED_BY_DEFAULT }
        : k.key === 'rounded'
          ? { ...k, fallback: '1' }
          : k.key === TEXT_STYLE_KEY
            ? { ...k, bits: 2 | 4 }
            : k,
  ),
  legend: FRAME_KEYS.map((k) =>
    k.key === 'strokeWidth'
      ? { ...k, fallback: '1.25' }
      : k.key === TEXT_STYLE_KEY
        ? { ...k, bits: 2 }
        : k,
  ),
  arrow: [
    asElement('stroke', { section: 'Line' }),
    asElement('strokeWidth', { section: 'Line' }),
    asElement(LINE_STYLE_KEY, { ...DASHED_BY_DEFAULT, section: 'Line' }),
    asElement('opacity', { section: 'Line' }),
    {
      key: 'startArrow',
      label: 'Start',
      control: 'choice',
      choices: [...pick(['', 'Default (none)']), ...HEADS],
      section: 'Arrow heads',
    },
    {
      key: 'endArrow',
      label: 'End',
      control: 'choice',
      choices: [...pick(['', 'Default (arrow)']), ...HEADS],
      section: 'Arrow heads',
    },
  ],
};

/** The keys the editor shows for elements, for relationships or for a kind of decoration. */
export const styleKeys = (target: StyleTarget): readonly StyleKey[] =>
  target === 'relationships'
    ? RELATIONSHIP_KEYS
    : target === 'elements'
      ? ELEMENT_KEYS
      : DECORATION_KEYS[target];

/** The target an attribute names: `relationships`, a kind of decoration, else elements. */
export const styleTarget = (name: string): StyleTarget =>
  name === 'relationships' || Object.hasOwn(DECORATION_KEYS, name)
    ? (name as StyleTarget)
    : 'elements';

/** A style key and its value. */
type Entry = [key: string, value: string];

/** A `key=value;…` style as ordered pairs, as the core reads it: a later repeat wins in place. */
export function styleEntries(style: string): Entry[] {
  const out: Entry[] = [];
  for (const part of style.split(';')) {
    if (!part) {
      continue;
    }
    const eq = part.indexOf('=');
    const key = eq < 0 ? part : part.slice(0, eq);
    const value = eq < 0 ? '' : part.slice(eq + 1);
    const at = out.find((e) => e[0] === key);
    if (at) {
      at[1] = value;
    } else {
      out.push([key, value]);
    }
  }
  return out;
}

/** A style as `key=value;…` text. An empty value writes only the key. */
export const styleText = (entries: readonly (readonly [string, string])[]): string =>
  entries.map(([k, v]) => (v === '' ? k : `${k}=${v}`)).join(';');

/** The value of `key` in `style`, or undefined. */
export const styleValue = (style: string, key: string): string | undefined =>
  styleEntries(style).find((e) => e[0] === key)?.[1];

/**
 * `style` with `key` set to `value` (in place when present, appended otherwise), or removed when
 * `value` is undefined. Every other entry stays as written.
 */
export function withStyleValue(style: string, key: string, value: string | undefined): string {
  const entries = styleEntries(style);
  const at = entries.findIndex((e) => e[0] === key);
  if (value === undefined) {
    if (at < 0) {
      return style;
    }
    entries.splice(at, 1);
  } else if (at >= 0) {
    if (entries[at]![1] === value) {
      return style;
    }
    entries[at]![1] = value;
  } else {
    entries.push([key, value]);
  }
  return styleText(entries);
}

/**
 * What the control for `key` shows for `style`: the key's value, or for the Line style pop-up the
 * value its `dashed` and `dashPattern` add up to (for Corners, its `rounded` and `curved`);
 * undefined when the key is absent (solid, sharp).
 */
export function styleControlValue(style: string, key: StyleKey): string | undefined {
  if (key.key === CORNERS_KEY) {
    const on = (k: string) => {
      const v = styleValue(style, k);
      return v === '1' || v === 'true';
    };
    return on('curved') ? 'curved' : on('rounded') ? 'rounded' : undefined;
  }
  if (key.key === TEXT_STYLE_KEY) {
    const parts = TEXT_STYLE_PARTS.map(([part]) => styleValue(style, part));
    return parts.every((v) => v === undefined) ? undefined : String(textStyleBits(style));
  }
  if (key.key !== LINE_STYLE_KEY) {
    return styleValue(style, key.key);
  }
  const entries = styleEntries(style);
  const dashed = entries.find((e) => e[0] === 'dashed')?.[1];
  const pattern = entries.find((e) => e[0] === 'dashPattern')?.[1];
  if (key.fallback === PLAIN_DASHES) {
    // Dashed unless its look says otherwise: a pattern alone is drawn, and `dashed true` changes
    // nothing, so it shows as the default it is.
    return dashed === '0' ? SOLID : pattern || undefined;
  }
  return dashed === '1' ? pattern || PLAIN_DASHES : undefined;
}

/** The keys of a decoration's text style, with the bits of `fontStyle` that each stands for. */
const TEXT_STYLE_PARTS = [
  ['bold', 1],
  ['italic', 2],
  ['fontStyle', 0],
] as const;

/** A decoration's text style as the bits of a `fontStyle`. */
const textStyleBits = (style: string): number =>
  TEXT_STYLE_PARTS.reduce(
    (bits, [part, bit]) => bits | (bit && styleValue(style, part) === '1' ? bit : 0),
    fontStyleBits(styleValue(style, 'fontStyle') ?? ''),
  );

/** Whether the control for `key` edits the style key `styleKey`, so Other leaves it out. */
export const styleKeyCovers = (key: StyleKey, styleKey: string): boolean =>
  key.key === LINE_STYLE_KEY
    ? styleKey === 'dashed' || styleKey === 'dashPattern'
    : key.key === CORNERS_KEY
      ? styleKey === 'rounded' || styleKey === 'curved'
      : key.key === TEXT_STYLE_KEY
        ? TEXT_STYLE_PARTS.some(([part]) => part === styleKey)
        : key.key === styleKey;

/**
 * What a control for `key` sets the key to: undefined when `value` is the key's fallback (or,
 * for a choice, its first value), so returning a control to its default removes the key.
 */
export function styleSetting(key: StyleKey, value: string): string | undefined {
  switch (key.control) {
    case 'choice':
      if (value === '' || value === key.choices?.[0]?.value) {
        return undefined;
      }
      break;
    case 'flag':
    case 'fontStyle':
      if (value === key.fallback) {
        return undefined;
      }
      break;
    case 'color':
    case 'number':
      if (value === '') {
        return undefined;
      }
      break;
  }
  return value;
}

/**
 * `style` with `key` set as its control sets it to `value` (see styleSetting). The Line style
 * pop-up sets `dashed` and `dashPattern` together: solid removes both, a pattern sets both; where
 * dashes are the default, solid is `dashed 0`, and a pattern goes alone. The Corners pop-up sets
 * `rounded` or `curved`, and removes the other. A decoration's Style sets `bold` and `italic`, and
 * keeps the rest in `fontStyle`.
 */
export function withStyleSetting(style: string, key: StyleKey, value: string): string {
  if (key.key === CORNERS_KEY) {
    // One of the two keys at most: sharp removes both.
    const out = withStyleValue(style, 'rounded', value === 'rounded' ? '1' : undefined);
    return withStyleValue(out, 'curved', value === 'curved' ? '1' : undefined);
  }
  if (key.key === TEXT_STYLE_KEY) {
    const bits = fontStyleBits(value);
    const rest = bits & ~(1 | 2);
    return TEXT_STYLE_PARTS.reduce(
      (out, [part, bit]) =>
        withStyleValue(
          out,
          part,
          bit ? (bits & bit ? '1' : undefined) : rest ? String(rest) : undefined,
        ),
      style,
    );
  }
  if (key.key !== LINE_STYLE_KEY) {
    return withStyleValue(style, key.key, styleSetting(key, value));
  }
  const patterned = value !== '' && value !== PLAIN_DASHES && value !== SOLID;
  let dashed = value === SOLID ? '0' : value !== '' ? '1' : undefined;
  if (patterned && key.fallback === PLAIN_DASHES) {
    dashed = undefined;
  }
  const out = withStyleValue(style, 'dashed', dashed);
  return withStyleValue(out, 'dashPattern', patterned ? value : undefined);
}

/** Whether the style editor has a control for this key. */
const known = (target: StyleTarget, key: string) =>
  styleKeys(target).some((k) => styleKeyCovers(k, key));

/** The entries of `style` the editor has no control for, as `key=value;…`, for its Other field. */
export const otherStyle = (style: string, target: StyleTarget): string =>
  styleText(styleEntries(style).filter(([k]) => !known(target, k)));

/**
 * `style` with those entries replaced by `other` (typed in the Other field); the entries with a
 * control stay. An entry typed in Other for a key with a control sets that key.
 */
export function withOtherStyle(style: string, target: StyleTarget, other: string): string {
  const typed: Entry[] = styleEntries(other)
    .map(([k, v]): Entry => [k.trim(), v.trim()])
    .filter(([k]) => k);
  const out: Entry[] = [];
  for (const entry of styleEntries(style)) {
    if (!known(target, entry[0])) {
      continue;
    }
    const t = typed.findIndex((e) => e[0] === entry[0]);
    if (t >= 0) {
      entry[1] = typed[t]![1];
      typed.splice(t, 1);
    }
    out.push(entry);
  }
  for (const entry of typed) {
    const t = out.find((e) => e[0] === entry[0]);
    if (t) {
      t[1] = entry[1];
    } else {
      out.push(entry);
    }
  }
  // Nothing changed: keep the text as written, entry order included.
  const sorted = (entries: Entry[]) =>
    entries
      .map((e) => e.join('='))
      .sort()
      .join(';');
  return sorted(styleEntries(style)) === sorted(out) ? style : styleText(out);
}

/** The web's named colours, name to `#rrggbb`: the core's list, given at start (setNamedColors). */
let colorNames: ReadonlyMap<string, string> = new Map();

/** Gives the colour fields the web's named colours, from the core (`DiaDraw.namedColors`). */
export function setNamedColors(colors: Readonly<Record<string, string>>): void {
  colorNames = new Map(Object.entries(colors));
}

/** The `#rrggbb` of a web colour name in any case (`ForestGreen`), or undefined. */
export function namedColor(value: string): string | undefined {
  return colorNames.get(value.trim().toLowerCase());
}

/**
 * A colour as `#rrggbb` (lower case) when it is one: `#abc`, `#AABBCC` and a web colour name
 * (`aliceblue`) are read, `none` is not.
 */
export function normalizedColor(value: string): string | undefined {
  const v = value.trim();
  if (!/^#(?:[0-9a-fA-F]{3}|[0-9a-fA-F]{6})$/.test(v)) {
    return namedColor(v);
  }
  const hex = v.slice(1).toLowerCase();
  return hex.length === 3 ? `#${[...hex].map((c) => c + c).join('')}` : `#${hex}`;
}

/** The bits of a `fontStyle` value (bold 1, italic 2, underline 4); 0 when it is not a number. */
export function fontStyleBits(value: string): number {
  const v = value.trim();
  if (!/^\d{1,7}$/.test(v)) {
    return 0;
  }
  const bits = Number(v);
  return bits > 1 << 20 ? 0 : bits;
}
