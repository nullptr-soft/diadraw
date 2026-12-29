/**
 * Tab and Shift+Tab in the text pane, as in a code editor: with nothing selected Tab writes spaces
 * up to the next indentation stop at the caret, with a selection it indents the selected lines one
 * level, and Shift+Tab takes a level off the lines the caret or selection is on. A level is the
 * indent size Format uses (Indentation in the Source menu). While the completion list is open its
 * own Tab binding, which runs first, accepts the item instead.
 *
 * Keyboard users still leave the editor with the keyboard: Esc and then Tab moves the focus on, as
 * CodeMirror does in every editor that binds Tab (Ctrl+M, ⇧⌥M on a Mac, turns that on for good).
 */
import { indentLess, indentMore } from '@codemirror/commands';
import { indentUnit } from '@codemirror/language';
import { EditorSelection, type Extension } from '@codemirror/state';
import { keymap, type Command } from '@codemirror/view';

/** Spaces from `column` up to the next multiple of `size` (a whole level at a stop). */
export function spacesToNextStop(column: number, size: number): number {
  return size - (column % size);
}

/** Tab: spaces at each empty caret, or one more level on the selected lines. */
export const indentWithSpaces: Command = (view) => {
  const { state } = view;
  if (state.readOnly) {
    return false;
  }
  if (state.selection.ranges.some((r) => !r.empty)) {
    return indentMore(view);
  }
  const size = state.facet(indentUnit).length || 1;
  view.dispatch(
    state.update(
      state.changeByRange((range) => {
        const line = state.doc.lineAt(range.head);
        const column = range.head - line.from;
        const insert = ' '.repeat(spacesToNextStop(column, size));
        return {
          changes: { from: range.head, insert },
          range: EditorSelection.cursor(range.head + insert.length),
        };
      }),
      { scrollIntoView: true, userEvent: 'input.indent' },
    ),
  );
  return true;
};

/** The Tab keymap and the indentation level, `size` spaces. */
export function tabKey(size: number): Extension {
  return [
    indentUnit.of(' '.repeat(size)),
    keymap.of([{ key: 'Tab', run: indentWithSpaces, shift: indentLess }]),
  ];
}
