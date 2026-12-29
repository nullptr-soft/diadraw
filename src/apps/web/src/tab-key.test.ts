import { indentLess } from '@codemirror/commands';
import { EditorSelection, EditorState, type Transaction } from '@codemirror/state';
import type { EditorView } from '@codemirror/view';
import { describe, expect, it } from 'vitest';
import { indentWithSpaces, spacesToNextStop, tabKey } from './tab-key';

/** Runs `command` on `doc` with the selection given, and returns the text and selection after. */
function run(
  command: (view: EditorView) => boolean,
  doc: string,
  selection: EditorSelection,
  size = 2,
) {
  let state = EditorState.create({
    doc,
    selection,
    extensions: [EditorState.allowMultipleSelections.of(true), tabKey(size)],
  });
  const view = {
    get state() {
      return state;
    },
    dispatch: (tr: Transaction) => {
      state = tr.state;
    },
  } as unknown as EditorView;
  const handled = command(view);
  return { handled, text: state.doc.toString(), selection: state.selection };
}

describe('Tab in the text pane', () => {
  it('counts the spaces to the next indentation stop', () => {
    expect(spacesToNextStop(0, 2)).toBe(2);
    expect(spacesToNextStop(1, 2)).toBe(1);
    expect(spacesToNextStop(5, 4)).toBe(3);
    expect(spacesToNextStop(8, 4)).toBe(4);
  });

  it('writes spaces up to the next stop at the caret', () => {
    const r = run(indentWithSpaces, 'model {\n}', EditorSelection.single(8));
    expect(r.handled).toBe(true);
    expect(r.text).toBe('model {\n  }');
    expect(r.selection.main.head).toBe(10);
  });

  it('lines up to the stop from inside a line, at the size Format uses', () => {
    const r = run(indentWithSpaces, 'a = b', EditorSelection.single(1), 4);
    expect(r.text).toBe('a    = b');
    expect(r.selection.main.head).toBe(4);
  });

  it('writes spaces at every caret', () => {
    const r = run(
      indentWithSpaces,
      'a\nb',
      EditorSelection.create([EditorSelection.cursor(0), EditorSelection.cursor(2)]),
    );
    expect(r.text).toBe('  a\n  b');
  });

  it('indents the selected lines one level', () => {
    const r = run(indentWithSpaces, 'a\nb\nc', EditorSelection.single(0, 3));
    expect(r.text).toBe('  a\n  b\nc');
  });

  it('takes a level off with Shift+Tab', () => {
    const r = run(indentLess, '    a\n  b', EditorSelection.single(0, 9));
    expect(r.text).toBe('  a\nb');
  });

  it('leaves a read-only text alone', () => {
    let state = EditorState.create({
      doc: 'a',
      extensions: [EditorState.readOnly.of(true), tabKey(2)],
    });
    const view = {
      state,
      dispatch: (tr: Transaction) => {
        state = tr.state;
      },
    } as unknown as EditorView;
    expect(indentWithSpaces(view)).toBe(false);
    expect(state.doc.toString()).toBe('a');
  });
});
