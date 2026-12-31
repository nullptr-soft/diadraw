import { foldService, LanguageSupport, StreamLanguage } from '@codemirror/language';
import type { Diagnostic as LintDiagnostic } from '@codemirror/lint';
import { forceLinting, linter } from '@codemirror/lint';
import type { ChangeSet, Extension, Text } from '@codemirror/state';
import { StateEffect, StateField } from '@codemirror/state';
import type { EditorView } from '@codemirror/view';
import type { Diagnostic, FoldRange } from '@diadraw/wasm';

/**
 * DiaDraw highlighting for CodeMirror. The grammar itself lives in the C++ core; the editor only
 * needs tokens, so a small stream tokenizer does: keywords, names being declared, element kinds,
 * strings, numbers, comments and arrows. Diagnostics come from the core (see `diadraw`).
 */
const KEYWORDS = new Set(
  (
    'use import as model view of group classifier shape tag description include exclude layout direction ' +
    'spacing pin at below above first last left right up down align horizontally vertically order ' +
    'style prop size route via from to scenario activate deactivate over divider delay ' +
    'ref autonumber alt opt loop par critical break else note theme notation relationship extends kind text box legend around rotate ' +
    'multiplicity on compartment source target navigable not composite shared owned qualifier ' +
    'in new lost found destroy coregion continuation invariant time duration before seq strict neg assert ignore consider connector'
  ).split(' '),
);

/** What the highlighter remembers from one line to the next. */
interface State {
  inComment: boolean;
  /** Inside a block string, `"""` … `"""`, which spans lines. */
  inBlockString: boolean;
  /** The next identifier is an element kind (after `name =`). */
  expectKind: boolean;
  /** The next name is the kind in an arrow (after `-[`). */
  inArrowKind: boolean;
}

