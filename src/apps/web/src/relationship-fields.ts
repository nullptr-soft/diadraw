import type { Endpoint, Relationship, RelationshipEnd } from '@diadraw/wasm';
import {
  applyClassifiers,
  applyFacts,
  applyGroups,
  factsText,
  listOf,
  parseStyleText,
  printStyleText,
} from './element-fields';

// A relationship's properties as the inspector's text fields, and back.

/** Which way a relationship points; its kind (`async`, `uml:inherits`) is a field of its own. */
export const ARROWS = ['->', '<->'] as const;

/** The arrow of a relationship: one way or both ways. */
export type Arrow = (typeof ARROWS)[number];

/** What the Arrow pop-up offers. */
export const ARROW_CHOICES: readonly { readonly value: Arrow; readonly label: string }[] = [
  { value: '->', label: 'One way' },
  { value: '<->', label: 'Both ways' },
];

/** The inspector's fields, as text. */
export interface RelationshipFields {
  readonly label: string;
  /** Comma-separated. */
  readonly classifiers: string;
  readonly arrow: Arrow;
  /** The relationship's kind (`async`, `uml:inherits`); empty for none. */
  readonly kind: string;
  /** The explicit id in `name = a -> b`; empty for an id derived from the ends. */
  readonly name: string;
  /** Comma-separated. */
  readonly tags: string;
  /** `key=value;key=value`, the keys of its style block as the Style field shows them. */
  readonly style: string;
  /** One `key=value` per line. */
  readonly props: string;
  /**
   * Each end's facts (`source "owner" multiplicity "1" composite`); empty for a fact the end does
   * not say. A field left as it was keeps its fact as written. Navigable, Aggregation and Owned
   * take one of END_CHOICES' values; Qualifiers are one per line.
   */
  readonly sourceRole: string;
  readonly sourceMultiplicity: string;
  readonly sourceNavigable: string;
  readonly sourceAggregation: string;
  readonly sourceOwned: string;
  readonly sourceQualifiers: string;
  readonly targetRole: string;
  readonly targetMultiplicity: string;
  readonly targetNavigable: string;
  readonly targetAggregation: string;
  readonly targetOwned: string;
  readonly targetQualifiers: string;
  /** The full ids of the groups this line is in, comma-separated, as for elements. */
  readonly in: string;
  /** As for elements: `condition "paid"`, one clause per line. */
  readonly facts: string;
}

/**
 * What an end's pop-ups offer, the first value meaning the end does not say it.
 */
export const END_CHOICES = {
  navigable: [
    { value: '', label: 'unspecified' },
    { value: 'navigable', label: 'navigable' },
    { value: 'not navigable', label: 'not navigable' },
  ],
  aggregation: [
    { value: '', label: 'unspecified' },
    { value: 'shared', label: 'shared (hollow diamond)' },
    { value: 'composite', label: 'composite (filled diamond)' },
  ],
  owned: [
    { value: '', label: 'unspecified' },
    { value: 'owned', label: 'owned (dot)' },
  ],
} as const;

/** What the Navigable field shows for an end; empty when the text does not say. */
const navigableText = (end: RelationshipEnd | undefined): string =>
  end?.navigable === undefined ? '' : end.navigable ? 'navigable' : 'not navigable';

/** The qualifiers of an end, one for each line. */
const qualifiersText = (end: RelationshipEnd | undefined): string =>
  (end?.qualifiers ?? []).join('\n');

/** `[A-Za-z_][A-Za-z0-9_]*`: an id that can be written as a name. Derived ids (`a->b`) are not. */
export const isName = (id: string): boolean => /^[A-Za-z_][A-Za-z0-9_]*$/.test(id);

/** The arrow that a relationship is written with. */
export const arrowOf = (relationship: Relationship): Arrow =>
  relationship.bidirectional ? '<->' : '->';

/** The arrow as the text writes it, the kind in it: `->`, `->>`, `-[uml:inherits]->`, `<->`, … */
export function writtenArrow(relationship: Relationship): string {
  const { kind, bidirectional } = relationship;
  if (!kind) {
    return bidirectional ? '<->' : '->';
  }
  if (kind === 'async' && !bidirectional) {
    return '->>';
  }
  return `${bidirectional ? '<-[' : '-['}${kind}]->`;
}

/** How the inspector titles a relationship: `name = a -> b`, or `a -> b` without a name. */
export function relationshipTitle(relationship: Relationship): string {
  const end = (e: Endpoint) => e.relationship ?? e.element; // a line on a line names the line
  const line = `${end(relationship.source)} ${writtenArrow(relationship)} ${end(relationship.target)}`;
  return isName(relationship.id) ? `${relationship.id} = ${line}` : line;
}

