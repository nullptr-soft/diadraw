import type { Compartment, Element, Fact } from '@diadraw/wasm';

// An element's properties as the inspector's text fields, and back.

/** The inspector's fields, as text. */
export interface ElementFields {
  /** The last part of the id (`web` for `shop.web`); another one renames the element. */
  readonly id: string;
  readonly kind: string;
  readonly name: string;
  /** Comma-separated, as the tags. */
  readonly classifiers: string;
  readonly shape: string;
  readonly description: string;
  /** Comma-separated. */
  readonly tags: string;
  /** `key=value;key=value`, as inline `style "…"` takes it. */
  readonly style: string;
  /** One `key=value` per line. */
  readonly props: string;
  /**
   * The lines of its compartments, one per line, each its compartment's word and then its text:
   * `attribute + id: Int`, `method + pay()`.
   */
  readonly compartments: string;
  /**
   * The full id of the element this one is attached to (`on ship`), or the name of the line it is
   * on (`on enrol`); empty for none.
   */
  readonly on: string;
  /** The full ids of the groups this one is in (`in finance europe`), comma-separated. */
  readonly in: string;
  /**
   * The facts its kind declares, one `name value` clause per line (`trigger message`): a text in
   * quotes, an element by its full id; a fact with several values takes a line for each.
   */
  readonly facts: string;
}

const quote = (text: string): string =>
  `"${text.replace(/\\/g, '\\\\').replace(/"/g, '\\"').replace(/\n/g, '\\n')}"`;

/** A word or a dotted name: written bare, as the core prints a fact's value. */
const bare = (value: string): boolean =>
  /^[A-Za-z_][A-Za-z0-9_]*(\.[A-Za-z_][A-Za-z0-9_]*)*$/.test(value);

/** One `name value` clause per line, as the core prints them (`print_fact`). */
export function factsText(facts: readonly Fact[] | undefined): string {
  return (facts ?? [])
    .flatMap((f) =>
      f.values.map((v) => `${f.name} ${f.valueKind === 'text' || !bare(v) ? quote(v) : v}`),
    )
    .join('\n');
}

/** A Facts line's name and value (`''` when the line has none). */
function factLine(line: string): [name: string, value: string] {
  const blank = line.search(/[ \t]/);
  return blank < 0 ? [line, ''] : [line.slice(0, blank), line.slice(blank + 1).trim()];
}

/** `"a \"b\""` → `a "b"`, as the core reads a quoted text. */
const unquote = (literal: string): string =>
  literal.slice(1, -1).replace(/\\(.)/g, (_, c: string) => (c === 'n' ? '\n' : c));

/**
 * The Facts field read back. A value in quotes is a text; another keeps what the fact of that name
 * was (an element stays an element), else it is a word. Lines of one name add values to one fact;
 * a line without a value is left out (see `factsProblem`).
 */
export function factsFromText(text: string, before: readonly Fact[] | undefined): Fact[] {
  const out: { name: string; values: string[]; valueKind?: 'text' | 'element' }[] = [];
  for (const line of linesOf(text)) {
    const [name, written] = factLine(line);
    if (!written) continue;
    const quoted = written.length >= 2 && written.startsWith('"') && written.endsWith('"');
    const was = before?.find((f) => f.name === name);
    let fact = out.find((f) => f.name === name);
    if (!fact) {
      fact = { name, values: [] };
      if (!quoted && was?.valueKind === 'element') fact.valueKind = 'element';
      out.push(fact);
    }
    // One kind to a fact: a text among words makes them all texts, which the check reports.
    if (quoted) fact.valueKind = 'text';
    fact.values.push(quoted ? unquote(written) : written);
  }
  return out;
}

/** Why the Facts field cannot be read whole: a line without a value. */
export function factsProblem(text: string): string | undefined {
  for (const line of linesOf(text)) {
    const [name, value] = factLine(line);
    if (!value) return `Give "${name}" a value: ${name} value`;
  }
  return undefined;
}

/** The fact a Facts line states (its first word) and the rest of the line; none for a blank line. */
function statedFact(line: string): [name: string, rest: string] | undefined {
  const m = /^[ \t]*([^ \t]+)(.*)$/.exec(line);
  return m ? [m[1]!, m[2]!] : undefined;
}