const language = StreamLanguage.define<State>({
  name: 'diadraw',
  startState: () => ({
    inComment: false,
    inBlockString: false,
    expectKind: false,
    inArrowKind: false,
  }),
  token(stream, state) {
    if (state.inBlockString) {
      // Up to the closing `"""`, skipping escapes, or the rest of the line.
      if (stream.match(/^(?:[^"\\]|\\.|\\$|"(?!""))*"""/)) {
        state.inBlockString = false;
      } else {
        stream.skipToEnd();
      }
      return 'string';
    }
    if (state.inComment) {
      if (stream.skipTo('*/')) {
        stream.match('*/');
        state.inComment = false;
      } else {
        stream.skipToEnd();
      }
      return 'comment';
    }
    if (stream.eatSpace()) {
      return null;
    }
    if (stream.match('//')) {
      stream.skipToEnd();
      return 'comment';
    }
    if (stream.match('/*')) {
      state.inComment = true;
      return 'comment';
    }
    if (stream.match('"""')) {
      state.inBlockString = true;
      return 'string';
    }
    if (stream.match(/^"(?:[^"\\\n]|\\.)*"?/)) {
      return 'string';
    }
    if (stream.match(/^-?\d+(?:\.\d+)?/)) {
      return 'number';
    }
    // `#2` in `route a -> b #2`: an error (a line among others is named), read so it can say so.
    if (stream.match(/^#\d+/)) {
      return 'number';
    }
    // `-[uml:inherits]->`: the arrow's ends are operators, the kind between them a type.
    if (stream.match(/^<?-\[/)) {
      state.inArrowKind = true;
      return 'operator';
    }
    if (state.inArrowKind) {
      state.inArrowKind = false;
      if (stream.match(/^[A-Za-z_]\w*(?:[.:][A-Za-z_]\w*)*/)) {
        return 'typeName';
      }
    }
    if (stream.match(/^(?:\]->|-->|->>|<->|->)/)) {
      return 'operator';
    }
    if (stream.match(/^[{}]/)) {
      return 'bracket';
    }
    if (stream.match('=')) {
      state.expectKind = true;
      return 'operator';
    }
    const word = stream.match(/^[A-Za-z_]\w*/) as RegExpMatchArray | null;
    if (word) {
      if (state.expectKind) {
        state.expectKind = false;
        // In `name = a.b -> c` the word after `=` is an endpoint, not a kind.
        if (stream.match(/^(?:\.[A-Za-z_]\w*)*\s*(?:-->|<->|->|<?-\[)/, false)) {
          return 'variableName';
        }
        // A library's kind, `alias:kind`, is one name (`alias.kind` too, the old spelling that
        // the core reports).
        stream.match(/^[.:][A-Za-z_]\w*/);
        return 'typeName';
      }
      // A library's name, `alias:name`: a kind, a shape, a theme or a notation.
      if (stream.match(/^:[A-Za-z_]\w*/)) {
        return 'typeName';
      }
      if (stream.match(/^\s*=(?!=)/, false)) {
        return 'definition';
      }
      return KEYWORDS.has(word[0]) ? 'keyword' : 'variableName';
    }
    stream.next();
    return null;
  },
  languageData: { commentTokens: { line: '//', block: { open: '/*', close: '*/' } } },
});

/**
 * The characters that decide where blocks open and close: braces, what starts and ends strings and
 * comments, and line breaks.
 */
const BLOCK_MARK = /[{}"\\/*\r\n]/;

/**
 * Whether a change leaves every block and its lines as they were, only moved along: it puts in and
 * takes out no BLOCK_MARK, and neither parts two that stood together (`//`) nor joins two.
 */
function keepsBlocks(changes: ChangeSet, before: Text): boolean {
  let keeps = true;
  changes.iterChanges((from, to, _fromB, _toB, inserted) => {
    const marked = (a: number, b: number) => BLOCK_MARK.test(before.sliceString(a, b));
    keeps &&=
      !BLOCK_MARK.test(inserted.toString()) &&
      !marked(from, to) &&
      !(
        (from === to || !inserted.length) &&
        marked(Math.max(from - 1, 0), from) &&
        marked(to, to + 1)
      );
  });
  return keeps;
}

/**
 * Folding from the core's fold ranges: `model`, `view`, elements with children and every other
 * `{` … `}` block spanning lines. The ranges are found again when a change can move a block's
 * braces or lines, else the change carries them along, which most typing in a large text needs no
 * more than. They are keyed by start line, and the fold gutter (in `basicSetup`) asks per line.
 */
function folding(folds: (text: string) => readonly FoldRange[]): Extension {
  type Ranges = ReadonlyMap<number, Pick<FoldRange, 'from' | 'to'>>;

  const byLine = (text: string): Ranges =>
    new Map(folds(text).map(({ startLine, from, to }) => [startLine, { from, to }]));
  // Both ends are at the end of a line's text, so what is typed there goes before them.
  const carried = (ranges: Ranges, by: ChangeSet): Ranges =>
    new Map(
      Array.from(ranges, ([line, { from, to }]) => [
        line,
        { from: by.mapPos(from, 1), to: by.mapPos(to, 1) },
      ]),
    );
  const ranges = StateField.define<Ranges>({
    create: (state) => byLine(state.doc.toString()),
    update: (value, tr) => {
      if (!tr.docChanged) {
        return value;
      }
      return keepsBlocks(tr.changes, tr.startState.doc)
        ? carried(value, tr.changes)
        : byLine(tr.state.doc.toString());
    },
  });
  return [
    ranges,
    foldService.of((state, lineStart) => {
      const fold = state.field(ranges).get(state.doc.lineAt(lineStart).number - 1);
      return fold && fold.to <= state.doc.length ? fold : null;
    }),
  ];
}

/** Tells the linter that its diagnostics are out of date though the text is the same. */
const stale = StateEffect.define<null>();

/**
 * Asks for the diagnostics again now, for the same text: what the core reports depends on more
 * than the text (the notation check, turned on or off). CodeMirror's `forceLinting` alone runs
 * only a check that is already waiting, which none is while the text stands still.
 *
 * It dispatches a transaction, so it must not be called while the editor is updating (from an
 * update listener, or from what one sets off, such as the app's answer to a change of the text):
 * CodeMirror throws there.
 */
export function relint(view: EditorView): void {
  view.dispatch({ effects: stale.of(null) });
  forceLinting(view);
}

/**
 * Highlighting, lint from the core's diagnostics for the current text, and folding from the
 * core's fold ranges.
 */
export function diadraw(
  diagnostics: (text: string) => readonly Diagnostic[],
  folds: (text: string) => readonly FoldRange[] = () => [],
): LanguageSupport {
  const lint = linter(
    (view) =>
      diagnostics(view.state.doc.toString()).map(
        (d): LintDiagnostic => ({
          from: Math.min(d.from, view.state.doc.length),
          to: Math.min(Math.max(d.to, d.from), view.state.doc.length),
          severity: d.severity,
          message: d.message,
        }),
      ),
    {
      delay: 200,
      needsRefresh: (update) =>
        update.transactions.some((tr) => tr.effects.some((effect) => effect.is(stale))),
    },
  );
  return new LanguageSupport(language, [lint, folding(folds)]);
}
