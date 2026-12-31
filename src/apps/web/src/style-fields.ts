import type { Element, Model, Operation, Relationship, StyleRule, ThemeDef } from '@diadraw/wasm';
import { parseStyleText, printStyleText, quote, unquote } from './element-fields';
import { isName } from './relationship-fields';

// `style` blocks and themes as inspector fields, and the operations that write them back. A block
// is one `selector: key=value;…` line:
// `container: fill=#438dd5`, `tag "external": dashed=1`, `relationship tag "async": dashed=1`.

/** A style's keys and values. */
type Style = Readonly<Record<string, string>>;

/** The themes the core draws without a declaration. */
export const BUILT_IN_THEMES = [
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
] as const;

/** What a block applies to, as written after `style`. */
export function printSelector(rule: StyleRule): string {
  let out =
    rule.target === 'relationships'
      ? `relationship${rule.kind !== undefined ? ` ${rule.kind}` : ''}`
      : (rule.kind ?? (rule.tag ? '' : '*'));
  if (rule.tag !== undefined) {
    out += `${out ? ' ' : ''}tag ${quote(rule.tag)}`;
  }
  return out;
}

/** Reads the selector of a style rule. Throws with what a selector can be when it is not one. */
function parseSelector(text: string): StyleRule {
  const bad = new Error(
    `"${text.trim()}" is not a selector: write *, a kind or an element, tag "…", one of those and a tag, or relationship and an optional relationship kind`,
  );
  let rest = text.trim();
  const word = (w: string) => rest === w || rest.startsWith(`${w} `) || rest.startsWith(`${w}\t`);
  let target: StyleRule['target'] = 'elements';
  let kind: string | undefined;
  let tag: string | undefined;
  if (word('relationship')) {
    target = 'relationships';
    rest = rest.slice(12).trim();
    if (rest && !word('tag')) {
      const end = rest.search(/[ \t]|$/);
      kind = rest.slice(0, end);
      rest = rest.slice(end).trim();
    }
  } else if (rest.startsWith('*')) {
    rest = rest.slice(1).trim();
  } else if (!word('tag')) {
    const end = rest.search(/[ \t]|$/);
    if (end === 0) {
      throw bad;
    }
    kind = rest.slice(0, end);
    rest = rest.slice(end).trim();
  }
  if (rest) {
    if (!word('tag')) {
      throw bad;
    }
    rest = rest.slice(3).trim();
    tag = rest.length >= 2 && rest.startsWith('"') && rest.endsWith('"') ? unquote(rest) : rest;
    if (!tag) {
      throw bad;
    }
  }
  return {
    target,
    ...(kind !== undefined && { kind }),
    ...(tag !== undefined && { tag }),
    style: {},
  };
}

/** `name` or a library's `alias:name`, as a kind or a shape is written. */
const qualifiedName = (s: string): boolean => {
  const parts = s.split(':');
  return parts.length <= 2 && parts.every(isName);
};

/** A name written as a word: an element's `a.b.c` or a library's `alias:name`. */
const wordName = (s: string): boolean => s.split('.').every(isName) || qualifiedName(s);

/** Why the core would refuse to add a block: a kind, a shape or a key that is not a name. */
function ruleProblem(rule: StyleRule): string | undefined {
  // A kind, a library's kind (`alias:kind`) or an element's id (names joined by dots).
  if (rule.kind !== undefined && (!wordName(rule.kind) || rule.kind === 'tag')) {
    return `Kind "${rule.kind}" of a style block is not a name`;
  }
  const shape = rule.style.shape;
  if (shape !== undefined && !qualifiedName(shape)) {
    return `Shape "${shape}" of a style block is not a name`;
  }
  const key = Object.keys(rule.style).find((k) => !isName(k));
  return key === undefined ? undefined : `Key "${key}" of a style block is not a name`;
}

/** The colon that ends a line's selector, or -1. */
function colonOf(line: string): number {
  // The last colon outside quotes before the first `=` outside them: a selector may hold a
  // library's colon (`uml:inherits`), and keys never do.
  let quoted = false;
  let colon = -1;
  for (let i = 0; i < line.length; i++) {
    if (line[i] === '\\' && quoted) {
      i++;
    } else if (line[i] === '"') {
      quoted = !quoted;
    } else if (!quoted && line[i] === '=') {
      return colon;
    } else if (!quoted && line[i] === ':') {
      colon = i;
    }
  }
  // No keys: a colon between two words is a library's (`uml:class`), not the selector's end.
  if (colon > 0 && /\w/.test(line[colon - 1] ?? '') && /\w/.test(line[colon + 1] ?? '')) {
    return -1;
  }
  return colon;
}

