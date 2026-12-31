// @vitest-environment happy-dom
import {
  closeCompletion,
  completionKeymap,
  completionStatus,
  currentCompletions,
  selectedCompletionIndex,
  startCompletion,
} from '@codemirror/autocomplete';
import { EditorState } from '@codemirror/state';
import { EditorView } from '@codemirror/view';
import type { CompletionList, CompletionState } from '@diadraw/wasm';
import { basicSetup } from 'codemirror';
import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
import { type CompletionDriver, completion, showCompletions } from './completion';

const CLOSED: CompletionState = { open: false };

/**
 * A controller with two items. As the core's does, it opens at a word's first letter and when
 * invoked, keeps its list while the word is typed on or the caret moves inside it, and after
 * `close` stays closed until it is invoked.
 */
function controller(): CompletionDriver & { readonly calls: string[]; fits: boolean } {
  const calls: string[] = [];
  let state: CompletionState = CLOSED;
  const open = (from: number, to: number) => {
    state = { open: true, from, to };
    return state;
  };
  return {
    calls,
    /** Whether anything fits where the list is asked for. */
    fits: true,
    typed(inserted, caret) {
      calls.push(`typed ${inserted}`);
      if (state.open) {
        return open(state.from, caret);
      }
      return caret === inserted.length ? open(0, caret) : state;
    },

    invoke(caret) {
      calls.push(`invoke ${caret}`);
      if (!this.fits) {
        state = CLOSED;
        return state;
      }
      return open(0, caret);
    },

    caret() {
      return state;
    },

    close() {
      calls.push('close');
      state = CLOSED;
    },

    list(): CompletionList {
      return state.open
        ? {
            ...state,
            items: ['model', 'modest'].map((label) => ({
              label,
              kind: 'keyword',
              insert: label,
              matched: [],
            })),
          }
        : { open: false };
    },
  };
}

let view: EditorView | undefined;

/** An editor as the text pane makes it: `basicSetup`, which brings CodeMirror's own completion. */
function editor(doc: string, driver: CompletionDriver): EditorView {
  view = new EditorView({
    state: EditorState.create({
      doc,
      selection: { anchor: doc.length },
      extensions: [basicSetup, completion(() => driver)],
    }),
    parent: document.body,
  });
  // Not focused: happy-dom sends `selectionchange` while CodeMirror writes the DOM selection, in
  // the middle of its update, where a browser sends it afterwards.
  return view;
}

function press(target: EditorView, init: KeyboardEventInit): void {
  target.contentDOM.dispatchEvent(
    new KeyboardEvent('keydown', { ...init, bubbles: true, cancelable: true }),
  );
}

const CTRL_SPACE: KeyboardEventInit = { key: ' ', code: 'Space', ctrlKey: true };

function type(target: EditorView, text: string): void {
  const at = target.state.selection.main.head;
  target.dispatch({
    changes: { from: at, insert: text },
    selection: { anchor: at + text.length },
    userEvent: 'input.type',
  });
}

/** CodeMirror asks its sources a moment after the key: 50 ms for Ctrl+Space, 100 ms for typing. */
const settled = () => vi.advanceTimersByTimeAsync(200);

const labels = (target: EditorView) => currentCompletions(target.state).map((c) => c.label);

beforeEach(() => {
  vi.useFakeTimers();
});

afterEach(() => {
  view?.destroy();
  view = undefined;
  vi.useRealTimers();
});

