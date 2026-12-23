/**
 * Completion in the text pane: CodeMirror's list, filled and opened by the core's controller
 * (dd::complete::Completer, through the WebAssembly module) that the native apps use too, so the
 * list opens after `:` `.` `=` `[` `"`, a space or a word's first letter when anything fits,
 * filters as typing goes on and closes when the caret leaves the word, the same way in every app.
 * The items keep the core's order (CodeMirror neither filters nor sorts them). Ctrl+Space opens it
 * (⌥Esc too on macOS, as the native app has it); Enter or Tab accepts, Esc closes.
 */
import {
  acceptCompletion,
  autocompletion,
  closeCompletion,
  completionStatus,
  pickedCompletion,
  startCompletion,
  type Completion,
  type CompletionContext,
  type CompletionResult,
} from '@codemirror/autocomplete';
import { Prec, type Extension, type Transaction } from '@codemirror/state';
import { EditorView, keymap } from '@codemirror/view';
import type { CompletionItem, CompletionList, CompletionState } from '@diadraw/wasm';

/**
 * What the text pane asks of the core: the Session's completion calls (UTF-16 offsets), in the
 * session's text, which the text pane sets before (its dd-change listener runs first).
 */
export interface CompletionDriver {
  typed(inserted: string, caret: number): CompletionState;

  invoke(caret: number): CompletionState;

  caret(caret: number): CompletionState;

  close(): void;

  /** The open list's items, read only when CodeMirror draws them. */
  list(): CompletionList;
}

/** CodeMirror's icon for each kind of item. */
const TYPES: Readonly<Record<string, string>> = {
  keyword: 'keyword',
  element: 'variable',
  line: 'variable',
  scenario: 'function',
  kind: 'class',
  'relationship-kind': 'class',
  shape: 'constant',
  theme: 'type',
  notation: 'type',
  library: 'namespace',
  'style-key': 'property',
  value: 'enum',
  fact: 'property',
  tag: 'text',
  snippet: 'text',
};

const MATCHES = new WeakMap<Completion, readonly number[]>();

function option(item: CompletionItem): Completion {
  const field = item.field;
  const c: Completion = {
    label: item.label,
    type: TYPES[item.kind] ?? 'text',
    // A snippet comes expanded, with its first field selected after it is written.
    apply: field
      ? (view, completion, from, to) => {
          view.dispatch({
            changes: { from, to, insert: item.insert },
            selection: { anchor: from + field[0], head: from + field[1] },
            userEvent: 'input.complete',
            annotations: pickedCompletion.of(completion),
          });
        }
      : item.insert,
    ...(item.detail ? { detail: item.detail } : {}),
  };
  MATCHES.set(c, item.matched.flat());
  return c;
}

/** The pairs CodeMirror's closeBrackets types as one when the opening one is typed. */
const PAIRS = new Set(['""', '()', '[]', '{}']);

/** What one transaction typed: its text when it inserted at one place, '' for a deletion. */
function typed(tr: Transaction): string | undefined {
  if (!tr.isUserEvent('input.type') && !tr.isUserEvent('delete')) {
    return undefined;
  }
  let inserted: string | undefined;
  let places = 0;
  tr.changes.iterChanges((_fromA, _toA, _fromB, _toB, text) => {
    places++;
    inserted = text.toString();
  });
  if (places !== 1 || inserted === undefined) {
    return undefined;
  }
  // `"` typed as `""`, the caret between: the person typed the `"`.
  return PAIRS.has(inserted) ? inserted[0] : inserted;
}

/** The completion extension; `driver` is the app's session, undefined before one is open. */
export function completion(driver: () => CompletionDriver | undefined): Extension {
  let state: CompletionState = { open: false };

  const source = (context: CompletionContext): CompletionResult | null => {
    const d = driver();
    if (!d) {
      return null;
    }
    if (context.explicit) {
      state = d.invoke(context.pos);
    }
    if (!state.open) {
      return null;
    }
    const list = d.list();
    if (!list.open) {
      return null;
    }
    return {
      from: list.from,
      to: list.to,
      options: list.items.map(option),
      filter: false,
      getMatch: (c) => MATCHES.get(c) ?? [],
    };
  };

  // Every change goes to the controller as it happens, as a native text view tells it, so fast
  // typing (which CodeMirror answers once, after a pause) opens and closes the list alike.
  const follow = EditorView.updateListener.of((u) => {
    const d = driver();
    if (!d) {
      return;
    }
    // The session has the update's last text: a change before the last one is not typing it can
    // follow, and closes the list.
    let last = -1;
    u.transactions.forEach((tr, i) => {
      if (tr.docChanged) {
        last = i;
      }
    });
    u.transactions.forEach((tr, i) => {
      if (tr.docChanged) {
        const inserted = i === last ? typed(tr) : undefined;
        // A paste, an undo, an accepted item or an edit from the canvas closes the list.
        if (inserted === undefined) {
          d.close();
          state = { open: false };
        } else {
          state = d.typed(inserted, tr.state.selection.main.head);
        }
      } else if (tr.selection && i > last) {
        state = d.caret(tr.state.selection.main.head);
      }
    });
    // The controller closed a list CodeMirror still shows (the caret left the word): close it
    // after this update, as a view cannot be changed while it updates.
    if (!state.open && completionStatus(u.state) !== null) {
      const view = u.view;
      queueMicrotask(() => {
        // Typing may have opened it again meanwhile.
        if (!state.open && completionStatus(view.state) !== null) {
          closeCompletion(view);
        }
      });
    }
  });

  return [
    autocompletion({ override: [source] }),
    follow,
    Prec.highest(
      keymap.of([
        { key: 'Tab', run: acceptCompletion },
        { mac: 'Alt-Escape', run: startCompletion },
        {
          key: 'Escape',
          run: () => {
            driver()?.close();
            state = { open: false };
            return false; // CodeMirror closes its list
          },
        },
      ]),
    ),
    EditorView.focusChangeEffect.of((_state, focusing) => {
      if (!focusing) {
        driver()?.close();
        state = { open: false };
      }
      return null;
    }),
  ];
}