/**
 * The rules at the indices in `shown` as text, one for each line: a selector and its style. Indices
 * past the end are skipped.
 */
export function styleLines(rules: readonly StyleRule[], shown: readonly number[]): string {
  return shown
    .filter((i) => i < rules.length)
    .map((i) => `${printSelector(rules[i]!)}: ${printStyleText(rules[i]!.style)}`)
    .join('\n');
}

/** Reads lines as `styleLines` writes them; throws with the line number when one cannot be read. */
export function parseStyleLines(text: string): StyleRule[] {
  const out: StyleRule[] = [];
  text.split('\n').forEach((raw, i) => {
    const line = raw.trim();
    if (!line) {
      return;
    }
    const colon = colonOf(line);
    if (colon < 0) {
      throw new Error(
        `Line ${i + 1}: write a selector, a colon and the keys: container: fill=#438dd5`,
      );
    }
    let rule: StyleRule;
    try {
      rule = parseSelector(line.slice(0, colon));
    } catch (e) {
      throw new Error(`Line ${i + 1}: ${(e as Error).message}`);
    }
    const parsed = { ...rule, style: parseStyleText(line.slice(colon + 1).trim()) };
    // As adding the block would refuse it (the core's StyleRule::problem), so the line is named.
    const problem = ruleProblem(parsed);
    if (problem) {
      throw new Error(`Line ${i + 1}: ${problem}`);
    }
    out.push(parsed);
  });
  return out;
}

/** `after` with the keys `before` has first, in `before`'s order. */
export function ordered(before: Style, after: Style): Record<string, string> {
  const out: Record<string, string> = {};
  for (const k of Object.keys(before)) {
    if (k in after) {
      out[k] = after[k]!;
    }
  }
  for (const [k, v] of Object.entries(after)) {
    if (!(k in before)) {
      out[k] = v;
    }
  }
  return out;
}

/** One operation that does all of these. */
const one = (ops: Operation[]): Operation =>
  ops.length === 1 ? ops[0]! : { type: 'batch', operations: ops };

/**
 * The operation that turns the blocks at `shown` (ascending indices into `rules`) into `wanted`:
 * blocks are matched by selector, changed ones updated in place, dropped ones removed and new ones
 * added after the last shown block. Undefined when nothing changes.
 */
