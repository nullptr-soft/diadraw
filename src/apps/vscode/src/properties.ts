import type {
  DiaDraw,
  FieldProblems,
  Model,
  Operation,
  RenderedView,
  Session,
  SourceUpdate,
} from '@diadraw/wasm';
import { insideView } from '@diadraw/web/add-menu';
import { applyFields, fieldsOf, factsProblem, localId } from '@diadraw/web/element-fields';
import { fieldChoices, selectorChoices } from '@diadraw/web/field-editors';
import { importChoices, importFields, importOperation } from '@diadraw/web/import-fields';
import type { ImportEdit } from '@diadraw/web/import-fields';
import { kindChoices, kindFields, kindOperation } from '@diadraw/web/kind-fields';
import type { KindFields } from '@diadraw/web/kind-fields';
import {
  applyRelationshipFields,
  isName,
  relationshipFieldsOf,
} from '@diadraw/web/relationship-fields';
import { reverseLine, showsElement } from '@diadraw/web/selection-edits';
import {
  BUILT_IN_THEMES,
  documentFields,
  documentOperation,
  ownStyleOperation,
  sharedStyles,
  sharedStylesOperation,
  styleOrigins,
  wantedLook,
  withOwnLook,
} from '@diadraw/web/style-fields';
import { CONTENTS_FIELDS, contentsOperation, viewContents } from '@diadraw/web/view-contents';
import {
  containerFlow,
  flowOperation,
  layoutOperation,
  viewLayout,
} from '@diadraw/web/view-layout';
import type { CanvasEdit } from './canvas-edit';

/** The element or relationship whose properties are shown. */
export interface Subject {
  kind: 'element' | 'relationship';
  id: string;
}

/** What the properties panel shows: one item, or the diagram, whose `id` is its view. */
export type Inspection = Subject | { kind: 'document'; id: string };

/**
 * What the panel shows for the diagram: its theme, layout, contents, kinds and imports, and the
 * values to choose from.
 */
export function describeDiagram(dd: DiaDraw, session: Session, view: string) {
  const { model } = session.state();
  const palette = model.libraries?.length ? dd.palette(model) : undefined;
  const choices = fieldChoices(model, palette?.items, palette?.relationshipKinds);
  const libraries = dd.libraries();
  return {
    fields: documentFields(model, view),
    layout: viewLayout(model, view),
    contents: viewContents(model, view),
    selectors: selectorChoices(choices),
    kinds: kindFields(model, choices),
    kindChoices: kindChoices(choices),
    imports: importFields(model, libraries),
    importChoices: importChoices(model, libraries),
  };
}

/** The properties of a diagram, as sent to the webview. */
export type DiagramProperties = ReturnType<typeof describeDiagram>;

/**
 * The choices for a field of the diagram, with a title: the view's theme or notation, or the
 * document's theme or base theme. Throws for any other field.
 */
export function diagramOptions(dd: DiaDraw, session: Session, view: string, field: unknown) {
  const { model } = session.state();
  if (field === 'viewNotation') {
    const notations = model.libraries?.length ? dd.palette(model).notations : [];
    return {
      title: `Notation for ${view}`,
      items: [
        { label: 'Library default', value: '' },
        ...(notations ?? []).map((n) => ({ label: n.ref, description: n.label, value: n.ref })),
      ],
    };
  }
  if (field !== 'viewTheme' && field !== 'theme' && field !== 'extends') {
    throw new Error('Unknown diagram field.');
  }
  const themes = new Set<string>(BUILT_IN_THEMES);
  for (const theme of model.themes ?? []) {
    themes.add(theme.name);
  }
  if (field === 'extends') {
    const name = documentFields(model, view).declared;
    if (name) {
      themes.delete(name);
    }
  }
  return {
    title:
      field === 'viewTheme'
        ? `Theme for ${view}`
        : field === 'extends'
          ? 'Base theme'
          : 'Diagram theme',
    items: [
      { label: field === 'viewTheme' ? 'Document default' : 'Use default', value: '' },
      ...[...themes].map((name) => ({ label: name, value: name })),
    ],
  };
}

