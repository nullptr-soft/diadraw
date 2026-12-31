import { type EditorState, type Extension, StateEffect, StateField } from '@codemirror/state';
import { Decoration, type DecorationSet, EditorView } from '@codemirror/view';

/** A range of the text, in UTF-16 offsets. */
export interface Range {
  readonly from: number;
  readonly to: number;
}

/** Marks the lines of these ranges as linked to what the canvas has selected (replaces them). */
export const setLinked = StateEffect.define<readonly Range[]>();
/** Marks the lines of these ranges as just changed (they fade out). */
export const setFlash = StateEffect.define<readonly Range[]>();
/** Marks the lines of these ranges as what a tutorial's step wrote (they stay until replaced). */
export const setWritten = StateEffect.define<readonly Range[]>();
/** Rings these ranges: what a tutorial's step points at in the text (replaces them). */
export const setRing = StateEffect.define<readonly Range[]>();

/** One line decoration for every line a range covers, each line once, in order. */
export function lineMarks(
  state: EditorState,
  ranges: readonly Range[],
  cls: string,
): DecorationSet {
  const doc = state.doc;
  const starts = new Set<number>();
  for (const r of ranges) {
    const from = Math.max(0, Math.min(r.from, doc.length));
    const to = Math.max(from, Math.min(r.to, doc.length));
    for (let line = doc.lineAt(from); ; line = doc.line(line.number + 1)) {
      starts.add(line.from);
      if (line.to >= to || line.number === doc.lines) {
        break;
      }
    }
  }
  const mark = Decoration.line({ class: cls });
  return Decoration.set(
    [...starts].sort((a, b) => a - b).map((at) => mark.range(at)),
    true,
  );
}

/**
 * An editor extension that marks lines of the text with a class. `effect` sets which, and the marks
 * move with the text as it is edited.
 */
const field = (effect: typeof setLinked, cls: string) =>
  StateField.define<DecorationSet>({
    create: () => Decoration.none,
    update(marks, tr) {
      let next = marks.map(tr.changes);
      for (const e of tr.effects) {
        if (e.is(effect)) {
          next = lineMarks(tr.state, e.value, cls);
        }
      }
      return next;
    },
    provide: (f) => EditorView.decorations.from(f),
  });

const linked = field(setLinked, 'cm-linked');
const flashed = field(setFlash, 'cm-flash');
const written = field(setWritten, 'cm-written');

/** One mark for every range that is not empty, in order, clamped to the text. */
export function rangeMarks(
  state: EditorState,
  ranges: readonly Range[],
  cls: string,
): DecorationSet {
  const length = state.doc.length;
  const mark = Decoration.mark({ class: cls });
  return Decoration.set(
    ranges
      .map((r) => ({ from: Math.max(0, Math.min(r.from, length)), to: Math.min(r.to, length) }))
      .filter((r) => r.from < r.to)
      .map((r) => mark.range(r.from, r.to)),
    true,
  );
}

const ringed = StateField.define<DecorationSet>({
  create: () => Decoration.none,
  update(marks, tr) {
    let next = marks.map(tr.changes);
    for (const e of tr.effects) {
      if (e.is(setRing)) {
        next = rangeMarks(tr.state, e.value, 'cm-ring');
      }
    }
    return next;
  },
  provide: (f) => EditorView.decorations.from(f),
});

/**
 * The lines of the text that the canvas points at: the declarations of what is selected there
 * (`cm-linked`, a tint and an accent bar beside it, like the canvas's own linked outline) and the
 * lines a canvas edit just changed (`cm-flash`, a tint that fades out). And a tutorial's marks:
 * the lines its step wrote (`cm-written`, a tint that stays) and the words it points at
 * (`cm-ring`, an outline in the accent colour).
 */
export const sourceMarks: Extension = [
  linked,
  flashed,
  written,
  ringed,
  EditorView.theme({
    '.cm-linked': {
      backgroundColor: 'color-mix(in srgb, var(--accent, #2563eb) 9%, transparent)',
      boxShadow: 'inset 2px 0 0 var(--accent, #2563eb)',
    },
    '.cm-flash': { animation: 'dd-flash 1.2s ease-out' },
    '.cm-written': {
      backgroundColor: 'color-mix(in srgb, var(--accent, #2563eb) 16%, transparent)',
      boxShadow: 'inset 3px 0 0 var(--accent, #2563eb)',
    },
    '.cm-ring': {
      borderRadius: '5px',
      outline: '2px solid var(--accent, #2563eb)',
      outlineOffset: '2px',
      boxShadow: '0 0 0 6px color-mix(in srgb, var(--accent, #2563eb) 24%, transparent)',
    },
    '@keyframes dd-flash': {
      from: { backgroundColor: 'color-mix(in srgb, #f59e0b 35%, transparent)' },
      to: { backgroundColor: 'transparent' },
    },
  }),
];

/** The ranges of the new text that a change wrote (an empty insertion marks its own line). */
export function changedRanges(changes: {
  iterChangedRanges(f: (fromA: number, toA: number, fromB: number, toB: number) => void): void;
}): Range[] {
  const ranges: Range[] = [];
  changes.iterChangedRanges((_fa, _ta, from, to) => ranges.push({ from, to }));
  return ranges;
}