describe('opening the list', () => {
  it('opens at Ctrl+Space where nothing was typed, asking the controller at the key', async () => {
    const driver = controller();
    const v = editor('', driver);
    press(v, CTRL_SPACE);
    expect(driver.calls).toEqual(['invoke 0']);
    await settled();
    expect(completionStatus(v.state)).toBe('active');
    expect(labels(v)).toEqual(['model', 'modest']);
  });

  it('opens at Show completions, which has no key', async () => {
    const driver = controller();
    const v = editor('', driver);
    expect(showCompletions(v)).toBe(true);
    await settled();
    expect(driver.calls).toEqual(['invoke 0']);
    expect(labels(v)).toEqual(['model', 'modest']);
  });

  it('keeps a list that was asked for while another update comes before it shows', async () => {
    const driver = controller();
    const v = editor('', driver);
    press(v, CTRL_SPACE);
    v.dispatch({});
    await settled();
    expect(labels(v)).toEqual(['model', 'modest']);
  });

  it('gives a letter typed right after Ctrl+Space to the list that was asked for', async () => {
    const driver = controller();
    // Inside a word, where a letter alone opens nothing.
    const v = editor('x', driver);
    press(v, CTRL_SPACE);
    type(v, 'm');
    await settled();
    expect(driver.calls).toEqual(['invoke 1', 'typed m']);
    expect(labels(v)).toEqual(['model', 'modest']);
  });

  it('asks the controller once for each letter typed after Ctrl+Space', async () => {
    const driver = controller();
    const v = editor('', driver);
    press(v, CTRL_SPACE);
    await settled();
    type(v, 'm');
    await settled();
    type(v, 'o');
    await settled();
    expect(driver.calls).toEqual(['invoke 0', 'typed m', 'typed o']);
    expect(labels(v)).toEqual(['model', 'modest']);
  });

  it('asks the controller again at Ctrl+Space while the list shows', async () => {
    const driver = controller();
    const v = editor('', driver);
    type(v, 'm');
    await settled();
    press(v, CTRL_SPACE);
    await settled();
    expect(driver.calls).toEqual(['typed m', 'invoke 1']);
    expect(labels(v)).toEqual(['model', 'modest']);
  });

  it('takes Ctrl+Space where nothing fits, and closes a list that shows', async () => {
    const driver = controller();
    const v = editor('', driver);
    type(v, 'm');
    await settled();
    expect(completionStatus(v.state)).toBe('active');
    driver.fits = false;
    const event = new KeyboardEvent('keydown', { ...CTRL_SPACE, bubbles: true, cancelable: true });
    v.contentDOM.dispatchEvent(event);
    expect(event.defaultPrevented).toBe(true);
    expect(completionStatus(v.state)).toBeNull();
    await settled();
    expect(completionStatus(v.state)).toBeNull();
  });

  it('shows no list that was asked for just before the editor lost the focus', async () => {
    const driver = controller();
    const v = editor('', driver);
    const other = document.createElement('button');
    document.body.append(other);
    v.focus();
    // CodeMirror notes the focus a moment after it comes.
    await vi.advanceTimersByTimeAsync(20);
    press(v, CTRL_SPACE);
    other.focus();
    await settled();
    other.remove();
    expect(driver.calls[0]).toBe('invoke 0');
    expect(driver.calls).toContain('close');
    expect(completionStatus(v.state)).toBeNull();
  });
});

describe('closing the list', () => {
  it('tells the controller of Esc, so typing on in the word leaves the list closed', async () => {
    const driver = controller();
    const v = editor('', driver);
    type(v, 'm');
    await settled();
    expect(completionStatus(v.state)).toBe('active');
    press(v, { key: 'Escape', code: 'Escape' });
    expect(driver.calls).toEqual(['typed m', 'close']);
    expect(completionStatus(v.state)).toBeNull();
    type(v, 'o');
    await settled();
    expect(completionStatus(v.state)).toBeNull();
  });

  it('opens again at Ctrl+Space after Esc', async () => {
    const driver = controller();
    const v = editor('', driver);
    type(v, 'm');
    await settled();
    press(v, { key: 'Escape', code: 'Escape' });
    press(v, CTRL_SPACE);
    await settled();
    expect(labels(v)).toEqual(['model', 'modest']);
  });

  it('leaves a caret move inside the word to the controller, which keeps its list', async () => {
    const driver = controller();
    const v = editor('', driver);
    type(v, 'mo');
    await settled();
    expect(completionStatus(v.state)).toBe('active');
    // CodeMirror hides its list at any caret move.
    v.dispatch({ selection: { anchor: 1 } });
    expect(completionStatus(v.state)).toBeNull();
    expect(driver.calls).not.toContain('close');
    type(v, 'd');
    await settled();
    expect(labels(v)).toEqual(['model', 'modest']);
  });

  it('closes at Esc a list the controller kept through a caret move', async () => {
    const driver = controller();
    const v = editor('', driver);
    type(v, 'mo');
    await settled();
    v.dispatch({ selection: { anchor: 1 } });
    press(v, { key: 'Escape', code: 'Escape' });
    expect(driver.calls).toContain('close');
    type(v, 'd');
    await settled();
    expect(completionStatus(v.state)).toBeNull();
  });
});

describe("the list's other keys", () => {
  // `completion` takes CodeMirror's keys and gives the two that open and close the list its own
  // commands, which it finds by these.
  it("finds the commands to replace in CodeMirror's keys", () => {
    expect(completionKeymap.filter((b) => b.run === startCompletion)).toHaveLength(3);
    expect(completionKeymap.filter((b) => b.run === closeCompletion)).toHaveLength(1);
  });

  it('moves the selection with the arrows and accepts it at Enter', async () => {
    const driver = controller();
    const v = editor('', driver);
    type(v, 'm');
    await settled();
    press(v, { key: 'ArrowDown', code: 'ArrowDown' });
    expect(selectedCompletionIndex(v.state)).toBe(1);
    press(v, { key: 'ArrowUp', code: 'ArrowUp' });
    press(v, { key: 'ArrowUp', code: 'ArrowUp' });
    expect(selectedCompletionIndex(v.state)).toBe(1);
    press(v, { key: 'Enter', code: 'Enter' });
    expect(v.state.doc.toString()).toBe('modest');
    expect(completionStatus(v.state)).toBeNull();
  });

  it('accepts the selected item at Tab', async () => {
    const driver = controller();
    const v = editor('', driver);
    type(v, 'm');
    await settled();
    press(v, { key: 'Tab', code: 'Tab' });
    expect(v.state.doc.toString()).toBe('model');
  });
});