/**
 * Applies the theme fields changed in the diagram panel. Throws when the view is gone, or when the
 * active theme is no longer the one the panel showed, so an edit never lands on another
 * declaration. An edit that leaves an error is undone and throws.
 */
export function editDiagram(session: Session, view: string, patch: unknown): CanvasEdit {
  const { model } = session.state();
  if (!Object.hasOwn(model.views, view)) {
    throw new Error('This view is no longer available.');
  }
  const original = documentFields(model, view);
  const typed = fields(original, patch);
  if (typed.declared !== original.declared) {
    throw new Error('The active theme changed. Check the diagram properties.');
  }
  return applyDiagram(session, documentOperation(model, view, typed));
}

/**
 * Removes the declared theme that the view is drawn with; what used it takes the one it extends.
 * Throws when that is no longer `name`, the one the panel showed.
 */
export function removeTheme(session: Session, view: string, name: unknown): CanvasEdit {
  const { declared } = documentFields(session.state().model, view);
  if (!declared || name !== declared) {
    throw new Error('The active theme changed. Check the diagram properties.');
  }
  return applyDiagram(session, { type: 'removeTheme', name: declared });
}

/** The compartment options that a message can carry, each with its type. */
const COMPARTMENT_KEYS = {
  name: 'string',
  title: 'string',
  keepEmpty: 'boolean',
  placement: 'string',
} as const;

/** The fields of a kind that a message carries. Throws when it is not one. */
function kindMessage(value: unknown): KindFields {
  const { name, base, shape, style, compartments } = (value ?? {}) as Partial<
    Record<keyof KindFields, unknown>
  >;
  /** Whether `c` is a compartment and nothing else. */
  const compartment = (c: unknown): boolean =>
    typeof c === 'object' &&
    c !== null &&
    typeof (c as { name?: unknown }).name === 'string' &&
    Object.entries(c).every(
      ([key, v]) =>
        Object.hasOwn(COMPARTMENT_KEYS, key) &&
        typeof v === COMPARTMENT_KEYS[key as keyof typeof COMPARTMENT_KEYS],
    );
  if (
    typeof name !== 'string' ||
    typeof base !== 'string' ||
    typeof shape !== 'string' ||
    typeof style !== 'string' ||
    !Array.isArray(compartments) ||
    !compartments.every(compartment)
  ) {
    throw new Error('Invalid kind.');
  }
  return { name, base, shape, style, compartments, lines: false, declaredIn: '' };
}

/**
 * Adds, changes, renames or removes a kind the document declares: `value` is the panel's KindEdit.
 * Throws when the kind it is about is gone.
 */
export function editKind(session: Session, view: string, value: unknown): CanvasEdit {
  const { model } = session.state();
  if (!Object.hasOwn(model.views, view)) {
    throw new Error('This view is no longer available.');
  }
  const { name, fields: typed } = (value ?? {}) as { name?: unknown; fields?: unknown };
  if ((name !== undefined && typeof name !== 'string') || (name === undefined && !typed)) {
    throw new Error('Invalid kind.');
  }
  const before = kindFields(model, fieldChoices(model)).find((k) => k.name === name);
  if (name !== undefined && !before) {
    throw new Error(`There is no kind "${name}" now. Check the diagram properties.`);
  }
  const fields = typed === undefined ? undefined : kindMessage(typed);
  return applyDiagram(session, kindOperation(before, { name, fields }));
}

/** The edit of the imports that a message carries. Throws when it is not one. */
function importMessage(message: unknown): ImportEdit {
  const { type, name, id, file, value } = (message ?? {}) as Record<string, unknown>;
  if (type === 'add' && typeof name === 'string') {
    return { type, name };
  }
  if (type === 'remove' && typeof id === 'string' && typeof file === 'boolean') {
    return { type, id, file };
  }
  if (
    (type === 'alias' || type === 'version') &&
    typeof id === 'string' &&
    typeof value === 'string'
  ) {
    return { type, id, value };
  }
  throw new Error('Invalid import.');
}