export function styleOperation(
  rules: readonly StyleRule[],
  shown: readonly number[],
  wanted: StyleRule[],
): Operation | undefined {
  const n = shown.length;
  const m = wanted.length;
  const sel = (r: StyleRule) => printSelector(r);
  const lcs = Array.from({ length: n + 1 }, () => new Array<number>(m + 1).fill(0));
  for (let a = n - 1; a >= 0; a--) {
    for (let b = m - 1; b >= 0; b--) {
      lcs[a]![b] =
        sel(rules[shown[a]!]!) === sel(wanted[b]!)
          ? lcs[a + 1]![b + 1]! + 1
          : Math.max(lcs[a + 1]![b]!, lcs[a]![b + 1]!);
    }
  }
  const match: (number | undefined)[] = new Array(n).fill(undefined);
  let a = 0;
  let b = 0;
  let gapA = 0;
  let gapB = 0;
  const pairGap = (toA: number, toB: number) => {
    for (; gapA < toA && gapB < toB; gapA++, gapB++) {
      match[gapA] = gapB;
    }
  };
  while (a < n && b < m) {
    if (sel(rules[shown[a]!]!) === sel(wanted[b]!)) {
      pairGap(a, b);
      match[a] = b;
      gapA = ++a;
      gapB = ++b;
    } else if (lcs[a + 1]![b]! >= lcs[a]![b + 1]!) {
      a++;
    } else {
      b++;
    }
  }
  pairGap(n, m);
  const placed = new Array<boolean>(m).fill(false);
  match.forEach((w, i) => {
    if (w === undefined) {
      return;
    }
    placed[w] = true;
    wanted[w] = { ...wanted[w]!, style: ordered(rules[shown[i]!]!.style, wanted[w]!.style) };
  });

  const slots: { old?: number; rule: StyleRule }[] = [];
  let next = 0;
  const flush = (upto: number) => {
    for (; next < upto; next++) {
      if (!placed[next]) {
        slots.push({ rule: wanted[next]! });
      }
    }
  };
  let at = 0;
  rules.forEach((rule, i) => {
    if (at < n && shown[at] === i) {
      const w = match[at];
      if (w !== undefined) {
        flush(w);
        slots.push({ old: i, rule: wanted[w]! });
        next = Math.max(next, w + 1);
      }
      if (++at === n) {
        flush(m);
      }
    } else {
      slots.push({ old: i, rule });
    }
  });
  flush(m);

  const ops: Operation[] = [];
  for (let i = n - 1; i >= 0; i--) {
    if (match[i] === undefined) {
      ops.push({ type: 'removeStyleRule', index: shown[i]! });
    }
  }
  slots.forEach((slot, p) => {
    if (slot.old === undefined) {
      ops.push({ type: 'addStyleRule', rule: slot.rule, index: p });
      return;
    }
    const was = rules[slot.old]!;
    const same =
      sel(was) === sel(slot.rule) && printStyleText(was.style) === printStyleText(slot.rule.style);
    if (!same) {
      ops.push({ type: 'updateStyleRule', index: p, rule: slot.rule });
    }
  });
  return ops.length ? one(ops) : undefined;
}

/** Whether a style rule applies to this element. */
export function styleApplies(rule: StyleRule, element: Element): boolean {
  return (
    rule.target === 'elements' &&
    // The kind as written, or the element by its id, as the core matches them.
    (rule.kind === undefined || rule.kind === element.kind || rule.kind === element.id) &&
    (rule.tag === undefined || element.tags.includes(rule.tag))
  );
}

/** Whether a name is a kind something uses, so a block of that name styles the kind. */
function kindInUse(model: Model, name: string): boolean {
  return (
    (model.kinds ?? []).some((k) => k.name === name) ||
    Object.values(model.elements).some((e) => e.kind === name) ||
    Object.values(model.relationships).some((r) => r.kind === name)
  );
}

/**
 * The block that names an element or a named relationship by its id and nothing else
 * (`style shop.db { … }`), whose keys the Shape and Style fields edit.
 */
export function ownStyle(model: Model, id: string): number | undefined {
  if (kindInUse(model, id)) {
    return undefined;
  }
  const i = (model.styles ?? []).findIndex(
    (r) => r.kind === id && r.tag === undefined && r.target === 'elements',
  );
  return i < 0 ? undefined : i;
}

/**
 * ownStyle for many items: the kinds in use and the blocks that name one item are read once, so a
 * copy of a whole diagram does not read them again for each item.
 */
export function ownStyles(model: Model): (id: string) => number | undefined {
  const blocks = new Map<string, number>();
  (model.styles ?? []).forEach((r, i) => {
    if (r.kind && r.tag === undefined && r.target === 'elements' && !blocks.has(r.kind)) {
      blocks.set(r.kind, i);
    }
  });
  const items = [...Object.values(model.elements), ...Object.values(model.relationships)];
  for (const kind of [...(model.kinds ?? []).map((k) => k.name), ...items.map((i) => i.kind)]) {
    if (kind) {
      blocks.delete(kind);
    }
  }
  return (id) => blocks.get(id);
}

/** The item as the inspector shows it: its own block's `shape` and other keys as its own. */
export function withOwnLook<T extends Element | Relationship>(
  model: Model,
  item: T,
  own = ownStyle(model, item.id),
): T {
  const style: Record<string, string> = { ...(own === undefined ? {} : model.styles![own]!.style) };
  const shape = style.shape;
  delete style.shape;
  const out: Record<string, unknown> = { ...item };
  delete out.shape;
  delete out.style;
  if (shape !== undefined && 'kind' in item && !('source' in item)) {
    out.shape = shape;
  }
  if (Object.keys(style).length > 0) {
    out.style = style;
  }
  return out as T;
}

