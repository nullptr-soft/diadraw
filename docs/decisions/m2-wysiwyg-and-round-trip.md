# M2 · WYSIWYG and round-trip

- **Text stays the source of truth.** A canvas gesture becomes a typed operation;
  `updateSource(source, op)` turns it into text edits; the new text is parsed again and that
  parse is the model everyone sees. The canvas never holds a model of its own.
- **Patches are planned from the source map** (spans of declarations, labels, kinds, targets,
  view bodies, hints and selectors). Deleting a statement removes its line when nothing else is
  on it, a trailing `//` comment included; otherwise only the statement. Inserts go before the
  closing brace of the right body, at that body's indentation.
- **Every patch is verified**: the patched text must parse without new errors and print to the
  same canonical text as the expected model. If not, or if an operation has no local patch (for
  example adding a group), the file is reprinted from the model and the result says
  `minimal: false`. The web app tells the user when that happens. A property test runs 300 random
  five-step edit sequences over the corpus and requires at least 90% of edits to be local patches
  (in practice nearly all are).
- **A text with errors is never reprinted.** The model does not have the lines with an error, so
  a reprint would delete them. An edit that cannot be patched in is refused there, with the line
  and the error that are in its way. A patch that mends an error can bring a line to life (`zed -> b`, once an
  element is named `zed`): what that line says joins the model, as the text is the source of
  truth. A removal, a rename, a move or hiding can rewrite a line with an error, because the line
  names what the edit is about, but the same error has to stay on it, or the edit is refused. The
  line may go whole: with its block, or when its statement is only about what is removed or hidden.
  A clause that is wrong goes with its statement when the parse has it as a part of that, and else
  the edit is refused. An edit that would put an
  error in a text without one is refused as well: the text printed anew would have it too. A name the app
  makes up (`process1`) is not one that such a line waits for.
- **Removing an element from a scenario deletes its steps where they are written.** The parse keeps
  the place of each step, so all other steps and comments stay as they are.
- **Canonical print equality is the model equality for text.** Derived relationship ids can
  renumber (`a->b#2` becomes `a->b` when the first is deleted). The print writes explicit ids
  (`pay = a -> b`) but not derived ones, and the editor always continues from the re-parsed
  model.
- **One undo history for both panes: CodeMirror's.** Canvas edits are dispatched to the text
  editor as transactions (`userEvent: input.canvas`), so ⌘Z undoes the last change, whichever
  pane made it. The core `OperationLog` remains for hosts without a text editor.
- **Removing an element cleans up views**: hints and selectors that name it are removed and a
  view scoped to it is deleted, so the text never refers to something that is gone. A view that
  included nothing else says `include *`, since a view without `include` shows everything. The
  inverse restores them (`replaceView` / `addView`).
- **A drag drops the node where it is let go.** A plain drag writes `pin x at X, Y` in every
  view; auto layouts arrange the rest around it, as they do for `size` and `rotate`. Option/Alt
  asks for intent instead: if the node lines up (within 14 px) with another node, the drag
  writes `align a b horizontally|vertically`; otherwise `pin x below|above|left of|right of y`
  against the nearest node. A new drag replaces the hints that placed that node before.
  (Until November 2026 intent was the default and Alt wrote `pin … at`. The inferred hint was
  often already true, such as an `align` of two nodes the layout had already put in one row, so
  the node snapped back to where it started and moving looked broken.)
- **New elements go into the current view's scope** and get ids like `process1`. Connections
  get the id the text will give them, so the canvas and the text agree right away.
- **Reconnecting carries its id changes.** `reconnectRelationship { id, source, target,
renames }` moves a relationship's ends and renames relationship ids in one step, routes
  included. The model has no notion of derived ids, so the editor computes `renames` from the
  parse: it derives every unnamed id again in declaration order, as reading the text back will.
  The moved edge and any parallel edge whose `#n` shifts are renamed together, so each `route`
  stays with the edge it was drawn for instead of silently moving to the edge that inherits its
  old id. The alternatives were worse: dropping the routes loses hand-made geometry on edges
  that did not move, and naming the edge automatically writes ids the person did not ask for.
  The patch rewrites the moved endpoint (as the shortest reference that resolves from the
  declaration's scope) and the ends of each affected `route` (see "A route names its line"
  below); the verify step reprints when no reference reaches the element.
