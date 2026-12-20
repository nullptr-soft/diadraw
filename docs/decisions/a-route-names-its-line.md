# A route names its line

A `route` was written with the line's id in quotes (`route "a->b#2"`), and later also by the
line's name (`route pay`) or its ends (`route a -> b #2`). The printer and the canvas still wrote
the id, so every route in the samples had the quoted form, a second spelling of the same thing.

- **The printer and the canvas write the name, or else the ends:** `route pay` for a named line;
  `route a -> b`, with `#n` when more than one line joins the two ends, for any other. The id
  that a derived id would have is never written: it is the model's, not the reader's
  (principle 2, one spelling; principle 6, the user's words, not an id the model makes up).
- **The id in quotes is an error** that shows the route to write (`route a -> b #3`), as the
  other old spellings are (principle 9 before 1.0.0). The parser still reads it, so the error
  can say what to write.
- **`#n` counts as a route finds its line**: every line from `a` to `b` in declaration order,
  named or not, and a two-way line back from `b`. It differs from a derived id's `#n`, which
  counts only the unnamed lines; the reader never needs that one.
- **Edits keep routes on their lines.** Naming a routed line writes its name into the route;
  clearing a name writes the ends. A patch that cannot place a route falls back to printing the
  document, whose routes the printer writes the same way.
- **Routes by their ends stay right after a canvas edit.** Reconnecting, deleting, or making a
  line one-way or two-way renumbers, in place, the routes by their ends whose `#n` it shifts. A
  route whose ends still find its line keeps them as written: short in a scoped view, and from
  the far end of a two-way line. A route that no longer does (a reconnected line's, or one from
  the far end of a line made one-way) is written as the printer writes it: by the line's name,
  or by its ends from its source. Routes by their ends are found, printed and renumbered through
  an index of the lines, so a file of many routes stays linear to read, print and patch.

Later, `#n` went too: one of several lines between the same ends is routed by its name (see
[One of parallel lines is named, not numbered](one-of-parallel-lines-is-named-not-numbered.md)).