/** The own block the Shape and Style fields ask for: `shape` first, then the other keys. */
export function wantedLook(shape: string | undefined, style: Style | undefined): Style {
  return { ...(shape ? { shape } : {}), ...(style ?? {}) };
}

/**
 * The operation that makes `id`'s own block say `wanted` (none when it does). Throws when `id` is also a kind in use, since a block of that name styles the kind.
 */
export function ownStyleOperation(model: Model, id: string, wanted: Style): Operation | undefined {
  const own = ownStyle(model, id);
  if (Object.keys(wanted).length === 0) {
    return own === undefined ? undefined : { type: 'removeStyleRule', index: own };
  }
  if (kindInUse(model, id)) {
    throw new Error(
      `"${id}" is also a kind: a style block of that name styles every ${id}, so it cannot have a look of its own`,
    );
  }
  const rule: StyleRule = { target: 'elements', kind: id, style: wanted };
  if (own === undefined) {
    return { type: 'addStyleRule', rule };
  }
  const was = model.styles![own]!.style;
  const style = ordered(was, wanted);
  if (printStyleText(style) === printStyleText(was)) {
    return undefined;
  }
  return { type: 'updateStyleRule', index: own, rule: { ...rule, style } };
}

/** Line `id` of `model`, if it has one: an id may be a name every object has. */
const ownLine = (model: Model, id: string): Relationship | undefined =>
  Object.hasOwn(model.relationships, id) ? model.relationships[id] : undefined;

/** What `writeRelationship` changes the document through: the app's session, with its undo. */
export interface RelationshipEdits {
  /** The model as it is, after every change made so far. */
  readonly model: () => Model | undefined;

  /** The name a route would give line `id`, from its label or else its ends; empty for none. */
  readonly lineName: (id: string) => string;

  /** Makes one change that undo takes back. */
  readonly apply: (operation: Operation) => void;

  /**
   * Writes the line as `relationship` says, under `name` when one is given, as one change: the
   * id the line then has, or nothing when the change was refused.
   */
  readonly update: (relationship: Relationship, name: string | undefined) => string | undefined;

  /** Tells the person why something was not done. */
  readonly tell: (message: string) => void;
}

/**
 * Writes a line as the properties panel edited it: `relationship` with its own look as its
 * `style`, and `name` as the Name field has it. The id the line then has, or nothing when it was
 * not written.
 *
 * A look is the `style` block that names the line, so a line given one without a name is named
 * first, and the block is a second change. Clearing a look goes the other way round.
 */
export function writeRelationship(
  edits: RelationshipEdits,
  relationship: Relationship,
  name: string | undefined,
): string | undefined {
  const model = edits.model();
  const before = model && ownLine(model, relationship.id);
  let typed = relationship;
  let look: Style | undefined;
  if (model && before) {
    if (
      JSON.stringify(relationship.style ?? {}) !==
      JSON.stringify(withOwnLook(model, before).style ?? {})
    ) {
      look = wantedLook(undefined, relationship.style);
    }
    // A line with no name, and none typed, gets the name a route would give it (from its
    // label, else its ends). A name typed is checked as typed.
    if (look && Object.keys(look).length > 0 && !name?.trim()) {
      if (isName(relationship.id)) {
        edits.tell('A styled line keeps its name: its look is the style block that names it');
        return undefined;
      }
      name = edits.lineName(relationship.id) || undefined;
    }
    const { style: _style, ...rest } = relationship;
    typed = { ...rest, ...(before.style !== undefined && { style: before.style }) };
  }
  // Clearing the style goes first, so that the name it needed may go with it.
  const clearing = look !== undefined && Object.keys(look).length === 0;
  if (clearing && model) {
    const own = ownStyleOperation(model, relationship.id, {});
    if (own) {
      edits.apply(own);
    }
  }
  const id = edits.update(typed, name);
  const now = edits.model();
  if (look && !clearing && id !== undefined && now && ownLine(now, id)) {
    try {
      const own = ownStyleOperation(now, id, look);
      if (own) {
        edits.apply(own);
      }
    } catch (error) {
      edits.tell((error as Error).message);
    }
  }
  return id;
}

/**
 * Line `id` of `model` as the properties panel would send it with the look `style` picked: the
 * line with that look as its own, and its name as the Name field has it, which is none for an id
 * derived from its ends. Nothing when the model has no such line.
 */
