import type { Model, Operation, Selector, View } from '@diadraw/wasm';
import { quote } from './element-fields';
import type { Choice } from './field-editors';

// What a view is of and what it shows, as the View section of the properties panel (style-panel.ts)
// shows and changes it: the `of` after the view's name, and its `include`, `exclude` and
// `autonumber` lines. The web app and the VS Code extension both write through the operation here.

/** What a view's `include` picks: everything, that and the neighbours, or what it lists. */
export type Shows = 'all' | 'neighbours' | 'list';

/** A choice of what a view shows. */
export interface ShowsChoice {
  readonly value: Shows;
  readonly label: string;
  /** What that draws, shown under the picker. */
  readonly about: string;
}

const LISTED: ShowsChoice = {
  value: 'list',
  label: 'Only these',
  about: 'By name, by kind or by tag: shop, container, tag "old"',
};

/** The choices for a view of the whole model, of an element and of a scenario. */
const WAYS = {
  model: [
    { value: 'all', label: 'Everything', about: 'The elements of the whole diagram' },
    LISTED,
  ],
  element: [
    { value: 'all', label: 'What is inside', about: 'The elements directly inside it' },
    {
      value: 'neighbours',
      label: 'With its neighbours',
      about: 'What is inside, in its frame, and the elements that lines join to it',
    },
    LISTED,
  ],
  scenario: [
    { value: 'all', label: 'Every participant', about: 'Each element the steps name' },
    LISTED,
  ],
} as const satisfies Record<string, readonly ShowsChoice[]>;

/** The view the canvas shows, as the View section shows it. */
export interface ViewContents {
  readonly view: string;
  /** The element or the scenario it is of, by id; empty for the whole model. */
  readonly of: string;
  /** What it can be of, that one included; the whole model is not listed. */
  readonly subjects: readonly Choice[];
  readonly shows: Shows;
  readonly ways: readonly ShowsChoice[];
  /** What it lists, and what it leaves out: a selector a line, as the text writes them. */
  readonly include: string;
  readonly exclude: string;
  /** What the lists suggest: the kinds and the tags in use, and elements. */
  readonly suggestions: readonly Choice[];
  /** Whether its messages are numbered; absent for a view that has no such choice. */
  readonly autonumber?: boolean;
}

/** How many elements the lists suggest: any other can be typed. */
const SUGGESTED = 500;
/** How many elements **View of** offers: Open Inside goes to any other. */
const OFFERED = 1000;

/**
 * What the panel shows of a view's contents: what the view is of, what it shows, and what can be
 * chosen instead. Undefined when there is no such view.
 */
export function viewContents(model: Model, id: string | undefined): ViewContents | undefined {
  const view = viewOf(model, id);
  if (!view) {
    return undefined;
  }
  const numbers =
    view.scenario !== undefined && (view.layout.algorithm === 'sequence' || !!view.autonumber);
  return {
    view: view.id,
    of: view.scenario ?? view.scope ?? '',
    subjects: subjects(model, view),
    shows: showsOf(view),
    ways: WAYS[view.scenario !== undefined ? 'scenario' : view.scope ? 'element' : 'model'],
    include: selectorLines(model, view, 'include'),
    exclude: selectorLines(model, view, 'exclude'),
    suggestions: suggestions(model, view),
    ...(numbers && { autonumber: !!view.autonumber }),
  };
}

/** The parts of the View section written here. */
export type ContentsField = 'of' | 'shows' | 'include' | 'exclude' | 'autonumber';

export const CONTENTS_FIELDS: readonly ContentsField[] = [
  'of',
  'shows',
  'include',
  'exclude',
  'autonumber',
];

/**
 * Sets one part of what a view shows to a field's text, or undefined when that changes nothing.
 * `kinds` are the kinds a list may name. Throws, with what to tell the person, for a name that is
 * neither an element nor a kind, and for one that is on the list already.
 */
export function contentsOperation(
  model: Model,
  id: string | undefined,
  field: ContentsField,
  text: string,
  kinds: readonly string[],
): Operation | undefined {
  const view = viewOf(model, id);
  if (!view) {
    return undefined;
  }
  if (field === 'of') {
    if (text === (view.scenario ?? view.scope ?? '')) {
      return undefined;
    }
    const scenario = (model.scenarios ?? []).some((s) => s.id === text);
    return {
      type: 'setViewOf',
      view: view.id,
      ...(text && (scenario ? { scenario: text } : { scope: text })),
    };
  }
  if (field === 'autonumber') {
    const autonumber = text === 'true';
    return autonumber === !!view.autonumber
      ? undefined
      : { type: 'setAutonumber', view: view.id, autonumber };
  }
  if (field === 'shows') {
    return text === 'list' || text === showsOf(view)
      ? undefined // the list is written once there is something on it
      : selecting(view, text === 'neighbours' ? ['**'] : [], view.exclude);
  }
  // What the panel shows: a view that shows everything has no list, however its text says that.
  const shown =
    field === 'include' && showsOf(view) !== 'list' ? '' : selectorLines(model, view, field);
  if (text === shown) {
    return undefined;
  }
  const selectors = selectorsIn(model, view, text, kinds);
  const operation =
    field === 'include'
      ? selecting(view, selectors, view.exclude)
      : selecting(view, view.include, selectors);
  if (!operation) {
    // What was added finds what is there, written another way: `db` where `shop.db` is listed.
    const added = text.split('\n').at(-1)!;
    throw new Error(`${named(added)} is ${shown ? 'on the list' : 'what the view shows'} already`);
  }
  return operation;
}