/** Adds, changes or removes an `import` of the document: `value` is the panel's ImportEdit. */
export function editImport(
  dd: DiaDraw,
  session: Session,
  view: string,
  value: unknown,
): CanvasEdit {
  if (!Object.hasOwn(session.state().model.views, view)) {
    throw new Error('This view is no longer available.');
  }
  return applyDiagram(
    session,
    importOperation(importMessage(value), dd.libraries(), (name) => session.newLibraryAlias(name)),
  );
}

/** Sets one part of the view's layout: `value` is the panel's field and its text. */
export function editLayout(session: Session, view: string, value: unknown): CanvasEdit {
  const { model } = session.state();
  if (!Object.hasOwn(model.views, view)) {
    throw new Error('This view is no longer available.');
  }
  const { field, value: text } = (value ?? {}) as { field?: unknown; value?: unknown };
  if (
    (field !== 'algorithm' && field !== 'direction' && field !== 'spacing') ||
    typeof text !== 'string'
  ) {
    throw new Error('Invalid layout field.');
  }
  return applyDiagram(session, layoutOperation(model, view, field, text));
}

/** Sets one part of what the view is of and shows: `value` is the panel's field and its text. */
export function editContents(
  dd: DiaDraw,
  session: Session,
  view: string,
  value: unknown,
): CanvasEdit {
  const { model } = session.state();
  if (!Object.hasOwn(model.views, view)) {
    throw new Error('This view is no longer available.');
  }
  const { field, value: text } = (value ?? {}) as { field?: unknown; value?: unknown };
  const known = CONTENTS_FIELDS.find((f) => f === field);
  if (!known || typeof text !== 'string') {
    throw new Error('Invalid view field.');
  }
  const palette = model.libraries?.length ? dd.palette(model) : undefined;
  const kinds = fieldChoices(model, palette?.items).kinds.map((k) => k.value);
  return applyDiagram(session, contentsOperation(model, view, known, text, kinds));
}

/** Applies an edit of the document's properties, or leaves the text alone when it is refused. */
function applyDiagram(session: Session, operation: Operation | undefined): CanvasEdit {
  if (!operation) {
    return { update: undefined };
  }
  const before = session.source;
  try {
    const update = session.apply(operation);
    const error = session.state().diagnostics.find((d) => d.severity === 'error');
    if (error) {
      throw new Error(error.message);
    }
    return { update };
  } catch (error) {
    if (session.source !== before) {
      session.setSource(before);
    }
    throw error;
  }
}

/** The item this message is about, if the drawing shows it; otherwise undefined. */
export function visibleSubject(
  drawing: RenderedView,
  kind: unknown,
  id: unknown,
): Subject | undefined {
  if (typeof id !== 'string') {
    return;
  }
  if (kind === 'element' && showsElement(drawing, id)) {
    return { kind, id };
  }
  if (kind === 'relationship' && Object.hasOwn(drawing.ends, id)) {
    return { kind, id };
  }
  return;
}

/** A canvas selection that holds only this item. */
const selection = (subject: Subject) =>
  subject.kind === 'element'
    ? { elements: [subject.id], relationships: [] }
    : { elements: [], relationships: [subject.id] };

/**
 * What the panel shows for one element or relationship: its fields, with its own look applied, the
 * values to choose from, and what else can be done with it. Undefined when the model does not have
 * it.
 */
export function describeProperties(
  dd: DiaDraw,
  session: Session,
  view: string,
  subject: Subject,
  drawing: RenderedView,
) {
  const { model } = session.state();
  const { id, kind } = subject;
  const element = kind === 'element' ? model.elements[id] : undefined;
  const line = kind === 'relationship' ? model.relationships[id] : undefined;
  if (!element && !line) {
    return;
  }
  const palette = model.libraries?.length ? dd.palette(model) : undefined;
  const shown = element && withOwnLook(model, element);
  return {
    element: shown,
    interior: element ? insideView(model, id) : undefined,
    relationship: line && withOwnLook(model, line),
    choices: fieldChoices(model, palette?.items, palette?.relationshipKinds),
    flow: element && containerFlow(model, drawing, id),
    sharedStyles: element ? sharedStyles(model, element) : '',
    origins: element ? styleOrigins(model, element, view) : {},
    factPickers: element ? session.elementFactPickers(id) : [],
    factsHint: element ? session.elementFactsHint(id) : session.relationshipFactsHint(id),
    port: !!element && session.isPort(id),
    body: !!element && (session.takesBodyFill(id) || shown?.style?.bodyFill !== undefined),
    swatches: session.styleSwatches(view, selection(subject)),
  };
}