export function restyled(
  model: Model,
  id: string,
  style: Style,
): { readonly relationship: Relationship; readonly name: string | undefined } | undefined {
  const line = ownLine(model, id);
  return line ? { relationship: { ...line, style }, name: isName(id) ? id : undefined } : undefined;
}

/** The blocks that apply to an element, but for its own block (the Shape and Style fields). */
export function stylesFor(model: Model, element: Element): number[] {
  const own = ownStyle(model, element.id);
  return (model.styles ?? []).flatMap((rule, i) =>
    i !== own && styleApplies(rule, element) ? [i] : [],
  );
}

/** Origins for inherited values. Only explicit rules and kind definitions can
 * identify the provider more precisely than the active theme. */
export function styleOrigins(model: Model, element: Element, view: string | undefined) {
  const origins: Record<string, string> = {};
  const kind = model.kinds?.find((k) => k.name === element.kind);
  for (const key of Object.keys(kind?.style ?? {})) {
    origins[key] = 'Kind';
  }
  for (const index of stylesFor(model, element)) {
    const rule = model.styles![index]!;
    for (const key of Object.keys(rule.style)) {
      origins[key] = rule.tag ? 'Tag' : rule.kind === element.kind ? 'Kind' : 'Shared';
    }
  }
  origins.default = view && model.views[view]?.theme ? 'View' : 'Theme';
  return origins;
}

/** The element inspector's Shared styles field. */
export function sharedStyles(model: Model, element: Element): string {
  return styleLines(model.styles ?? [], stylesFor(model, element));
}

/** The operation for a typed Shared styles field; throws when a line cannot be read or does not apply. */
export function sharedStylesOperation(
  model: Model,
  element: Element,
  typed: string,
): Operation | undefined {
  const wanted = parseStyleLines(typed);
  for (const rule of wanted) {
    if (!styleApplies(rule, element)) {
      throw new Error(
        `style ${printSelector(rule)} does not apply to ${element.id}; edit it with nothing selected`,
      );
    }
  }
  return styleOperation(model.styles ?? [], stylesFor(model, element), wanted);
}

/** The document inspector's fields, as text. */
export interface DocumentFields {
  /** The model's title (`model "Shop"`). */
  readonly title: string;
  /** The model's description, its lines as they are. */
  readonly description: string;
  /** The document's `theme`. */
  readonly theme: string;
  /** The current view's own `theme`. */
  readonly viewTheme: string;
  /** The current view's `notation` (`alias:name`); empty for the libraries' own drawing. */
  readonly viewNotation: string;
  /** Every `style` block. */
  readonly styles: string;
  /** The declared theme the view is drawn with (not editable); empty for built-in ones. */
  readonly declared: string;
  /** Its name as the panel's field has it; another one than `declared` renames the theme. */
  readonly themeName: string;
  /** The file that declares it, when an `import` brought it: it is changed there. */
  readonly declaredIn: string;
  readonly extends: string;
  /** Theme-wide keys, one `key=value` per line. */
  readonly themeKeys: string;
  /** Its `style` rules, as `styleLines` writes them (`*: fill=#ffffff`, `relationship: stroke=#555555`). */
  readonly themeRules: string;
}

const THEME_META = new Set(['name', 'extends', 'rules', 'importedFrom']);

/** A theme's own keys (`background`, `fontFamily`, …), without its name, base and rules. */
function themeValues(theme: ThemeDef): Record<string, string> {
  const out: Record<string, string> = {};
  for (const [k, v] of Object.entries(theme)) {
    if (!THEME_META.has(k)) {
      out[k] = String(v);
    }
  }
  return out;
}

/** The theme a view is drawn with: its own, else the document's. */
export function viewTheme(model: Model, view: string | undefined): string | undefined {
  return (view !== undefined ? model.views[view]?.theme : undefined) ?? model.theme;
}