/** Makes these what a view shows and leaves out, or undefined when they are. */
function selecting(
  view: View,
  include: readonly Selector[],
  exclude: readonly Selector[],
): Operation | undefined {
  // Without `include` a scenario's view shows the participants, and any other everything.
  const shown = include.length || view.scenario !== undefined ? include : ['*'];
  return same(shown, view.include) && same(exclude, view.exclude)
    ? undefined
    : { type: 'setSelectors', view: view.id, include: [...shown], exclude: [...exclude] };
}

/** What a view includes or excludes: a selector a line, as the text writes them. */
const selectorLines = (model: Model, view: View, field: 'include' | 'exclude'): string =>
  view[field].map((s) => selectorText(model, view, s)).join('\n');

/** What was typed as a message quotes it: `"db"`, and `tag "old"` as it is. */
const named = (typed: string): string => (typed.includes('"') ? typed : `"${typed}"`);

/** The view with this id, if the model has it. */
const viewOf = (model: Model, id: string | undefined): View | undefined =>
  id !== undefined && Object.hasOwn(model.views, id) ? model.views[id] : undefined;

/** Whether two lists have the same selectors in the same order. */
const same = (a: readonly Selector[], b: readonly Selector[]): boolean =>
  a.length === b.length && a.every((s, i) => s === b[i]);

/** Which of the choices the view's `include` amounts to. */
function showsOf(view: View): Shows {
  if (view.scenario !== undefined) {
    return view.include.length ? 'list' : 'all';
  }
  if (!view.include.every((s) => s === '*' || s === '**')) {
    return 'list';
  }
  // The second star brings in the neighbours of what the view is of; without that it is `*`.
  return view.scope !== undefined && view.include.includes('**') ? 'neighbours' : 'all';
}

/** What the section reads of a model for any of its views: worked out once per model. */
interface Parts {
  /** The elements with something inside them. */
  readonly holders: readonly string[];
  readonly kinds: readonly string[];
  readonly tags: readonly string[];
  /** The elements the lists suggest. */
  readonly first: readonly Model['elements'][string][];
}

const read = new WeakMap<Model, Parts>();

/** What the pickers offer from a model, worked out once for each model. */
function partsOf(model: Model): Parts {
  const known = read.get(model);
  if (known) {
    return known;
  }
  const holders = new Set<string>();
  const kinds = new Set<string>();
  const tags = new Set<string>();
  const elements = Object.values(model.elements);
  for (const e of elements) {
    if (e.parent !== undefined && e.kind !== 'port' && holders.size < OFFERED) {
      holders.add(e.parent);
    }
    kinds.add(e.kind);
    for (const tag of e.tags) {
      tags.add(tag);
    }
  }
  const parts: Parts = {
    holders: elements.filter((e) => holders.has(e.id)).map((e) => e.id),
    kinds: [...kinds],
    tags: [...tags].sort(),
    first: elements.slice(0, SUGGESTED),
  };
  read.set(model, parts);
  return parts;
}

/** The elements with something inside them and the scenarios, and what the view is of now. */
function subjects(model: Model, view: View): Choice[] {
  const { holders } = partsOf(model);
  const ids =
    view.scope !== undefined && !holders.includes(view.scope) ? [...holders, view.scope] : holders;
  const paths = new Map<string, string>();
  const out: Choice[] = ids.map((id) => ({
    value: id,
    label: elementPath(model, id, paths),
    group: 'Elements',
  }));
  for (const s of model.scenarios ?? []) {
    out.push({ value: s.id, label: oneLine(s.name) || s.id, group: 'Scenarios' });
  }
  // Two of one name are told apart by their ids.
  const times = new Map<string, number>();
  for (const { label } of out) {
    times.set(label, (times.get(label) ?? 0) + 1);
  }
  return out.map((c) => (times.get(c.label)! > 1 ? { ...c, label: `${c.label} (${c.value})` } : c));
}

/** An element's name after those it is in: `Shop › Web`. `known` holds the ones worked out. */
export function elementPath(model: Model, id: string, known: Map<string, string>): string {
  const chain: string[] = [];
  const seen = new Set<string>(); // the parents of a model read from JSON may form a cycle
  let at: string | undefined = id;
  while (at !== undefined && !known.has(at) && !seen.has(at)) {
    seen.add(at);
    chain.push(at);
    at = model.elements[at]?.parent;
  }
  let label = at !== undefined ? (known.get(at) ?? '') : '';
  for (const next of chain.reverse()) {
    const name = oneLine(model.elements[next]?.name ?? '') || next;
    label = label ? `${label} › ${name}` : name;
    known.set(next, label);
  }
  return label;
}

