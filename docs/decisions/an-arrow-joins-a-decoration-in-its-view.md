# An arrow joins a decoration in its view

A note could point only at the element it was placed by, with a fixed dashed line (`below db`).
Notes pointing at other elements, captions pointing at a box and notes linked to each other needed
lines whose ends can be decorations.

- **`memo -> db` is a decoration of its own.** It is a view statement like `note` and `box`, in
  the view's list of decorations, so the canvas selects, deletes and keeps it by its index as it
  does the others, and the model and its exports never see it (principle 1).
- **It is written as a relationship is, with no keyword.** `memo -> db` in a view reads as what
  it draws, and a name goes before it as a relationship's does (`plain = title -> db`). The owner
  chose this over an `arrow memo -> db` keyword, and over a list of targets on the note
  (`note … pointing at a b`): a view has no other statement that starts with a name and `->`, so
  the reading is unambiguous, and the error for one between two elements shows the relationship
  to write in the model. The diagnostics that called `->` "an arrow" name the symbols instead. A
  plain line is `{ endArrow none }`.
- **At least one end is a decoration.** A line between two elements says something about the
  model, which a relationship already says, so `web -> api` is an error that shows the
  relationship to write (principle 2).
- **An end is a name.** Decorations' names and element ids share the view's namespace, so an end
  is written as either; a decoration's name wins, and one that is also an element's id was already
  a warning. An element whose name a decoration takes is still reached from the top level, as
  `.memo`, and the printer writes it so; an edit that gives a decoration that name rewrites the
  arrow's end the same way. An end may name a decoration written below the arrow, so no line
  depends on the order of the others (principle 5). A canvas gesture that ends an arrow at an
  unnamed decoration names it (`note1`), on its own line.
- **One arrow, two ends.** A note linked to several elements writes one arrow for each, so each can
  be selected, reconnected and deleted on its own; a list of targets would make those edits rewrite
  a shared line.
- **Only `->`.** Its look names its heads (`{ startArrow classic }` for one at each end), so
  `<->` would be a second way to write that, and one that a look could contradict without a word
  (principles 2 and 4). `<->`, `->>` and one with a kind are errors that show the look to write.
- **Said once.** The same arrow written twice or the other way round, an arrow from a note to the
  element it is placed beside (whose dashed line it already has), and one between a box and an
  element inside it (with no room to be drawn) are warnings.
- **Placed last, straight.** An arrow is drawn after the layout and the other decorations, as a
  straight line between its ends' outlines, so it never moves an element. Routing it round the
  boxes it crosses is left for later.
- **It goes with its ends.** Removing an element takes the arrows at it and at the decorations it
  takes; deleting a decoration on the canvas takes the arrows at it.
- **On the canvas.** The web canvas, which the desktop app shares, selects, deletes, reconnects and
  draws arrows. The native apps, being retired, do not.