/** What the diagram's properties show for a document and one of its views. */
export function documentFields(model: Model, view: string | undefined): DocumentFields {
  const styles = model.styles ?? [];
  const name = viewTheme(model, view);
  const declared = (model.themes ?? []).find((t) => t.name === name);
  return {
    title: model.title ?? '',
    description: model.description ?? '',
    theme: model.theme ?? '',
    viewTheme: (view !== undefined ? model.views[view]?.theme : undefined) ?? '',
    viewNotation: (view !== undefined ? model.views[view]?.notation : undefined) ?? '',
    styles: styleLines(
      styles,
      styles.map((_, i) => i),
    ),
    declared: declared?.name ?? '',
    themeName: declared?.name ?? '',
    declaredIn: declared?.importedFrom ?? '',
    extends: declared?.extends ?? '',
    themeKeys: declared
      ? Object.entries(themeValues(declared))
          .map(([k, v]) => `${k}=${v}`)
          .join('\n')
      : '',
    themeRules: declared
      ? styleLines(
          declared.rules ?? [],
          (declared.rules ?? []).map((_, i) => i),
        )
      : '',
  };
}

/**
 * Whether there is a theme by this name. One of a library that the document imports counts, whether
 * or not the library has it.
 */
function knownTheme(model: Model, name: string): boolean {
  if ((BUILT_IN_THEMES as readonly string[]).includes(name)) {
    return true;
  }
  if ((model.themes ?? []).some((t) => t.name === name)) {
    return true;
  }
  const colon = name.indexOf(':');
  return colon > 0 && (model.libraries ?? []).some((u) => u.alias === name.slice(0, colon));
}

/**
 * The operation for typed document fields (compared with the model's). A title or description
 * typed empty, or with blanks only, clears it. A theme name that is neither built in, declared nor
 * a library's declares a new theme extending the one it replaces. Another name for the declared theme
 * renames it, wherever it is named.
 */
export function documentOperation(
  model: Model,
  view: string | undefined,
  typed: DocumentFields,
): Operation | undefined {
  const now = documentFields(model, view);
  const ops: Operation[] = [];
  const declaring: string[] = [];
  // The title and the description, trimmed: a blank field clears its part.
  // A field not typed in keeps the model's own value, blanks and all.
  if (typed.title !== now.title || typed.description !== now.description) {
    const title = typed.title === now.title ? model.title : typed.title.trim() || undefined;
    const description =
      typed.description === now.description
        ? model.description
        : typed.description.trim() || undefined;
    if (title !== model.title || description !== model.description) {
      ops.push({
        type: 'describeModel',
        ...(title !== undefined && { title }),
        ...(description !== undefined && { description }),
      });
    }
  }
  const pick = (target: string | undefined, typedName: string, was: string) => {
    const name = typedName.trim();
    if (name === was) {
      return;
    }
    if (name && !knownTheme(model, name) && !declaring.includes(name)) {
      const base = target !== undefined ? viewTheme(model, target) : model.theme;
      ops.push({
        type: 'addTheme',
        theme: {
          name,
          ...(base && base !== name && base !== 'default' && { extends: base }),
        },
      });
      declaring.push(name);
    }
    ops.push({
      type: 'setTheme',
      ...(target !== undefined && { view: target }),
      ...(name && { theme: name }),
    });
  };
  // A theme is named by a word, or a library's by alias:name; `acme.corporate` is neither.
  for (const [typedName, was] of [
    [typed.theme, now.theme],
    [typed.viewTheme, now.viewTheme],
  ] as const) {
    const name = typedName.trim();
    if (name !== was && name && !/^[A-Za-z_]\w*(?::[A-Za-z_]\w*)?$/.test(name)) {
      throw new Error("A theme is a word, or a library's alias:name, such as acme:corporate");
    }
  }
  pick(undefined, typed.theme, now.theme);
  if (view !== undefined && model.views[view]) {
    pick(view, typed.viewTheme, now.viewTheme);
  }
  const notation = typed.viewNotation.trim();
  if (view !== undefined && model.views[view] && notation !== now.viewNotation) {
    if (notation && !/^[A-Za-z_]\w*:[A-Za-z_]\w*$/.test(notation)) {
      throw new Error("A notation is a library's: write alias:name, such as er:chen");
    }
    ops.push({ type: 'setNotation', view, ...(notation && { notation }) });
  }

  if (typed.styles !== now.styles) {
    const styles = model.styles ?? [];
    const op = styleOperation(
      styles,
      styles.map((_, i) => i),
      parseStyleLines(typed.styles),
    );
    if (op) {
      ops.push(op);
    }
  }

  const declared = typed.declared
    ? (model.themes ?? []).find((t) => t.name === typed.declared)
    : undefined;
  if (
    declared &&
    (typed.extends !== now.extends ||
      typed.themeKeys !== now.themeKeys ||
      typed.themeRules !== now.themeRules)
  ) {
    const values: Record<string, string> = {};
    for (const raw of typed.themeKeys.split('\n')) {
      const line = raw.trim();
      if (!line) {
        continue;
      }
      const eq = line.indexOf('=');
      const key = (eq < 0 ? line : line.slice(0, eq)).trim();
      if (key) {
        values[key] = eq < 0 ? '' : line.slice(eq + 1).trim();
      }
    }
    let rules = declared.rules ?? [];
    if (typed.themeRules !== now.themeRules) {
      let wanted: StyleRule[];
      try {
        wanted = parseStyleLines(typed.themeRules);
      } catch (e) {
        throw new Error(`Rules, ${(e as Error).message.replace(/^L/, 'l')}`);
      }
      // A rule that keeps its selector keeps its key order.
      const used = new Set<number>();
      rules = wanted.map((rule) => {
        const at = (declared.rules ?? []).findIndex(
          (r, i) => !used.has(i) && printSelector(r) === printSelector(rule),
        );
        if (at < 0) {
          return rule;
        }
        used.add(at);
        return { ...rule, style: ordered(declared.rules![at]!.style, rule.style) };
      });
    }
    const base = typed.extends.trim();
    const theme: ThemeDef = {
      name: declared.name,
      ...(base && { extends: base }),
      ...ordered(themeValues(declared), values),
      ...(rules.length > 0 && { rules }),
    };
    if (JSON.stringify(theme) !== JSON.stringify(declared)) {
      ops.push({ type: 'updateTheme', theme });
    }
  }
  const themeName = typed.themeName.trim();
  if (declared && themeName !== declared.name) {
    if (!isName(themeName)) {
      throw new Error("A theme's name is one word: letters, digits and _, such as night");
    }
    if (knownTheme(model, themeName)) {
      throw new Error(`There is a theme “${themeName}” already: give this one another name`);
    }
    ops.push({ type: 'renameTheme', name: declared.name, to: themeName });
  }
  return ops.length ? one(ops) : undefined;
}