/** The text on one line, with single spaces. */
const oneLine = (text: string): string => text.replace(/\s+/g, ' ').trim();

/** The selectors that the lists suggest: every kind and tag, and the first elements. */
function suggestions(model: Model, view: View): Choice[] {
  const { kinds, tags, first } = partsOf(model);
  return [
    ...kinds.map((kind) => ({ value: kind, label: 'Every one', group: 'Kinds' })),
    ...tags.map((tag) => ({ value: `tag ${quote(tag)}`, label: 'Every one', group: 'Tags' })),
    ...first.map((e) => ({
      value: selectorText(model, view, e.id),
      label: oneLine(e.name),
      group: 'Elements',
    })),
  ];
}

/** The text of a quoted string, without its quotes and escapes. */
const unquoted = (text: string): string =>
  text
    .replace(/^"/, '')
    .replace(/(?<!\\)((?:\\\\)*)"$/, '$1')
    .replace(/\\(.)/g, (_, c: string) => (c === 'n' ? '\n' : c));

/**
 * A selector as a view's text writes it: `kind:db tag:old` is `db tag "old"`, and an element is its
 * id, with a dot before it (`.db`) where the view is of an element with a `db` of its own.
 */
export function selectorText(model: Model, view: View, selector: Selector): string {
  if (Object.hasOwn(model.elements, selector)) {
    return elementNamed(model, view, selector) === selector ? selector : `.${selector}`;
  }
  const [, kind, tag] = /^(?:kind:(\S*))? ?(?:tag:(.*))?$/s.exec(selector) ?? [];
  if (kind === undefined && tag === undefined) {
    return selector;
  }
  return [kind, tag !== undefined ? `tag ${quote(tag)}` : undefined]
    .filter((part) => part !== undefined)
    .join(' ');
}

/**
 * The selectors a text lists, as an `include` line would, with or without commas between them. A
 * line that is one of the view's own is that one, also when it finds nothing.
 */
function selectorsIn(model: Model, view: View, text: string, kinds: readonly string[]): Selector[] {
  const own = new Map(
    [...view.include, ...view.exclude].map((s) => [selectorText(model, view, s), s] as const),
  );
  const out: Selector[] = [];
  const add = (selector: Selector) => {
    if (!out.includes(selector)) {
      out.push(selector);
    }
  };
  for (const line of text.split('\n')) {
    const listed = own.get(line);
    if (listed !== undefined) {
      add(listed);
      continue;
    }
    const words = line.match(/"(?:[^"\\]|\\.)*"?|,|[^\s,"]+/g) ?? [];
    if (words.length && words.every((word) => word === ',')) {
      throw notFound(model, line);
    }
    /** The tag written from word `at` on, `tag "old"` (or `tag old`). */
    const tagAt = (at: number) => {
      const name = words[at] === 'tag' ? words[at + 1] : undefined;
      return name !== undefined && name !== ',' ? `tag:${unquoted(name)}` : '';
    };
    for (let i = 0; i < words.length; i++) {
      const word = words[i]!;
      if (word === ',') {
        continue;
      }
      const kind = kinds.includes(word);
      const tag = tagAt(i);
      const of = kind ? tagAt(i + 1) : '';
      const element = elementNamed(model, view, word);
      if (tag) {
        add(tag);
        i++;
      } else if (of) {
        add(`kind:${word} ${of}`);
        i += 2;
      } else if (word === '*' || word === '**') {
        add(word);
      } else if (element !== undefined) {
        if (tagAt(i + 1)) {
          throw new Error(
            `"${word}" is an element, and a tag after a name goes with a kind, such as container tag "old"; put a comma between the two`,
          );
        }
        add(element);
      } else if (kind) {
        add(`kind:${word}`);
      } else {
        throw notFound(model, word);
      }
    }
  }
  return out;
}

/** What to tell the person about a word that no selector is. */
const notFound = (model: Model, word: string): Error =>
  new Error(
    (model.scenarios ?? []).some((s) => s.id === word)
      ? `${named(word)} is a scenario: pick it in View of`
      : `${named(word)} is not an element or a kind of this diagram; a tag is written tag "old"`,
  );

/** The element a name finds in a view: inside what the view is of first, as the text reads it. */
export function elementNamed(model: Model, view: View, name: string): string | undefined {
  const has = (id: string) => (Object.hasOwn(model.elements, id) ? id : undefined);
  if (name.startsWith('.')) {
    return has(name.slice(1));
  }
  const scope = view.scenario === undefined && view.scope ? view.scope.split('.') : [];
  for (let depth = scope.length; depth > 0; depth--) {
    const found = has([...scope.slice(0, depth), name].join('.'));
    if (found) {
      return found;
    }
  }
  return has(name);
}
