// @vitest-environment happy-dom
// The keys that open the list on macOS, where the system can take Ctrl+Space to switch the input
// source. CodeMirror reads the platform when its module loads, so it is set before anything
// imports CodeMirror.
import type { CompletionList, CompletionState } from '@diadraw/wasm';
import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
import type { CompletionDriver } from './completion';

Object.defineProperty(navigator, 'platform', { value: 'MacIntel', configurable: true });

const { completionStatus } = await import('@codemirror/autocomplete');
const { EditorState } = await import('@codemirror/state');
const { EditorView } = await import('@codemirror/view');
const { basicSetup } = await import('codemirror');
const { completion } = await import('./completion');

/** A controller with one item, which opens when it is invoked. */
function controller(): CompletionDriver & { readonly calls: string[] } {
  const calls: string[] = [];
  let state: CompletionState = { open: false };
  return {
    calls,

    typed() {
      return state;
    },

    invoke(caret) {
      calls.push(`invoke ${caret}`);
      state = { open: true, from: 0, to: caret };
      return state;
    },

    caret() {
      return state;
    },

    close() {
      calls.push('close');
      state = { open: false };
    },

    list(): CompletionList {
      return state.open
        ? { ...state, items: [{ label: 'model', kind: 'keyword', insert: 'model', matched: [] }] }
        : { open: false };
    },
  };
}

let view: InstanceType<typeof EditorView> | undefined;

/** An editor as the text pane makes it: `basicSetup`, which brings CodeMirror's own completion. */
function editor(driver: CompletionDriver) {
  view = new EditorView({
    state: EditorState.create({ extensions: [basicSetup, completion(() => driver)] }),
    parent: document.body,
  });
  return view;
}

beforeEach(() => {
  vi.useFakeTimers();
});

afterEach(() => {
  view?.destroy();
  view = undefined;
  vi.useRealTimers();
});

describe('opening the list on macOS', () => {
  it.each<[string, KeyboardEventInit]>([
    ['⌥Esc', { key: 'Escape', code: 'Escape', altKey: true }],
    ['⌥`', { key: '`', code: 'Backquote', altKey: true }],
    ['⌥I', { key: 'i', code: 'KeyI', altKey: true }],
  ])('opens at %s, asking the controller at the key', async (_name, key) => {
    const driver = controller();
    const v = editor(driver);
    v.contentDOM.dispatchEvent(
      new KeyboardEvent('keydown', { ...key, bubbles: true, cancelable: true }),
    );
    expect(driver.calls).toEqual(['invoke 0']);
    await vi.advanceTimersByTimeAsync(200);
    expect(completionStatus(v.state)).toBe('active');
  });
});
