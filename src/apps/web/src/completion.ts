/**
 * Completion in the text pane: CodeMirror's list, filled and opened by the core's controller
 * (dd::complete::Completer, through the WebAssembly module), so the list opens after `:` `.` `=`
 * `[` `"`, a space or a word's first letter when anything fits, filters as typing goes on and
 * closes when the caret leaves the word. The items keep the core's order (CodeMirror neither
 * filters nor sorts them). Ctrl+Space opens it (⌥Esc too on macOS, where the system can take
 * Ctrl+Space to switch the input source); Enter or Tab accepts, Esc closes.
 *
 * The keys that open and close the list are bound here and not left to CodeMirror, as the
 * controller has to hear of them when they are pressed: `showCompletions` is that command for the
 * menu.
 */
import {
  acceptCompletion,
  autocompletion,
  closeCompletion,
  completionKeymap,
  completionStatus,
  pickedCompletion,
  startCompletion,
  type Completion,
  type CompletionResult,
} from '@codemirror/autocomplete';
import { Facet, Prec, type Extension, type Transaction } from '@codemirror/state';
import { type Command, EditorView, keymap } from '@codemirror/view';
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

/**
 * One completion for the editor, from what the core offers. A snippet leaves its first field
 * selected.
 */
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

/** The command of the editor's completion extension that opens the list at the caret. */
const show = Facet.define<Command>();

/**
 * Ctrl+Space and the menu's Show completions: opens the list at the caret whatever was typed.
 * False in an editor without `completion`, and before the app has a session.
 */
export const showCompletions: Command = (view) => view.state.facet(show)[0]?.(view) ?? false;

/** The completion extension; `driver` is the app's session, undefined before one is open. */
export function completion(driver: () => CompletionDriver | undefined): Extension {
  let state: CompletionState = { open: false };

  // What the controller's list holds now. The keys below and the listener keep `state`, so however
  // CodeMirror comes to ask (a key, a letter, the end of a composition), it reads the same list.
  const source = (): CompletionResult | null => {
    const d = driver();
    if (!d || !state.open) {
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

  // The controller opens its list when the key is pressed, and CodeMirror asks the source for it a
  // moment later: a letter typed meanwhile filters that list. Where nothing fits, the key is taken
  // all the same, and a list that shows closes.
  const open: Command = (view) => {
    const d = driver();
    if (!d) {
      return false;
    }
    state = d.invoke(view.state.selection.main.head);
    if (state.open) {
      return startCompletion(view);
    }
    closeCompletion(view);
    return true;
  };

  // Esc closes the controller's list too, also one CodeMirror hid at a caret move inside the word,
  // or the list would be back at the word's next letter. With nothing to close, the key goes on.
  const close: Command = (view) => {
    driver()?.close();
    state = { open: false };
    return closeCompletion(view);
  };

  return [
    show.of(open),
    // CodeMirror's own completion keys are turned off for the whole editor (the setting of any
    // `autocompletion` counts, the text pane's basicSetup included): they come before the keys
    // below and would open and close CodeMirror's list without the controller.
    autocompletion({ override: [source], defaultKeymap: false }),
    follow,
    Prec.highest(
      keymap.of([
        // CodeMirror's keys, with the two commands that the controller has to hear of.
        ...completionKeymap.map((binding) =>
          binding.run === startCompletion
            ? { ...binding, run: open }
            : binding.run === closeCompletion
              ? { ...binding, run: close }
              : binding,
        ),
        { key: 'Tab', run: acceptCompletion },
        { mac: 'Alt-Escape', run: open },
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