/**
 * The value the Facts field gives `fact` (`api` for the line `of api`), trimmed; `''` when no line
 * says it. As the native apps' pickers read it (`fact_value` in src/host/src/field_editors.cpp).
 */
export function factValue(text: string, fact: string): string {
  for (const line of text.split('\n')) {
    const stated = statedFact(line);
    if (stated?.[0] === fact) return stated[1].trim();
  }
  return '';
}

/**
 * The Facts field with `fact` set to `value`: its first line replaced in place, or a line added at
 * the end; with an empty `value` its lines are removed. Other lines stay as written; blank lines
 * go (`with_fact` in src/host/src/field_editors.cpp).
 */
export function withFact(text: string, fact: string, value: string): string {
  const out: string[] = [];
  let set = value === '';
  for (const line of text.split('\n')) {
    if (statedFact(line)?.[0] === fact) {
      if (set) continue;
      set = true;
      out.push(`${fact} ${value}`);
    } else if (line.trim() !== '') {
      out.push(line);
    }
  }
  if (!set) out.push(`${fact} ${value}`);
  return out.join('\n');
}

/** Sets `out.facts` from the field; a field left as it was keeps the facts as written. */
export function applyFacts(
  out: { facts?: readonly Fact[] },
  was: readonly Fact[] | undefined,
  text: string,
): void {
  if (text === factsText(was)) return;
  const facts = factsFromText(text, was);
  if (facts.length > 0) out.facts = facts;
  else delete out.facts;
}

/** `k=v;k` → { k: 'v', k: '' }, as the core reads inline styles. */
export function parseStyleText(text: string): Record<string, string> {
  const style: Record<string, string> = {};
  for (const part of text.split(';')) {
    if (!part) continue;
    const eq = part.indexOf('=');
    if (eq < 0) style[part] = '';
    else style[part.slice(0, eq)] = part.slice(eq + 1);
  }
  return style;
}

export function printStyleText(style: Readonly<Record<string, string>>): string {
  return Object.entries(style)
    .map(([k, v]) => (v === '' ? k : `${k}=${v}`))
    .join(';');
}

/** The last part of an element's id, as its declaration writes it: `web` for `shop.web`. */
export const localId = (element: Element): string =>
  element.id.slice(element.id.lastIndexOf('.') + 1);

export function fieldsOf(element: Element): ElementFields {
  return {
    id: localId(element),
    kind: element.kind,
    name: element.name,
    classifiers: (element.classifiers ?? []).join(', '),
    shape: element.shape ?? '',
    description: element.description ?? '',
    tags: element.tags.join(', '),
    style: element.style ? printStyleText(element.style) : '',
    props: Object.entries(element.properties)
      .map(([k, v]) => `${k}=${v}`)
      .join('\n'),
    compartments: compartmentsText(element.compartments),
    on: element.on ?? element.onRelationship ?? '',
    in: (element.in ?? []).join(', '),
    facts: factsText(element.facts),
  };
}

/** Compartment lines as the Compartments field shows them: one per line, the word first. */
export const compartmentsText = (compartments: readonly Compartment[] | undefined): string =>
  (compartments ?? []).flatMap((c) => c.lines.map((line) => `${c.name} ${line}`)).join('\n');

/**
 * The compartments a Compartments field's text says: each non-blank line's first word names its
 * compartment, and the rest of the line, trimmed, is its text. Each compartment once, in the order
 * first written, as the core keeps them.
 */
export function compartmentsFromText(text: string): Compartment[] {
  const out: { name: string; lines: string[] }[] = [];
  for (const written of text.split('\n')) {
    const line = written.trim();
    if (!line) continue;
    const blank = line.search(/[ \t]/);
    const name = blank < 0 ? line : line.slice(0, blank);
    const rest = blank < 0 ? '' : line.slice(blank).trim();
    const into = out.find((c) => c.name === name);
    if (into) into.lines.push(rest);
    else out.push({ name, lines: [rest] });
  }
  return out;
}