/** What the inspector's fields show for a relationship. */
export function relationshipFieldsOf(relationship: Relationship): RelationshipFields {
  const { sourceEnd: source, targetEnd: target } = relationship;
  return {
    label: relationship.label ?? '',
    classifiers: (relationship.classifiers ?? []).join(', '),
    arrow: arrowOf(relationship),
    kind: relationship.kind ?? '',
    name: isName(relationship.id) ? relationship.id : '',
    tags: relationship.tags.join(', '),
    style: relationship.style ? printStyleText(relationship.style) : '',
    props: Object.entries(relationship.properties)
      .map(([k, v]) => `${k}=${v}`)
      .join('\n'),
    sourceRole: source?.role ?? '',
    sourceMultiplicity: source?.multiplicity ?? '',
    sourceNavigable: navigableText(source),
    sourceAggregation: source?.aggregation ?? '',
    sourceOwned: source?.owned ? 'owned' : '',
    sourceQualifiers: qualifiersText(source),
    targetRole: target?.role ?? '',
    targetMultiplicity: target?.multiplicity ?? '',
    targetNavigable: navigableText(target),
    targetAggregation: target?.aggregation ?? '',
    targetOwned: target?.owned ? 'owned' : '',
    targetQualifiers: qualifiersText(target),
    in: (relationship.in ?? []).join(', '),
    facts: factsText(relationship.facts),
  };
}

/** What an `<input>` shows of a text: without its line breaks. */
const inOneLine = (text: string): string => text.replace(/[\r\n]/g, '');

/** The text without the spaces around it, or undefined when nothing is left. */
const optional = (text: string): string | undefined => text.trim() || undefined;

/**
 * The relationship with the fields applied (its id and ends stay), and the name it should have:
 * the core applies the name, since a new one can renumber other lines' derived ids.
 */
export function applyRelationshipFields(
  relationship: Relationship,
  fields: RelationshipFields,
): { relationship: Relationship; name: string | undefined } {
  const properties: Record<string, string> = {};
  for (const line of fields.props.split('\n')) {
    const eq = line.indexOf('=');
    const key = (eq < 0 ? line : line.slice(0, eq)).trim();
    if (key) {
      properties[key] = eq < 0 ? '' : line.slice(eq + 1).trim();
    }
  }
  const out: { -readonly [K in keyof Relationship]: Relationship[K] } = {
    ...relationship,
    tags: listOf(fields.tags),
    properties,
  };
  applyClassifiers(out, relationship.classifiers, fields.classifiers);
  applyGroups(out, relationship.in, fields.in);
  applyFacts(out, relationship.facts, fields.facts);
  if (ARROWS.includes(fields.arrow)) {
    out.bidirectional = fields.arrow === '<->';
  }
  for (const side of ['source', 'target'] as const) {
    const was = relationship[`${side}End`];
    const end: { -readonly [K in keyof RelationshipEnd]: RelationshipEnd[K] } = { ...was };
    // A field left as it was keeps its end as written, blanks, line breaks and all; a pop-up set
    // to a value it does not offer leaves its fact as it was.
    for (const fact of ['role', 'multiplicity'] as const) {
      const field = fields[`${side}${fact === 'role' ? 'Role' : 'Multiplicity'}`];
      if (inOneLine(field) === inOneLine(end[fact] ?? '')) {
        continue;
      }
      const value = optional(field);
      if (value === undefined) {
        delete end[fact];
      } else {
        end[fact] = value;
      }
    }
    const navigable = fields[`${side}Navigable`].trim();
    if (navigable !== navigableText(was)) {
      if (navigable === '') {
        delete end.navigable;
      } else if (navigable === 'navigable' || navigable === 'not navigable') {
        end.navigable = navigable === 'navigable';
      }
    }
    const aggregation = fields[`${side}Aggregation`].trim();
    if (aggregation !== (was?.aggregation ?? '')) {
      if (aggregation === '') {
        delete end.aggregation;
      } else if (aggregation === 'shared' || aggregation === 'composite') {
        end.aggregation = aggregation;
      }
    }
    const owned = fields[`${side}Owned`].trim();
    if (owned !== (was?.owned ? 'owned' : '')) {
      if (owned === '') {
        delete end.owned;
      } else if (owned === 'owned') {
        end.owned = true;
      }
    }
    const qualifiers = fields[`${side}Qualifiers`];
    if (qualifiers !== qualifiersText(was)) {
      const list = qualifiers
        .split('\n')
        .map((q) => q.trim())
        .filter((q) => q);
      if (list.length > 0) {
        end.qualifiers = list;
      } else {
        delete end.qualifiers;
      }
    }
    if (Object.keys(end).length > 0) {
      out[`${side}End`] = end;
    } else {
      delete out[`${side}End`];
    }
  }
  for (const key of ['label', 'kind'] as const) {
    if (fields[key] === (relationship[key] ?? '')) {
      continue; // as written, a blank line at its end and all
    }
    const value = optional(fields[key]);
    if (value === undefined) {
      delete out[key];
    } else {
      out[key] = value;
    }
  }
  // `style ""` still marks a line as styled; an empty field keeps that as it was.
  const style = fields.style.trim();
  if (style) {
    out.style = parseStyleText(style);
  } else if (relationship.style && Object.keys(relationship.style).length > 0) {
    delete out.style;
  }
  return { relationship: out, name: optional(fields.name) };
}