/** The properties of one item, as sent to the webview. */
export type Properties = NonNullable<ReturnType<typeof describeProperties>>;

/** The webview can only change text fields belonging to the current item. The
 * extension resolves references and builds operations against its own model. */
function fields<T extends object>(original: T, patch: unknown): T {
  if (!patch || typeof patch !== 'object' || Array.isArray(patch)) {
    throw new Error('Expected property fields.');
  }
  for (const [key, value] of Object.entries(patch)) {
    if (!Object.hasOwn(original, key) || typeof value !== 'string') {
      throw new Error('Invalid property field.');
    }
  }
  return { ...original, ...patch };
}

/**
 * An edit of an item's fields that is checked but not applied: the problems by field, and a
 * function that applies it. That one passes each source update to `record` and returns the item's
 * id, which a rename changes.
 */
interface Plan {
  problems: FieldProblems;
  apply: (record: (update: SourceUpdate | undefined) => void) => string;
}

/** Plans an edit of an element: its name and id, facts, shared styles and own look. */
function elementPlan(session: Session, model: Model, id: string, patch: unknown): Plan {
  const before = model.elements[id]!;
  const shown = withOwnLook(model, before);
  const shared = sharedStyles(model, before);
  const typed = fields({ ...fieldsOf(shown), sharedStyles: shared }, patch);
  const edited = applyFields(
    shown,
    typed,
    (name) => isName(name) && !model.elements[name] && !!model.relationships[name],
  );
  const next = typed.id.trim();
  const problems = { ...session.elementProblems(edited, next) };
  const facts = factsProblem(typed.facts);
  if (facts) {
    problems.facts = facts;
  }
  if (typed.sharedStyles !== shared) {
    try {
      sharedStylesOperation(model, edited, typed.sharedStyles);
    } catch (error) {
      problems.sharedStyles = (error as Error).message;
    }
  }
  return {
    problems,
    apply: (record) => {
      const renamed = next !== localId(before);
      const rename = renamed ? session.renameElement(id, next) : undefined;
      record(rename?.update);
      const currentId = rename?.id ?? id;
      const current = renamed ? session.state().model : model;
      const original = current.elements[currentId]!;
      const name = edited.name === before.name ? original.name : edited.name;
      let element = { ...edited, id: currentId, name };
      let look: ReturnType<typeof wantedLook> | undefined;
      if (
        edited.shape !== shown.shape ||
        JSON.stringify(edited.style ?? {}) !== JSON.stringify(shown.style ?? {})
      ) {
        look = wantedLook(edited.shape, edited.style);
      }
      const { shape: _shape, style: _style, ...rest } = element;
      element = {
        ...rest,
        ...(original.shape !== undefined && { shape: original.shape }),
        ...(original.style !== undefined && { style: original.style }),
      };
      element = session.markElementFacts(element);
      const operations: Operation[] = [];
      if (JSON.stringify(element) !== JSON.stringify(original)) {
        operations.push({ type: 'updateElement', element });
      }
      if (typed.sharedStyles !== shared) {
        const op = sharedStylesOperation(current, element, typed.sharedStyles);
        if (op) {
          operations.push(op);
        }
      }
      if (operations.length) {
        record(
          session.apply(operations.length === 1 ? operations[0]! : { type: 'batch', operations }),
        );
      }
      if (look) {
        const own = ownStyleOperation(session.state().model, currentId, look);
        if (own) {
          record(session.apply(own));
        }
      }
      return currentId;
    },
  };
}