/** The words a clause takes, or a statement starts with: no compartment is named after one. */
const TAKEN = new Set([
  'classifier',
  'shape',
  'tag',
  'description',
  'style',
  'prop',
  'multiplicity',
  'on',
  'group',
  'use',
  'model',
  'view',
  'theme',
  'kind',
  'compartment',
]);

/** Why one of these compartments has a name no compartment can have, if one does. */
export function compartmentsProblem(
  compartments: readonly Compartment[] | undefined,
): string | undefined {
  for (const { name } of compartments ?? [])
    if (!/^[A-Za-z_][A-Za-z0-9_]*$/.test(name) || TAKEN.has(name))
      return `"${name}" cannot name a compartment: start each line with its compartment's word, such as attribute`;
  return undefined;
}

const optional = (text: string): string | undefined => text.trim() || undefined;

/**
 * Sets `out.classifiers` from the field. The field shows the list joined with `, `, so text left as
 * it was keeps the list as written, a classifier with a comma in it whole.
 */
export function applyClassifiers(
  out: { classifiers?: readonly string[] },
  was: readonly string[] | undefined,
  text: string,
): void {
  if (text === (was ?? []).join(', ')) return;
  const classifiers = listOf(text);
  if (classifiers.length > 0) out.classifiers = classifiers;
  else delete out.classifiers;
}

/** The groups field (`in`) of an element or a line. A field left as it was keeps the groups as
 * written, a group named twice included. */
export function applyGroups(
  out: { in?: readonly string[] },
  was: readonly string[] | undefined,
  text: string,
): void {
  if (text === (was ?? []).join(', ')) return;
  const groups = listOf(text);
  if (groups.length > 0) out.in = groups;
  else delete out.in;
}

/** The non-blank lines of a field, trimmed. */
const linesOf = (text: string): string[] =>
  text
    .split('\n')
    .map((t) => t.trim())
    .filter(Boolean);

/** `a, b` → ['a', 'b'], as the tags and the classifiers are written in a field. */
export const listOf = (text: string): string[] =>
  text
    .split(',')
    .map((t) => t.trim())
    .filter(Boolean);

/**
 * The element with the fields applied; what the fields do not cover stays. The id is not applied
 * here: a new one renames the element through the session (see `Session.renameElement`).
 */
export function applyFields(
  element: Element,
  fields: ElementFields,
  isLine: (name: string) => boolean = () => false,
): Element {
  const local = localId(element);
  const properties: Record<string, string> = {};
  for (const line of fields.props.split('\n')) {
    const eq = line.indexOf('=');
    const key = (eq < 0 ? line : line.slice(0, eq)).trim();
    if (key) properties[key] = eq < 0 ? '' : line.slice(eq + 1).trim();
  }
  const style = fields.style.trim();
  const out: { -readonly [K in keyof Element]: Element[K] } = {
    ...element,
    kind: fields.kind.trim(),
    name: fields.name.trim() || local,
    tags: listOf(fields.tags),
    properties,
  };
  applyClassifiers(out, element.classifiers, fields.classifiers);
  applyFacts(out, element.facts, fields.facts);
  applyGroups(out, element.in, fields.in);
  // A field left as it was keeps the lines as written: an empty one, one with blanks around it or
  // a line break in it.
  if (fields.compartments !== compartmentsText(element.compartments)) {
    const compartments = compartmentsFromText(fields.compartments);
    if (compartments.length > 0) out.compartments = compartments;
    else delete out.compartments;
  }
  for (const key of ['shape', 'description'] as const) {
    const value = optional(fields[key]);
    if (value === undefined) delete out[key];
    else out[key] = value;
  }
  // An `on` left as it was stays; an edited one names an element, or else a line, as the DSL
  // reads it.
  const on = optional(fields.on);
  if (on !== (element.on ?? element.onRelationship)) {
    delete out.on;
    delete out.onRelationship;
    if (on !== undefined && isLine(on)) out.onRelationship = on;
    else if (on !== undefined) out.on = on;
  }
  // `style ""` still draws the element as its own shape; an empty field keeps that as it was.
  if (style) out.style = parseStyleText(style);
  else if (element.style && Object.keys(element.style).length > 0) delete out.style;
  return out;
}
