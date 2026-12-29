# The canvas edits what a view shows

A shape added on the canvas goes into the model, and a view that lists its elements did not show
it, so Add shape seemed to do nothing there. Nothing on the canvas took a shape out of one view
either: Delete removes it from the file. Both are now edits of the view's own `include` and
`exclude` ([What a view shows](../guide/what-a-view-shows.md)). Nothing new is written in the
model or the language: a view says what it shows, in one place (principles 1 and 2).

- **An added shape joins `include`, and `exclude` is left alone.** `exclude` always wins, and it is
  often a rule the author wrote (`exclude database`), so adding a shape does not weaken it. The
  shape is in the file, and the app says that the view does not show it. A scenario's view without
  `include` is left alone too: it draws the participants its steps name, and a list would end that.
- **Remove takes the name off `include` first, then excludes what is still drawn.** Only what `*`,
  a kind or a tag still brings in gets an `exclude`, so a list stays a list.
- **An `include` that would be left empty stays,** and its names are excluded: a view without
  `include` shows everything, the opposite of what was asked.
- **A container is excluded by its name alone,** as `exclude shop` takes what is inside `shop` too
  ([the decision](excluding-a-container-takes-what-is-inside-it.md)). In a view of `shop` its name
  takes only the outline, so there Remove names the parts as well.
- **What the view says about the removed shapes alone goes with them** (pins, sizes, turns, routes,
  notes), as Delete takes it from every view. Left behind, a note would stay on the canvas without
  its shape, some lines would do nothing without a word, and the rest would be warnings
  (principle 4).
- **Delete still removes from the whole file.** One key that means "this view" or "everywhere"
  depending on the view would surprise in both, so Remove from this view is a command of its own,
  beside Delete in the menus and without a key.
- **The edit touches only the selectors it is about** (principle 5): names that stay keep their
  places and spelling, and the comments on the lines that stay are kept. A `tag` that would come
  right after a name starts an `include` or `exclude` of its own, because `mail tag "old"` reads as
  the kind `mail` with that tag. The printer follows the same rule.

The properties panel's **View** section sets the same lines, and what a view is `of`:

- **A view that is of something else keeps what it says.** The names in it are written again only
  where they would find another element, or none, from the new place. Sizes, pins, notes and lists
  stay, also where the new subject does not draw them.
- **What it said by default follows what it is of.** A scenario's view is a sequence of the
  participants, and another view shows everything in layers, so between the two the usual layout and
  `include *` go rather than draw a sequence of the whole model or a map in a sequence's layout. A
  layout of another kind and a list were chosen, so they stay.
- **A name that found nothing may find something now,** and an `autonumber` that said nothing may
  count: the line is the author's, and the edit does not take it out or print the file again to keep
  the old error (principle 5).
- **The lists take what an `include` line takes.** A name that finds nothing, and a tag right after an
  element's name, are refused with the reason instead of being written as an error or as something
  else.
