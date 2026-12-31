// @vitest-environment happy-dom
import { EditorView } from '@codemirror/view';
import type { Diagnostic } from '@diadraw/wasm';
import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
import { problemsLabel, type TextPane } from './text-pane';

describe('problemsLabel', () => {
  it('counts errors and warnings for the status line', () => {
    expect(problemsLabel([])).toBe('No problems');
    expect(problemsLabel([{ severity: 'error' }])).toBe('1 error');
    expect(
      problemsLabel([{ severity: 'error' }, { severity: 'error' }, { severity: 'warning' }]),
    ).toBe('2 errors, 1 warning');
    expect(problemsLabel([{ severity: 'warning' }, { severity: 'warning' }])).toBe('2 warnings');
  });
});

describe('events', () => {
  it('tells of a change before the cursor it moves', () => {
    const pane = document.createElement('dd-text') as TextPane;
    document.body.append(pane);
    pane.load('model {\n}\n');
    const view = EditorView.findFromDOM(
      pane.shadowRoot!.querySelector<HTMLElement>('.cm-editor')!,
    )!;
    // Really focused, happy-dom reports each selection synchronously, in the middle of an update.
    vi.spyOn(view, 'hasFocus', 'get').mockReturnValue(true);
    const fired: string[] = [];
    for (const name of ['dd-caret', 'dd-change']) {
      pane.addEventListener(name, () => fired.push(name));
    }
    view.dispatch({ changes: { from: 0, insert: 'x' }, selection: { anchor: 1 } });
    pane.remove();
    expect(fired).toEqual(['dd-change', 'dd-caret']);
  });
});

describe('relint', () => {
  const WARNING: Diagnostic = {
    line: 1,
    column: 1,
    from: 0,
    to: 5,
    severity: 'warning',
    message: 'not of this notation',
  };

  let pane: TextPane | undefined;

  beforeEach(() => {
    vi.useFakeTimers();
  });

  afterEach(() => {
    pane?.remove();
    pane = undefined;
    vi.useRealTimers();
  });

  const status = (of: TextPane): string =>
    of.shadowRoot?.querySelector('.problems')?.textContent ?? '';

  const underlined = (of: TextPane): number =>
    of.shadowRoot?.querySelectorAll('.cm-lintRange').length ?? 0;

  it('shows what the same text is found to have now, without an edit', async () => {
    // What the app answers with: the diagnostics of the session, which the notation check changes.
    let found: readonly Diagnostic[] = [];
    pane = document.createElement('dd-text') as TextPane;
    document.body.append(pane);
    pane.diagnostics = () => found;
    pane.load('model {\n}\n');
    await vi.runAllTimersAsync();
    expect(status(pane)).toBe('No problems');
    expect(underlined(pane)).toBe(0);

    found = [WARNING];
    pane.relint();
    // The status line at once; the underline once the editor has taken the diagnostics.
    expect(status(pane)).toBe('1 warning');
    await vi.advanceTimersByTimeAsync(0);
    expect(underlined(pane)).toBe(1);

    found = [];
    pane.relint();
    expect(status(pane)).toBe('No problems');
    await vi.advanceTimersByTimeAsync(0);
    expect(underlined(pane)).toBe(0);
    expect(pane.text).toBe('model {\n}\n');
  });

  it('does nothing before a document is loaded', () => {
    pane = document.createElement('dd-text') as TextPane;
    document.body.append(pane);
    expect(() => pane?.relint()).not.toThrow();
  });
});