/** Whether a rule is a `*` block: every element, with no kind or tag. */
function everyElement(rule: StyleRule): boolean {
  return rule.target === 'elements' && rule.kind === undefined && rule.tag === undefined;
}

/**
 * Whether the document shows a kind's text beside its elements' names: not when its `*` blocks
 * say `kindText false` (the last one that sets it wins). A more specific block can still turn it
 * back on for some elements.
 */
export function showsKindText(model: Model): boolean {
  let shown = true;
  for (const rule of model.styles ?? []) {
    if (everyElement(rule) && rule.style.kindText !== undefined) {
      shown = rule.style.kindText !== '0';
    }
  }
  return shown;
}

/**
 * The operation that shows or hides the kind's text for the whole document: `kindText false` in
 * its last `*` block (a new one when it has none), and the key taken out of every other `*` block.
 * Undefined when the document already does as asked.
 */
export function kindTextOperation(model: Model, show: boolean): Operation | undefined {
  if (showsKindText(model) === show) {
    return undefined;
  }
  const rules = model.styles ?? [];
  let last = -1;
  rules.forEach((rule, i) => {
    if (everyElement(rule)) {
      last = i;
    }
  });
  const wanted: StyleRule[] = [];
  rules.forEach((rule, i) => {
    if (!everyElement(rule)) {
      wanted.push(rule);
      return;
    }
    const { kindText: _, ...style } = rule.style;
    if (!show && i === last) {
      wanted.push({ ...rule, style: { ...style, kindText: '0' } });
    } else if (Object.keys(style).length > 0 || rule.style.kindText === undefined) {
      // A block that only said kindText goes with it.
      wanted.push({ ...rule, style });
    }
  });
  if (!show && last < 0) {
    wanted.push({ target: 'elements', style: { kindText: '0' } });
  }
  return styleOperation(
    rules,
    rules.map((_, i) => i),
    wanted,
  );
}
