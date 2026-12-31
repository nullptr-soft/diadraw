import type { CompartmentDef, KindDef, Model, Operation } from '@diadraw/wasm';
import { parseStyleText, printStyleText } from './element-fields';
import type { FieldChoices } from './field-editors';
import { ordered } from './style-fields';

// The kinds a document declares (`kind phase = process { … }`) as the diagram's properties show
// them, and the operations that write them back. The core says what a kind's name, base and
// compartments can be, so nothing here checks them.

/** A declared kind as the panel edits it: a missing part is an empty field. */
export interface KindFields {
  readonly name: string;
  /** The kind it is built on: built in, a library's `alias:kind`, or another declared one. */
  readonly base: string;
  readonly shape: string;
  /** Its look, as `key=value;…`. */
  readonly style: string;
  readonly compartments: readonly CompartmentDef[];
  /** Whether it is a kind of lines: those have no shape and no compartments. */
  readonly lines: boolean;
  /** The file that declares it, when an `import` brought it: it is changed there. */
  readonly declaredIn: string;
}

/** What the fields of a kind suggest. */
export interface KindChoices {
  /** What a kind can be built on. */
  readonly bases: readonly string[];
  /** Those of them that make a kind of lines. */
  readonly lineBases: readonly string[];
  readonly shapes: readonly string[];
}

/** An edit of a kind: the one of this name, or a new one for none, gets these fields or goes. */
export interface KindEdit {
  readonly name: string | undefined;
  readonly fields: KindFields | undefined;
}

/** What the fields of a kind suggest in a document with these choices. */
export function kindChoices(choices: FieldChoices): KindChoices {
  const lineBases = ['relationship', ...choices.relationshipKinds.map((k) => k.value)];
  return {
    bases: [...choices.kinds.map((k) => k.value), 'note', ...lineBases],
    lineBases,
    shapes: choices.shapes.map((s) => s.value),
  };
}

/** Whether `name` comes down to a kind of lines through the bases of the declared kinds. */
function isForLines(kinds: ReadonlyMap<string, KindDef>, lines: ReadonlySet<string>, name: string) {
  let at: string | undefined = name;
  for (let n = 0; at !== undefined && n <= kinds.size; n++) {
    const def = kinds.get(at);
    if (!def) {
      return at === 'relationship' || lines.has(at);
    }
    at = def.base;
  }
  return false;
}

/** The kinds of a document, as fields, in its order. */
export function kindFields(model: Model, choices: FieldChoices): KindFields[] {
  const kinds = new Map((model.kinds ?? []).map((k) => [k.name, k]));
  const lines = new Set(choices.relationshipKinds.map((k) => k.value));
  return (model.kinds ?? []).map((k) => ({
    name: k.name,
    base: k.base ?? '',
    shape: k.shape ?? '',
    style: printStyleText(k.style ?? {}),
    compartments: (k.compartments ?? []).map((c) => (typeof c === 'string' ? { name: c } : c)),
    lines: isForLines(kinds, lines, k.name),
    declaredIn: k.importedFrom ?? '',
  }));
}

/** The kind that these fields say, its look in the order that it had `before`. */
function kindOf(fields: KindFields, before = fields): KindDef {
  const base = fields.base.trim();
  const shape = fields.shape.trim();
  const style = ordered(parseStyleText(before.style), parseStyleText(fields.style));
  return {
    name: fields.name.trim(),
    ...(base && { base }),
    ...(shape && { shape }),
    ...(Object.keys(style).length > 0 && { style }),
    ...(fields.compartments.length > 0 && { compartments: fields.compartments }),
  };
}

/**
 * The operation that makes an edit of a kind, or undefined when it changes nothing. A new name
 * renames the kind wherever it is named.
 */
export function kindOperation(
  before: KindFields | undefined,
  edit: KindEdit,
): Operation | undefined {
  if (edit.name === undefined) {
    return edit.fields && { type: 'addKind', kind: kindOf(edit.fields) };
  }
  if (!edit.fields) {
    return { type: 'removeKind', name: edit.name };
  }
  const kind = kindOf(edit.fields, before);
  const operations: Operation[] = [];
  if (kind.name !== edit.name) {
    operations.push({ type: 'renameKind', name: edit.name, to: kind.name });
  }
  if (!before || JSON.stringify({ ...kindOf(before), name: kind.name }) !== JSON.stringify(kind)) {
    operations.push({ type: 'updateKind', kind });
  }
  return operations.length > 1 ? { type: 'batch', operations } : operations[0];
}
