// @vitest-environment happy-dom
import { diagnosticCount } from '@codemirror/lint';
import { EditorState } from '@codemirror/state';
import { EditorView } from '@codemirror/view';
import type { Diagnostic } from '@diadraw/wasm';
import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
import { diadraw, relint } from './language';

const WARNING: Diagnostic = {
  line: 1,
  column: 1,
  from: 0,
  to: 5,
  severity: 'warning',
  message: 'not of this notation',
};

describe('relint', () => {
  let view: EditorView | undefined;

  beforeEach(() => {
    vi.useFakeTimers();
  });

  afterEach(() => {
    view?.destroy();
    view = undefined;
    vi.useRealTimers();
  });

  /** An editor whose diagnostics are whatever `found` holds when it is asked. */
  function editor(found: { now: readonly Diagnostic[] }): {
    view: EditorView;
    asked: () => number;
  } {
    let asked = 0;
    view = new EditorView({
      state: EditorState.create({
        doc: 'model {\n}\n',
        extensions: [
          diadraw(() => {
            asked += 1;
            return found.now;
          }),
        ],
      }),
      parent: document.body,
    });
    return { view, asked: () => asked };
  }

  it('asks for the diagnostics again though the text is the same', async () => {
    const found: { now: readonly Diagnostic[] } = { now: [] };
    const { view, asked } = editor(found);
    await vi.runAllTimersAsync();
    expect(asked()).toBe(1);
    expect(diagnosticCount(view.state)).toBe(0);

    // The notation check is turned on: the same text now has a warning.
    found.now = [WARNING];
    relint(view);
    await vi.advanceTimersByTimeAsync(0);
    expect(asked()).toBe(2);
    expect(diagnosticCount(view.state)).toBe(1);

    // And off again: the warning goes without an edit.
    found.now = [];
    relint(view);
    await vi.advanceTimersByTimeAsync(0);
    expect(asked()).toBe(3);
    expect(diagnosticCount(view.state)).toBe(0);
  });

  it('does not wait for the delay an edit waits for', async () => {
    const found: { now: readonly Diagnostic[] } = { now: [] };
    const { view, asked } = editor(found);
    await vi.runAllTimersAsync();
    relint(view);
    // Asked at once, in the call itself.
    expect(asked()).toBe(2);
  });

  it('asks once when a check was already waiting for an edit', async () => {
    const found: { now: readonly Diagnostic[] } = { now: [] };
    const { view, asked } = editor(found);
    await vi.runAllTimersAsync();
    view.dispatch({ changes: { from: 0, insert: ' ' } });
    relint(view);
    await vi.runAllTimersAsync();
    expect(asked()).toBe(2);
  });
});