/** Plans an edit of a relationship: its name, ends, facts and own look. */
function linePlan(session: Session, model: Model, id: string, patch: unknown): Plan {
  const before = model.relationships[id]!;
  const shown = withOwnLook(model, before);
  const typed = fields(relationshipFieldsOf(shown), patch);
  const { relationship, name } = applyRelationshipFields(shown, typed);
  const problems = { ...session.relationshipProblems(relationship, name) };
  const facts = factsProblem(typed.facts);
  if (facts) {
    problems.facts = facts;
  }
  return {
    problems,
    apply: (record) => {
      let line = relationship;
      let next = name;
      let look: ReturnType<typeof wantedLook> | undefined;
      if (JSON.stringify(line.style ?? {}) !== JSON.stringify(shown.style ?? {})) {
        look = wantedLook(undefined, line.style);
        if (Object.keys(look).length && !name) {
          if (isName(id)) {
            throw new Error('A styled connection needs a name.');
          }
          next = session.lineName(id);
        }
      }
      const { style: _style, ...rest } = line;
      line = { ...rest, ...(before.style !== undefined && { style: before.style }) };
      // Clear the block before removing its name. For a new block, name the line first.
      if (look && !Object.keys(look).length) {
        const clear = ownStyleOperation(model, id, {});
        if (clear) {
          record(session.apply(clear));
        }
      }
      const result = session.updateRelationship(line, next);
      record(result.update);
      if (look && Object.keys(look).length) {
        const own = ownStyleOperation(session.state().model, result.id, look);
        if (own) {
          record(session.apply(own));
        }
      }
      return result.id;
    },
  };
}

/** Plans the edit of an item from the fields typed in the panel. Throws when the item is gone. */
export function propertyPlan(session: Session, subject: Subject, patch: unknown): Plan {
  const { model } = session.state();
  const { kind, id } = subject;
  if (kind === 'element' && Object.hasOwn(model.elements, id)) {
    return elementPlan(session, model, id, patch);
  }
  if (kind === 'relationship' && Object.hasOwn(model.relationships, id)) {
    return linePlan(session, model, id, patch);
  }
  throw new Error('This item is no longer available.');
}

/** Several core operations can make one property edit. Only publish the final
 * text, and undo partial operations in the session if a later one fails. */
export function editProperties(
  session: Session,
  view: string,
  subject: Subject,
  action: unknown,
  value: unknown,
): CanvasEdit {
  const before = session.source;
  let id = subject.id;
  let update: SourceUpdate | undefined;
  try {
    if (action === 'fields') {
      const plan = propertyPlan(session, subject, value);
      const problem = Object.values(plan.problems)[0];
      if (problem) {
        throw new Error(problem);
      }
      // Single updates have precise text edits. Later operations use offsets
      // relative to intermediate text, so publish their combined result once.
      const updates: SourceUpdate[] = [];
      id = plan.apply((result) => {
        if (result) {
          updates.push(result);
        }
      });
      if (updates.length === 1) {
        update = updates[0];
      }
    } else if (action === 'reverse' && subject.kind === 'relationship') {
      const lines = session.state().model.relationships;
      const line = lines[id]!;
      update = session.apply(reverseLine(line));
      // Unnamed lines derive their id from both ends when the source is reparsed.
      const reversed = Object.values(session.state().model.relationships).find(
        (r) =>
          r.source.element === line.target.element &&
          r.target.element === line.source.element &&
          r.source.relationship === line.target.relationship &&
          r.target.relationship === line.source.relationship &&
          (!Object.hasOwn(lines, r.id) || r.id === id),
      );
      id = reversed?.id ?? id;
    } else if (action === 'direction' && subject.kind === 'element' && typeof value === 'string') {
      const operation = flowOperation(session.state().model, view, id, value);
      update = operation && session.apply(operation);
    } else if (
      action === 'tag' &&
      typeof value === 'string' &&
      session.styleSwatches(view, selection(subject)).some((s) => s.tag === value)
    ) {
      update = session.setStyleTag(view, selection(subject), value);
    } else {
      throw new Error('Invalid property action.');
    }
    if (!update && session.source !== before) {
      const { diagnostics } = session.state();
      update = { source: session.source, diagnostics, edits: [], minimal: false };
    }
    return { update, selection: selection({ ...subject, id }) };
  } catch (error) {
    if (session.source !== before) {
      session.setSource(before);
    }
    throw error;
  }
}
