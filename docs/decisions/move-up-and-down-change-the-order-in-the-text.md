# Move Up and Move Down change the order in the text

- **They move declarations, not boxes.** Many layouts place shapes in the order the text declares
  them, and the rows of a table, the lanes of a pool and the ports on a side always are. The order
  in the text is the one thing to change, and it is the same in every view. A place in one view is
  what a drag writes, as a `pin` or an `order`.
- **One step passes the nearest one that the view draws beside it.** That is one in the same
  container, `group` and lane, and drawn alike: a row passes a row, a lane a lane, and a port one on
  its side. Passing a line that the view does not show would look like a key that does nothing.
- **Only the selected element's lines move.** What stands between the two, such as a heading, a
  relationship or a shape that the view leaves out, stays where it is. The blank lines between two
  neighbours stay between them, so a file set out with blank lines keeps them however often the key
  is pressed.
- **The hints stay, but for one that the new order contradicts.** A `pin` or an `order` says where a
  shape is whatever the order of the text. A `fixed` view is the exception: shapes without a `pin`
  stand in a row there, in the order of the text, so with `pin b right of a` a move of `a` past `b`
  contradicts the hint. It then goes with the edit: [a gesture leaves no hint
  unmet](a-gesture-leaves-no-hint-unmet.md).
- **The app says when the picture stays as it was.** Lines, a pin or an `order` often decide the
  place, and then only the text shows that something happened.
- **A layered view shows the new order at once.** It
  [keeps its layers and their order](laying-a-view-out-again-keeps-its-layers.md) across an edit, so
  a new order of the text used to show only when the document was opened again.
- **A row goes into the row above it, and comes out after it,** as an outline is indented. This is
  the edit that makes a composite attribute. The `{ }` that the last one leaves empty goes with it.
  Shapes go into a container by a drag.
- **The keys are Alt+↑ and Alt+↓,** which move lines in the text pane. VS Code has the commands in
  the canvas's menu only.

In a `tree` the children follow the order of their lines, so only the roots change places there.
Moving a relationship's line is left for later.
